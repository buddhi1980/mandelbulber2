# Interactive Navigation

Navigation means changing `camera` / `target` (and the derived `camera_top`, `camera_rotation`,
`camera_distance_to_target`) through the live preview image, the mouse, the keyboard, the
Navigator dialog or a gamepad, with the preview re-rendering after every change. The brain of
the whole system is `cManipulations` (`src/manipulations.*`), which owns a `cCameraTarget` and a
snapshot of the drag state (`sMouseDragInitData`); the input widget is `RenderedImage`
(`src/rendered_image_widget.*`), which only translates Qt mouse/key events into signals.

## Mouse-driven navigation in the live preview

### Dragging (`cManipulations::MouseDragStart/Delta/Finish`)

`MouseDragStart` ray-casts through the pressed pixel: the pixel's **z-buffer value** of the
current preview gives the surface point (`GetPixelZBuffer`); if there is no surface there
(`depth > 1000`) the distance estimator is used instead
(`cInterface::GetDistanceForPoint`, `src/interface.cpp` ~L873). That "indicated point" anchors
all subsequent drag math (`src/manipulations.cpp` ~L780-L800).

`MouseDragDelta` (L1078) selects a drag mode and applies it to the stored start state:

| Button (default "multi" mode) | Drag mode | What happens (verified in manipulations.cpp) |
| --- | --- | --- |
| Left | `rotate` | the **target** is displaced by the indicated point's movement (camera fixed) - you "drag the scene around" while orbiting; uses projection of the dragged surface point onto camera right/top/forward axes |
| Right | `rotateAroundPoint` | camera and target both orbit around the clicked surface point (yaw around top vector by `dx/previewWidth * 90°`, then pitch around the recomputed right vector by `dy/previewHeight * 90°`) - trackball around the hit point |
| Middle | `roll` | top vector rotated about the forward axis by `dx/previewHeight * 90°` (camera roll) |
| Left+Right | `move` | camera and target translated by the indicated point's delta (pan) |

These are turntable-style conventions, **not** a virtual trackball over the whole scene: rotation
without a clicked surface point degenerates to moving the target relative to the camera.

Five mutually exclusive tool buttons above the image (`toolButton_multiMode`, `rotMode`,
`rotAroundMode`, `rollMode`, `moveMode`) force one drag mode regardless of button
(`cManipulations::SetDragOption`), and `toolButton_preciseRotation` scales every drag delta by
0.1 (`preciseRotation`, multiplied into dx/dy in `MouseDragDelta` and into wheel delta in
`RenderWindow::slotMouseWheelRotatedWithKeyOnImage`).

Throttling during drag: `MouseDragDelta` emits `signalStop()` when more than one render is
running, and starts a new render only when the previous one finished its "small part"
(`smallPartRendered` flag fed by `cRenderJob::signalSmallPartRendered` →
`cManipulations::slotSmallPartRendered`).

### Click-to-fly ("camera to mouse position")

The combo `comboBox_mouse_click_function` (built by `cInterface::ComboMouseClickUpdate`,
`src/interface.cpp` ~L1310) selects the action for single clicks. The camera-relevant entry is
**"Move the camera"** (`RenderedImage::clickMoveCamera`, enum in
`src/rendered_image_widget.hpp` L63-L78). `cManipulations::SetByMouse()` (`src/manipulations.cpp`
~L387-L535) then:

1. projects the clicked pixel through the z-buffer to the surface point `point = camera +
   viewVector * depth` (with `GetDistanceForPoint` fallback when nothing was hit)
2. computes `moveDistance = camera_movement_step * (distance or absolute)` × wheel factor, clamped
   to `depth * 0.99` in relative mode so you never tunnel through the surface
3. applies the active `camera_movement_mode` (move camera / move target / both) and emits
   `signalRender()`
4. stores the new depth via `renderedImageWidget->setNewZ(depth - moveDistance)` so the next click
   continues from the new position; a smooth successive zoom/fly results.

