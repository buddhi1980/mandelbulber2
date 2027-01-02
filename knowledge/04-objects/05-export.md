# Exporting Geometry and Data

Beyond images, Mandelbulber can export the scene's implicit surface in two representations:
**triangle meshes** (PLY, via marching cubes) and **voxel layers** (PNG image sequences). Both
re-sample the same distance function used for rendering — the full objects tree
([object tree](01-object-tree.md)) — and both can run on CPU (OpenMP) or on the GPU through a
dedicated OpenCL engine mode. A third, CLI-only exporter evaluates that distance function at
arbitrary points given in a CSV file (`-D`/`--distance-points`, see below).

| Area | Files |
| --- | --- |
| Mesh export | `src/mesh_export.hpp/.cpp` (`cMeshExport`) |
| Surface extraction | `src/marchingcubes.h/.cpp` (`MarchingCubes`) |
| Mesh file writer | `src/file_mesh.hpp/.cpp` (`MeshFileSave`, `MeshFileSavePLY`) |
| Mesh dialog | `qt/mesh_export_dialog.*` (Menu: export) |
| Voxel export | `src/voxel_export.hpp/.cpp` (`cVoxelExport`) |
| Voxel dialog | `qt/voxel_export_dialog.*` |
| Distance points CSV export | `src/distance_points_export.hpp/.cpp` (`cDistancePointsExport`), CLI `-D`/`--distance-points` |
| GPU support | `opencl/engines/slicer_engine.cl`, `opencl/mesh_export_data_cl.h`, `src/opencl_engine_render_fractal.cpp` (`SetMeshExportParameters`) |

## Mesh export: algorithm

`cMeshExport::ProcessVolume()` (`src/mesh_export.cpp`) is a **volume-sampling + marching cubes**
pipeline, not ray marching:

1. Rebuilds render state from `gPar` exactly like a render would: `cObjectsTree` nodes,
   hybrid sequences, `sParamRender`, materials vector, `ValidateObjects()`; `N` is overridden by the
   dialog's MaxIter.
2. Computes a uniform grid step from the bounding box: `step = max(sizeX,sizeY,sizeZ)/w`, and an
   isosurface threshold `dist_thresh = 0.5*step/detailLevel` (or `params->DEThresh` when
   `constantDEThreshold`). The box is extended by `step + dist_thresh` on each side so closed
   surfaces near the borders are captured, then re-snapped to whole steps.
3. Runs `MarchingCubes` in a worker `QThread` (progress via
   `signalUpdateProgressAndStatus`, abort via `Stop()`/`systemData.globalStopRequest`).
4. Converts per-vertex color indices to RGB with **material 1's gradient**
   (`mat1_surface_color_gradient`, `mat1_coloring_speed`, `mat1_coloring_palette_offset`,
   `src/mesh_export.cpp` ~L180-193) and hands everything to `MeshFileSave`.

