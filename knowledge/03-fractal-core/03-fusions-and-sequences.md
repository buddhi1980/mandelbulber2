# Fusions and Sequences — Combining Multiple Formulas

Mandelbulber does not "fuse" two formulas by mixing their outputs. Instead a single orbit
vector `z` is iterated through an ordered *sequence* of formulas and transformations
(`cHybridFractalSequences`), with optional per-formula weight blending. This document covers
the sequence model, how iterations are split between members, how blending works on CPU and
OpenCL, and the status of the legacy systems ("nine fractals", MB1 hybrids, fusion modes,
`cMorph`) that preceded it.

> **Important:** there are **no fusion-mode enums** (real / imaginary / min / max / average /
> smooth / solid / void …) in this codebase. `src/fractal_enums.h` contains only
> `enumDEMethod`, `enumDEFunctionType`, `enumCPixelAddition`, `enumDEType`,
> `enumDEAnalyticFunction` and `enumColoringFunction`; `src/fractal.h` has no fusion field.
> A search of the sources and of the whole git history finds no such enum — the word "fusion"
> appears only as the Qt "Fusion" UI style and inside "diffusion" (textures). Do not look for
> formula2/formula3 slots either; the modern replacement is described below.

## The sequence data model

`cHybridFractalSequences` (`src/hybrid_fractal_sequences.{h,cpp}`) builds one sequence per
*hybrid node* and per *standalone fractal node* of the objects tree
(`CreateSequences()` walks the rendering nodes, collects the child fractal `userObjectId`s of
each `enumNodeType::hybrid` group, and writes the final index back into
`node.hybridSequenceIndex`). Both the CPU distance traversal (`src/calculate_distance.cpp`)
and the OpenCL buffer builder (`src/opencl_dynamic_data.cpp`) resolve formulas exclusively
through these sequences.

Two nested structs carry everything the iteration engine needs:

| Struct | Key fields | Meaning |
| --- | --- | --- |
| `sSequence` | `seqence` (`std::vector<int>`, note the typo kept in the code) | iteration → fractal-slot table |
| | `length`, `tableLength` | valid sequence end; table size = `formulaMaxiter * 5` |
| | `numberOfFractalsInTheSequence`, `fractData` | members of the sequence |
| | `formulaMaxiter`, `isHybrid`, `juliaEnabled`, `juliaConstant`, `constantMultiplier`, `initialWAxis` | orbit setup shared by all members |
| | `DEType`, `DEFunctionType`, `DEAnalyticFunction`, `coloringFunction` | combined DE / coloring mode chosen from the members |
| | `sequenceArrayOffset`, `fractDataArrayOffset`, `formulaBaseIndex` | positions in the OpenCL dynamic-data buffer |
| `sFractalData` (one per member) | `fractalParameters` (full `sFractal`), `fractalFormulaObject` | the formula itself |
| | `formulaIterations`, `formulaWeight`, `formulaStartIteration`, `formulaStopIteration` | the "fusion" knobs (see below) |
| | `bailout`, `checkForBailout`, `addCConstant`, `useAdditionalBailoutCond` | escape behaviour per member |

The OpenCL mirrors are `sHybridSequenceCl` / `sHybridFractalDataCl`
(`opencl/hybrid_sequence_cl.h`); they are serialized into the dynamic data buffer including
the *whole* `seqence` table so the tail behaves identically on both engines
(`BuildHybridSequenceData` in `src/opencl_dynamic_data.cpp`).

## Splitting iterations across members

The table is generated in `CreateSequence()` (`src/hybrid_fractal_sequences.cpp`):

* `tableLength = max(1, formulaMaxiter) * 5`; the multiplier covers the iteration-threshold
  mode where the render loop runs `5 × formula_maxiter` (`maxiterMultiplier` in
  `src/calculate_distance.cpp`; the GPU coloring pass uses `× 4`).
* For every iteration `i`, members that are `fractal::none` or (in a hybrid) whose `i` lies
  outside `[formulaStartIteration … formulaStopIteration]` are skipped by a round-robin
  search over the member list.
* The selected member is stored in `seqence[i]`; after it has been used `formulaIterations`
  times the search advances to the next member (wrapping at the end of the list). So the
  members *alternate* — formula A for N iterations, then B for M, then A again, etc. — which
  is what creates interlocking fractal shapes.
