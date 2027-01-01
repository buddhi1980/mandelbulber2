# The `.fract` settings file format

`.fract` files are plain-text, INI-like scene descriptions written and read by the `cSettings`
class (`src/settings.cpp` for text creation/decoding, `src/settings_compatibility.cpp` for the
version-migration part of the same class). The same writer/reader also produces the application
`.ini`, the NetRender settings stream, queue copies and toolbar snippets. All statements below were
verified against the current sources and the shipped example files in
`deploy/share/mandelbulber2/examples/`.

## Anatomy of a file

```
# Mandelbulber settings file
# version 2.33
# only modified parameters
[main_parameters]
ambient_occlusion_enabled true;
camera 1,62382498965355 -2,94314268930689 1,23834625606684;
detail_level 2;
[fractal_1]
formula 14;
power 8;
[description]
my notes …
[keyframes]
frame;framesPerKeyframe;main_camera_x;main_camera_y;…
0;100;1,108;-2,276;…
interpolation;morphAkima;morphAkima;…
```

## Header and version

`cSettings::CreateHeader()` always writes three `#`-comment lines:

1. `# Mandelbulber settings file` — the validity marker;
2. `# version X.YY` — written from `appVersion = MANDELBULBER_VERSION` (`src/system.hpp`,
   currently **2.35**);
3. the format marker: `# all parameters` (`formatFullText`), `# only modified parameters`
   (`formatCondensedText` and `formatNetRender`) or `# application settings` (`formatAppSettings`).

`DecodeHeader()` requires ≥3 lines, the marker text in line 1, a parseable number in line 2 and one
of the three format phrases in line 3 (otherwise: *"Format not specified in the header"*). A file
newer than the program (`fileVersion > appVersion`) is rejected outright. The parse loop always
skips the first three lines (`for (int l = 3; …)`), so `#` comments are effectively legal **only**
in the header — a stray comment inside a section is treated as a broken line.

## Sections

| Section | Written when | Read by |
| --- | --- | --- |
| `[description]` | only if non-empty (full/condensed formats) | free text appended line-by-line into the `description` parameter |
| `[main_parameters]` | always | `DecodeOneLine` into `gPar` |
| `[fractal_N]` (N = 1…99, 1-based in the file) | only if that container produced any line | into `fractal->at(N-1)`; `ensureCapacity` grows the container and `resize()` fully initializes the added slots (`InitFractalParams` + `fractalN` container name), so sections above 9 load correctly; sections with no changed parameters are not emitted |
| `[frames]` | flight animation exists | CSV into `cAnimationFrames` (flight) |
| `[keyframes]` | keyframe animation exists | CSV into `cKeyframes` |

Unknown section names are silently ignored (the section string matches none of the branches).
Because `[keyframes]`/`[frames]` are written last, appending parameter lines at the end of a
sectioned file makes them land in the animation section instead of `[main_parameters]`, where they
are not applied — a pitfall already documented in the repository's AGENTS.md.

## Line syntax: `name value;`

The line format is **name, single space, value, terminating semicolon** — not `name = value`:

```cpp
text = QString("%1 %2;\n").arg(name).arg(value);          // plain
text = QString("%1 %2;%3;\n").arg(name).arg(value).arg(script);  // with script
```

`DecodeOneLine()` splits at the first space and at the first semicolon, strips one layer of
matching surrounding quotes from both name and value, and (if present) reads the script text
between the 2nd and 3rd semicolon into the parameter's `script` slot. A line without space or
semicolon fails and counts toward the error budget.

Value encodings per type (from `cMultiVal::Get/Store` and `CreateOneLine`/`DecodeOneLine`):

