# Distance Estimator (DE) — the mathematical core

Mandelbulber renders fractals as **signed-distance fields**: for every point in space a
function returns an estimate of the distance to the nearest surface. The ray-marcher uses
that single number to jump through empty space (sphere tracing). The core of the whole
renderer lives in `src/compute_fractal.cpp` (CPU) and `opencl/engines/compute_fractal.cl`
(GPU); both implement the same iteration loop, kept in lockstep by design.

## Where the DE sits in the pipeline

```
RayMarching loop            one DE sample
src/render_worker.cpp       CalculateDistance (objects tree)        src/calculate_distance.cpp
opencl/engines/ray_recursion.cl  ->  CalculateDistanceSimple/ObjectsTree  ->  Compute<calcModeNormal>()
                                                                      src/compute_fractal.cpp / compute_fractal.cl
```

* `cRenderWorker::RayMarching()` (CPU, `src/render_worker.cpp`) and `RayMarching()`
  (`opencl/engines/ray_recursion.cl`) march along the ray:
  `step = (distance - 0.5 * distThresh) * DEFactor` (0.8 instead of 0.5 as safety margin
  in interior mode, both engines), with a random jitter `(1 - rand/10000)` for anti-aliasing.
* When `distance < distThresh` the hit is refined by a **binary search** of up to 30
  halvings (`searchAccuracy = 0.001 * detailLevel`, `searchLimit = 1 - searchAccuracy`).
* `CalcDistThresh()` defines the surface tolerance: with `constant_DE_threshold` it is the
  fixed `DE_thresh` parameter (default 0.01, internally "quality"); otherwise it scales as
  `|camera - point| * resolution * fov / detail_level`. `advanced_quality` clamps it to
  `[detailSizeMin, detailSizeMax]`, and `iteration_threshold_mode` switches it to a
  distance-proportional form used with the "stop at maxIter" mode.
* A ray hit inside the set (`maxiter` true) yields `distance = 0`; distances are finally
  clamped (CPU `[0, 10]`, GPU `[0, 5]`).
* The per-object `detail_level_multiplier` and the leaf `transformedPoint`
  identification are carried through `sDistanceOut` (`src/calculate_distance.hpp`).

## The iteration function: `Compute<Mode>()` / `Fractal()`

CPU entry (`src/compute_fractal.hpp`):

```cpp
template <fractal::enumCalculationMode Mode>
void Compute(const cHybridFractalSequences::sSequence *seq, const sFractalIn &in, sFractalOut *out);
```

`enumCalculationMode` (`src/calculation_mode.h`) — one function, six instantiation modes:

| Mode | Purpose |
| --- | --- |
| `calcModeNormal` | main analytic-DE pass (`CalculateDistanceSimple`) |
| `calcModeDeltaDE1` | numerical-DE pass at the original point (orbit radius r) |
| `calcModeDeltaDE2` | perturbed points (X/Y/Z axes) for the derivative |
| `calcModeColouring` | colorIndex via orbit-trap / coloring algorithms |
| `calcModeOrbitTrap` | fake lights: accumulate `1/distance²` along the orbit |
| `calcModeCubeOrbitTrap` | fractalize-texture: capture z entering a bounding cube |

Inputs `sFractalIn` carry `point`, `minN`, `forcedMaxiter`, `maxiterMultiplier`,
`orbitTrapIndex`, `common` (sCommonParams), `forcedFormulaIndex`,
`normalCalculationMode`, `material`. Outputs `sFractalOut`: `z`, `distance`, `colorIndex`,
`fakeAO`, `orbitTrapR`, `iters`, `maxiter`. The GPU mirror is the `formulaOut` struct in
`opencl/engines/compute_fractal.cl` (adds `objectId`, `sequenceIndex`,
`transformedPoint`/`hasTransformedPoint`, `detailLevelMultiplier`).

A missing/invalid sequence is reported as empty space: `fillNoFractalResult()` returns
`distance = 1e20`, `maxiter = false` (escaped).

## Per-iteration sequence

The orbit variable is 4D: `CVector4 z = CVector4(in.point, 0.0)` with `z.w =
seq->initialWAxis` (parameter `initial_waxis`) for hypercomplex/4D formulas. Per-iteration
state is kept in `sExtendedAux` (`src/fractal.h`): `c`, `const_c` (initial point, the Mandel
"c"), `old_z`, `r = |z|`, `DE` (accumulated derivative, starts at 1.0), `DE0` and `dist`
(dIFS formulas), `pseudoKleinianDE`, `actualScale`/`actualScaleA` (vary-scale Mandelbox),
`color`, `colorHybrid`, `temp1000`, iteration counter `i`.