* `seq.length` marks the first index where no member was in range (used as the iteration
  limit by the nebula code). The legacy 9-slot behaviour ("none" slots terminating the orbit)
  is emulated: with fewer than 9 real formulas the tail entries become `-1`, which
  `Compute()`/`Fractal()` interpret as the old `none` slot and end the orbit; with ≥ 9
  formulas the list simply keeps cycling.
* `GetSequence(i)` clamps past the end to the last table entry (identical CPU/GPU fallback).

Per-member defaults come from the per-fractal parameter containers: `formula` (enum id),
`formula_iterations` (1), `formula_weight` (1.0), `formula_start_iteration` (0),
`formula_stop_iteration` (250), `dont_add_c_constant`, `check_for_bailout`,
`fractal_enable` — registered in `src/initparameters.cpp` and read into `sFractal` in
`src/fractal.cpp`. Bailout: with `use_default_bailout` a hybrid uses the **maximum** of all
members' `defaultBailout`; otherwise the global `bailout` parameter applies.

## Blending math (CPU and OpenCL)

This is the closest thing to "fusion" in the current engine. In `Compute<Mode>()`
(`src/compute_fractal.cpp`) — and line-for-line in `Fractal()`
(`opencl/engines/compute_fractal.cl`) — when `seq->isHybrid`:

```cpp
CVector4 tempZ = z;              // state before the formula
double tempAuxDE = aux.DE;
double tempAuxColor = aux.color;
... FormulaCode(z, ...) ...      // or the generated XxxIteration() call on GPU
if (fractData.formulaWeight > 0.0)   // weight 0 → member is a no-op
...
double k = fractData.formulaWeight;
if (k < 1.0) {
    z       = SmoothCVector(tempZ, z, k);          // blend pre/post orbit point
    aux.DE    = aux.DE * k + tempAuxDE * (1-k);    // blend derivative
    aux.color = aux.color * k + tempAuxColor * (1-k);
}
```

`SmoothCVector(v1, v2, k)` (`src/common_math.cpp`, `opencl/opencl_algebra.h`) interpolates
*direction and length separately*: `result = normalize(v1·(1−k) + v2·k) · (|v1|·(1−k) + |v2|·k)`,
which avoids cutting corners through the origin. On the GPU the blending block is compiled
only with `-DITERATION_WEIGHT` (set when any member has weight ≠ 1), and the
pre/post-formula guard only with `-DIS_HYBRID` / `-DBOOLEAN_OPERATORS`
(`src/opencl_engine_render_fractal.cpp`).

The special members `T>Iteration Weight` (`transf_iteration_weight`, id 1028) and
`T>Iteration Weight 4D` implement a *runtime* version of the same idea: they scale `z`
against a stored previous point (`z = z·scale + zA·offset …`) and adjust `aux.DE`, so a
sequence can smooth its own orbit without the weight parameter.

## Combined DE function and coloring of a sequence

Because members disagree about the DE function, `CreateSequence()` votes: each member's
`getDeFunctionType()` is weighted by its `formulaIterations` and the most-used one becomes
`seq.DEFunctionType` (a dIFS member forces `customDEFunction`). If any member declares
`DEType = deltaDEType` (or the user forces it via `delta_DE_method`), the *whole sequence*
falls back to numerical delta-DE. The resulting per-sequence DE functions (`linear`,
`logarithmic`, `pseudoKleinian`, `josKleinian`, `custom`, `maxAxis`) are applied exactly as
described in [Distance estimator](01-distance-estimator.md).

Hybrid coloring (`isHybrid == true` branch of `CalculateColorIndex`,
`src/fractal_coloring.cpp` / `opencl/fractal_coloring_cl.hpp`) sums three orbit accumulators:

```cpp
colorIndex = colorMin * 1000.0 + aux.color * 100.0 + min(r/|DE|, 20.0) * 5000.0;
```

