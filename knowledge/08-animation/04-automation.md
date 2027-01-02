# Batch rendering and automation

Mandelbulber supports unattended, scripted and distributed rendering through several mechanisms:
the render queue, the headless command-line interface, background rendering via the system tray,
per-parameter scripts, the random scene generator, and gamepad-driven flight capture.

## Render queue

The queue is managed by `cQueue` ([`src/queue.hpp`](../../mandelbulber2/src/queue.hpp) /
[`src/queue.cpp`](../../mandelbulber2/src/queue.cpp)) and edited in
[`qt/dock_queue.*`](../../mandelbulber2/qt/dock_queue.cpp).

Each entry is a `structQueueItem { QString filename; enumRenderType renderType; }` with:

| `enumRenderType` | Type text | Meaning |
| --- | --- | --- |
| `queue_STILL` | `STILL` | render one image |
| `queue_KEYFRAME` | `KEYFRAME` | render a keyframe animation |
| `queue_FLIGHT` | `FLIGHT` | render a flight animation |

Adding an item **snapshots** the current settings into a self-contained file
`queue_<name>_<hashCode>.fract` inside the queue folder (`Append(...)` →
`cSettings::CreateText/SaveToFile`), so later edits to the live scene don't change queued jobs.
Other append paths: `AppendList()` reads a `.fractlist` file whose lines are
`"<file>.fract  [STILL|KEYFRAME|FLIGHT]"`; `AppendFolder()` adds every `.fract` in a folder; the dock
also offers "add current settings", "add from file", move up/down (`SwapQueueItem`), change a row's
type (`UpdateQueueItemType`), and remove.

The queue list is persisted to `queueListFileName` and both the list file and the folder are watched
with `QFileSystemWatcher`. `AddOrphanedFilesToList()` / `RemoveOrphanedFiles()` reconcile the list
with what is physically in the folder — this is how an external process can drop `.fract` files into
the queue folder to enqueue them (see "External control").

### Queue execution loop

`cQueue::slotQueueRender()` starts `cRenderQueue` on a worker thread
([`src/render_queue.cpp`](../../mandelbulber2/src/render_queue.cpp)). Its loop:

```cpp
while (!gQueue->stopRequest && !systemData.globalStopRequest) {
    queueItem = gQueue->GetNextFromList();          // empty filename => list exhausted
    ... load queueItem.filename into queue containers ...
    switch (renderType) { case STILL: RenderStill(...); case FLIGHT: RenderFlight(...); case KEYFRAME: RenderKeyframe(...); }
    if (result) gQueue->RemoveQueueItem(queueItem);  // success removes it (resumable)
    else break;
}
```

Because a completed item is removed from the list and the animation renderers **skip frames whose
files already exist** (`CheckWhichFramesAreAlreadyRendered`), an interrupted queue resumes where it
left off. `stopRequest` stops the whole queue; per-frame naming is unchanged (`frame_0000123.<ext>`).

## Command-line batch rendering

`cCommandLineInterface` ([`src/command_line_interface.*`](../../mandelbulber2/src/command_line_interface.cpp))
parses the options and, with `-n`/`--nogui`, runs headless via `cHeadless`. **There is no `--animate`
flag** — the real animation/automation options are:

| Option | Effect |
| --- | --- |
| `-K`, `--keyframe` | render the keyframe animation of the settings file (`handleKeyframe`, requires ≥1 keyframe) |
| `-F`, `--flight` | render the flight animation (`handleFlight`) |
| `-q`, `--queue` | render every item in the common queue (`handleQueue` → `gQueue->slotQueueRender()`) |
| `-s`, `--start N` | first frame to render (`keyframe_first_to_render` / `flight_first_to_render`) |
| `-e`, `--end N` | last frame to render (`..._last_to_render`) |
| `--fpk N` | override `frames_per_keyframe` |
| `-o`, `--output <file/dir>` | image / animation-frame target (folder must already exist) |
| `-f`, `--format FMT` | jpg/png/exr/tiff/jxl/hdr (plus `png16`, `png16alpha` legacy) |
| `-r`, `--res WxH` | override resolution |
| `-O`, `--override K=V[#K2=V2]` | override settings (`fractalN_KEY=V` for fractal params) |
| `-L`, `--list` | print every valid parameter key + default (then exit) |
| `settings_file` (positional) | one or many scenes; a list is possible (`--help-input`); `-` reads from stdin |
| `-n`, `--nogui` | run without GUI (implied by `-K/-F/-q/-L/-t/-b` and by the extended-help options `--help-input/--help-examples/--help-opencl`, so they work over SSH without a display; PR #1188) |
| `-g`/`-G` | use first / all OpenCL GPU devices |
| `-T`, `--touch` | re-save a settings file (format migration) |
| `-V`, `--voxel slice|ply` | voxel-volume export |

Example (from the built-in help):

```
mandelbulber2 -n -K -s 200 -e 300 path/to/keyframe_fractal.fract
```

The "render animation" flow reuses the same classes as the GUI: `headless.cpp` constructs a
`cKeyframeAnimation` / `cFlightAnimation` over `gKeyframes` / `gAnimFrames` and calls
`slotRenderKeyframes()` / `slotRenderFlight()`. Output numbering: single images use the `-o` name;
animation frames are `<anim_keyframe_dir|anim_flight_dir>frame_%07d.<ext>`. Re-running the same
command **skips already-rendered frames** (resume), so a crashed batch can simply be re-launched.
Pitfall (verified while building a keyframe flythrough): `-o` does NOT redirect keyframe output —
the frames go to the `anim_keyframe_dir` parameter (from the scene file / user ini), so an old
animation sitting there makes the run print "The animation has already been rendered completely"
and wait on a `purge? y/n` prompt. For scripted test renders either set the parameter in the
`.fract` (`anim_keyframe_dir "/path/to/fresh/dir";`) or override it with
`-O "anim_keyframe_dir=/path/to/fresh/dir"`. The same `-K` flag selects keyframe mode for
`-D`/`--distance-points`, which evaluates the DE with each animation frame applied — a cheap way
to collision-check a camera path before rendering. The interpolated positions themselves can now
be exported headless too: `--export-camera-path <FILE.chan|csv>` (range respects `-s`/`-e`), which
closes the loop save-keyframes → export → `-D` → correct without the GUI dock button or any
spline re-implementation (see [01-keyframes.md](01-keyframes.md)). The whole loop is automated
by the repo tool `mandelbulber2/tools/fractal_flythrough.py` (DE grid + A* + repair + validated
keyframes; documented in `mandelbulber2/tools/README.md`, section (8)). The tool supports
`--waypoints "x,y,z; ..."` (chained route, pins at the exact coordinates, `--wp-nudge` as an
opt-in escape hatch for a stubborn pin), a VISUAL validation margin `--frame-clearance`
(frames hugging the surface below it count as collisions - de-thresh alone renders as a
fly-through on thin folds), and a three-granularity repair: timing-split key insertion with
`--export-camera-path -s/-e` window re-checks, micro-reroute (bracket segments split into
~10 mm sub-chords re-A*-ed on local grids at margin-derived resolution, then densified keys),
and DE-gradient anchor nudging. `--verbose 1/2` exposes the per-decision log
(subprocess timings, route detours, choke boxes, probe candidates).

## Background rendering via the system tray

`cSystemTray` ([`qt/system_tray.*`](../../mandelbulber2/qt/system_tray.cpp)) installs a `QSystemTrayIcon`
whose menu actions are render image, **render animation (keyframes)**, **render flight**, stop, quit,
and toggle notifications. The animation/flight actions emit `notifyRenderKeyframes` /
`notifyRenderFlight` (e.g. `connect(stActionRenderAnimation, SIGNAL(triggered()), this,
SIGNAL(notifyRenderKeyframes()))`), which `cKeyframeAnimation`/`cFlightAnimation` connect to their
render slots (`connect(..., &cSystemTray::notifyRenderKeyframes, this,
&cKeyframeAnimation::slotRenderKeyframes)` in `animation_keyframes.cpp`). `showMessage()` posts tray
balloon notifications (gated by the `system_tray_notify` preference) so progress is visible without the
main window in the foreground, and `checkBusy()` / `isBusy` track render state.

## Parameter scripts (`src/scripts.*`, `qt/script_dialog.*`)

Any parameter can carry a small script that recomputes its value — the scripting **engine is
JavaScript via `QJSEngine`** ([`scripts.cpp`](../../mandelbulber2/src/scripts.cpp)), not a bespoke DSL.
Open it by right-clicking a parameter widget → "Edit script" (`cScriptDialog`), which stores the text
with `cOneParameter::SetScript`.

Evaluation (`cScripts::EvaluateParameter`, run over all parameters by `cScripts::EvaluateAll`):

1. Every single-quoted token `'name'` is replaced with that parameter's current value, then the whole
   expression is evaluated by `QJSEngine` and coerced with `toNumber()`.
2. Bare names get the `main_` prefix; a container-qualified name is `'fractal0_..._name'`. A trailing
   `.x`/`.y`/`.z`/`.w` selects one vector component (`'camera.x'`).
3. Referenced parameters are themselves evaluated recursively (so scripts can chain), and the dialog
   shows the substitution steps and result.
4. A script whose first character is `#` is **disabled** ("Skipping evaluation").

Notes from the code: the result must be numeric; only parameters with a stored script are touched; the
dialog remembers the last 20 referenced parameter names in `script_last_used_parameters`; for
vector/vector4 targets the input is pre-seeded with `x: y: z:` (`w:`) hints. Scripts are also
re-evaluated for the active frame each time the renderer runs, so they can depend on `frame_no`.

Scripts are the lightweight automation path for *value logic* (e.g. oscillate a colour using `frame_no`),
complementing keyframes for time-varying curves.

## Random scene generator

`cRandomizerDialog` ([`qt/randomizer_dialog.*`](../../mandelbulber2/qt/randomizer_dialog.cpp))
auto-generates `numberOfVersions = 12` candidate scenes, previews each as a thumbnail, and lets you
Keep / select / save / "use" a variant, or push good ones into a keyframe animation
(`slotAddToKeyframes` → `gKeyframes->AddAnimatedParameter`).

Randomisation strength (`enimRandomizeStrength`, buttons Slight/Medium/Heavy):

| Strength | Params changed | `randomScale` |
| --- | --- | --- |
| `randomizeSlight` | 1 | 0.1 |
| `randomizeMedium` | n/100 + 2 | 0.5 |
| `randomizeHeavy` | n/10 + 3 | 1.0 |

The RNG is `cRandom` ([`src/random.hpp`](../../mandelbulber2/src/random.hpp)), a **deterministic**
wrapper over the GSL `gsl_rng` (so a scene can be reproduced). The algorithm (`RandomizeParameters`,
`RandomizeDoubleParameter`, ...) perturbs a **within-range** value using each parameter's own
`valueMin`/`valueMax` bounds; non-zero doubles move multiplicatively (`value * 10^r`), angles are
wrapped to `-180..180`, vectors per component, RGB per channel, integers within bounds. Options:
`randomizer_only_floats` (skip booleans), `randomizer_dont_randomize_camera` (skip camera/target),
`randomizer_preview_size` / `randomizer_preview_quality`. `qt/buton_random_settings_from_widget.*`
provides an inline "randomize these parameters" button for other dialogs.

Initialization compares candidates against the scene's sky, so `RefreshReferenceSkyImage()` sets
every `node_XXXX_enabled` to false and renders that empty scene as a reference preview, blocking in
a `while (!IsRendered())` loop. A scene whose objects tree yields no enabled node is therefore
rendered normally and shows the background only - `cRenderJob::Execute()` must not skip it, or the
`fullyRendered` signal never arrives and the randomizer hangs at "Initializing Randomizer" forever
(issue #1177, fixed by PR #1196; regression-covered by the `Test::renderSceneWithoutObjects` unit
test run via `mandelbulber2 -t renderSceneWithoutObjects`).

## Gamepad flight control

`cDockGamepad` ([`qt/dock_gamepad.*`](../../mandelbulber2/qt/dock_gamepad.cpp)) drives live flight
capture using the **Qt Gamepad** module (`QGamepad` / `QGamepadManager`), all guarded by the build
flag `USE_GAMEPAD` (the dock is hidden when unavailable). Devices are enumerated in
`comboBox_gamepad_device`; the whole dock is gated by `groupCheck_gamepad_enabled`. Axis/button mapping
(each calls `.Deadband()` then emits the same `RenderedImage` signals the keyboard/mouse use, which
`cFlightAnimation` listens to):

| Control | Effect | Signal |
| --- | --- | --- |
| Left stick X/Y | look (pitch/yaw), sensitivity 0.5 | `YawAndPitchChanged` |
| Right stick X/Y | strafe (sensitivity 5.0) | `StrafeChanged` |
| Triggers L2/R2 | forward / reverse speed | `SpeedSet` |
| Bumpers L1/R1 | roll | `RotationChanged` |
| Buttons A/B | speed ×1.1 / ×0.9 | `SpeedChanged` |
| Start | pause recording | `Pause` |

## External control

There is **no WebSocket or HTTP control server** in the codebase (no `QWebSocket`/`QHttpServer`
exists). What does exist:

- **NetRender** (TCP sockets, `-S/--server`, `-H/--host`, `-p/--port`, default port 5555) is the real
  distributed-control mechanism: a master streams settings/frames to clients and collects results
  (see [05-rendering/03-netrender.md](../05-rendering/03-netrender.md)).
- **`cResourceHttpProvider`** ([`src/resource_http_provider.*`](../../mandelbulber2/src/resource_http_provider.cpp))
  is **inbound only**: it downloads resources (textures, sounds, settings, gallery files) from HTTP(S)
  URLs and caches them. It is not a control API.
- **File-watch based automation**: the queue's `QFileSystemWatcher` on the queue folder/list means an
  external script can enqueue work by writing `.fract` files, and CLI flags make the whole app
  scriptable; together these are the sanctioned "automation from outside" surface.

## See also

- [01-keyframes.md](01-keyframes.md) and [02-flights.md](02-flights.md)
- [03-audio.md](03-audio.md) — audio-reactive parameters
- [05-rendering/03-netrender.md](../05-rendering/03-netrender.md)
- [02-parameters-and-files/02-fract-file-format.md](../02-parameters-and-files/02-fract-file-format.md)
- [09-interface/02-docks.md](../09-interface/02-docks.md) and [09-interface/01-main-window.md](../09-interface/01-main-window.md)
