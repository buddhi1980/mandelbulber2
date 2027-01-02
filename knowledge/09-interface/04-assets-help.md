# Data Assets, Help and Translations

Mandelbulber keeps nearly all of its content (formula panels, example scenes, materials,
textures, sounds, the manual, translations) as plain data files outside the executable. This page
maps the asset folders, explains how the application locates and loads them, and documents the
help system, tooltip conventions and the reusable `my_*` widget library that gives the UI its
per-parameter behaviour.

## Where the data lives

Two root locations are resolved at startup (`InitSystem`, `src/system.cpp` ~L80-L190):

- **`systemDirectories.sharedDir`** - read-only shipped data. Resolution order: Windows: current
  working directory; AppImage/mac bundle (`SHARED_DIR_IS_APP_DIR`): next to the binary;
  otherwise relative to the executable (`../share/mandelbulber2`, with fallback to
  `/usr/share/mandelbulber2`), or the compile-time `SHARED_DIR`/`SHARED_DOC_DIR` defines. The
  startup log prints "Program data files directory ..." (also used by the PR-testing workflow).
  On this development machine `/usr/share/mandelbulber2/*` are symlinks into the git tree
  (`formula`, `opencl`, `language`, `doc`, `data`, `examples`, ...), so repo edits are live.
  The symlinks resolve to the MAIN tree for every binary on the machine, including ones built
  from a git worktree - which is why PR testing must always stage a self-contained install
  (`make install INSTALL_ROOT=/tmp/pr-<N>-install`) instead of running the worktree build
  directly; otherwise the branch's C++ is paired with main-tree `.cl`/formula data and GPU
  renders can be corrupted by struct mismatches (observed while testing PR #1155).
- **User data** - `~/mandelbulber` (public: settings/images/materials/animation/gradients/history
  folders) and hidden `~/.mandelbulber` (queue, toolbar copies, httpCache, thumbnails, undo,
  autosave `.autosave.fract`, recent files, netrender, openclTemp/customFormulas/openclCache,
  custom window states) - see `src/system_directories.hpp`. On first run `PrepareProgramData`
  creates the folders and **copies** the shipped toolbar presets and example materials into the
  user directories (`RetrieveToolbarPresets`, `RetrieveExampleMaterials`, system.cpp ~L665-L704).

## Shipped asset folders (`deploy/share/mandelbulber2/`)

| Folder | Contents | How it is loaded |
| --- | --- | --- |
| `examples/` | ~793 `.fract` files in the root plus six author collections as subfolders (Jorge Abalo, Krzysztof Marczak, Graeme McLaren, Robert Pancoast, Sebastian Jennen, gannjondal; CC licences in folder names); `test_examples.lst` is the curated 100-scene list used by `Test::renderExamples` (`--test`) | "Load example" opens the thumbnail browser (`cSettingsBrowser`) seeded at `sharedDir/examples` (render_window_menu.cpp L429) |
| `formula/` (source-tree dir installed as `formula`) | `definition/` C++ formula classes (compiled in, `all_fractal_list`), `ui/*.ui` per-formula parameter panels, `opencl/*.cl` per-formula kernels, `img/*.png` preview icons, `mb3dFormulas`, `mb3dTemporaryFormulas` | panels are loaded **at runtime** from `sharedDir/formula/ui/<internalName>.ui` through `MyUiLoader` (`cAbstractFractal::getUiFilename`, formula/definition/abstract_fractal.cpp L92; used in `cFractalObject::slotChangedComboFractal`, `qt/fractal_object.cpp` L155+; primitive panels `primitive_<type>.ui` in the objects tree / primitives manager). Icons via `getIconName()` (L80) cached by `GetIconFromCache`. `.cl` files are compiled at runtime (no rebuild needed) |
| `materials/` | 19 material presets stored as ordinary `.fract` files (`gold.fract`, `water.fract`, ...) | copied into `~/mandelbulber/materials` on first run; loaded/saved by `cMaterialManagerView` |
| `textures/` | ~29 jpg/png texture files (backgrounds, colour palettes, patterns) | `GetTexturesFolder()`; the default colour palette is `textures/colour palette.jpg` (system.cpp L254); user textures live in `~/mandelbulber/textures` (`default_user_textures_path`) |
| `sounds/` | small `.ogg` pool (Musopen tracks) | used by the audio-track selector (`qt/audio_selector.*`) for animate-by-sound keyframes |
| `toolbar/` | 9 `.fract` presets (dodecahedron, mandelbulb_power_2, ...) | copied to hidden user toolbar folder; `RenderWindow::slotPopulateToolbar` turns each file in that folder into a toolbar action (load/save/remove via dynamic `QSignalMapper`s), size `toolbar_icon_size` |
| `data/` | `mandelbulber_1.21_defaults.fract` (baseline for legacy conversion, `src/old_settings.cpp` L72), `parameterNames.txt` (keyword list for the custom formula editor, `qt/custom_formula_editor.cpp` L309) | read by import/editor code paths |
| `scripts/` | `mbsettings.py` + examples - Python class to rewrite `.fract` files offline | external tooling, not loaded by the app |
| `icons/` | app icons (`mandelbulber.png`, 128px variant) | window/taskbar icons |
| `doc/` (installed from `deploy/doc`) | generated HTML manual `index.html` (+ `css/`, referenced `img/`), legacy `Mandelbulber_Manual.pdf`, NEWS | see Help section |

Git stores no file dates, so the build workflows run `tools/set_example_dates.py` before packaging: it
sets the modification time of every example to the date of the commit which added it (renames are
followed). In a shallow clone it only prints a warning.

## Downloading missing assets

- **`cResourceHttpProvider`** (`src/resource_http_provider.hpp/.cpp`) is the live mechanism: when
  a texture, sound/audio track or file-select path is actually a URL, it downloads it once into
  the hidden `httpCache` folder (filename = hash of the URL) and substitutes the local path
  (`cacheAndGetFilename`; callers: `src/texture.cpp` L78, `src/audio_track_collection.cpp` L207,
  `qt/file_select_widget.cpp` L151). The download loop listens on `QNetworkReply::errorOccurred`
  (Qt >= 5.15; the old Qt 5 `error()` signal does not exist in Qt 6 and printed a connect warning
  on every download - fixed in PR #1155). `FilePathHelperTextures()` passes `http(s)://` values
  through untouched, so a URL is never replaced by a same-named local file (also PR #1155). On
  Windows the build must ship a TLS plugin (`qschannelbackend.dll`, Schannel-based, added to the
  MSVC output and the installer in PR #1155), otherwise https downloads fail with "No functional
  TLS backend was found".
- **`cFileDownloader`** (`src/file_downloader.*`) can fetch a remote file *list* into a folder
  (it was used for the "load missing thumbnails from `cdn.mandelbulber.org`" button), but its
  only reference today is commented out in `qt/preferences_dialog.cpp` (~L289) - effectively
  disabled.

## Translations

- Catalogs: `mandelbulber2/language/<locale>.ts` + compiled `.qm`. UI languages: **en, pl, de,
  it, nl, es, fr, zh** (`systemData.supportedLanguages`, `src/system.cpp` ~L294-L301; the .pro
  `TRANSLATIONS` in `qmake/common.pri` lists en/de/pl/it/nl/es/fr). A second family
  `formula_<locale>.ts/.qm` translates the dynamically loaded formula panels (the `formula_work/`
  folder holds intermediate JSON for assisted passes).
- `supportedLanguages` is a **`QMap<QString,QString>`** (`src/system_data.hpp:92`), keyed by locale
  code (`de_DE` -> `Deutsch`). It used to be a `QHash`, which made the combo order differ between
  runs; the map type is what keeps the list stable (part of PR #1120, issues #768/#880).
- Loading: `UpdateLanguage()` (`src/system.cpp` ~L646, called from `src/main.cpp` before and after
  the main window) loads `sharedDir/language/<locale>.qm` and `formula_<locale>.qm` plus Qt's own
  `qt(_base)_<locale>` catalogs. Locale = system locale unless the app parameter `language`
  overrides it (`language` defaults to the string `unknown`, `src/initparameters.cpp:559`).
- Switching: Preferences dialog combo `comboboxLanguage` writes the `language` parameter; the
  tooltip explicitly says a **restart is required**.
- **The combo must never be left empty** (`qt/preferences_dialog.cpp:90-114`). If `language` is not
  one of the supported keys (the fresh `unknown` default), the dialog preselects the entry matching
  the system locale, falling back to a language-prefix match (`de_AT` -> `de_DE`) and finally to
  English. This is the fix for issues #768 ("German chosen, still English after restart") and #880
  (wrong default language): previously the code tried to find the raw locale name (`de_DE`) among
  the *display* names (`Deutsch`), never matched, and pressing OK stored an empty language, which
  then resolved to English - so the bug was on the save side, not in the catalogs, and it was
  famously hard to reproduce for the maintainers.
- Completeness is measurable, not guessed: `python3 gpt_tools/find_missing_tranlations.py --summary
  mandelbulber2/language/<locale>.ts` reports `type="unfinished"` and empty entries (plural-numerus
  aware). As of 2.36-dev the Dutch catalog is complete (0 missing over ~20k entries), and the 2.35
  release added zh_CN and fr_FR while refreshing de/es/it/nl/zh.
- Workflow (per `AGENTS.md` + `gpt_tools/`): refresh with
  `/usr/lib/qt6/bin/lupdate ../qmake/mandelbulber-opencl-no-installer.pro` (from the build dir),
  find gaps with `gpt_tools/find_missing_tranlations.py`, add entries to
  `gpt_tools/translations_map.py`, apply with `gpt_tools/apply_translations.py`, then verify with
  `lrelease`.

## Help system

- The HTML help in `deploy/doc/index.html` is **generated** from LaTeX sources of a separate repo
  (`/home/krzysztof/git/mandelbulber_doc`, `convert.py --publish`); only referenced images are
  copied. Section anchors come from `\label{...}` and appear as `<span id="...">` ids.
- Menu **Help → User Manual** triggers `RenderWindow::slotMenuAboutManual()`
  (`src/render_window_menu.cpp` L152): opens `index.html` via `QDesktopServices`, falls back to
  the PDF, and warns if neither exists. File resolution goes through `FilePathHelperDoc()`
  (`src/files.cpp` L571) which probes `docDir`, `shareDir/doc`,
  `share/doc/mandelbulber2` and `share/mandelbulber2/doc` layouts.
- **`cHelpButton`** (`qt/help_button.*`): the small "?" `QToolButton` placed next to group boxes
  in .ui files. It reads its dynamic `helpAnchor` property on click and opens
  `index.html#<anchor>` (`slotClicked` → `OpenManualSection`). `gpt_tools/apply_help_buttons.py`
  performs such .ui edits.
- Other Help entries: About Mandelbulber (credits), News (reads `NEWS` file from docDir), Hot
  Keys (HTML cheat-sheet dialog generated in `slotMenuAboutHotKeys`, listing Ctrl+O/S, Alt+O/S,
  Ctrl+I and the navigation keys), About third-party libs.
- All Help dialogs are plain `QMessageBox::about/aboutQt/warning` calls. `main()` sets
  `Qt::AA_DontUseNativeDialogs` globally: the KDE plasma-integration platform theme
  (<= 6.7.4, fixed upstream in 6.7.5) provides a native QMessageBox backend that Qt 6.11
  double-hides when the box is closed with the window-manager X button, crashing in
  `QDialogPrivate::setNativeDialogVisible` (use-after-free; KDE bug 523039, QTBUG-148568).
  Keeping message boxes in-process also matches the rest of the app, which already requests
  `DontUseNativeDialog` on its file and color dialogs.

## Tooltips conventions and `tooltips_images`

- Project rules (AGENTS.md "Adding / fixing tooltips"): tooltips only for **interactive** widgets;
  every statement verified against the actual parameter behaviour in code; English; tooling in
  `gpt_tools/` (`ui_tooltips.py`, `ui_dump.py`, `apply_tooltips_lib.py`, per-file
  `apply_tooltips_*.py` dictionaries). Some widgets assign tooltips at runtime only if empty
  (e.g. `cButton*::showEvent`), so a static .ui tooltip wins.
- **Images inside tooltips** are a real feature of this UI: the .ui files store rich-HTML
  tooltips referencing Qt resources from `qt/tooltips_images/` (144 files), compiled into
  `qt/icons.qrc` under the `/tooltips` prefix (102 entries), e.g.
  `:/tooltips/tooltips_images/move camera and target.png`, `image - DOF - focus close.jpg`,
  `material - roughness 0.jpg`, the yaw/pitch/roll diagram and the gamepad keymap. Qt renders
  these `<img>` tags in the hover tooltip, making comparison-style docs (on/off, 0.05 vs 1.0)
  part of the UI itself.

## The `my_*` widget library

Promoted Qt widgets in `qt/` implementing `CommonMyWidgetWrapper`
(`qt/common_my_widget_wrapper.h`, authored for "all common functionality needed for custom
widgets"): assignment of a parameter container + parameter name (via object-name conventions), a
unified right-click context menu with **Reset to default**, **Add to / Remove from flight
animation**, **Add to / Remove from keyframe animation**, **Edit script** (`qt/script_dialog.*`),
**Copy parameter name**, plus tooltip augmentation (parameter description popup
`description_popup_do_not_show_again`).

| Widget | Class | Notable behaviour |
| --- | --- | --- |
| `MyGroupBox` (`qt/my_group_box.*`) | checkable group box | toggle **enables/hides the whole feature group**: `slotToggled` shows/hides direct children; context menu adds Reset-all-to-default / Save-from-this-groupbox / Load-to-this-groupbox / Randomize; its checked state binds to a parameter (name prefix `groupCheck_`) |
| `MyDoubleSpinBox` / `MySpinBox` | numeric inputs | on focus they pop up `cFrameSliderPopup` (`qt/frame_slider_popup.*`): a floating slider (logarithmic options, precision levels `precisionSuperFine..Coarse`, fine/coarse buttons) - `spinboxd*` names get a dial instead of a slider; wheel edits value; context menu from the wrapper |
| `MyLineEdit` (`logedit_*`, `vect3_*`) | free text / logarithmic values | accepts expressions; `logslidervect3_*`/`logvect3_*` triples bind to vector sliders; on focus also pops up `cFrameSliderPopup` (any non-`text` object-name type) with **x2 / ÷2 / 0 / -1 / int / reset** buttons - each one changes the text and commits it like a real Enter press: `commitValue()` emits `returnPressed()` **and** `editingFinished()` (issue #1170 - `setText()` clears the `modified` flag, so without the explicit `editingFinished()` the new value would never reach the parameter-connected slots) |
| `MyComboBox`, `MyCheckBox` | combo/checkbox | same wrapper context menu and parameter binding |
| `cButtonSave/Load/Reset/RandomSettingsFromWidget` (`qt/buton_*.*`) | small per-group buttons | save/load/reset/randomize **only the parameters of the parent widget**; tooltip generated in `showEvent` from the parent object name |
| `cPushButtonAnimSound` (`qt/pushbutton_anim_sound.*`) | sound assignment button | opens the audio selector for `animsound_*` parameters; text becomes bold while animate-by-sound is enabled for that parameter |
| `cThumbnailWidget`, `cMyTableWidget*`, `MyTabWidgetWithCheckboxes`, `cDragDropTreeWidget` | infrastructure | previews, keyframe/flight tables, enable-per-tab, tree DnD |

The binding glue is `cAutomatedWidgets` (`src/automated_widgets.*`): `ConnectSignalsForSlidersInWindow`
walks a window's children and pairs widget names by prefix (`spinbox_`, `spinboxInt_`,
`spinboxd_`, `spinbox3_/4_`, `logedit_`, ...) with their sliders and parameter names - so simply
naming a widget `spinbox_<param>` auto-connects it; `SynchronizeInterfaceWindow`
(`src/synchronize_interface.*`) then reads/writes those parameters.

## Icon resources

`qt/icons.qrc` embeds `qt/icons/` (svg/png, plus per-primitive mini previews `.fract`+`.png`
pairs) under prefixes: `/system` (general/theme icons, e.g. `help-contents.svg`,
`video-x-generic.svg`), `/navigation` (dock buttons), `/primitives`, `/gradient`, `/fonts` and
`/tooltips`. The installer (`qmake/installer.pri`) copies formula/ui, textures, materials etc. to
`$$PREFIX/...`; win64 additionally stages `deploy\doc` for the Inno Setup installer.

## Thumbnail cache

Scene previews throughout the UI (file dialogs, toolbar presets, the browser, randomizer, keyframe
rows) are produced by `cThumbnailWidget` and cached on disk: `cSettings` computes an MD4 hash of
the condensed settings text (`src/settings.cpp` ~L535), and a rendered thumbnail is stored as
`<hash>.png` in the hidden thumbnails folder (`src/thumbnail.cpp` ~L78-L109). Widgets may disable
the cache (settings browser, randomizer), thumbnails can render on GPU or CPU depending on the
`thumbnails_with_opencl` preference (forced CPU when a custom formula is absent, see
`qt/thumbnail_widget.cpp` ~L180), and the Preferences dialog can batch-generate the cache for
examples. The browser's "DeleteAllThumbnails" only stops and destroys its embedded
`cThumbnailWidget` instances (`qt/settings_browser.cpp` L201-L222) - no cache files are deleted.

## See also

- [01-main-window.md](01-main-window.md), [02-docks.md](02-docks.md),
  [03-dialogs.md](03-dialogs.md), [05-preferences.md](05-preferences.md)
- [../02-parameters-and-files/01-parameter-system.md](../02-parameters-and-files/01-parameter-system.md)
- [../03-fractal-core/02-formula-library.md](../03-fractal-core/02-formula-library.md) and
  [../03-fractal-core/05-custom-formulas.md](../03-fractal-core/05-custom-formulas.md)
- [../04-objects/03-materials.md](../04-objects/03-materials.md),
  [../04-objects/04-textures.md](../04-objects/04-textures.md)
- [../08-animation/03-audio.md](../08-animation/03-audio.md)