`MarchingCubes` (`src/marchingcubes.*`, a C++ port of P. M. Neila's PyMCubes, re-licensed for
Mandelbulber) uses the classic lookup tables (`edge_table[256]`, `triangle_table[256][16]`) and a
**two-plane sliding buffer**: it sweeps the X axis slice by slice; for each slice pair
(`voxelBuffer`/`colorBuffer`, size `2*numyzb`) every grid vertex is classified `distance <
dist_thresh` (inside), edge crossings are placed by linear isovalue interpolation
(`mc_add_vertex`/`mc_isovalue_interpolation`), and triangles are emitted into `vertices`/`polygons`
(`shared_indices` avoids duplicate edge vertices between slices; duplicate code comment "Generate
vertices AVOIDING DUPLICATES").

**Sampling** at a grid point (`MarchingCubes::getDistance`, ~L464): `CalculateDistance` with
`detailSize = dist_thresh` (full object-tree boolean path, per-thread pre-allocated
`ObjectTreeStackFrame` buffers), plus — only when `mesh_color` is on — a second
`Compute<calcModeColouring>` pass to fetch the fractal `colorIndex`, resolved through the hit
object's material.

**OpenCL acceleration**: when `opencl_enabled` and `opencl_mode != none`
(`src/marchingcubes.cpp::RunMarchingCube` ~L141), the engine is compiled in mesh-export mode:
`cOpenClEngineRenderFractal::SetMeshExportParameters(&sClMeshExport{limitMin,limitMax,size,
sliceWidth/Height,maxiter,distThresh,coloredMesh})` selects `slicer_engine.cl`
(`-DMESH_EXPORT`, `opencl/engines/slicer_engine.cl`), whose `fractal3D` kernel maps
(pixelX, pixelY, sliceIndex) to grid points and writes distance+color arrays; CPU side still does
the cubes traversal. The same GPU path serves voxel export.
`slicesAlongZ` in `sClMeshExport` selects the slice axis: x for the mesh, z for the voxel export. The
vectors have to stay at the beginning of this structure, because MSVC doesn't always align them to 16
bytes and the layouts of the host and OpenCL would differ.

## Mesh export: formats and options

`src/file_mesh.hpp` defines exactly **one output format: PLY**
(`enumMeshFileType { MESH_FILE_TYPE_PLY }`; the dialog comment: "the mesh is always written in PLY
format (issue #906)" and `EnsureFileExtension(..., "ply")`). **There is no OBJ/STL exporter** in
the current code. Content types: `MESH_CONTENT_GEOMETRY` and optional `MESH_CONTENT_COLOR`
(`sRGB8` per vertex). Write modes: `MESH_BINARY` (`binary_little_endian` header) or `MESH_ASCII`
(`MeshFileSavePLY::SaveMesh` in `src/file_mesh.cpp`).

The dialog (`qt/mesh_export_dialog.*`) exposes, bound through the standard widget/parameter
sync (`voxel_*`/`mesh_*` parameters):

| Option | Parameter(s) | Notes |
| --- | --- | --- |
| Output file name | `mesh_output_filename` | `.ply` enforced |
| File mode | `mesh_file_mode` | binary / ascii combo |
| Append to mesh: Color | `mesh_color` (default true) | adds per-vertex RGB from mat1 gradient |
| MaxIter | `voxel_max_iter` | iteration cap for sampling |
| Sample count: Resolution | `voxel_samples_x/y/z` | grid counts per axis (three spin boxes; the .ui shows them under "Sample count") |
| Custom limits | `voxel_custom_limit_enabled`, `voxel_limit_min/max` | when off, scene `limit_min/limit_max` (global bounding box) are used |

Scaling of the exported mesh is implicit: the bounding box in scene coordinates maps to the mesh
coordinates (no separate "scale" option exists); there is no material/texturing export beyond the
palette coloring.

### What the PLY file contains

`MeshFileSavePLY::SavePLY()` (`src/file_mesh.cpp`) writes a standard Stanford PLY:

```text
ply
format ascii 1.0 | binary_little_endian 1.0
comment Mandelbulber Exported Mesh
element vertex <N>
  property double x / y / z        # scene-space position
  property double s / t            # legacy slots: the color index and alpha=1.0
  [property uchar red / green / blue]   # only when mesh_color
element face <M>
  property list uchar int vertex_index
```

All polygons are triangles (`polygonSize = 3`); both modes write the three face indices in
reversed order (winding flip relative to the traversal tables). The `s`/`t` properties are
effectively legacy payload: `s` carries the interpolated color index (`red` channel in the ASCII
path) and `t` a constant alpha of 1.0. ASCII and binary share the same header/structure, only the
encoding differs.

### Threading, progress, memory

Both exporters are `QObject`s moved to a worker thread by their dialogs; they emit
`updateProgressAndStatus(text, progressText, percent)` (layer counter + ETA via `cProgressText`)
and `finished()`. `Stop()` sets a local flag checked in the sampling loops, together with the global
`systemData.globalStopRequest`. The Marching-Cubes buffers are sized `2*(numy+1)*(numz+1)` doubles
per plane pair (not the whole volume), and a `std::bad_alloc` in the constructor is reported as
"maybe required mesh dimension to big?" (`src/mesh_export.cpp` ~L152-159) — the practical limit is
memory per slice plus the vertex/triangle lists themselves.

## Voxel export

`cVoxelExport::ProcessVolume()` (`src/voxel_export.cpp`) rasterizes the volume as an **image
sequence of X-Y layers**: for each z layer, every (x, y) sample point is tested with the same
`CalculateDistance`-vs-`dist_thresh` logic (OpenMP-parallel on CPU; GPU via the identical
`slicer_engine.cl` mesh-export path, which additionally returns per-voxel iteration counts).

Output: `layer_<zzzzz>.png` (5-digit zero-padded) into the chosen folder
(`voxel_image_path`), written with `ImageFileSavePNG::SavePNGQtBlackAndWhite`, or — with the
"Save as greyscale images with iteration counts" checkbox (`voxel_greyscale_iterations`) —
`SavePNGQtGreyscale` where pixel value encodes `(iters-1)*255/maxIter` (iteration-depth slices,
useful for 3D reconstruction). Options: samples X/Y/Z, MaxIter, custom limits — same `voxel_*`
parameters as the mesh dialog (`qt/voxel_export_dialog.*`); the dialog has Render Layers / Stop
buttons, a **Show Layers** button that opens the built-in `PlayerWidget` image-sequence player
(`gMainInterface->imageSequencePlayer`), and an info panel describing the intended workflow
(Mandelbulber layers -> FIJI -> Meshlab -> 3D print).

## Distance points CSV export (CLI `-D`)

The third surface exporter works on arbitrary points instead of a regular grid:
`mandelbulber2 -n -D points.csv [-K | -F] [-o results.csv] scene.fract` evaluates the scene
distance estimator for every listed 3D point and writes the estimates back as CSV. It is a
headless-only feature (`cCommandLineInterface::modeDistance` ->
`cHeadless::ProcessDistancePoints()` -> `cDistancePointsExport::Process()`), with no dialog.

- **File format**: fields separated by `;` (so the locale decimal separator cannot collide),
  numbers parsed and written with `QLocale::system()` — the CSV is therefore locale-dependent,
  like the `.fract` files themselves. Columns: `x;y;z` plus an optional 4th `frame` column.
  `#` lines are comments; a non-numeric first line is treated as a header. Output echoes the
  input columns and appends `distance;iters;object_id;inside`. Malformed rows are echoed with
  empty result columns (row-for-row correspondence is preserved).
- **Algorithm**: per point it calls the same `CalculateDistance()` (`src/calculate_distance.cpp`)
  that `cRenderWorker` uses for ray marching. The `inside` flag is an ABSOLUTE test
  `distance <= DE_thresh` (scene parameter, default 0.01; override with `-O "DE_thresh=..."`);
  it deliberately does NOT mirror `CalcDistThresh()` (which depends on image resolution and
  camera distance), so one points file certifies a path independently of output settings.
  The three heavy phases (CSV parse, DE queries, result formatting) run on a private
  QtConcurrent pool with work-stealing chunks (`runChunks`), not OpenMP - chosen because the
  OpenMP runtime is weak on Windows and because `QLocale::toDouble()` serializes across
  threads (Qt 6.11 holds an internal lock there: parsing 2M rows took 2 s single-threaded but
  3.8 s wall / 90 s CPU on 24 threads). The numeric fast path uses C-locale `strtod_l`
  (`_strtod_l` on MSVC) against the locale-normalized buffer; non-conforming strings fall
  back to `QLocale`. CPU only - no OpenCL path (unlike mesh/voxel export). Measured (release,
  24 threads): 4M points end-to-end ~1.1 s (~3.7 Mpts/s) versus ~9.4 s with the first
  OpenMP-based version.
- **Animation modes**: `still` (default; a frame column is warned about and ignored),
  `keyframe` (`-K`, frames interpolated via `cKeyframes::GetInterpolatedFrameAndConsolidate()`
  plus `cScripts::EvaluateAll()`, same steps as `cKeyframeAnimation::RenderKeyframes()`; the
  audio curves are prepared with `cAnimationFrames::RefreshAllAudioTracks()` before the frame
  loop, so **AnimBySound modulation is applied** inside `InterpolateSingleParameter` just like
  during animation rendering) and `flight` (`-F`,
  `cAnimationFrames::GetFrameAndConsolidate()`, same as `cFlightAnimation::RenderFrame()`;
  flight frames carry their values baked in, there is no live sound step in that path). The
  frame column selects the animation frame; rows are grouped by frame, and the objects tree /
  fractal sequences / `sParamRender` are rebuilt once per distinct frame (animated transforms
  are respected). Out-of-range frames abort the run.
- The run works on private copies of `gPar`/`gParFractal`, so the loaded scene state is not
  modified (same approach as `CalculateCameraPath()`, see
  [keyframes](../08-animation/01-keyframes.md)).

## Mesh sequence of an animation

`mandelbulber2 -n --voxel ply -K -s 0 -e 100 scene.fract` exports one mesh for each frame from 0
to 100 of the keyframe animation (`cHeadless::RenderVoxelKeyframeAnimation()`). The last frame is
included like in rendering of images, the end 0 means all frames. The frame number is added to
`mesh_output_filename`. With `--voxel slice` every frame gets its own folder in `voxel_image_path`.
All frames use the limits of the scene, so set custom limits which contain the whole animation.

## Mesh import?

No. `src/file_mesh.*` is **export-only** (`MeshFileSave` / `MeshFileSavePLY`); a repository-wide
grep finds no mesh loader, no "import mesh as object" feature — meshes cannot become scene
objects. (Primitives + booleans approximate solid modeling needs; see
[primitives](02-primitives.md).)

## Other "export" utilities in the codebase

- There is **no "export settings as C++ source" utility** (searched `src/`, `qt/` for such code;
  none exists). The closest features: the settings file itself is copy-pasteable text
  ([fract format](../02-parameters-and-files/02-fract-file-format.md)), and `cRegressionTest`
  (`src/regression_test.cpp`) programmatically builds parameter sets for tests.
- Animation-related conversions live in the animation dock: *Export to Keyframes* /
  *Export to Flight* buttons (`ui_dock_animation`) convert flight recordings <-> keyframe tables —
  they export animation **between formats**, not to code
  ([flights](../08-animation/02-flights.md)).
- Image export (PNG/JPEG/WebP/TIFF/JXL depending on build, multi-channel, EXIF scene data) is part
  of the normal render path, documented in [rendering pipeline](../05-rendering/01-pipeline.md);
  NetRender can serve texture files consumed by these exporters
  ([netrender](../05-rendering/03-netrender.md)).

## See also

- [Object tree](01-object-tree.md) — what gets sampled (nodes, booleans, primitives)
- [Materials](03-materials.md) — where `mat1` mesh coloring comes from
- [Distance estimator](../03-fractal-core/01-distance-estimator.md)
- [Calculation modes](../05-rendering/02-calculation-modes.md) — slicer/mesh-export engine mode
- [Dialogs](../09-interface/03-dialogs.md), [Main window](../09-interface/01-main-window.md)
- [Parameters](../02-parameters-and-files/01-parameter-system.md)
