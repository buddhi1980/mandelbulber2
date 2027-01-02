# Keyframe animation of parameters

Keyframe animation stores a sparse set of **keyframes** (snapshots of chosen parameters at
discrete positions) and interpolates every rendered frame between them. It is the general-purpose
way to animate any registered parameter over time — camera moves, formula values, colors, light
positions, material properties, and so on.

The feature is implemented in three layers:

- **Data + interpolation** — [`cAnimationFrames`](../../mandelbulber2/src/animation_frames.hpp) (base)
  and [`cKeyframes`](../../mandelbulber2/src/keyframes.hpp) (subclass), plus
  [`cMorph`](../../mandelbulber2/src/morph.hpp) which does the math.
- **Editing + render driver** — [`cKeyframeAnimation`](../../mandelbulber2/src/animation_keyframes.hpp),
  a `QObject` that owns the UI table and drives the frame-by-frame render.
- **UI** — the keyframe tab of the animation dock ([`qt/dock_animation.*`](../../mandelbulber2/qt/dock_animation.cpp)),
  the keyframe table (`qt/my_table_widget_keyframes.*`) and the value chart
  (`qt/animation_value_chart_widget.*`).

The global instance is `gKeyframes` (`std::shared_ptr<cKeyframes>`), and the editor is
`gKeyframeAnimation`.

## Data model

`cAnimationFrames` keeps two parallel lists (declared in
[`animation_frames.hpp`](../../mandelbulber2/src/animation_frames.hpp)):

- `QList<sAnimationFrame> frames` — one entry per **keyframe** (a column in the table).
- `QList<sParameterDescription> listOfParameters` — one entry per **track** (a parameter that is
  being animated; a row group in the table).

A track is identified by the pair `(parameterName, containerName)` — there is **no numeric track
id**. `IndexOnList(parameterName, containerName)` finds it, and the composite key used everywhere
is `fullParameterName = containerName + "_" + parameterName`. The container is `main` for the
global parameter container or `fractal0`..`fractal9` for a formula/fractal container
(see `ContainerSelector` in
[`animation_frames.cpp`](../../mandelbulber2/src/animation_frames.cpp)).

```cpp
struct sAnimationFrame {
    cParameterContainer parameters; // snapshot of this keyframe's values
    QImage thumbnail;               // optional preview rendered for this key
    int numberOfSubFrames = 0;      // how many rendered frames until the next key
};
struct sParameterDescription {
    QString parameterName;
    QString containerName;
    parameterContainer::enumVarType varType;
    parameterContainer::enumMorphType morphType; // interpolation for this track
};
```

