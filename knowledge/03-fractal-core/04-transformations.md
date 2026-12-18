# Transformations and Foldings Inside the Iteration Loop

Beyond the geometric placement done by the objects tree (position/rotation/scale/repeat of
whole objects — see [Object tree](../04-objects/01-object-tree.md)), Mandelbulber applies
*iterative* transformations to the orbit vector `z` on **every iteration**. This document
describes where those hooks sit in the loop, the family of free `transf_*` transformation
formulas, the dIFS custom-DE group, and how all of it is serialized and configured.

> Naming note: the current codebase has **no "sequence folding" / "formula folding" /
> "formula transformation" parameter slots** (no `fold_enabled_N` / `transf_type_N` names
> exist anywhere, in sources or history). The equivalent machinery is: (1) two *common*
> foldings applied to the whole sequence, (2) transformations implemented as ordinary
> formulas that are sequence members, and (3) foldings hard-wired inside individual formulas.

## Hooks inside the iteration loop (CPU and OpenCL)

The main loop of `Compute<Mode>()` (`src/compute_fractal.cpp`) and its GPU twin `Fractal()`
(`opencl/engines/compute_fractal.cl`) executes, per iteration, strictly in this order:

1. **Sequence lookup** — `seq->GetSequence(i)` picks which member (fractal formula *or*
   transformation, see [Fusions and sequences](03-fusions-and-sequences.md)) runs now.
2. **Common box folding** — `BoxFolding(z, &in.common->foldings, aux)` if `boxEnable`
   (`box_folding`). Per component: when `|z.comp| > boxLimit`,
   `z.comp = ±boxValue − z.comp` (TGlad-style mirror), plus `aux.color *= 0.9`.
   Implemented in `formula/definition/legacy_fractal_transforms.{hpp,cpp}` (CPU) and
   `opencl/engines/basic_foldings.cl` (GPU, compiled in only when a folding is enabled;
   defines `-DBOX_FOLDING`, `-DSPHERICAL_FOLDING` from `src/opencl_engine_render_fractal.cpp`).
3. **Common spherical folding** — `SphericalFolding` if `sphericalEnable`
   (`spherical_folding`, `spherical_folding_inner/outer`): inside the inner sphere
   `z *= outer²/inner²`; in the shell between inner and outer radius `z *= outer²/r²`;
   each branch multiplies `aux.DE` by the same factor (an inversion changes the derivative)
   and darkens `aux.color`.
4. **Formula body** — `fractalFormulaFunction->FormulaCode(z, fractal, aux)` on CPU; on GPU
   the generated `switch (globalSequence)` injected at the `// PLACEHOLDER_FOR_FORMULA_ITER`
   marker calls `XxxIteration(z, fractal, &aux)`. This is where *built-in* foldings and all
   *free transformations* happen.
5. **c addition** — the `addCConstant` step (Mandel/Julia constant, aboxMod1/amazingSurf x/y
   swap); not a transformation hook, detailed in
   [Distance estimator](01-distance-estimator.md).
6. **Weight blending** — hybrid `SmoothCVector` of pre/post states (`-DITERATION_WEIGHT`).
7. **NaN and bailout checks.**

The two common foldings (steps 2–3) are stored in `sFractalFoldings` inside `sCommonParams`
(`src/common_params.hpp`; filled from `box_folding`, `box_folding_limit`, `box_folding_value`,
`spherical_folding`, `spherical_folding_inner/outer` in `src/fractparams.cpp`). They apply to
*every* member of the sequence before the member runs. Caveat: **no Qt widget references these
parameters anymore** — they survive as engine features driven from `.fract` files or
`-O` overrides; folding in the GUI is done with `T>…` transformation formulas instead.

## Transformations are formulas: the `transf_*` family

There are ~214 transformation entries in `enumFractalFormula`
(`formula/definition/all_fractal_list_enums.hpp`) with id ranges:

| Id range | Content |
| --- | --- |
| 1–~200 | fractal formulas (plus `transfPlatonicSolid = 56`, historically a formula) |
| 1001–1160 | free transformations (`transfAddConstant = 1001` …) |
| 1600–1646 | dIFS custom-DE transformations (`transfDIFSBox = 1600` …) |
| 2000–2002 | hybrid coloring members (`transfHybridColor`, `transfHybridColor2`, `transfDIFSHybridColor`) |
| 2100+ | experimental (`testing`, `testingTransform`, …) |
| 10000 | `custom` (user formulas, see [Custom formulas](05-custom-formulas.md)) |

Each follows the triplet convention of the formula library
([Formula library](02-formula-library.md)):

* `formula/definition/fractal_transf_<name>.cpp` — the master CPU implementation
  (`cFractalTransf<Name>::FormulaCode`), with `nameInComboBox = "T>Box Fold"` etc.;
