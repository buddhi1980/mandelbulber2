# Rendering pipeline (settings -> image file)

This document follows one still render from the moment the user presses RENDER
until pixels are written to a PNG/JPG/JXL file on disk. Mandelbulber has two
parallel execution back-ends - the CPU renderer (`cRenderer` +
`cRenderWorker` threads) and the OpenCL renderer (`cOpenClEngineRenderFractal`
+ `cOpenClWorkerThread`) - but both share the same job setup (`cRenderJob`,
`sRenderData`, `sParamRender`) and the same output object (`cImage`). Note:
there is no `sImageSettings` / `eImagePipeline` type in the current sources;
the real carriers of render state are the structures listed below.

## Main data structures

| Structure | File | Role |
| --- | --- | --- |
| `sParamRender` | `src/fractparams.hpp` | Flat, strongly-typed snapshot of all scene/render parameters, built by its constructor from the `cParameterContainer` (and optionally filling `objectData` / object-tree nodes). Contains quality knobs (`N`, `minN`, `bailout`, `detailLevel`, `DEThresh`, `DEFactor`, `maxRaymarchingSteps`, `advancedQuality` + `absMin/absMax/relMin/relMaxMarchingStep`, `constantDEThreshold`, `iterThreshMode`, `interiorMode`), camera fields (`camera`, `target`, `topVector`, `fov`, `perspectiveType`, `viewDistanceMax/Min`, `resolution` = 1/height), AA/DOF fields (`antialiasingEnabled/Size/OclDepth/Adaptive`, `DOFEnabled`, `DOFMonteCarlo`, `DOFSamples/MinSamples/MaxNoise`), lighting/volumetrics/material booleans and `sImageAdjustments`. |
| `sRenderData` | `src/render_data.hpp` | Per-job scene bundle shared by all workers: `rendererID`, `screenRegion`/`imageRegion`, `sTextures` (background/envmap/lightmap), `cLights`, `stopRequest` pointer, `reduceDetail`, `cStatistics`, `netRenderStartingPositions`, `cRenderingConfiguration`, `std::vector<cMaterial> materials`, `std::vector<cObjectData> objectData`, `cStereo`, object-tree `nodesDataForRendering`, `cHybridFractalSequences`, `settingsFile`; `ValidateObjects()` repairs bad material indices. |
| `sShaderInputData` | `src/render_worker.hpp` (private to `cRenderWorker`) | Per-hit shading bundle: `point`, `normal`, `viewVector`, `distThresh`, `depth`, `stepCount`/`stepBuff` (ray-marching history used by volumetric shaders), `objectId`, `seqIndex` (-1 = no fractal sequence, e.g. primitives), `transformedPoint`/`hasTransformedPoint` (object-tree local coordinates), `invertMode`, `material`, pre-sampled texture values (`texColor`, `texDiffuse`, `texLuminosity`, `texReflectance`, `texTransparency`, `texTransparencyAlpha`), `perlinNoise`. |
| `cImage` | `src/cimage.hpp/.cpp` | Multi-layer thread-safe image: `postImageFloat` (float HDR layer, written by workers), `image16`/`image8` (display), `zBuffer`, `alphaBuffer8/16`, `opacityBuffer`, `colourBuffer` (material-index channel) plus optional float channels (normal, normalWorld, specular, diffuse, world, shadows, globalIllumination, notDenoised) enabled through `sImageOptional`. |

## Job creation and lifecycle (cRenderJob)

`cRenderJob` (`src/render_job.hpp/.cpp`) is the coordinator for one rendering
task (still image or one animation frame):

- **Creation** - `new cRenderJob(params, fractal, image, resolutionReduceFactor, &stopRequest, widget)`.
  It deep-copies the parameter containers so later UI edits do not corrupt a running render.
  Static members count active jobs (`runningJobs`, `busyOpenCl`) so callers can detect a busy engine.
- **`Init(mode, config)`** - mode is `still | keyframeAnim | flightAnim | flightAnimRecord`;
  `config` is a `cRenderingConfiguration` (image refresh, progressive render, netrender,
  max render time, etc.). `Init` fixes the final image resolution (including the
  `resolutionReduceFactor` scaling for previews via `ApplyResolutionReduction()`),
  allocates the `cImage` (with optional channels from `*_enabled` parameters), creates
  `sRenderData`, wires netrender job-sending signals, and blocks the image.