Right button (and wheel down) move **away** from the point; the wheel passes its delta as a
speed factor (`wheelDistance = 0.001 * |delta|`, L445). Other click modes reuse the same surface
picking: "Set fog visibility" (`basic_fog_visibility`), "Set DOF focus" (`DOF_focus`),
"Get Julia constant", "Get point coordinates" (measurements dock), "Place light #N",
"Place <object>" (objects-tree node, `clickPlaceObject`), "Wrap limits around object".

**"Get Julia constant"** (`clickGetJuliaConstant`) is per-object since 2.35: the picked world
surface point is converted to the local fractal space of the currently selected objects-tree node
(`RenderedImage::GetCurrentObjectNodeId()`, mirroring the render pipeline:
`worldToLocalMatrix.TransformPoint` then `repeatMod(repeat / absScale)`) and written to that
node's `node_NNNN_julia_c`, with `node_NNNN_julia_mode` set to true; fractal nodes inside a hybrid
group are redirected to the parent group node (the group owns the Julia parameters). The handler
then syncs the objects dock editor and emits `signalRender()`. Picking is one-shot because
`cInterface::StartRender` resets the click mode afterwards. In 2.34 this wrote the global `julia_c`
and had a companion preview-camera feature; the preview is gone (see "Performance during
navigation").
The mode can also be entered from a button in the node's calculation-parameters editor
(`qt/fractal_calculation_parameters.ui`, `pushButton_get_julia_constant`), which just switches
the mouse function combo.

`RenderWindow::slotMouseClickOnImage` (`src/render_window_slots.cpp` L113) and
`slotMouseWheelRotatedWithKeyOnImage` (L320) route Qt events into `cManipulations` depending on
the selected click function.

### Dragging objects, primitives and lights with the mouse

Yes - scene objects can be repositioned directly in the viewport. When the click-mode combo is
set to one of the "Place" entries, `MouseDragStart` does not only arm a single-click placement;
it also flags a continuous drag in `sMouseDragInitData` (`src/manipulations.h` L85-L89):

| Click mode | Drag flag | Drag handler (`MouseDragDelta`, left button) | Wheel |
| --- | --- | --- | --- |
| "Place light #N" (`clickPlaceLight`) | `lightDrag` | `LightDragLeftButton()` - for a tree-bound absolute light moves its `node_NNNN_position`, otherwise legacy `light<N>_position` | `MoveLightByWheel()` (same node/param split) |
| "Place <primitive>" (`clickPlacePrimitive`) | `primitiveDrag` | `PrimitiveDragLeftButton()` - moves legacy `primitive_<type>_<id>_position` | `MovePrimitiveByWheel()` |
| "Place <object>" (`clickPlaceObject`, objects-tree node) | `objectDrag` | `ObjectDragLeftButton()` - moves `node_NNNN_position` | `MoveObjectByWheel()` |

Drag math (verified in `src/manipulations.cpp` ~L967-L1340): the object's current position is
projected to screen space (`InvProjection3D`), the pixel delta (dx, dy, scaled by `preciseRotation`
0.1 when the precise toolbar toggle is on) is added there, and the point is reconstructed along the
new `CalculateViewVector` - so the object moves parallel to the screen plane keeping the depth of
the clicked surface point. For `clickPlaceObject` the node parameter lives in the **parent's**
coordinate system, so the start snapshot caches the parent world matrix and its inverse
(`cObjectsTree::GetParentWorldMatrix`) and converts world→local before writing
(`node_%1_position`). The wheel handlers scale the camera→object vector exponentially
(`deltaLog = exp(delta*0.0001)`), i.e. zoom the object toward/away from the camera. After every
step the affected widgets are re-synchronized (`SynchronizeInterface ... qInterface::write`) and
`renderedImageWidget->update()` triggers the usual throttled auto-refresh render, so dragging is
live but preview-paced.

## Keyboard navigation

Key handling is in `RenderWindow::slotKeyPressOnImage/slotKeyReleaseOnImage` → `slotKeyHandle()`
(`src/render_window_slots.cpp` L190-L300), with a 100 ms repeat timer
(`buttonPressTimer`) for long-press continuous motion. Keys are not hardcoded: each is a
parameter (`key_move_forward`, `key_rotate_left`, ... in `src/initparameters.cpp` L674-L689)
matched by `cShortcuts::getShortcut()` (`src/shortcuts.cpp`). Defaults:

| Action | Default key | Implementation |
| --- | --- | --- |
| move forward/backward | Q / Z | `cManipulations::MoveCamera("bu_move_forward"/"bu_move_backward")` |
| strafe left/right | A / D | MoveCamera left/right |
| move up/down | W / S | MoveCamera up/down |
| pitch/yaw (rotate) | arrow Up/Down/Left/Right | `cManipulations::RotateCamera("bu_rotate_*")` |
| roll left/right | , / . | RotateCamera roll |
| render / stop | R / T | `cInterface::StartRender/StopRender` |
| add / modify keyframe | K / M | keyframe animation (see 08-animation) |

Each press performs **one step** (no acceleration/damping in plain navigation); smooth "fly
through" physics exist only in flight recording, driven by the separate key handling of
`RenderedImage::keyPressEvent` in "flight speed control" click mode (arrows = strafe, Z/X =
rotation, Shift = orthogonal-strafe toggle, Space = pause, left/right click = speed ×1.1/×0.9; see
`src/rendered_image_widget.cpp` L737-L850 and `src/animation_flight.cpp` L120-L130, L440+).
`Shift+Esc` is the global stop shortcut handled in `RenderWindow::keyPressEvent`.

## Navigator window

`qt/navigator_window.*` (`cNavigatorWindow`) opens via the "Open navigator" button in the
Navigation dock (multiple instances allowed). Note: despite the name, the current implementation
is **not** a top-view map plane - it is a fully independent navigation dialog containing its own
`RenderedImage` preview (a separate low-quality render job), a copy of the Navigation dock
(`widgetNavigationButtons`), the same drag/click/keyboard handlers (its own `cManipulations`),
plus:

| Control | Parameter | Effect (verified in `cNavigatorWindow::StartRender`, ~L340-L470) |
| --- | --- | --- |
| Preview size combo | `navigator_preview_size` | image size = screen fraction `1.2*W/(4-idx) × H/(3.2-idx)` |
| Preview quality combo | `navigator_preview_quality` | index 0 = **adaptive**: the downscale factor `intSizeFactor` (1..16) is estimated from the previous render time of the small part, with smoothing (`lastSizefactor += (f − last)*0.3`); otherwise fixed `2^(idx-1)`. The factor scales `detail_level` and shrinks the render resolution |
| Shadows / Reflections / Volumetrics / Monte Carlo checkboxes | `navigator_*` | each disables the corresponding feature in the temporary container (`cast_shadows=false` for all lights, `raytraced_reflections=false`, fog/clouds/glow off, `DOF_monte_carlo=false`) |
| Dark glow checkbox | `navigator_dark_glow` | forces fast AO + black glow colors (silhouette-style navigation view) |

Antialiasing is always off in the navigator render; the render job runs with
`config.DisableNetRender() + ForceFastPreview() + EnableIgnoreErrors()`. "Use" copies the
navigator's parameters (including camera) back to the main scene and closes; "Use without camera"
first copies the main window's `camera`, `target`, `camera_top`, `camera_distance_to_target`,
`camera_rotation` and the two sweet-spot angles back into the navigator container, so only the
non-camera changes are applied (`slotButtonUseParametersWithoutCamera`, L639).

## Joystick / gamepad navigation

`qt/dock_gamepad.*` (`cDockGamepad`, compiled only with `USE_GAMEPAD`, built on Qt Gamepad) is a
flight-recording controller, not a free-fly controller: while active it emits the same signals as
the keyboard flight mode. Mapping in `ConnectSignals()` (L64-L92):

| Control | Effect |
| --- | --- |
| left stick X/Y | look pitch/yaw (`YawAndPitchChanged`, deadband + 0.5 sensitivity) |
| right stick X/Y | strafe (`StrafeChanged`, sensitivity 5) |
| R2 / L2 triggers | forward / backward speed (`SpeedSet`) |
| L1 / R1 | roll (`RotationChanged`) |
| A / B | speed ×1.1 / ×0.9 (`SpeedChanged`) |
| Start | pause recording |

The whole group is gated by the `groupCheck_gamepad_enabled` toggle; sliders
(`sl_gamepad_*`) mirror axis values and can be scripted (they are automated widgets connected by
`cAutomatedWidgets`). See [../08-animation/04-automation.md](../08-animation/04-automation.md)
for the scripting/automation side.

## Auto-rotate / idle animation

**Absent.** A repository search for `autoRotate`, `auto_rotate`, `turntable`, `trackball` yields
no camera feature; the only motion without user input is flight/keyframe animation recording.
(The `idleTimer` in `src/audio_track.cpp` is unrelated - audio decoding.)

## Performance during navigation

There is no separate "navigate" rendering code path: navigation always launches a normal
`cRenderJob`, made cheap by:

- `temporary_scale` (preview downscale factor 2^n applied to resolution and detail; the combo in
  the Navigation dock) - final renders unaffected;
- progressive rendering + `smallPartRendered` gating, so a drag can pre-empt unfinished renders
  (`signalStop` when >1 job is running);
- the Navigator dialog's independent low-res job with `ForceFastPreview()` (features toggled by
  the checkboxes above; it is the closest thing to a texture-free preview switch);
