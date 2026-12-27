# Legacy and foreign format support

Mandelbulber 2 can ingest several generations of its own settings formats and (partially) files from
other fractal programs. This document covers the import paths, the version-migration machinery
inside `cSettings`, the status of the Mandelbulb3D importer and the deprecated nine-fractals code —
all verified against the current sources.

## Pipeline overview

When a `.fract` is decoded (`cSettings::Decode`, `src/settings.cpp`), compatibility runs in layers:

1. **Header check** — `fileVersion` is read from `# version X.YY`; newer-than-program files abort.
2. **Temporary legacy injection** — if `fileVersion < 2.35`,
   `cObjectsTreeMigrator::InjectTemporaryLegacy*Params()` registers throw-away parameters
   (`boolean_operators`, per-fractal `julia_mode_1..9`, `formula_maxiter_N`, legacy primitive
   transforms, `formula_position/rotation/repeat/scale` in fractal containers) so the decoder can
   accept lines of the old flat format.
3. **Per line** — `Compatibility(name, value)` renames/converts individual parameters (called from
   `DecodeOneLine`; since the C2 fix it is also consulted per animation COLUMN NAME, but the
   keyframe sections themselves are no longer decoded here — see point 6).
4. **After decode** — `Compatibility2(par, fractPar)` performs container-level migrations; then
   `Compatibility3(keyframes, …)` fixes animated light rotations (kept as a defensive post-pass);
   audio files are then loaded and the objects-tree migration consumes/deletes the temporary
   parameters.
5. **Migration journal** — during the `<2.35` objects-tree migration,
   `cObjectsTreeMigrator` records every structural re-targeting as `sParamMove`
   (legacy container+name → list of `sAnimTarget` destinations with an optional
   `eAnimValueConv` converter id); `Compatibility2()` stores it in
   `cSettings::migrationJournal` and appends value-conversion self-mappings (fov,
   light rescales, palette offset/speed, water amplitude…) for parameters whose name
   did not change.
6. **Deferred animation decode** — `[frames]`/`[keyframes]` lines are buffered during the
   `Decode()` loop and processed by `cSettings::DecodeAnimationSection()` after point 4, so every
   column maps through the journal directly onto a live 2.35 parameter (see
   [keyframes.md](../08-animation/01-keyframes.md) and the "Legacy animation import" section below).

## Compatibility() — line-level renames (src/settings_compatibility.cpp)

| File version | Transformations |
| --- | --- |
| ≤ 2.01 | `aux_light_predefined*` → `aux_light*`; `volumetric_light_intensity_0/enabled_0` → `main_light_volumetric_*`; other `volumetric_light*` → `aux_light_volumetric*` |
| ≤ 2.04 | `fractal_constant_factor` scalar → tripled into a vector value |
| ≤ 2.06 | `linear_DE_mode` → `delta_DE_function = 1` |
| ≤ 2.071 | old material-less names gain the `mat1_` prefix (`shading`, `specular`, `reflect`, `transparency_*`, `fractal_color*`, `surface_color_palette`, `coloring_*`, …) |
| < 2.09 | `delta_DE_function` values 0 ↔ 2 swapped |
| < 2.12 | name prefix `gpu_` → `opencl_` |
| < 2.13 | `primitive_water*`: `amplitude` → `relative_amplitude` |
| < 2.19 | `surface_color_palette` → `surface_color_gradient` **with value conversion** (flat color list → `position color` pairs); `*_color_thesame` → `*_gradient_enable`; `coloring_palette_size/_random_seed/_saturation` marked `skip` |
| < 2.25 | light-system restructure: `main_light_*` → `light1_*`, `aux_light_<n>_*` → `light<n+1>_*` (intensity/position/enabled/color/volumetric), unmapped `aux_light_place_behind` dropped |
| < 2.28 | `random_lights_one_color_enable` → `random_lights_coloring_type single` |

A handler can also rewrite the name to the literal `"skip"`; `DecodeOneLine` then ignores the line
without counting an error.

## Compatibility2() — container-level migrations

