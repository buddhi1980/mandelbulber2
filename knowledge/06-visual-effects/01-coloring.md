# Surface Coloring

Surface coloring in the current Mandelbulber 2.x codebase is a **per-material property**, not a
global render mode. The old single-scene "surface color mode" (with modes like iteration palette,
orbit trap, DE-based, etc.) no longer exists as one enum; its functionality was redistributed
into the material system (`cMaterial`), the fractal coloring algorithms
(`enumFractalColoring`), and the per-object-type logic in `cRenderWorker::SurfaceColour`. This
document describes the code as it is: CPU reference implementation in `src/`, OpenCL mirror in
`opencl/engines/`.

## Where the code lives

| File | Content |
| --- | --- |
| `src/shader_surface_color.cpp` | `cRenderWorker::SurfaceColour()` - maps colorIndex to a palette color |
| `src/fractal_coloring.hpp/.cpp` | `enumFractalColoring`, `sFractalColoring`, `CalculateColorIndex()` |
| `src/compute_fractal.cpp` | `calcModeColouring` pass - orbit-trap metric and `colorMin` tracking |
| `src/orbit_trap_shape.cpp/.hpp` | `OrbitTrapShapeDistance()` - shapes for *fake lights* (not palette coloring) |
| `src/color_gradient.h/.cpp` | `cColorGradient` - palette model, interpolation, serialization |
| `src/material.h/.cpp` | `cMaterial` - owns 7 gradients + `sFractalColoring` instance |
| `src/shader_object.cpp` | `cRenderWorker::ObjectShader()` - final color assembly |
| `src/hsv2rgb.h/.cpp` | `Hsv2rgb()` conversion |
| `src/cimage.cpp` | `cImage::CalculatePixel()` - brightness/contrast/gamma/saturation at save time |
| `src/settings_compatibility.cpp` | legacy mode->material migration, palette string format conversion |
| `qt/gradient_edit_widget.*` | interactive gradient editor widget |
| `qt/material_editor.*` | UI that binds material parameters, incl. coloring algorithm combo |
| `opencl/engines/shader_surface_color.cl` | GPU `SurfaceColor()` + `GetColorFromGradient()` |
| `opencl/engines/fractal_coloring.cl` | GPU `CalculateColorIndex()` |
| `opencl/engines/compute_fractal.cl` | GPU coloring/orbit-trap calculation modes |

Note on naming: identifiers such as `eSurfaceColorMode`, `eOrbitTrapGeoForm`,
`eColorFromDEMode`, `eColorBlendMode`, `eNormalsMode`, `eSpecularMode` do **not** exist in the
current sources (verified with a repository-wide search). The real enums are listed below.

## The coloring algorithm enum: `enumFractalColoring`

Defined in `src/fractal_coloring.hpp`. It selects the *orbit trap geometry* evaluated against the
fractal orbit to produce a scalar color metric; it is a material parameter
(`matN_fractal_coloring_algorithm`, range 0..4, default `fractalColoring_Standard`). The combo
box `comboBox_fractal_coloring_algorithm` in `qt/material_editor.ui` exposes it with the labels
"Standard", "orbit trap: z.Dot(point)", "orbit trap: Sphere", "orbit trap: Cross",
"orbit trap: Line".

| Value | Name | Metric computed per orbit point `z` (see `calcModeColouring` in `src/compute_fractal.cpp`) |
| --- | --- | --- |
| -1 | `fractalColoring_None` | uses `aux.r` (|z|) directly, no minimum tracking |
| 0 | `fractalColoring_Standard` | `len = colorZ.Length()` - orbit trap is the origin point; the *final* |z| at bailout is the trap value |
| 1 | `fractalColoring_ZDotPoint` | `len = fabs(z.Dot(CVector4(in.point, initialWAxisColor)))` - angle-like trap: dot product of the orbit point with the starting point of the ray |
| 2 | `fractalColoring_Sphere` | `len = fabs((z - P).Length() - sphereRadius)` - distance from the orbit to a sphere surface around the starting point (parameter `fractal_coloring_sphere_radius`) |
| 3 | `fractalColoring_Cross` | `len = min(|x|, |y|, |z|[, |w|])` - trap defined by the coordinate planes (cross shape); 4th component included when `fractal_coloring_color_4D_enabled_false` |
| 4 | `fractalColoring_Line` | `len = fabs(z.Dot(lineDirection))` - distance from a line through the origin in direction `fractal_coloring_line_direction` (4D vector) |