Each iteration of the main loop (`for i < maxN`):

1. **Sequence lookup** — `seq->GetSequence(i)` returns which formula runs this iteration
   (hybrid sequences; see [Fusions and sequences](03-fusions-and-sequences.md)). A negative
   entry is the legacy `none` marker: the orbit is terminated
   (`z = bailout*10`, `distance = 10`, `iters = 1`).
2. **Global foldings** (cross-compiled only when enabled): `BoxFolding` (TGlad-style mirror
   at `boxLimit`/`boxValue`) and `SphericalFolding` (shell between `sphericalInner` and
   `sphericalOuter`) from `formula/definition/legacy_fractal_transforms.*`, driven by
   `sFractalFoldings` inside `sCommonParams` (`box_folding`, `spherical_folding` params).
3. **Formula folding + formula transformation** — the formula-specific hooks: the
   `cAbstractFractal` subclass call `fractalFormulaFunction->FormulaCode(z, fractal, aux)`
   (CPU) or the merged `XxxIteration(z, fractal, &aux)` (GPU, injected at the
   `// PLACEHOLDER_FOR_FORMULA_ITER` marker). Most formulas additionally apply their own
   folds/kaleidoscopic symmetries and the generic `transf_*` **transformations** — these
   hook concepts are documented in [Transformations](04-transformations.md).
4. **c addition (Julia vs Mandel)** — when `fractData.addCConstant`: normally Mandel mode,
   `z += aux.const_c * constantMultiplier` (the sample point itself is c). If
   `seq.juliaEnabled`, `z += juliaConstant * constantMultiplier` instead (Julia set of the
   same formula). The formulas `aboxMod1` and `amazingSurf` swap x/y of the added constant.
   Some formulas also add a private constant internally (e.g. Aexion `cadd`).
5. **Hybrid weight blending** — if `seq.isHybrid` and `formulaWeight < 1.0`, z, `aux.DE`
   and `aux.color` are interpolated between the pre- and post-formula states
   (`SmoothCVector`); the whole block runs only if `formulaWeight > 0` ("iteration weight").
6. **Bailout check** — see below. Then NaN detection: a NaN orbit reverts to the last good
   z and is treated as a hit.

`maxN = seq.formulaMaxiter * maxiterMultiplier`; CPU uses a 5x multiplier when computing
normals in iteration-threshold mode, GPU multiplies by 5 in the same case and by 4 for the
coloring pass. `in.forcedMaxiter >= 0` overrides it (delta-DE passes reuse the iteration
count of the first pass). `formulaMaxiter` comes from the per-fractal
`formula_maxiter` parameter (default 250; stored on object-tree nodes as
`node<N>_formula_maxiter`).

## Bailout radius: automatic vs fixed

Per formula, `fractData.bailout` is decided in
`cHybridFractalSequences::CollectSequenceData()` (`src/hybrid_fractal_sequences.cpp`):

* `use_default_bailout = true` (default): each formula's constructor value
  (`cAbstractFractal::defaultBailout`, e.g. 10.0 for Mandelbulb) is used; for hybrid
  sequences the **maximum** of all component defaults is applied to every component.
* `use_default_bailout = false`: the global `bailout` parameter (default 100, range
  1.0–1e15) is used for all entries.

A larger radius escapes later — smoother DE, slower render; too small distorts shapes
whose DE needs a higher escape value (Kleinians). The check itself:
`aux.r > bailout → maxiter = false; break`. Kleinian families set
`useAdditionalBailoutCond`, which also breaks when successive orbit points converge:
`|z - lastZ| / r < 0.1 / bailout` (interior detection), and force `maxiter = false` so
interior points are recognized. The coloring pass has its own pre-v2.15/v2.15 bailout
variants (tracked by `colorPreV215False`).

The flag was historically taken only from the DE function built into the formula
(`getDeFunctionType()`). Since PR #1200 (issue #1193) a **custom formula** — which has no
built-in DE — also gets `useAdditionalBailoutCond` when the DE function selected in the
settings (`delta_DE_function` = `pseudoKleinian`/`josKleinian`) is kleinian, provided the
custom formula is the only real formula of its object (alone, or the only one in a hybrid
node; `fractal::custom` with all other sequence entries `none`). In a hybrid with several
formulas the setting cannot be attributed to a specific formula, so nothing changes there,
and `delta_DE_function = preferred` never triggers the override.