Runs after the main parameters are decoded (once per file — the pre-C2 code also re-ran it per
animation frame row, which was defect D2 and is gone):

* **≤ 2.06** – non-linear DE functions normalized to `logarithmicDEFunction`; `IFS_rotation_enabled`
  forced true in slots 0..3.
* **≤ 2.071** – *primitive-to-material migration*: each primitive loaded from the file becomes a
  material (`materialId = i + 2`) inheriting its color/reflection; the primitive gets a
  `_material_id`.
* **≤ 2.12** – iteration-fog brightness boost set to 100 when fog enabled; water amplitude divided
  by length.
* **< 2.19** – per material: palette offset/speed rescaled by the number of gradient colors;
  luminosity/reflectance/transparency gradients copied from the surface gradient when the old
  "thesame" flags were on. `PreCompatibilityMaterials()` additionally sets `metallic false`,
  `specular 1.0`, `specular_width 1.0` for files **< 2.15**.
* **< 2.20** – legacy `delta_DE_method` mapped onto `delta_DE_function`.
* **< 2.21** – FOV converted from radians-style factor to degrees (per perspective type; the magic
  value 53.13 maps to 1.0 first).
* **< 2.22** – `IFS_edge_enabled` derived from non-zero `IFS_edge`.
* **< 2.25** – light system rebuild: `light1_rotation` vector from alpha/beta (creating light 1 if
  missing), aux-light intensity /4, size ×2, volumetric visibility renormalization, penetrating /
  shadow flags propagated from light 1, random-light intensity/size rescaled.
* **< 2.28** – light 1 intensity divided by the iteration-fog boost.
* **< 2.29** – global `boolean_operators` becomes per-fractal `formula_maxiter`.
* **< 2.35** – the big one: **migration of the legacy flat format to the objects tree**. All node
  parameters are deleted first, then `cObjectsTreeMigrator::MigrateToObjectsTree()` (fed the raw
  settings text and version through `sLegacyMigrationContext`) rebuilds `node_NNNN_definition`
  tuples from the flat `formula_N`, `primitive_*` transforms and `boolean_operator_N` lists, maps
  legacy boolean operators onto node types (`enumNodeType`: hybrid=10, booleanAdd/Mul/Sub=11–13),
  `FlattenBooleanAddGroups()` post-processes nested groups, and the temporary legacy parameters are
  deleted again (`DeleteTemporaryLegacy*Params`). The migrator additionally records the structural
  keyframe remappings in its `sParamMove` journal (see "Legacy animation import" below); the old
  `ConvertLegacyAnimationParamName()` mirror table was removed with the C2 fix.

### Legacy animation import (files < 2.35) — the C2 mechanism

Historically the keyframe-section compatibility path was NOT equivalent to the main-parameter one
(defects D1–D8: whole-file aborts on unmappable columns, empty cells for tree-migrated tracks,
tracks pointing at parameters the renderer ignores, missing value conversions; full diagnosis and
the chosen fix live in `mandelbulber2/gpt/anim_conversion_plan.md` and its working checklist
`mandelbulber2/gpt/anim_conversion_checklist.md`). Since the 2.36-dev fix (2026-12, variant **C2**),
importing `[keyframes]`/`[frames]` from old files works as follows:

* The sections are decoded DEFERRED: `Decode()` buffers their raw lines and
  `cSettings::DecodeAnimationSection()` runs them after `Compatibility2()`, i.e. on the already
  migrated containers. The per-row `Compatibility2()` replay and the old
  `ConvertLegacyAnimationParamName()` static table (and with it the whole `parTemp` mechanism) were
  removed — the single source of truth for name mapping is the **migration journal**:
  `cObjectsTreeMigrator` records `sParamMove` entries while building the tree (formula/primitive
  transforms → `node_NNNN_*` in `main`, `dont_add_c_constant_N`/`formula_start/stop_iteration_N`/
  `formula_weight_N` → `fractal{N-1}_*`, global `fractal_position/rotation/repeat` fan-outs, the
  mode-gated `main_N` fan-out onto `node_NNNN_formula_maxiter` of the hybrid root AND leaves — the
  2.34 engine only honoured N outside boolean mode, cf. `cNineFractals::GetFormulaMaxiter` — and
  explicit no-target records for `boolean_operator_N`, `formula_N`, `*_calculation_order`…), and
  `Compatibility2()` appends value-conversion records (`eAnimValueConv`: fov rad→deg, light
  intensity/size/volumetric renormalization, fog-boost division, palette→gradient + offset/speed
  rescale, DE-function swap, scalar→triplet constant factor, water relative amplitude). Column
  groups are merged from RAW suffix columns first, then resolved transitively through the journal
  (`resolveLegacyAnimTargets()`), then registered under their final names; `animsound_*` keys are
  rewritten with the same map; `main_light1_alpha`+`_beta` columns FAN IN onto one
  `main_light1_rotation` vector track (<2.25, replacing what `Compatibility3()` did post-hoc).
* Unmappable pre-2.35 columns are dropped with a SUMMARY warning (log + GUI dialog), never an
  abort; files ≥ 2.35 keep the strict format validation.
* Known deliberate limitations: animated non-uniform `primitive_*_scale` collapses to the scalar
  `.x` (the node model has no vector scale, same reduction as the main import); boolean-operator /
  calculation-order / object-id tracks have no animatable successor by design; per-frame DE-function
  animation in ≤2.06 files is dropped because the main import forces the logarithmic function anyway.
* The fix is validated against a reference install of git tag 2.34 (`gpt/anim_test/`, harness
  `run_import_tests.py`, golden sections in `gpt/anim_ref/`): imported animations reproduce the
  2.34 renders (frame-level correlation ~1.0 on the test corpus) and ~22 golden columns match
  cell-for-cell; a 500-keyframe file imports ~17x faster than the old per-row replay path.

