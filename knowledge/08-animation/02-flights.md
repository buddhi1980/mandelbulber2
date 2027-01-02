# Camera flights and paths

A **flight** is a camera animation recorded by flying through the fractal interactively. Unlike
keyframe animation, a flight does **not** interpolate between sparse keys — it captures the full
camera state at every recording tick and replays those frames verbatim when rendering.

Two cooperating pieces:

- [`cAnimationFrames`](../../mandelbulber2/src/animation_frames.hpp) (`gAnimFrames`) stores the
  recorded frame list. It is the same base class the keyframe system derives from, but flights use
  it directly (no `cMorph` interpolation).
- [`cFlightAnimation`](../../mandelbulber2/src/animation_flight.hpp) (`gFlightAnimation`) owns the
  flight tab of the animation dock, the recording loop, the navigation input, and the render driver.

## No "fly type" enum — real controls

The brief suggested an `eFlyType` enum; the code has no such enum. Flight behaviour is controlled by
a small set of parameters plus one enum:

- `cFlightAnimation::enumSpeedMode { speedRelative, speedConstant }`
  ([`animation_flight.hpp`](../../mandelbulber2/src/animation_flight.hpp)), selected by the
  `flight_speed_control` parameter (values `{"relative","constant"}`).
  - `speedRelative` — `linearSpeed = distanceToSurface * flight_speed`, so speed scales with how far
    the camera is from the surface (constant *relative* motion).
  - `speedConstant` — `linearSpeed = flight_speed` (fixed units per frame).
  - `distanceToSurface` comes from `cInterface::GetDistanceForPoint(cameraPosition, ...)`.

Flight parameters (from [`initparameters.cpp`](../../mandelbulber2/src/initparameters.cpp)):

| Parameter | Default | Purpose |
| --- | --- | --- |
| `flight_speed` | 0.01 | base linear speed (also `morphLinear`) |
| `flight_speed_control` | 0 (relative) | selects `enumSpeedMode` |
| `flight_inertia` | 5.0 | damping of acceleration (see integrator) |
| `flight_rotation_speed` | 10.0 | yaw/pitch rate (÷100 in code) |
| `flight_roll_speed` | 10.0 | roll rate (÷100 in code) |
| `flight_add_speeds` | true | also record the velocity vectors as animated params |
| `flight_start_paused` | false | **paramApp**: start `RecordFlight` already paused at frame 0 (space bar starts it) |
| `flight_follow_keyframes` | false | **paramApp**: play the keyframe animation while recording (see below) |
| `flight_movement_speed_vector` | (0,0,0) | camera velocity, persisted for continue-recording |
| `flight_rotation_speed_vector` | (0,0,0) | angular velocity, persisted |
| `flight_sec_per_frame` | 1.0 | max render time per recorded preview frame |
| `flight_first_to_render` / `flight_last_to_render` | 0 / 0 | render range, the same rules as for keyframes: end 0 = all frames |
| `flight_animation_image_type` | 0 | frame image format |
| `anim_flight_dir` | animation folder | output folder |

## How the camera is integrated during recording

`cFlightAnimation::RecordFlight()`
([`animation_flight.cpp`](../../mandelbulber2/src/animation_flight.cpp)) runs a loop
(`while (!stopRequest)`) that, per iteration, advances the camera with a damped integrator and
appends one recorded frame. The loop supports pausing (`recordPause`, toggled by space bar via
`slotRecordPause`): while paused it only pumps events (`processEvents()` + `Wait(10)`, so it does
not burn CPU) and records nothing; since #1158 it can enter that state already at startup when
the app option `flight_start_paused` is on, letting the user position the camera before the
first frame:

```
// speed (from speedMode)
linearSpeed = (speedRelative) ? distanceToSurface * flight_speed : flight_speed;

// position (forward unless strafing)
cameraAcceleration = (direction * linearSpeed - cameraSpeed) / (inertia + 1.0);
cameraSpeed += cameraAcceleration;
cameraPosition += cameraSpeed;

// rotation: yaw/pitch/roll angular speeds are damped the same way,
// then forward/top vectors are rotated around the camera axes
cameraAngularSpeed += cameraAngularAcceleration;   // each axis: (input*rate - speed)/(inertia+1)
forwardVector.RotateAroundVectorByAngle(top,  -cameraAngularSpeed.x);   // yaw
forwardVector.RotateAroundVectorByAngle(right,-cameraAngularSpeed.y);   // pitch
top        .RotateAroundVectorByAngle(forward,-cameraAngularSpeed.z);   // roll

target = cameraPosition + forwardVector * cameraSpeed.Length();
```

