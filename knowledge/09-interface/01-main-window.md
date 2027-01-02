# Main Window (`cRenderWindow`)

The GUI application is built around one main window, the class `RenderWindow` (the code calls it
`RenderWindow`; it is the "cRenderWindow" of older naming conventions). Its declaration is in
`src/render_window.hpp` and the implementation is split across four files:
`src/render_window.cpp` (constructor/destructors/getters), `src/render_window_menu.cpp` (menu and
file/image action slots), `src/render_window_slots.cpp` (widget slots, mouse/keyboard handling,
close event) and `src/render_window_buttons.cpp` (currently only includes the generated UI header —
the per-button logic moved elsewhere). The layout itself comes from `qt/render_window.ui`
(class `Ui::RenderWindow`). The orchestrating class is `cInterface` (`src/interface.cpp`), which is
a `friend` of `RenderWindow` and wires all signals in `cInterface::ConnectSignals()`.

There is no separate "welcome dialog" in the current tree — a grep for `welcome` across `src/` and
`qt/` finds nothing. First-start behaviour is covered in the Preferences chapter
([05-preferences.md](05-preferences.md)): default folders are created, the language defaults to the
system locale, and default/example settings are loaded (auto-recovery aside).

The title bar shows the program name with the version (`MANDELBULBER_TITLE`, i.e.
`"Mandelbulber " + MANDELBULBER_VERSION_STRING`) followed by the current settings file in
parentheses - e.g. `Mandelbulber 2.36-dev (scene.fract)` or `(from clipboard)`. All six
`setWindowTitle()` call sites (`interface.cpp` at startup, `render_window_menu.cpp` on
load/save/import/clipboard, `render_window_slots.cpp` on preset load) build it from that macro, so
dropping the `-dev` suffix at a release bump changes the title automatically. The initial
`windowTitle` in `render_window.ui` is overridden before the window is shown.

## Window anatomy

`render_window.ui` defines a `QMainWindow` with:

- a **central widget** (`centralwidget`) containing `widgetWithImage`:
  - `scrollAreaForImage` (`MyScrolledArea`) — the render view area; the `RenderedImage` widget
    (`src/rendered_image_widget.cpp`, created by `cInterface` and added to
    `scrollAreaLayoutRenderedImage`) paints the progressively-rendered image with `paintEvent()`.
  - a control row below the image: **Zoom** combo `comboBox_image_preview_scale` (items: Fit, 400%,
    200%, 100%, 50%, 25%, 10% — display scale of the preview, stored as `image_preview_scale`),
    **Cursor** checkbox (`checkBox_show_cursor`), **Mouse function** combo
    (`comboBox_mouse_click_function`), the camera-drag mode buttons (`toolButton_multiMode`,
    `toolButton_rotMode`, `toolButton_rollMode`, `toolButton_rotAroundMode`,
    `toolButton_moveMode`), **Precise rotations** toggle (`toolButton_preciseRotation`) and a **Grid**
    combo (`comboBox_grid_type`: Crosshair, Thirds grid, Golden ratio — composition guides drawn on
    the image, `RenderedImage::SetGridType`). **3D grid** (`checkBox_placement_grid`) shows a grid in
    the space of the fractal for placing objects: red lines along x, green along y, blue along z,
    faint behind surfaces, with the coordinates of the line under the mouse pointer. The `...`
    button opens its settings (`cPlacementGridSettings`): planes x-y, x-z, y-z, spacing (0 = 1/5 of
    the distance to the target, rounded to 1, 2 or 5), origin. The lines come from
    `PlacementGridLines()` (`src/placement_grid.cpp`); they are only drawn on the preview, never into
    saved images. The grid isn't shown with stereoscopic rendering. The settings are application parameters (`placement_grid*`).
- a **menu bar** (see below), a **status bar**, and one **QToolBar**.
- thirteen **QDockWidget** panels (Navigation, Effects, Objects, Image adjustments, Rendering engine,
  Info/log, Animation, Statistics, Queue, Measurement, Material editor, Materials, Gamepad) —
  detailed in [02-docks.md](02-docks.md).

### Menu bar structure (from `render_window.ui`)

