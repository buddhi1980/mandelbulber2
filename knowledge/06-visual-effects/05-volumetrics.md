# Fog, Volumetric Objects and Nebulae

Volumetrics in Mandelbulber 2.x are *ray-integration* effects: when a primary (or bounce)
ray travels outside solid geometry, `cRenderWorker::VolumetricShader()` marches the recorded
ray-march steps and accumulates scattering/emission per segment. Five independent families
plug into that loop - basic fog, volumetric (distance) fog, iteration fog, glow and clouds -
plus per-light volumetric beams, the interior absorption of transparent objects, and the
OpenCL-only "nebula mode" which renders orbit clouds of iteration points as colored volumes.
Every CPU function has a mirrored kernel in `opencl/engines/`, compiled in only when the
feature is on (`-DBASIC_FOG`, `-DVOLUMETRIC_FOG`, `-DITER_FOG`, `-DCLOUDS`, `-DGLOW`,
`-DVOLUMETRIC_LIGHTS`, `-DSIMPLE_GLOW` - `src/opencl_engine_render_fractal.cpp` L745-852).

## File map

| Feature | CPU | OpenCL |
| --- | --- | --- |
| Volumetric integration | `src/shader_volumetric.cpp` (`VolumetricShader`) | `opencl/engines/shader_volumetric.cl` |
| Distance (volumetric) fog | `src/shader_distance_fog_opacity.cpp` | `shader_distance_fog_opacity.cl` |
| Iteration fog | `src/shader_iter_opacity.cpp` | `shader_iter_opacity.cl` |
| Clouds | `src/shader_cloud_opacity.cpp` | `shader_clouds_opacity.cl` |
| Ray recursion / interior absorption | `src/render_worker.cpp` (L1650-1812) | `opencl/engines/ray_recursion.cl` (L1072-1245) |
| Background | `src/shader_background.cpp` | `opencl/engines/shader_background.cl` |
| Nebula mode | - (none) | `opencl/engines/nebula.cl`, `opencl/nebula_sequence_cl.h`, `opencl/hybrid_sequence_cl.h`, `src/opencl_engine_render_nebula.cpp`, `src/opencl_dynamic_data.cpp` |
| UI | `qt/dock_effects.*` (Fog, Iteration fog, Clouds, Glow groups) | nebula groups in `qt/dock_rendering_engine.*` |

## Where the volumetric pass runs

In `cRenderWorker::RayRecursion`, after shading, every ray segment that is **not inside** a
transparent object gets `VolumetricShader(input, result, &opacityOut)` (CPU
`render_worker.cpp` L1806-1812; GPU `ray_recursion.cl` L1242-1244, the "volumetric pass").
By default it walks the **same steps already produced by the primary ray-march** (the
`stepBuff` recording - no extra DE calls). Only when `volumetric_light_DE_Factor != 1.0`
or clouds are enabled does it switch to `recalcStepsMode` and re-march the segment with its
own DE steps (`shader_volumetric.cpp` L103-131). Per segment it composites, in order:
glow, light beams, iteration fog, clouds, distance fog, basic fog, visible light disks,
fake-light emission; the accumulated `totalOpacity` is exported to the image opacity buffer
(which SSAO later respects, and GI bounce rays see it too - see [AO and GI](03-ao-gi.md)).

## Distance fog ("Volumetric fog" in UI)

`DistanceFogOpacity(step, distance, distanceFromSurface, distanceFactor, density,
&distanceShifted)` (`src/shader_distance_fog_opacity.cpp`) is **not** an exponential
density-times-distance law; it is a saturating rational function of the distance to the
surface the ray marched past:

```
d'      = |distance - volFogDistanceFromSurface| + 0.1 * volFogDistanceFromSurface
temp    = step * F / (d'^2 + F^2)          (F = volumetric_fog_distance_factor)
opacity = clamp(0.3 * density * temp / (1 + density * temp) - 0.001, 0, 1)
```