* `formula/opencl/transf_<name>.cl` — the OpenCL twin, **auto-generated** from the C++ by
  `tools/populate_ui_information.py` (the header of every such file carries a "DO NOT EDIT"
  notice and the type map `double→REAL`, `CVector3→REAL3`, `CVector4→REAL4`);
* `formula/ui/transf_<name>.ui` — the parameter panel, also generated; loaded dynamically by
  `cAbstractFractal::getUiFilename()`.

A transformation is used by adding a fractal object (usually inside a hybrid group) and
selecting it in the formula combo — it then occupies iterations in the sequence like any
formula. Most declare `DEFunctionType = withoutDEFunction`,
`DEAnalyticFunction = analyticFunctionNone`, `cpixelAddition = cpixelDisabledByDefault` and
do the DE bookkeeping themselves (see below), because the global "add c" step between them is
what keeps the orbit moving.

### Categories and examples

`formula/definition/all_fractal_list.cpp` groups them with section comments
("Abs Transforms", "Add Transforms", "Add Cpixel Transforms", "Benesi Transforms", "Box Fold
Transforms", "R Power Transforms", "Rotation Transforms", "Scale Transforms", "Trig
Transforms", "Spherical Transforms", "Surf Transforms"; the combo box shows the same headings,
inserted by `cFractalObject::Init()` via `insertHeader`, rendered by
`cFormulaComboBox::populateItemsFromFractalList` — with a pinned `*** Favourites ***` block
placed after "None"/"Custom OpenCL formula" when the user marked favourites
(see [Formula library](02-formula-library.md))):

| Category | Representative enum values (`nameInComboBox`) | What they do |
| --- | --- | --- |
| Translation / addition | `transfAddConstant` ("T>Add Constant"), `transfAddConstant4d`, `transfAddConstantVaryV1`, `transfBoxOffset`, `transfSphericalOffset`, `transfAddNorm` | `z += transformCommon.additionConstant…` offsets (4D variants touch `z.w`) |
| C-pixel / iteration c | `transfAddCpixel` ("T>Add Cpixel") + ~12 variants (axis swap, rotated, tile, scator, sphere fold, invert…) | `z += aux.c` — the Julia-style constant addition exposed as a free step |
| Rotation | `transfRotation` ("T>Rotation"), `transfRotation4d`, `transfRotationAboutVec3` ("T>Rotation About Vec3"), `transfRotationFolding`, `transfRotationChebyshev`, `transfRotationVaryV1`, `transfRotationM3D`, `transfMultipleAngle` ("T>Multiple angle") | rotate by Euler angles or around an arbitrary axis; `T>Multiple angle` maps `z` to spherical angles, multiplies both by `transformCommon.multiplication` and restores the radius (kaleidoscopic angle doubling, DE untouched) |
| Scale | `transfScale` ("T>Scale", uniform: `z *= scale; aux.DE = aux.DE·|scale| + 1`), `transfScale3d` (per-axis), `transfScale4d`, `transfScaleVaryV1/VCL/V212/Multi`, `transfScaleOffset` | size changes; every scale touches `aux.DE` |
| Box / folding mirrors | `transfBoxFold` ("T>Box Fold"), `transfBoxFoldXYZ`, `transfBoxFold4d`, `transfBoxFold4dInfy`, `transfBoxFold4dTglad`, `transfBoxFoldVaryV1`, `transfSurfBoxFold*`, `transfBoxTiling*`, `transfBlockify`, `transfMengerFold`, `transfOctoFold`, `transfQuaternionFold`, `transfFoldingTetra3d`, `transfMandalayFold*`, `transfDiagonalFold`, `transfAbsAddTgladFold` | mirror/reflect `z` about planes `transformCommon.foldingLimit/foldingValue` (fold is an isometry — DE untouched) |
| Spherical fold / inversion | `transfSphericalFold` (+ ABox/4D/CHS/Cuboid/Parab/Vary/Pwr variants), `transfSphericalInv` (+ C/V2/V3/V4/Pnorm), `transfAddSphericalInvert`, `transfReciprocal3/4d`, `transfInvCylindrical` | Kelvin-type inversion `z *= k/r²` with matching `aux.DE` growth |
| Trig | `transfSinOrCos`, `transfSinAndCos`, `transfSinAdd`, `transfSinTan`, `transfSincos*`, `transfAddExp2z` | component-wise `sin/cos` mixing ("kaleidoscopic" chaos) |
| Benesi | `transfBenesiT1…T5b`, `transfBenesiCubeSphere` / `SphereCube`, `transfBenesiMagForward/Backward`, `transfBenesiMagTransforms` | the Benesi cube↔sphere / modular transforms |
| Fold planes / symmetry | `transfPlatonicSolid`, `transfPolyFoldSymXY/SymMulti/Atan/Atan2`, `transfSurfFoldMulti` | fold against normal sets of the generalized fold box (`sFractalGeneralizedFoldBox`: `Nv_tet[4]…Nv_box5[7]`, `sides_*` counts, `enumGeneralizedFoldBoxType` = foldTet/foldCube/foldOct/foldDodeca/foldOctCube/foldIcasa/foldBox6/foldBox5) |
| "Z-conjugate"-type flips | `transfZvectorAxisSwap` ("T>Zvector Axis Swap") permutes x/y/z/w among six `OrderOfXYZ` modes and optionally negates the z component (`z.z = -z.z` under `functionEnabledzFalse`) | axis swap / conjugation; pure permutation, `aux.DE` untouched |
| Control | `T>Iteration Weight`, `T>DE Controls`, `T>DE Linear Cube`, `T>Low Res Mode`, `T>Initial 4D`, `T>Hybrid Color*` | tweak DE, `aux.r` signalling, w-axis or color state rather than shape |