Unchanged related knowledge: the per-slot enable flag resolves through `GetFractalEnableFlag()`:
the **top-level** `fractal_enable_N` (in `[main_parameters]`) wins over `fractal_enable` inside
`[fractal_N]`; absent both the slot is enabled. A disabled slot in hybrid/boolean mode becomes a
node with `node_NNNN_enabled false`. Without hybrid and boolean mode only slot 1 was rendered: the
formulas in the other slots become disabled nodes next to it, whatever their enable flag says. They
keep their own iteration limit and transform: the global `N`, `fractal_position`,
`fractal_rotation`, `repeat` and `formula_material_id` don't replace a stored value, and their
animation belongs to slot 1 only. For files < 2.29 the missing `boolean_operators` flag is
inferred from any primitive with a non-OR `primitive_*_boolean_operator`.
`tools/find_disabled_formula_slots.py` re-implements these rules read-only to audit the example
collection for formulas stranded in non-rendered slots (issue #957).

## Compatibility3()

For files **< 2.25** that contain animated lights: the keyframe track pair
`light1_alpha`/`light1_beta` is replaced by a single animated `main_light1_rotation` vector across
all stored frames.

## Old Mandelbulber v1.x import (src/old_settings.*)

`oldSettings::cOldSettings` — "importing settings from old Mandelbulber (v1.21)" (file header).
Entry point: *File → Import settings from old Mandelbulber (v1.21)*
(`RenderWindow::slotImportOldSettings`, filter `*.txt *.fract`), then
`gMainInterface->SynchronizeInterface(..., write)`.

* **Which versions**: the parser `LoadOneSetting()` is "taken directly from Mandelbulber v1.21"
  (code comment) and recognizes that key set; the leading `Mandelbulber <version>` line is stored in
  `settingsVersion` but nothing branches on it. The source contains **no explicit v0.9x branch** —
  older files can only import insofar as v1.21 reused their key names.
* **Parsing**: `LoadSettings()` first loads `data/mandelbulber_1.21_defaults.fract` (a complete
  v1.21 parameter dump shipped in `deploy/share/mandelbulber2/data/`) as a baseline, then the user
  file over it. Format: `key value;` lines without sections or header (fscanf-like word scanning,
  `atof2()` treats `,` as decimal point). Indexed keys of the old scheme: `IFS_0_x … IFS_8_x`,
  `hybrid_formula_1..5`, `volumetric_light_enabled_0..4`, `aux_light_predefined_<i>_<x|y|z|intensity|colour_R..B>` (i = 1..4),
  `mandelbox_rotation_X1_alfa` (axes X/Y/Z × components alfa/beta/gamma), plus a 256-entry hex
  `palette` string.
* **Model**: the converter defines its own `oldSettings::sParamRender` / `sFractal` structs mirroring
  the v1 renderer (including `enumOldFractalFormula` with the old numeric formula ids, hybrid slots,
  IFS, mandelbox, primitive fields).
* **ConvertToNewContainer(gPar, gParFractal)**: resets everything, initializes material 1, re-derives
  `camera/target/camera_top/camera_rotation/distance` from the old viewpoint+zoom+angles via
  `cCameraTarget`, sets `legacy_coordinate_system true`, converts the 256-color palette into
  `mat1_surface_color_gradient` (positions 0..9999), maps old formula enums to the new list
  (`getInternalId()` lookups; `trig_DE` → `mandelbulb`, hybrid sequences → per-slot `formula`, IFS →
  `kaleidoscopicIfs` in slot 2, etc.). Caveat observed in the code: the *formula slot selection* is
  written as legacy flat names in the main container (`par->Set("formula", 1, …)` → `formula_1`),
  which the current `InitParams` does not register there — such `Set` calls only log a warning and
  are dropped, while the per-formula values (power, IFS, mandelbox, ...) do land correctly in
  `fractal->at(i)`.

## Mandelbulb3D import (src/mandelbulb3d_settings.*) — **disabled**

The class `cMandelbulb3dSettings` and its header still exist, but the **entire implementation in
`mandelbulb3d_settings.cpp` is commented out**. What the commented code shows: an attempt to parse
`Mandelbulb3Dv18{…}` blobs, de-obfuscate MB3D's 4-chars→3-bytes encoding
(`FourCharsTo3Bytes`), and read the `TMandHeader10` record (width/height/iterations, doubles) field
by field — referencing the upstream thargor6/mb3d sources. The UI action
`actionImport_settings_from_Mandelbulb3d` is still connected in `interface.cpp` but explicitly
hidden (`setVisible(false)`), and the slot body in `render_window_menu.cpp` is fully commented out.
The dialog filter in that commented code was `*.m3d *.fract`; there is **no `.md3d` handling**
anywhere in the tree.

Formula data: `formula/mb3dFormulas/` holds a single converted definition (`_AmazingBox.h` — MB3D
option block + hex/asm-ish code + generated C++ sketch) and `formula/mb3dTemporaryFormulas/` holds
~1390 converted MB3D formula artifacts (`.asm`/`.c`/`.h`, intermediate disassembly-style notation,
e.g. `ABoxMapSFold.*`). **Neither folder is referenced by any C++/qmake/cmake source** — they are
staging assets from the (abandoned) conversion effort, not an active formula path. The only live
"MB3D" feature in the UI is the keyboard-layout preset button in Preferences
(`pushButton_key_layout_mb3d`), unrelated to file import.

## nine_fractals legacy system (src/nine_fractals.*) — deprecated stub

`cNineFractals` was the container for the 9 slots of the old hybrid fractal. Today:

* The class has **no members and an empty constructor** carrying the comment
  *"FIXME to be fixed by implementation of cHybridFractalSequences — cNineFractals is going to be
  deprecated and replaced by cHybridFractalSequences"* (`src/nine_fractals.cpp`).
* It is **never instantiated** in the current code (the remaining mentions in
  `compute_fractal.cpp`, `hybrid_fractal_sequences.cpp/.h`, `opencl_dynamic_data.cpp`,
  `opencl/engines/compute_fractal.cl` are comments explaining behavior *inherited* from the old
  nine-slot system, e.g. the `'none'` sentinel slot semantics). `qt/settings_browser.cpp` still
  `#include`s the header without using the class.
* The successor is `cHybridFractalSequences` (`src/hybrid_fractal_sequences.*`), built per render
  from the objects tree (see [Fusions and sequences](../03-fractal-core/03-fusions-and-sequences.md)).
* Related clean-up documented in AGENTS.md: the old per-fractal `formulaPosition/formulaRotation/
  formulaRepeat/formulaScale` `sFractal` fields were removed; the legacy flat transforms survive
  only as migration inputs (`formula_position` etc. injected by the objects-tree migrator).

## Settings browser and other settings consumers (qt/settings_browser.*)

`cSettingsBrowser` is a thumbnail browser dialog for `.fract` files: it lists `*.fract` entries of a
folder, and for each visible row asynchronously **loads the file through a private copy of the
containers** (`cSettings(formatFullText).LoadFromFile/Decode`, quiet mode, `InitParams`/
`InitFractalParams` on throw-away containers) to display an auto-rendered preview via
`cThumbnailWidget`. From the raw text it extracts: the formula list (regex over
`node_\d+_definition` first, falling back to flat `formula_N` lines, mapped to display names via
`newFractalList`) and an "effects" summary (flags like MC/DOF/GI/CA/AA/stereo/AO/glow/fog/clouds,
plus section sniffing for `[frames]`/`[keyframes]` and regexes for material subsurface/perlin
settings). Filters: by name / by fractal / by effect; OpenCL usage level is a parameter
(`settings_browser_use_opencl`). Choosing a file returns its path, which
`slotMenuLoadSettingsFromFile` then loads normally.

Other export/round-trip paths found in the sources:

* **Clipboard** — `SaveToClipboard` / `LoadFromClipboard` (condensed text).
* **NetRender** — `formatNetRender` settings text streamed to clients together with texture files.
* **Queue** — private copies `queue_<name>_<md4>.fract` plus `.fractlist` batch files.
* **Toolbar buttons** — each custom toolbar action stores a hash-named `.fract` in the toolbar folder.
* **Material drag&drop and material libraries** — `cMaterialItemModel::data()` serializes one
  material's parameters as condensed settings text (the temporary container is even named
  `"material"`), and `setData()` decodes such text back. `cMaterialManagerView`
  (`qt/material_manager_view.cpp`) saves/loads a single material as a small `.fract` file holding
  `mat1_*` lines (the shipped examples in `deploy/share/mandelbulber2/materials/*.fract` are exactly
  that; values may contain spaces, e.g. `mat1_name black stone;`).
