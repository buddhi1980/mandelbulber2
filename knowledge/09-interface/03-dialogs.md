# Dialogs and Tools

Beyond the docks, Mandelbulber carries a set of `QDialog`/tool classes in `qt/` (and a couple in
`src/`) for browsing, cleaning, randomizing, saving and exporting scenes. This page documents
each one: purpose, main options and backing classes. File naming convention: `qt/<name>.ui` +
`qt/<name>.cpp/.h`, compiled UI header `ui_<name>.h`.

## Settings browser — `qt/settings_browser.*` (`cSettingsBrowser`)

Titled "Thumbnail browser"; opened by **File → Load example...** (starts in
`sharedDir/examples`) and by the settings-browser menu action (`RenderWindow::slotMenuSettingsBrowser`,
`src/render_window_menu.cpp` ~L542). Modal dialog listing all `*.fract` files and subfolders of
the current folder (`CreateListOfSettings` lists dirs first, then files).

Table columns: **Preview** (an embedded `cThumbnailWidget` that renders the scene live),
**Filename**, **Last modified**, **Formulas**, **Effects**. Columns "Formulas"/"Effects" are
derived by scanning the raw file text: formulas are extracted from `node_XXXX_definition`
(internal names mapped to display names via `newFractalList`) or legacy `formula_N` enums; the
Effects cell lists flags like SSAO, DoF, clouds, `sss`, `perlin`, `flight`, `keyframes`,
`animBySound`.

- Filter: a text field + type combo (`enumFilterType`: `byName`, `byFractal`, `byEffect`); the
  match runs inside `AddRow()` - non-matching rows are removed while the table is lazily filled
  by a timer (`slotTimer`), one row per tick.
- OpenCL quality combo (`settings_browser_use_opencl` app parameter; modes off / only MC / only
  MC high-quality / all / all HQ): decides whether thumbnails use GPU, and HQ modes render at 2×
  preview size with scaled detail.
- Double-click loads the selected file (`getSelectedFileName`); folders navigate into them; the
  parent-folder button goes up; thumbnails are deleted on close (they are cache files keyed by
  the settings hash, see [04-assets-help.md](04-assets-help.md)).

## Changed parameters — `qt/changed_parameters_dialog.*` (`cChangedParametersDialog`)

