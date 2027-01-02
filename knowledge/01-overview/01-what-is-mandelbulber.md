# What is Mandelbulber

Mandelbulber is a free (GPLv3), cross-platform 3D fractal renderer and explorer. Its own
command-line description summarizes the goal: *"Mandelbulber is an easy to use, handy
application designed to help you render 3D Mandelbrot fractals called Mandelbulb and some
other kind of 3D fractals like Mandelbox, Bulbbox, Juliabulb, Menger Sponge"*
(`src/command_line_interface.cpp`). Instead of polygon meshes, surfaces are defined
implicitly by **distance estimators** (DE): for any point in space the program evaluates an
iterative fractal formula that returns the approximate distance to the nearest surface. Rays
are traced through this field with **ray marching** (the step-size loop and binary-search
refinement live in `src/render_worker.cpp` and, for the GPU, in
`opencl/engines/ray_recursion.cl` and `opencl/engines/distance_engine.cl`). The result is a
fully shaded raster image plus optional auxiliary channels (normals, positions, shadows,
global illumination), which makes it possible to produce still pictures, animations, stereo
pairs and even exported geometry from purely mathematical definitions.

The current version is **2.36-dev**, defined in `src/system.hpp`
(`MANDELBULBER_VERSION 2.36` / `MANDELBULBER_VERSION_STRING "2.36-dev"`) and mirrored in
`qmake/common.pri` (`VERSION = 2.36`) and `msvc/mandelbulber2.rc`. The `-dev` suffix is dropped
only at release time (see the `release: bump version to 2.35` commit); release also bumps the
OpenCL engine defines (`opencl/engines/*.cl`, forcing kernel recompilation), `Setup.iss`, the
win64 `.pro`, the metainfo AppRelease entry and NEWS. The numeric `MANDELBULBER_VERSION` is what
settings files get as their `# version` header and what the file-version compatibility checks
compare against, so `.fract` files written during a development cycle already stamp the plain
release number (e.g. `2.36`).

## What the program produces

- **Still images** — saved through `ImageFileSave` (`src/file_image.hpp`) in JPEG, PNG,
  16-bit PNG (with optional alpha), OpenEXR, TIFF, JPEG XL and Radiance HDR (the image-type
  list `{"png","jpg","exr","tiff","jxl","hdr"}` is built in `src/initparameters.cpp`; HDR
  channels and denoise-free buffers are tracked per image in `sImageOptional`,
  `src/cimage.hpp`).
- **Animations** — frame sequences from two animation engines: keyframe animation
  (`cKeyframeAnimation`) and real-time flight recording (`cFlightAnimation`); frames are
  written as images, and video creation is left to external tools (no ffmpeg dependency is
  referenced in the sources).
- **Stereo / VR images** — side-by-side, top-bottom, anaglyph red-cyan and single-eye
  modes (`cStereo`, `src/stereo.h`; parameters `stereo_enabled`, `stereo_mode`,
  `stereo_eye_distance`, `stereo_infinite_correction`).
- **Mesh and voxel exports** — PLY mesh export (`cMeshExport`, `src/file_mesh.hpp` supports
  only `MESH_FILE_TYPE_PLY`), voxel volume export as PNG slice stacks or PLY
  (`cVoxelExport`, `src/voxel_export.hpp`), and displacement maps (`src/displacement_map.cpp`).
- **.fract settings files** — the complete scene (parameters, keyframes, animation) is
  text-serializable by `cSettings` (`src/settings.hpp`), including clipboard exchange and
  netrender payloads.

## Feature panorama

- **Formula library** — nearly 500 fractal formulas are registered in the
  `enumFractalFormula` enum (`formula/definition/all_fractal_list_enums.hpp`, ~480 entries)
  with a CPU C++ implementation in `formula/definition/*.cpp` (467 files, one class derived
  from `cAbstractFractal` each), a GPU implementation in `formula/opencl/*.cl` (466 files)
  and a per-formula UI panel in `formula/ui/*.ui` (475 files). Mandelbulb/Mandelbox families,
  4D formulas, IFS/DIFS, collatz, Benesi, box-fold, hybrid and many others.
- **Object tree** — a scene graph (`cObjectsTree`, `src/objects_tree.h`) of nodes carrying
  transforms (position/rotation/scale/repeat), per-node formulas, primitives and boolean
  groups; each leaf can have its own material and detail multiplier. Legacy flat fractal
  configurations are migrated into the tree by `objects_tree_migrator`.