## DE functions and the scaling factor (dr)

Analytic DE formulas track the growth of `|dz/dn|` in `aux.DE`. Each formula updates it
with its derivative; e.g. Mandelbulb (power p):

```cpp
double rp = pow(aux.r, p - 1.0);
aux.DE = (rp * aux.DE) * p + 1.0;      // r^(p-1) * DE * p  + 1 (the +1 is the "c" term)
```

After the loop, `out->distance` is built from `r = |z|` and `DE` by a selected function.
For a single formula the choice is the enum `enumDEAnalyticFunction` declared by the class
(`DEAnalyticFunction`); for hybrid nodes `enumDEFunctionType` (`DEFunctionType`):

| DE function | Formula (CPU `compute_fractal.cpp`) | Notes |
| --- | --- | --- |
| linear | `(r - linear_DE_offset) / DE` or `r / DE` | most power-based fractals |
| logarithmic | `0.5 * r * log(r) / DE` (0 for r ≤ 1) | Mandelbulb family (degree-of-2 growth) |
| IFS | `(r - 2) / DE` | Menger/KIFS contraction offset |
| pseudoKleinian | `max(rxy - aux.pseudoKleinianDE, \|rxy·z.z\|/r) / DE` | rxy = sqrt(x²+y²) |
| josKleinian | `min(z.y', analyticDE.tweak005) / max(DE, analyticDE.offset1)` | with optional sphere fold of y |
| custom | `aux.dist` | dIFS and other formulas compute their own distance |
| maxAxis | `max(\|x\|,\|y\|,\|z\|) / DE` | Chebyshev-style growth |
| none / undefined | `-1` / `r` | no analytic DE (falls back to r) |

Several formulas tweak DE further through `sFractalAnalyticDE`
(`analyticDE.scale1`, `offset*`, `enabled*` parameters — the common
`aux.DE = aux.DE * scale1 + offset0` line).

### Numerical delta-DE

Formulas declaring `DEType = deltaDEType` (14 of them, e.g. Box Fold Bulb Pow 2, Ides,
Msltoe Donut, Newton Pow3, Riemann Msltoe, Scator) compute DE numerically in
`CalculateDistanceSimple()`: a first `calcModeDeltaDE1` pass gives `r = |z|`, then the point
is perturbed along X/Y/Z (`calcModeDeltaDE2`, same `forcedMaxiter`) and
`dr = |∇|z||` is formed from `(r' - r)/deltaDE`. Step:
`deltaDE = max(|point| * 1e-14, (advanced_quality ? deltade_relative_delta : 1e-5) * detailSize)`.
The same DE function list is then applied with `dr` in place of `DE` (linear: `0.5 * r / dr`
etc.). The **GPU** path differs slightly: `opencl/engines/calculate_distance.cl` uses
central differences with 6 samples (`min` of the two sides per axis), a
precision-scaled perturbation floor `REAL_DELTA_DE_EPS` (`1e-6f` in single
precision, `1e-14` in double precision, matching the CPU floor in double mode),
and `0.1 * detailSize` instead of `1e-5 * detailSize` for the non-advanced
secondary term. The method per sequence can be forced with the
`delta_DE_method` parameter (`preferredDEMethod` / `forceDeltaDEMethod` /
`forceAnalyticDE`, `enumDEMethod` in `src/fractal_enums.h`); hybrid sequences fall back to
delta-DE if any component lacks an analytic DE.

`enumDEType`, `enumDEFunctionType`, `enumDEAnalyticFunction` and
`enumColoringFunction` are all declared in `src/fractal_enums.h`.

### Estimator quality knobs

There is no "sub-iterations" pass in the v2 code (`subIters` from v1 is gone); accuracy is
controlled by: `DE_thresh` / `constant_DE_threshold`, `detail_level`, `DE_factor` (step
scale, also the de-facto safety factor), `minN` (points escaping before it get their
distance raised to `detailSize`), `iteration_threshold_mode` (5x iteration budget for
normals), `interior_mode` (renders inside volumes by inverting near-surface distances), and
`advanced_quality` (delta-DE step + threshold clamps). GPU precision: the
`opencl_precision` parameter selects single or double geometry at runtime (double requires FP64
support on all selected devices). The distance-threshold and `CalcDelta` floors use `REAL_EPS`
(`1e-6f` in single precision, `1e-15` in double precision); this keeps deep-zoom hit points
close to the CPU renderer. The delta-DE perturbation floor is described above and matches the
CPU's `1e-14 * |point|` in double mode.