So "smooth deceleration" is the `flight_inertia` low-pass filter (`(desired - current)/(inertia+1)`);
there is no separate ease-in/ease-out curve. `strafe` (`CVector2`) drives right/top motion,
`orthogonalStrafe` toggles whether forward is included, and `negativeFlightSpeed` reverses direction.

Each tick writes `camera`, `target`, `camera_top`, `camera_rotation` (radians→degrees),
`camera_distance_to_target`, `frame_no = index`, then:

```cpp
frames->AddFrame(params, fractalParams, 0);   // 0 subframes: flights are flat frame lists
```

and renders a fast-preview frame (`config.SetMaxRenderTime(flight_sec_per_frame)`,
`renderJob->Init(cRenderJob::flightAnimRecord, ...)`) that is saved with
`GetFlightFilename(index)` and, optionally, captured as a table thumbnail.

### Recording through a changing fractal

With `flight_follow_keyframes` on, `cFlightKeyframeValues`
([`flight_keyframe_values.cpp`](../../mandelbulber2/src/flight_keyframe_values.cpp)) adds the tracks
of the keyframe animation to the flight, except the camera, which is steered by hand. Before each
step of the camera it sets their interpolated values (including the animation by sound of the
keyframes) for the number of the frame which is recorded next. After the last frame of the keyframe
animation the values stay, and a looped animation starts again. The values are stored in the flight
frames, so rendering the flight doesn't need the keyframes. Continued recordings change only tracks
which are already in the flight.

## Rendering a flight

`cFlightAnimation::RenderFlight()` mirrors the keyframe renderer but **replays** rather than
interpolates:

```cpp
frames->GetFrameAndConsolidate(index, params, fractalParams);  // exact recorded frame
params->Set("frame_no", index);
renderJob->UpdateParameters(...); renderJob->Execute();
SaveImage(GetFlightFilename(index, ...), ...);
```

`GetFlightFilename` produces `<anim_flight_dir>frame_0000123.<ext>` (7-digit zero-padded). A resume
pass (`CheckWhichFramesAreAlreadyRendered`) skips frames whose file already exists, so an interrupted
flight render can continue. NetRender distribution (server assigns ranges of recorded frames to
clients) is handled through the `NetRender*` signals of the class.

## Live fly navigation (keyboard, mouse, gamepad)

While the click mode is `clickFlightSpeedControl` (the "fly" navigation mode),
`RenderedImage` (in [`rendered_image_widget.cpp`](../../mandelbulber2/src/rendered_image_widget.cpp))
translates input into signals that `cFlightAnimation` listens to (connected in its constructor):

| Input | Signal emitted | Flight slot |
| --- | --- | --- |
| Arrow keys / mouse Y | `StrafeChanged(CVector2)` / `YawAndPitchChanged(CVector2)` | `slotFlightStrafe`, `slotFlightYawAndPitch` |
| `Z` / `X` | `RotationChanged(double)` | `slotFlightRotation` (roll) |
| Mouse L / R | `SpeedChanged(1.1)` / `SpeedChanged(0.9)` | `slotFlightChangeSpeed` |
| `Space` | `Pause()` | `slotRecordPause` |

