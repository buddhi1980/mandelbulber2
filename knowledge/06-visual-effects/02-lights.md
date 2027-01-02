# Lighting and Normals

Surface illumination in Mandelbulber 2.x is produced per material hit by
`cRenderWorker::ObjectShader()` / `ObjectShader()` (OpenCL): a fill light, ambient occlusion,
the real light sources (`cLight`), procedural "fake lights", luminosity, and environment
mapping are summed, while specular highlights travel separately and are blended with
reflection/refraction through Fresnel equations in `RayRecursion()`. Normals come from the
distance estimator gradient and are perturbed by roughness, normal-map textures and displaced
geometry. Everything below reflects the current sources (`src/`, `opencl/engines/`, `qt/`).

## File map

| Area | CPU | OpenCL |
| --- | --- | --- |
| Light definition | `src/light.h/.cpp` (`cLight`) | `opencl/light_cl.h` (`sLightCl`) |
| Light collection / random lights | `src/lights.hpp/.cpp` (`cLights`) | uploaded buffers, `src/opencl_dynamic_data.cpp` |
| Direct shading | `src/shader_light_shading.cpp` | `opencl/engines/shader_light_shading.cl` |
| Sum over lights | `src/shader_aux_light.cpp` | `opencl/engines/shader_aux_lights_shader.cl` |
| Shadows | `src/shader_aux_shadow.cpp` | `opencl/engines/shader_aux_shadow.cl` |
| Specular | `src/shader_specular_highlight.cpp`, `shader_specular_highlight_combined.cpp` | `shader_specular_highlight.cl`, `shader_specular_highlight_combined.cl` |
| Normals | `src/shader_calculate_normals.cpp` | `opencl/engines/normal_vector.cl` |
| Normal map texture | `src/shader_normal_map_shader.cpp` | `opencl/engines/shader_normal_map_texture.cl` |
| Roughness texture | `src/shader_roughess_texture.cpp` (sic) | `opencl/engines/shader_roughness_texture.cl` |
| Bump/noise | `src/shader_perlin_noise_for_shaders.cpp`, `perlin_noise_octaves.*`, `displacement_map.cpp` | `opencl/engines/shader_perlin_noise_for_shaders.cl` |
| Fake lights | `src/shader_fake_lights.cpp`, `src/orbit_trap_shape.cpp` | `shader_fake_lights.cl`, `orbit_trap_shape.cl` |
| Fresnel | `src/common_math.cpp` (`Reflectance`) | `opencl/engines/shader_fresnel.cl` |
| Iridescence | `src/shader_iridescence.cpp` | `opencl/engines/shader_iridescence.cl` |
| Env. mapping | `src/shader_env_mapping.cpp` | `opencl/engines/shader_env_mapping.cl` |
| UI | `qt/objects_tree_widget.*` (light nodes - since 2.36), `qt/light_editor.*`, `qt/light_widget.*` (dock `qt/dock_effects.*` keeps only the global/random/fake-light controls) | - |

## Light source types - `cLight::enumLightType`

Defined in `src/light.h` (L77-84); GPU mirror `enumLightTypeCl` in `opencl/light_cl.h`. The UI
combo shows the labels below (`qt/light_editor.ui`, parameter choice list in
`InitLightParams()`: "directional", "point", "spot", "projection", "beam"). There are **no**
area/rect, disk, or cylinder/tube light types in this codebase.

| Value | Name | UI label | Geometry / behavior (from `src/light.cpp`) |
| --- | --- | --- | --- |
| 0 | `lightDirectional` | Directional light | sun-like: constant `lightDirection = rotMatrix.RotateVector((0,-1,0))` (rotation multiplied by `(1,-1,1)` before matrix build); shadow distance is `viewDistanceMax`, or `delta/resolution` when `penetrating` |
| 1 | `lightPoint` | Point light | emits from `position` (optionally jittered along the beam for `lightBeam` only); distance = |position - point| |
| 2 | `lightConical` | Spot light | cone around `lightDirection`; `coneRatio = sin(cone_angle)`, `coneSoftRatio = sin(cone_soft_angle + cone_angle)`; `CalculateCone()` fades from hard edge `tipSize + d*coneRatio` to soft edge `tipSize + d*coneSoftRatio` (`tipSize = size*0.5`) and applies `(tipSize/(tipSize+d*coneRatio))²` falloff along the beam |
| 3 | `lightProjection` | Projection | gobo projector: projects `file_texture` through the cone; texX/texY from `lightRightVector`/`lightTopVector` divided by `projection_horizonal_angle`/`projection_vertical_angle` ratios (`tan(angle/360*PI)*2`); outside the frame the light is black unless `repeat_texture`; texture RGB multiplies the light color |
| 4 | `lightBeam` | Beam | line light segment between `position` and `target`; `CalculateBeam()` picks a random point along the segment each sample (Monte-Carlo mode required, per the UI tooltip) |

