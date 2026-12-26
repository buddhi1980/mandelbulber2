# Ambient Occlusion and Global Illumination

Mandelbulber 2.x offers three ambient-occlusion algorithms selected by one enum
(`src/ao_modes.h`) and a Monte-Carlo global-illumination path that is wired into the
Monte-Carlo DoF sampler rather than having its own mode enum. AO fast/multi-ray modes run
inside the per-pixel shading (`ObjectShader`), SSAO runs as a separate full-frame post pass,
and GI is a recursive secondary-ray shader enabled only when Monte-Carlo rendering is on.
CPU implementations in `src/` are mirrored 1:1 by `opencl/engines/*.cl` kernels; the GPU
kernel variants are chosen by preprocessor defines collected in
`src/opencl_engine_render_fractal.cpp` (L751-754, L854-886).

## File map

| Area | CPU | OpenCL |
| --- | --- | --- |
| AO mode enum | `src/ao_modes.h` (`params::enumAOMode`) | same values via defines |
| Fast AO | `src/shader_fast_ambient_occlusion.cpp` | `opencl/engines/shader_fast_ambient_occlusion.cl` |
| Multi-ray AO (+ light map) | `src/shader_ambient_occlusion.cpp`, vector prep in `src/render_worker.cpp::PrepareAOVectors` (L604-651) | `opencl/engines/shader_ambient_occlusion.cl`, vectors uploaded by `src/opencl_engine_render_fractal.cpp` (L1092) |
| SSAO post pass | `src/render_ssao.cpp/.h`, `src/ssao_worker.cpp/.h` | `opencl/engines/ssao.cl`, `opencl/ssao_cl.h`, `src/opencl_engine_render_ssao.cpp` |
| AO blending into shading | `src/shader_object.cpp` (L108-125, L208-221) | `opencl/engines/shader_object.cl` (L91-100, L188) |
| Global illumination | `src/shader_global_illumination.cpp` (`cRenderWorker::GlobalIlumination`, sic) | `opencl/engines/shader_global_illumination.cl` |
| GI call site | `src/render_worker.cpp` (L1444-1452, L366-368, L517) | `opencl/engines/ray_recursion.cl` (L871-874) |
| GI export channel | `src/cimage.hpp` (`globalIllumination` buffer, `PutPixelGlobalIllumination`) | `IMAGE_CONTENT_GLOBAL_ILLUMINATION` in `src/file_image.cpp` |
| UI | `qt/dock_effects.*` (Effects dock) | nebula/engine options in `qt/dock_rendering_engine.*` |

## AO modes - `params::enumAOMode`

Defined in `src/ao_modes.h` (L40-45). There is **no** `eAOMode` in `src/fractal_enums.h`;
the enum lives in the dedicated header. There are **no** voxel-based and no separate
"light AO" modes: the light-map behaviour is part of mode 1 (the UI calls it
"Multiple rays with light map", `qt/dock_effects.ui` combo items: Fast /
Multiple rays with light map / Screen space).

| Value | Name | UI label | Algorithm |
| --- | --- | --- | --- |
| 0 | `AOModeFast` | Fast | Single-direction DE scan along the normal (Iñigo Quilez integral approximation) |
| 1 | `AOModeMultipleRays` | Multiple rays with light map | Hemisphere of ray-marched directions, tinted by a light-map texture |
| 2 | `AOModeScreenSpace` | Screen space (SSAO) | Post pass reading only the image z-buffer, no distance estimator calls |

Default mode is `AOModeScreenSpace` (`src/initparameters.cpp` L222); the whole effect is
off by default (`ambient_occlusion_enabled false`, L220). The dock tooltip and
`qt/dock_effects.cpp::slotChangedEnableMCDOF` warn that SSAO must not be combined with
Monte-Carlo DoF (and the code unchecks the AO group in that case).

## AO parameters

From `src/initparameters.cpp` L217-225 (keys used verbatim in `.fract` files):

