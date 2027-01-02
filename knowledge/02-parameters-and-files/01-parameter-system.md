# The central parameter system

Almost everything that describes a scene in Mandelbulber is a *named parameter*. Parameters live in
string-keyed containers (`cParameterContainer`), are registered with defaults in
`src/initparameters.cpp`, are mirrored onto Qt widgets by name convention
(`src/synchronize_interface.cpp`), are serialized into `.fract` files (see
[The .fract settings file format](02-fract-file-format.md)), are copied into animation
keyframes, are recorded by the undo system, and finally are converted into plain structs
(`sParamRender`) that the CPU/OpenCL render engine consumes. This document describes each layer.

## Architecture overview

The global objects created in `src/main.cpp`:

| Global | Type | Role |
| --- | --- | --- |
| `gPar` | `std::shared_ptr<cParameterContainer>` | main ("global") scene parameters, container name `"main"` |
| `gParFractal` | `std::shared_ptr<cFractalContainer>` | growable vector of per-formula sub-containers named `fractal0`, `fractal1`, … (default 9, grown by `resize()`/`ensureCapacity()` when a file has more `[fractal_N]` sections; grown slots are fully initialized like the first ones) |
| `gAnimFrames` | `std::shared_ptr<cAnimationFrames>` | flight animation frames |
| `gKeyframes` | `std::shared_ptr<cKeyframes>` | keyframe animation tracks |
| `gUndo` | `cUndo*` | undo/redo + autosave (see below) |

A full parameter identity is `containerName + "_" + parameterName` (e.g. `main_camera`,
`fractal0_power`). `parameterContainer::ContainerSelector()` in `src/container_selector.cpp`
maps a full name back to the container (`"main"` → params, `"fractalN"` → `fractal->at(N)`).

## sParamRender (src/fractparams.hpp)

Note on naming: the current codebase has **no `sFractalParams` struct**. The big scene snapshot
declared in `src/fractparams.hpp` is `sParamRender` (file header comment: "sParamRender struct -
container for scene parameters"). Its constructor takes a `cParameterContainer` (plus object-data /
object-tree-node vectors and the `cFractalContainer`) and copies ~200 typed fields one by one,
e.g. `camera = container->Get<CVector3>("camera")` (`src/fractparams.cpp`). The field names and
grouping intentionally mirror the OpenCL-side structs.

Major field groups (order of declaration in the header):

| Group | Examples | Notes |
| --- | --- | --- |
| Nested structs | `imageAdjustments` (`sImageAdjustments`), `common` (`sCommonParams`) | shared with OpenCL layout |
| Rotation matrices | `mRotBackgroundRotation`, `mRotCloudsRotation`, `mRotEnvMappingRotation` | precomputed from angle vectors |
| Vectors | `camera` (view point), `target`, `limitMin/limitMax`, `repeat`, `cloudsCenter` | `CVector3` |
| Colors | `background_color1..3`, `glowColor1/2`, `iterFogColour1..3`, `fogColor` | `sRGBFloat` (converted from `sRGB`) |
| Doubles/floats | `DEFactor`, `detailLevel`, `fov`, `DOFFocus`, `stereoEyeDistance` | render engine tuning |
| Ints | `imageWidth`, `imageHeight`, `N`, `minN`, `antialiasingSize`, `reflectionsMax` | |
| Enums | `perspectiveType`, `ambientOcclusionMode`, `delta_DE_method`, `delta_DE_function` | |
| Bools | `DOFEnabled`, `objectsTreeEnable`, `texturedBackground`, `stereoSwapEyes` | feature switches |
| CPU-only | 4 `cColorGradient` nebula palettes, `cPrimitives primitives` | not sent to kernels |

`render_worker`/`render_job` build a fresh `sParamRender` per job from the current containers, so
the engine never reads `cParameterContainer` directly. (The per-iteration formula struct is a
different one: `sFractal` in `src/fractal.h`.)

## cOneParameter (src/one_parameter.hpp/.cpp)