Every point-like light uses `target` (or the alpha/beta angle-derived direction when
`use_target_point` is off); `relative_position` makes position and target offsets given in the
camera coordinate frame (`cCameraTarget` forward/top/right vectors). With `relative_position` set,
the objects-tree node transform is ignored for that light - it stays camera-mounted regardless of
where its `light` node sits in the tree. In the absolute mode the node position IS the light
position (`lightN_position` is ignored by the bake); `target` (`lightN_target`) is always an
absolute world-space point that does not follow the node.

## Light parameters (per source, prefix `lightN_`)

From `cLight::paramsList` and `InitLightParams()` in `src/initparameters.cpp` (~L1865+).
Light #1 defaults to directional/enabled/relative; lights #2+ default to point lights with
preset positions, colors and intensities.

| Parameter | cLight field | Default / notes |
| --- | --- | --- |
| `is_defined`, `name`, `enabled` | - | light is collected only if `lightN_is_defined` **and** a `light` tree node with `objectId = N` exists and is enabled (2.36+; see "Lighting UI (2.36+)") |
| `intensity` | `intensity` | multiplied by global `all_lights_intensity` (default 1.0); light1 = 1.0, light2 = 0.325 ... |
| `color` | `color` | light color, multiplies diffuse and specular result |
| `visibility` | `visibility` | global multiplier `all_lights_visibility`; used by volumetrics (bell-shaped light density) and visible-light sprites |
| `volumetric_visibility`, `volumetric` | - | per-light volumetric contribution flag/factor |
| `cast_shadows` | `castShadows` | gates the `AuxShadow()` march (default true) |
| `penetrating` | `penetrating` | for directional: short shadow distance; otherwise fades soft shadow by `(distance-i)/distance` |
| `relative_position` | `relativePosition` | position/target relative to camera; also makes the light ignore its objects-tree node transform (2.36+) |
| `position`, `target`, `use_target_point`, `rotation`, `alpha`, `beta` | geometry | since 2.36: in absolute mode the `light` node position IS the light position (`lightN_position` ignored), `lightN_target` is an absolute world point, `rotation` is a node-local aim offset composed with the node rotation; with `relative_position` the position/target are camera-frame offsets and the tree is skipped; rotation is converted `/180.8 * PI` (note the constant) |
| `cone_angle`, `cone_soft_angle` | cone | degrees, defaults 10.0 / 1.0 (spot) |
| `size` | `size` | spot tip radius & MC soft-shadow jitter radius; multiplied by `all_lights_size` |
| `soft_shadow_cone` | `softShadowCone` | penumbra angle (degrees/180\*PI), default 1.0 |
| `contour_sharpness` | `contourSharpness` | default 1.0 |
| `decayFunction` | `decayFunction` | string options `"1/r"`, `"1/r2"`, `"1/r3"`; default `lightDecay1R2` |
| `file_texture`, `repeat_texture`, `projection_horizonal_angle` (sic), `projection_vertical_angle` | projection | gobo texture (default file under `textures/`), angles default 60° |
| `type` | `type` | see enum table above |

Decay is `cLight::Decay(d) = pow(d, decayFunction + 1)`; `LightShading()` converts it to
intensity `100 * intensity / Decay(d) / 6` for point/spot/projection/beam (the /6 is a
compatibility constant), while directional light skips decay entirely and conical multiplies
intensity by 10.

## Number of lights, random light group