So fog concentrates near surfaces / near the `distance_from_surface` offset and fades as
1/d^2 away from it. Its color is a three-stop gradient indexed by `d'`
(`fog_color_1/2/3` with `volumetric_fog_colour_1_distance` / `..._2_distance` thresholds,
`shader_volumetric.cpp` L322-349). `distance_fog_shadows` makes it use shadowed light.
Keys/defaults: `volumetric_fog_enabled false`, `volumetric_fog_density 0.5`,
`volumetric_fog_distance_factor 1`, `volumetric_fog_distance_from_surface 1e-15`, colour
distances 1/2 (`src/initparameters.cpp` L256-264).

## Iteration fog

`IterOpacity(step, iters, N, trim, trimHigh, opacitySp)` (`src/shader_iter_opacity.cpp`):

```
opacity = (iters - trim) / N                       (clamped >= 0)
if iters > trimHigh: *= max(0, trimHigh + 1 - iters)   // fade out at deep iterations
opacity = clamp(opacity^2 * step * opacitySp, 0, 1)
```

The effect: points whose bailout iteration count is *just above* `iteration_fog_opacity_trim`
become glowing haze around thin/details of the fractal, while fully-inside points
(iters near N) are trimmed again by `..._trim_high`. Color is picked by comparing `iters`
against `iteration_fog_color_1_maxiter` / `..._2_maxiter` across the three
`iteration_fog_color_N` stops (`shader_volumetric.cpp` L226-261), and brightness can be
pushed with `iteration_fog_brightness_boost`. `iteration_fog_shadows` (default true) routes
its illumination through shadow rays; iteration fog also feeds AO and shadow-ray opacity
(soft volumetric self-shadowing - `shader_ambient_occlusion.cpp` L85-89,
`shader_aux_shadow.cpp` ~L164). Main keys at `src/initparameters.cpp` L266-277.

## Basic fog and glow

- **Basic fog** (`src/initparameters.cpp` L320-324): plain linear haze
  `opacity = step / basic_fog_visibility` tinted `basic_fog_color`, optional
  `basic_fog_cast_shadows`. The simplest/farthest-distance fog.
- **Glow** (`shader_volumetric.cpp` L90-96, L188-200): each marched step blends
  `glowOpacity = stepCount-scaled` toward a two-color mix (`glow_color 1/2`, defaults are a
  cool bluish pair) with `glow = input.stepCount * glow_intensity / 512 * DEFactor` - i.e.
  rays that marched through many DE steps (near dense geometry) glow. Note `glow_enabled`
  defaults to **true** (`initparameters.cpp` L226); with no other volumetrics active the
  GPU builds a cheap `-DSIMPLE_GLOW` variant of the pass.

## Clouds

`CloudOpacity(point, distance, detailSize, &distanceOut)` (`src/shader_cloud_opacity.cpp`,
GPU `shader_clouds_opacity.cl`) samples animated Perlin octave noise
(`normalizedOctaveNoise3D_0_1`, `clouds_noise_iterations` octaves, offset by
`clouds_speed * frameNo` - so clouds move during animations) in a volume shaped by:

| Shape mode | Key | Behavior |
| --- | --- | --- |
| Plane | `clouds_plane_shape` | noise domain rotated about `clouds_center`/`clouds_rotation`, vertical falloff over `clouds_height` (6th-power clamp) |
| Distance shell | `clouds_distance_mode` | falloff layer around ray distance `clouds_distance` with thickness `clouds_distance_layer` |
| Both off | - | clouds everywhere in world space |

Density: `opacity = clamp(noise - 1 + 2*clouds_density, 0, 1)`, optionally sharpened with
`tanh((opacity-0.5)*clouds_sharpness)` (`clouds_sharp_edges`), then scaled by
`clouds_opacity`. The function also returns a pseudo-distance (`distToCloud`) used to size
the volumetric march steps near cloud edges (`clouds_DE_multiplier`, `clouds_DE_approaching`,
`clouds_detail_accuracy`). In `VolumetricShader` cloud voxels are lit by every light
(`clouds_lights_boost` amplifies light response inside clouds, `clouds_ambient_light`
mixes unshadowed ambient, color from `clouds_color`); when `clouds_cast_shadows` is off,
a cheap finite-difference of `CloudOpacity` builds a normal-like `deltaCloud` for
wrap shading (L283-320). Shadow rays integrate clouds when the flag is on
(`shader_aux_shadow.cpp` ~L221). Key defaults: L279-302 of `src/initparameters.cpp`.
`clouds_primitive` restricts clouds to one primitive **on the OpenCL path only** (passed
via `opencl_dynamic_data.cpp` L593-596; the CPU equivalents are commented-out FIXMEs).