- **`Execute()` / `slotExecute()`** - builds scene data:
  `PrepareData()` loads textures (`file_background`, `file_envmap`, `file_lightmap`;
  skipped entirely when the OpenCL engine is `fast` or `limited`) and materials
  (`CreateMaterialsVector`), then the object tree is converted to
  `nodesDataForRendering`, `sParamRender` and `cHybridFractalSequences` are built,
  lights (`cLights::Set`) prepare shadow data, and finally the CPU `cRenderer`
  is run or the OpenCL engine sequence is executed. Textures may also be taken
  from the netrender cache (`GetTexture`) when running as a client.
- **Completion / stop / abort** - the job never kills threads; every loop polls
  `renderData->stopRequest` (owned by `cInterface`) and `systemData.globalStopRequest`.
  `cRenderJob` emits `finished()`, `updateProgressAndStatus()`, `updateStatistics()`,
  `updateImage()`, `fullyRendered()`/`signalTotalRenderTime()`, and the destructor
  releases the netrender lock. On stop, partial pixels already in `cImage` are kept
  (see `cRenderer::TerminateRendering`).

## Decomposition: lines on CPU, tiles on GPU

### CPU path (`cScheduler` + `cRenderer`)

- The image is divided into **horizontal 1-pixel-high lines**
  (`src/scheduler.cpp`); `cScheduler::InitFirstLine` seeds each thread at an evenly
  spread `startLine` (or the netrender-assigned position). `NextLine()` walks lines
  sequentially, but when a line was already claimed (`ShouldIBreak`) the thread jumps
  to the middle of the biggest free gap (`FindBiggestGap`).
  Line numbers arriving from netrender peers (RENDER/DATA/SETUP messages) are raw
  indexes into the scheduler's per-line arrays, so since PR #1185 all three entry
  points (`UpdateDoneLines`, `MarkReceivedLines`, `InitFirstLine`) first validate them
  with `cScheduler::IsLineInRange` (`startLine <= line < endLine`, out-of-range
  numbers are logged via `qCritical` and dropped), and `cRenderWorker::doWork` treats
  `screenRegion.y2` as the exclusive bound it is (`ys >= y2` skips). Covered by the
  `Test::schedulerLineNumberBounds()` testcase.
- **Progressive rendering**: `cRenderer::InitProgresiveSteps()` derives a step
  (power of two, max 16) from the image size; each worker samples every `progressive`-th
  line/pixel in a staggered pattern, then `cScheduler::ProgressiveNextStep()` halves the
  step and repeats until full coverage. Progressive mode is disabled when netrender is used.
- Worker count = `cRenderingConfiguration::GetNumberOfThreads()` =
  `systemData.numberOfThreads`, filled from the app parameter `limit_CPU_cores`
  (`interface.cpp`, `system.cpp`). One `QThread` + one `cRenderWorker` per core,
  priority from `threads_priority`.
- The main thread polls the scheduler: progress bar and statistics are refreshed at
  most every second (`timerProgressRefresh`), finished lines are collected
  (`GetLastRenderedLines`) and passed to `UpdateImageDuringRendering()` ->
  `cImage::CompileImage(list)` + `ConvertTo8bitCharFromList` + `UpdatePreview(list)`;
  the next refresh delay is computed from `GetRefreshRate()`, clamped to >= 100 ms
  (>= 500 ms when netrender is on).

### OpenCL path (tiles)

`cOpenClEngineRenderFractal::RenderMulti()` (`src/opencl_engine_render_fractal.cpp`):

- The image is cut into **rectangular tiles** of `optimalJob.stepSizeX x stepSizeY`
  (computed from the device work-group size and the `opencl_job_size_multiplier`
  application parameter in `InitOptimalJob`), giving `gridWidth x gridHeight` tiles.
- Tile order: `calculateOptimalTileSequence()` sorts grid cells by distance from the
  image centre (ties broken clockwise) - a growing-ellipse schedule so previews fill
  from the middle outward.