`cLights::Set()` (`src/lights.cpp`) scans the parameter container for `lightN_is_defined`
entries; since 2.36 a light only enters the list when a matching `light` objects-tree node exists and
is enabled, and the node transform is baked in (`ApplyNodeTransform`) - the light count is otherwise
unbounded (limited only by rendering cost). Additionally a
**random lights group** (`random_lights_group`, `random_lights_number`, default 20, up to 99999)
generates temporary `lightPoint` sources: each is placed by rejection sampling around
`random_lights_distribution_center`/`..._distribution_radius`, retrying until the scene distance
function reports a free point within `random_lights_max_distance_from_fractal` (radius grows 1%
every 100 trials). Intensity is pre-multiplied by the squared distance so decay cancels.

The shape of the sampling volume is set by `random_lights_distribution_shape`
(`cLights::enumRandomLightsDistributionShape`, new in 2.36, PR #1148): 0 `cube` (the historical
behaviour, a `[-1, 1]^3` box scaled by the distribution radius), 1 `sphere` (radius 1),
2 `cylinder` (radius 1 around the Z axis, z in [-1, 1]) or 3 `torus` (ring radius 1 in the XY
plane around Z, tube radius = `random_lights_distribution_minor_radius`, a ratio 0.001-1, default
0.25). `cLights::RandomPointInDistributionVolume()` draws a uniform point from the enclosing box
and rejects it until it lies inside the shape, which keeps the density uniform over the volume;
the cube path consumes exactly three random values per trial, so old scenes reproduce identical
light positions. The torus rejection loop is capped at 100000 trials.
Coloring follows `random_lights_coloring_type` (`cLights::enumRandomLightsColoringType`):

| Value | Name | Behavior |
| --- | --- | --- |
| 0 | `random` | independent random RGB per light (normalized to max channel 1) |
| 1 | `single` | all use `random_lights_color` |
| 2 | `two` | random mix of `random_lights_color` and `random_lights_color_2` |
| 3 | `distance` | mix of the two colors weighted by distance to the fractal surface |

## Lighting UI (2.36+): lights as objects-tree nodes

`cLightSourcesManager` was **removed**; light management moved to `cObjectsTreeWidget`
(`qt/objects_tree_widget.*`), where every light source is a `light` node in the scene tree
([Object tree](../04-objects/01-object-tree.md)). Consequences for rendering and l10n:

- Each `light` node's `objectId` **is** the light number N, so the link between the tree and the
  unchanged `lightN_*` parameter set is by that id (`cLights::Set()` maps them). A defined light
  with no enabled light node is ignored (the tree Enable checkbox is the master switch;
  `lightN_enabled` remains a second AND-factor). Only a light that has **no light node at all**
  in the tree (broken scene) triggers the "is defined but has no light node" warning - a node
  disabled in the tree, or under a disabled ancestor, is a deliberate switch-off and is skipped
  silently (the check uses `cObjectsTree::GetNodeDataMap()`, which keeps disabled nodes).
- Placement in absolute mode: the `light` node position IS the light position - `cLight::ApplyNodeTransform()`
  sets `position` to the node world position (the `lightN_position` offset is ignored there, it only
  edits the camera-frame offset of the relative mode) and keeps `lightN_target` as an absolute
  world-space point; the rotation-derived direction vectors are baked through the node
  `rotationMatrix` (re-normalized; `rotMatrix` recomposed). With `lightN_relative_position` the node
  transform is ignored completely (the light stays camera-relative); with `lightN_use_target_point`
  the aim (`lightDirection`/`lightTopVector`/`lightRightVector`) is recomputed from the baked world
  position and the absolute target. Random-light-group sources are generated code-side and bypass the
  node requirement.
- Because the bake happens CPU-side before the OpenCL upload, `sLightCl`/`BuildLightsData` and every
  shader (light shading, shadows, volumetric, visible sprites) consume already world-transformed
  vectors - the shading algorithms did not change. Note the bake is only as good as the node
  `rotationMatrix` it is fed: that matrix must carry the full accumulated world rotation in radians
  (a fixed double deg->rad conversion in `GetNodeDataListForRendering` used to shrink it ~57x,
  making spot/projection beams translate but not rotate with parent groups - see
  [object tree](../04-objects/01-object-tree.md)).
- Files `< 2.36` are migrated by `CreateLightNodesForLegacyLights()` (node position seeded from the
  legacy `lightN_position`, other `lightN_*` values preserved) - see
  [Object tree / migration](../04-objects/01-object-tree.md).