| Menu | Actions (in order) |
| --- | --- |
| **File** (`menuFile`) | New (`actionReset_to_default`, Ctrl+N), Load settings… (Ctrl+O), Load settings from clipboard… (Alt+O), Settings browser… (thumbnail browser), submenu *Recent settings…*, Save settings (Ctrl+S), Save settings to clipboard (Alt+S), Import settings from old Mandelbulber v1.21 (Ctrl+I), Import from Mandelbulb3d (Ctrl+Alt+I), Export Voxel Layers, Export Mesh (Ctrl+M), Save as default settings, Delete default settings, Program Preferences (Ctrl+P), Quit (Ctrl+Q). "Load example…" (Ctrl+Alt+O) is also defined here. |
| **Image** (`menuImage`) | Save as Image (Ctrl+Alt+S), Save as JPG, PNG, PNG 16 bit, PNG 16 bit with alpha, EXR, TIFF, JPEG XL, HDR (EXR/TIFF/JXL entries are hidden when the corresponding compile flag `USE_EXR`/`USE_TIFF`/`USE_JXL` is off — see `cInterface::ShowUi`). |
| **Edit** (`menuEdit`) | Render Image (Ctrl+R), Stop rendering (Ctrl+T), Undo (Ctrl+Z), Redo (Ctrl+Y), Randomize all…, Clean settings…, Changed parameters… |
| **View** (`menuView`) | Save window layout as startup, Reset window layout to default, Window layout for animation, Stack all docks, submenu *Saved window layouts* (entries populated from `*.geometry` files, plus "Add current window settings" / "Remove Window settings…"), Detach image from main window (checkable), and checkable show/hide entries for the animation, Info, toolbar, statistics, gamepad (removed in non-`USE_GAMEPAD` builds), queue and measurement docks. |
| **About** (`menuAbout`) | About Mandelbulber, About Qt, About Third Party. |
| **Help** (`menuHelp`) | User Manual (Ctrl+H), News, HotKeys (Alt+H). |

An `actionTest` ("Test") is defined in the .ui but is not attached to any menu and has no slot
connected. An unused `actionSave_settings_as` (Ctrl+Shift+S) exists similarly; `Save settings`
prompts for a filename.

### Toolbar