* **Application ini** — the *entire app configuration* is a `.fract` in `formatAppSettings`
  (`mandelbulber_235.ini`; older ini files from ≥ 212 are migrated by copy, see
  `sSystem::GetIniFile`).
* **CLI** — `-L/--list` prints every registered parameter as `KEY=VALUE`, `-O KEY=VALUE#…` overrides
  after decode, `--touch` re-saves a file through the current writer (format upgrade); since the
  C2 fix a `--touch` whose `Decode()` failed exits with an error WITHOUT rewriting the file
  (previously a rejected file was overwritten with its animation sections destroyed).
* **No C/C++ source export** — searches for settings-to-code exporters found none; the only code
  output paths are OpenCL custom-formula compilation and the `formula/mb3dTemporaryFormulas`
  conversion artifacts mentioned above.

## See also

* [Parameter system](01-parameter-system.md)
* [The .fract settings file format](02-fract-file-format.md)
* [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md)
* [Code architecture](../01-overview/02-code-architecture.md)
* [Formula library](../03-fractal-core/02-formula-library.md)
* [Fusions and sequences](../03-fractal-core/03-fusions-and-sequences.md)
* [Object tree](../04-objects/01-object-tree.md)
* [NetRender](../05-rendering/03-netrender.md)
* [Dialogs](../09-interface/03-dialogs.md)
* [Preferences](../09-interface/05-preferences.md)