| Parameter key | Default | Range | Meaning |
| --- | --- | --- | --- |
| `ambient_occlusion_enabled` | false | - | Master switch |
| `ambient_occlusion_mode` | 2 | 0..2 | Enum above |
| `ambient_occlusion` | 1.0 | 0..1e15 | Intensity multiplier `ambientOcclusion` |
| `ambient_occlusion_quality` | 4 | 1..10 | Sample-count driver (see per mode) |
| `ambient_occlusion_fast_tune` | 1.0 | 1e-5..1e5 | Darkening scale in fast mode (`params->ambientOcclusionFastTune`) |
| `ambient_occlusion_color` | white | sRGB | Tint of the AO contribution (all modes) |
| `SSAO_random_mode` | false | - | Stochastic angles/radii for SSAO |
| `ao_light_map_rotation` | `(0, 0, 0)` | -180..180 per axis | Rotation of the light-map coordinate system. Registered as a **`CVector3`** (`addParam(CVector3, …, morphAkimaAngle)`, `src/initparameters.cpp`), matching the three UI spin boxes (`spinboxd3_ao_light_map_rotation_x/y/z`, `qt/dock_effects.ui`) and the `Get<CVector3>` read in `src/fractparams.cpp`. All three axes now survive a save/load cycle. This 3-axis fix was PR #1160 (issue #763), now merged. The rotated hemisphere directions are pre-computed on CPU in `cRenderWorker::PrepareAOVectors()` and uploaded to the GPU, so the fix affects the OpenCL light-map render too even though no `.cl` file changed |
| `file_lightmap` | `textures/lightmap.jpg` | - | AO light map used by multiple-rays mode |

There is **no** explicit AO "distance" or "self-shadowing" parameter: the march range is
derived from the pixel footprint (`end_dist = delta / resolution` in
`shader_ambient_occlusion.cpp` L45-46) and self-occlusion is inherent to the scan.

### Fast AO (`shader_fast_ambient_occlusion.cpp`)

Quilesz-style approximation: for `i = 1 .. quality*quality-1` sample the DE at
`point + normal * (i*delta*i)`; the contribution is `2^-i * (scan - fastTune*dist)/distThresh`,
summed into `aoTemp`; final `ao = clamp(1 - 0.2*aoTemp, 0, 1)`. Grayscale, cheap
(quality² DE evaluations), least accurate; `ambientOcclusionFastTune` trades between
"distance reading" (1.0) and stronger darkening (larger values). GPU kernel is the same loop
(`shader_fast_ambient_occlusion.cl`), active with `-DAO_MODE_FAST`.

### Multiple rays with light map (`shader_ambient_occlusion.cpp`)

`cRenderWorker::PrepareAOVectors()` (render_worker.cpp L604-651) pre-computes up to 10 000
sample directions: a quasi-uniform hemisphere (polar -49..+49 deg, azimuth step divided by
cos), each rotated by the light-map rotation matrix, each colored by the texel of
`data->textures.lightmapTexture` at the mapped UV; near-black directions are pruned.
Per surface point, every direction is ray-marched from `distThresh` to `delta/resolution`;
`shadowTemp` decreases linearly along the ray and, if `iteration_fog_enable`, partially by
`IterOpacity` of the missed distance (fog shadows into AO, L85-89). Result is RGB (the
light-map color per direction). With `DOF_monte_carlo` the shader uses **one random vector
per sample** instead of summing all (L52-57, `#ifdef MONTE_CARLO` in the .cl), letting the
progressive DoF passes accumulate the hemisphere instead.

### SSAO (`ssao_worker.cpp`, `ssao.cl`)

A pure image-space pass over the finished render: for each pixel with a finite z-buffer
value, `quality` angles are scanned (CPU `cSSAOWorker::doWork`; `quality =
ambientOcclusionQuality^2`, min 3 - `render_ssao.cpp` L113-115, `opencl_engine_render_ssao.cpp`
L86-87) along a quadratic spiral `r*r*scaleFactor` in screen pixels; for each angle the
maximum slope `diff = -dz/dr` of the underlying depth surface gives a horizon angle, and the
openness is `-maxAngle/pi + 0.5`. `SSAO_random_mode` jitters angles and radial steps to remove
concentric artefacts (progressive sampling; on CPU `quality` is also shrunk with
`sqrt(1/(2*progressive))`, render_ssao.cpp L104-112).