## Orbit traps tracked during iteration

Two distinct orbit-trap systems use the iteration loop:

1. **Fake lights** (`calcModeOrbitTrap`): distance from orbit point to a trap shape is
   accumulated as `Σ 1/d²` between `fakeLightsMinIter`/`fakeLightsMaxIter` (three passes,
   `orbitTrapIndex` 0–2, sample different orbit segments) into `out.orbitTrapR`. Shapes —
   `params::enumFakeLightsShape` (`src/common_params.hpp`, mirrored in
   `opencl/common_params_cl.hpp`), computed in `src/orbit_trap_shape.cpp`:
   `fakeLightsShapePoint`, `fakeLightsShapeLine` (length 0 = infinite line, else a centered
   segment), `fakeLightsShapeCircle`, `fakeLightsShapeSquare`, `fakeLightsShapeSphere`,
   `fakeLightsShapeCube`; the whole distance is divided by `fakeLightsThickness`, and the
   trap has position `fake_lights_orbit_trap`, size, rotation matrix and an optional
   relative-to-c center (`fakeLightsRelativeCenter`).
2. **Fractal coloring** (`calcModeColouring`): a per-iteration metric is minimized into
   `colorMin` — `enumFractalColoring` (`src/fractal_coloring.hpp`):
   `fractalColoring_None`, `fractalColoring_Standard` (|z|), `fractalColoring_ZDotPoint`
   (z·point), `fractalColoring_Sphere` (| |z−P| − sphereRadius |), `fractalColoring_Cross`
   (min component of z, optionally including w), `fractalColoring_Line` (z·lineDirection).
   `CalculateColorIndex()` combines `colorMin`, iteration count, `aux.color`, orbit traps
   and math modes into `out.colorIndex`. Details in
   [Coloring](../06-visual-effects/01-coloring.md).

`calcModeCubeOrbitTrap` is the third trap consumer: the "fractalize texture" displacement
path captures the orbit inside a cube of size `textureFractalizeCubeSize`.

## Minimum/maximum distance tracking, weighted iteration

* `colorMin` above is the running **minimum** of the chosen metric; formulas themselves also
  track minimums in `aux.color` / `aux.DE0` / `aux.dist` (dIFS formulas keep the closest
  hit of the contraction copies in `aux.dist`, which becomes the custom DE).
* In the objects-tree pass the **minimum** distance among all evaluated leaves wins the
  union, and the winning leaf's identity (`objectId`, sequence index, transformed point) is
  propagated through the boolean stack frames — see
  [Object tree](../04-objects/01-object-tree.md).
* "Weighted iteration" has two meanings in code: the per-iteration **iteration weight**
  transforms (`transfIterationWeight`, `transfIterationWeight4d`) and the hybrid
  `formula_weight` blending of step 5 above.

## Julia vs Mandel, 4D formulas, conjugation

* **Julia/Mandel choice** is a per-fractal parameter (`julia_mode`, `julia_c`,
  `fractal_constant_factor` → `seq.juliaEnabled`, `seq.juliaConstant`,
  `seq.constantMultiplier`). Mandel mode adds the sample point; Julia mode adds a constant,
  producing the companion set. `transformCommon.juliaMode` additionally lets some formulas
  replace an internal offset with the Julia c.
* **4D formulas** use the `z.w` component (initialized from `initial_waxis`): Mandelbox
  Vary Scale 4D, Aexion 4D V2, Quaternion 4D/Cubic, Hypercomplex, Bristorbrot 4D, ABox
  4D/Donut 4D/Sphere 4D/Tetra 4D, Box Fold 4D Bulb Pow 2, Mandelnest 4D, Pseudo Kleinian
  4D, transf\*4d transforms.
* **4D rotations** act in the six coordinate planes via two CVector3 angle groups,
  `rotation44a` (xy, yz, xz) and `rotation44b` (xw, yw, zw), parameters
  `transf_rotation44a` / `transf_rotation44b` (degrees, `M_PI_180` conversion in
  `formula/definition/fractal_transf_rotation4d.cpp`).