The same signals are produced by the gamepad dock — see the automation article
([04-automation.md](04-automation.md#gamepad)) for the button/axis mapping.

## Fly navigation modes (`camera_movement_modes.h`)

For ordinary (non-flying) camera control, [`camera_movement_modes.h`](../../mandelbulber2/src/camera_movement_modes.h)
defines three enums used by the navigation code:

```cpp
enum enumCameraMovementStepMode { relative, absolute };
enum enumCameraMovementMode     { fixedDistance, moveCamera, moveTarget };
enum enumCameraRotationMode     { rotateCamera, rotateAroundTarget };
```

These govern the sliders/drag in the navigation dock (whether the camera orbits a target at a fixed
distance, moves the camera or target freely, etc.), as opposed to the physics integrator used while
a flight is being recorded.

## The 3D path overlay

There is **no separate `ePathMode` (linear/smooth/bezier) enum**. The on-screen path is the list of
already-interpolated camera/target/light positions per frame, projected and drawn by
`RenderedImage::DrawAnimationPath()` ([`rendered_image_widget.cpp`](../../mandelbulber2/src/rendered_image_widget.cpp)).
The data is `sAnimationPathData`
([`animation_path_data.hpp`](../../mandelbulber2/src/animation_path_data.hpp)):

```cpp
struct sAnimationPathPoint { CVector3 camera, target, lights[4]; sRGB8 lightColor[4]; };
struct sAnimationPathData {
    QList<sAnimationPathPoint> animationPath; // one point per frame
    int numberOfKeyframes, numberOfFrames;
    QList<int> framesPeyKey;                  // subframes per key ("frames per keyframe")
    int actualSelectedFrameNo;
    bool cameraPathEnable, targetPathEnable, lightPathEnable[4];
};
```

For the keyframe editor, `cKeyframeAnimation::UpdateAnimationPathCameraAndLights()` builds this by
calling `GetInterpolatedFrameAndConsolidate` for every frame and reading back `camera`/`target`/light
positions; the toggles come from `show_camera_path`, `show_target_path`, `show_light_path` (per light).
Relative lights are offset into world space with the camera basis. Each consecutive frame pair is
drawn as an anti-aliased line with a per-frame colour ramp; because the source points are the
morph-interpolated frames, the path visibly bends for spline/Catmull-Rom tracks and stays straight
for linear ones. Flight recordings draw their own per-frame path the same way.

## Frame-based effect animation (`frame_no`)

Besides the camera, many effects animate automatically from the **`frame_no`** parameter, which both
the keyframe and flight renderers set before each frame (`paramOnlyForNet`, default 0). This is how
"living" textures and geometry move across an animation without keyframing them:

- **Animated texture sequences** — `cMaterial::setParameters()` calls
  `AnimatedTextureFrames(frame_no, texture_animation_speed, texture_animation_blend)`
  ([`files.cpp`](../../mandelbulber2/src/files.cpp)) to pick the image index from the sequence (with
  optional linear blend of two adjacent images). Texture names use a `%` placeholder that expands per
  frame (`AnimatedFileName`).
- **Procedural geometry** — e.g. the water primitive uses `animFrame = frame_no` to advance a wave
  phase (`phase = -animSpeed * animFrame * 0.1`, [`primitive.cpp`](../../mandelbulber2/src/primitive.cpp)).
- Lights and fractal parameters also read `frame_no` (`cLight::setParameters`,
  `cFractalParams`, `cRenderJob`) for per-frame modulation.

> Clarification for the task brief: the `cMultiVal` storage keeps up to **4** components
> (`dVal[4]`/`iVal[4]`) to hold scalar/`CVector3`/`CVector4`/`sRGB` — it is **not** a 16-frame value
> list, and there is no "16-frame multi-val flicker" mechanism in the current code. Frame-driven
> flicker/animation is done through `frame_no` + procedural/`AnimatedTextureFrames()` sampling.

## Render-time accounting (`animation_render_times`)

`cAnimationRenderTimes`
([`animation_render_times.hpp`](../../mandelbulber2/src/animation_render_times.hpp)) is a lightweight
instrument used by both flight and keyframe renderers when `anim_save_render_times` is on:

- `StartFrame()` / `FinishFrame(frameIndex, keyframeIndex, subIndex)` time each render with a
  `QElapsedTimer`.
- Every finished frame is **appended** to `render_times.csv` in the animation folder (so timing data
  survives an interrupted run). Header is `frame,keyframe,subframe,seconds` for keyframes and
  `frame,seconds` for flights.
- On destruction it logs min / mean / max / total seconds and lists frames slower than
  `anim_render_time_threshold`.
- It only runs on the machine writing into the animation folder (`!gNetRender->IsClient()`).

> The class **measures** actual per-frame times; it does not *predict* render times before rendering.
> Total/estimated durations shown in the UI are derived from these measured per-frame timings.

## Converting between flights and keyframes

The two systems can be cross-exported: `cKeyframeAnimation::slotExportKeyframesToFlight()` writes the
keyframe system's interpolated frames into `gAnimFrames`, and
`cFlightAnimation::slotExportFlightToKeyframes()` turns a recorded flight back into keyframes. This
lets a hand-recorded flight be re-edited as sparse keys (and vice-versa).

## See also

- [01-keyframes.md](01-keyframes.md) — sparse keyframe interpolation
- [04-automation.md](04-automation.md) — rendering flights from CLI / queue / gamepad
- [07-camera/01-camera.md](../07-camera/01-camera.md)
- [07-camera/02-navigation.md](../07-camera/02-navigation.md)
- [05-rendering/01-pipeline.md](../05-rendering/01-pipeline.md)
- [02-parameters-and-files/02-fract-file-format.md](../02-parameters-and-files/02-fract-file-format.md)