The computed openness is **added** to the post-image, i.e. exposed pixels receive more ambient
color while occluded crevices stay dark (identical formulas CPU/GPU, `ssao_worker.cpp`
L240-250 and `opencl_engine_render_ssao.cpp` L281-303):

```
shadeFactor = totalAmbient/256 * ambientOcclusion * (1 - pixelOpacity)
postImage  += color * shadeFactor * ambientOcclusionColor
```

It runs on the full-resolution image (per stereo eye in left/right modes) after the main
render, never inside the ray shader.

## Blending into the surface shader

CPU (`shader_object.cpp` L108-125, L208-215): `ambient2 = ambient * intensity * aoColor`,
added to the fill light before multiplying the surface colour:
`out = env + (fillLight + ambient2)*colour + (auxLights + fakeLights)*colour + luminosity`.
GPU (`shader_object.cl` L91-100, L188): `AO *= intensity * aoColor;` then
`color = surfaceColor * (fillLight + auxLights + fakeLights + AO) + envMapping + specular`.
Both scale the AO by the same two parameters.

## Global illumination

There is **no `eGIMode` enum**. GI is one algorithm - a Monte-Carlo secondary-ray shader -
gated by checkboxes (`src/shader_global_illumination.cpp`, GPU `shader_global_illumination.cl`):

- **Activation.** CPU: only when `DOF_monte_carlo` **and** `DOF_MC_global_illumination` are
  both true (`render_worker.cpp` L1444). GPU: defines `MONTE_CARLO` +
  `MONTE_CARLO_DOF_GLOBAL_ILLUMINATION` (`opencl_engine_render_fractal.cpp` L854-866, call
  in `ray_recursion.cl` L869-875). GI therefore inherits its sample count from the DoF
  Monte-Carlo loop (`DOF_samples`, early termination by `DOF_min_samples`/`DOF_max_noise`) -
  there is no separate `giPathSamples` parameter.
- **Algorithm per bounce** (`GlobalIlumination(input, objectColor, volumetricMode)`):
  one random direction = surface normal + random vector (each component in -1.2..1.2),
  normalized; ray-marched to `viewDistanceMax` recording a step buffer; on hit the full
  `ObjectShader` (textures, perlin, lighting) is evaluated for the hit surface and its
  colour modulates the incoming energy; on miss the `BackgroundShader` contributes. The
  loop runs `reflectionsMax` iterations in surface mode (2 in volumetric mode), so per GI
  sample up to `reflectionsMax` nested shading evaluations can occur.
- **Energy control.** Each bounce result is clamped to `MC_GI_radiance_limit` (default 10,
  range 0.001..1e10) and weighted by `(1 - accumulated opacity)`; the recursion stops when
  opacity exceeds 1 or a background was found.
- **Volume interaction.** `MC_global_illumination_volumetric` makes each GI bounce pass
  through `VolumetricShader` (fog between bounce hits, CPU L189-192, GPU
  `#if defined(MC_GI_VOLUMETRIC)`); `MC_fog_illumination` does the opposite - injects GI
  light into the main volumetric fog pass (`shader_volumetric.cpp` L474-482) and disables
  the per-bounce volumetric integration. The UI makes the two mutually exclusive
  (`qt/dock_effects.cpp` `slotChangedEnableGIVolumetric/slotChangedEnableGIFog`).
- **Reflectance bounce tint.** GPU-only: with `MC_GI_use_reflectance` the bounce energy is
  tinted by the hit material `reflectance`/`reflections_color`
  (`shader_global_illumination.cl` L67-70, L217-221, L243-245).
- **GI output channel.** The GI contribution per pixel is stored separately
  (`recursionOut.outGlobalIllumination`, averaged with the DoF samples,
  `render_worker.cpp` L366-368, L517) and can be exported with `gi_channel_enabled`
  (+ `gi_channel_quality`, `gi_channel_postfix "_gi"`, `src/initparameters.cpp` L585-617;
  content type `IMAGE_CONTENT_GLOBAL_ILLUMINATION` in the image savers).
