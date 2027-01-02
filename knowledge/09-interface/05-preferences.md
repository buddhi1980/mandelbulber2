# Application Preferences and Environment

Application-wide configuration is handled by the **Program Preferences** dialog
(`cPreferencesDialog`, `qt/preferences_dialog.ui` / `.cpp`), opened via File ▸ Program Preferences or
Ctrl+P. `RenderWindow::slotMenuProgramPreferences()` creates it lazily (singleton instance kept in
`RenderWindow::preferencesDialog`) and just raises it on repeat calls. Every control maps to a
*parameter* like the rest of the UI — the `paramApp`-scoped entries of `InitParams()`
(`src/initparameters.cpp`) — and is read back on accept with
`SynchronizeInterfaceWindow(this, gPar, qInterface::read)`. The same parameters persist across runs
through the INI settings file (see below).

The dialog has four tabs: **General**, **Image**, **OpenCL (GPU)** (the tab is removed at runtime
when built without `USE_OPENCL`) and **Shortcuts**.

## General tab

- *Default file paths* group: editable `MyLineEdit`s with folder-picker buttons, bound to
  `default_settings_path`, `default_image_path`, `default_textures_path`,
  `default_user_textures_path`, `toolbar_path`. Defaults come from `systemDirectories`
  (`<data>/settings`, `<data>/images`, shipped textures under `sharedDir`, `<data>/textures`,
  `~/.mandelbulber/toolbar`). These folders are the starting points of the corresponding file
  dialogs and the toolbar preset location.
- *System Look and Feel*: `comboBox_ui_skin` (normal, dark, light, space light, space dark,
  space dark green, space dark blue, space dark red), `comboBox_ui_style_type` (Qt widget style
  taken from `QStyleFactory::keys()`; falling back to `Fusion` — parameter default is
  `"Fusion"`), `comboboxLanguage`, `spinboxInt_ui_font_size`, `spinboxInt_custom_formula_font_size`,
  `spinboxInt_toolbar_icon_size`, `groupCheck_ui_colorize` + `ui_colorize_random_seed`,
  `checkBox_display_tooltips` (global tooltip suppression implemented in
  `RenderWindow::eventFilter`), `spinboxInt_ui_layout_spacing`. A label reminds that look-and-feel
  changes need an application restart.
- *Randomizer*: `comboBox_randomizer_preview_size/quality` — preview settings used by the
  randomizer dialog.
- *Advanced*: `spinboxInt_limit_CPU_cores` (rendering thread cap, default = detected logical CPU
  count), `spinboxInt_render_autosave_interval_minutes` ("Save intermediate image every
  (minutes)", 0-10000, 0 shown as "off"; periodic still-render autosave, see
  [05-rendering/01-pipeline.md](../05-rendering/01-pipeline.md)), `spinboxInt_maximum_texture_cache_size` (GB, feeds
  `gTextureCache->setMaxSize()`), `comboBox_threads_priority` (rendering thread scheduling,
  parameter `threads_priority`), `spinbox_auto_refresh_period` (seconds, live-preview re-render
  cadence), `spinboxInt_logging_verbosity` (0–3, see logging section),
  `checkBox_console_output_enable`, and a read-only label with the log file path.
- *Animation render times*: `checkBox_anim_save_render_times` and
  `spinbox_anim_render_time_threshold` (list frames slower than N seconds) — used by
  `cAnimationRenderTimes`, see [08-animation/04-automation.md](../08-animation/04-automation.md).
- Behaviour switches: `checkBox_quit_do_not_ask_again`,
  `checkBox_description_popup_do_not_show_again`, `groupCheck_settings_author_text_enabled` +
  `text_settings_author_text` (author comment added to saved `.fract` files).
- Buttons *Retrieve default toolbar presets* / *Retrieve default materials in material folder*
  re-copy shipped examples into the user directories (with confirmation).

## Language and translation loading

