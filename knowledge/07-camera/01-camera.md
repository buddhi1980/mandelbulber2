# The Virtual Camera Model

Mandelbulber uses a pinhole-style virtual camera defined by a position, a target point and a
"top" vector, with a configurable projection (classic three-point perspective, two fisheye
variants, or equirectangular). The camera is not a rendered object: it is a set of parameters in
the main parameter container that both the CPU renderer (`src/render_worker.cpp`) and the OpenCL
engines (`opencl/engines/*.cl`) consume through `sParamRender` (`src/fractparams.hpp`). All the
math for turning screen pixels into primary rays lives in `src/projection_3d.cpp` (CPU) and
`opencl/engines/projection_3d.cl` (GPU mirror).

## Stored camera parameters

Defined in `src/initparameters.cpp` (section `// camera`, around L118-L135):

| Parameter | Type | Default | Morph | Purpose |
| --- | --- | --- | --- | --- |
| `camera` | CVector3 | (3, -6, 2) | Akima | eye position in world space |
| `target` | CVector3 | (0, 0, 0) | Akima | point the camera looks at |
| `camera_top` | CVector3 | (-0.1278, 0.2556, 0.9583) | Akima | internal "up" direction of the camera |
| `camera_rotation` | CVector3 (deg) | (26.565, -16.6015, 0) | Akima angle | derived yaw/pitch/roll, kept in sync with camera/target |
| `camera_distance_to_target` | double | 7.0 | Akima | derived |target − camera| |
| `fov` | double (degrees) | 53.13, range 0..720 | Akima | field of view; since v2.21 stored in degrees (older files used a "perspective factor", converted in `src/settings_compatibility.cpp`, block `v2.21: FOV conversion`) |
| `perspective_type` | int enum | 0 | Linear | projection: `three_point`, `fish_eye`, `equirectangular`, `fish_eye_cut` |
| `legacy_coordinate_system` | bool | false | - | inverts vertical direction for compatibility with Mandelbulber v1.21 files |
| `sweet_spot_horizontal_angle`, `sweet_spot_vertical_angle` | double (deg) | 0 | Akima | offsets the "forward" direction from the image centre (useful for panoramas/fulldome) |

`camera_top`, `camera_rotation` and `camera_distance_to_target` are *derived* values. The
authoritative state is `camera` + `target` + `camera_top`; after every manipulation all four are
recomputed so that the UI and the `.fract` file stay consistent (see
`cInterface::UpdateCameraRotation`, `src/interface.cpp` ~L2410).

Application-level (not saved in scenes) navigation parameters:

| Parameter | Default | Meaning |
| --- | --- | --- |
| `camera_movement_step` | 0.5 | step size for button/key/wheel moves |
| `camera_rotation_step` | 15.0 deg | step size for button/key rotations |
| `camera_absolute_distance_mode` | `relative` | step is a fraction of distance-to-surface, or absolute |
| `camera_movement_mode` | `fixed_distance` | how moves affect camera vs target |
| `camera_rotation_mode` | `rotate_camera` | rotate camera or orbit around target |
| `camera_straight_rotation` | `constant_roll` | rotation behaviour of the up/roll vector |

## cCameraTarget - camera + target orbit model

`src/camera_target.hpp/.cpp` implements `cCameraTarget`, the single source of truth for the
camera's orientation. Given camera, target and top:

- `forwardVector` = normalize(target − camera) (fallback (0,1,0) if camera == target)
- `distance` = |target − camera|
- `yaw` = forward.GetAlpha() − π/2, `pitch` = forward.GetBeta(); angles normalized to [-π, π] by
  `CorrectAngle()`
- `topVector` is rebuilt by rotating (0,0,1) around (0,1,0) by roll, then (1,0,0) by pitch, then
  (0,0,1) by yaw; `rightVector` = forward × top.

Two constructors/setters reflect the two roll conventions: `SetCameraTargetRotation(camera,
target, roll)` keeps roll constant, while `SetCameraTargetTop(camera, target, top)` keeps the top
vector constant and derives roll from it. `SetCamera()` / `SetTarget()` take an
`enumRotationMode` (`constantRoll` / `constantTop`) chosen from the `camera_straight_rotation`
parameter ("Fixed roll angle" vs "Straight rotation" in the Navigation dock).

## Camera movement and rotation modes

`src/camera_movement_modes.h` defines the three enums that drive
`cManipulations::MoveCamera` / `RotateCamera` (`src/manipulations.cpp` L87, L175):

| Enum | Values | Semantics (verified in manipulations.cpp) |
| --- | --- | --- |
| `enumCameraMovementMode` | `fixedDistance` | camera and target translate together; camera-target distance and view direction preserved |
| | `moveCamera` | only the camera moves; target stays, camera re-aims at it |
| | `moveTarget` | only the target moves; camera stays, re-aims at the moved target |
| `enumCameraRotationMode` | `rotateCamera` | the target orbits around the camera (view direction rotates; in the button code the axis is negated so the image rotates like turning your head) |
| | `rotateAroundTarget` | the camera orbits around the target (turntable/orbit) |
| `enumCameraMovementStepMode` | `relative` / `absolute` | relative: step multiplied by `cInterface::GetDistanceForPoint()` (distance from the point to the fractal surface, computed with the real distance estimator); absolute: step is a world-space distance |

