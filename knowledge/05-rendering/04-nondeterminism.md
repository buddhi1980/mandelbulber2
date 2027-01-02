# Non-determinism and comparing renders

Two renders of the same `.fract` file with the same program are **not** pixel-identical in
general: the renderer contains several random functions, and the image is assembled from
tiles/lines completed in a timing-dependent order. There is no "reproducible render" switch
in the program - no global fixed seed, no single-threaded rendering path in headless mode.
This document lists the verified sources of the noise and the methods for comparing renders
despite it (statistical baselines, the built-in regression harness, vision-LLM checks).
Everything below was verified against the 2.35 master sources and against live test renders
(December 2026).

## Sources of non-determinism

### 1. CPU renderer: one global, unsynchronized LCG

All stochastic CPU shading draws come from `Random()` / `RandomInt()`
(`src/common_math.cpp`, ~L47-85): a Park-Miller generator whose entire state is the single
global `unsigned int gRandomSeed`, initialized to 1 and never reset or guarded by a mutex.
Every `cRenderWorker` thread reads and writes the same variable, so **the value a given
pixel or ray step gets depends on the thread interleaving at that microsecond**.
Since PR #1151 `common_math` also offers seed-owning overloads `RandomInt(unsigned int&)`
and `Random(int, unsigned int&)` - a caller that passes its own seed is fully repeatable
and does not touch the shared stream; the classic DoF post effect is the current user of
that route. Consumers of the *shared* stream:

| What | Where | Note |
| --- | --- | --- |
| Ray-marching step jitter `(1.0 - Random(1000)/10000.0)` | `cRenderWorker::RayMarching` (`src/render_worker.cpp`, ~L841) | applied on **every step**, unconditionally - even a plain render without AA or DoF burns the stream constantly. |
| Monte-Carlo AA pixel jitter | `src/render_worker.cpp`, ~L228 | random offset within the pixel when `monteCarlo` (MC DoF) is on and grid AA is off. |
| GI ray perturbation | `src/shader_global_illumination.cpp`, ~L61 | random direction offsets per bounce. |
| AO sample selection | `src/shader_ambient_occlusion.cpp`, ~L54 | random choice among precomputed AO vectors. |

Note: the **classic DoF** post effect used to be a consumer too (z-buffer shuffle on the
global stream, plus order-dependent parallel blending). Since PR #1151 it is deterministic
end to end: own fixed seed, band-split CPU blending, per-pixel tile-list GPU kernel -
repeated renders over the same input are pixel-identical. See
[DoF](../06-visual-effects/04-dof.md). MC DoF remains genuinely stochastic.

Two extra amplifiers:

- **Tile/line order**: workers pull lines from the shared `cScheduler` in completion order;
  that order changes the interleaving of `Random()` calls, which changes where surfaces are
  hit, which changes subsequent shading - floating-point accumulation order alone would make
  the merge different even with identical samples.
- **No single-thread option in CLI mode**: `systemData.numberOfThreads` is set to
  `get_cpu_count()` in `InitSystem()` (`src/system.cpp`, ~L209) and is re-read from the
  `limit_CPU_cores` parameter **only** in `cInterface::ShowUi()` (`src/interface.cpp`, ~L310)
  and the queue path (`src/queue.cpp`, ~L573). Headless (`-n`) never calls `ShowUi()`, so
  `-O "limit_CPU_cores=1"` has no effect on the worker count - CPU test renders from the
  command line are always multi-threaded (verified: 25 threads with the ini value set to 1).
  A single-threaded, reproducible CPU render is therefore not currently obtainable from the
  CLI; comparisons must be statistical.

### 2. OpenCL renderer: a per-pixel seed chain, topped up from `std::rand()`

GPU kernels derive one LCG stream per pixel (`RandomInt/Random` overloads on a local seed,
`opencl/opencl_algebra.h`, ~L257-281):

```c
// opencl/engines/full_engine.cl ~L60, limited_engine.cl ~L57
int randomSeed = imageX + imageY * consts->params.imageWidth + initRandomSeed;
```

The per-pixel part (`imageX + imageY*width`) is fully reproducible. What is not:

- `initRandomSeed` is a plain `std::rand()` value passed as a kernel argument in
  `AssignParametersToKernel` (`src/opencl_engine_render_fractal.cpp`, ~L2660), and
  `cOpenClWorkerThread` re-assigns parameters **before every tile** precisely to refresh
  that seed (`src/opencl_worker_thread.cpp`, ~L119 comment "needed to update random seed").
- `srand()` is never called anywhere in `src/` or `qt/`, so the C stream always starts from
  the implementation default (glibc: 1) - the sequence is the same in every process, but
  any difference in *how many* `rand()` values were consumed before a given tile, or in
  which thread consumed them, shifts every later seed. Consumers include the netrender
  `renderId = rand()` (`src/render_job.cpp`, ~L866; also `animation_flight.cpp`,
  `animation_keyframes.cpp`), the nebula-texture generator (four `std::rand()` calls per
  render, `src/opencl_engine_render_nebula.cpp`, ~L445, feeding `randomInt4` in
  `opencl/engines/nebula.cl`), and one `AssignParametersToKernel` per worker thread per
  device.