(optionally each scaled by `hybrid_orbit_trap_scale1`, `hybrid_aux_color_scale1`,
`hybrid_rad_div_de_scale1` when `extra_color_options_enabled`). The `T>Hybrid Color`,
`T>Hybrid Color 2` and `T>DIFS Hybrid Color` members (ids 2000–2002) inject extra orbit-trap
terms into `aux.colorHybrid` / `aux.temp1000`, which the same coloring code adds; `T>Hybrid
Color 2` also writes `aux.old_z` each step as its memory of the previous orbit point.

## Morphing — what `cMorph` really is

`src/morph.{hpp,cpp}` (`cMorph`) is **not** formula morphing. It interpolates single
*parameters* over animation frames using linear, Catmull-Rom, or GSL splines (Akima, cubic,
Steffen — `gslSplineType`), with `*Angle` variants that take the short way around 360°. It is
used by `src/keyframes.cpp` / `src/animation_frames.cpp`. The interpolation style per
parameter comes from `enumMorphType` in `src/one_parameter.hpp` (`morphNone`, `morphLinear`,
`morphCatMullRom`, `morphAkima`, `morphCubic`, `morphSteffen` + angle variants).

"Formula morphing" in the practical sense is achieved by animating the sequence knobs, which
are registered with morphable types: `formula_weight` and `formula_start_iteration` /
`formula_stop_iteration` use `morphAkima` (`src/initparameters.cpp`), so keyframes can slide
blend factors and iteration ranges over time — the objects-tree UI tooltip for the hybrid
group says exactly this ("… allowing morphing between them"). See
[Keyframes](../08-animation/01-keyframes.md).

## Fractal containers and `cContainerSelector`

Two similarly named things must not be confused with geometric containers:

* `cFractalContainer` (`src/fractal_container.{cpp,hpp}`, global `gParFractal`) is simply the
  growable list of per-fractal parameter containers (initialized with 9, extended on demand
  via `ensureCapacity()`; `resize()` fully initializes each added slot — `InitFractalParams()`
  plus the container name `fractal0`, `fractal1`, … — so files with `[fractal_10]` and higher
  load correctly).
  `isUsedCustomFormula()` scans them for modified `formula_code` (see
  [Custom formulas](05-custom-formulas.md)).
* `cContainerSelector` (`src/container_selector.{cpp,hpp}`) routes a fully-qualified
  parameter name (`main_hybrid_fractal_enable`, `fractal2_power`, …) to the right container
  by its prefix; it is used by the animation code (`src/animation_frames.cpp`) so keyframes
  can address any fractal slot. It contains **no shape types** — nothing here "cuts"
  geometry.

Geometric cutting/composition lives in the objects tree instead: boolean group nodes
(`booleanAdd`, `booleanMul`, `booleanSub`, `smooth_de_combine_*`) and primitives — see
[Object tree](../04-objects/01-object-tree.md). The legacy "Limits" box
(`limits_enabled`, `limit_min`, `limit_max`) clips the whole scene to a box (Rendering Engine
dock, "Limits" tab); the old MB1 intersection limits (`bmin/bmax/cmin/cmax` in
`src/old_settings.hpp`) are converted to it during import.

## Nebula sequences

"Nebula" is a separate **OpenCL-only render engine**
(`cOpenClEngineRenderNebula`, `src/opencl_engine_render_nebula.*`, kernel
`opencl/engines/nebula.cl`), not a shader on the background. It samples the *same* hybrid
sequences: `SetParameters()` reuses `cHybridFractalSequences` to collect formulas (including
custom ones) and sets `-DIS_HYBRID`, `-DITERATION_WEIGHT`, `-DNEBULA_MODE`; per-sequence
scalar/enum data is packed as `sNebulaSequenceCl` (`opencl/nebula_sequence_cl.h`) via
`BuildNebulaSequenceData()` in `src/opencl_dynamic_data.cpp`, using `seq.length` (the valid
sequence end) as the orbit termination point. The kernel scatters colored particles — from
escaped orbits (`nebula_outer_enabled`) and/or surviving interior points
(`nebula_inner_enabled`) — along each iteration segment, with gradients driven by the point
coordinates and iteration number (`nebula_x/y/z_axis_colors`, `nebula_iterations_colors`,
`nebula_color_mixing`: `lighten`/`darken`/`darkenByBrightness`) and optional
grid quantization (`nebula_grid_domain_enabled`, `nebula_x_grid_size`…).