| Type | Example in file | Notes |
| --- | --- | --- |
| bool | `true` / `false` | parsed as `value == "true" ? "1" : "0"` |
| int | `250` | |
| double | `1,62382498965355` | 15 significant digits, `%L1` locale formatting — in comma locales the decimal separator in files is a comma; `everyLocaleDouble()` normalizes `.`/`,` on load; the reading and the writing locale are kept identical and unambiguous at startup (`UnambiguousNumberLocale()`, PR #1156) |
| CVector3/4 | `0 0 0` | space-separated components |
| sRGB color | `8100 7200 3e00` | three 4-digit hex numbers (16-bit components, `typeRgb` parses them with `toInt(nullptr,16)`) |
| enumeration | `equirectangular` | stored as index through `enumLookup` |
| gradient string | `0 ff0000 5000 000000 9999 ff00ff` | position+hex pairs (e.g. `mat1_surface_color_gradient`, nebula palettes) |
| custom formula | `formula_code <base64>` | zlib `qCompress(level 9)` + base64 via `CompressAndCode()` / `DecodeAndDecompress()` |

Condensed files (the normal "Save settings") contain only parameters whose actual value differs
from the default (`!parameter.isDefaultValue()`), except: full/net formats write everything, and
parameters **with a script** are always written. NetRender additionally writes `paramOnlyForNet`
records; `paramApp` records are saved only into the `.ini` or when explicitly whitelisted via
`SetListAppSettings()` (NetRender ships a fixed list: `opencl_mode`, image channel qualities, etc.).

## Encoding of lists and compound objects

There is no generic list mechanism; collections are parameter-name patterns, lazily (re-)created
while decoding:

* **Indexed scalars/colors**: `addParam(name, index, …)` → `glow_color_1`, `background_color_2`.
* **Primitives**: `primitive_<type>_<n>_<param>` (e.g. `primitive_sphere_1_radius`);
  when `DecodeOneLine` sees a `primitive_*` name whose `<type>_<n>` triplet is unknown, it calls
  `InitPrimitiveParams()`, remembers the primitive in `listOfLoadedPrimitives` and (for old files)
  injects temporary transform params.
* **Materials**: `mat<N>_<shortName>` — the short name must be in `cMaterial::paramsList`; unknown
  `mat*` names are an error. `mat<N>_is_defined true` flags real materials, and
  `CheckIfMaterialsAreDefined()` guarantees at least material 1 exists after loading. Material
  **textures** are just path strings (`mat3_file_color_texture`, …); animated sequences use `%`
  placeholders in the file name (`AnimatedFileName()` in `src/files.cpp` replaces runs of `%` with
  the zero-padded frame number).
* **Lights**: `light<N>_<shortName>` against `cLight::paramsList`, plus `light<N>_is_defined`.
* **Objects tree** (format ≥ 2.35): one `node_%04d_definition` string per node plus per-node
  transform/fractal parameters. The definition value is a comma-separated tuple
  `name,id,type,parent_id,object_id,displayOrder` (comment in `src/objects_tree.cpp`, example
  `"hybrid group 1,1,0,0,-1,0"`; type values from `enumNodeType` in `src/object_node_type.h`:
  fractal=1, primitive=2, hybrid=10, booleanAdd/Mul/Sub=11..13). `DecodeOneLine` accepts only
  whitelisted node suffixes (`definition, position, rotation, scale, repeat, material,
  detail_level_multiplier, julia_mode, julia_c, fractal_constant_factor, initial_waxis,
  smooth_de_combine_enable, smooth_de_combine_distance, formula_maxiter`); `Decode()` pre-scans the
  text for `node_*_definition` lines so it only initializes nodes actually present (avoiding a
  phantom `node_0001`). Files ≤2.34 instead carry the **legacy flat format** (`formula_1…9`,
  `primitive_*` transforms, `boolean_operator_N`), rebuilt into nodes by `cObjectsTreeMigrator`.
* **Custom formulas**: per-fractal `formula_code` (compressed, above) with `formula` selecting the
  slot; there is no separate custom-formula section.

## Keyframe / frame tracks

`CreateAnimationString()` writes a CSV:

* Header row: `frame;framesPerKeyframe;<columns>` (the `framesPerKeyframe` column is required for
  fileVersion ≥ 2.26; older files use the `frames_per_keyframe` parameter value). `cSettings`
  throws if those columns are missing.
* Column names are full parameter names: `main_camera_x`, `fractal0_power`, `mat1_…` — vector
  parameters expand to `_x/_y/_z` (`_w` for 4D) and colors to `_R/_G/_B` decimal columns.
  Since the pre-2.35 animation-import fix (plan variant C2) the sections are **not decoded inline
  during the `Decode()` line loop**: their raw lines are buffered (`pendingFramesLines` /
  `pendingKeyframeLines`) and processed by `cSettings::DecodeAnimationSection()` AFTER
  `Compatibility2()` migrated the containers. The column groups (merged by suffix inspection)
  are mapped onto live destinations through the objects-tree migration journal
  (`resolveLegacyAnimTargets()`) with `Compatibility()` name renames as fallback, converted cell
  values are written into the real containers, `AddFrame()` snapshots them and the container
  baseline is finally restored. Files ≥ 2.35 map to identity destinations (empty journal).
* One row per keyframe: frame index must be consecutive (`Missing frame no N` error otherwise);
  empty cells mark the parameter "not set at this frame" (`SetEmpty`).
* A final `interpolation;…` row (keyframes only) stores the per-parameter `morphType`
  (`morphNone/morphLinear/morphAkima/…`), applied via `cKeyframes::ChangeMorphType`. For pre-2.35
  files it is mapped positionally over the SOURCE column groups (fan-out tracks inherit the morph;
  dropped columns still consume an entry).

After the deferred section decode, if the keyframes object ended up with no animated parameters at
all, `Decode()` registers default tracks for `camera`, `target` and `camera_top`; parameters
starting with `animsound_` are deferred until animation data is loaded
(`linesWithSoundParameters`) and their embedded track names are rewritten by
`rewriteAnimSoundLine()` using the journal-collected rename map (fan-out duplicates the line);
`flightanimsound_*` lines are ignored. Finally `LoadAllAudioFiles()` loads the referenced audio.

## Thumbnails

Thumbnails are **not embedded in the file**. Instead, every serialization (`CreateText`) computes an
MD4 hash of the settings text *excluding the header* (`QCryptographicHash::Md4`); `LoadFromFile`
computes its MD4 over the complete loaded text (header included). `cThumbnail` (`src/thumbnail.cpp`) renders a tiny
still into `<hidden data dir>/thumbnails/<md4hex>.png` (`systemDirectories.GetThumbnailsFolder()`)
— on cache hit the PNG is simply reloaded; the same mechanism powers `cThumbnailWidget` (keyframe
table, settings browser, preview dialogs) and touches the file to keep it fresh. Thumbnails older
than 365 days are deleted at startup (`DeleteOldChache(..., 365)` in `src/system.cpp`), and
Preferences has a "delete thumbnails" action. The hash doubles as a change detector for auto-refresh
and as part of queue file names. Saved images carry camera/fov metadata via
`cParameterContainer::getImageMeta()` (`render_job.cpp`) — again not in the `.fract`.

## Missing parameters and tolerance

* Before decoding (non-selective loads) `Decode()` resets all scene containers to defaults
  (`ResetAllToDefault` keeps `paramApp` values), deletes primitive/material/light/node parameter
  groups, clears animation frames and morph caches — so anything absent from the file stays at its
  registered default. This reset is skipped for `formatAppSettings` files (startup `.ini`,
  resolution presets): application settings never modify the scene.
* Unknown parameter names produce a visible error line and increment `errorCount`; **more than 3
  errors abort the whole load**. Exceptions: names recognized by
  `cObjectsTreeMigrator::IsTemporaryLegacyParamName()` (e.g. `formula_maxiter_1..9`,
  `boolean_operators`, `repeat_from`) are silently skipped, `Compatibility()` can rename a line to
  `"skip"`, and empty values for non-string types yield "Missing value for parameter" errors.
* Files older than the current format are first fed "temporary legacy" parameters
  (`InjectTemporaryLegacy*Params` when `fileVersion < 2.35`) so unknown lines can land somewhere,
  then renamed/migrated by `Compatibility`, `Compatibility2`, `Compatibility3` — full details in
  [Legacy and foreign format support](03-compatibility-and-import.md).
* Selective loading/saving (`SetListOfParametersToProcess`) filters single lines by the
  `main_`/`fractalN_` prefixes — used for material transfers; a forced fractal index
  (`SetFractalFormulaIndex`) can retarget the formula number.

## Writing / saving flow

`cInterface`/`RenderWindow` drive it (`src/render_window_menu.cpp`):

1. `SynchronizeInterface(read)` — pull UI into containers.
2. `cSettings(formatCondensedText).CreateText(gPar, gParFractal, gAnimFrames, gKeyframes)`.
3. Optionally `AddAuthorTextToDescription()` (preference `settings_author_text`, `%date%`/`%time%`
   placeholders; only for menu saves) which forces a re-`CreateText`.
4. `SaveToFile(filename)` (or `SaveToClipboard()`); failure shows an error dialog.
5. `systemData.lastSettingsFile` updated + recent-files list (`files.recent`).

Loading (`slotMenuLoadSettingsFromFile`) constructs `cSettings(formatFullText)` but the effective
behavior comes from the file header, then `Decode(...)` → material list regeneration, light rebuild,
`SynchronizeInterface(write)`, animation table refresh, description popup. On exit the application
settings are written with `formatAppSettings` into
`<hidden dir>/mandelbulber_<version>.ini` (`systemData.GetIniFile()` — older `mandelbulber_*.ini`
files ≥ 212 are found and copied forward automatically, see `src/system_data.cpp`). A
`default.fract` in the user settings folder ("Save settings as default" / startup reset) is loaded
via `cInterface::LoadDefaultSettings()`. With the preference `save_settings_with_image`, saving an
image also writes a condensed `.fract` sidecar next to it.

## Backup and autosave behavior

* **Autosave**: every `cUndo::Store()` (triggered by basically any scene change) writes the whole
  current scene — including animations — to `<hidden dir>/.autosave.fract`. On clean shutdown the
  file is removed; if it still exists at startup, `cInterface::AutoRecovery()` offers to restore the
  session from it.
* **History**: before each render start (and each keyframe/flight change) a timestamped copy
  `history/autosave_YYYYMMDD_HHMMSS.fract` is written (`systemDirectories.GetHistoryFileName()`);
  history is cached with the same 365-day cleanup.
* **Undo ring**: up to 100 snapshots `undo_XX.fract` in `<hidden dir>/undo/` (previous section of
  the undo doc in [Parameter system](01-parameter-system.md#undo-system)).
* **Queue copies**: `cQueue::Append()` stores a private copy `queue_<name>_<md4hash>.fract`, so queued
  renders are immune to later scene edits.

## Related file formats

* `.fractlist` (queue batch lists): one `.fract` path per line plus optional `STILL|KEYFRAME|FLIGHT`
  render type, `#` starts a comment — parsed in `cQueue::AppendList()` (`src/queue.cpp`).
* NetRender transmits condensed-format settings text inline over the job message
  (`cNetRenderServer::SetCurrentJob`), textures sent as raw file blobs alongside.
* Command line: `mandelbulber2 file.fract` loads through the same `cSettings` path
  (`src/command_line_interface.cpp`, which also supports passing the whole settings text on stdin,
  `--touch` to rewrite/re-save a file, and `-O "KEY=VALUE#KEY=VALUE"` overrides applied after
  decoding). CLI gotchas (verified 2.35): only the **last** `-O` option occurrence is read
  (`parser.value()`, so chain several overrides inside one `-O` separated by `#`); bool parameters
  must be given as `1`/`0` - `-O "flag=true"` was verified to act as *false* (only `#`-separated
  `1` enables); for `-K`/flight animation `-o` is concatenated verbatim with the frame name, so
  the folder path **must end with `/`**.

## See also

* [Parameter system](01-parameter-system.md)
* [Legacy and foreign format support](03-compatibility-and-import.md)
* [Code architecture](../01-overview/02-code-architecture.md)
* [Object tree](../04-objects/01-object-tree.md)
* [Textures](../04-objects/04-textures.md)
* [Keyframe animation](../08-animation/01-keyframes.md)
* [Flights](../08-animation/02-flights.md)
* [NetRender](../05-rendering/03-netrender.md)
* [Dialogs](../09-interface/03-dialogs.md)