- One `cOpenClWorkerThread` **per enabled OpenCL device**, each with its own command
  queue/kernel; workers pull tiles from a shared `cOpenClScheduler` (reserved/done
  bookkeeping per Monte-Carlo iteration) and push tile results into an output queue
  (throttled at ~200 pending tiles).
- The main thread batches up to 100 finished tiles and post-processes them in
  parallel with `QtConcurrent::blockingMap(ConcurentProcessTile)`: blending samples
  (running average `1/loopCounter`), noise estimation per tile, denoiser updates,
  optional-channel merging and `cImage::PutPixel*`; then `PeriodicRefreshOfTiles()`
  compiles just the dirty rectangles.
- The `monteCarloLoop` outer iteration is also how GPU anti-aliasing works (see below).

## Per-pixel path

### Ray generation

`cRenderWorker::doWork()` (CPU) and the kernel entry in `opencl/engines/full_engine.cl`
mirror each other:

1. Screen point -> normalized image coordinates via `data->screenRegion.transpose(data->imageRegion, ...)`;
   `imageRegion` is `(-0.5, 0.5)` (flipped vertically unless `legacy_coordinate_system`).
2. Aspect ratio applied; stereo mapping (`cStereo::ModifyImagePoint`, `WhichEye`) for
   anaglyph/sbs; hemisphere cut check for full-dome (`perspFishEyeCut`).
3. `CalculateViewVector()` (`src/projection_3d.cpp`, GPU `projection_3d.cl`) maps the
   2D point to a ray direction per projection type; camera orientation comes from
   `cCameraTarget` (`PrepareMainVectors`), then `mRot` rotates the vector to world space.

| Projection (`perspective_type`) | enum | Formula |
| --- | --- | --- |
| 3-point perspective | `perspThreePoint` (0, default) | x = u * fov, y = 1, z = v * fov, normalized |
| Fish-eye | `perspFishEye` (1) | spherical: sin(r*fov)/cos(r*fov) mapping |
| Equirectangular | `perspEquirectangular` (2) | longitude/latitude mapping, 2:1 aspect |
| Fish-eye cut (full dome) | `perspFishEyeCut` (3) | fish-eye with pixels beyond 90 deg skipped |

### Ray marching (sphere tracing)

`cRenderWorker::RayMarching()` is plain adaptive sphere tracing - there is **no
predictive-corrector option** in the current code (verified by grep):

- Step: `dist = CalculateDistance(...)`; `step = (dist - 0.5*distThresh) * DEFactor`
  (0.8*distThresh margin in `interiorMode`), multiplied by a small random jitter;
  advanced-quality clamps apply (`absMin/absMaxMarchingStep`,
  `relMin/relMaxMarchingStep * distThresh`); otherwise step <= 3.0.
- Epsilon / hit threshold: `distThresh = CalcDistThresh(point)` from
  `resolution`, `fov`, `detailLevel`, camera distance (or constant `DE_thresh` when
  `constantDEThreshold`), clamped to `[detailSizeMin, detailSizeMax]` in advanced
  quality; scaled by `reduceDetail` (flight-recording) and the per-object
  `detailLevelMultiplier`.
- Bailout: hit when `dist < distThresh` (missed-DE counter when `dist < 0.1*distThresh`);
  give up after `maxRaymarchingSteps` or when `scan > maxScan`
  (`viewDistanceMax`); dead-computation detection (NaN or stationary point) counts as hit.
- Refinement: after a hit, a **binary search** (<= 30 halvings) tightens the point to
  `distThresh * (1 - 0.001*detailLevel)` accuracy. In `iterThreshMode` the hit point is
  pushed back by `distThresh` to avoid maxIter noise.
- Every step is recorded in `sStep stepBuff` (point, step, distance, iters, distThresh)
  for volumetric shaders; iteration histogram and step-count histograms are updated in
  `cStatistics`.
- Inside the march, `CalculateDistance` walks the objects tree (booleans, transforms,
  primitives) and `Compute<enumCalculationMode>` runs the actual DE (see
  [distance estimator](../03-fractal-core/01-distance-estimator.md)); the OpenCL twin is
  `opencl/engines/calculate_distance.cl` called from `ray_recursion.cl`'s `RayMarching`.

### Secondary rays

