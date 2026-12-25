# Depth of Field and Optical Lens Effects

Two completely different depth-of-field implementations coexist: a **classic**
screen-space approximation done as a post effect over the finished image (z-buffer disk
blur plus a "reversed blur" splat pass), and a **Monte-Carlo** physically-inspired mode
that perturbs every primary ray through a thin lens and averages full re-shadings. A mode
switch (`DOF_monte_carlo`) decides which one runs; when Monte-Carlo is enabled the classic
post pass is explicitly skipped. Around the DoF sit the other lens-like effects available
today: chromatic aberration (both as an in-engine MC effect and as an OpenCL post filter)
and an HDR glow blur. Motion blur, iris shapes and vignetting do not exist (verified by
searching the whole `src/`, `qt/`, `opencl/` tree).

## File map

| Area | CPU | OpenCL |
| --- | --- | --- |
| Classic DoF | `src/dof.cpp/.hpp` (`cPostRenderingDOF`) | `opencl/engines/dof_phase1.cl`, `dof_phase2.cl`, `opencl/dof_cl.h`, `src/opencl_engine_render_dof*.cpp` |
| Monte-Carlo DoF | `src/render_worker.cpp::MonteCarloDOF` (L1863-1892) + sample loop (L191-475) | `opencl/engines/monte_carlo_dof.cl`, called from `full_engine.cl` (L412-413) |
| Post filter pass orchestration | `src/render_image.cpp` (L500-518), `src/render_job.cpp` | `src/opencl_engine_render_post_filter.cpp`, `chromatic_aberration.cl`, `hdr_blur.cl`, `ssao.cl` |
| HDR blur | `src/post_effect_hdr_blur.cpp/.h` | same `hdr_blur.cl` via post-filter engine |
| Chromatic aberration (post) | - (no CPU implementation) | `opencl/engines/chromatic_aberration.cl`, `opencl/chromatic_aberration_cl.h` |
| Chromatic aberration (MC, in-engine) | `src/render_worker.cpp` (L256-260, L375-381) | `opencl/engines/ray_recursion.cl` (L547) |
| UI | `qt/dock_effects.*` (`qt/dock_effects.ui` DOF group) | - |

## The two DoF modes

There is no `eDOFMode`/`eDOFShape` enum in the code. One bool picks the implementation:

| `DOF_monte_carlo` | Implementation | Physical model |
| --- | --- | --- |
| false | `cPostRenderingDOF` post pass (or GPU phase1/phase2 kernels) | weighted disk blur driven by the z-buffer |
| true | per-sample ray perturbation (CPU and GPU) | thin lens: circle of confusion from lens aperture sampling |

`render_image.cpp` (L511-515) runs the classic post pass only when
`DOFEnabled && !DOFMonteCarlo`; the OpenCL job (`render_job.cpp` L642 ->
`RenderDOFWithOpenCl`) does the same check. With MC DoF, the aperture effect comes for free
from the ray jitter, so the post pass would double-blur.

## Classic DoF - two phases

`cPostRenderingDOF::Render(screenRegion, deep, neutral, numberOfPasses, blurOpacity,
maxRadius, stopRequest)` - the caller maps parameters as
`deep = DOF_radius * (width + height) / 2000`, `neutral = DOF_focus`
(`render_image.cpp` L315-341). All blur sizes are in screen pixels; the circle-of-confusion
formula is `blur = (z - neutral) / z * deep`, whose sign distinguishes near-focus (negative)
from far-focus blur, clamped to `maxRadius`.

**Phase I - occlusion-aware disk blur** (dof.cpp L94-160; GPU mirror `dof_phase1.cl`): each
pixel averages pixels inside its blur disk with linear edge weight `clamp(blur - r, 0, 1)`.
Neighbour samples are rejected when their CoC sign differs from the centre's (a sharp
in-focus pixel does not suck in blurred foreground/background), otherwise weighted by
`1.1 - |blur1|/|blur2|` scaled x10. Result goes to the float post-image channel.