- The **default scene** keeps the historical single directional light: `InitDefaultSceneLight()`
  (`src/initparameters.cpp`, called from `main()` after `InitNodeParams(1)` and, since the #1424 fix,
  also from `RenderWindow::slotResetToDefault()` when no `default.fract` exists) registers `light1_*`
  (`is_defined=true`; defaults: directional, enabled, camera-relative) plus its `light` tree node
  (first free id >= 2 - id 1 stays the default fractal node - at the origin, no material). It is
  a no-op when any `lightN_is_defined` is already true, so loaded scenes are never polluted. The
  startup application-settings `.ini` no longer wipes it: `cSettings::Decode()` skips its whole
  scene-reset branch for `formatAppSettings`. Any code that builds a synthetic scene with lights
  must use the same helper: e.g. the material-preview container in `cMaterialWidget::InitializeData()`
  (`qt/material_widget.cpp`) calls it, because a bare `light1_is_defined` without a tree node left
  the preview object unlit (black) after the 2.36 change.

## Lighting UI

- `qt/objects_tree_widget.*` - **Add light** button (type dialog directional/point/spot/projection/
  beam), per-node color swatch in the material column, `lightN_type`-driven icon, and a `cLightEditor`
  embedded below the tree as the node editor. A newly added light gets its preset position written
  to both `lightN_position` and the node's `node_XXXX_position` (`slotAddLight`), so it lands in the
  same spot whichever placement mode is later selected. The general-parameters panel of a light node
  hides the geometry-only controls (`node_XXXX_repeat`, `node_XXXX_detail_level_multiplier`,
  `node_XXXX_smooth_de_combine_*`). Deleting/duplicating a light node keeps the
  `lightN_*` set in sync.
- `qt/light_editor.*` - one editor panel bound to a light id; shows/hides controls per type
  (projection options group only for `lightProjection`, angle preview only for `lightDirectional`,
  target checkbox hidden for `lightBeam`, etc.). In the tree it runs `SetPlacementMode(true)`:
  the light-local position inputs are hidden while the node owns the placement, and the
  `checkBox_relative_position` / `checkBox_use_target_point` switches (plus the `lightN_target`
  fields, bound by the interface synchronizer) stay visible - checking "relative to camera" shows
  the position inputs again as camera-frame offsets and makes the light ignore the tree, checking
  "use target point" exposes the target fields as absolute world coordinates. The aim dial follows
  the relative switch.
- `qt/light_widget.*` - `cLightWidget`: draggable 3D-style angle dial painting the light cone
  against the camera frame (emits `angleChanged(alpha, beta)`), used for directional aim;
  supports relative mode.
- Global scaling (`all_lights_intensity`, `all_lights_visibility`, `all_lights_size`,
  `fill_light_color`, `aux_light_auto_intensity`, random-lights group, fake lights) stays in the
  Effects dock (`qt/dock_effects.*`).

## Diffuse shading: `LightShading()`

`src/shader_light_shading.cpp` - a Lambert term with a "flat shading" blend:

```
lightVector = light->CalculateLightVector(point, ...)          // geometry per type
intensity   = f(type, light->intensity, light->Decay(dist))    // see above
intensity  *= light->CalculateCone(point, lightVector, textureColor)  // cone mask + gobo color
shade       = max(0, normal.Dot(lightVector))
shade       = (1 - material->shading) + shade * material->shading    // 0=flat, 1=Lambert
shade       = min(shade * intensity, 500)
```

Result: `shading = shade * light->color * shadowRGB * textureColor`. Specular is computed via
`SpecularHighlightCombined()`, scaled by intensity, the specular gradient (when palette
coloring), and multiplied by the shadow mask; the shadow ray (`AuxShadow`) is only traced when
`light->castShadows` and the pixel is actually lit. `AuxLightsShader()` loops over all defined
lights and sums their enabled contributions into the diffuse and specular accumulators.

## Specular highlights

There is no named specular-model enum (`eSpecularMode` does not exist). The engine implements one
Blinn-Phong-style lobe and combines two variants:

| Component | Function (`src/`) | Formula / behavior |
| --- | --- | --- |
| base lobe | `shader_specular_highlight.cpp: SpecularHighlight()` | `pow(max(0, N·H), 30 / specularWidth / diffuse) / diffuse`, H = normalize(lightVector - viewVector); `diffuse` comes from the diffusion texture (`10*(1.1 - intensity*(1 - texAvg))`) or the diffuse gradient; optional roughness jitter `(1 + Random*roughness)`; capped at 15; tinted by `specular_color` and `(texDiffuse*0.5+0.5)` |
| "plastic" | combined path with `specular_plastic_enable` | lobe with `specular_width`, scaled by material `specular` |
| "metallic" | combined path with `metallic` | same lobe with `specular_metallic_width` / `specular_metallic_roughness`, scaled by `specular_metallic` **and the surface color** (metal tint) |