`RayRecursion()` (CPU) / `ray_recursion.cl` (GPU) implement reflection and refraction
bounces with an **explicit stack** (`rayStack`, `enumRayBranch`: reflection -> refraction -> done),
limited by `reflectionsMax` (parameter `reflections_max`, forced to 0 when
`raytraced_reflections` is off). Fresnel reflectance blends the two branches;
total internal reflection flips `invertMode`. Per-bounce shaders: shadow rays
(`AuxShadow` / `shader_aux_shadow.cl`), glossy/rough reflection perturbation via
material roughness and normal maps (`IridescenceShader`, `RoughnessTexture`,
`NormalMapShader`), and Monte-Carlo GI (`GlobalIlumination`) when
`MC_GI_*` options are on.

### Shading pass order (CPU `ObjectShader` -> GPU `shader_object.cl`)

1. Surface color (`SurfaceColour`: palette gradients + fractal coloring + texture maps).
2. Ambient occlusion (fast mode / multi-ray mode; screen-space AO is deferred, see below).
3. Auxiliary lights: diffuse shading, specular (blinn/corrected-Phong/combined modes),
   soft shadows (MC jitter), clouds/fog shadow casting.
4. Fake lights (orbit-trap based, `FakeLights`).
5. Volumetrics along the step buffer: `VolumetricShader` combines distance fog,
   iteration fog and clouds (`IterOpacity`, `CloudOpacity`, `DistanceFogOpacity`),
   rayleigh scattering and volumetric GI.
6. Background (`BackgroundShader`) for miss rays; glow accumulation.
7. Fresnel blending of reflection/refraction stack results.

### Accumulation and AA

- CPU: `repeats` = stereo repeats x (DOF samples if MC) x `antialiasingSize^2` if
  `antialiasingEnabled` (regular sub-pixel grid offsets, random jitter when only MC
  is used). MC sampling stops early when the running noise estimate falls below
  `DOF_max_noise` after `DOF_min_samples` (`MonteCarloDOFNoiseEstimation`).
- OpenCL (full engine only): `antialiasing_ocl_depth` selects a sample budget of
  5/9/45/81/405/729 (`aaSampleNumberTable`), applied as 3^d sub-pixel grid offsets
  via the kernel argument `antiAliasingOffset`; `antialiasing_adaptive` sets a noise
  target `min(400/samples, 50)` so quiet pixels stop early; results accumulate as a
  running average in `ConcurentProcessTile`/`MCMixColor`.

## Image assembly and final compositing

Workers write to `postImageFloat` plus depth/alpha/opacity/colour channels. After the
main pass:

1. Screen image: `cImage::CompileImage()` maps `postImageFloat` -> `image16` through
   `CalculatePixel()`, which applies `sImageAdjustments` (brightness, contrast,
   saturation, HDR tonemap `tanh`, user gamma via a 65536-entry LUT). The same chain
   exists in float form (`CalculatePixelFloat`) for float savers.
2. Post passes run after the main loop and write into the float buffer:
   SSAO when `ambient_occlusion_mode == AOModeScreenSpace` (CPU:
   `cRenderSSAO`/`cSSAOWorker`; GPU: `opencl_engine_render_ssao`), classic DOF
   (`cPostRenderingDOF`, GPU two-phase engine), HDR blur (`cPostEffectHdrBlur`,
   GPU `opencl_engine_render_post_filter`, `enumPostEffectType {hdrBlur, chromaticAberration}`).
3. `ConvertTo8bitChar()` + `UpdatePreview()` refresh the widget. The Histogram dock
   consumes `updateStatistics` (iteration/step-count histograms, noise, missed-DE %);
   the Image-adjustments dock edits `sImageAdjustments` live. See
   [postprocessing](../06-visual-effects/06-postprocessing.md).

## Output formats and save flow

