# Calculation modes and performance features

This document covers the knobs that decide **what** is computed per pixel and **how
much effort** is spent: the internal fractal calculation modes, the OpenCL engine
"pipelines", anti-aliasing strategies, adaptive/early-exit optimizations, threading
and the auxiliary single-point calculation modes (distance, slicing) used outside
normal image rendering. All names below were verified in the sources - a few
concepts that exist in other renderers (predictive-corrector marching, super-
resolution upscaling, box-clipping toggles named `useBoxClipping`/`useMargin`) do
**not** exist in this codebase and are called out where relevant.

## Fractal calculation modes (`src/calculation_mode.h`)

`fractal::enumCalculationMode` selects which pass of the fractal iteration is run;
it is the template parameter of `Compute<Mode>` in `src/compute_fractal.cpp` and is
mirrored in OpenCL (`Fractal(..., calcMode...)`, `-DMAX_RAYMARCHING` etc.):

| Value | Name | Purpose |
| --- | --- | --- |
| 0 | `calcModeNormal` | Main distance-estimation pass (returns DE distance / orbit data used for marching). |
| 1 | `calcModeColouring` | Second pass that computes the color index (orbit trap / coloring formula), used by palette coloring and mesh colors. |
| 2 | `calcModeFake_AO` | Fake ambient-occlusion variant of the iteration (defined in the enum; kept for the legacy path - see `old_settings.hpp`). |
| 3 | `calcModeDeltaDE1` | Numerical DE, first pass (radius tracking when analytic DE is unavailable). |
| 4 | `calcModeDeltaDE2` | Numerical DE, second pass (perturbed point). |
| 5 | `calcModeOrbitTrap` | Orbit-trap evaluation (fake lights shapes / coloring). |
| 6 | `calcModeCubeOrbitTrap` | Cube orbit trap (used by texture fractalization, `shader_texture.cpp`, `displacement_map.cpp`). |

There is no `modeDistance` / `modeIntersection` pair in this header. The closest
real-world "intersection mode" is **object-tree box limits** (`limits_enabled` +
`limit_min/limit_max`, compiled as `-DLIMITS_ENABLED`) which boolean-multiply the
scene with a clipping box, and the **slicing** described next.

## Slicing / distance modes of the OpenCL engine (non-image passes)

`cOpenClEngineRenderFractal` can be compiled with `SetParameters(..., meshExportMode)`
or `SetDistanceMode()` instead of an image pipeline; the main engine file then comes
from a different branch of `LoadSourceWithMainEngine()`:

| Mode | Engine file | Semantics |
| --- | --- | --- |
| normal | `fast_engine.cl` / `limited_engine.cl` / `full_engine.cl` | renders pixels into `sClPixel` output buffer. |
| mesh export ("slicing") | `slicer_engine.cl` | for one `sliceIndex`, rasterizes an (sliceHeight x sliceWidth) plane inside `limitMin..limitMax`: writes raw DE distance, iteration count, and optionally color (`-DMESH_EXPORT_COLOR`, second pass with `calcModeColouring`). Consumed by `MarchingCubes` (`src/marchingcubes.cpp`, rolling 2-plane CPU buffer) for PLY/OBJ mesh export and by `src/voxel_export.cpp` for voxel slices. CPU fallback evaluates the same field directly with `CalculateDistance`. |
| distance | `distance_engine.cl` | single-point query kernel: computes the distance from one point to the fractal (plus colorIndex/iterations). Used by trace-behind and UI distance/size measurements when custom formulas make the CPU result unreliable. |

## OpenCL image pipelines (`opencl_mode` parameter)

Application parameter `opencl_mode` (default 3, values
`{"none","fast","limited","full"}`) maps to
`cOpenClEngineRenderFractal::enumClRenderEngineMode {clRenderEngineTypeNone=0, Fast=1,
Limited=2, Full=3}`. There is no parameter named `useImagePipeline`; the engine choice
is exactly this enum. What differs (verified in `CreateListOfIncludes` /
`LoadSourceWithMainEngine` / defines):

| Engine | Kernel source | Compiles shaders | Reflections/refractions | AA & denoiser | Typical use |
| --- | --- | --- | --- | --- | --- |
| none | - | - | - | - | OpenCL branch skipped, CPU renderer used (`cRenderJob::Execute`). |
| fast | `fast_engine.cl` | only minimal surface shading built into the kernel (no `ray_recursion.cl`, no `monte_carlo_dof.cl`, no `shader_*.cl` set); no fractal-coloring module in some build paths | no | no | navigation preview / flight recording; textures are not even loaded (`PrepareData` skips them for fast/limited). |
| limited | `limited_engine.cl` | full shading (surface color, lights, shadows, fog, AO shaders included via `CreateListOfIncludes` when mode != fast) | no recursion (no `ray_recursion.cl`) | limited sample handling | quality/preview middle ground. |
| full | `full_engine.cl` + `-DFULL_ENGINE` | everything, incl. `ray_recursion.cl`, `monte_carlo_dof.cl`, texture buffers, optional image channels (`-DOPTIONAL_IMAGE_CHANNELS`) | yes (`reflections_max`) | yes (AA depth, denoiser, per-pixel statistics) | final stills and animation frames. |