`SpecularHighlightCombined()` sums plastic + metallic. The result is later modulated by the
iridescence rainbow (`shader_object.cpp` L223-225) and by light color inside `LightShading()`.

## Normal vector computation

`cRenderWorker::CalculateNormals()` (`src/shader_calculate_normals.cpp`), GPU twin
`NormalVector()` in `opencl/engines/normal_vector.cl`. Two modes only - there is no
tetrahedron/4-point mode and no previous-frame normal interpolation in the current code:

| Mode | Trigger | Method | Cost |
| --- | --- | --- | --- |
| gradient of DE (default) | `slow_shading == false` | 6 centered-difference samples: DE at `point ± delta` on each axis, normal = componentwise differences | 6 distance evaluations |
| iteration-count ("slow") | `params->slowShading` (`slow_shading`, default false) | 11×11×11 grid (steps of 0.2) of `calcModeNormal` passes; pseudo-distance `1 + N - iters`; averaged weighted by offset vector | ~1331 fractal evaluations |

Details shared by both: the sampling delta is `distThresh * smoothness` (parameter `smoothness`,
default 1.0 - this is the "normal smoothness" knob; interior mode uses `distThresh * 0.2 *
smoothness`). Degenerate (near-zero or NaN) normals fall back to `(1,0,0)`; `invertMode`
(interior rays) flips the sign. The GPU sets `calcParam->normalCalculationMode = true` during
the samples (affects fog/iteration-threshold handling inside the distance function).

## Normal perturbation

| Feature | Code | Algorithm |
| --- | --- | --- |
| rough surfaces | `render_worker.cpp` ~L1116-1127 / `ray_recursion.cl` ~L509-519 | when `rough_surface`: add `Random ∈ [-1,1]` per axis scaled by `surface_roughness × roughness_texture × roughness_gradient`, renormalize (microfacet jitter, dithered by AA noise) |
| roughness texture | `shader_roughess_texture.cpp: RoughnessTexture()` | gray value of the roughness map at the mapped texture coordinate (with mipmap size estimate) |
| normal map | `shader_normal_map_shader.cpp: NormalMapShader()` | builds a TBN matrix from texture-mapping tangents (`texX`, `texY`), reads `cTexture::NormalMap()` (optionally green-channel inverted) or derives it from a grayscale bumpmap via `NormalMapFromBumpMap()`, strength `normal_map_texture_height`; overrides the computed normal |
| displacement map | `displacement_map.cpp: DisplacementMap()` (called from `calculate_distance.cpp`) | subtracts the (blurred, level-interpolated) displacement texture value from the DE - geometry is actually displaced, so the DE-gradient normal follows it automatically |
| Perlin bump | `shader_perlin_noise_for_shaders.cpp: PerlinNoiseDisplacement()` | fBm noise subtracted from the DE (`perlin_noise_displacement_intensity`), perturbing geometry/normals procedurally |
| texture fractalization | `calcModeCubeOrbitTrap` orbit trap feeds the noise/map point (`fractalize` textures) | orbit position inside a cube becomes the sample coordinate |

## Shadows: `AuxShadow()`

`src/shader_aux_shadow.cpp`. A secondary ray-march from the surface point toward the light
accumulating opacity `totalOpacity += (1-totalOpacity)*opacity` per step:

- **Hard part**: any sample closer to geometry than `dist_thresh` blocks the light.
- **Soft shadows**: penumbra from `softRange = tan(light->softShadowCone)` (or, with
  `monte_carlo_soft_shadows`, a random point inside a sphere of radius `sqrt(intensity)*size /
  distance` is added to the light vector first); the "angle" `(|DE - step|)/i` attenuates
  `softShadow = 1 - angle/softRange`, and the maximum over the march is kept.
- `penetrating` fades the shadow with remaining distance; `subsurface_scattering` lets the ray
  pass through the first object and uses transparency/inside-coloring opacity instead.