* **z-conjugation**: Mandelbar/Tricorn-style formulas negate the y term of the squared
  vector (`fractal_mandelbar.cpp`: `dd.y = -z.x*z.y` — i.e. z·conj(z) behaviour); other
  formulas (Juliabulb, Lambda, Mandelbulb Multi2) conditionally flip components
  (`if (z.x*z.y < 0) z.y = -z.y;`) to fold/conjugate the orbit.

## GPU specifics

The OpenCL kernel cannot call C++ virtuals: `src/opencl_engine_render_fractal.cpp` merges
`formula/opencl/<name>.cl` of every used formula and replaces
`// PLACEHOLDER_FOR_FORMULA_ITER` in `compute_fractal.cl` with a generated
`switch (globalSequence)` calling `<Name>Iteration(z, fractal, &aux)`. Feature blocks are
compiled in via defines (`IS_HYBRID`, `BOOLEAN_OPERATORS`, `BOX_FOLDING`,
`SPHERICAL_FOLDING`, `ITERATION_WEIGHT`, `HYBRID_NODES`, `FAKE_LIGHTS`,
`FRACTALIZE_TEXTURE`, `USE_COLORING_MODES`, `USE_FRACTAL_COLORING`). Formula IDs appear as
raw integers in the kernel (`64 = aboxMod1`, `73 = amazingSurf`, `8 = mandelbox`), so
enum changes must be mirrored manually. Per-node data arrives as
`sHybridSequenceCl` + dynamic arrays (`sequenceArray`, `fractDataArray`).

## Fractal parameter containers and `container_selector`

Every fractal in the scene owns its own `cParameterContainer`
(`cFractalContainer`, default 9 slots but growable via
`ensureCapacity()` — sections `[fractal_10]` and higher just add initialized slots). Parameter names in the
settings/keyframe world are fully qualified — `main_<name>` or `fractal<N>_<name>`.
`src/container_selector.cpp` (namespace `parameterContainer`) resolves such a name:
`ContainerSelector()` splits at the first underscore and returns either the global
`params` container ("main") or `fractal->at(N)` ("fractal0" … "fractal9"), warning and
returning `nullptr` on bad indexes; `ContainerSelectorByContainerName()` does the same
given an already-split container name. Its actual callers are the scripting system
(`src/scripts.cpp`) and the parameter randomizer (`qt/randomizer_dialog.cpp`); the same
routing logic exists as `cAnimationFrames::ContainerSelector()`
(`src/animation_frames.cpp`), used by `src/settings.cpp` and `src/keyframes.cpp` when
loading animation tracks — this is how a keyframe on, say, `fractal2_power` reaches the
right formula's container. See
[Parameter system](../02-parameters-and-files/01-parameter-system.md).

## Color/iteration outputs of the iteration

`Compute`/`Fractal` return more than distance: final orbit point `z`, iteration count
`iters` (1-based), `colorIndex` (coloring pass), `orbitTrapR` (fake lights), and the
`maxiter` flag (inside vs escaped). These feed normal vectors, AO, fog-by-iteration and
the palette; the full coloring chain is in [Coloring](../06-visual-effects/01-coloring.md).
The old v1 `colorFromDistance()` helper no longer exists — distance-based coloring today is
produced by the `calcModeColouring` pass and the material's fractal-coloring settings.

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md) ·
  [Code architecture](../01-overview/02-code-architecture.md) ·
  [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md) ·
  [Fract file format](../02-parameters-and-files/02-fract-file-format.md) ·
  [Compatibility and import](../02-parameters-and-files/03-compatibility-and-import.md)
- [Formula library](02-formula-library.md) ·
  [Fusions and sequences](03-fusions-and-sequences.md) ·
  [Transformations](04-transformations.md) ·
  [Custom formulas](05-custom-formulas.md)
- [Object tree](../04-objects/01-object-tree.md) ·
  [Materials](../04-objects/03-materials.md)
- [Render pipeline](../05-rendering/01-pipeline.md) ·
  [Calculation modes](../05-rendering/02-calculation-modes.md) ·
  [Netrender](../05-rendering/03-netrender.md)
- [Coloring](../06-visual-effects/01-coloring.md) ·
  [Lights](../06-visual-effects/02-lights.md) ·
  [AO and GI](../06-visual-effects/03-ao-gi.md) ·
  [Volumetrics](../06-visual-effects/05-volumetrics.md)
- [Camera](../07-camera/01-camera.md)
- [Main window](../09-interface/01-main-window.md)