Only the full engine produces per-pixel render statistics and respects
`antialiasingEnabled` (`useAntiAliasing ... && renderEngineMode == clRenderEngineTypeFull`)
and the denoiser (also full-only). Distance/slicer modes skip all shading passes
(`-DDISTANCE_CALCULATION_MODE`, `-DMESH_EXPORT`).

## Anti-aliasing - real options

CPU (`sParamRender` + `render_worker.cpp`):

| Parameter | Range/default | Meaning |
| --- | --- | --- |
| `antialiasing_enabled` | bool, false | master switch. |
| `antialiasing_size` | 1..10, default 2 | regular NxN sub-pixel sample grid per pixel (`repeats *= size*size`), samples averaged. |
| `antialiasing_adaptive` | bool, true | OpenCL-side early stop of AA passes per noise level (see below). |
| `antialiasing_ocl_depth` | 0..5, default 1 | GPU sub-frame depth: sample budget taken from `aaSampleNumberTable` {5, 9, 45, 81, 405, 729} (powers-of-3 grids x 4 corner passes). |

GPU AA runs whole-image passes (`ProcessRenderingLoop` `monteCarloLoop`), each pass
offsetting the pixel centre via the kernel argument `antiAliasingOffset`
(`cOpenClWorkerThread::AddAntiAliasingParameters`); the tile merge uses a running
average `1/monteCarloLoop`, and `antialiasing_adaptive` sets the stop criterion
`noiseTarget = min(400/samples, 50)` with pixel-level masking (converged pixels are
skipped by the `pixelMask`/`pixelSequence` mechanism in `UpdatePixelSequence`).
Monte-Carlo DOF sampling (`DOF_monte_carlo`) provides stochastic jitter in place of
the grid when AA is off. No enum like `eAntialiasingMode {off, 2x2, fast, lowRes,
highRes, random}` exists in the current sources (verified by grep).

## Adaptive quality and precision parameters

| Feature | Parameter(s) | Where applied |
| --- | --- | --- |
| DE threshold (epsilon) | `detail_level`, `DE_thresh`, `constant_DE_threshold` | `CalcDistThresh` (CPU) / `CalcDistThresh` in .cl - hit tolerance per ray sample. |
| DE safety factor | `DE_factor` | step scaling (0.5/0.8 * distThresh margins). |
| Marching step clamps ("adaptive quality") | `advanced_quality` enabling `abs_max/abs_min_marching_step`, `rel_max/rel_min_marching_step`, `detail_size_max/min` | CPU RayMarching + `-DADVANCED_QUALITY` GPU define. |
| Iteration budget | `N`, `minN`, `bailout`, `use_default_bailout`, `max_raymarching_steps` (`-DMAX_RAYMARCHING`) | compute_fractal / kernel defines. |
| Numerical DE method | `delta_DE_method` (`enumDEMethod {preferred, forceDeltaDE, forceAnalytic}`), `delta_DE_function` (`enumDEFunctionType {preferred, linear, logarithmic, pseudoKleinian, josKleinian, custom, maxAxis}`), `deltade_relative_delta`, `linear_DE_offset` | DE computation for formulas without analytic DE. |
| Early exit | `iteration_threshold_mode` (`iterThreshMode`) | skips full DE at distance, changes maxIter semantics (backoff correction in CPU). |
| Interior rendering | `interior_mode` | bigger safety margin (0.8), interior DE handling. |
| Limits (box clipping) | `limits_enabled`, `limit_min`, `limit_max`, `limit_outer_bounding` | box-multiply distance shortcut; **no** separate `useBoxClipping`/`useMargin` toggles exist. |
| Normals quality | `smoothness`, `slow_shading` | normal delta scale / fake-gradient mode (`shader_calculate_normals.cpp`). |
| Per-object detail | `detailLevelMultiplier` (per object, `sDistanceOut` / `sFractalCl`) | scales `distThresh` locally per marching sample. |
| Motion-time adaptation | `ReduceDetail()` (`renderData->reduceDetail = sqrt(lastPercentage)`, min 0.1; flightAnimRecord only) | divides `distThresh` so detail ramps up as the frame matures. |
| OpenCL precision | `opencl_precision` {single, double}, `opencl_use_fast_relaxed_math`, `opencl_disable_build_cache`, `opencl_memory_limit`, `opencl_job_size_multiplier`, `opencl_reserved_gpu_time` | kernel build flags and scheduler sizing (`LoadSourcesAndCompile`, `InitOptimalJob`). |

## Threading, GPU queues and the netrender interplay

- **CPU**: `cRenderer::RenderImage` launches
  `cRenderingConfiguration::GetNumberOfThreads()` (= `limit_CPU_cores`) `QThread`s,
  each running a `cRenderWorker::doWork()` slot that feeds itself lines from the
  shared `cScheduler`; thread priority from `threads_priority`.