For algorithms 1-4 the value used downstream is the **minimum** `len` recorded *during* the
iterations (`colorMin`); for `Standard` the bailout-time radius enters the formula instead (see
`CalculateColorIndex` below and the tooltip text in `qt/material_editor.ui`).

### Bailout and 4D details

In the `calcModeColouring` branch of `Compute<>` (`src/compute_fractal.cpp`):

- If `fractal_coloring_color_4D_enabled_false` is off, `colorZ.w` is zeroed before measuring,
  i.e. the trap is evaluated in 3D.
- Post-v2.15 logic (`colorPreV215False == false`, the default): `colorMin` tracks the minimum
  metric; the loop breaks when `aux.r > fractData.bailout` (plus an extra convergence check
  `(z-lastZ).Length()/aux.r < 1e-15` when `useAdditionalBailoutCond`).
- Mandelbox is special-cased: with `fractalColoring_Standard` no minimum is tracked (colorMin
  stays 0, the "abox_color" path); other algorithms do track it.
- The pre-v2.15 path (kept for scene compatibility) breaks only at `aux.r > 1e15` or on orbit
  convergence, and always tracks the minimum.

## From orbit metric to `colorIndex`: `CalculateColorIndex()`

`src/fractal_coloring.cpp` implements three mutually exclusive paths, selected by material
flags. A fourth dimension is the per-formula coloring function
`fractal::enumColoringFunction` (`src/fractal_enums.h`), chosen by the fractal formula type:

| Value | Name | colorIndex formula (single-fractal "normal mode") |
| --- | --- | --- |
| -1 | `coloringFunctionUndefined` | `0.0` |
| 0 | `coloringFunctionDefault` | `colorMin * 5000.0` |
| 1 | `coloringFunctionABox` | `extendedAux.color * 100.0 + r * mandelbox.color.factorR / 1e13 + (algorithm != Standard ? colorMin * 1000.0 : 0.0)` |
| 2 | `coloringFunctionIFS` | `colorMin * 1000.0` |
| 3 | `coloringFunctionAmazingSurf` | `colorMin * 200.0` |
| 4 | `coloringFunctionDonut` | `extendedAux.color * 2000.0 / extendedAux.i` (iteration-averaged) |

The OpenCL mirror is `CalculateColorIndex()` in `opencl/engines/fractal_coloring.cl`, called from
`opencl/engines/compute_fractal.cl` on the `calcModeColouring` path.

### Hybrid mode

When the hit comes from a hybrid sequence (`isHybrid == true`, i.e. fractal transform chains
contributing `extendedAux` values), colorIndex sums three channels packed by magnitude:

```
colorIndex = colorMin * 1000.0            // orbit trap (clamped to <= 100)
           + extendedAux.color * 100.0     // aux color produced by transform_folds
           + min(r / fabs(DE), 20.0) * 5000.0  // radius divided by distance estimator
```

With `fractal_coloring_extra_color_options_false` each channel gets an individual multiplier:
`fractal_coloring_hybrid_orbit_trap_scale1`, `..._aux_color_scale1`, `..._rad_div_de_scale1`.

### "Color by numbers" (extra color) mode

Enabled by `matN_fractal_coloring_extra_color_enabled_false`. The most general mode
(`fractalColoring.extraColorEnabledFalse` branch): a free-form sum of weighted components,
then shaping curves, then clamping. All inputs are material parameters prefixed
`fractal_coloring_...`:

| Component | Key fields of `sFractalColoring` | Description |
| --- | --- | --- |
| base | `initialColorValue` | constant start of the color value |
| initial condition | `initCondFalse`, `icRadFalse`/`icRadWeight`, `icXYZFalse`/`icFabsFalse`, `xyzC111` | adds |c| (Julia seed radius) and/or weighted sum of `fabs(c.xyz)` |
| orbit trap | `orbitTrapTrue`, `orbitTrapWeight` | `colorMin * orbitTrapWeight` (the classic orbit trap contribution; parameter `matN_fractal_coloring_orbit_trap_true` defaults to true) |
| aux color | `auxColorFalse`, `auxColorWeight`, `auxColorHybridWeight` | `extendedAux.color` and `extendedAux.colorHybrid` (from hybrid transforms) |
| radius | `radFalse`, `radWeight`, `radDiv1e13False`, `radSquaredFalse` | historic `r`-based term |
| radius / DE | `radDivDeFalse`, `radDivDeWeight`, `radDivDE1e13False`, `radDivDeSquaredFalse` | `r / DE` term - **this is the DE-based coloring** available today (no separate eColorFromDEMode exists) |
| xyz bias | `xyzBiasEnabledFalse`, `xyz000`, `xyzFabsFalse`, `xyz{X,Y,Z}SqrdFalse`, `xyzDiv1e13False`, `xyzIterScale` | weighted sum of `z.xyz` (optionally abs/squared), multiplied by `(1 + xyzIterScale * i)` - iteration-dependent |
| iteration add | `iterGroupFalse`, `iterAddScaleTrue`, `iterAddScale`, `iStartValue` | `colorValue += iterAddScale * (i - iStartValue)` - iteration count as additive term |
| iteration scale | `iterScaleFalse`, `iterScale` | `colorValue *= (i - iStartValue) * iterScale + 1.0` |
| add curve | `addEnabledFalse`, `addStartValue`, `addSpread`, `addMax` | asymptotic S-curve `1 - 1/(1 + (v-start)/spread)` above the start value |
| parabola | `parabEnabledFalse`, `parabStartValue`, `parabScale` | quadratic ramp above the start value |
| cosine | `cosEnabledFalse`, `cosStartValue`, `cosPeriod`, `cosAdd` | periodic `(0.5 - 0.5*cos(...))*cosAdd` addition |
| round | `roundEnabledFalse`, `roundScale` | posterizes the value to multiples of `roundScale` |
| clamp | `minColorValue`, `maxColorValue` | hard clamp before conversion `colorIndex = colorValue * 256.0` |

The `globalPaletteFalse` flag gates the shaping curves (add/parabola/cosine/round) in this mode.

## Mapping `colorIndex` to a palette color: `SurfaceColour()`

`src/shader_surface_color.cpp` dispatches on the hit object's `objectType` (from the objects
tree):

- **Primitives** (`objPlane`, `objWater`, `objSphere`, `objBox`, `objRectangle`, `objCircle`,
  `objCone`, `objTorus`, `objCylinder`, `objPrism`, `objEllipsoid`) and unknown types: the flat
  material color `matN_surface_color` (`material->color`).
- **`objNone`**: fully transparent black.
- **`objFractal`** with `matN_use_colors_from_palette == true`: runs a dedicated
  `Compute<fractal::calcModeColouring>` pass over the hit sequence (`input.seqIndex`) to obtain
  `fractOut.colorIndex`, then:

  ```
  nrCol         = fmod(fabs(colorIndex), 248.0 * 256.0)   // kept for compatibility
  colorPosition = fmod(nrCol / 256.0 / 10.0 * coloring_speed + paletteOffset, 1.0)
  colour        = gradientSurface.GetColorFloat(colorPosition, false)
  ```

  If `matN_surface_gradient_enable` is off, `material->color` is used instead of the gradient.
  A hit without a valid sequence (primitives, empty hybrid) is logged once and falls back to the
  first palette entry. `coloring_speed` (`matN_coloring_speed`, default 1.0) acts as the color
  cycle rate, `paletteOffset` (`matN_coloring_palette_offset`, 0..256) shifts the palette; the
  `fmod(..., 1.0)` makes the palette cyclic.

The same `colorPosition` also drives six more gradients, stored in `sGradientsCollection`
(`src/render_worker.hpp`) and consumed later by the shaders:

| Gradient field | Material parameter (string) | Enable flag | Used by |
| --- | --- | --- | --- |
| `gradientSurface` | `matN_surface_color_gradient` | `surface_gradient_enable` | diffuse surface color |
| `gradientSpecular` | `matN_specular_gradient` | `specular_gradient_enable` | `LightShading()` multiplies specular RGB |
| `gradientDiffuse` | `matN_diffuse_gradient` | `diffuse_gradient_enable` | diffuse-texture-like factor in `SpecularHighlight()`, interior opacity, subsurface |
| `gradientLuminosity` | `matN_luminosity_gradient` | `luminosity_gradient_enable` | emissive/luminosity in `ObjectShader()` |
| `gradientRoughness` | `matN_roughness_gradient` | `roughness_gradient_enable` | normal perturbation strength (see [lights doc](02-lights.md)) |
| `gradientReflectance` | `matN_reflectance_gradient` | `reflectance_gradient_enable` | reflection color |
| `gradientTransparency` | `matN_transparency_gradient` | `transparency_gradient_enable` | refraction/transparency color |

The GPU path (`opencl/engines/shader_surface_color.cl`) is a direct mirror; there the gradients
are uploaded as one float4 buffer (`src/opencl_dynamic_data.cpp`, `paletteOffsetSurface` ...
`paletteOffsetTransparency`), each entry `(R/256, G/256, B/256, position)`, and sampled by
`GetColorFromGradient()`. Kernel defines `USE_FRACTAL_COLORING`, `USE_SURFACE_GRADIENT`, etc.
are emitted only for enabled features.

## The gradient/palette model: `cColorGradient`

`src/color_gradient.h/.cpp`:

- Internal data: `QList<sColor>`, where `sColor = { sRGB color; float position in [0..1] }`.
  Lazily sorted copy `sortedColors` is cached (`SortGradient`).
- `GetColor(position, smooth)` / `GetColorFloat(...)`: finds the surrounding pair with
  `PaletteIterator`, then linearly interpolates; with `smooth == true` the blend factor becomes
  `0.5*(1 - cos(delta*PI))` (cosine ease). Current `SurfaceColour()` code always passes
  `smooth = false` (a TODO in the source mentions a smooth mode for gradients).
- `RemoveColor` refuses to drop below two colors; `DeleteAndKeepTwo` resets to first/last.
- `SetGrayscale()` makes every fetched color grayscale.
- Serialization (`GetColorsAsString` / `SetColorsFromString`): space-separated
  `"<pos*10000> <RRGGBBhex>"` pairs, the last color not written because it duplicates the first
  (closed loop). Parsing automatically appends a copy of the first color at position 1.0, so the
  gradient is always cyclic. Example: `0 ff0000 5000 00ff00` means red at 0, green at 0.5, red
  again at 1.0. Since PR #1183 the parser guarantees the class invariant of at least two colors:
  a malformed value that yields fewer (empty string, extra space shifting a color onto an even
  field, single-color value) falls back to the default white pair and logs a qCritical, because
  `Interpolate()`/`InterpolateFloat()`/`GetColorByIndex()` read the pair of neighboring colors and
  went out of bounds on shorter lists before.
- Compatibility: files older than 2.19 stored plain color lists in `..._surface_color_palette`;
  `src/settings_compatibility.cpp` converts them to evenly-spaced gradient strings and renames
  the parameter to `..._surface_color_gradient`. Old global names (`coloring_speed`,
  `coloring_palette_offset`, `fractal_coloring_algorithm`, ...) were prefixed into material 1
  (`mat1_...`) in the same file.

### Editing UI

`qt/gradient_edit_widget.*` (`cGradientEditWidget`) is embedded in `qt/material_editor.ui` for
each of the seven gradients. It draws the gradient strip with draggable color buttons
(`mousePressEvent`/`mouseMoveEvent`) and a context menu offering: add/remove color, set number
of colors, random colors, random colors and positions, brightness up/down, saturation up/down,
invert, hue shift, grab colors from the render, load/save gradient to a text file, clipboard
copy/paste. Gradient files are plain text starting with `[gradient]` (`DecodeGradientFromFile`);
URLs of the form `https://coolors.co/<hex>-<hex>-...` are also accepted as palette definitions.
`ShiftHue()` rotates the whole palette in HSV space.

