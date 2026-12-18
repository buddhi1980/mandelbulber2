# Code architecture

Mandelbulber is a single Qt6 application whose code is split by *role* rather than by
library: a large flat `src/` tree holds the rendering engine, the fractal math and most of
the logic (including the main window class), `qt/` holds the Qt widget classes built from
`.ui` files, `opencl/` and `formula/` hold the GPU sources and the data-driven formula
library, and `deploy/` packages the runtime assets. The same algorithm is usually
implemented twice — once in C++ for the CPU engine, once in OpenCL for the GPU engine — so
reading the codebase means following each feature through both twins.

## Top-level module map

| Path | Contents |
| --- | --- |
| `mandelbulber2/src/` | ~309 flat files: engine, fractal math, parameters, settings, animation, netrender, OpenCL host code, **and** the `RenderWindow` main window (`render_window*.cpp` live here, the `.ui` is in `qt/`) |
| `mandelbulber2/qt/` | ~223 files: docks, dialogs and custom widgets (`dock_*.cpp`, `*_dialog.cpp`, `my_*.h`), `.ui` forms and generated `ui_*.h`, icons (`icons.qrc`) |
| `mandelbulber2/opencl/` | OpenCL headers (`*_cl.h/.hpp` — GPU mirrors of the C++ structs) and `opencl/engines/*.cl` kernel sources (distance engine, shaders, engines: fast/limited/full/slicer) |
| `mandelbulber2/formula/` | formula library: `definition/` — one C++ file per formula + registry (`all_fractal_list*`); `opencl/` — GPU counterpart `.cl` per formula; `ui/` — per-formula UI `.ui` panels; `img/`, `mb3dFormulas/`, `mb3dTemporaryFormulas/` — Mandelbulb3D-converted formulas |
| `mandelbulber2/deploy/` | packaged assets: `share/mandelbulber2/{examples,materials,textures,sounds,toolbar,icons,data,scripts}`, `doc/` (HTML manual + PDF), `linux/` desktop entries |
| `mandelbulber2/language/` | Qt translations `*.ts`/`*.qm` (app + per-formula `formula_*.ts`) |
| `qmake/`, `cmake/`, `msvc/`, `mac/` | the three build systems and platform packaging |
| `gpt/` (inside `mandelbulber2/`) | developer scratch area: `cross_ref.txt` symbol index, ad-hoc `.fract` test files, notes — not program data |
| `gpt_tools/` (repo root) | Python tooling for tooltips, translations, UI inventory |
| `third-party/stb` | vendored `stb_image.h`; `extlib/` (repo root) holds prebuilt Windows/macOS libs |

## Rendering subsystem

- **cRenderJob** (`src/render_job.*`) — the unit of work. Constructed with parameter
  containers, a `cImage`, resolution-reduce factor and a stop-request pointer;
  `Init(mode, cRenderingConfiguration)` builds the scene snapshot (`sParamRender`,
  `sRenderData`, textures, materials, object-tree nodes, stereo eye setup, netrender init);
  `Execute()` runs the actual render — either `RenderFractalWithOpenCl()` or the CPU
  `cRenderer`, followed by optional SSAO/DoF/HDR passes. Modes: `still`, `keyframeAnim`,
  `flightAnim`, `flightAnimRecord`.
- **cRenderer** (`src/render_image.hpp/.cpp`) — CPU line renderer: spawns
  `GetNumberOfThreads()` `QThread`s, each with a **cRenderWorker**, all sharing one
  **cScheduler**; collects finished lines, updates the image during rendering, feeds
  netrender clients, triggers post passes.
- **cRenderWorker** (`src/render_worker.hpp/.cpp`) — per-thread ray marching worker:
  computes distance via the fractal pipeline, normals, and executes the CPU shaders
  (declares `sShaderInputData`, the per-pixel shader context).
- **cScheduler** (`src/scheduler.hpp/.cpp`) — thread-safe distribution of screen lines
  (progressive passes, gap finding, done-line bookkeeping shared with netrender).