- Stochastic in-kernel consumers of the chain: AA jitter (`full_engine.cl`, ~L400),
  `MonteCarloDOF` (~L413), GI bounce directions (`shader_global_illumination.cl`, ~L55),
  soft-shadow aux-light vectors (`shader_aux_shadow.cl`, ~L88, ~L289), AO sample picks
  (`shader_ambient_occlusion.cl`, ~L49), fake-hue pass (~L417).

### 3. Order-dependent merges

The OpenCL AA accumulation is a running average `1/monteCarloLoop` over passes, and the
adaptive machinery (`antialiasing_adaptive`, `MC_pixel_level_optimization`, the
`pixelMask`/`pixelSequence` early-stop in `cOpenClWorkerThread`) changes which pixels get
more samples depending on how tiles finish across devices. NetRender distributes lines and
whole frames dynamically. All of this is FP-associativity-sensitive.

### 4. Configuration-dependent numeric paths (reproducibility across machines)

Even a deterministic sampling sequence would not save cross-machine comparison:
`opencl_precision` (single/double), `opencl_use_fast_relaxed_math`, GPU vendor/model/driver,
GPU vs CPU engine, and different CPUs/SIMD paths all produce different floating-point
results. The engine choice itself (`opencl_mode`, see
[calculation modes](02-calculation-modes.md)) changes the shading path, not just rounding.

### 5. The other kind of randomness: parameter-seeded, reproducible

Not part of the noise problem - these random features are seeded by scene parameters and
give the *same* output for the same `.fract`: `clouds_random_seed` (Perlin octaves for
volumetric clouds, `cPerlinNoiseOctaves` seeded from it, `src/render_job.cpp`, ~L375),
`random_lights_random_seed` (`src/lights.cpp`, via seeded `cRandom`/GSL),
per-material `coloring_random_seed`. Changing the seed parameter changes the image on
purpose; leaving it fixed makes that component stable.

## Measured magnitudes (test bench: 24-core CPU + RTX 4060 Ti, 64x64 `primitives001`, Dec 2026)

| Comparison | Result |
| --- | --- |
| GPU engine, rerun | usually **bit-identical** (8 of 9 runs), but one run diverged on 3639/4096 pixels (mean abs diff 1.8/255, max 151) - the `std::rand()` stream shifted. Treat GPU reproducibility as "often, not guaranteed". |
| CPU engine, rerun | always different: mean abs diff ≈ 2.1/255, max channel diff ≈ 100-240. |
| CPU render vs GPU render | mean abs diff ≈ 31/255 - orders of magnitude beyond sampling noise; never compare across engines. |
| Noise with MC features | far higher (DoF/GI/soft shadows add samples per pixel); scenes with `DOF_monte_carlo true` are the worst case. |

These numbers are scene/resolution-dependent; the point is the ordering:
`CPU-vs-GPU >> MC-features >> plain multi-thread rerun ≈ occasional GPU rerun shift`.

## Methods for comparing renders

### Built-in regression harness (the reference methodology)

`src/regression_test.cpp` + `src/image_comparison.cpp` implement exactly the
double-render-baseline approach and are wired into the CLI:

- `--regression-render FOLDER` renders the fixed scene list into a folder: the curated
  example set (`ExampleFiles()`, `src/regression_examples.cpp` - roughly 800 bundled
  examples chosen by measured render time, a deliberately fixed list so the duration does
  not drift when examples are added) plus one scene per fractal formula
  (`formula__<name>`, skipping `none`, `custom` and the slow `spheretreeV4/V5`). The
  smaller `CoreScenes()` list of 13 feature-covering examples is used by the lighter Qt
  unit-test path (`--test`), whose `renderExamples()` pass iterates over the curated
  `examples/test_examples.lst` (100 diverse scenes: all file versions 2.03-2.35, single/hybrid/
  boolean objects, MC and classic DoF, AA, stereo, clouds/nebula/fog, custom formulas) instead of
  the whole examples folder. The "before" build renders every scene **twice** (`NAME.png`
  and `NAME.repeat.png`) - the difference between those two renders **is that scene's
  noise baseline**. `--regression-once` renders each scene once instead, for the side whose
  noise is taken from the other build's double render.
- `--regression-compare <before> <after> [--output FOLDER]` (the after folder is a positional
  argument) writes `*-before.png`, `*-after.png`, `*-diff.png` and `report.txt` to the output
  folder; exit code 1 when any scene fails.
- `--regression-shard K/N` and `--regression-scenes FILE` split the work across machines.
- Controlled conditions: renders are forced to CPU (`opencl_mode` 0), refresh and progressive
  rendering are disabled (`config.DisableRefresh()`, `DisableProgressiveRender()`), long side
  is capped (`renderLongSide` 320, `monteCarloLongSide` / `formulaLongSide` 160), and MC
  scenes stop earlier (`DOF_max_noise` ×10, `DOF_min_samples` ≤3) to keep runs fast.