Supported languages are hard-coded in `InitSystem()` (`src/system.cpp`):
`en_EN, pl_PL, de_DE, it_IT, nl_NL, es_ES, fr_FR, zh_CN` stored in
`systemData.supportedLanguages`; the preferences combo lists their display names. The parameter
`language` defaults to `"unknown"`; on first use the system locale is matched (full name first,
then two-letter prefix, e.g. `de_AT` → `de_DE`), falling back to English.

`UpdateLanguage()` (`src/system.cpp`, called from `main.cpp` before the GUI is built and again after
settings load) installs three translators:

1. main UI: `<language>.qm` loaded from `systemDirectories.sharedDir + "/language"`
   (files in `mandelbulber2/language/`, e.g. `pl.qm`),
2. formula descriptions: `formula_<language>.qm` from the same folder,
3. Qt stock strings: `qt_<locale>.qm`/`qtbase_<locale>.qm` from Qt's translations path.

Because translators are attached during startup, switching language takes effect after a restart.

## Look & feel: skins, styles, fonts

`UpdateUISkin()` (`src/system.cpp`) builds a `QPalette` per `ui_skin` value: 0 = normal (cached
default palette, no overrides), 1 = dark (backgrounds 53/25 grey, white text), 2 = light; values
3–7 are the "space"/Nasalization skins which additionally register the bundled font
`:/fonts/fonts/nasalization-rg.ttf` and call `QApplication::setFont("nasalization")` with themed
blue/green/brown palettes. `UpdateUIStyle()` applies the selected `QStyleFactory` style
(`ui_style_type`). Both are called in `main.cpp` before `ShowUi()`; the dialog also live-applies
them when you change the combos (`on_comboBox_ui_skin_currentIndexChanged`,
`on_comboBox_ui_style_type_currentIndexChanged`) and in `on_buttonBox_accepted` the application
font size (`ui_font_size`) is pushed to the main window. `cInterface::ColorizeGroupBoxes()` tints
group boxes pseudo-randomly from `ui_colorize_random_seed`, and `AdjustLayoutSpacing()` applies
`ui_layout_spacing`. **There is no OpenGL/DirectX accelerated UI rendering option anywhere in the
code**: the central image and all widgets are plain software-painted Qt widgets
(`RenderedImage::paintEvent` with `QPainter`).

## Startup behaviour, autosave and file locations

There is **no welcome dialog** in the current tree (no `src/welcome_dialog.*`, no string "welcome").
What actually happens, in order (see `src/main.cpp`):

1. `InitSystem()` determines directories: `homeDir` = `QDir::homePath()`; hidden data dir
   `~/.mandelbulber/` (`dataDirectoryHidden`) on Linux/macOS-classic layout, public data dir
   `~/mandelbulber/` (`dataDirectoryPublic`); on Windows/macOS both point to `<home>/mandelbulber/`
   (`src/system.cpp`). `sSystem::Upgrade()` moves user folders (settings, images, slices, materials,
   animation) out of the hidden directory once `~/mandelbulber/settings` exists — afterwards
   `GetDataDirectoryUsed()` returns the public directory.
2. `CreateDefaultFolders()` creates settings/images/slices/materials/animation/gradients/history/
   queue/toolbar/thumbnails/customWindowState/httpCache/netrender/openclTemp/customFormulas/
   openclCache/undo folders, copies example toolbar presets and materials, and (on CL builds) C
   formula examples; on failure `main()` aborts with exit code 73.
3. Application settings are loaded from the INI file
   `~/.mandelbulber/mandelbulber_<versionInt>.ini` (version 2.35 → `mandelbulber_235.ini`;
   `sSystem::GetIniFile()` falls back to copying the newest older INI ≥ 2.12). Only `paramApp`
   parameters persist there (`InitParams` marks language, skins, paths, OpenCL, keys, etc. —
   including `favourite_formulas`, which has no dialog widget and is toggled from the formula
   combo box context menu, see [Formula library](../03-fractal-core/02-formula-library.md)).