- **cImage** (`src/cimage.hpp`) — the framebuffer: color buffers in 8/16/32-bit variants,
  z-buffer, alpha/opacity, plus optional normal/shadow/world/GI buffers described by
  `sImageOptional`; `sAllImageData` bundles one pixel's full channel set for exchange.
- **sRenderData** (`src/render_data.hpp`) — everything a render pass needs beyond
  parameters: screen region, textures (`sTextures`), `cLights`, materials, object data,
  `cStereo`, object-tree `sNodeDataForRendering` list, hybrid sequences, statistics,
  stop-request.
- **cRenderingConfiguration** (`src/rendering_configuration.*`) — job flags: thread count,
  netrender usage, progressive on/off, refresh on/off, nebula mode.
- Supporting: `cProgressText`, `cStatistics`, `sRenderedTileData` (tile updates for
  OpenCL/netrender), `cRenderQueue`/`cQueue` (batch queue), `cVoxelExport`, `cMeshExport`.

## Fractal math subsystem

- **sParamRender** (`src/fractparams.hpp/.cpp`) — the flat, render-ready snapshot of the
  whole scene, built from `cParameterContainer`/`cFractalContainer`; its field names
  deliberately mirror the OpenCL struct in `opencl/fractparams_cl.hpp`.
- **sFractal** (`src/fractal.h`) — container of one formula's iteration parameters;
  filled by `fractparams`/`compute_fractal` and consumed by every formula implementation.
- **cHybridFractalSequences** (`src/hybrid_fractal_sequences.*`) — parses the hybrid
  formula-sequence strings (fusions, `formula(...)` sequences, `if` expressions) shared by
  CPU and GPU.
- **compute_fractal / cCalculateDistance** (`src/compute_fractal.*`,
  `src/calculate_distance.*`) — the DE core: `sFractalIn`/`sFractalOut` around the formula
  iteration, `CalculateDistanceFromObjectsTree()` walks object-tree leaves, applies the
  world-to-local transform and repeat, combines distances (min/max/smooth, booleans).
- **morph.cpp / nine_fractals.cpp** — legacy DE helpers still referenced by some
  formulas; **fractal_coloring.cpp** — iteration/sequence-based coloring.