`numberOfSubFrames` on a keyframe defines the distance to the **next** keyframe (the "frames per
keyframe" row in the table). The last keyframe's subframes are treated as `1` for non-looped
animations in `UpdateFramesIndexesTable()`
([`keyframes.cpp`](../../mandelbulber2/src/keyframes.cpp)).

## Frame indexing

`cKeyframes` expands the keyframe list into a flat frame index table:

- `keyframesIndexesTable` — maps a global frame index → owning keyframe index.
- `framesIndexesTable` — maps a keyframe index → first global frame index.

Key helpers (`keyframes.cpp`):

| Function | Meaning |
| --- | --- |
| `GetTotalNumberOfFrames()` | total rendered frames (size of the expanded table) |
| `GetKeyframeIndex(frameIndex)` | keyframe that a global frame belongs to |
| `GetFrameIndexForKeyframe(k)` | first global frame of keyframe `k` |
| `GetSubIndex(frameIndex)` | position within the segment (`subIndex`) |
| `GetFramesPerKeyframe(k)` | `numberOfSubFrames` of key `k` |
| `SetLooped(bool)` | loop mode (`keyframe_animation_loop`) |

## Interpolation math (`enumMorphType` and `cMorph`)

The interpolation kind is stored per track as `parameterContainer::enumMorphType`, defined in
[`one_parameter.hpp`](../../mandelbulber2/src/one_parameter.hpp). (The task brief guessed an
`eKeyframeTrackType` enum — the real name is `enumMorphType`.) The values:

| Value | Behaviour in [`cMorph`](../../mandelbulber2/src/morph.cpp) |
| --- | --- |
| `morphNone` | hold the keyframe value (`None()`); also forced for `bool` values |
| `morphLinear` / `morphLinearAngle` | `LinearInterpolate` = `v1 + (v2-v1)*factor` |
| `morphCatMullRom` / `...Angle` | `CatmullRomInterpolate` (4-point centripetal cubic) |
| `morphAkima` / `...Angle` | GSL `gsl_interp_akima` spline |
| `morphCubic` / `...Angle` | GSL `gsl_interp_cspline` spline |
| `morphSteffen` / `...Angle` | GSL `gsl_interp_steffen` spline |

Notes taken from the code:

- The `...Angle` variants unwrap angles first via `NearestNeighbourAngle()` and wrap the result
  with `LimitAngle()`, so a rotation of 350°→10° goes the short way around instead of through 180°.
- `Interpolate()` switches on the morph type (see `morph.cpp`). The window is 4 points for
  Catmull-Rom and 6 points for the splines (`listSize = 6`). For splines the x-domain is built from
  the real `numberOfSubFrames` of the neighbouring keys, so uneven spacing is respected.
- Catmull-Rom has an automatic **logarithmic mode**: if the 4 samples are all the same sign and the
  relative deviation exceeds `0.1`, values are interpolated in log space (`log`/`exp`), which keeps
  exponentially-varying parameters (e.g. camera distance) smooth. Results are clamped to ±1e20 and
  values below 1e-20 snap to `0.0`.
- Colour gradients (`typeString` marked as a gradient) are interpolated component-wise
  (`cColorGradient`) rather than as plain text.
- If `extrapolateEnds` is on (from `keyframe_spline_ends_extrapolate`), `cMorph` builds linearly
  extrapolated "phantom" points so splines don't flatten to zero slope at the first/last key.
- Booleans and `typeNull` are never interpolated — they always use `morphNone` behaviour.
- Default morph types (from [`initparameters.cpp`](../../mandelbulber2/src/initparameters.cpp)):
  camera and target are `morphAkima`, `camera_rotation` is `morphAkimaAngle` (angle-aware).
- GSL Akima is NOT exact on flat runs adjacent to a data step: for a window like `1,1,1,1,0,-1`
  the "constant" segment between the two 1s bulges toward the drop (observed ~+15% on a 6-point
  window; `gsl_interp_akima` only zeroes the slope when consecutive deltas strictly change sign).
  For collision-critical camera paths this means the curve can wander up to ~0.1 units off a
  straight corridor segment near a turn. Verify the interpolated path itself, not the waypoint
  polyline: replicate `cMorph::Spline()` windowing (6 keys, x-domain from `numberOfSubFrames`,
  last key added with subFrames=1) against the same libgsl the binary links, or render sample
  frames — and feed the resulting points to `-D`/`--distance-points` (see
  [04-automation.md](04-automation.md)).

### Optical flow camera path

With `keyframe_optical_flow_camera` (checkbox "Steady camera path for zooms", off by default)
`cKeyframes::InterpolateCamera()` replaces the interpolated `camera`, `target` and `camera_top` by a
path on which the image changes with a steady speed, also when the distances to the target differ by
many orders of magnitude (issue #961). The morph types of these three tracks are not used then.

[`camera_path_interpolation.cpp`](../../mandelbulber2/src/camera_path_interpolation.cpp) treats
(2 * target, distance to the target) as a point of the hyperbolic half-space. Between two keyframes
the path is a geodesic; with more keyframes it is a Bezier curve made of geodesics, so the speed
doesn't jump at the keyframes. The rotation is interpolated with quaternions in the same way. The
speed at a keyframe is limited like in the monotone interpolation of Fritsch and Carlson, so a long
segment after a short one doesn't swing back or beyond the keyframes. Between keyframes where the
camera is exactly at the target, the normal interpolation is used.
Looped animations and different numbers of frames per keyframe are supported.

When the camera flies forward and the next target is much further away (a keyframe made by a click on
the view from close to the surface), the shortest path of the target goes back first. The Catmull-Rom
method of OptFlowCam goes back by nearly the same amount; this was calculated with its formulas
rewritten, the program of its authors was not run. `ChooseViewPoint()` therefore compares the path of
the target with the path of the point as far behind the camera, and takes the clearly shorter one for
this segment.

## Per-parameter enable, empty cells, and value ranges

`cOneParameter` ([`one_parameter.hpp`](../../mandelbulber2/src/one_parameter.hpp)) does **not**
have a single "animated" bit. Animation is expressed structurally:

- A parameter becomes a **track** when it is present in `listOfParameters` (added via
  `AddAnimatedParameter`). A keyframe cell that was never set is `IsEmpty()`
  (`cOneParameter::IsEmpty()` / `SetEmpty()`); `InterpolateSingleParameter` only feeds non-empty
  cells into the morph cache, so an unset key means "no constraint here — keep interpolating".
  This is how you animate a parameter across only some keys without touching the others.
- The four value slots `defaultVal` / `actualVal` / `minVal` / `maxVal` are selected through
  `enumValueSelection` (`valueDefault`/`valueActual`/`valueMin`/`valueMax`). `min`/`max` are the
  "changing value" bounds: they clamp results in `LimitValue()`, define the range the **randomizer**
  perturbs within, and bound the **audio-reactive** mapping.
- The audio-reactive enable flag lives in the parameter container, not in `cOneParameter`: the
  per-track parameter `animsound_enable_<fullParameterName>` (and its `_x`/`_y`/`_z`/`_w`/`_R`/`_G`/`_B`
  component variants). See `ApplyAudioAnimationOneComponent()` in
  [`animation_frames.cpp`](../../mandelbulber2/src/animation_frames.cpp) and the audio article.

## Editing in the UI

Parameters are added to the animation by **right-clicking any parameter widget** and choosing
"Add to keyframe animation" / "Remove from keyframe animation" — handled in
[`qt/common_my_widget_wrapper.cpp`](../../mandelbulber2/qt/common_my_widget_wrapper.cpp) via
`gKeyframeAnimation->AddAnimatedParameter(...)`. In practice **every registered `paramStandard`
parameter can be animated** (the main container and the fractal containers). The keyframe tab itself
exposes shortcuts (`key_add_keyframe` = `K`, `key_modify_keyframe` = `M`) and buttons in
`dock_animation.*`.

The table is `MyTableWidgetKeyframes`
([`qt/my_table_widget_keyframes.cpp`](../../mandelbulber2/qt/my_table_widget_keyframes.cpp)). Its
geometry (constants in [`animation_keyframes.hpp`](../../mandelbulber2/src/animation_keyframes.hpp)):

- `reservedColumns = 1` — the leftmost column (`animSoundColumn = 0`) holds a
  `cPushButtonAnimSound` per row (opens the audio selector for that track).
- `reservedRows = 3` header rows (from `animation_keyframes.cpp` / `NewKeyframe`):
  - row 0 — per-keyframe thumbnail (`table->setCellWidget(0, newColumn, thumbWidget)`);
  - `framesPerKeyframeRow = 1` — the editable "Frames/keyframe" row (writes `numberOfSubFrames`);
  - `cameraSpeedRow = 2` — read-only camera speed per key (`Qt::NoItemFlags`).
  Real parameter rows start at row 3 (`reservedRows`); scalar params take one row, while vector/RGB
  parameters occupy several rows (see `UpdateAnimationPathSingleParameter`, which maps
  `tableRow - parameterRows[...]` to a component index).

Context-menu operations on cells/columns (`my_table_widget_keyframes.cpp`):
**Render this keyframe**, **Interpolate next keyframes** (`InterpolateForward`), **Copy value to all
keyframes** (`CopyToAllKeyframes`), and **Multiply/Increase values** for a multi-cell selection
(`ModifyValueInCells`, `modifyModeMultiply`/`modifyModeIncrease`). **Delete rendered frames for
this/selected keyframe(s)** (`cKeyframeAnimation::DeleteRenderedFramesForKeyframes`) removes the
image files of every selected keyframe column from `anim_keyframe_dir`: each keyframe owns the
global frame range `[GetFrameIndexForKeyframe(k), GetFrameIndexForKeyframe(k+1)-1]` (its own frame
plus its sub-frames, excluding the next key's frame; the last keyframe has no range and is
skipped). Contiguous selections are merged into single ranges, one confirmation dialog lists all
ranges, and `cAnimationFrames::WipeFramesFromFolder(folder, start, end)` deletes `frame_*.png` and
the alpha/zbuffer/normal/specular variants per frame index (issue #882; multi-column support
reuses `GetSelectedKeyframes()`, the same selection rule as "Delete selected keyframes"). Keyframe lifecycle: `slotAddKeyframe`
(appends), `slotInsertKeyframe` / `InsertKeyframeInBetween`, `slotDeleteKeyframe` /
`DeleteKeyframes` (sorted high→low so indices stay valid), `DeleteFramesFrom` / `DeleteFramesTo`.
Adding a key captures the current settings into a new `sAnimationFrame` (`NewKeyframe` →
`AddFrame(..., params->Get<int>("frames_per_keyframe"))`).

### Value chart preview

`cAnimationValueChartWidget`
([`qt/animation_value_chart_widget.cpp`](../../mandelbulber2/qt/animation_value_chart_widget.cpp),
promoted widget `widgetValueChart`) plots the **interpolated** value of the selected parameter row
across all frames. The path is produced by `UpdateAnimationPathSingleParameter()`, which calls
`InterpolateSingleParameter` per frame. Keyframes are drawn as draggable circles; moving one emits
`signalUpdateKey` (handled by `slotUpdateKeyByChart`), right-click can `signalClearKey`
(`slotClearKeyframe`). Zoom in/out and a current-frame cursor come from the horizontal slider
(`horizontalSlider_actualFrame`). The chart is hidden unless a parameter row (`row > cameraSpeedRow`)
is selected.

## Evaluation and rendering per frame

`cKeyframeAnimation::RenderKeyframes()`
([`animation_keyframes.cpp`](../../mandelbulber2/src/animation_keyframes.cpp)) runs the main loop:

1. `keyframes->UpdateFramesIndexesTable()` builds the frame tables.
2. `InitFrameRanges()` reads `keyframe_first_to_render` / `keyframe_last_to_render`;
   `CheckWhichFramesAreAlreadyRendered()` marks existing files so a re-run **resumes** (skips done
   frames).
   - The end is the index of the last frame that is rendered (inclusive), e.g. 2 keyframes with
     100 subframes give frames 0..100, so `last 100` renders all of them. 0 (shown as "all") means
     the actual number of frames, so it follows added and removed keyframes. 9999999, the default
     of older versions, means the same. `cAnimationFrames::EndOfRange()` converts the value to the
     exclusive end used for rendering, which is never above the number of frames. Note: versions
     up to 2.35 treated the stored value as exclusive, so an end below the frame count now renders
     one extra frame compared to the old behavior.
   - Loading, refreshing and edits of the length never change an entered range. The field shows how
     many frames after the end are left out (`UpdateLimitsForFrameRange()`).
   - `cAnimationFrames::ShowEndOfRange()` also caps the spin box maximum to the index of the last
     frame (number of frames - 1), so an end beyond the animation cannot be typed in; the maximum
     grows together with added keyframes. A bigger value already loaded from a file is kept
     (and clamped at render).
3. For each global `frameIndex`:
   - `params->Set("frame_no", frameIndex)` (this feeds procedural per-frame effects — see the
     flights article);
   - `keyframes->GetInterpolatedFrameAndConsolidate(frameIndex, params, fractalParams)` evaluates and
     writes every animated parameter back into its real container. Internally this calls
     `GetInterpolatedFrame` → `InterpolateSingleParameter` → `cMorph::Interpolate` +
     `ApplyAudioAnimation`;
   - `cScripts::EvaluateAll()` is applied, the camera/target is recomputed for display, the frame is
     rendered by `cRenderJob`, and the image is saved (asynchronously in GUI mode, synchronously in
     headless mode).
   - In GUI mode `UpdateCameraAndTarget()` runs a full `cInterface::SynchronizeInterface(..., write)`
     every frame so the docks show the current camera values. This rebuilds the objects tree
     (`cObjectsTreeWidget::UpdateTree()`) per frame; since the 2.36 fix it also deletes the orphaned
     cell widgets left behind by `QTreeWidget::clear()` (see
     [object tree: tree rebuild and index widgets](../04-objects/01-object-tree.md)). Before that fix
     every frame leaked the material thumbnails/labels/checkboxes of the whole tree, the main-window
     widget count grew linearly and long UI animations became progressively slower (frames arriving
     in ~125 ms at the start took ~160 ms after 200 frames; RSS climbed by several MB per frame —
     ~2 GB after a few hundred frames). The per-frame sync is now flat (~8 ms) and memory-stable.

Frame names come from `GetKeyframeFilename(index, subIndex, netRenderCache)`:

```
<anim_keyframe_dir>frame_0000123.<ext>     // 7-digit zero-padded, or netrender cache dir
```

`cAnimationRenderTimes` (guarded by `anim_save_render_times`) times every frame and writes a
`render_times.csv` + a min/mean/max/total summary. Looping (`keyframe_animation_loop`) makes the
morph cache wrap around; `keyframe_constant_target_distance` keeps the camera→target distance fixed.

## Storage in the .fract file

Keyframes are serialised by `cSettings::CreateAnimationString()` into a dedicated
**`[keyframes]` section** as CSV (full/condensed formats only), and read back by
`cSettings::DecodeAnimationSection()`
([`settings.cpp`](../../mandelbulber2/src/settings.cpp)) — the section lines are buffered during
the `Decode()` line loop and decoded only **after** `Compatibility2()` has migrated the
containers (see [Compatibility and import](../02-parameters-and-files/03-compatibility-and-import.md)):

- A header row: `frame;framesPerKeyframe;<parameter columns...>`. Vector/RGB parameters are expanded
  to `_x;_y;_z` / `_R;_G;_B` columns; each column is prefixed by its container
  (`main_camera`, `fractal0_...`).
- One row per keyframe; the 2nd column is `numberOfSubFrames`. Empty cells (`;;`) mark unset values.
  A row is accepted only with exactly as many cells as the header has columns ("Wrong number of
  columns" otherwise); widths come from the header, never from the parameter's container type. A
  scalar column feeding a Vector3/Vector4 track broadcasts its value onto the components, while a
  scalar colour column (RGB track with no `_R/_G/_B` group) is left empty - no decoder path reads
  past the last cell of the row (verified by `Test::settingsFramesColumns`).
- A trailing row starting with `interpolation;` records the morph type name **per parameter
  group** (one entry per header group, i.e. one for a merged `_x;_y;_z` vector column set, not one
  per column; `parts.size()-1` must equal the group count or a ≥2.35 file fails with "Wrong number
  of interpolation columns"). Names: `morphNone`, `morphLinear`, `morphCatMullRom`, `morphAkima`,
  `morphCubic`, `morphSteffen`, plus `...Angle` variants.

Because the file is **section-based**, animation parameters must be edited within the `[keyframes]`
section (see the `.fract` article). When a file has a `[keyframes]` section but no animated
parameters, the loader adds `camera`, `target`, and `camera_top` by default.

### Import from pre-2.35 (legacy flat) files

Files older than 2.35 animated the FLAT parameter names (`main_formula_position_N`,
`main_julia_mode_N`, `main_primitive_box_1_position_*`, `main_N`, …) which no longer exist after the
objects-tree migration. The deferred decoder maps every header column group through the
migration journal onto its live destination — typically `main_node_NNNN_<param>` in the main
container or `fractal{N-1}_<param>` — converting cell values with the same converters the plain
parameter import uses (fov degrees, light rescales, palette offset/speed; `main_light1_alpha` +
`_beta` fan into one `main_light1_rotation` track; merged `primitive_*_scale_x/y/z` groups collapse
onto the scalar node `scale` via their .x). Fan-out columns (`main_N` in non-boolean files) register
several tracks from one keyframe column, concrete columns winning over the fan-out. Columns with no
successor (`main_boolean_operator_N`, `main_formula_N`, `*_calculation_order/_object_id`, the
≤2.06 DE-function tracks) are dropped with a summary warning and the file still loads; a track whose
old name is unknown is rejected per-column, never aborting the file. Audio-modulation keys
(`animsound_*_<container>_<param>`) are rewritten with the same rename map. After re-saving, the
file carries only new-format column names (round-trip stable).

## Tips derived from the code

- Leave a keyframe cell **empty** to let a parameter interpolate straight through it rather than
  holding a value; only non-empty cells enter the morph cache.
- Use the `...Angle` morph variants for any parameter measured in degrees (rotation, alpha/beta) to
  avoid the 360° wrap-around jerk.
- Enable `keyframe_spline_ends_extrapolate` when the first/last segment flattens; it stops the spline
  from pinning a zero slope at the ends.
- Enable `keyframe_optical_flow_camera` for deep zooms, where the other interpolations reach the small
  detail only in the last frames before the keyframe.
- Keep `frames_per_keyframe` consistent for even timing; uneven per-key values are honoured by the
  spline x-domain but change the pacing (watch the `Camera speed` row).
- For camera animations run **auto-validate** (`keyframe_auto_validate`) with a small
  `keyframe_collision_thresh` (default `1e-6`) — `CheckForCollisions` warns about frames where the
  camera intersects the fractal.

## Exporting the camera path (PR #1159, CLI in 2.36)

In the keyframe animation dock, under the **Export to Flight** button, there is a new
**Export camera path...** button (`pushButton_export_camera_path`). It writes the interpolated
camera of every animation frame to a Nuke `.chan` file or a `.csv` file. The same export is
available headless from the CLI with `--export-camera-path <FILE>` (see below). The export is
implemented in [`camera_path_export.hpp` / `camera_path_export.cpp`](../../mandelbulber2/src/camera_path_export.hpp):

- `CalculateCameraPath()` walks every frame through the same steps as rendering:
  `GetInterpolatedFrameAndConsolidate` + `cScripts::EvaluateAll()`, then computes the camera
  orientation via `cCameraTarget` (same as `cRenderWorker::PrepareMainVectors`). Optional
  `firstFrame`/`lastFrame` arguments restrict the export to a half-open frame range (used by
  the CLI; the GUI call keeps the full range).
- `ExportCameraPath()` writes the result in one of two formats:
  - `.chan` (Nuke camera channels): `frame x y z yaw pitch roll vfov`, one row per frame, no
    header, pure numbers with dot decimal separator (even for comma-locale scenes).
  - `.csv`: same 8 columns with `#` comment lines describing the conventions.
- Coordinate system: Mandelbulber's native right-handed system (Z up, zero rotation looks along
  +Y, +X is right). Angles in degrees. Frame 0 = first image.
- Rotation convention: `R = Rz(yaw) * Rx(pitch) * Ry(roll)`. The `cCameraTarget` model uses
  `forward = target - camera`, `yaw = atan2(forward.y, forward.x) - π/2`,
  `pitch = asin(forward.z)`, `roll = _roll` (from `camera_rotation` or `camera_top`).
- Vertical FOV (`vfov`): for three-point and fish-eye perspectives it equals the `fov` parameter;
  for equirectangular it is `fov / 2`.
- **Nuke import**: Nuke uses Y-up with look axis −Z and default `rot_order ZXY`. The required
  conversion is exact and simple:
  - translate `(x, y, z) → (x, z, -y)`
  - `rx = -pitch`, `ry = yaw`, `rz = -roll`
  - horizontal FOV = `2·atan(tan(vfov/2)·aspect)` (aspect = image_width / image_height).
- The export does not include stereo or sweet-spot parameters.
- The slot (`slotExportCameraPath`) uses a private copy of the parameter containers so the
  original scene is not modified; it also calls `UpdateFramesIndexesTable()` and
  `ClearMorphCache()` so morphes are applied correctly.

### CLI export (no GUI)

`mandelbulber2 -n --export-camera-path <FILE> scene.fract` runs the same export headless
(`cHeadless::ProcessCameraPathExport()` in `headless.cpp`):

- `<FILE>` ending in `.csv` writes the CSV format, anything else the Nuke `.chan` rows; a bare
  name gets `.chan` appended; an existing folder gets `<scene>_camera_path.chan` inside it.
- The range follows `keyframe_first_to_render` / `keyframe_last_to_render` — i.e. exactly the
  frames a `-K` render would produce; `-s`/`-e` set them (with or without `-K`).
- The scene must contain keyframes (flight animation is rejected); failures exit with -90/-91.
- Combined with `-D`: export positions → rewrite `x y z frame` into the `x;y;z;frame` CSV (mind
  the system locale separator) → `mandelbulber2 -n -K -D points.csv scene.fract` gives per-frame
  DE values, a cheap collision loop with no spline re-implementation needed.

## Airplane banking via camera_top (flythrough recipe)

The renderer derives camera roll from `camera_top` (`SetCameraTargetTop`: `roll =
-atan2(topTemp.z, topTemp.x) + π/2` after undoing yaw/pitch). To make the camera bank INTO
each turn like an aircraft: animate `main_camera_top` as a track next to `main_camera` and
`main_target`, computing each key's up-vector with a **rotation-minimizing frame** (transport
the previous up perpendicularly to the new forward; a naive world-`UP` construction degenerates
when the path dives). Superimpose a bank angle proportional to the signed horizontal curvature
(clamp ~25 deg, smooth along arc). Measure the curvature with a lever window of ~0.1 arc
units and pre-smooth the tangents if the corridor came from DE-probe repair — probe-level
jitter otherwise dominates the bank signal and the tilt ends up uncorrelated with the turns. Sign calibration verified empirically: tilting the top vector
toward the right vector exports a NEGATIVE roll column in the camera-path export. Audit such an
animation directly from the tracks (`right = normalize(forward × top)`, compare its z-sign with
the yaw rate) rather than from the exported roll numbers.

## See also

- [02-flights.md](02-flights.md) — camera flights and recorded flight paths
- [03-audio.md](03-audio.md) — the `animsound_*` modulation of keyframed values
- [04-automation.md](04-automation.md) — rendering keyframes from CLI/queue
- [02-parameters-and-files/01-parameter-system.md](../02-parameters-and-files/01-parameter-system.md)
- [02-parameters-and-files/02-fract-file-format.md](../02-parameters-and-files/02-fract-file-format.md)
- [07-camera/01-camera.md](../07-camera/01-camera.md)
- [09-interface/03-dialogs.md](../09-interface/03-dialogs.md)