Edit → *Changed parameters…* lists all parameters of the scene which differ from their default, with
the current and the default value. It is not modal and reads the settings again when its window gets
active. A value can be changed by double-click, reset, copied or added to an animation (context
menu). Changes go into the program's common undo buffer (like any other scene change - so in a fresh
session the very first change has no stored state to return to). A value which doesn't fit to the
type of the parameter is refused
with a message. Parameters with a script are listed also with their default value (the script is the
tooltip); a reset removes the script, too. Definitions of objects, lights and materials,
`node_XXXX_lock_to_camera` (needs a conversion of the object's place), `formula_code` and the calculated `camera_rotation` / `camera_distance_to_target` are read-only.

## Settings cleaner — `qt/settings_cleaner.*` (`cSettingsCleaner`)

Invoked via **Edit → Clean up settings** → `cInterface::CleanSettings()` (asks for confirmation,
stores two undo records, then runs `runCleaner()`). Purpose: remove parameters from the scene
that have **no visible effect** (leftovers from experiments), making `.fract` files minimal.

Algorithm (verified in `qt/settings_cleaner.cpp`):

1. renders a reference preview twice with the same settings - the difference defines the render's
   own noise (`cImage::VisualCompare`) and is the accept/reject threshold (1.5× noise);
2. collects all `paramStandard` parameters whose value differs from default, minus a hardcoded
   exception list in the shared helper `isParameterExcluded()` (applied to the main container and
   to the fractal/node containers both - this is what protects per-slot `formula_maxiter`); it
   covers: image size, antialiasing, `N`, `detail_level`, DE-quality settings (`DE_factor`,
   `DE_thresh`, `constant_DE_threshold`), the whole advanced-quality group (`advanced_quality`,
   `*_marching_step`, `detail_size_*`, `deltade_relative_delta`, `max_raymarching_steps`), MC
   denoiser (`MC_denoiser_*`), `saturation`, DoF (`DOF_enabled`, `DOF_samples/_min_samples/_max_noise/
   _monte_carlo/_radius/_focus`), `background_3_colors_enable`, camera derived values, flight /
   keyframe / voxel prefixes, `mat*_is_defined`, texture animations, ...;
3. for each candidate: set it back to default, re-render the small preview, and additionally
   check the camera-to-surface distance (`GetDistanceForPoint` must not move >10%) - if the image
   or the distance changed, the value is restored, otherwise the parameter stays defaulted and is
   listed in the dialog's `listWidget` as `container_parameterName: old -> default`;
   since #1157 this runs in **repeated passes** (at most 4): the parameters kept in one pass are
   re-tested in the next, so resetting an enable flag in an earlier pass lets a now-irrelevant
   sub-parameter be defaulted in a later pass, and one run reaches the final result. The progress
   bar shows "Pass N"; Stop ends the loop;
4. OK copies the cleaned containers into the global ones; double-clicking a list entry puts that
   single parameter back.

So it "removes unused/duplicate" settings by *reverting to defaults*, not by deleting rows from
the file text. The randomizer dialog has a lighter variant of this idea scoped to its changed
parameters only (`slotCleanUp`).

## Randomizer — `qt/randomizer_dialog.*` (`cRandomizerDialog`)

Opens from every group-box dice button (`cInterface::RandomizeLocalSettings(widget)` -
`cRandomizerDialog::AssignSourceWidget` limits randomization to the parameters belonging to that
widget, enumerated via `CommonMyWidgetWrapper::getFullParameterName`), from **Create → Randomize
everything** (whole main window), and from the keyframe animation dock (keyframe mode adds chosen
versions as keyframes, `animation_keyframes.cpp` ~L2194).

UI: current image + 12 `cThumbnailWidget` versions (`numberOfVersions`), each with a "keep"
checkbox and a save-to-file tool button; strength buttons **Slight / Medium / Heavy**; options
**"don't randomize booleans"** (`randomizer_only_floats`) and a hidden-but-live
"don't randomize camera" (`randomizer_dont_randomize_camera`; skipped for camera/target
parameters); buttons Use / Reset / Clean up / Add to keyframes / Stop.

`RandomizeParameters()` (L641+): picks N random parameters from `cTreeStringList`
(`N = 1` slight / `size/100+2` medium / `size/10+3` heavy) with scale 0.1/0.5/1.0, but only
*reachable* ones - widget tree enablement is checked up the parent chain (disabled groups are
skipped; if a *group* itself is picked it is enabled and one child is randomized instead).
`RandomizeOneParameter` draws within the parameter's min/max/step from `cOneParameter` defaults.
Quality knobs: `randomizer_preview_size` / `randomizer_preview_quality` app parameters.

Dialog sizing (PR #1168, merged): the grid of 13 fixed-size `cThumbnailWidget` previews sets
the dialog's ~1032x963 minimum, which overflows small laptop screens. `cRandomizerDialog::FitPreviewsToScreen()`
runs once before the previews are created and shrinks the preview size (4:3 kept, >= 32 px tall) until
the dialog's minimum fits the available screen area minus the title bar; on large screens nothing changes.
An earlier fix (#1123) was reverted (#1165) because it only capped the window - previews grew back after
move/resize.

After each preview renders (`slotPreviewRendered`), the version is compared with the original,
with the "empty sky" reference and with the other versions, using `cImage::VisualCompare` against
the measured reference noise; if too similar (or the camera ended inside geometry -
`signalZeroDistance`) it is re-randomized up to 10 (or 100) times. The preview tooltip lists all
changed parameters (`CreateTooltipText`), which is how the clean-up step knows what to test.

**Stop** (`StopAll`): previews wait for their turn (`cThumbnailWidget::slotRender` tries again later when
the GPU or the CPU is busy), so stopping the running jobs is not enough. `cThumbnailWidget::CancelRender()`
also drops a rendering that didn't start yet, and the dialog puts back the parameters which belong to
the image that is still shown (`RestorePreviousVersion`, for the large preview
`RestorePreviousActualVersion`). The reference images and the clean-up render in
`RenderAndWait`, which ends on a stop, because a stopped preview never becomes `IsRendered()`. The
widget repeats the stop request until its render job ends, because a starting job clears it. The
request belongs to the id of the job, so it never stops a later one. `AssignParameters()` returns
false for unchanged parameters: they are not rendered, so they don't count as a running job.

## Image save dialog — `qt/image_save_dialog.*` (`cImageSaveDialog`)

A `QFileDialog` subclass: the native file selector plus an embedded panel
(`image_save_dialog.ui`, loaded into the dialog's layout) for save options. Used by
**File → Save image as...** entries for PNG / JPG / EXR / TIFF / JXL / HDR
(`RenderWindow::slotMenuSaveImage`, `src/render_window_menu.cpp` L694+; the two 16-bit PNG menu
entries use a plain dialog instead). Format list = `ImageFileSave::enumImageFileType`
(PNG=0, JPG=1, EXR=2, TIFF=3, JXL=4, HDR=5, `src/file_image.hpp`); animation/queue formats reuse
the same enum (`queue_image_format`, `*_animation_image_type`).

Options in the panel (each widget is an automated widget bound to a parameter):

| Group | Widgets |
| --- | --- |
| Optional channels | enable checkboxes + quality combos + filename postfixes for: color, alpha, zbuffer, normal, normalWorld, specular, diffuse, world, shadow, GI, not-denoised, without-DOF, AO (`ImageFileSave::ImageChannelNames()`); "save channels in separate folders"; quality = 8/16/32 bit (`enumImageChannelQualityType`) |
| Z-buffer | invert, logarithmic, constant-range with min/max depth |
| Extra | append alpha PNG/JXL, linear color space, alpha enabled |
| JPEG | quality (`jpeg_quality`) |
| PNG | compression level (`png_compression_level`) |
| JPEG XL | lossless, effort, distance, HDR mode, SDR white nits (`jxl_*`) |
| Stereo | "stereoscopic in separate files" (`stereoscopic_in_separate_files`, splits left/right images, `src/files.cpp` ~L279) |
| Settings | "save settings with image" (`save_settings_with_image`) |

There is **no size override in this dialog** - resolution comes from the scene
(`image_width`/`image_height`, proportion) or CLI `--res`. Note about embedded settings: the
checkbox saves the full settings as a **separate `<name>.fract`** next to the image
(`slotMenuSaveImage`, render_window_menu.cpp L715-L724); only *camera/stereo metadata*
(`cParameterContainer::getImageMeta()`: camera, target, top, rotation, fov, perspective type,
stereo settings) is embedded inside files - as text keys for JPG (Qt `QImage::setText`),
EXR header attributes, HDR comments and a JXL XML box (`src/file_image.cpp` L971-L1000,
L2015, L2411+). PNG is written with libpng **without** tEXt chunks, so `.png` alone never carries
settings back - loading a PNG as a settings file is not supported (load filters accept only
`*.txt *.fract`; thumbnails are separate hash-named PNG files). See
[04-assets-help.md](04-assets-help.md).

## Mesh export — `qt/mesh_export_dialog.*` (`cMeshExportDialog`)

Menu **Model export → Mesh (.ply)** (`actionExportMesh`). Converts the fractal volume to a
triangle mesh with marching cubes (`src/mesh_export.cpp` + `src/marchingcubes.cpp`), always PLY
(`MeshFileSave` enum only has `MESH_FILE_TYPE_PLY`). Options: output filename (extension forced to
`.ply`), "Append to mesh:" color checkbox (`mesh_color`), file mode binary/ascii
(`mesh_file_mode`), voxel resolution `voxel_samples_x/y/z` (shared with voxel export),
`voxel_max_iter`, and custom bounding box limits (`vect3_voxel_limit_*`, default from scene
`limit_min/max`). Start/stop buttons run the export in a worker thread with a progress bar.
Cross-link: [../04-objects/05-export.md](../04-objects/05-export.md).

## Voxel export — `qt/voxel_export_dialog.*` (`cVoxelExportDialog`)

Menu **Model export → Voxel slices** (`actionExportVoxelLayers`). Writes horizontal slices of the
distance field into `voxel_image_path` (default `slices/` folder) as `layer_NNNNN.png` files -
black/white or greyscale-by-iterations (`voxel_greyscale_iterations`,
`cVoxelExport::StoreLayer`, `src/voxel_export.cpp` L299+). Same samples/limits/maxiter
parameters as the mesh dialog (x/y/z), progress bar, start/stop; "show layers" opens the image
sequence in the built-in `PlayerWidget` (`qt/player_widget.cpp` - folder-based frame player, no
video encoding). Also lists/counts layers when `voxel_show_information` is enabled.

## Gradient editing — `qt/gradient_edit_widget.*` (`cGradientEditWidget`)

There is **no separate gradients editor dialog any more** (only a stale generated
`qt/ui_gradients_editor.h` exists in the tree, untracked by git; the real class is
`cGradientEditWidget` embedded in docks, the material editor and `qt/dock_rendering_engine.ui`).
The widget paints a horizontal `cColorGradient` bar with draggable color-stop buttons, context
menu (add/remove color, clear, load/save gradient to file, clipboard, "change number of colors"
via `cGradient::ChangeNumberOfColorsDialog`, hue shift dialog), and toolbar buttons: random
colors, random colors+positions, brightness ±, saturation ±, invert (icons
`qt/icons/gradient-*.svg`). Load/save paths use the gradient folder
(`systemDirectories.GetGradientsFolder()`). The gradient text is stored in the standard
`gradient_color_N` style parameters (see
[../06-visual-effects/01-coloring.md](../06-visual-effects/01-coloring.md)).

## Light sources — managed as objects-tree nodes (since 2.36)

The former `cLightSourcesManager` widget (`qt/light_sources_manager.*`) is **removed**. Each light
source is now a `light` node in the objects tree (`cObjectsTreeWidget`, see
[../04-objects/01-object-tree.md](../04-objects/01-object-tree.md)); the Effects dock keeps only the
global / random-lights / fake-lights controls. Selecting a light node shows a `cLightEditor`
(`SetPlacementMode(true)` - node owns the placement unless the restored camera-relative or
absolute-target-point switches are set) below the tree; the "Place light #N" click mode and the wireframe overlay
(`show_wireframe_lights`, now driven by the tree's combined wire-frame checkbox, which is restored
on startup in `cObjectsTreeWidget::AssignSpecialWidgets`) still work. Lights are drawn only by the
dedicated overlay (`DisplayAllLights`); the generic primitive/origin-cross pass skips light nodes.
Random lights configuration remains in `cDockEffects`. Cross-link:
[../06-visual-effects/02-lights.md](../06-visual-effects/02-lights.md).

## Material manager and editor — `qt/material_manager_view.*`, `qt/material_editor.*`

`cMaterialManagerView` is a model/view wrapper over `cMaterialItemModel` (`qt/material_item_model.*`):
a table of the object's material slots with buttons New / Delete / Edit / No material and
Load / Save. Materials are exchanged as ordinary `.fract` files containing a
`materialToSave` container (`slotLoadMaterial`/`slotSaveMaterial`, `InitMaterialParams(1, ...)`
renumbering to `mat1_*`); the shipped library `deploy/share/mandelbulber2/materials/*.fract` is
copied to the user folder on first run. It is embedded in the material selector popup and opened
per node from the objects tree (`openMaterialManagerForNode`, `qt/objects_tree_widget.cpp` L1014).
`cMaterialEditor` is the per-material editing panel (all material parameters + gradient widgets).
Cross-link: [../04-objects/03-materials.md](../04-objects/03-materials.md).

## Primitives manager — `qt/primitives_manager.*` (`cPrimitivesManager`)

Tab-per-primitive manager (legacy `primitive_*` parameter scheme) with add buttons for every
primitive type (box, circle, cone, cylinder, ellipsoid, plane, prism, rectangle, sphere, torus,
water), Duplicate / Delete / Disable all / Enable all / Only selected / Align rotation / Place /
wireframe-visibility. Like lights, "Place" arms the click function combo. The objects-tree
equivalent is `clickPlaceObject`. Cross-link:
[../04-objects/02-primitives.md](../04-objects/02-primitives.md).

## Objects tree widget — `qt/objects_tree_widget.*` (`cObjectsTreeWidget`)

The "Objects" dock content: a `cDragDropTreeWidget` mirroring the objects-tree parameters
(`node_XXXX_definition` etc.), with Add group / Add fractal / Add primitive, Delete, Duplicate,
Refresh, a per-node enable checkbox, drag-and-drop parenting and reordering. Selecting a node
builds an editor panel on the fly: generic parameters plus the formula (or group) specific UI,
loaded at runtime through `MyUiLoader` from `sharedDir/formula/ui/*.ui`
(`buildPrimitiveEditor`, L1830) with widget names rewritten to bind to `node_XXXX_*` keys;
material manager is attached per leaf node. High-level details:
[../04-objects/01-object-tree.md](../04-objects/01-object-tree.md).

## Custom formula editor — `qt/custom_formula_editor.*` (`cCustomFormulaEditor`)

Editor tab shown when the formula = "custom" (created by `cFractalObject`,
`qt/fractal_object.cpp` L169). Contains: `cMyTextEdit` code editor with syntax highlighter
(`qt/highlighter.*`), New / Load built-in example / Load from file / Save to file / Auto format /
Check syntax / Insert parameter buttons, an errors list (click jumps to line), line/column label,
and a dynamically built parameter panel (`BuildUI` from `sParameterDescripton` list in the code's
declaration block). Auto-format uses the bundled clang-format config; syntax check reports parser
errors of the custom-formula engine. The code editor is sized by `slotTextChanged`/`resizeEvent`
via `AdjustEditorHeight` (since PR #1212): its height follows the document (minimum 10 lines)
up to 3/4 of the containing scroll-area viewport, with a 400 px floor; longer code scrolls
inside the editor. The cap re-applies on window/viewport resizes through an event filter on the
viewport (the editor itself does not resize when it is longer than the visible area). Previously
the editor only grew (minimum 3/4 of a parent that grew together with it - issue #1181). Details:
[../03-fractal-core/05-custom-formulas.md](../03-fractal-core/05-custom-formulas.md).

## Preferences

`qt/preferences_dialog.*` is documented separately in
[05-preferences.md](05-preferences.md) (UI skin, language, thumbnail cache, etc.).

## Image comparison (regression tool)

`src/image_comparison.*` is **not a GUI dialog**: it implements statistical measures
(`sImageMeasures`: mean abs diff, PSNR, SSIM, Sobel edge F1, shape IoU; `sImageValidity`:
luminance stddev, coverage, edge density) used by `src/regression_test.cpp` to prove that two
builds render a scene identically within noise margins (`regressionThresholds` in
`src/image_comparison.hpp`). Invocation is command line only:
`mandelbulber2 --regression-render <folder>` (renders each scene twice for the noise baseline),
`--regression-compare <before> <after> [--output ...]`, `--regression-list`, plus
`--regression-shard/once/scenes`; the Qt unit test (`--test`, `Test::regressionScenes`) validates
core scenes with it. See [../05-rendering/04-nondeterminism.md](../05-rendering/04-nondeterminism.md)
for the sources of render noise and why the comparison must be statistical.

## Measurement tools

`qt/dock_measurements.*` (`cDockMeasurements`) works with the click modes "Get point coordinates"
and legacy coordinate params `meas_point`, `meas_midpoint`, `meas_distance_from_last`,
`meas_distance_from_camera`, `meas_aligned_rotation` (all `paramNoSave`); the "Measurements"
button in `cManipulations::SetByMouse` triggers the dock (`signalShowMeasuremetsDock`). Details:
[../09-interface/02-docks.md](../09-interface/02-docks.md).

## File import dialogs

- **Load settings** (`Ctrl+O`): `PreviewFileDialog` (`qt/preview_file_dialog.*`), a `QFileDialog`
  extended with a live thumbnail of the hovered `.fract` plus "add to toolbar preset" and "add to
  render queue" buttons; filter `Fractals (*.txt *.fract)`.
- **Load settings from clipboard** (`Alt+O`) / save to clipboard: `cSettings::LoadFromClipboard`.
- **Load example** (`Ctrl+Alt+O`): the thumbnail browser seeded in `sharedDir/examples`.
- **Import settings from old Mandelbulber (v1.21)** (`Ctrl+I`):
  `RenderWindow::slotImportOldSettings` → `oldSettings::cOldSettings`
  (`src/old_settings.cpp`), which parses the legacy text format (including the old
  `vp/zoom/persp/alpha/beta/gamma` camera model, see `ConvertToNewContainer` ~L1020+) and maps it
  onto current parameters.
- **Import from Mandelbulb3D**: action exists (`slotImportMandelbulb3dSettings`,
  `src/mandelbulb3d_settings.cpp`) but is currently commented out / hidden
  (`interface.cpp` L286).
- **No PNG settings import** and **no MP4/movie export**: searches for `mp4|ffmpeg|movie` find no
  encoding code; animations are saved as image sequences (formats listed above) and previewed
  with the built-in `PlayerWidget`.

## See also

- [01-main-window.md](01-main-window.md), [02-docks.md](02-docks.md),
  [05-preferences.md](05-preferences.md)
- [../02-parameters-and-files/02-fract-file-format.md](../02-parameters-and-files/02-fract-file-format.md)
- [../04-objects/05-export.md](../04-objects/05-export.md)
- [../07-camera/03-stereo.md](../07-camera/03-stereo.md)