- `image_preview_scale` / preview bitmap updates (`cImage::UpdatePreview`) keep on-screen
  feedback cheap at any resolution;
- `auto_refresh` + `auto_refresh_period` app parameters: when checked (Navigation dock), a timer
  re-renders whenever the settings hash changes (`cInterface::StartRender`, hash comparison in
  `src/interface.cpp` ~L654) - the alternative to explicit "render" clicks. The timer can fire while
  a rotation or distance field still has the focus, so `cManipulations::ApplyEditedCameraView()`
  first moves the camera or target accordingly; otherwise `StartRender()` would overwrite the edit;
  the slider-popup buttons (x2 / ÷2 / 0 / -1 / int / wheel / arrow keys) of these `MyLineEdit`
  fields commit their value immediately via `editingFinished()` (issue #1170 follow-up), so they
  do not rely on that focus-widget path;
- Julia preview: the `julia_preview` / `julia_preview_distance` app parameters still exist
  (`src/initparameters.cpp` ~L532-533) but have **no consumers** in the 2.35+ code - the old
  2.34 preview-camera navigation was removed together with the objects-tree refactoring (the
  per-node "Get Julia constant" click mode replaced it without a preview option).

## Undo of navigation

Navigation **is** undoable, but only as a side effect of rendering: `cInterface::StartRender()`
calls `gUndo->Store(gPar, gParFractal)` unless `noUndo` is set (`src/interface.cpp` L669), and
every navigation action emits `signalRender()`. `cUndo` (`src/undo.h/.cpp`) stores full parameter
snapshots (main + fractal containers, optionally frames/keyframes) in a circular 100-slot buffer,
debounced by a 500 ms single-shot timer (`slotDelayedStore`) so a long drag does not create one
record per pixel move; older records spill to `undo_NN.fract` files in the hidden undo folder and
are reloaded on demand. The Undo/Redo buttons of the Navigation dock
(`cDockNavigation::slotUndo/slotRedo` → `cInterface::Undo/Redo`) and the Ctrl+Z / Ctrl+Y menu
actions restore the camera state along with everything else.

## See also

- [01-camera.md](01-camera.md) - camera model behind the navigation
- [03-stereo.md](03-stereo.md) - anaglyph preview in the live window
- [../09-interface/02-docks.md](../09-interface/02-docks.md) - Navigation dock layout
- [../09-interface/01-main-window.md](../09-interface/01-main-window.md) - image widget and toolbars
- [../05-rendering/02-calculation-modes.md](../05-rendering/02-calculation-modes.md) - what the preview pipeline switches off
- [../08-animation/02-flights.md](../08-animation/02-flights.md) - flight recording driven by the same inputs
