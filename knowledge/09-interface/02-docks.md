# Dock Panels

The main window (`qt/render_window.ui`) is mostly a frame for thirteen `QDockWidget` panels, each
embedding a custom widget class declared in `qt/dock_*.ui` / `qt/dock_*.cpp`. All docks are
floatable, movable and closable standard Qt docks; their visibility and layout are managed by the
View menu actions described in [01-main-window.md](01-main-window.md).

Parameter binding is uniform: `SynchronizeInterfaceWindow()` (`src/synchronize_interface.cpp`) walks
the widget tree and derives `(type, parameterName)` from the widget object name split at the first
underscore (`GetNameAndType()`), e.g. `logedit_detail_level` edits the `detail_level` parameter and
`vect3_camera_x` edits the x component of `camera`. So in the tables below "writes" means: the rest
of the widget name after the type prefix is the parameter key (see
[02-parameters-and-files/01-parameter-system.md](../02-parameters-and-files/01-parameter-system.md)).

## Dock inventory

| Dock title (render_window.ui) | Content class | Files |
| --- | --- | --- |
| Navigation | `cDockNavigation` | `qt/dock_navigation.*` |
| Effects | `cDockEffects` | `qt/dock_effects.*` |
| Objects | `cDockFractal` | `qt/dock_fractal.*` |
| Image adjustments | `cDockImageAdjustments` | `qt/dock_image_adjustments.*` |
| Rendering engine | `cDockRenderingEngine` | `qt/dock_rendering_engine.*` |
| Info | `MyLogWidget log_text` | `qt/my_log_widget.*` |
| Statistics | `cDockStatistics` | `qt/dock_statistics.*` |
| Animation | `cDockAnimation` | `qt/dock_animation.*` |
| Queue | `cDockQueue` | `qt/dock_queue.*` |
| Measurement | `cDockMeasurements` | `qt/dock_measurements.*` |
| Material editor | `cMaterialEditor` (built in code, inserted into `scrollArea_material`) | `qt/material_editor.*` |
| Materials | `cMaterialManagerView` | `qt/material_manager_view.*` |
| Gamepad | `cDockGamepad` | `qt/dock_gamepad.*` (removed entirely when built without `USE_GAMEPAD`, see `RenderWindow` ctor) |

## Objects dock (`cDockFractal`) — fractal selection & structure