The same enums are exposed in the Navigation dock as `comboBox_camera_movement_mode`,
`comboBox_camera_rotation_mode`, `comboBox_camera_absolute_distance_mode`,
`comboBox_camera_straight_rotation` (tooltips there include explanatory pictures from
`qt/tooltips_images/`).

## Image size, window size and preview scale

- `image_width` / `image_height` (5..65535, defaults 800×600) are the *rendered* image size.
  `image_proportion` (combo in the Image adjustments dock: Free, 1:1, 4:3, 3:2, ...) forces the
  width from the height; with `perspEquirectangular` the aspect ratio is *forced* to 2:1 inside
  the renderer regardless of the image size (`src/render_worker.cpp` L100).
- Stereo side-by-side modes double the effective resolution (`cStereo::ModifyImageResolution`,
  see [03-stereo.md](03-stereo.md)).
- The on-screen preview is separate: `cImage::CreatePreview(scale, visibleWidth, visibleHeight,
  widget)` (`src/cimage.hpp`) builds a display bitmap sized to the window, and mouse coordinates
  are converted back with `image->GetPreviewScale()`. The image scale combo in the main window
  maps to {auto-fit, 4.0, 2.0, 1.0, 0.5, 0.25, 0.1} (`ImageScaleComboSelection2Double`,
  `src/image_scale.cpp`); auto-fit picks `min(windowH/imgH, windowW/imgW)`
  (`CalcMainImageScale`).
- `temporary_scale` (`paramNoSave`, 0..6) downscales *preview* renders by 2^n with
  proportionally coarser detail (`cRenderJob::GetTemporaryScaleFactor` /
  `ApplyResolutionReduction`, `src/render_job.cpp` ~L226-L251); final renders use full size.

## Field of view and the "adaptive FOV" question

There is **no** "adaptive FOV" or dynamic FOV feature in the current code; the only FOV-like
settings are the `fov` parameter and the four `perspective_type` modes. The old (≤ v2.20) single
scalar `perspective` ("perspective factor", e.g. default 53.13 equivalent of 1.0) is what the
compatibility code refers to; `src/old_settings.cpp` (L1039-L1055) converts old `vp`/`zoom`/
`persp` values into the modern camera/target/fov representation. `CalcFOV()`
(`src/projection_3d.cpp` L140) converts degrees into the per-mode factor:

- three-point: `fov = 2 * tan(deg / 360 * pi)` (image-plane half-extent)
- fish eye / fish eye cut / equirectangular: `fov = deg / 180 * pi` (radians of polar angle)

## Ray construction math

Per pixel, `cRenderWorker::doWork()` (`src/render_worker.cpp` from ~L91) does:

1. map pixel to normalized image point. CPU: `imagePoint = screenRegion.transpose(imageRegion,
   screenPoint)`, where `cRenderJob::PrepareData()` sets `imageRegion` to `(-0.5, +0.5)..(0.5,
   -0.5)` (image-space y grows upwards; `legacy_coordinate_system` instead maps `-0.5..+0.5`),
   i.e. effectively `x = (px/width − 0.5)`, `y = −(py/height − 0.5)`; OpenCL computes the same
   explicitly and negates y again under legacy (`fast_engine.cl` L241-L244). Stereo eye folding is
   applied first, then `x *= aspectRatio`
2. call `CalculateViewVector(imagePoint, fov, perspectiveType, mRot)` (`src/projection_3d.cpp`
   L41; GPU version `opencl/engines/projection_3d.cl` L36 selected by the `PERSP_*` compile
   defines) - camera space has **+Y forward, +X right, +Z up**:

| Perspective | Formula (before rotation by `mRot`) |
| --- | --- |
| three_point | `(x*fov, 1, y*fov)` normalized - flat image plane, straight lines, three vanishing points |
| fish_eye / fish_eye_cut | `r = |v|`; `(vx/r * sin(r*fov), cos(r*fov), vy/r * sin(r*fov))` - equidistant polar mapping; `fish_eye_cut` discards pixels with `r > (π/2)/fov` so nothing wraps behind the camera ("fulldome", `render_worker.cpp` L169) |
| equirectangular | `v = p*0.5`; `(sin(fov·vx)·cos(fov·vy), cos(fov·vx)·cos(fov·vy), sin(fov·vy))` - 360° panorama |

3. `mRot` is the camera rotation built in `cRenderWorker::PrepareMainVectors()` (L540): yaw
   around Z, pitch around X, roll around Y, then the sweet-spot offsets (−yaw, +pitch). The same
   matrix is used for DoF lens offsets and stereo side vectors; `mRotInv` is its transpose.
