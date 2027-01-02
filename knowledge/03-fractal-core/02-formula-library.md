# The Formula Library — `formula/`

Every fractal surface in Mandelbulber is produced by a *formula*: a small piece of code that
maps an orbit point `z` one step forward (`z ← f(z)`) while maintaining the distance-estimator
auxiliary values. The library is huge and strictly organized: **493 registered classes**
(CPU), each with an OpenCL twin (`.cl`) and a UI description (`.ui`). This document explains
how a formula is defined and registered, what the catalogue contains, and how formulas are
selected and parameterized. The iteration engine around them is described in
[Distance estimator](01-distance-estimator.md).

## Anatomy of one formula

A formula is a `cAbstractFractal` subclass
(`formula/definition/abstract_fractal.h`) living in
`formula/definition/fractal_<internalName>.cpp`:

```cpp
cFractalMandelbulb::cFractalMandelbulb() : cAbstractFractal()
{
    nameInComboBox  = "Mandelbulb";          // shown in the UI combo
    internalName    = "mandelbulb";          // key for ui/.cl/.png/.fract files
    internalID      = fractal::mandelbulb;   // enumFractalFormula value
    DEType          = analyticDEType;        // analytic vs delta DE
    DEFunctionType  = logarithmicDEFunction; // used in hybrid sequences
    cpixelAddition  = cpixelEnabledByDefault;// add the pixel c automatically?
    defaultBailout  = 10.0;                  // automatic bailout radius
    DEAnalyticFunction = analyticFunctionLogarithmic; // DE for single fractal
    coloringFunction   = coloringFunctionDefault;
}

void cFractalMandelbulb::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{ ... }
```

`cAbstractFractal` declares the pure virtual
`FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)` — the formula mutates
`z` in place and updates `aux` (`DE`, `color`, `r`, …). The `FRACTAL_CLASS(name)` macro
generates the class declaration. All classes are declared in
`formula/definition/all_fractal_definitions.h` and instantiated by
`DefineFractalList(QList<cAbstractFractal*>*)` in `all_fractal_list.cpp`, which fills the
global `newFractalList` (493 appends; the `custom` formula object is appended only under
`#ifdef USE_OPENCL`). List order defines the combo box order; section comments in the file
group entries by DE type ("ANALYTIC DE FORMULAS", Logarithmic/Linear/etc.).
`CheckForErrors()` validates that mandatory metadata (bailout, DE function, coloring
function) is set.

`getIconName()/getUiFilename()/getOpenCLFilename()` resolve the file trio from
`internalName` (`formula/definition/abstract_fractal.cpp`):

| Artifact | Path | Count (2026) |
| --- | --- | --- |
| CPU class | `formula/definition/fractal_<name>.cpp` | 493 |
| GPU twin | `formula/opencl/<name>.cl` | 495 |
| UI page | `formula/ui/<name>.ui` | 504 |
| Icon (+ preview `.fract`) | `formula/img/<name>.png` | 502 png / 110 fract |

### Enum of formula types

`formula/definition/all_fractal_list_enums.hpp` defines
`fractal::enumFractalFormula` (~480 explicit values, grouped by release version with
comments `// V2.08 … // 2.35`). Reserved numeric ranges:

| Range | Content |
| --- | --- |
| 1–289 | fractal formulas and inline transforms (`none = 0`, `mandelbulb = 2`, `mandelbox = 8`, …) |
| 290–299 | left free for in-flight PRs (#1235 takes 290, #1236 takes 291) |
| 300–328 | 2.36 additions (the 29 Robert Pancoast formulas from #1455, `platonicBulb = 300` … `tiltedHopfCubic = 328`) |
| 600–613 | dIFS fractals (`dIFSBoxV1` … `dIFSGreekIfs`, 14) |
| 800 | `mandelbulbEye` |
| 1001–1158 | transformation "formulas" (`transf*`, 159) |
| 1600–1646 | dIFS transforms (`transfDIFS*`, 47) |
| 2000–2002 | hybrid coloring (`transfHybridColor`, `transfHybridColor2`, `transfDIFSHybridColor`) |
| 2100–2105 | experimental (`testing`, `testing4d`, `testingLog`, `testingTransform2`) |
| 10000 | `custom` (user-defined OpenCL formula) |

## The GPU twin

`formula/opencl/<name>.cl` implements the same math with OpenCL types, e.g.
`formula/opencl/mandelbulb.cl`:

```c
REAL4 MandelbulbIteration(REAL4 z, __global sFractalCl *fractal, sExtendedAuxCl *aux)
{
    REAL th0 = asin(z.z / aux->r) + fractal->bulb.betaAngleOffset;
    ...
    aux->DE = (rp * aux->DE) * fractal->bulb.power + 1.0f;
}
```

Naming rule: `<CamelCase internalName>Iteration`. `REAL4/REAL` become `float4/float` or
`double`/`double4` depending on the `opencl_precision` setting; `native_log`/`native_cos`
are the fast transcendentals. The host (`src/opencl_engine_render_fractal.cpp`) merges the
`.cl` of every *used* formula and generates a `switch (globalSequence)` at the
`// PLACEHOLDER_FOR_FORMULA_ITER` marker of `opencl/engines/compute_fractal.cl`. Because
`compute_fractal.cl` hard-codes some formula numbers (e.g. `64 = aboxMod1`, `73 =
amazingSurf`, `8 = mandelbox`), the enum and the kernels must stay in sync. `.cl` files are
compiled at runtime, so editing them needs no rebuild. The GPU structs mirror the CPU ones
(`sFractalCl` in `opencl/fractal_cl.h` copies field-for-field from `sFractal`).

## The UI description (`formula/ui/*.ui`)

Each Qt Designer form defines the per-formula parameter panel that `cFractalObject` loads at
runtime with `MyUiLoader` (QUiLoader). After loading, `MyUiLoader::SetTabOrderFromLayout()` makes the
Tab key follow the layout (grid cells by row and column), so the order of the items in the file and
its `<tabstops>` don't matter. Two examples:

* `mandelbulb.ui` (265 lines) — widgets: `spinbox_power` (0 … 99.99, step 0.1),
  `spinboxd_alpha_angle_offset` and `spinboxd_beta_angle_offset` (±36000, 0.1°); an
  "Information" group (`groupCheck_info` → `label_information_general`) with the prose:
  *"Classic Mandelbulb fractal. Reference
  http://www.fractalforums.com/3d-fractal-generation/true-3d-mandlebrot-type-fractal/
  Examples using this formula boolean001.fract, the grid 002.fract …"*; and
  `label_code_content` displaying the actual C++ `FormulaCode` body (monospace, styled
  `label_code_content` stylesheet).
* `transf_rotation4d.ui` — six 4D angle spinners `spinboxd3_transf_rotation44a_x/_y/_z` and
  `spinboxd3_transf_rotation44b_x/_y/_z` plus the same info/code blocks.

Widget-name convention (parsed by `parseWidgetProperties` in `src/synchronize_interface.cpp`):
everything before the first underscore is the widget type, the rest is the parameter name —
`spinbox_` / `spinboxd_` (double), `spinbox3/spinboxd3` + trailing `_x/_y/_z` (vector3),
`spinbox4/spinboxd4` + `_w` (vector4), `spinboxInt_`, and `checkBox_`, `groupCheck_`,
`comboBox_`, `edit_`, `text_`, `textEdit_`, `vect3_`, `vect4_`, `colorpalette_`,
`materialselector_`, `logedit_`, `logvect3_`, `keySequenceEdit_` (full list in
`src/synchronize_interface.cpp`). `SynchronizeInterfaceWindow(widget, fractalParams->at(tabIndex),
write/read)` binds the panel to the parameter container of that fractal, and
`cAutomatedWidgets::ConnectSignalsForSlidersInWindow` wires every control to the render
invalidation. If the `.ui` file is missing, `cFractalObject::slotChangedComboFractal()`
shows "Fractal ui file can't be loaded". The "formula" selector itself is
`comboBox_formula`, a `cFormulaComboBox` (`qt/formula_combo_box.*`) — editable combo with
per-formula icons from `formula/img` and autocompletion; `populateItemsFromFractalList()`
adds bold non-selectable section headers + separators (from the `insertHeader` list in
`qt/fractal_object.cpp::Init()`) and, with `ui_colorize`, tints each section with colors
derived from `ui_colorize_random_seed`. It also caches its arguments (`fractalList`,
`headerList`, `colorSeed`) so the list can be rebuilt when favourites change, and calls
`InsertFavourites()` to place the pinned `*** Favourites ***` block near the top of the list
(see "Selecting a formula in the UI" below).

## How formula parameters flow

```
formula/ui/<name>.ui widget  ──(spinbox_power ↔ parameter "power")──►  cParameterContainer "fractalN"
    saved to .fract as [fractal_N] section line "power 9.0"           (cFractalContainer: growable, default 9)
sFractal(container) ctor (src/fractal.cpp)  maps names → struct fields:
    bulb.power ← "power"; mandelbox.scale ← "mandelbox_scale"; IFS.* ← "IFS_*";
    transformCommon.<field> ← "transf_<param>"; analyticDE.* ← "analyticDE_*"
sFractal stored in seq.fractData[i].fractalParameters (cHybridFractalSequences)
    ├─ CPU: passed to FormulaCode(z, fractal, aux)
    └─ GPU: copied to sFractalCl in renderData->fractals (src/opencl_dynamic_data.cpp)
```

Generic ("transf") parameters — offsets, scales, rotations, folding values, iteration
ranges — are *not* declared per formula: `src/initparameters.cpp` registers one global set
(`transf_offset_0`, `transf_scale_1`, `transf_rotation44a`, `transf_function_enabled_x`, …);
each formula's `.ui` simply exposes the subset it actually reads, and the C++
`transformCommon` struct carries them all to both engines. `sFractal::RecalculateFractalParams()`
precomputes derived values (rotation matrices, trig constants) once per frame. The selection
itself is one int: the per-fractal `formula` parameter (default `fractal::mandelbulb` for
fractal0, `fractal::none` for the others).

## Catalogue overview

Of the 493 registered classes: **479 use analytic DE, 14 use delta-DE** (Aexion Octopus Mod,
Box Fold Bulb Pow 2, Ides, Ides 2, Mandelbulb Tails V1/V2, Msltoe Donut, Newton Pow3,
Riemann Bulb/Sphere Msltoe ×3, Scator Power 2 Imaginary/Real, Scator Test). Split by declared
`DEAnalyticFunction` per `deploy/formulaData.csv` (491 rows): logarithmic 115, linear 56,
IFS 34, custom-DE 113 (dIFS plus the 2026 non-dIFS solids from #1455), pseudo-Kleinian 5,
Jos-Kleinian 2, none 166 (transforms & special cases).

Category sizes (by name pattern in the registered set — approximate, families overlap):
mandelbulb ~38, menger ~33, abox ~25, msltoe ~20, kleinian ~17, amazing surf ~10,
mandelbox ~7, koch ~6, scator ~5, sierpinski ~5, quaternion ~4, riemann ~3, bristorbrot ~3,
benesi ~3, aexion ~3, hypercomplex ~2, collatz/eiffie/torus ~2 each, buffalo ~1;
plus 159 standalone transforms, 47 dIFS transforms, 14 dIFS fractals, 5 testing entries.

### Most important formulas

| Display name | internalName | DE function | default bailout | key parameters |
| --- | --- | --- | --- | --- |
| Mandelbulb | mandelbulb | logarithmic | 10 | power, alpha/beta/gamma angle offset |
| Mandelbulb - Power 2 | mandelbulb_power2 | logarithmic | 10 | — (analytic p=2 variant) |
| Mandelbulb - Power 1234 | mandelbulb_power1234 | logarithmic | 10 | power per component variant |
| IQ Bulb / Quaternion / Hypercomplex | iq_bulb / quaternion / hypercomplex | logarithmic | 10 | 4D axes, angle multipliers |
| Mandelbox | mandelbox | linear | 100 | scale, foldingLimit, foldingValue, spherical folds |
| Mandelbox - Vary Scale 4D | mandelbox_vary_scale4d | linear | 100 | scale, wadd, rPower, vary params |
| Menger sponge | menger_sponge | IFS | 10 | IFS_scale, rotations, directions |
| Kaleidoscopic IFS | kaleidoscopic_ifs | IFS | 100 | IFS vectors ×9 (distance/intensity) |
| Abox - Mod 1 | abox_mod1 | linear | 100 | folding limits, rotations |
| Amazing Surf | amazing_surf | linear | 100 | fold order combos |
| Aexion | aexion | logarithmic | 10000 | cadd |
| Pseudo Kleinian | pseudo_kleinian | pseudoKleinian | 100 | analyticDE tweaks |
| JosLeys-Kleinian | jos_kleinian | josKleinian | 10 | analyticDE.tweak005/offset1 |
| Buffalo | buffalo | logarithmic | 10 | preabs x/y/z flags |

### New formulas of 2.36 (IDs 300 and up)

| Formula | internal name | DE function | Bailout | Controls |
| --- | --- | --- | --- | --- |
| Platonic Bulb | platonic_bulb | Logarithmic | 10 | solid, power, sign, rotation |
| Morph Bulb | morph_bulb | Logarithmic | 10 | a and b change the shape |
| Lattes Bulb | lattes_bulb | Logarithmic | 10 | power, rotation |
| McMullen Bulb | mcmullen_bulb | Logarithmic | 10 | n, complex lambda, power |
| Blaschke Bulb | blaschke_bulb | Logarithmic | 10 | n, q, power |
| Cyclic Quadratic | cyclic_quadratic | Logarithmic | 10 | cyclic quadratic in x, y and z |
| Chiral Seed Pod | chiral_seed_pod | CustomDE | 100 | direction of twist, bud size |
| Quasicrystal Chambers | quasicrystal_chambers | CustomDE | 100 | phase, threshold |
| Chebyshev Chambers | chebyshev_chambers | CustomDE | 100 | degree, aperture |
| Capsule Relief | capsule_relief | CustomDE | 100 | strength, detail, grain angle, levels |
| Romanesco | romanesco | CustomDE | 100 | depth, bud size, angle |
| Antoine Necklace | antoine_necklace | CustomDE | 100 | links, link size, thickness, depth |
| Sphere Packing | sphere_packing | CustomDE | 100 | depth, inversions |
| Horned Sphere | horned_sphere | CustomDE | 100 | depth, thickness |
| Coil of Coils | coil_of_coils | CustomDE | 100 | turns per level, radii |
| Layered Cube | layered_cube | CustomDE | 100 | depth, layer rule |
| Twindragon Solid | twindragon_solid | CustomDE | 100 | depth |
| Hilbert Filament | hilbert_filament | CustomDE | 100 | order, radius |
| Porous Reef | porous_reef | CustomDE | 100 | size and bias of the pores |
| Borromean Galleries | borromean_galleries | CustomDE | 100 | levels, thickness |
| Wedge Crystal | wedge_crystal | CustomDE | 100 | depth, gap |
| Hyperbolic Beadwork | hyperbolic_beadwork | CustomDE | 100 | position of the view, bead size |
| Six Mirrors | six_mirrors | CustomDE | 100 | twist parameters, depth |
| Carved Shells | carved_shells | CustomDE | 100 | complex lambda, thickness |
| Bicomplex Newton Chambers | bicomplex_newton | CustomDE | 100 | cut, roots |
| Hopf Iris | hopf_iris | CustomDE | 100 | layers, rings, thickness |
| Spiral Bulb | spiral_bulb | Logarithmic | 10 | power, winding |
| Radius Memory Bulb | radius_memory_bulb | Logarithmic | 10 | power, memory |
| Tilted Hopf Cubic | tilted_hopf_cubic | Logarithmic | 10 | tilt |

## The classic Mandelbulb math

The Mandelbulb generalizes `z ← z² + c` to 3D **spherical coordinates**. For `power` n and
angles α = atan2(y, x), β = asin(z/r):

```
z' = rⁿ · ( cos nβ · cos nα ,  cos nβ · sin nα ,  sin nβ )  +  c
```

So the radius is raised to the n-th power while both spherical angles are multiplied by n;
with n = 8 this is the "famous" Mandelbulb (the shipped parameter default is `power = 9.0`;
the parameter range is 0 … 99.99). The DE accumulates the radial derivative
`aux.DE = r^(n-1) · aux.DE · n + 1` and the final distance is the logarithmic estimate
`0.5 · r · ln(r) / DE` — `ln` because `rⁿ` grows superlinearly. `alpha_angle_offset` /
`beta_angle_offset` rotate the angular sectors before multiplication (kaleidoscopic variants
like Mandelbulb Multi permute asin/acos/atan2/atan2 and axis order —
`enumMulti_acosOrAsin`, `enumMulti_OrderOfXYZ` in `src/fractal.h`). In Mandel mode the
sample point is added as c (`cpixelEnabledByDefault`, checkbox
"dont_add_c_constant"); in Julia mode the constant comes from `julia_c`.

## Transformations and folding — cross-links

`transf*` enum entries are formula-list members that only *transform* `z` (add constant,
rotate, fold, scale, weight iterations, control DE — see `sFractalTransformCommon`); they
have no orbit of their own and are mixed into sequences with iteration ranges
(`formula_start_iteration` / `formula_stop_iteration`). The generic hook architecture
(foldings inside formulas vs global box/spherical folding) is covered in
[Transformations](04-transformations.md); blending several formulas per iteration is the
subject of [Fusions and sequences](03-fusions-and-sequences.md); user-written GPU formulas
(`formula_code`, `CustomIteration(`) are described in
[Custom formulas](05-custom-formulas.md).

## Selecting a formula in the UI

1. Each fractal object (objects tree "fractal" object, or the fractal dock's tabs backed by
   `cFractalObject` instances) shows a `comboBox_formula` populated from `newFractalList`
   with headers "*** Formulas with analytic DE ***", "Logarithmic DE", "Linear DE",
   "JosLeys-Kleinian DE", "Pseudo Kleinian DE", "Custom DE - dIFS Formulas/Transforms/non-dIFS",
   "*** Formulas with delta-DE ***", "Logarithmic/Linear delta-DE", "*** Transforms ***",
   "*** Hybrid coloring ***", "*** Experimental Do Not Use***".
2. Choosing an item: the matching `formula/ui/*.ui` (or the custom-formula editor for
   `custom`) is loaded into the tab, values are read from that fractal's container, and
   `formulaChanged(tabIndex, internalId)` is emitted; `cObjectsTreeWidget::onFormulaChanged`
   writes the enum id into the `formula` parameter of that fractal container — so the
   selection is stored per object/fractal, not globally. New fractal materials get
   `fractalParams->at(0)->Set("formula", fractal::mandelbulb)` by default
   (`qt/material_widget.cpp`).
3. The combo remembers the container default (reset via `pushButton_reset_formula` /
   `resetToDefault()`), and the "Don't add global C constant" checkbox label is switched
   according to the formula's `cpixelAddition` flag.
4. **Favourite formulas:** right-clicking any `cFormulaComboBox` offers *Add to favourites* /
   *Remove from favourites* next to the *Reset to default* entry (no such action for "None").
   Favourites are stored as comma-separated internal formula names in the app-scoped parameter
   `favourite_formulas` (`src/initparameters.cpp`) — persisted in the INI program settings,
   with no control in the preferences dialog. `InsertFavourites()` lists them as duplicate
   entries (same item data, so selecting one sets the same formula) under a bold, disabled
   `*** Favourites ***` header placed right after "None" and "Custom OpenCL formula", behind
   a separator; unknown names are silently skipped. Toggling a favourite rebuilds every live
   combo box (`cFormulaComboBox::instances` / `RefreshItems()`), keeping each selection
   without emitting a change signal, and `resetToDefault()` maps the default formula id to a
   row via `findData()` so it is index-proof against the inserted section. With no favourites
   the list is identical to the plain layout.

## See also

- [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md) ·
  [Code architecture](../01-overview/02-code-architecture.md) ·
  [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md) ·
  [Fract file format](../02-parameters-and-files/02-fract-file-format.md) ·
  [Compatibility and import](../02-parameters-and-files/03-compatibility-and-import.md)
- [Distance estimator](01-distance-estimator.md) ·
  [Fusions and sequences](03-fusions-and-sequences.md) ·
  [Transformations](04-transformations.md) ·
  [Custom formulas](05-custom-formulas.md)
- [Object tree](../04-objects/01-object-tree.md) ·
  [Primitives](../04-objects/02-primitives.md)
- [Calculation modes](../05-rendering/02-calculation-modes.md) ·
  [Netrender](../05-rendering/03-netrender.md)
- [Coloring](../06-visual-effects/01-coloring.md)
- [Main window](../09-interface/01-main-window.md) ·
  [Dialogs](../09-interface/03-dialogs.md)