## Mixing color with textures - the assembly in `ObjectShader()`

There is no blend-mode enum; mixing is fixed multiplicative/lerp logic in
`src/shader_object.cpp` (mirrored by `opencl/engines/shader_object.cl`):

1. Base color: either the Perlin-noise-modulated path (when `perlinNoiseEnable &&
   perlinNoiseColorEnable`: the noise value is used as `colorPosition` into the same
   `gradientSurface`, mixed by `perlin_noise_color_intensity` as `x*intensity + (1-intensity)`,
   with optional inversion), or `SurfaceColour()` multiplied by the color texture
   (`texColor * colorTextureIntensity + (1 - colorTextureIntensity)`).
2. Full surface output:
   `envMapping + (fillLight + AO) * colour + (auxLights + fakeLights) * colour + luminosity`
   (lighting details in [02-lights.md](02-lights.md)).
3. Reflected/refracted rays are blended with the surface result via Fresnel reflectance in
   `cRenderWorker::RayRecursion()` (`src/render_worker.cpp`, ~L1470-1540), scaled by
   `transparencyOfSurface`, reflectance textures/gradients and Perlin reflectance.

`inside_coloring` (`matN_inside_coloring`, `cMaterial::insideColoringEnable`): during the
interior transparency scan (`src/render_worker.cpp` ~L1676) the palette color at each inside
point is fetched through `SurfaceColour()` and multiplied into the transmitted color; the
diffuse gradient can modulate opacity.

## Angle coloring

There is no dedicated "color by angle" mode. The closest equivalents in the current code:

- `fractalColoring_ZDotPoint` - metric is the dot product of the orbit point with the ray start
  vector (angle between orbit position and view direction, used with min-tracking bailout).
- `fractalColoring_Line` / `fractalColoring_Cross` - directional traps defined by a 4D vector.
- Iridescence (`src/shader_iridescence.cpp`) produces a view-angle-dependent HSV rainbow (see
  the lights document).

## HSV support and color correction

- `src/hsv2rgb.h/.cpp` provides `Hsv2rgb(float hue, float sat, float val)`; the GPU twin is
  `opencl/engines/shader_hsv2rgb.cl`. In the renderer it is used for the iridescence rainbow
  and for per-sample hue jitter implementing chromatic aberration in Monte-Carlo DoF
  (`src/render_worker.cpp`, `actualHue` ~L255-380). No general scene-level HSV shift
  (hueShift/saturationShift/valueShift) exists in the current pipeline.
- Final image color correction happens at pixel-save time in `cImage::CalculatePixel(Float)`
  (`src/cimage.cpp` ~L317-390) from `sImageAdjustments` (`src/image_adjustments.h`), filled in
  `sParamRender` constructor from parameters `brightness`, `contrast`, `gamma`, `saturation`,
  `hdr`:
  `pixel *= brightness; pixel = (pixel - 0.5) * contrast + 0.5;` then saturation via
  `V + (RGB - V) * saturation` (V = per-channel max), optional HDR tonemap, gamma LUT,
  anti-banding dithering.

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md)
- [Code architecture](../01-overview/02-code-architecture.md)
- [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Fract file format](../02-parameters-and-files/02-fract-file-format.md)
- [Distance estimator](../03-fractal-core/01-distance-estimator.md)
- [Formula library](../03-fractal-core/02-formula-library.md)
- [Fusions and sequences](../03-fractal-core/03-fusions-and-sequences.md)
- [Custom formulas](../03-fractal-core/05-custom-formulas.md)
- [Object tree](../04-objects/01-object-tree.md)
- [Materials](../04-objects/03-materials.md)
- [Textures](../04-objects/04-textures.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md)
- [Calculation modes](../05-rendering/02-calculation-modes.md)
- [Lights and normals](02-lights.md)
- [AO and GI](03-ao-gi.md)
- [Volumetrics](05-volumetrics.md)
- [Postprocessing](06-postprocessing.md)