- **formula/definition/*.cpp** — ~480 `cAbstractFractal` subclasses registered by
  `DefineFractalList(&newFractalList)` (`all_fractal_list.cpp`); each provides CPU DE code
  plus parameter definitions. GPU twins in `formula/opencl/*.cl` are compiled at runtime.

## Objects subsystem

- **cObjectsTree** (`src/objects_tree.*`) — builds the node map from
  `node_XXXX_*` parameters; `sNodeData` (raw), `sNodeDataForRendering` (with accumulated
  `worldToLocalMatrix`, `absScale`, matrices for rendering), `sNodeListItem` (UI listings);
  `GetNodeDataListForRendering()` accumulates hierarchy transforms and produces the render-ready node list.
- **cObjectsTreeMigrator** (`src/objects_tree_migrator.*`) — converts pre-2.35 flat scene
  layouts into tree nodes during file load.
- **cObjectData** (`src/object_data.hpp`) — per-object render data (formula id, transforms,
  material reference); **cPrimitives** (`src/primitives.*`, `src/primitive.*`) — SDF
  primitives; **cMaterial** (`src/material.h`) — material parameter block;
  **cTexture/cTextureCache** (`src/texture.*`, `src/texture_cache.h`) — bitmap textures with
  an LRU cache; **cLights** (`src/lights.*`) — light-source list.

## Shaders and post effects (CPU twins of opencl/engines/shader_*.cl)

`src/shader_*.cpp`: surface color/palette, ambient occlusion + fast AO (+ standalone
`render_ssao`/`ssao_worker`), global illumination, specular highlight (+combined), aux
lights/shadows, fake lights, background, env mapping, clouds opacity, distance fog,
iteration opacity, volumetric (nebula/clouds/fog), iridescence, normal map, roughness
texture, perlin noise, calculate normals, object SDF. `dof.cpp` implements Monte-Carlo DoF;
`denoiser.cpp`, `hdr_blur`, `chromatic_aberration` finish the post chain.

## OpenCL subsystem (host side in src/, device side in opencl/)

- **cGlobalOpenCl** (`src/opencl_global.*`, global `gOpenCl`) — owns platform/device setup
  and all engine instances.
- **cOpenClHardware / cOpenClContext / cOpenClDevice / cOpenClKernel**
  (`src/opencl_hardware.*`, `opencl_context.*`, `opencl_device.*`, `opencl_kernel.*`) —
  device enumeration/persistence, context, program/kernel wrappers.
- **cOpenClEngine** base (`src/opencl_engine.*`) and engines:
  `cOpenClEngineRenderFractal` (modes none/fast/limited/full, `opencl_mode` parameter;
  drives `cOpenClWorkerThread`, `cOpenClScheduler`, `cOpenCLWorkerOutputQueue` for tiled
  concurrent rendering), `...RenderSSAO`, `...RenderDOF` (+ phase1/phase2),
  `...RenderNebula`, `...RenderPostFilter`.
- Device-side structs mirror the CPU ones: `opencl/fractparams_cl.hpp`,
  `render_data_cl.hpp`, `node_data_cl.h`, `object_data_cl.h`, `shader_input_data_cl.h`...
  The merged kernel for a scene is assembled at runtime (error output:
  `~/.mandelbulber/openclKernelCombined.cl`).

## UI subsystem

- **cInterface** (`src/interface.*`) — the central non-widget façade: owns `mainWindow`
  (`RenderWindow*`), `mainImage` (`cImage`), `renderedImage`, `headless`, undo, animation
  helpers; exposes `StartRender()`, `StopRender()`, `SynchronizeInterface()`, file/settings
  commands, materials UI hooks. Global pointer `gMainInterface`.
- **RenderWindow** (`src/render_window.hpp/.cpp`, implementation split into
  `render_window_menu.cpp`, `render_window_buttons.cpp`, `render_window_slots.cpp`; form
  `qt/render_window.ui`) — the `QMainWindow`: menus, toolbar, dock area, status/progress
  widgets, key/mouse event handling, about 80+ slots (`slotMenu*`, `slotButton*`,
  `slotUpdate*`).
- **Docks** (`qt/dock_*`): navigation, fractal (formula params), effects (lighting & post),
  animation, statistics, queue, rendering engine (OpenCL/netrender config), image
  adjustments, measurements, gamepad. **Dialogs** (`qt/*_dialog.*`, editors): preferences,
  material editor/manager, light editor/sources manager, objects tree widget, primitives
  manager, randomizer, script dialog, settings browser/cleaner, mesh/voxel export dialogs,
  custom formula editor, gradients editor, image save dialog, navigator window, detached
  windows. **Custom widgets**: `my_*` (group boxes with enable checkboxes, combo boxes,
  spin boxes, log sliders), `file_select_widget`, `gradient_edit_widget`,
  `material_selector`, `RenderedImage`/`RenderedImageWidget`, `PlayerWidget`, `cSystemTray`.
- **cManipulations** (`src/manipulations.*`) — maps mouse/keyboard/gamepad to camera
  changes and triggers re-renders; **cAutomatedWidgets** (`src/automated_widgets.*`) —
  connects every slider/spin/dial/checkbox pair in a window by naming convention so widgets
  update each other and write parameters live; **cUndo** (`src/undo.*`) — parameter
  snapshots and `.autosave.fract` recovery.

## Parameter system

- **cParameterContainer** (`src/parameters.hpp`) — a named container of **cOneParameter**
  (`src/one_parameter.hpp`: value, type, min/max, morph type, `enumParameterType` =
  `paramStandard` / `paramApp` / `paramOnlyForNet` ...). Globals: `gPar` (main scene) and
  **cFractalContainer** `gParFractal` = vector of per-fractal containers.
- **initparameters.cpp** — `InitParams()`, `InitFractalParams()`, `InitNodeParams()` declare
  every known parameter with default, range, morph and type (~2100 lines, `par->addParam(...)`).
- **synchronize_interface.cpp** — `qInterface::widgetProperties` derives the parameter name
  from each widget's `objectName` (a trailing char selects a vector component, e.g.
  `camera_x`); `SynchronizeInterface(par, parFractal, read|write)` moves values between all
  widgets and the containers in both directions.
- **cSettings** (`src/settings.hpp`) — serializes containers (+animation/keyframes) to text
  in four formats: `formatFullText` (.fract files), `formatCondensedText` (hashes, net
  payloads), `formatAppSettings` (INI), `formatNetRender`; `Compatibility*()` handle old
  names/values; `src/settings_compatibility.cpp`, `src/old_settings.*` and
  `src/mandelbulb3d_settings.*` handle v1.x/MB3D imports.

## Animation subsystem

- **cAnimationFrames** (`src/animation_frames.*`) — key-value frame store with per-parameter
  morph types (basis for both animation kinds); **cKeyframes** derives from it.
- **cKeyframeAnimation** / **cKeyframeRenderThread** (`src/animation_keyframes.*`) — renders
  interpolated sub-frames (with path validation); **cFlightAnimation** /
  **cFligtAnimRenderThread** (`src/animation_flight.*`) — records interactive camera flight.
- **cAnimationRenderTimes** (`src/animation_render_times.*`) — per-frame time measurements;
  **cAudioTrack / cAudioTrackCollection / audio_fft_data** — WAV tracks (`USE_SNDFILE`)
  driving animation parameters; **src/automated_widgets + randomizer** cover the automation
  features; **cScripts** (QJSEngine) evaluates per-parameter JavaScript expressions.

## Networking (netrender)

- **cNetRender** (`src/netrender.*`, global `gNetRender`) — façade deciding server vs client
  role, status machine, line scheduling, client bookkeeping, animation file confirmation.
- **cNetRenderServer / CNetRenderClient** (`src/netrender_server.*`,
  `src/netrender_client.*`) — TCP protocol endpoints (Qt Network); commands, settings
  distribution, todo-list and done-lines exchange.
- **cNetRenderTransport** (`src/netrender_transport.*`) — message framing;
  **cNetRenderFileSender / cNetRenderFileReceiver** — animation frame file transfer; the
  server stores received files under its netrender folder.

## System / files layer

- **system.hpp** — version macros and platform defines; **system_data.cpp** (`sSystem
  systemData`) — runtime state (paths to last settings/image, no-GUI flag, CPU count,
  language, terminal size, ANSI color); **system_directories.cpp** (`systemDirectories`) —
  all user/shared folders (`~/.mandelbulber/...`, queue, openclCache, customFormulas, undo).
- **files.cpp/.h** — path resolution helpers (`$SHARED_DIR` expansion, texture/doc/sound
  lookup across install layouts). Note: there is no `cFileHelper` class in the current
  tree — those helpers are free functions.
- **file_image.cpp** — `ImageFileSave` factory + per-format savers (PNG/JPEG/EXR/TIFF/JXL/
  HDR, optional channel exports); **file_mesh.cpp** — PLY writer; **write_log.cpp** — log
  file and `qDebug` redirection; **error_message.cpp** — unified message box / stderr sink;
  **regression_test.cpp, test.cpp, benchmark** — CLI self-tests; **main.cpp** — wiring below.

## Startup data flow

`main()` (`src/main.cpp`) performs, in order:

1. `QCoreApplication` + `InitSystem()` (version banner, CPU count, log file, data/shared
   directories, language list, unambiguous number locale via `UnambiguousNumberLocale()`)
   → `UpdateLanguage()` → **cCommandLineInterface** is always
   constructed to parse `--help/--version/--nogui` early (a single settings-file argument
   just preloads the scene; multiple files, a `.fractlist` or a folder turn the run into a
   headless queue render, as do `-t`, `-b` and the `--regression-*` options).
2. Depending on `isNoGUI()`: keep the plain core app, or delete it and create `QApplication`;
   register queued-connection metatypes (`cStatistics`, `sRenderedTileData`, containers...).
3. Allocate `cInterface` (`gMainInterface`, which creates `RenderWindow` etc.), then
   `CreateDefaultFolders()` (copies default settings, example OpenCL formulas, palettes).
4. Create global containers `gPar`/`gParFractal`, `gAnimFrames`, `gKeyframes`; fill defaults
   via `InitParams()` / `InitFractalParams()` / `InitNodeParams()`; register formulas via
   `DefineFractalList(&newFractalList)`; create `cNetRender`.
5. Load the INI (`systemData.GetIniFile()`, e.g. `mandelbulber_235.ini`) through
   `cSettings::LoadFromFile` + `Decode`; set texture-cache size; update default paths, UI
   style/skin/language; `USE_OPENCL`: `gOpenCl->InitPlatfromAndDevices()`.
6. `commandLineInterface.ReadCLI()` — merges CLI into `gPar` (format, resolution, overrides,
   netrender role, queue, GPU choice, tests/regression exits);
   `ProcessCLI()` — in headless mode dispatches `cHeadless::RenderStillImage /
   RenderFlightAnimation / RenderKeyframeAnimation / RenderQueue / RenderVoxel` and exits.
7. GUI mode: `ShowUi()`, create `cFlightAnimation`/`cKeyframeAnimation`/`cQueue`, connect
   progress/statistics signals, `SynchronizeInterface(..., write)` to paint values into
   widgets, autosave recovery or default scene, periodic refresh, undo stack, toolbar;
   finally `gApplication->exec()`.

Render job lifecycle afterwards: widget edits update `gPar`/`gParFractal` through the
automated widgets; `cInterface::StartRender()` → `SynchronizeInterface(read)` → new
`cRenderJob(gPar, gParFractal, mainImage, ...)` → `Init()` (builds `sParamRender` +
`sRenderData`; OpenCL enabled? → engine with tiled workers, else `cRenderer` spawns
`cRenderWorker` threads sharing `cScheduler`) → per-line/tile signals update
`RenderedImage` and statistics → post passes (SSAO, DoF, adjustments) → `finished` → user
menu (`slotMenuSaveImage*`) or headless code calls `ImageFileSave`.

## UI ↔ parameters ↔ engines synchronization

Three contracts keep the layers consistent:

1. **Name-based binding** — every bound widget's `objectName` encodes a parameter name
   (`qInterface::widgetProperties` parses it; trailing `x/y/z/w` chars address vector
   components). `cInterface::SynchronizeInterface()` walks the widget tree and reads or
   writes all containers; `cAutomatedWidgets` mirrors slider↔spinbox pairs and writes
   parameters on change so navigation is immediate. `gInterfaceReadyForSynchronization`
   guards early updates; auto-refresh compares a `cSettings` hash to skip no-op renders.
2. **Snapshot at job start** — a render never reads containers afterwards: `sParamRender`
   and `sRenderData` (plus the CPU formula containers and the `_cl` structs uploaded to GPU
   buffers) freeze the scene for the job's lifetime, which is also what netrender ships to
   clients and undo restores between edits.
3. **Dual implementation** — CPU structs and OpenCL structs are field-for-field mirrors
   (`fractparams.hpp` ↔ `fractparams_cl.hpp`, `objects_tree` matrices ↔ `node_data_cl.h`,
   `sShaderInputData` ↔ `shader_input_data_cl.h`), so changes must be applied in both trees.

## See also

- [What is Mandelbulber](01-what-is-mandelbulber.md)
- [CPU and OpenCL engines](03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md)
- [Main window](../09-interface/01-main-window.md)
- [Object tree](../04-objects/01-object-tree.md)