The measures (`sImageMeasures` in `src/image_comparison.hpp`) comparing *before vs after*:
`meanShift` (largest RGB mean change), `meanAbsDiff` (+4×-downscaled variant),
`bigDiffShare` (share of pixels differing by >32/255), `psnr` (+4×), `ssim` (+4×, luminance),
`edgeF1` (Sobel edges matched within 1 px), `shapeIoU` (coverage-mask intersection/union;
a shape below 0.5% of the image may flicker a little, up to 0.1% of the image, less as it grows).
The limit of `shapeIoU` comes from the noise without that tolerance (`shapeIoURaw`). A comparison in
which no scene was compared fails.
A measure fails when it exceeds `3 ×` the scene's own noise, floored by constants
(`floorMeanAbsDiff` 1.0/255, `floorPsnr` 35 dB, `floorSsim` 0.98, ...). The margin is
empirical: across ~30 ordered pairs of 6 reruns of 13 scenes on GCC/Linux and MSVC/Windows,
unchanged code never exceeded 1.56× the pair noise; over ~10000 CI comparisons of ~1200
scenes, a few went past 2×, so 3× was chosen. A 5% light-intensity change still trips it.
`imageComparison::Validate()` (`lumaStdDev`, `coverage`, `edgeDensity`) separately catches
"image is black/blank/garbage" without needing a reference render.

### Manual statistical baseline

For one-off testing of a specific scene, reproduce the harness idea:

1. Render the scene **twice** with identical settings into a fresh empty output folder
   (existing files are skipped by the resume feature). Repeat for the changed build/setting.
2. Compare decoded **pixels**, not file bytes (md5 of PNG/JPG is the wrong unit: format is a
   scene parameter and encoders add their own variation - e.g. an `-o foo.png` request may
   still save `foo.jpg` per the scene's `save_image_format`).
3. Compute per-pixel absolute-difference statistics and judge the A/B change against the
   same-build baseline noise:

```python
from PIL import Image
import numpy as np
def load(p): return np.asarray(Image.open(p).convert('RGB'), dtype=np.int16)
a, b = load('base_run1.png'), load('base_run2.png')   # noise floor
c = load('changed.png')
noise  = np.abs(a - b)
change = np.abs(a - c)
print('baseline : mean %.2f  p99 %.0f  max %d' % (noise.mean(), np.percentile(noise,99), noise.max()))
print('change   : mean %.2f  p99 %.0f  max %d' % (change.mean(), np.percentile(change,99), change.max()))
# real effect = change statistics clearly beyond baseline (e.g. > 3x mean, as the harness does)
```

4. **Positive control**: before trusting "no difference", prove the feature was active -
   toggling the tested effect on/off must move the statistics beyond the baseline. If A/B is
   within baseline noise and the control is also within noise, the code path was never exercised.

### Vision-LLM comparison

Send the rendered images to a vision-capable model and ask what they show ("is object X
present? is the image black, blank, garbled? did the new effect appear?"). This is immune to
sampling noise by nature - it compares *content*, not pixels - and is the cheapest sanity
check after a code change (a regression to a black image or a lost object is caught
immediately). It complements the statistical measures: use vision for "is it still the right
picture", statistics for "did this specific change do something beyond noise". The
`Validate()` measures above are the in-program equivalent of the same idea.

### Practical notes

- Keep engine, device, resolution, `opencl_precision` and relaxed-math flags identical across
  everything being compared; never compare a CPU render with a GPU render.
- Prefer small resolutions (64-128) for sanity renders; prefer examples **without**
  `DOF_monte_carlo true` (check with grep) for speed, unless MC itself is under test - then
  lower `DOF_samples` hard.
- CLI overrides: a repeated `-O` option does **not** accumulate - only the value of the last
  occurrence is used (verified: `-O opencl_mode=0 -O opencl_mode=3` renders on the GPU). Join
  several overrides with `#` in a single argument: `-O "opencl_mode=0#DOF_monte_carlo=0"`
  (`handleOverrideParameters` splits on `#`; pass bool parameters as `1`/`0`, see
  [.fract file format](../02-parameters-and-files/02-fract-file-format.md)).
- Rendering to a bare directory takes the name from the scene and can surprise you; give an
  explicit file name, and note the program replaces the extension with the configured format.

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md)
- [Rendering pipeline](01-pipeline.md) - jobs, tiles, scheduler referenced above.
- [Calculation modes](02-calculation-modes.md) - AA passes, engines, denoiser, `opencl_mode`.
- [NetRender](03-netrender.md) - dynamic line/frame distribution.
- [AO & GI](../06-visual-effects/03-ao-gi.md), [DoF](../06-visual-effects/04-dof.md) -
  the largest stochastic features.
- [Queue and automation](../08-animation/04-automation.md) - batch rendering where
  reproducibility expectations matter.