4. `CreateDefaultFolders` → CLI parsing → `cInterface::ShowUi()` → containers synchronized from
   `gPar`. Then **auto-recovery**: `cInterface::AutoRecovery()` checks
   `~/.mandelbulber/.autosave.fract`; if it exists (previous run crashed — normal quit deletes the
   file in `QuitApplicationDialog`), the user is asked whether to recover the latest work, and the
   file is decoded into gPar/gParFractal/animations. If not recovered,
   `cInterface::LoadDefaultSettings()` loads `~/mandelbulber/default.fract` (or the hidden-dir
   equivalent) when that file exists — the target of the View/File-menu *Save as default settings*
   action. The **autosave file is rewritten on every undo store**
   (`cUndo::Store()` in `src/undo.cpp`), i.e. with each user change; additionally each started
   render saves a timestamped snapshot into `<data>/history/autosave_YYYYMMDD_HHMMSS.fract`
   (`RenderWindow::slotStartRender`).
5. `QSettings settings` (org "Mandelbulber", app "Mandelbulber" — under `~/.config/Mandelbulber/`
   on Linux) stores window geometry/state (`mainWindowGeometry`, `mainWindowState`), the
   detached-window geometry and per-widget saved values; window layout menu items write these keys
   (see [01-main-window.md](01-main-window.md)).

## Image tab

Controls how `Save as …` (all formats from the Image menu) behaves; all parameters are `paramApp`:

- *Image Settings*: per-channel enable/quality/postfix rows for **Color**, **Alpha**, **Z buffer**
  (`color_enabled/quality/postfix`, `alpha_*`, `zbuffer_*`).
- *Z-buffer options*: `zbuffer_invert`, `zbuffer_logarithmic`, constant depth range
  (`zbuffer_constant_range` with `zbuffer_min_depth`/`zbuffer_max_depth`).