One record per parameter. It does **not** store the name itself — the name is the `QMap` key in
`cParameterContainer`. Contents:

| Member | Meaning |
| --- | --- |
| `actualVal`, `defaultVal`, `minVal`, `maxVal` | four `cMultiVal` slots selected by `enumValueSelection {valueActual, valueDefault, valueMin, valueMax}` |
| `parType` (`enumParameterType`) | `paramStandard` (scene), `paramApp` (application config), `paramNoSave` (transient, never serialized), `paramOnlyForNet` (sent only to NetRender clients). The filter logic in `cSettings::CreateOneLine()` is what gives these their meaning |
| `morphType` (`enumMorphType`) | interpolation method when animated: `morphNone` (default/not animated), `morphLinear`, `morphLinearAngle`, `morphCatMullRom(+Angle)`, `morphAkima(+Angle)`, `morphCubic(+Angle)`, `morphSteffen(+Angle)`. This is effectively the "animation flag" of a parameter; `cKeyframes::ChangeMorphType()` updates all stored frames when the user changes it |
| `limitsDefined` | set when min or max was stored; then `Set(..., valueActual)` clamps through `LimitValue()` |
| `enumLookup` (`QStringList`) | when non-empty the parameter is an enumeration; file/UI store the string, container stores the index (`GetValueByEnumeration()` / `GetIndexByEnumeration()`) |
| `script` (`QString`) | optional per-parameter script expression (see below); `HasScript()` forces the parameter to be saved even if at default |
| `originalContainer` | container name at registration time (used when a parameter is copied between containers) |
| `isEmpty` | a freshly constructed record is empty (`SetEmpty()` is used by keyframes for "not animated at this frame") |
| `isGradientString` | marks string parameters holding color gradients (`SetAsGradient()`) |

`Set<double/int/long long/QString/CVector3/CVector4/sRGB/bool>` are the only value setters; setting
`valueActual` applies clamping (`LimitValue`), RGB components are always clamped to 0..65535.

## cMultiVal (src/multi_val.hpp/.cpp)

Despite the plural name this is **not a value list** — it is a union-like store for a *single*
value of a dynamically chosen type (`enumVarType {typeNull, typeInt, typeDouble, typeString,
typeVector3, typeVector4, typeRgb, typeBool}`):

```cpp
double dVal[4]; int iVal[4]; QString sVal; enumVarType type; bool typeDefined;
```

* Every `Store()` overload fills all relevant representations (int+double for scalars, 4 components
  for vectors/RGB), and the **type is fixed by the first store** (`typeDefined` guard).