Users enable it in the **Rendering Engine dock → "Nebula mode" tab**
(`groupCheck_nebula_mode` in `qt/dock_rendering_engine.ui`); parameters: `nebula_mode`,
`nebula_brightness`, `nebula_constant_brightness`, `nebula_samples_per_pixel`,
`nebula_min_iteration`, plus the auto-brightness buttons. Enabling it forces
`objects_tree_enable` and bypasses the normal render job path
(`src/render_job.cpp`, `cRenderingConfiguration::IsNebulaMode()`); netrender and progressive
rendering are disabled in this mode (`src/rendering_configuration.cpp`).

## Legacy: the "nine fractals" system

`cNineFractals` (`src/nine_fractals.{hpp,cpp}`) is a **tombstone class**: its constructor
discards both arguments with `Q_UNUSED` and the comment says *"cNineFractals is going to be
deprecated and replaced by cHybridFractalSequences"* (commit `13ec31475` "cNineFractal was
almost completely deleted"). Nothing instantiates it anymore; the include in
`qt/custom_formula_editor.cpp` / `qt/settings_browser.cpp` is a leftover. Its header still
warns to port changes to `opencl/fractal_sequence_cl.h`, which now only holds the shared
enum typedefs (`enumDETypeCl`, `enumDEFunctionTypeCl`, …).

What the old system was, and where its ghosts live:

* Up to **9 flat formula slots** in the pre-objects-tree `.fract` format: indexed
  parameters `formula_N`, `formula_iterations_N`, `formula_start_iteration_N`,
  `boolean_operator_N`, `dont_add_c_constant_N`, `julia_mode_N`, … (`maxLegacyFractals = 9`
  in `src/objects_tree_migrator.cpp`). The hybrid flag was `hybrid_fractal_enable`;
  booleans were combined with `boolean_operator_N` (0→`booleanMul`, 2→`booleanSub`,
  else `booleanAdd`, `ToNodeType()`).
* The **negative `none` marker** in the sequence table and the "repeat last entry" clamp in
  `GetSequence()`/`Fractal()` reproduce the 9-slot wrap-around search; the legacy
  `repeat_from` slot is converted to per-formula iteration ranges by
  `MigrateRepeatFromToIterationRanges()` during load.
* Mandelbulber 1.x files stored a 5-slot hybrid (`HYBRID_COUNT = 5`,
  `hybridFormula[5]`/`hybridIters[5]`/`hybridPower[5]`/`hybridCyclic` in
  `src/old_settings.hpp`); `src/old_settings.cpp` converts them into the modern per-fractal
  containers (mapping `hybridPower` onto `power` or `mandelbox_scale` depending on the
  formula).
* The old `formula_N` values are enum ids of `enumFractalFormula` (e.g. `formula 8` =
  mandelbox, as in `deploy/share/mandelbulber2/examples/hybrid002.fract`);
  `GetFormulaName()` translates them to internal names when writing the new
  `node_NNNN_definition` strings. See
  [Compatibility and import](../02-parameters-and-files/03-compatibility-and-import.md).

Today there is **no limit** on the number of formulas in a sequence (the
`NUMBER_OF_FRACTALS` cap was removed); sequences are created dynamically from the objects
tree.

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md) ·
  [Code architecture](../01-overview/02-code-architecture.md) ·
  [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md) ·
  [Fract file format](../02-parameters-and-files/02-fract-file-format.md) ·
  [Compatibility and import](../02-parameters-and-files/03-compatibility-and-import.md)
- [Distance estimator](01-distance-estimator.md) ·
  [Formula library](02-formula-library.md) ·
  [Transformations](04-transformations.md) ·
  [Custom formulas](05-custom-formulas.md)
- [Object tree](../04-objects/01-object-tree.md) ·
  [Materials](../04-objects/03-materials.md)
- [Render pipeline](../05-rendering/01-pipeline.md) ·
  [Calculation modes](../05-rendering/02-calculation-modes.md)
- [Coloring](../06-visual-effects/01-coloring.md) ·
  [Volumetrics](../06-visual-effects/05-volumetrics.md)
- [Keyframes](../08-animation/01-keyframes.md)
- [Dialogs](../09-interface/03-dialogs.md)