## Volumetric lights, scattering and light disks

Per light: `light_<i>_volumetric` makes the beam visible - each march step adds
`lightColor * volumetric_visibility * shadow * step` (`shader_volumetric.cpp` L461-471),
with shadows ray-marched per step (expensive). Point/conical lights are also directly
visible as glowing disks integrated along the segment ("visible light" block L583-641), and
`rayleigh_scattering_blue/red` (L48-67; keys at initparameters L401-402) tint every
scatter contribution with a Rayleigh-style `(1 + cos^2)` blue term plus a Mie-like
forward-scattering red power-curve.

## Object interiors (per-material volumetrics)

Objects do not carry "volumetric density" slots; the volumetric character of an object is
defined by its material's transparency block (`src/material.h`):

| Material member | .fract key | Role inside the volume |
| --- | --- | --- |
| `transparencyOfInterior` | `material_XX_transparency_of_interior` | absorption strength per ray step (Beer-Lambert style) |
| `transparencyInteriorColor` | `material_XX_transparency_interior_color` | base color seen through the object |
| `transparencyTextureIntensityVol` / `transparencyAlphaTextureIntensityVol` | `..._intensity_vol` | 3D texture color / alpha modulation inside the volume |
| `insideColoringEnable` | `material_XX_inside_coloring` | modulate interior color by the palette/surface gradient at each depth sample |
| perlin transparency flags | `material_XX_perlin_noise_transparency_*` | stochastic density variation inside |
| `subsurfaceScattering` | `material_XX_subsurface_scattering` | lets shadow rays penetrate (translucent shadows, not a scatter shader) |

While a ray is inside such an object (`calcInside`), `render_worker.cpp` L1650-1806 marches
the interior and blends per step
`result = opacity*transparentColor*lightColor + (1-opacity)*result` with
`opacity = step * (1/opacityCollected - 1)`, adaptive step growth and random jitter; light
color is sampled from lights with shadows at each interior step. GPU mirror:
`ray_recursion.cl` L1072-1240 (plus internal total-reflection handling L652-654). Related
global flags: `interior_mode` (softer DE safety margin when marching inside,
`render_worker.cpp` L842) and `raytraced_reflections` / refraction stack (see
[Lights](02-lights.md) and [Materials](../04-objects/03-materials.md)). There are **no**
volumetric reflections as a separate feature; each recursion-level segment simply runs its
own volumetric pass.

## Background

`BackgroundShader` (`src/shader_background.cpp`, GPU `shader_background.cl`) covers misses:

| Case | Parameters | Behavior |
| --- | --- | --- |
| Plain/gradient colors | `background_color 1..3`, `background_3_colors_enable` (default true) | 1 color, or vertical gradient by `dot(normalizedView, +Z)` split at 1.0 between color1/2/3 |
| Textured | `textured_background true`, `file_background` (default `textures/background.jpg`) | `textured_background_map_type`: equirectangular / doubleHemisphere / flat (camera-projected plane), rotated by `background_rotation`, UV-scaled by `background_h_scale`/`background_v_scale`, offset `background_texture_offset_x/y` |
| Both | `background_brightness`, `background_gamma` | applied after color/texture lookup |

After that, enabled **directional lights are drawn as disks** ("suns") in the background:
a smoothstep bell around `dot(view, lightDirection)` scaled by the light `size`,
`contour_sharpness`, `visibility`, `intensity` (L183-196). There is no star field, no
procedural space background, and **no "background from camera" feature** (nothing of that
name exists in code or UI); volumetric effects are *not* applied behind an opaque textured
background beyond the normal ray pass, and the nebula mode replaces the whole pipeline
rather than acting as a background.