- *Optional Image Channels*: additional AOVs rendered on demand — diffuse, world positions, world
  normals, surface normals, specular, shadow channel, global illumination, ambient occlusion
  (raw AO factor before intensity/colour; PR #1162), non-denoised,
  without-DOF (color image from before the DoF effect; requires DoF on, not Monte-Carlo DoF,
  not two-pass red-cyan stereo) — (`*_enabled`, `*_quality`, `*_postfix`); a note explains they
  appear only when requested.
- *Misc Image Settings*: `jpeg_quality`, `png_compression_level`, JXL knobs (`jxl_effort`,
  `jxl_distance`, `jxl_lossless`, `jxl_hdr_mode`, `jxl_sdr_white_nits`, `append_alpha_jxl`),
  `append_alpha_png` (PNG/TIFF), `linear_colorspace` (EXR),
  `save_channels_in_separate_folders`, `stereoscopic_in_separate_files`, and
  `checkBox_save_settings_with_image` — embeds the `.fract` settings next to each saved image (the
  writer path is in `RenderedImage`/image-save code, `save_settings_with_image`).
- *Thumbnail options*: `thumbnails_with_opencl` plus **Generate/Clear** thumbnail cache buttons.
  The cache lives in `systemDirectories.GetThumbnailsFolder()` (`~/.mandelbulber/thumbnails`) as
  files named by a 32-char hash; the settings browser and toolbar render missing thumbnails on
  demand (`settings_browser_use_opencl` selects the engine; the commented-out "load cache from
  server" block in `preferences_dialog.cpp` shows an old CDN feature that is disabled).

## OpenCL (GPU) tab

Device selection for the renderer: enable switch (`opencl_enabled`), platform list
(`listWidget_opencl_platform_list`, writes `opencl_platform`), multi-select device list
(`listWidget_opencl_device_list`, joined hashes stored in `opencl_device_list`), device type filter
(`opencl_device_type`: gpu/default/all/cpu/accelerator), precision (`opencl_precision`: single /
double; the combo box is enabled only when OpenCL is enabled and every selected device
supports FP64, otherwise it shows a warning and the renderer falls back to single; see
[engines](../01-overview/03-cpu-and-opencl-engines.md)), memory limit (`opencl_memory_limit` MB with slider + suggested value), job size multiplier
(`opencl_job_size_multiplier`), `checkBox_opencl_use_fast_relaxed_math`,
`checkBox_opencl_disable_build_cache`, a *clang-format path* field
(`clang_format_path`, used by the custom formula editor) and a **Clear OpenCL cache** button that
empties `~/.mandelbulber/openclCache` (compiled kernels; they are rebuilt on next render). On
accept, if platform/device selection changed, `cOpenCl::Reset()` + `ListOpenClDevices` +
`EnableDevicesByHashList` + `CreateAllContexts` are re-run (`on_buttonBox_accepted`). Note the
per-render *mode* combo (fast/limited/full) is in the Navigation dock, not here; NetRender options
live in the Rendering engine dock ([02-docks.md](02-docks.md)).

## Shortcuts tab and key bindings

Sixteen `QKeySequenceEdit` fields bound directly to the `key_*` parameters
(`key_render`, `key_stop`, `key_move_forward/backward/left/right/up/down`,
`key_rotate_up/down/left/right`, `key_roll_left/right`, `key_add_keyframe`,
`key_modify_keyframe`) — the runtime lookup used by `cShortcuts::getShortcut()` is documented in
[01-main-window.md](01-main-window.md). Two presets: **Default layout** (Q/Z/A/D, W/S, arrows,
`,`/`.`, R/T/K/M) and **MB3D layout** (W/S/A/D, E/C, I/J/K/L, U/O) — both written directly into
`gPar` and re-synced to the widgets. Mouse interaction itself is configured by the *Mouse function*
combo in the main window.

## Logging verbosity and console output

`logging_verbosity` (0–3, default 1) is copied into `systemData.loggingVerbosity` on accept and
main() startup; it gates `WriteLog` messages and their visibility in the Info dock / console.
`console_output_enable` controls whether log lines are echoed to stdout. The log file path is
`systemData.logfileName` = `~/.mandelbulber_log.txt` (Windows: `mandelbulber_log.txt` in home),
displayed read-only in the dialog and pre-populated into the Info dock via
`MyLogWidget::initFromLogFile()`.

## Development/test flags

`src/test.cpp` / `test.hpp` implement a `Test` `QObject` for the **command line** (`--test`,
`--benchmark [difficulty] [output]`, handled in `cCommandLineInterface`), executed through
`QTest::qExec`; it renders the curated examples listed in `examples/test_examples.lst` (100 files
selected for version/effect/object-type diversity - not the whole folder, which would exceed the
QtTest function timeout), flight/keyframe animations, image-save round-trips, netrender
and morph-spline checks in a scratch folder `~/.mandelbulber/.temporaryTestFolder`, with a
`regressionScenes()` pass driven by `cRegressionTest`. These modes do not appear in the GUI
preferences. Developer-oriented GUI options include `clang_format_path` and
`custom_formula_font_size` (custom formula editor), `settings_browser_use_opencl`,
`opencl_reserved_gpu_time` and `thumbnails_with_opencl`.

## See also

- [01-main-window.md](01-main-window.md) — where preferences take effect (layouts, toolbar,
  shortcuts runtime)
- [03-dialogs.md](03-dialogs.md) — other dialogs
- [04-assets-help.md](04-assets-help.md) — shipped data folders (language, toolbar, examples)
- [02-parameters-and-files/01-parameter-system.md](../02-parameters-and-files/01-parameter-system.md)
  — `paramApp` scope and serialization
- [02-parameters-and-files/02-fract-file-format.md](../02-parameters-and-files/02-fract-file-format.md)
- [05-rendering/01-pipeline.md](../05-rendering/01-pipeline.md) — threads and OpenCL behind the flags
- [05-rendering/03-netrender.md](../05-rendering/03-netrender.md)