The `toolBar` holds one permanent action, `actionAdd_Settings_to_Toolbar` ("Add current settings to
toolbar"). `RenderWindow::slotPopulateToolbar()` (render_window_slots.cpp) fills it dynamically with
one action per `.fract` file found in `gPar["toolbar_path"]` (default: `~/.mandelbulber/toolbar`),
each action showing a generated `cThumbnailWidget` preview (rendered with 1 CPU core, optionally
OpenCL). `preferences_dialog` can "Retrieve default toolbar presets" into that folder.

### Status bar

`cInterface` adds a permanent frame (`interface.cpp`, "Prepare progress and status line") containing
two stacked `MyProgressBar`s: `progressBar` (image render) and `progressBarAnimation` (animation,
hidden when idle). `RenderWindow::slotUpdateProgressAndStatus()` prints the current status text via
`statusbar->showMessage()` and drives the appropriate bar (types `progress_IMAGE`,
`progress_ANIMATION`, `progress_QUEUE` from `cProgressText`). A `cSystemTray`
(`qt/system_tray.cpp`) additionally offers render/stop/quit menu actions and desktop notifications
on completion (`fullyRendered` signal, `system_tray_notify` parameter).

## Main panels are docks, not bottom tabs

Earlier 2.x versions used a bottom tab sheet; in the current code the parameter UI lives entirely in
dock widgets (see [02-docks.md](02-docks.md)). The old outer tab layout survives only in comments:
`qt/fractal_object.h` says "cTabFractal - contains ui logic for the fractal and transform tabs,
tab_fractal.ui is the layout ui", but no `tab_fractal.ui` file exists — the class is now
`cFractalObject` (`qt/fractal_object.ui`). The custom tab widgets `MyTabWidget`
(`qt/my_tab_widget.*`, drag-to-swap tabs) and `MyTabWidgetWithCheckboxes`
(`qt/my_tab_widget_with_checkboxes.*`, per-tab enable checkboxes + context menu) are used inside
dialogs (`light_sources_manager.ui`, `primitives_manager.ui`), not in the main window.

## Rendering in the main window

- **Start**: `Edit ▸ Render Image` (Ctrl+R), the `RENDER` button in the Navigation dock
  (`signalRender` → `RenderWindow::slotStartRender`), or the system tray. `slotStartRender` first
  syncs the interface, saves an autosave copy into the *history* folder
  (`systemDirectories.GetHistoryFileName()` → `<data>/history/autosave_YYYYMMDD_HHMMSS.fract`),
  then calls `cInterface::StartRender()`. This creates a `cRenderJob` on a dedicated `QThread`
  ("RenderJob"), connected so that every update signal (`updateImage`,
  `sendRenderedTilesList`, `updateProgressAndStatus`, `updateStatistics`) refreshes the
  `RenderedImage` widget, status bar and Statistics dock as tiles finish — i.e. the window shows
  the image being built tile by tile.
- **Stop**: `Edit ▸ Stop rendering` (Ctrl+T) or `STOP` in the Navigation dock →
  `cInterface::StopRender()`, which sets `stopRequest`; if the render has run longer than 10 minutes
  a confirmation dialog appears. `Shift+Esc` triggers a *global* stop request
  (`cInterface::GlobalStopRequest`, handled in `RenderWindow::keyPressEvent`).
  Verified quirk (2.36-dev): neither `StartRender()` nor the UI clears `stopRequest` again - it is
  reset only by `OptimizeStepFactor()`, the ray/measure helpers and the animation paths. So a lone
  STOP leaves the flag stale and the *next* still-render is aborted almost immediately (jobs poll
  the same pointer); pressing an optimizer button in between "revives" normal rendering.
- There is **no double-click-to-full-render** gesture — a grep for double-click handlers shows them
  only in animation tables and the settings browser. The full-quality path is always the Render
  action.
- **Live preview mechanisms**:
  - *Auto-refresh*: the `checkBox_auto_refresh` in the Navigation dock plus `auto_refresh_period`
    (default 0.1 s). `cInterface::PeriodicRefresh()` hashes the current settings; when they changed
    (and no mouse drag is active) it calls `StartRender()` again — a continuous preview while you
    tweak parameters (`DisablePeriodicRefresh`/`ReEnablePeriodicRefresh` pause it around drags).
  - *Temporary scale*: `comboBox_temporary_scale` in the Navigation dock (1 … 1/64) sets
    `temporary_scale` (a `paramNoSave` parameter); `cRenderJob::GetTemporaryScaleFactor()` renders
    at divided resolution for fast navigation previews without touching `image_width/height`.
  - *OpenCL mode quick switch*: `comboBox_opencl_mode` (no OpenCL / fast / medium / full) lets the
    preview skip shading stages; wired in `cDockNavigation::slotChangedOpenCLMode`.
  - *Navigator window*: interactive low-resolution flying preview (see below).
  - For automatic step-factor optimization `cInterface::OptimizeStepFactor()` uses
    `SetQuickRenderParameters()` (256 px, no AO/DoF/reflections, CPU only) as throwaway probes.
    It pauses auto refresh via `DisablePeriodicRefresh()` and every exit path must call
    `ReEnablePeriodicRefresh()`: master (2.36-dev, tested live) leaked the pause on the
    engine-busy / stopped-mid-run / step-limit early returns, leaving the Auto-refresh checkbox
    off after the optimizer aborted (issue #568); PR #1164 moves the busy check before the pause
    and restores on the two early returns.
- **Image display zoom** (`comboBox_image_preview_scale`) only affects the on-screen preview
  (`cImage::CreatePreview(scale, …)` + `UpdatePreview`), never the saved file.
- On close (`RenderWindow::closeEvent` → `cInterface::QuitApplicationDialog`) the app asks for
  confirmation (suppressible with `quit_do_not_ask_again`), saves application settings to the INI
  file, deletes the autosave file and stores the detached-window geometry.

## Keyboard shortcuts system

Two independent layers:

1. **Menu (QAction) shortcuts** defined statically in `render_window.ui` (table above: Ctrl+O/S/R/T/N,
   Alt+H for the HotKeys dialog, F11 fullscreen — F11 is a `QShortcut` added in
   `cInterface::ShowUi` calling `RenderWindow::ToggleFullScreen()`). `Help ▸ HotKeys`
   (`slotMenuAboutHotKeys`) displays a generated HTML cheat-sheet covering these plus mouse
   gestures (left click = jump forward, wheel = fly forward/backward, drags = rotate/move).
2. **Navigation keys** are *parameters*, user-rebindable in Preferences (keyboard tab,
   `QKeySequenceEdit` widgets bound to `key_*` parameters). `src/shortcuts.cpp` defines
   `enumShortcuts { moveForward, moveBackward, moveUp/Down/Left/Right, rotateLeft/Right/Up/Down,
   rollLeft/Right, render, stop, addKeyframe, modifyKeyframe }` and
   `cShortcuts::getShortcut(settings, key, modifiers)` matches a pressed key against the
   `key_move_forward` … `key_modify_keyframe` parameter strings. Defaults (initparameters.cpp):
   R=render, T=stop, Q/Z forward/back, A/D left/right, W/S up/down, arrows=rotate, `,`/`.` roll,
   K=add keyframe, M=modify keyframe.

Event flow: `RenderedImage::keyPressEvent` emits `keyPress` → `RenderWindow::slotKeyPressOnImage`
appends to `currentKeyEvents` and starts a 100 ms repeating `buttonPressTimer` (long-press continuous
movement); `slotKeyHandle()` maps each held key via `cShortcuts` to `cManipulations::MoveCamera /
RotateCamera`, `gKeyframeAnimation->slotAddKeyframe/slotModifyKeyframe`, or start/stop render
(these four actions clear the key to forbid long-press). Mouse wheel events on the image are routed
through `slotMouseWheelRotatedWithKeyOnImage` (see mouse functions below).

## Mouse interaction

`comboBox_mouse_click_function` selects a `RenderedImage::enumClickMode` (`rendered_image_widget.hpp`):
No action, Move the camera, Set fog visibility, Set DOF focus, Get Julia constant (writes the
picked point to the selected objects-tree node's `node_NNNN_julia_c`, per-object since 2.35),
Place light #n,
Place primitive, Place object, Place random light center, Get coordinates, Wrap limits around object,
Flight speed control. `cInterface::ComboMouseClickUpdate()` builds the list dynamically (one entry
per defined light, primitive entry reflects the selected primitive type, etc.). All click/drag/wheel
handling funnels into `cManipulations` (`src/manipulations.cpp`), which honours the mode-tool buttons
(Multi/Rot/Roll/RotA/Move + Precise) and, for `clickMoveCamera`, converts wheel deltas into
left/right-button camera moves (precise mode divides the delta by 10). In `clickPlaceLight` mode the
wheel moves the light and Alt+wheel adjusts `aux_light_manual_placement_dist` in the Effects dock.

## Detached windows

- `cDetachedWindow` (`qt/detached_window.*`) is **not** a tab-undocking system: it is a minimal
  `QMainWindow` titled "Rendered image" with only `View ▸ Attach to main window / Toggle full
  screen`. `cInterface::DetachMainImageWidget()` moves the whole `widgetWithImage` (render view +
  control row) into it; the action `actionDetach_image_from_main_window` and `F11` use it. Geometry
  is remembered via `QSettings` key `detachedWindowGeometry`; `image_detached` parameter restores
  the state at startup (`cInterface::ShowUi`).
- The parameter panels are ordinary floatable/closable `QDockWidget`s; "undocking" means floating a
  dock (Qt default). Window layouts: "Save window layout as startup" writes `saveGeometry`/
  `saveState` into `QSettings` (keys `mainWindowGeometry`/`mainWindowState`);
  `slotMenuResetDocksPositions`/`slotMenuAnimationDocksPositions` restore built-in arrangements
  (the default tabifies material-editor, effects, image adjustments, rendering engine and objects
  together); custom layouts are saved as `*.geometry` files in
  `systemDirectories.GetCustomWindowStateFolder()` and listed under View ▸ Saved window layouts.

## Navigator window (fly preview)

`cNavigatorWindow` (`qt/navigator_window.*`, a `QDialog`) is opened from `pushButton_openNavigator`
(Navigation dock), the Objects dock "Navi" button and the Effects dock's Navi button. It holds a
*copy* of the current parameters (`SetInitialParameters`), its own `cImage` + `RenderedImage`, and
re-renders continuously: `slotPeriodicRefresh` (500 ms timer) compares a settings hash and calls
`StartRender()`, which down-scales the frame adaptively — `slotSmallPartRendered` tracks timing and
the window scales the image size so interaction stays fluid. The "Preview quality options" group
(size, quality, shadows, reflections, volumetrics, Monte Carlo, dark glow) maps to the
`navigator_*` application parameters. A left panel hosts a cloned widget (the objects dock or a
`cFractalObject`) for editing while flying. Buttons: **Use in main window** copies params into the
main session and starts a full render (`slotButtonUseParameters`), **Use … without camera** does the
same but restores camera/target/rotation, **Cancel** discards. It is not a minimap/frustum diagram.

## Player widget

`PlayerWidget` (`qt/player_widget.*`) is an image-sequence slideshow for playback of rendered
animations: play/pause + stop buttons, position slider, FPS double-spin-box (default from
`keyframe_frames_per_second`) and a `QFileSystemWatcher` on the frame folder. It is created lazily
(`gMainInterface->imageSequencePlayer`) by the flight-animation, keyframe-animation "Show
Animation" actions and the voxel export preview.

## Log widget (Info dock)

`MyLogWidget` (`qt/my_log_widget.*`, dock title "Info") is a read-only `QPlainTextEdit`. On first
message it backfills from the log file (`systemData.logfileName`, i.e. `~/.mandelbulber_log.txt`),
then `appendMessage()` renders each line through regex-parsed HTML highlighting — grey PID, orange
time, colour-coded severities (green Info/Debug, orange Warning, red Critical/Error, blue NetRender,
purple Gamepad). `RenderWindow`'s `AppendToLog` signal feeds it.

## File operations in detail

- Load/save settings use `cSettings` (condensed text `.fract` format; see
  [02-parameters-and-files/02-fract-file-format.md](../02-parameters-and-files/02-fract-file-format.md));
  file dialogs open in `default_settings_path`.
- "Load example…" and "Settings browser…" open `cSettingsBrowser` (`qt/settings_browser.*`,
  thumbnail grid) — the examples folder is `<sharedDir>/examples`; double-click loads a scene,
  which also triggers `SaveSettingsToRecent` (max 15 entries persisted in
  `~/.mandelbulber/files.recent`) and the per-scene description popup (`showDescriptionPopup`,
  suppressible via `description_popup_do_not_show_again`).
- "Save as default settings" / "Delete default settings" manage
  `systemDirectories.GetDefaultSettingsFile()` (`<data>/default.fract`), loaded on next start when
  no autosave recovery happens (`cInterface::LoadDefaultSettings`).
- "New" (`slotResetToDefault`, despite its label it resets the scene, not a new document): if a
  `default.fract` exists it just loads it; otherwise `ResetAllToDefault()` is replayed with the
  fresh-scene recipe of `main()` - rebuild nodes, `InitDefaultSceneLight()`, re-define material #1 -
  so the reset scene stays lit (issue #1424; details in
  [parameter system](../02-parameters-and-files/01-parameter-system.md)). App settings
  (`paramApp`) survive; no undo snapshot is stored before the reset.
- Export items: Voxel Layers (`cVoxelExportDialog`) and Mesh (`cMeshExportDialog`), detailed in
  [04-objects/05-export.md](../04-objects/05-export.md).
- Image saving: each `slotMenuSaveImageXXX` opens `cImageSaveDialog`
  (`qt/image_save_dialog.*`) pre-filled with `systemData.GetImageFileNameSuggestion()` and the last
  image folder; after saving, when `save_settings_with_image` is on (Preferences ▸ Image), the
  settings are written next to the picture.

## High-DPI / screen scaling

Mandelbulber has NO app-level DPI setting of its own: it follows Qt 6 automatic HiDPI scaling
(`AA_EnableHighDpiScaling` in `src/main.cpp` is a documented no-op since Qt 6.0). The effective
device pixel ratio comes from the environment: screen logical DPI / 96 on X11 (Qt clamps the
auto factor to >=1, so a low-DPI screen never downscales the UI) and the standard
`QT_SCALE_FACTOR` / `QT_SCREEN_SCALE_FACTORS` env vars (downscaling <1 IS supported there;
verified live with 0.5/0.75 on Xvfb, Qt 6.11). The UI font is a separate lever (`ui_font_size`,
see [05-preferences.md](05-preferences.md)).

The canvas layer consumes the ratio explicitly: `cImage` caches it as `dpiScale` at preview
allocation (`src/cimage.cpp`, `widget->devicePixelRatioF()`), stores previews in DEVICE pixels
(`width * scale * dpiScale`), and every consumer divides/multiplies accordingly —
`RenderedImage::paintEvent` draws the tile rect by `previewScale / dpiScale`, mouse handlers map
event coords by `image->GetDpiScale()` (`src/rendered_image_widget.cpp`), and the render-job
preview sizes and thumbnail widgets do the same round-trip. Consequence for automation and net
display math: AT-SPI reports LOGICAL coordinates while screenshots/xdotool are in DEVICE px —
when a scale factor != 1 is in play, multiply logical coords by the factor (see the UI-testing
handbook in `mandelbulber2/gpt/ui-testing.md` §13-§14).

## See also

- [02-docks.md](02-docks.md) — the dock panels attached to this window
- [03-dialogs.md](03-dialogs.md) — dialogs opened from menus (settings browser, randomizer, exports)
- [04-assets-help.md](04-assets-help.md) — icons, manual, tooltips
- [05-preferences.md](05-preferences.md) — Program Preferences dialog and startup environment
- [01-overview/02-code-architecture.md](../01-overview/02-code-architecture.md)
- [05-rendering/01-pipeline.md](../05-rendering/01-pipeline.md) — where render results come from
- [07-camera/02-navigation.md](../07-camera/02-navigation.md) — navigation model behind the mouse/key code
- [08-animation/02-flights.md](../08-animation/02-flights.md) — the flight mode used by the player widget