## Nebula mode (OpenCL only)

`nebula_mode` (Rendering Engine dock; the group is hidden unless the build has OpenCL,
`qt/dock_rendering_engine.cpp` L61-63) switches `cRenderJob::Execute` to a completely
different renderer (`render_job.cpp` L697-742 -> `cOpenClEngineRenderNebula`). It forces
`objects_tree_enable` and renders the scene's **hybrid fractal sequences** (the
`sHybridSequenceCl`/`sHybridFractalDataCl` buffers built in `src/opencl_dynamic_data.cpp`
from `cHybridFractalSequences`) as volumetric orbit clouds:

Kernel `Nebula` (`opencl/engines/nebula.cl`) per work item: pick a random point in the
bounding box (limits box, or +-2 in [-2,2] cube), optionally snap coordinates to the
`nebula_x/y/z_grid_size` lattice (grid-domain mode), run the formula sequence up to
`nebula_min_iteration..sequence length` storing `zHistory`, then project **every orbit
point from `nebula_min_iteration` to the escape iteration** back through the camera and
additively splat a point onto the screen. Its color is the product/sum of four gradients -
`nebula_x_axis_colors`, `..._y_axis_colors`, `..._z_axis_colors` (position inside the box)
and `..._iterations_colors` (orbit index) - mixed by `nebula_color_mixing`:
lighten (sum) / darken (product) / darkenByBrighness (luminance-scaled sum); each can be
disabled with the corresponding `nebula_*_colors_enabled` toggles. Depth is averaged into
the z-buffer (`zDepth` running blend).

The connector (`src/opencl_engine_render_nebula.cpp`) loops until
`nebula_samples_per_pixel` (default 1000) x width x height samples are spent; the kernel
accumulates additively into a float accumulation buffer while each round copies
`accumulated * brightnessMultiplier` into the image post-channel, so the picture densifies
progressively; `nebula_brightness`
(default 10) scales colors, `nebula_constant_brightness` auto-normalizes the multiplier
from the measured frame brightness toward ~0.015 of it (L590-640), and the UI offers
auto-brightness buttons (dark/medium/bright) that recompute `nebula_brightness` from
`cImage::GetAverageBrightness()` (`qt/dock_rendering_engine.cpp` L459-488).
`nebula_inner_enabled` / `nebula_outer_enabled` decide whether points that never escaped
(inside) and/or escaped mid-sequence (outer shell) contribute. There is no CPU version and
no fog/cloud interaction - the "volume" is purely the density of projected orbit points.

## Performance implications

- The volumetric pass reuses primary march steps, so basic fog/glow are nearly free;
  enabling clouds or `volumetric_light_DE_Factor != 1` switches it to re-marching
  (extra DE evaluations per step) and adds up to 3 extra `CloudOpacity` noise samples per
  cloudy step for the normal estimate.
- Fog/cloud illumination is per light with shadow rays (`distance_fog_shadows`,
  `iteration_fog_shadows`, `clouds_cast_shadows`, per-light volumetric) - the dominant
  volumetric cost; combine with MC DoF samples and cost multiplies directly.
- Iteration fog also changes AO/shadow integrators (they call `IterOpacity`), and MC GI
  (`MC_fog_illumination` / `MC_global_illumination_volumetric`) injects GI into this pass -
  see [AO and GI](03-ao-gi.md).
- Nebula mode cost is dominated by `nebula_samples_per_pixel` and sequence length; it
  renders progressively and previews cheaply because each sample is one orbit + splat.

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md)
- [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Distance estimator](../03-fractal-core/01-distance-estimator.md)
- [Fusions and sequences](../03-fractal-core/03-fusions-and-sequences.md)
- [Object tree](../04-objects/01-object-tree.md)
- [Materials](../04-objects/03-materials.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md)
- [Lights](02-lights.md)
- [AO and GI](03-ao-gi.md)
- [Depth of field](04-dof.md)
- [Post-processing](06-postprocessing.md)