A concrete example — `cFractalTransfBoxFold::FormulaCode`
(`formula/definition/fractal_transf_box_fold.cpp`) mirrors x/y/z when they exceed
`fractal->mandelbox.foldingLimit` to `±mandelbox.foldingValue`, and adds
`mandelbox.color.factor.x/y/z` to `aux.color` in three selectable modes — no DE change, since
folding is an isometry. `cFractalTransfScale::FormulaCode` instead updates
`aux.DE = aux.DE * fabs(scale) + …`.

### Rotation data path

All transform formulas share `sFractalTransformCommon` (`src/fractal.h`, "common parameters
for transforming formulas"): dozens of preset vectors (`offset…`, `additionConstant…`,
`scale3D…`) plus `rotation`, `rotation2`, `rotationXYZ`, `rotationVary`, `rotation44a/b` and
the precomputed matrices. The matrices are built once per render setup in the `sFractal`
constructor (`src/fractal.cpp`): `rotationMatrix.SetRotation2(rotation * M_PI_180)` (degrees →
radians), `rotationMatrixXYZ.SetRotation4(...)`, etc. Axis-angle rotation uses
`CVector4::RotateAroundVectorByAngle(axis, angle)` (`src/algebra.hpp`; GPU twin in
`opencl/opencl_algebra.h`). The `transf_*` .cl bodies simply apply the matrix: `z =
Matrix33MulFloat4(fractal->transformCommon.rotationMatrix, z)` style.

## Built-in formula foldings vs free transformations

Two distinct mechanisms coexist:

* **Built-in foldings** — many formulas fold internally as part of their algebra: Mandelbox
  folds against `mandelbox.foldingLimit/foldingValue` (and the fixed/min radius spheres
  `mandelbox_folding_fixed_radius` / `mandelbox_folding_min_radius`, with two fold-rotation
  matrix sets `rot[MANDELBOX_FOLDS][3]`) inside `fractal_mandelbox.cpp`; `kaleidoscopicIfs` keeps
  its own IFS folding planes (`sFractalIFS`); Aexion folds in its trig body; a dozen ABox
  variants embed box/surf folds. These cannot be reordered — they define the formula.
* **Free transformations** — the `transf_*` family above, interleaved with real formulas in a
  hybrid sequence in user-chosen order.

Historically Mandelbulber 1.x exposed *foldings as formulas*: the legacy enum
(`src/old_settings.hpp`, `enumOldFractalFormula`) contains `invertX/Y/Z/R = 22…25`,
`sphericalFold = 26`, `scaleX/Y/Z = 28…30`, `offsetX/Y/Z = 31…33`, `angleMultiplyX/Y/Z =
34…36`, `generalizedFoldBox = 37` — the direct ancestors of today's `transf_*` set. On import
(`src/old_settings.cpp`) these "formula" slots become sequence members again, matching the
modern model.

## The dIFS family (custom-DE transformations)

`formula/opencl/transf_difs_*.cl` + `formula/definition/fractal_transf_difs_*.cpp` — ~48
transformations (ids 1600+) plus 14 full dIFS *formulas* (section "custom DE - dIFS
formulas": `dIFSBoxV1`, `dIFSTorus`, `dIFSMenger`, `dIFSSphere`, `dIFSAmazingIfs`,
`dIFSMultiV1`…). All declare `DEFunctionType = customDEFunction` /
`DEAnalyticFunction = analyticFunctionCustomDE`: instead of growing `aux.DE`, they measure
distance to a geometric trap each iteration and keep the closest one. From
`fractal_transf_difs_grid.cpp`:

```cpp
double xFloor = fabs(zc.x - size * floor(zc.x / size + 0.5f));   // tile the plane
double grid   = sqrt(gridXY*gridXY + zc.z*zc.z);                // distance to grid wire
aux.dist = min(aux.dist, (grid - offset) / (aux.DE + 1.0));     // custom DE update
```