- **AO output channel (PR #1162, merged 2026-12-25 as 1b76ffa4e).** The PR adds
  `ao_channel_enabled/quality/postfix` and content type `IMAGE_CONTENT_AMBIENT_OCCLUSION`,
  capturing the raw AO factor before the `ambient_occlusion` intensity and
  `ambient_occlusion_color` multipliers: taken in `ObjectShader` for fast/multi-ray modes
  (CPU `shader_object.cpp`, GPU `shader_object.cl`), written by the SSAO post pass in
  screen-space mode (`ssao_worker.cpp`, `opencl_engine_render_ssao.cpp`; background pixels
  forced to 1.0), averaged over AA/MC repeats like the GI channel. Note when inspecting
  the result: in multiple-rays mode the "raw" AO is already **tinted by the light map**
  (`AOVectorsAround[].color` sampled from `file_lightmap`, default `textures/lightmap.jpg`
  - see `PrepareAOVectors`), so the channel is colored, not grayscale; fast and
  screen-space modes produce neutral channels. Verified on Linux CPU and OpenCL: the main
  image is unchanged within run-to-run noise, the GPU channel matches the CPU one
  (correlation ~1.0), all-1.0 when AO is disabled.

## GI-adjacent approximations

"Fast GI" as such does not exist. The cheap approximations that fill that role are:
fake orbit-trap lights ([Lights](02-lights.md)), environment mapping
(`env_mapping_enable`, `file_envmap`), the AO light map (colored ambient from a texture),
and emissive luminosity feeding the GI bounces. See [Materials](../04-objects/03-materials.md).

## What does *not* exist in this codebase

- **Voxel / irradiance-cache AO** - the only voxel code is marching-cubes mesh export
  (`src/marchingcubes.cpp`), unrelated to shading.
- **Subsurface scattering shader** - the material flag `subsurface_scattering`
  (`src/material.h` L184) only lets shadow rays pass through the object
  (`shader_aux_shadow.cpp` ~L135 `goThrough`), i.e. "translucent shadows".
  `iridescence_subsurface_thickness` belongs to the thin-film iridescence model, not SSS.
- **Caustics** - no caustics path exists. The word appears only as the default projection
  texture file name `water_caustics.jpg` for lights (`src/initparameters.cpp` L1975-1977);
  that is a gobo/cookie texture, not caustics.
- **Path tracing** - there is no unbiased integrator; the MC GI described above is a
  one-sample-per-bounce approximation tied to the DoF sampling loop.

## Performance implications

| Feature | Cost driver | When paid |
| --- | --- | --- |
| Fast AO | ~quality² DE evaluations per shaded surface | during main render |
| Multiple rays AO | AOVectorsCount (up to 10 000, light-map pruned) ray marches to pixel-size distance | during main render; with MC DoF reduced to 1 vector/sample |
| SSAO | quality² screen rays per pixel, image only | extra full-resolution post pass (cheap per ray - no DE) |
| GI | DOF_samples x reflectionsMax full secondary-shading events (each with its own AO/fog/shadows) | inside the MC render loop; dominant cost |
| MC GI volumetric | volumetric march per bounce | multiplies GI cost |

Rough guidance from the code defaults: keep `reflections_max` low (default 5), radiance
limit near 10, and expect MC GI to multiply DoF render time; SSAO is the only AO mode that
does not slow the primary ray shader. The AGENTS-tested examples note (scenes with
`DOF_monte_carlo true` render dramatically slower) applies equally to GI since GI cannot be
enabled without it. Post-pass re-runs without re-rendering are available via the
"Update post effects" button (`qt/dock_effects.cpp` -> `cRenderJob::RefreshPostEffects()`).

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md)
- [Code architecture](../01-overview/02-code-architecture.md)
- [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md)
- [Calculation modes](../05-rendering/02-calculation-modes.md)
- [Coloring](01-coloring.md)
- [Lights](02-lights.md)
- [Depth of field](04-dof.md)
- [Volumetrics](05-volumetrics.md)
- [Post-processing](06-postprocessing.md)
- [Materials](../04-objects/03-materials.md)
- [Docks](../09-interface/02-docks.md)