`src/file_image.*` defines a factory `ImageFileSave::create(filename, fileType, image, imageConfig)`
over per-format savers (`ImageFileSavePNG/JPG/TIFF/JXL/HDR/EXR`). Supported
`enumImageFileType`: **PNG=0, JPG=1, EXR=2, TIFF=3, JXL=4, HDR=5** (no WEBP in this tree).
`SaveImage()` (`src/files.cpp`) iterates the **content channels** -
`color, alpha, zbuffer, normal, specular, diffuse, world, normalWorld, shadow_channel,
gi_channel, not_denoised_channel, without_dof_channel, ao_channel` - each with a quality of
**8/16/32 bit/channel** (`enumImageChannelQualityType`) and a filename postfix, driven by
app parameters like `color_enabled`, `zbuffer_quality`, `normal_postfix`. Caution when
hand-editing a `.fract`: the quality parameters store the **enum value 0/1/2**, not the
literal 8/16/32 - an out-of-range number silently falls into the 8-bit writer branch while
TIFF still declares float samples, yielding an all-black channel file (verified while
testing PR #1162; pre-existing behavior, not channel-specific). Unlike the float-map
channels, `without_dof_channel` is an RGB(+alpha) colour image: the savers reuse the colour
channel code on a temporary image compiled from `cImage` pre-DoF buffers
(`CreateImageWithoutDof()`); EXR writes it as a `nodof.R/G/B` layer, HDR as its own file
(PR #1146). **With Monte-Carlo DoF the optional channels are averaged over the MC passes, exactly
like the main colour image** - they are not written from a single sample any more, which was the
noise reported in issue #956 (`b733ac46e`, "Corrected rendering/saving of optional image channels in
MC mode"). Channels that are still *not* offered, despite being requested in the same thread:
dedicated volumetric, orbit-trap, reflection, emission and fog maps (`ImageFileSave::ImageChannelNames()`
stops at `ao_channel`; the AO image channel was added by PR #1162, merged 2026-12-25 as
1b76ffa4e - tested on Linux CPU + OpenCL, details in
[AO output channel](../06-visual-effects/03-ao-gi.md) - and the
`gi_channel` pass remains the closest thing to a full lighting decomposition). Format-specific
notes: PNG via custom libpng writer (`png_calls.c`, 8/16-bit, optional alpha,
`png_compression_level`, `append_alpha_png`, `linear_colorspace`), JPG via Qt
(`jpeg_quality`), EXR via OpenEXR (float), TIFF via libtiff (32 bit = float,
values above 1 are kept as in EXR, always with the user gamma), JXL via libjxl with
`jxl_hdr_mode` (SDR / float / PQ) and HDR = Radiance RGBE. Saving is chunked
(`SAVE_CHUNK_SIZE = 64` rows) with progress signals.

The GUI path is `RenderWindow::slotMenuSaveImage...` -> `cImageSaveDialog`
(`qt/image_save_dialog.*`), which embeds the channel/quality panel into a
`QFileDialog`; on accept it synchronizes those settings into `gPar` (they are
application settings, not .fract settings) and calls `SaveImage()`.
`cInterface::slotAutoSaveImage` auto-saves a PNG after very long renders (> 600 s,
parameter `save_settings_with_image` adds a .fract). CLI headless uses the same
savers (`--format` values like `png16`, `png16alpha`).

### Periodic intermediate-image autosave (PR #1152)

Separate from all the "autosave" mechanisms above, a still render can periodically write the
image completed so far, driven by the app parameter `render_autosave_interval_minutes`
(0-10000, default 0 = off; Preferences > General, see
[09-interface/05-preferences.md](../09-interface/05-preferences.md)). The interval is passed to
the renderer through `cRenderingConfiguration::SetAutosave(fileName, fileType, intervalMs)`
(`GetAutosave*`/`UseAutosave` accessors); in headless mode `cHeadless::RenderStillImage` sets it
to `<output_name>_autosave.<ext>` next to the `-o` target, in the GUI `cInterface::StartRender`
to `<default_image_path>/<settings_name>_autosave.png` (`render_autosave.png` when no settings
file is loaded). Each save overwrites the file and it is kept after the render finishes.
- **CPU** (`render_image.cpp`, `cRenderer::AutosaveImage`): a `QElapsedTimer` check in the
  scheduler wait-loop; with refresh-rendered-lines on the image is already compiled, otherwise
  lines finished since the last save are compiled via `NullPostEffect` + `CompileImage`. Only
  fully finished lines are ever written (same rule as preview refresh), so an autosave is
  pixel-identical to the final image in its finished region and black elsewhere.
- **OpenCL** (`opencl_engine_render_fractal.cpp`, `RenderMulti`): the same check after
  `blockingMap`; tiles are merged into the image only in that thread, so every tile in an
  autosave is atomic (fully rendered or absent).
- **Not covered**: animations, the render queue, NetRender clients, nebula mode and post-effect
  stages. With `--format png16` the autosave extension is mapped to `.png` but the data is still
  written 16-bit (depth comes from the image/quality settings, not the file name). The
  "Intermediate image saved" log line goes to the log file, not to stdout in `-n` mode.

## Special modes

- **Preview / fast render** - `cRenderJob` constructor takes `resolutionReduceFactor`
  (from `temporary_scale`, a power-of-two factor used while dragging navigation:
  lower resolution * detail_level). `cRenderingConfiguration::ForceFastPreview()`
  keeps preview semantics for the navigator window; the OpenCL `fast` engine (see
  [calculation modes](02-calculation-modes.md)) is the other fast path; thumbnails
  (`src/thumbnail.cpp`) reuse `cRenderJob` with reduced size and ignore-errors.
- **Animation frames** - `cKeyframeAnimation`/`cFlightAnimation` call
  `cRenderJob::Init(keyframeAnim|flightAnim)` + `Execute()` per frame;
  `UpdateParameters` re-copies containers each frame; already-rendered frame files are
  skipped (`QFile(filename).exists()` checks in `animation_flight.cpp` /
  `animation_keyframes.cpp`); `flightAnimRecord` mode lowers detail progressively
  (`reduceDetail`) to keep frame times under `flight_sec_per_frame`.
- **NetRender** - job split into line ranges with server/client protocol
  ([netrender](03-netrender.md)).
- **Measurements / trace-behind** - single-point distance queries reuse the OpenCL
  engine in **distance mode** (`SetDistanceMode()`, `distance_engine.cl`) when custom
  formulas are active (`cInterface::GetDistanceForPoint`, `traceBehindFractal`);
  the Measurements dock and click-on-image measurement use this instead of a full render.
- **Mesh/voxel export slicing** - the same engine compiled with `slicer_engine.cl`
  (`meshExportMode`) rasterizes slices of the distance field for marching cubes
  (`src/marchingcubes.cpp`) and voxel export (`src/voxel_export.cpp`).

## Error handling and logging

- `WriteLog(text, level)` (`src/write_log.cpp`) appends PID+timestamp lines to the log
  file and emits `AppendToLog` to the on-screen log; levels: 1 errors, 2 main events,
  3 details, filtered by `logging_verbosity`. `WriteLogCout` also mirrors to stdout
  (headless).
- Non-fatal problems use `qCritical()` (missing textures/materials are substituted,
  see `sRenderData::ValidateObjects`); user-facing errors go through
  `cErrorMessage::showMessage` (`src/error_message.*`) and the OpenCL worker's
  `showErrorMessage` signal (kernel-compile failures keep the combined source in
  `~/.mandelbulber/openclKernelCombined.cl`).
- Out-of-memory during `cImage::ChangeSize` prints "Cannot allocate memory" and aborts
  the job; OpenCL runs pre-check `CalcNeededMemory()` against `opencl_memory_limit`.

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md)
- [Code architecture](../01-overview/02-code-architecture.md)
- [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Fract file format](../02-parameters-and-files/02-fract-file-format.md)
- [Distance estimator](../03-fractal-core/01-distance-estimator.md)
- [Object tree](../04-objects/01-object-tree.md)
- [Materials](../04-objects/03-materials.md), [Textures](../04-objects/04-textures.md)
- [Calculation modes](02-calculation-modes.md), [NetRender](03-netrender.md)
- [Coloring](../06-visual-effects/01-coloring.md), [AO & GI](../06-visual-effects/03-ao-gi.md),
  [DoF](../06-visual-effects/04-dof.md), [Volumetrics](../06-visual-effects/05-volumetrics.md),
  [Postprocessing](../06-visual-effects/06-postprocessing.md)
- [Camera](../07-camera/01-camera.md), [Stereo](../07-camera/03-stereo.md)
- [Keyframes](../08-animation/01-keyframes.md), [Flights](../08-animation/02-flights.md)
- [Dialogs](../09-interface/03-dialogs.md)