4. The primary ray starts at `params->camera` with direction `viewVector`; ray marching uses
   `viewDistanceMax` as the maximum scan (`sRayMarchingIn`, L326-L332; CPU `minScan` is hardcoded
   to 0 today, the `viewDistanceMin` field is still transferred to OpenCL and used in
   `opencl/engines/calculate_distance.cl` L725).

The OpenCL engines repeat exactly this chain (`fast_engine.cl` L205-L255, `full_engine.cl`
L391-L410): build `rot` from `viewAngle`, normalize screen point, `CalculateViewVector`, apply
stereo corrections, then ray-march.

## Focal distance and "camera clipping"

- **DoF focus distance**: the parameter is `DOF_focus` (default 6.0, `src/initparameters.cpp`
  L328), i.e. distance from the camera where the virtual lens is sharp. `MonteCarloDOF()`
  (`src/render_worker.cpp` ~L1863) offsets the ray origin by a random lens point scaled by
  `DOFRadius * DOFFocus` and tilts the direction back toward the focal plane. There is no
  separate "cameraNearFocus" parameter.
- **Depth range**: `view_distance_max` (default 50) truncates ray marching (background shown);
  `view_distance_min` mainly affects OpenCL early-out. Scene bounding: `limit_min`/`limit_max`
  with `limits_enabled`, plus `limit_outer_bounding` - these clip *geometry scanning*, not the
  camera near plane.
- **Near-plane clipping of overlays**: the 3D overlay lines drawn on the live image (light
  gizmos, axes, animation paths) are clipped at the camera plane inside
  `RenderedImage::line3D()` (`src/rendered_image_widget.cpp` ~L1898).
- The z-buffer of each preview render is what the click-to-fly navigation uses to know the
  surface depth under the cursor (see [02-navigation.md](02-navigation.md)).

## Stereoscopic camera (brief)

When stereo is enabled the primary ray origin is shifted sideways by `stereo_eye_distance` per
eye and (optionally) the direction is converged by `stereo_infinite_correction`; details and all
mode layouts are in [03-stereo.md](03-stereo.md).

## Fly-mode physics

Regular keyboard/button navigation is **step-based**, not physics-based: each press (or the
100 ms long-press repeat timer in `RenderWindow::slotKeyHandle`) applies one `camera_movement_step`
/ `camera_rotation_step`. Continuous inertial flying exists only in the flight animation
recorder (`src/animation_flight.cpp` ~L440-L495), which integrates once per recorded frame:

- `cameraAcceleration = (direction * linearSpeed − cameraSpeed) / (flight_inertia + 1)`
- `cameraSpeed += cameraAcceleration; cameraPosition += cameraSpeed`
- analogous angular acceleration for yaw/pitch/roll using `flight_rotation_speed`,
  `flight_roll_speed`
- `linearSpeed` is `flight_speed * distance_to_surface` in `relative` mode or `flight_speed` in
  `constant` mode (`flight_speed_control`), and the last speed vectors are persisted in
  `flight_movement_speed_vector` / `flight_rotation_speed_vector` so recording can be paused and
  resumed. Keyboard arrows, the mouse wheel and the gamepad dock feed this same integrator (see
  [02-navigation.md](02-navigation.md) and [08-animation/02-flights.md](../08-animation/02-flights.md)).

## Camera-related UI

- **Navigation dock** (`qt/dock_navigation.*`, class `cDockNavigation`): numeric editing of
  camera/target/rotation/distance (`vect3_camera_x..z`, `vect3_target_*`,
  `vect3_camera_rotation_*`, `logedit_camera_distance_to_target`), the 6 move buttons
  (`bu_move_*`) and 6 rotation buttons (`bu_rotate_*`), step sliders
  (`single_camera_movement_step_de`), the four mode combos, Undo/Redo buttons,
  Render/Stop, "reset view" (keeps angle, moves camera far from the fractal), "Open navigator",
  Auto refresh checkbox and the temporary scale combo. Slots call straight into
  `cManipulations`.
- **Main window** (`src/render_window*.cpp`): the image widget handles click/drag navigation,
  the toolbar above it has drag-mode tool buttons and the click-function combo
  (`comboBox_mouse_click_function`, rebuilt by `cInterface::ComboMouseClickUpdate`,
  `src/interface.cpp` ~L1310).
- Editing `camera`/`target` directly in the parameter container triggers
  `cManipulations::CameraOrTargetEdited()` which recomputes top/rotation/distance (resolving the
  two rotation conventions above).

## See also

- [02-navigation.md](02-navigation.md) - mouse/keyboard/gamepad navigation
- [03-stereo.md](03-stereo.md) - stereoscopic camera offsets
- [../02-parameters-and-files/01-parameter-system.md](../02-parameters-and-files/01-parameter-system.md) - how the camera parameters are stored
- [../05-rendering/01-pipeline.md](../05-rendering/01-pipeline.md) - the pixel loop that consumes the camera model
- [../06-visual-effects/04-dof.md](../06-visual-effects/04-dof.md) - DOF_focus and lens simulation
- [../08-animation/01-keyframes.md](../08-animation/01-keyframes.md) and
  [../08-animation/02-flights.md](../08-animation/02-flights.md) - camera in animations