Despite the class name, this is today the *scene structure* panel. `dock_fractal.ui` contains a
`tabWidget_fractal` with two pages: the object-tree page hosting **`cObjectsTreeWidget`**
(`qt/objects_tree_widget.*`) and a `tab_description` page with the free-text `description` field.
The old legacy fractal-tab code was removed ("Legacy UI code removed - now handled by
cObjectsTreeWidget", `cDockFractal::InitializeFractalUi`).

`cObjectsTreeWidget` shows the node tree (`cDragDropTreeWidget treeWidget_objects`, drag & drop)
plus buttons Add Fractal / Add Group / Add Primitive / Duplicate / Delete object / Refresh and a
"Display wire-frame previews" checkbox; a splitter gives room to `widget_editor_area`, where the
editor for the selected node is built dynamically (`buildFractalEditor`, `buildPrimitiveEditor` in
`qt/objects_tree_widget.cpp`):

- fractal nodes embed **`cFractalObject`** (`qt/fractal_object.ui`): formula combo
  (`cFormulaComboBox comboBox_formula`, editable/searchable, with a right-click menu to pin
  favourite formulas at the top of the list), `formula_iterations` ("Iterations"),
  `formula_start_iteration`, stop iteration, formula weight, reset-formula button, and the
  formula-specific parameter frame loaded per formula; for standalone fractals also
  `cGeneralObjectParameters` (material, transform, smooth DE combine) and
  `cFractalCalculationParameters` (max iterations, Julia mode, C constant — renamed with a
  `node_NNNN_` prefix to bind to that tree node; plus a "Get Julia constant by mouse pointer"
  button since 2.36 that switches the mouse function combo to `clickGetJuliaConstant` — the next
  click on the image writes the point to this node's `node_NNNN_julia_c` and enables its Julia
  mode, see [07-camera/02-navigation.md](../07-camera/02-navigation.md)).
- primitive nodes embed the matching `.ui` from `qt/primitives/` similarly renamed per object.

This implements the objects tree described in
[04-objects/01-object-tree.md](../04-objects/01-object-tree.md). The dock also has a "Navi" button
that opens the navigator window pre-loaded with a copy of itself.

## Navigation dock (`cDockNavigation`)

Camera controls plus the render commands:

- Buttons **UNDO / REDO** (`cInterface::Undo/Redo`), **RENDER / STOP** (`signalRender`/`signalStop`
  → `RenderWindow::slotStartRender` / `slotMenuStopRendering`), **Open new navigator**
  (`cNavigatorWindow`).
- **Temporary scale** combo → `temporary_scale` (downscales preview renders), **OpenCL mode** combo
  → `opencl_mode` (no OpenCL / fast / medium / full), **Auto-refresh** checkbox → `auto_refresh`
  (live preview engine, see [01-main-window.md](01-main-window.md)).
- Coordinates: `vect3_camera_xyz` → `camera`, `vect3_target_xyz` → `target`,
  `vect3_camera_rotation_xyz` → `camera_rotation`, `logedit_camera_distance_to_target` →
  `camera_distance_to_target`, `pushButton_reset_view` → `cInterface::ResetView`.
- Movement pad (`bu_move_forward/backward/left/right/up/down`) and rotation pad
  (`bu_rotate_*`, `bu_rotate_roll_*`) → `cManipulations::MoveCamera/RotateCamera` (then a render);
  `logedit_camera_movement_step` → `camera_movement_step`,
  `comboBox_camera_absolute_distance_mode` → `camera_absolute_distance_mode` (relative step scales
  by distance to surface), `comboBox_camera_movement_mode` → `camera_movement_mode`
  (fixedDistance / moveCamera / moveTarget from `src/camera_movement_modes.h`),
  `comboBox_camera_rotation_mode` → rotate around target vs camera,
  `comboBox_camera_straight_rotation` and `spinbox_camera_rotation_step`.
- Sweet spot angles `spinboxd_sweet_spot_horizontal/vertical_angle` →
  `sweet_spot_*` parameters (crosshair placement). Per-page Load/Save/Reset buttons
  (`cButton*SettingsFromWidget`) and a help button (`pushButton_help_navigation`).

Details of the navigation model: [07-camera/02-navigation.md](../07-camera/02-navigation.md).

## Effects dock (`cDockEffects`)

Shading/rendering effects organized in a `tabWidget_effects` with five pages (each with its own
Load/Save/Reset/Randomize buttons and scroll area):

| Page | Groups / main controls |
| --- | --- |
| **Raytracing** (`tab_raytracing`) | `groupCheck_raytraced_reflections` → `raytraced_reflections` (+`reflections_max`, refraction/transparency quality, lightmap texture frame); `groupCheck_DOF_enabled` → `DOF_enabled` (focus `DOF_focus`, `DOF_radius`, `DOF_blur_opacity`, "Set focus distance by mouse" → click mode `clickDOFFocus`); `groupCheck_DOF_monte_carlo` → `DOF_monte_carlo` with `DOF_samples`, passes, denoiser (`MC_denoiser_enable/strength/preserve_geometry`), chromatic aberration (`DOF_MC_CA_*`), MC global illumination (`DOF_MC_global_illumination`, `MC_GI_radiance_limit`, `MC_global_illumination_volumetric`, soft shadows `MC_soft_shadows_enable`); `groupCheck_ambient_occlusion_enabled` → `ambient_occlusion*` (mode combo, quality, color, `SSAO_random_mode`); `groupCheck_env_mapping_enable` → env mapping (file `text_file_envmap`, rotation, blur). Status labels receive live feedback (average MC samples/noise, tiles done, masked pixels). |
| **Volumetric** (`tab_volumetric`) | `groupCheck_basic_fog_enabled` (visibility, color, shadows, `pushButton_set_fog_by_mouse` / Auto-fog), `groupCheck_glow_enabled` (colors, intensity, dark glow), `groupCheck_volumetric_fog_enabled` (density, colors by distance, `volumetric_light_DE_Factor`, shadows), `groupCheck_iteration_fog_enable` (iteration-based fog), `groupCheck_clouds_enable` (+ sharp edges / plane shape / distance mode sub-groups, noise iterations, seed, randomize button). Each fog kind has a primitive-shape combo. |
| **Background** (`tab_background`) | Colored background (`background_color_1..3`, optional 3-colour gradient, brightness/gamma) and `groupCheck_textured_background` (file `text_file_background`, map type, rotation, offsets/scales). |
| **Lights** (`tab_lights`) | Common light options (`all_lights_intensity/size/visibility`, rayleigh scattering), auxiliary-light placement (manual distance, place-behind, auto intensity — driven by the mouse "Place light" click mode), `groupCheck_random_lights_group` (number, radius, distribution shape combo - cube/sphere/cylinder/torus with tube-radius field for the torus, PR #1148 - seed, colors, penetrating, soft shadow cone) and `groupCheck_fake_lights_enabled` → "Orbit trap lights" (`fake_lights_*`, three colours with per-iteration thresholds). **Since 2.36 the per-light editor list (`cLightSourcesManager`) is gone** — individual lights are now `light` nodes in the objects tree (see `04-objects/01-object-tree.md` and [06-visual-effects/02-lights.md](../06-visual-effects/02-lights.md)); this dock keeps only the global/random/fake controls. |
| **Post-effects** (`tab_postEffects`) | `groupCheck_hdr_blur_enabled` → `hdr_blur_*` and `groupCheck_post_chromatic_aberration_enabled` → `post_chromatic_aberration_*`, plus "Update image" (`signalRefreshPostEffects`). More post-processing lives in [06-visual-effects/06-postprocessing.md](../06-visual-effects/06-postprocessing.md). |

Note: colors/DE coloring, bump/normal mapping, texture mapping and material shading are **not** here
— they belong to the per-material editor. The dock reacts to mouse-driven edits from
`cManipulations` via `slotSynchronizeInterfaceBasicFog/DOF/Lights/RandomLights`.

## Image adjustments dock (`cDockImageAdjustments`)

- **Image resolution**: width/height spinners (`image_width`, `image_height`), proportion combo,
  ×2/÷2 buttons, user-editable **resolution presets** (built-in: 720x480, 1280x720, 1920x1080,
  2560x1440, 4096x2160, 7680x4320; persisted in a separate container saved to
  `systemDirectories.GetResolutionPresetsFile()`), and "connect fractal detail level
  with image resolution" (`checkBox_connect_detail_level`).
  The option is saved in the settings as `connect_detail_level`; `connect_detail_level_2` of the second
  checkbox is only a copy. `cInterface::SynchronizeInterface()` sets its reference
  (`lockedDetailLevel`, `lockedImageResolution`) every time the settings are written to the UI.
- **Anti-aliasing**: `antialiasing_enabled`, samples `antialiasing_number_of_samples`, adaptive
  mode, separate sample count shown for OpenCL.
- **Image quality presets**: buttons Very low (no shadows/AO), Low (no AO), Normal, High (HQ AO,
  accurate raymarching) — one-click bundles of quality parameters.
- **Startup defaults**: `cInterface::StartupDefaultSettings()` (run from `ShowUi()` and after a
  scene reset) forces `DE_factor` 1.0, screen-space AO quality 4, `raytraced_reflections` true and
  `detail_level` 2.0 "for compatibility with older versions". It runs before the settings given on
  the command line are written to the UI, so a `--scene` file's own `detail_level` is overridden at
  startup (menu "Load settings" does not call it and keeps the file value).
- **Picture** (post-processing on the *rendered* image, no re-render):
  `spinbox_gamma/brightness/contrast/saturation` → `gamma`, `brightness`, `contrast`,
  `saturation`; `edit_black_point/white_point` → `black_point`, `white_point`; HDR checkbox → `hdr`; **Apply changes** triggers
  `cInterface::RefreshImageAdjustments()`.
- **Camera**: field of view `logedit_fov` → `fov`, perspective type
  (`comboBox_perspective_type` → `perspective_type`, `cInterface::ResetView` hooks), legacy v1.21
  coordinate-system checkbox.
- **Stereoscopic rendering** (`groupCheck_stereo_enabled` → `stereo_enabled`):
  `stereo_eye_distance`, swap eyes, infinite distance correction, "Calculate optimal distance
  between eyes" — see [07-camera/03-stereo.md](../07-camera/03-stereo.md).

## Animation dock (`cDockAnimation`)

A thin host (`qt/dock_animation.cpp` only wires sliders and per-format disable buttons) around two
pages of `tabWidgetFlightKeyframe`, whose real logic lives in `src/animation_flight.cpp`
(`cFlightAnimation`) and `src/animation_keyframes.cpp` (`cKeyframeAnimation`):

- *Flight animation* page: record/continue/delete flight path buttons, refresh table, image output
  folder (`text_anim_flight_dir`) + format combo, keyframe export, `tableWidget_flightAnimation`,
  render-flight button.
- *Keyframe animation* page: add/insert/modify/delete keyframe, parameter table
  (`tableWidget_keyframe_animation`, per-row sound selector `cPushButtonAnimSound`), frames per
  second & loop, image dir (`text_anim_keyframe_dir`) & format, render-animation button, validation
  group (constant camera-target distance, "Set in all"), display settings and
  `cAnimationValueChartWidget` value chart plus an actual-frame slider.
- Audio tracks (FFT waveform views) are part of the keyframe page; see
  [08-animation/03-audio.md](../08-animation/03-audio.md),
  [08-animation/01-keyframes.md](../08-animation/01-keyframes.md) and
  [08-animation/02-flights.md](../08-animation/02-flights.md).

## Statistics dock (`cDockStatistics`)

Read-only render diagnostics updated through
`slotUpdateStatistics(cStatistics)` (connected from `cRenderJob` in `cInterface::StartRender`):

- Table rows: total number of iterations, iterations per pixel, iterations per second, distance
  estimation algorithm, percentage of wrong DE estimations, distance of camera to the surface
  (`UpdateDistanceToFractal` recomputes it when a render starts). The wrong-DE percentage is also
  echoed into a label in the Rendering-engine dock.
- Two live histograms (`MyHistogramLabel`): fractal iteration-count histogram and ray-marching
  step-count histogram (percentile-clipped axes, min/mode/max/avg overlay).

## Measurement dock (`cDockMeasurements`)

Distance/coordinate tool ("Measurement"). `pushButton_meas_get_point` switches the main image
mouse function to `clickGetPoint`; each click on the image ray-casts the surface and the dock shows
last picked point (`vect3_meas_point_*` → `meas_point`), distance from previous point
(`edit_meas_distance_from_last` → `meas_distance_from_last`), distance from camera
(`edit_meas_distance_from_camera` → `meas_distance_from_camera`) and the midpoint of the last two
picks (`vect3_meas_midpoint_*` → `meas_midpoint`). All are `paramNoSave` bookkeeping parameters
written by `cManipulations` and pushed into the dock via `slotSynchronizeInterface`
(`signalWriteInterfaceMeasuremets`). The dock also auto-shows when a measurement mode is chosen.

## Queue dock (`cDockQueue`)

Frontend of `cQueue` (`src/queue.cpp`): a table (`tableWidget_queue_list`, columns Name / Preview /
Type / Action) of `.fract` files queued for batch rendering; the Action cell chooses the render
type (still / flight / keyframe). Buttons: Add current settings, Add from file, Add orphaned /
Remove orphaned (files in the queue folder not listed, and vice versa), Render queue, STOP, an
image-format combo (`comboBox_queue_image_format`) and a thumbnails toggle. The queue list is
persisted in `systemDirectories.GetQueueFractlistFile()` (`~/.mandelbulber/queue.fractlist`).
See [05-rendering/01-pipeline.md](../05-rendering/01-pipeline.md) and
[08-animation/04-automation.md](../08-animation/04-automation.md).

## Rendering engine dock (`cDockRenderingEngine`)

Despite its name it hosts *calculation quality* pages (`tabWidget`: shape & calculation,
`tabNebula`, `tabLimits`, `tabNetRender`) — OpenCL device selection itself lives in the Preferences
dialog; only the quick `opencl_mode` combo is in the Navigation dock.

- **Fractal shape/calculation**: bailout (`bailout`, per-formula default checkbox), distance
  estimation quality (`DE_factor`, `delta_DE_method`, `delta_DE_function`, LQ/MQ/HQ optimization
  presets, wrong-DE percentage label, raymarching step multiplier), detail level (`detail_level`,
  connected to image resolution option, constant detail threshold `DE_threshold` + "Calculate
  threshold"), shape control (`iteration_threshold_mode`, `interior_mode`), surface normal
  calculation (smoothness, non-DE shading mode) and "Advanced quality settings"
  (`rel/abs_min/max_marching_step`, `detail_size_min/max`, `deltaDE_relative_delta`,
  `max_raymarching_steps`).
- **Nebula** (`groupCheck_nebula_mode` → `nebula_mode`): samples per pixel, min iteration, inner/
  outer iterations, brightness (auto buttons), colour gradients per axis, grid domain.
- **Limits**: `view_distance_min/max`, bounding box (`limits_enabled`, `limit_min`/`limit_max`
  vectors, move/resize tool buttons per axis, "Bounding Box to limit"), calling
  `cInterface::BoundingBoxMove/SetBoundingBoxAsLimits`.
- **NetRender**: mode combo (`netrender_mode`: disabled/server/client), client remote address/port
  + connect/disconnect, server local port + start/stop, status labels and connected-clients table
  (driven by `cNetRender` signals). See
  [05-rendering/03-netrender.md](../05-rendering/03-netrender.md).

## Gamepad dock (`cDockGamepad`)

Only compiled with `USE_GAMEPAD`. Uses Qt Gamepad (`QGamepad`, device combo fed from
`QGamepadManager`, connect/disconnect tracking). While a *flight animation* renders, left stick
emits `RenderedImage::YawAndPitchChanged` (look), right stick `StrafeChanged`, triggers L2/R2
`SpeedSet` (forward/back), L1/R1 `RotationChanged` (roll), A/B `SpeedChanged` (±10%), Start `Pause`.
Six sliders visualize movement/angle velocities. There is no fractal parameter written; enable
toggle is `groupCheck_gamepad_enabled`. Cross-link:
[08-animation/02-flights.md](../08-animation/02-flights.md).

## Materials & Material editor docks

`dockWidget_Materials` hosts `cMaterialManagerView` (`qt/material_manager_view.*`) — the list of
material parameter sets with select/edit signals (`materialSelected(int)` → `RenderWindow::
slotMaterialSelected`, which rebinds `cMaterialEditor` and raises the editor dock).
`dockWidget_materialEditor` contains `scrollArea_material`; `cInterface::InitMaterialsUi()` creates
a `cMaterialEditor` (`qt/material_editor.*`) inside it. The editor is where per-material coloring
gradients, surface shading (specular, luminosity, roughness, reflectance, transparency), bump/normal
mapping and texture mapping parameters live — see
[04-objects/03-materials.md](../04-objects/03-materials.md) and
[06-visual-effects/01-coloring.md](../06-visual-effects/01-coloring.md).

## Info dock

`MyLogWidget log_text` (dock title "Info") — color-highlighted tail of the program log; described in
[01-main-window.md](01-main-window.md).

## See also

- [01-main-window.md](01-main-window.md) — window frame, layouts, detach/fullscreen
- [03-dialogs.md](03-dialogs.md) — dialogs launched from dock buttons
- [02-parameters-and-files/01-parameter-system.md](../02-parameters-and-files/01-parameter-system.md) —
  the widget-name→parameter synchronization mechanism
- [03-fractal-core/01-distance-estimator.md](../03-fractal-core/01-distance-estimator.md)
- [05-rendering/02-calculation-modes.md](../05-rendering/02-calculation-modes.md)