* `Store(const QString&)` is the file-loading path: it splits on spaces and parses up to 4 numeric
  components; for `typeRgb` the components are parsed as hexadecimal. Doubles are parsed with the
  **default `QLocale`** — the same object that writes them — never with `QLocale::system()` (PR #1156,
  fixes #976: a read/write locale mismatch zeroed values when Windows user overrides made the
  decimal point equal to the group separator). When a `typeVector3`/`typeVector4` value is read from
  text with **fewer components than the vector needs** (a param once stored as a single number in an
  old `.fract`), the missing trailing components are **zeroed** rather than left at their previous
  in-memory value (PR #1160); so an old scalar `ao_light_map_rotation 30` loads cleanly as `(30, 0, 0)`.
* `Get(QString&)` is the file-writing path: doubles as `"%L1"` with `'g',15` (15 significant digits,
  locale decimal separator!), vectors as `"x y z"`, colors as three 4-digit hex numbers, bools as
  `"0"/"1"` (the writer converts them to `true`/`false`, see `cSettings::CreateOneLine`).
* The number locale itself is chosen once in `InitSystem()` (`src/system.cpp`):
  `systemData.locale = UnambiguousNumberLocale(QLocale::system(), ...)` keeps the system locale
  unless its decimal point equals its group separator, in which case it falls back to the standard
  CLDR format of the same language/territory, or to the C locale; it also feeds `QLocale::setDefault()`
  (what `%L1` uses) and `systemData.decimalPoint` (what `everyLocaleDouble()` normalizes to).
* Keyframes use `GetMultiVal()/SetMultiVal()` to copy a whole value slot between the frame's private
  container and the live one; `cParameterContainer::ResetAllToDefault()` restores
  `valueDefault`→`valueActual` per slot.

## Parameter registration and defaults (src/initparameters.cpp)

`InitParams(gPar)` is called once at startup and registers every static main parameter
(`src/initparameters.cpp` contains ~1250 `addParam` call sites in total across all init functions,
several of them inside loops; `mandelbulber2 -L` prints the result — first all main parameters, then
one fractal container's set). Registration = building a
`cOneParameter` with default/actual (and optionally min/max, morph, type, enum lookup) and inserting
it into the map; duplicate insertion only logs a warning. Major commented blocks inside `InitParams`:

| Block | Example parameters |
| --- | --- |
| image / antialiasing | `image_width`, `image_height`, `tiles`, `antialiasing_*` |
| flight animation | `flight_first_to_render`, `flight_speed`, `anim_flight_dir` |
| keyframe animation | `frames_per_keyframe`, `keyframe_frames_per_second`, `keyframe_collision_thresh` |
| camera | `camera`, `target`, `camera_top`, `camera_rotation`, `fov`, `perspective_type` |
| fractal / engine | `N`, `minN`, `detail_level`, `DE_thresh`, `delta_DE_method/function`, `bailout`, `hybrid_fractal_enable` |
| marching / advanced quality | `abs/rel_min/max_marching_step`, `max_raymarching_steps` |
| stereo | `stereo_enabled`, `stereo_eye_distance`, `stereo_actual_eye` (paramOnlyForNet) |
| volume slicing / mesh export | `voxel_*`, `mesh_output_filename` |
| image effects | AO, glow, background colors (`background_color` with indexes 1..3), clouds, HDR blur, chromatic aberration |
| fog / DOF / MC | `basic_fog_*`, `DOF_*`, `MC_*` |
| lights | `random_lights_*`, `fake_lights_*`, aux light globals |
| nebula | `nebula_*` incl. 4 gradient strings marked `SetAsGradient` |
| files | `file_destination`, `file_background`, `file_envmap`, `file_lightmap`, `description` |
| objects tree | `objects_tree_enable` (definition comment documents the `node_XXXX` scheme) |
| application (paramApp) | NetRender ports, camera movement steps, image channel quality/postfix, `auto_save_images`, `render_autosave_interval_minutes` |
| preferences (paramApp) | `language`, `ui_style_type`, OpenCL settings (`opencl_mode`, `opencl_device_*`), navigator/randomizer quality, keyboard bindings `key_*` |

Other registration functions (all in the same file) create parameter sets **lazily, per object**:

| Function | Naming scheme |
| --- | --- |
| `InitFractalParams()` | registered into each of the 9 `fractalN` containers: `formula` (int enum, default mandelbulb only in `fractal0`), `formula_weight`, `formula_iterations`, `IFS_direction` with index (`IFS_direction_0` … via `addParam(name, index, …)`), `mandelbox_rotation_pos_%1`, `formula_code` (OpenCL stub text) |
| `InitPrimitiveParams(sPrimitiveItem)` | `primitive_<type>_<index>_*`, e.g. `primitive_sphere_3_radius`, plus legacy `_color`/`_reflection` kept for compatibility |
| `InitMaterialParams(materialId)` | `mat<N>_<shortName>` via `cMaterial::Name()`; every short name must be in `cMaterial::paramsList` (`src/material.cpp`) |
| `InitLightParams(lightId)` | `light<N>_<shortName>`, whitelist `cLight::paramsList` (`src/light.cpp`); position/intensity/color defaults differ per light index |
| `InitNodeParams(nodeId)` | `node_%1_…` zero-padded to 4 digits (`node_0001_definition`, `_position`, `_rotation`, `_scale`, `_repeat`, `_material`, `_enabled`, `_detail_level_multiplier`, `_julia_mode`, `_formula_maxiter`, …) |

Indexed parameters use `cParameterContainer::nameWithIndex()` → `name + "_" + index`
(`src/parameters.cpp:454`). Indexing appears both as 1-based scalar variants (`glow_color_1`,
`background_color_2`) and as element slots (`node_0001_`, `mat3_shading`, `IFS_direction_0`).
*Note: no `cameraX_0`-style per-tab scheme exists in the current source; that naming belongs to
Mandelbulber 1.x files and is handled by the importer (see
[Legacy and foreign format support](03-compatibility-and-import.md)).*

Deletion helpers (`DeleteAllPrimitiveParams`, `DeleteAllMaterialParams`, `DeleteAllLightParams`,
`DeleteAllNodeParams`) remove whole groups by name prefix and are run before decoding a settings
file. Exception: the whole scene-reset branch of `cSettings::Decode()` is skipped for
`formatAppSettings` (the startup `.ini`, the resolution-presets file) - application settings store
only `paramApp` entries and must never wipe the scene structure built in `main()`.

The default scene light is created by `InitDefaultSceneLight(par)` (new in 2.36, restoring the
pre-2.36 behavior where a fresh scene always had one directional light): it registers the
`light1_*` set (`InitLightParams(1)` + `light1_is_defined=true`) and a `light`-type objects-tree
node for it (`node_XXXX_definition`, first free id >= 2 - id 1 is the default fractal node -,
material -1, at the origin). It is called from `main()` right after `InitNodeParams(1, gPar)` and
from `RenderWindow::slotResetToDefault()` (File ▸ New), and is idempotent - it returns early when
any `lightN_is_defined` is already true.

## cParameterContainer API (src/parameters.*)

* `addParam` — 4 template overloads (±limits, ±index); the instantiated type set differs per
  overload (the limits variants exist for double/int/CVector3/CVector4/sRGB, the plain and indexed
  ones also for QString/bool). Sets `originalContainer` to the container's current name.
* `Set/Get/GetDefault` — by name or name+index; unknown names log `qWarning` and are ignored
  (`Get` returns a value-initialized `T()`); a `float` specialization of `Get` just wraps double.
* `GetAsOneParameter` / `SetFromOneParameter` / `AddParamFromOneParameter` — whole-record transfer;
  this is what the undo system and the keyframe table use.
* `Copy(name, sourceContainer)` — copy one record between containers.
* `ResetAllToDefault(exclude)` — reset actual→default for everything except `paramApp` records and
  the explicit exclude list; also clears scripts. It reverts `light1_is_defined`/`mat1_is_defined`
  to false and leaves every `node_*_definition` at the default fractal string (not empty), so a
  whole-scene caller must replay the fresh-scene recipe afterwards: `slotResetToDefault()` runs
  `DeleteAllNodeParams` + `InitNodeParams(1)` + `DeleteAllLightParams` + `InitDefaultSceneLight` +
  `DeleteAllMaterialParams` + `InitMaterialParams(1)` + `mat1_is_defined=true` (issue #1424 -
  without it the reset scene had no light and the light node became a phantom second
  "mandelbulb 1"). The same Delete+Init dance is the established pattern in
  `cOldSettings::ConvertToNewContainer` (`src/old_settings.cpp`).
* `GetListOfParameters()` (sorted, case-insensitive), `PrintListOfParameters()` (prints
  non-defaults — used by regression tests), `IfExists`, `DeleteParameter`, `GetVarType`,
  `GetParameterType`, `isDefaultValue`, `SetEmpty`/`IsEmpty`, `SetAsGradient`,
  `HasScript`/`GetScript`/`SetScript`.
* `getImageMeta()` — extracts camera/fov/perspective/stereo values as strings for image file
  metadata (used in `render_job.cpp`, `image->setMeta(...)`).
* Thread safety: every mutating operation locks a member `QMutex` (`m_lock`); the map is
  `QMap<QString, cOneParameter>`.

## UI binding: synchronize_interface (src/synchronize_interface.*)

Widget↔parameter binding is fully convention-based — there is no per-widget code. A widget is bound
iff its `objectName` is `"<typeName>_<parameterName>"` (split at the **first** underscore by
`parseWidgetProperties()`), and its meta class is in the allowed list.
`SynchronizeInterfaceWindow()` runs one function per widget class over all `findChildren` of a
window:

| Prefix (typeName) | Handler | Behavior |
| --- | --- | --- |
| `edit_`, `logedit_`, `vect3_`, `logvect3_`, `vect4_` | QLineEdit | double/text; `vect3_fov_x` style names address one component (`nameVect` = name without last 2 chars, `lastChar` = x/y/z/w) |
| `spinbox_`, `spinboxd_`, `spinbox3_`, `spinbox4_`, `spinboxd3/4_` | QDoubleSpinBox | scalar or vector component |
| `spinboxInt_` | QSpinBox | int (raises min/max if the value exceeds them) |
| `checkBox_` | QCheckBox | bool |
| `groupCheck_` | QGroupBox (checkable) | bool |
| `comboBox_` | QComboBox | int index (or QString if parameter is string); `formula*` names translate combo data → `getInternalId()` of the formula list |
| `colorButton_` | MyColorButton | sRGB |
| `colorpalette_` | cGradientEditWidget | gradient string |
| file selectors | FileSelectWidget | QString path (matched by class only; object names like `text_file_background`) |
| `materialselector_` | cMaterialSelector | material index int |
| `keySequenceEdit_` | QKeySequenceEdit | shortcut strings (`key_*` params) |

Modes: `qInterface::read` (widget → container) and `qInterface::write` (container → widget). Widgets
holding keyboard focus are skipped on write so typing is not interrupted. Line edits show 15 digits;
on read a field which still shows the value of its parameter leaves the parameter alone, so that it
keeps the digits which are not shown. The global flag
`gInterfaceReadyForSynchronization` suppresses reads while a settings file load is in progress.
`cInterface::SynchronizeInterface()` (`src/interface.cpp`) applies the window walker to each dock
(effects, image adjustments, navigation, rendering engine, queue, animation, measurement), the
central widget, the material editor and the optional detached window, plus
`widgetDockFractal->SynchronizeInterfaceFractals()` for the fractal containers.

Invalid number input (since #1161, fixes #902): in `read` mode the numeric line-edit handlers
(`edit_`, `logedit_`, `vect3_`, `vect4_`) check the `ok` flag of `systemData.locale.toDouble()`.
If the text is blank or not a number, the parameter keeps its value and the field is immediately
restored to it; previously such text parsed as `0` and was then clamped to the parameter minimum
(which is how `detail` could be autosaved as `1e-08`). The helper actions of `MyLineEdit`
(double, half, round, invert-sign, slider-driven updates in `qt/my_line_edit.cpp`) are likewise
no-ops while the field is not a number. Valid-but-out-of-range numbers still clamp to min/max,
and the `text_*` handlers are unaffected (an empty string is a legitimate value there).

## Slider pairing: automated_widgets (src/automated_widgets.*)

`cAutomatedWidgets::ConnectSignalsForSlidersInWindow()` walks all `QSlider`/`QDial` children of a
window and, by the same name convention, pairs them with their numeric twin in the same parent:
`slider_X ↔ spinbox_X`, `sliderInt_X ↔ spinboxInt_X`, `slider3/4_X ↔ spinbox3/4_X`,
`dial_X ↔ spinboxd_X` (integer = value × 10^decimals / ×100), `logslider_X ↔ logedit_X`
(position = log10(value) × 100). Moving one updates the other; the paired widgets then feed
`SynchronizeInterface(read)` as usual. (The code comments note `sliderMoved` is used instead of
`valueChanged` to avoid fighting manual edits.)

## Parameter scripts (src/scripts.*)

A parameter may carry a script (`cOneParameter::script`, set through the script dialog /
`cParameterContainer::SetScript`). `cScripts::EvaluateAll(gPar, gParFractal)` is called at the start
of every render (`interface.cpp`), substitutes quoted parameter references with values, maps bare
math function names to `Math.*` (the expression itself is evaluated with Qt's `QJSEngine`), supports
per-vector-component
sections addressed by `x:`/`y:`/`z:`/`w:` markers inside the script, and writes the result back through `SetFromOneParameter`.
Scripts are preserved by undo records but cleared by `ResetAllToDefault()`.

## How a change reaches the render engine

1. User edits a widget → dock emits change signal → `RenderWindow::slotStartRender`.
2. `SynchronizeInterface(read)` pulls all widgets into `gPar`/`gParFractal`.
3. Auto-refresh compares the MD4 hash of `cSettings::CreateText()` against the previous one; on
   change it calls `StartRender()` (`cInterface::PeriodicRefresh`).
4. `StartRender` runs `cScripts::EvaluateAll`, updates camera rotation, `gUndo->Store(...)`, then
   creates a `cRenderJob(gPar, gParFractal, …)`.
5. The job builds `sParamRender` from the containers and dispatches to CPU or OpenCL workers
   (see [Code architecture](../01-overview/02-code-architecture.md)).

## Undo system (src/undo.h / undo.cpp — note the header is `.h`, not `.hpp`)

`cUndo` (global `gUndo`) stores **whole-container snapshots**, not diffs:

* `Store(par, parFractal, frames, keyframes)` — first, it always writes an autosave: condensed
  settings text of the *global* scene (`gPar, gParFractal, gAnimFrames, gKeyframes`) to
  `<dataDirectoryHidden>/.autosave.fract` (`systemDirectories.GetAutosaveFile()`). Then it copies
  the containers into `tempRecord` and starts a 500 ms single-shot `QTimer`.
* `slotDelayedStore()` (timer) — serializes `tempRecord` to
  `<hidden>/undo/undo_NN.fract` (2-digit rotating index, 100 slots) and appends the record to
  `undoBuffer` (max 100; anything after the current level is truncated, so a new edit after Undo
  drops the redo branch — matching the LIFO comment in the header).
* `Undo()` — decrements level; if the record isn't in memory it is re-loaded from its `.fract` file
  by decoding into the record's own containers; then the live `gPar`/`gParFractal` (via
  `ResetDataFrom`, preserving shared_ptr identities) and optionally frames/keyframes are overwritten;
  audio tracks of keyframes are regenerated.
* `Redo()` — symmetric; requires the record to be loaded.
* `FinishStore()` — flushes the pending 500 ms timer immediately (adds `tempRecord` now); used by
  the changed-parameters dialog so two stores around one logical step cannot merge into one.
* `IsLastState(...)` — compares the live scene with the last stored record (settings-text hash plus
  the animated-parameter lists); the dialog uses it to skip a redundant store when adding a
  parameter to an animation changes nothing else.
* At construction `cUndo` counts existing `undo_*.fract` files so the timeline survives restarts.
* `cInterface::Undo()/Redo()` wrap it: disable periodic refresh, regenerate material list and light
  widgets, refresh animation tables, and call `StartRender(true)` (no new undo record).

Call sites of `Store()` include `StartRender`, camera manipulations, keyframe/flight edits, object
tree changes, `CleanSettings` (twice, so the cleaner's own change can be undone).

## See also

* [The .fract settings file format](02-fract-file-format.md)
* [Legacy and foreign format support](03-compatibility-and-import.md)
* [What is Mandelbulber](../01-overview/01-what-is-mandelbulber.md)
* [Code architecture](../01-overview/02-code-architecture.md)
* [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
* [Object tree](../04-objects/01-object-tree.md)
* [Materials](../04-objects/03-materials.md)
* [Keyframe animation](../08-animation/01-keyframes.md)
* [Flights](../08-animation/02-flights.md)
* [Main window](../09-interface/01-main-window.md)
* [Preferences](../09-interface/05-preferences.md)