(`aux.dist` starts at 1000; the final distance is `out->distance = aux.dist`.) Sub-families
by example: **grids** (`grid`, `grid_v2/v3`, `hextgrid2`, `tri_grid`), **tori** (`torus`,
`torus_v2/v3/v4`, `torus_grid`, `torus_menger`, `torus_twist`), **spheres** (`sphere`,
`sphere_grid(_v2/_v3)`), **clip planes** (`clip_plane`, `clip_custom` — they set
`aux.DE0 = min(...)` as a *clip* value that feeds `aux.dist`), **folding boxes** (`box`,
`box_v2/v3`, `box_frame`), plus solids (prism, cylinder, ellipsoid, octahedron, diamond,
hexprism, tube, helix, spring, gear, heart, piriform, supershape, polyhedra, chessboard,
cayley2). A dIFS member forces the whole sequence's `DEFunctionType` to `customDEFunction`
(`CreateSequence()` in `src/hybrid_fractal_sequences.cpp`); the GPU mirrors the DE choice with
`-DDELTA_DIFS_DE` etc.

## Serialization: what actually lands in the .fract file

There is no `fractalFormulas` / `transf_type_N` list. A transformation sequence is expressed
with the standard objects-tree + per-fractal parameters:

```
[main_parameters]
node_0001_definition hybrid 1,1,10,0,100;
node_0002_definition mandelbox 2,2,1,1,1;
node_0003_definition transf_box_fold 3,3,1,1,3;
...
[fractal_1]
formula 8;
formula_iterations 2;
```

* `node_NNNN_definition` — `<internalName> id,id,type,parentId,objectId[,displayOrder]`
  (type 1 = fractal, 10 = hybrid; the internal name of the chosen formula/transformation is
  embedded here; written by `MakeNodeDefinition()` and `cObjectsTreeWidget::onFormulaChanged`).
* `[fractal_K]` sections — per-slot parameters, including `formula <enum id>` (numeric,
  `InitFractalParams()` in `src/initparameters.cpp`), `formula_iterations`, `formula_weight`,
  `formula_start_iteration`, `formula_stop_iteration`, `dont_add_c_constant`,
  `check_for_bailout`, and every `transf_*`-specific `transf_…`, `mandelbox_…` parameter the
  formula reads via `sFractal`.
* Legacy files with flat `formula_N`, `boolean_operator_N`, `formula_start_iteration_N` names
  are resolved by `TryResolveLegacyFractalParam()` / `MigrateToObjectsTree()` in
  `src/objects_tree_migrator.cpp`.

## Where the user configures transformations

* **Fractal dock** (`qt/dock_fractal.cpp` hosting `qt/objects_tree_widget.cpp`): add fractal
  objects, group them into a **Hybrid fractal** container node; each selected fractal node
  builds a `cFractalObject` editor (`qt/fractal_object.cpp`) whose searchable, iconed
  `cFormulaComboBox` lists formulas *and* transformations with headings ("*** Transforms ***",
  "Custom DE - dIFS Transforms", …). The per-formula `formula_iterations/weight/start/stop`
  spinners (same editor, `frame_iterations_formula`) are enabled only for fractals inside a
  hybrid group (`isFractalInHybridGroup`).
* The transformation's own parameters come from its generated `formula/ui/transf_*.ui`
  panel — loaded live (`MyUiLoader`), widget names bound to parameters by the
  `spinbox_…/checkBox_…/comboBox_…` naming convention (`src/automated_widgets.cpp`).
* A **Hybrid sequence preview** table (iteration → formula icon) is built for every hybrid
  node by `cObjectsTreeWidget::buildHybridSequencePreview()`, reusing
  `cHybridFractalSequences` so the UI matches the renderer.
* Common foldings (`box_folding`, `spherical_folding`) have no widget today; legacy scenes
  still carry them and both engines honour them.

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md) ·
  [Code architecture](../01-overview/02-code-architecture.md) ·
  [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md) ·
  [Fract file format](../02-parameters-and-files/02-fract-file-format.md) ·
  [Compatibility and import](../02-parameters-and-files/03-compatibility-and-import.md)
- [Distance estimator](01-distance-estimator.md) ·
  [Formula library](02-formula-library.md) ·
  [Fusions and sequences](03-fusions-and-sequences.md) ·
  [Custom formulas](05-custom-formulas.md)
- [Object tree](../04-objects/01-object-tree.md) ·
  [Primitives](../04-objects/02-primitives.md)
- [Render pipeline](../05-rendering/01-pipeline.md) ·
  [Calculation modes](../05-rendering/02-calculation-modes.md)
- [Coloring](../06-visual-effects/01-coloring.md)
- [Main window](../09-interface/01-main-window.md) ·
  [Docks](../09-interface/02-docks.md)