- **OpenCL**: one command queue and one `cOpenClWorkerThread` per enabled device
  (`opencl_device_list`, `opencl_device_type`, `opencl_platform` app parameters;
  context per platform in `src/opencl_context.cpp`/`opencl_device.cpp`); tile
  hand-out via `cOpenClScheduler`; result merge via `QtConcurrent::blockingMap`.
  Engines lock/unlock around each phase (`Lock()`, `busyOpenCl`).
- **SSAO**: `cRenderSSAO` (`render_ssao.cpp`) spawns up to `min(threads, height)`
  `cSSAOWorker` threads, each scanning the z-buffer along circle rays for its
  assigned lines (progressive-aware, region/stereo-aware); on the OpenCL path the
  job uses `cOpenClEngineRenderSSAO` instead when memory permits, falling back to
  the CPU workers when it does not (`RenderFractalWithOpenCl`). See
  [AO & GI](../06-visual-effects/03-ao-gi.md).
- **NetRender**: still images are distributed as **lines over the CPU renderer**;
  the OpenCL path does not participate in still-image line sharing (netrender
  signals are wired only in the CPU branch of `cRenderJob::Execute`). Animations
  distribute whole frames and run the local engines as configured
  ([netrender](03-netrender.md)).

## Trace behind (`src/trace_behind.cpp`)

`traceBehindFractal(params, fractals, maxDist, viewVector, startingDepth, resolution,
distanceLimit)` marches strictly along the view vector with the same DE threshold
rules as the renderer (`constant_DEThreshold` honored), stepping by the estimated
distance until a collision-free point is found behind the fractal. It prefers the
OpenCL **distance mode** kernel when `opencl_enabled` and custom formulas are in
use (`SetDistanceMode` + `CalculateDistance(point)` per step), otherwise the CPU
`CalculateDistance`. Consumers: auxiliary-light placement "behind fractal"
(`manipulations.cpp`, rendered-image click handling) - see
[lights](../06-visual-effects/02-lights.md).

## Denoiser (`src/denoiser.cpp`)

`cDenoiser` is a CPU, per-tile image-space filter used inside the OpenCL
`ConcurentProcessTile` merge, only when: MC (`DOF_monte_carlo` or AA passes) is on,
`MC_denoiser_enable` is true, AA grid mode is *not* in use, and engine == full.
Per strength `enumStrength {light, medium, strong, extreme}` it tunes a lens-blur
radius `min(sqrt(noise * noiseMultiplier) + minBlurRadius, maxBlurRadius)` and a
median pass (`maxMedianSize`) weighted by depth and normal buffers
(`preserveGeometry` via `MC_denoiser_preserve_geometry`); samples are collected from
the running `imageFloat` z/normal channels, so it acts as a stochastic-sampling
companion to the pixel-level noise mask. The raw pre-denoise color is kept in the
`not_denoised` optional channel (`MC_denoiser_*` parameters).

## Image scaling helpers (`src/image_scale.cpp`)

Not a super-resolution feature: `ImageScaleComboSelection2Double` maps the preview
scale combo to {auto(0), 4x, 2x, 1x, 0.5x, 0.25x, 0.1x} and `CalcMainImageScale`
picks a fit-to-window factor when scale == 0. Upscaling a rendered image is done by
`cImage` resize paths; the actual quality/perf trade during navigation is the
`temporary_scale` parameter fed into `cRenderJob` as `resolutionReduceFactor`
(smaller image, `detail_level` multiplied by the same factor - see
[pipeline](01-pipeline.md)). No "super-resolution" renderer exists in this tree.

## Stereo pass

`cRenderJob::GetNumberOfRepeatsOfStereoLoop` decides whether the whole execute loop
runs twice (red-cyan with screen-space post effects); `SetupStereoEyes` sets
`stereo_actual_eye`; per-pixel eye selection happens inside the worker via
`cStereo::WhichEye/ModifyImagePoint`. Details in
[stereo](../07-camera/03-stereo.md).

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md)
- [Code architecture](../01-overview/02-code-architecture.md)
- [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Fract file format](../02-parameters-and-files/02-fract-file-format.md)
- [Distance estimator](../03-fractal-core/01-distance-estimator.md),
  [Formula library](../03-fractal-core/02-formula-library.md),
  [Custom formulas](../03-fractal-core/05-custom-formulas.md)
- [Object tree](../04-objects/01-object-tree.md), [Export](../04-objects/05-export.md)
- [Rendering pipeline](01-pipeline.md), [NetRender](03-netrender.md),
  [Non-determinism and comparing renders](04-nondeterminism.md)
- [Lights](../06-visual-effects/02-lights.md), [AO & GI](../06-visual-effects/03-ao-gi.md),
  [DoF](../06-visual-effects/04-dof.md), [Postprocessing](../06-visual-effects/06-postprocessing.md)
- [Camera](../07-camera/01-camera.md), [Stereo](../07-camera/03-stereo.md)
- [Flights](../08-animation/02-flights.md)
- [Preferences](../09-interface/05-preferences.md)