- Volumetric media along the shadow ray (iteration fog, distance fog, clouds, plain fog with
  `fog_cast_shadows`) also attenuate it; that is why soft-shadow mode is skipped in those cases.
- Detail size passed to `CalculateDistance` (PR #1154, issue #966): ordinary shadows keep the
  caller's `input.distThresh` (threshold taken at the surface hit point), but in the per-point
  volumetric branch (iteration fog, `light->volumetric`, `distanceFogShadows`, clouds,
  `goThrough`) the per-sample `CalcDistThresh(point2)` is used as the detail size too - mirroring
  the primary ray marching and the OpenCL `AuxShadow`. This matters because a boolean SUB cut
  clamps the DE inside the cut-out to `1.5 * detailSize`
  ([Object tree](../04-objects/01-object-tree.md)): with a stale start-point threshold, samples
  far from the camera read the clamped "empty" distance as a hit, and the invisible cutter cast
  false volumetric shadows on the CPU.

## Fake lights (procedural orbit-trap lights)

`src/shader_fake_lights.cpp` + `calcModeOrbitTrap` in `src/compute_fractal.cpp`
(+ `opencl/engines/shader_fake_lights.cl`, `orbit_trap_shape.cl`). Not real light sources:
they are procedural glow defined in the fractal's iteration space. Common parameters
(`src/common_params.hpp`): `fake_lights_orbit_trap` (position vector), shape,
`fake_lights_orbit_trap_size`, `..._line_length`, `fake_lights_thickness`, min/max iteration
window, `fake_lights_intensity`, and up to three colors (`fake_lights_color2/3_enabled`).

Shape enum `params::enumFakeLightsShape` (no `eOrbitTrapGeoForm` exists):

| Value | Shape | Distance function (`OrbitTrapShapeDistance`) |
| --- | --- | --- |
| 0 | point | \|z - trap\| |
| 1 | line | distance to X-axis segment centered on trap (length 0 = infinite line) |
| 2 | circle | ring of radius `size` in the YZ plane |
| 3 | square | square frame outline in YZ plane |
| 4 | sphere | shell: distance to sphere surface of radius `size` (min over 3 section circles) |
| 5 | cube | box frame edges |

Algorithm: during the orbit, accumulate `1/d²` inside the iteration window; invert to a distance
`r`, light value = `fake_lights_intensity / r`; a fake normal is derived from finite differences
of `1/total` along the local axes, then N·L shading with the *rotated into local space* surface
normal. Contributions of all fractal sequences are summed; specular for fake lights is computed
but disabled in the source (commented out).

**Which space**: the trap point is the *object-local* point (`input.GetFractalPoint()` /
`GetFractalPoint(input)`), i.e. the space in which the distance function iterates the orbit -
NOT the world-space hit point. Since `304e257ed` (2026-11-11, "fix: apply object tree transform
to orbit trap fake lights", issues #969 and #1095) both engines do this identically
(`src/shader_fake_lights.cpp`, `opencl/engines/shader_fake_lights.cl`): the fake light therefore
follows the node position/rotation/scale from the objects tree and tiles together with the node
`repeat` (the repeat division by `absScale` happens upstream, see
[Object tree](../04-objects/01-object-tree.md)); the finite-difference step for the fake normal is
divided by the accumulated absolute scale and the normal is rotated by the node rotation matrix,
transposed - the same convention texture mapping uses.

Before that change the trap was evaluated on the world-space point, which produced two classic
symptoms still worth recognising in old `.fract` files and bug reports: the light ignored the
object tree transform (it did not shift or rotate with the object, #969) and it did not repeat
with node repeat, so a tiled object lit only one copy (#1095 - the maintainer's diagnosis in that
thread, "the problem is related to the repeat function ... it is not calculated for orbit trap
light", was the accurate one; the "migration" framing in the title was a red herring, because
fake lights are still global `[main_parameters]` settings and nothing about them is migrated into
nodes). This is also the reason `GetFractalPoint()` must never be used for texture mapping
(double transformation) - see [pipeline](../05-rendering/01-pipeline.md).

### Own orbit trap lights of a material

`matN_fake_lights_enabled` ("Own orbit trap lights" in the material editor) gives a material its own
set of these parameters (`matN_fake_lights_*`, struct `sMaterialFakeLights`). On surfaces with that
material they replace the common lights, so in boolean mode every object can be lit differently. They
follow only the fractal which was hit. The volumetric glow has no material, so it always uses the
common parameters.

- CPU: `FakeLights()` copies `sCommonParams` and calls `sMaterialFakeLights::ApplyTo()`.
- OpenCL: `FAKE_LIGHTS_PER_MATERIAL` is defined when at least one material uses it. The kernel gives
  the material to `Fractal()` in the mode `calcModeOrbitTrap`; `NULL` means the common parameters.

## Fresnel and reflectance

`src/common_math.cpp: Reflectance(normal, incident, n1, n2)` and
`opencl/engines/shader_fresnel.cl` implement the full (non-Schlick) unpolarized Fresnel
equations: average of `((n1·cosI - n2·cosT)/(n1·cosI + n2·cosT))²` and
`((n2·cosI - n1·cosT)/(n2·cosI + n1·cosT))²`, returning 1 on total internal reflection.
Applied when the material flag `fresnel_reflectance` is on, in:

- `EnvMapping()` (reflection of the environment map),
- reflection/refraction blending in `RayRecursion()` (`src/render_worker.cpp` ~L1473-1540), with
  Snell refraction vector (`RefractVector` in `shader_fresnel.cl`),
- transparency/reflected-ray scaling; at the maximum recursion depth reflectance is forced to 0.

## Iridescence

`src/shader_iridescence.cpp: IridescenceShader()` (GPU: `shader_iridescence.cl`): estimates film
thickness from the difference of `lastDist` and the DE one step back along the view vector
(`thickness = delta * iridescence_subsurface_thickness / diff`), maps it to a hue
`fmod(thickness,1)*360` via `Hsv2rgb`, saturation `= intensity/(0.1+thickness)` (clamped to 1).
The resulting rainbow RGB multiplies the accumulated **specular** in `ObjectShader()` (and
reflection paths), giving thin-film-like colored highlights.

## Environment mapping

`src/shader_env_mapping.cpp: EnvMapping()` (GPU: `shader_env_mapping.cl`, kernel define
`USE_ENV_MAPPING`): computes the reflection vector, rotates it by `env_mapping_rotation`,
converts to spherical angles (alpha/beta) and samples the global equirectangular image
`file_envmap` (default `textures/envmap.jpg`, cached in `sRenderData::textures.envmapTexture`).
With `fresnel_reflectance` the sample is scaled by the Fresnel reflectance. In `ObjectShader()`
the result is multiplied by the material `reflectance` and the diffuse texture and added to the
shaded color - image-based reflections without ray-traced bounces.

## Volumetric lights

`src/shader_volumetric.cpp` marches fog/cloud volumes and integrates per-light contributions:
lights with `volumetric` enabled add a bell-shaped density using `visibility`, `size`, and their
beam; `rayleigh_scattering()` tints the sky-like scattering by `lightVector·viewVector`
(`rayleigh_scattering_blue/red`); the loop forces a minimum of 4 lights for the sprite/bell
passes; shadows for volumetric steps reuse the same aux-shadow machinery with `DEFactor = 1.0`.
Details belong to [05-volumetrics.md](05-volumetrics.md).

## GPU data flow

`sLightCl` (`opencl/light_cl.h`) mirrors `cLight` field-for-field (including the precomputed
`lightDirection`/`lightTopVector`/`lightRightVector` and cone ratios). `cRenderData` carries the
array plus `numberOfLights` (`src/opencl_dynamic_data.cpp`); the engine compiles with
`-DAUX_LIGHTS` when any light is enabled and `-DVISIBLE_AUX_LIGHTS` for visible beams. Random
lights generated on the CPU are part of the same buffer.

## See also

- [Code architecture](../01-overview/02-code-architecture.md)
- [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Fract file format](../02-parameters-and-files/02-fract-file-format.md)
- [Distance estimator](../03-fractal-core/01-distance-estimator.md)
- [Object tree](../04-objects/01-object-tree.md)
- [Materials](../04-objects/03-materials.md)
- [Textures](../04-objects/04-textures.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md)
- [Coloring](01-coloring.md)
- [AO and GI](03-ao-gi.md)
- [Depth of field](04-dof.md)
- [Volumetrics](05-volumetrics.md)
- [Main window](../09-interface/01-main-window.md)
- [Docks](../09-interface/02-docks.md)