- **Primitives** — planes, water surface, spheres, boxes, rectangles, circles, cones,
  cylinders, toruses, prisms, ellipsoids (`fractal::enumObjectType`, `src/object_types.hpp`),
  managed by `src/primitives.cpp` and the `qt/primitives_manager` dialog.
- **Materials** — per-material shading properties (color, diffuse/specular/reflectivity,
  emissive, transmission, bump, fresnel, iridescence, etc.) in `cMaterial`
  (`src/material.h`); 19 example presets ship as `.fract` fragments in
  `deploy/share/mandelbulber2/materials/`, edited through `qt/material_editor`.
- **Textures** — user bitmaps (2D mapping, 3D stripes, bump, displacement, normal-mapping,
  environment maps) loaded through `cTexture` / `cTextureCache` (`src/texture.hpp`,
  `src/texture_cache.h`); shipped palettes and textures in `deploy/share/mandelbulber2/textures`.
- **Shading effects** — implemented twice (CPU `src/shader_*.cpp` and GPU
  `opencl/engines/shader_*.cl`): ambient occlusion (classic + SSAO worker), global
  illumination, Monte-Carlo and classic depth-of-field, volumetric fog/clouds/nebula,
  glow, background gradients and texture sky, fake lights, env mapping, iteration-based
  coloring, orbit traps, normal perturbation and perlin noise. A denoiser (`src/denoiser.cpp`)
  cleans noisy GI/DoF passes.
- **Animation & automation** — keyframe tables with Akima/linear interpolation
  (`cKeyframes` / `cAnimationFrames`, `src/keyframes.hpp`), flight animation with
  audio-reactive parameters (`cAudioTrack`, `src/audio_track.h`, FFT input via
  `src/audio_fft_data.cpp`), adaptive frame render times (`src/animation_render_times.cpp`),
  a randomizer dialog, a render **queue** (`cQueue`, `src/queue.hpp`) and a JavaScript
  (QJSEngine) scripting facility for parameter expressions (`cScripts`, `src/scripts.cpp`,
  `qt/script_dialog`).
- **Net render** — a built-in server/client mode splits the image into lines distributed
  over LAN workers (`cNetRender`, `src/netrender.*` and `netrender_client/server/transport`);
  default port 5555.
- **Custom formulas** — the user can enter OpenCL source for a formula in
  `qt/custom_formula_editor` (stored under `~/.mandelbulber/customFormulas`), and legacy
  Mandelbulb3D `.asm`-derived formulas live in `formula/mb3dFormulas` and
  `formula/mb3dTemporaryFormulas`.
- **Gamepad support** — optional Qt6 Gamepad module (`USE_GAMEPAD`) drives the navigation
  dock (`qt/dock_gamepad`).
- **Internationalization** — translations for en, pl, de, it, nl, es, fr (+ formula texts)
  in `language/*.ts`, listed in `qmake/common.pri`; `systemData.supportedLanguages` also
  registers zh_CN (`src/system.cpp`).
- **Dual rendering engines** — CPU (multithreaded, OpenMP) and OpenCL (fast / limited /
  full / slicer kernel variants compiled at runtime) produce statistically identical
  output; see [CPU and OpenCL engines](03-cpu-and-opencl-engines.md).

## Platforms and building

Supported platforms: **Linux**, **Windows (win64)** and **macOS** (Intel and Apple
silicon). The project offers three build systems:

- **qmake** (primary): the `.pro` files in `qmake/` all `include(common.pri)`:
  - `mandelbulber-opencl.pro` — release build with `CONFIG += opencl` (the usual one);
  - `mandelbulber-opencl-no-installer.pro` — same, without installer targets (used for
    `lupdate` and local builds);
  - `mandelbulber.pro` — build without OpenCL;
  - `mandelbulber-opencl-win64.pro` — cross/native Windows build, pulls OpenCL SDK from
    `../extlib/opencl`;
  - `mandelbulber-opencl-mac.pro` / `mandelbulber-opencl-m1.pro` — macOS variants
    (`macos.pri`, Homebrew or `CONFIG+=macdeps` static deps built by `mac/build_deps.sh`);
    the application bundle is described **without a hand-written `Info.plist`** (the repository
    contains no `.plist` at all): `qmake/macos.pri` sets `CONFIG += app_bundle` and copies
    `formula/`, `opencl/` and the `deploy/share/mandelbulber2/*` data trees into
    `Contents/Resources` via `QMAKE_BUNDLE_DATA`, while `qmake/common.pri` supplies the identity -
    `VERSION = 2.36`, `QMAKE_FULL_VERSION = 2.36` and `QMAKE_TARGET_BUNDLE_PREFIX = com.mandelbulber`
    (L28-L30), plus `macx:ICON = $$ROOT/mac/mandelbulber2.icns` (L168). Qt's own
    `Info.plist.app` template maps those to `CFBundleShortVersionString`, `CFBundleVersion` and
    `CFBundleIdentifier` (`com.mandelbulber.mandelbulber2`), which is how the old complaint about
    missing version numbers in the macOS bundle (issue #887) got resolved; the code reads the data
    back from the bundle through the `SHARED_DIR_IS_APP_DIR` path (`src/system.cpp`).
    `mac/build_package.sh` signs the packed bundle ad hoc (`macdeployqt -codesign=-`) and checks it
    with `codesign --verify`; everything has to be inside `Contents` for that. **Not** covered:
    signing with a Developer ID and notarization, so Gatekeeper still asks the user to confirm the
    first start of a downloaded copy.
  - `debug.pro` / `debug-opencl.pro` — debug configurations.
  A typical Linux build: `qmake ../qmake/mandelbulber-opencl.pro && make -j`.
- **CMake** — `cmake/CMakeLists.txt` requires Qt6 (C++17) and PNG/GSL/LZO; optional
  packages found via `find_package`/`pkg_check_modules`: OpenCL, TIFF, OpenEXR, libjxl,
  libsndfile.
- **MSVC** — `msvc/mandelbulber2.sln` + `.vcxproj`, NuGet `packages.config`, Inno Setup
  installer scripts (`msvc/Setup.iss`, also `qmake/Setup.iss`).

**External dependencies** (from `qmake/common.pri`):

| Dependency | Status | Used for |
| --- | --- | --- |
| Qt6: core, gui, widgets, network, uitools, testlib, multimedia, qml, concurrent | required | UI, threading, audio, QUiLoader `.ui` loading |
| Qt6 gamepad (+ svg on mac) | optional (`USE_GAMEPAD`) | gamepad navigation |
| libpng, GSL (`-lgsl -lgslcblas`), lzo2, OpenMP | required (unix) | PNG output, math, `.fract` compression, CPU parallelism |
| OpenCL (`-lOpenCL` / framework) | optional (`USE_OPENCL`) | GPU rendering |
| OpenEXR | optional (`USE_EXR`) | `.exr` images |
| libjxl / libjxl_threads | optional (`USE_JXL`) | JPEG XL images |
| libtiff | optional (`USE_TIFF`) | TIFF images |
| libsndfile | optional (`USE_SNDFILE`) | WAV files for audio animation |
| stb_image.h | vendored in `third-party/stb` | reading palette/aux images |
| `extlib/` (repo root) | Windows/macOS packaging | prebuilt gsl, lzo, opencl, openexr, png, sndfile, tiff, zlib |

## Runtime modes

`src/main.cpp` creates a `QCoreApplication` first; if the user passed `--nogui` (or a
settings file in a way that forces headless behavior) the application keeps the core
application object and `cHeadless` (`src/headless.*`) performs the work without any window.
Otherwise a full `QApplication` with `cInterface` + `RenderWindow` is started.

Real options of `mandelbulber2 --help` (from `src/command_line_interface.cpp`):

| Option | Meaning |
| --- | --- |
| `-n, --nogui` | render without GUI |
| `-o, --output F` | output file / folder (must exist) |
| `-f, --format` | jpg (default), png, exr, tiff, jxl, hdr, png16, png16alpha |
| `-r, --res WxH` | override image resolution |
| `-O, --override KEY=VALUE` | override parameters (`#`-separated; `fractal<N>_KEY` for formula params) |
| `-K, --keyframe` / `-F, --flight` | render keyframe / flight animation |
| `-s, --start N` / `-e, --end N` / `--fpk N` | frame range and frames-per-keyframe |
| `-q, --queue` | render everything from the queue |
| `-S, --server` / `-H, --host ADDR` / `-p, --port N` | netrender server / client (default port 5555) |
| `-g, --gpu` / `-G, --gpuall` | select first / all OpenCL GPU devices |
| `-V, --voxel slice\|ply` | voxel export instead of image |
| `-D, --distance-points F` | compute estimated surface distances for CSV points (input `x;y;z;[frame]`, CSV out; `-K`/`-F` select animation mode) |
| `--export-camera-path F` | export the interpolated keyframe camera of every animation frame to `.chan`/`.csv` (columns `frame x y z yaw pitch roll vfov`; headless equivalent of the dock's "Export camera path..." button; range via `-s`/`-e`) |
| `-T, --touch` | re-save (upgrade) a settings file |
| `-L, --list` | print all parameter keys with defaults |
| `-X, --never-delete`, `-C, --no-cli-color`, `--stats`, `--logfilepath F` | headless behavior helpers |
| `-t, --test`, `-b, --benchmark [N]` | built-in test cases / benchmarks |
| `--regression-render F`, `--regression-compare BEFORE`, `--regression-shard K/N`, `--regression-once`, `--regression-scenes FILE`, `--regression-list` | statistical image regression tooling for CI |
| `--help-input`, `--help-examples`, `--help-opencl` | extended help (input lists, example commands, OpenCL device selection); handled headless, no `$DISPLAY` needed (since PR #1188) |
| `settings_file` (positional) | `.fract` to load; several files, a folder or a `.fractlist` switch the run to headless queue rendering; `-` reads the whole settings text from stdin |

Example headless OpenCL render:
`./mandelbulber2 -n -g -r 128x128 deploy/share/mandelbulber2/examples/box_fold_bulb_pow2_001.fract`.
`-O "opencl_mode=0"` forces the CPU engine.

## Configuration and data directories

`InitSystem()` (`src/system.cpp`) and `systemDirectories` (`src/system_directories.hpp`)
establish the layout:

- **Program data (shared, read-mostly)** — `systemDirectories.sharedDir`: compiled-in
  `SHARED_DIR` when set, otherwise `/usr/share/mandelbulber2` (+ `/usr/share/doc/mandelbulber2`
  for the manual). Contains `formula/`, `opencl/`, `language/`, `examples/`, `materials/`,
  `textures/`, `sounds/`, `toolbar/`, `data/`, `icons/`. In this development tree those
  paths are **symlinks into the git checkout**, so repo edits are live without `make install`.
- **User data directory** — hidden: `~/.mandelbulber` on Linux (`<home>/mandelbulber` on
  Windows/macOS); public variant `<home>/mandelbulber` is used after the "upgraded" flag is
  set. Subfolders (some created on demand): `settings`, `images`, `slices`, `materials`,
  `animation`, `gradients`, `history`, `textures`, plus queue, toolbar, httpCache,
  customWindowState, thumbnails, netrender, openclTemp, customFormulas, openclCache and
  undo data.
- **Application settings (INI)** — `systemData.GetIniFile()` resolves
  `mandelbulber_<version*100>.ini` (e.g. `mandelbulber_235.ini`) inside the data directory,
  automatically migrating the content of any older `mandelbulber_NNN.ini` (`src/system_data.cpp`).
  It stores `paramApp`-class preferences (UI skin, paths, netrender state ...).
- **Per-scene autosave** — `.autosave.fract`, recent list `files.recent`, queue
  `queue.fractlist`, resolution presets — all inside the hidden data directory.
- **Log file** — `~/.mandelbulber_log.txt` on Unix (`mandelbulber_log.txt` on Windows),
  overridable with `--logfilepath`; verbosity comes from the `logging_verbosity` parameter
  (default 1), except during startup: `InitSystem()` sets it to 3 right after (re)creating the
  log file so its own level 1-2 messages (version, CPU count, data directories, the chosen
  decimal point and the ambiguous-locale fallback warning) are recorded before the parameter
  is applied.
- **OpenCL kernel debugging** — the merged kernel source is written to
  `~/.mandelbulber/openclKernelCombined.cl` for line-accurate compiler errors.

## See also

- [Code architecture](02-code-architecture.md) — how the modules and classes fit together.
- [CPU and OpenCL engines](03-cpu-and-opencl-engines.md) — the dual implementation strategy.
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [.fract file format](../02-parameters-and-files/02-fract-file-format.md)
- [Net render](../05-rendering/03-netrender.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md)