**Phase II - reversed blur** (dof.cpp; GPU mirror `dof_phase2.cl`): the true
physical image is the *splat* of every pixel over its CoC disk, but splatting in raster
order would smear foreground over background. Mandelbulber approximates correct ordering by
sorting the whole z-buffer (`QuickSortZBuffer`, a hand-written quicksort over
`sSortZ<float>`), then *randomizing* it with a pairwise swap loop that only exchanges
pixels whose blur sizes are "close" (acceptance test on the size ratio), and finally
splats each processed pixel's stored colour over its disk with per-sample alpha
`(blur - r) / factor`, `factor = (pi*(blur^2 - blur) + 1) / blurOpacity`. The loop is
repeated `DOF_number_of_passes` times with a freshly randomized order each pass, which
is what `blurOpacity` controls - higher opacity spreads each splat further, lower keeps
points sharper.

**Determinism (PR #1151).** The classic DoF post effect is now pixel-identical across
re-renders of the same input, on both CPU and GPU:
- The shuffle uses its *own* seed (`randomSeed = 1`) through the caller-owned-seed
  overloads `RandomInt(unsigned int&)` / `Random(int, unsigned int&)` added to
  `src/common_math.cpp` (the global `Random()` keeps delegating to the shared
  `gRandomSeed` stream for everything else). Same seed every pass and every render, so
  the randomized order is repeatable and independent of the render threads' global state.
- CPU phase II: the blur entries of one batch are computed in parallel, then blending is
  split into horizontal bands of output rows (up to 128), and each band applies *all*
  entries of the batch in sorted order. Overlapping discs therefore always blend into a
  pixel in the same order, whatever the thread count (`sBlurEntry` struct in `dof.cpp`).
- GPU phase 2 is no longer a scatter (which raced on overlapping discs even before):
  see GPU specifics below.

**GPU specifics.** `cOpenClEngineRenderDOF::RenderDOF`
(`src/opencl_engine_render_dof.cpp`) runs `DOFPhase1` as a kernel, then does the
sorting/randomization of the z-buffer list **on the CPU**: sequential shuffle (the old
`omp parallel` version raced on shared array entries and the seed), reusing
`cPostRenderingDOF::QuickSortZBuffer`. Phase 2 (`cOpenClEngineRenderDOFPhase2`) is
**per-pixel over tile lists** (PR #1151): the host walks the sorted entries and packs them
into batches; for each 16x16 tile (`DOF_PHASE2_TILE_SIZE` in `opencl/dof_cl.h`) it keeps
the list of entries whose disc reaches that tile, in sorted order, uploaded as
`sDOFEntryCl` entries + `tileStart`/`tileList` index buffers. The kernel assigns one
work-item per pixel: it reads the pixel once, applies its tile's entries in sorted order
with the same arithmetic as the old scatter, writes once - no two work-items touch a pixel.
Batch limits bound the work per kernel run: the whole batch's tile lists must fit
`numberOfTiles x maxTileListAverage` items (256/tile on average) and no single tile list may
exceed `maxTileListLength` (1024 entries, i.e. entries applied per pixel per run); entries
that do not fit continue in the next batch (`opencl_engine_render_dof_phase2.h/.cpp`). This
also made GPU phase 2 faster than the old scatter (PR measured ~2x at 1080p). If the
OpenCL engine fails to compile or lacks memory, it transparently falls back to the CPU
`cPostRenderingDOF::Render`. The whole thing operates on the image post-effect channel, so
it is resolution-driven, not DE-driven: cost scales with `maxRadius^2` and passes, and is
independent of fractal complexity.

## Monte-Carlo DoF

Enabled with `DOF_monte_carlo true` (and `DOF_enabled true` to actually apply the lens
offset; with MC on but `DOF_enabled` off the jitter acts as stochastic anti-aliasing only -
CPU check `if (params->DOFEnabled)` in the sample loop, GPU `#ifdef MONTE_CARLO_DOF` gated
separately, `opencl_engine_render_fractal.cpp` L854-861).

Lens model (`MonteCarloDOF`, CPU `render_worker.cpp` L1863-1892, GPU `monte_carlo_dof.cl`):

```
randR    = 0.0015 * DOF_radius * DOF_focus * sqrt(random)     // uniform disk on the lens
offset   = side * randVector.x + top * randVector.z           // basis from view/top vectors
viewVector -= offset / DOF_focus                              // aim toward the focal plane
startRay    = camera + offset                                 // new lens position
```

It is a circular aperture only - a disk, uniform via `sqrt()`; no polygonal iris, blade
count, or squeeze/scale controls exist anywhere in the sources. `DOF_focus` (fractal/world
units) is both the focal plane distance and (through `0.0015*radius*focus`) the aperture
size scale.

**Sampling and accumulation (CPU).** With MC on, each pixel repeats the *entire* shading
`DOF_samples` times (stereo repeats multiply too, `render_worker.cpp` L191); samples are
averaged at the end. After each sample the running standard deviation of the accumulated
RGB (normalized by mean brightness - `MonteCarloDOFNoiseEstimation`, L1902-1935) is tested:
once `repeat > DOF_min_samples` and `noise < DOF_max_noise * 0.01`, the pixel stops early.
MC DoF also feeds the AO multi-ray sampler (one random AO vector per sample) and the
optional GI/CA effects described below.

**Sampling and accumulation (GPU).** The engine loops over sample passes (`numberOfSamples
= DOF_samples`, `opencl_engine_render_fractal.cpp` L2211-2217); each tile writes its newest
sample with a running-average factor `mixFactor = 1/monteCarloLoop` (L1478-1484), so the
"accumulation count" is the loop counter, not a separate parameter. Per-pixel and per-tile
noise tables implement the same early stop: a tile finishes when noise drops below target
after `minNumberOfSamples` passes (L1801, L1990). `MC_pixel_level_optimization` masks
already-converged flat pixels from further passes (L1880-1925 and the AA edge table).
Stereo left/right renders get the post passes split per eye.

## DoF parameters

From `src/initparameters.cpp` L327-343:

| Key | Default | Range | Used by |
| --- | --- | --- | --- |
| `DOF_enabled` | false | - | both modes (master switch) |
| `DOF_focus` | 6.0 | 0..10000 | focal plane distance (scene units); "neutral" z for classic |
| `DOF_radius` | 10.0 | 0..200 | blur strength (`deep`) / lens disk size in the MC formula |
| `DOF_max_radius` | 250.0 | 2..1000 | pixel clamp of the circle of confusion (classic) |
| `DOF_number_of_passes` | 1 | 1..10 | reversed-blur repetitions (classic only) |
| `DOF_blur_opacity` | 4.0 | 0.01..10 | splat opacity divisor (classic only) |
| `DOF_monte_carlo` | false | - | selects MC implementation |
| `DOF_samples` | 100 | int | max MC samples per pixel |
| `DOF_min_samples` | 10 | int | early-stop floor |
| `DOF_max_noise` | 1.0 | 1e-5..100 | noise threshold (x0.01 internally) |
| `DOF_HDR` | false | - | **legacy**: copied into `sParamRender::DOFHDRMode` and the OpenCL struct but never read by any shader - verified by repo-wide grep |
| `DOF_MC_global_illumination` | false | - | GI per MC sample (see [AO and GI](03-ao-gi.md)) |
| `DOF_MC_CA_enable` | false | - | in-engine chromatic aberration |
| `DOF_MC_CA_dispersion_gain` | 1.0 | 1e-15..1000 | per-sample dispersion strength |
| `DOF_MC_CA_camera_dispersion` | 1.0 | 1e-15..1000 | lens shift applied to the view vector |

## UI

Effects dock (`qt/dock_effects.ui`): classic group (`logedit_DOF_focus`,
`spinbox_DOF_radius`, `spinbox_DOF_max_radius`, `spinboxInt_DOF_number_of_passes`,
`spinbox_DOF_blur_opacity`) and MC group (`checkBox_DOF_monte_carlo`,
`spinboxInt_DOF_samples`, `spinboxInt_DOF_min_samples`, `logedit_DOF_max_noise`).
`pushButton_DOF_set_focus` arms the mouse-click function `RenderedImage::clickDOFFocus`,
which writes the clicked surface distance into `DOF_focus`; `pushButton_DOF_update` (and
`pushButton_post_effects_update`) trigger `cRenderJob::RefreshPostEffects()` to redo the
post passes without re-rendering.

## Other lens effects

**Chromatic aberration - post filter (GPU only).** `chromatic_aberration.cl` kernel
`PostFilter` performs a radial box blur whose samples are split into three colour channels
offset along the screen radius ("colorSelector" from radial distance), producing
concentric R/B fringing with a built-in radial blur. Parameters
(`src/initparameters.cpp` L308-312): `post_chromatic_aberration_enabled`,
`post_chromatic_aberration_intensity` (5, 0..1000), `post_chromatic_aberration_radius`
(5, 0..1000), `post_chromatic_aberration_reverse` (bool, flips fringe direction). Executed
by `cOpenClEngineRenderPostFilter` after HDR blur in the OpenCL job (`render_job.cpp`
L1044-1108, L1380-1420). There is no CPU implementation, so in pure-CPU renders this
checkbox does nothing.

**Chromatic aberration - MC in-engine.** With `DOF_MC_CA_enable`, each sample draws a random
hue; the view vector gets a hue-scaled angular offset (`camera_dispersion`), and the finished
sample is multiplied by an HSV-derived RGB weight (`dispersion_gain` applied to the ray
dispersion; CPU render_worker L256-260 + L375-381, GPU `ray_recursion.cl` L547, define
`-DCHROMATIC_ABERRATION`). Unlike the post filter, this refracts differently per wavelength
*through the whole scene*.

**HDR blur (bloom-like glow).** `hdr_blur.cl` / `cPostEffectHdrBlur`: one pass over the
float post-image; for each pixel a disk of radius `blurSize = radius * (width+height) *
0.001` is averaged with weight `1/(r^2/(0.2*blurSize) + intensity)` - a centre-peaked kernel
where `hdr_blur_intensity` (default 0.1) controls how peaked/soft the glow is and
`hdr_blur_radius` its size. Applied last among post effects on CPU (`render_image.cpp`
L516-518) and first in the OpenCL post-filter loop. Runs on the pre-tonemap float channel,
so it glows from overbright pixels only in the visible result sense.

**"Without DOF" optional image channel (PR #1146).** The image from before the DoF blur can be
saved next to the main file as the `without_dof_channel` optional image channel (app parameters
`without_dof_channel_enabled/_quality/_postfix`, default postfix `_nodof`). The flag
`sImageOptional::optionalWithoutDof` is set in `cRenderJob::Init()` only when the channel is
enabled, DoF is on, it is not Monte-Carlo DoF (that path has no pre-blur image) and it is not
two-pass red-cyan stereo (mixed from two renders). Both engines copy `postImageFloat`/alpha
before blurring (`StoreImageWithoutDof` in `RenderDOF`/`RenderDOFWithOpenCl`), and post filters
running after DoF (HDR blur, chromatic aberration) are applied to the copy too, so it matches a
render with DoF off. Verified: on OpenCL the copy is bit-identical to a DoF-off render; on CPU
within the AA-noise floor.

**Absent.** Motion blur (no `motionBlur`/`motion_blur` anywhere), vignette (no vignetting
code), lens distortion, god rays, iris shapes/blade diffraction - not implemented.

## Performance implications

| Path | Cost |
| --- | --- |
| Classic DoF CPU | O(passes x maxRadius^2) per pixel, OpenMP, image-only - fine at any scene complexity |
| Classic DoF GPU | same on GPU + CPU-side z sort/sequential shuffle per pass; tile-list phase 2 is faster than the old scatter (PR #1151); falls back to CPU on failure |
| MC DoF | full ray-march (and shading, shadows, AO, GI) repeated up to `DOF_samples` per pixel; render time grows linearly with samples and super-linearly with GI on; the classic mode is skipped entirely |
| Post chromatic / HDR blur | additional full-frame blur kernels, O(radius^2) per pixel; chromatic post filter requires OpenCL |

## See also

- [Code architecture](../01-overview/02-code-architecture.md)
- [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Fract file format](../02-parameters-and-files/02-fract-file-format.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md)
- [Netrender](../05-rendering/03-netrender.md)
- [Non-determinism and comparing renders](../05-rendering/04-nondeterminism.md)
- [AO and GI](03-ao-gi.md)
- [Volumetrics](05-volumetrics.md)
- [Post-processing](06-postprocessing.md)
- [Stereo](../07-camera/03-stereo.md)
