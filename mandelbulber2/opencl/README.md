# OpenCL precision model

Mandelbulber's OpenCL renderer can evaluate the fractal geometry in either
single or double precision. The precision is selected at runtime with the
`opencl_precision` setting, so one build can produce both fast single-precision
renders and accurate double-precision renders.

The default remains `single`.

## Runtime selection

`opencl_precision` is an enumeration with two values:

| Value    | Kernel type | Host constant buffer |
|----------|-------------|----------------------|
| `single` | `float`     | `sClInConstants`     |
| `double` | `double`    | `sClInConstantsD`    |

The value is resolved by enumeration name, not by truthiness:

```cpp
QString precision =
    paramContainer->GetAsOneParameter("opencl_precision").GetValueByEnumeration();
bool doublePrecisionMode = (precision == "double");
```

The setting is exposed in Preferences as **OpenCL precision**. The combo box is
enabled only when OpenCL is enabled and every selected device supports FP64. The
gate is recomputed when the dialog is shown, when the OpenCL checkbox is
toggled, when the device selection changes and when the platform or device type
changes. Temporarily disabling OpenCL in the dialog does not discard the saved
precision.

## FP64 device gating

FP64 support is detected from the `CL_DEVICE_EXTENSIONS` string. A device is
considered FP64-capable when it advertises `cl_khr_fp64` or the legacy
`cl_amd_fp64` extension. `CL_DEVICE_DOUBLE_FP_CONFIG` is logged for diagnostics
but is not used as the gate, because drivers report it inconsistently.

The check is applied per enabled device; double precision requires **all**
enabled devices to support FP64.

If a settings file requests `double` on a device without FP64, the renderer:

1. logs a clear diagnostic,
2. falls back to a single-precision kernel,
3. builds and uploads the single-precision host layouts,
4. renders normally, without compiling a double kernel or sending mismatched
   buffers to the device.

The kernel source is generated from the **effective** precision rather than the
raw parameter, so the saved `double` value is safe to keep.

## Precision boundaries

Double precision is used for geometry-affecting values:

- camera rays, view vectors and camera matrices,
- distance estimation and ray marching,
- fractal state and iteration results,
- normal vectors,
- ray intersection, hard shadows, ambient occlusion and GI ray geometry,
- object/material transforms and mesh distances,
- light positions/directions and volumetric ray geometry.

Single precision is kept for image/display pipelines and texture data:

- RGB and alpha channels, `sClPixel`, display buffers,
- textures and `image2d_t` samples,
- palettes and gradient color tables,
- DOF, SSAO, chromatic aberration, HDR blur and post filters,
- background textures and the Nebula renderer.

Boundary conversions are macros in `opencl/opencl_typedefs.h`:

```c
#define TO_REAL2(v) convert_double2(v)
#define TO_REAL3(v) convert_double3(v)
#define TO_REAL4(v) convert_double4(v)
#define TO_CL_FLOAT2(v) convert_float2(v)
#define TO_CL_FLOAT3(v) convert_float3(v)
#define TO_CL_FLOAT4(v) convert_float4(v)
```

In single mode these macros are no-ops. In double mode they promote sampled
float texture/palette data to `double`, or demote a double shading result before
it is stored in a float channel. Material/light colors that take part in double
shading are promoted with `TO_REAL3` at the boundary; texture and palette colors
stay `cl_float3`.

OpenCL's `native_*` and `fast_*` functions are float-only. In double mode
`opencl_typedefs.h` maps them to standard double-capable functions so formulas
and engines do not silently evaluate geometry in single precision. Geometry
floating-point literals use `REALC(x)`, which token-pastes an `f` suffix in
single mode and expands to a plain literal in double mode. Its argument must be
a single unsuffixed floating literal (for example `REALC(1.0)`); it cannot wrap
integer constants or expressions, so write `-REALC(1.0)` and
`REALC(1.0) / REALC(3.0)`.

Precision-dependent low limits use `REAL_EPS` (`1e-6f` single, `1e-15` double),
`REAL_EPS_SMALL` (`1e-10f` / `1e-15`) and `REAL_EPS_TINY` (`1e-9f` / `1e-15`)
from `opencl_typedefs.h`; all three collapse to `1e-15` in double mode. The
delta-DE perturbation floor uses `REAL_DELTA_DE_EPS` (`1e-6f` single, `1e-14`
double) to match the CPU delta-DE step in double mode. Authored formula guard
constants (such as `REALC(1e-21)` or `REALC(1e-13)`) intentionally keep their
literal values in both modes to match the CPU formulas; they are not engine
precision floors. Safety constants that the CPU also fixes at `1e-6`, such as
the transparency opacity guards, use `REALC(1e-6)` in both modes.

The Nebula renderer always compiles without `DOUBLE_PRECISION`, even when the
fractal renderer is in double mode.

## Distance threshold floor

The original single-precision engine stops ray marching at a small distance
floor in `calculate_distance.cl`:

```c
distThresh = max(distThresh, 1e-6f);   // CalcDistThresh
delta = max(delta, 1e-6f);             // CalcDelta
```

The floor is precision-scaled through `REAL_EPS`: `1e-6f` in single precision
and `1e-15` in double precision. Keeping the single-precision floor in double
mode makes the OpenCL ray marcher stop much earlier than the CPU in deep zooms,
producing different hit points and palette indices. The separate delta-DE
perturbation floor in `calculate_distance.cl` uses `REAL_DELTA_DE_EPS`
(`1e-6f` single, `1e-14` double) to match the CPU delta-DE step.

## Host and kernel data layouts

Generated headers contain three layouts:

- kernel-side structs (`sMaterialCl`, `sLightCl`, ...): numeric geometry fields
  use `REAL`, `REAL2`, `REAL3`, `REAL4` and `matrix33`/`matrix44`; alignment is
  selected by `ALIGN_REAL` (16 bytes in single mode, 32 bytes in double mode).
- host-side single layouts (`sMaterialCl`, ...): `cl_float` fields and 16-byte
  alignment.
- host-side double layouts (`sMaterialClD`, `sLightClD`, ...): `cl_double`,
  `cl_double2/3/4` and `matrix33D`/`matrix44D`; alignment is `ALIGN_DOUBLE`
  (32 bytes).

The dynamic data builders in `src/opencl_dynamic_data.cpp` use
`DynamicSinglePolicy` and `DynamicDoublePolicy`. Double data is built directly
from the CPU double structures with 32-byte alignment; no float intermediate is
used for geometry. Nebula dynamic data stays single precision.

`src/opencl_engine_render_fractal.cpp` selects the matching buffers, sizes and
readback types based on the effective precision:

- constant buffer: `sClInConstants` / `sClInConstantsD`,
- mesh export buffer: `sClMeshExport` / `sClMeshExportD`,
- `pointToCalculateDistance`: `cl_float3` / `cl_double3`,
- `CalculateDistance()` returns `double`,
- mesh/distance readback uses the matching array element type.

`src/opencl_worker_thread.cpp` passes the anti-aliasing offset as `cl_float2` or
`cl_double2` to match the `REAL2` kernel argument.

## Kernel cache and build flags

The precision is part of both cache keys:

- the generated source contains the `DOUBLE_PRECISION` define, so the source
  hash changes with precision,
- an explicit marker (`-DDOUBLE_PRECISION` or `-DOPENCL_SINGLE`) is added to the
  program/cache filename hash and to the build-parameter hash.

Compiler flags are also part of the hash, so toggling
`-cl-fast-relaxed-math` cannot reuse an incompatible cached binary.

In single mode the build uses `-cl-single-precision-constant`. In double mode
that flag is omitted, because it would truncate every double literal to float.

## Double-precision hot loop

`CalcRadius()` in `opencl/opencl_algebra.h` computes the iteration radius with
`sqrt(dot(z, z))` instead of `length(z)`, which generates faster double code in
the fractal iteration. When double mode runs with fast-relaxed-math enabled, the
renderer adds `DOUBLE_FAST_RADIUS`, evaluating the radius sqrt in float and
promoting the result while the iteration itself remains double. Disabling
fast-relaxed-math gives the exact double sqrt.

## Generated headers

The OpenCL headers are reproducible from the Python generators:

```sh
cd mandelbulber2
python3 tools/populate_opencl.py                              # dry run
python3 tools/populate_opencl.py nondry                       # write layout headers
python3 tools/generate_opencl_precision_headers.py            # dry run
python3 tools/generate_opencl_precision_headers.py nondry     # write hand-written header *D layouts
```

`populate_opencl.py` generates the source-derived kernel and host headers with
precision-aware types and the host single/double copy helpers.
`generate_opencl_precision_headers.py` applies the precision transform to the
hand-written OpenCL data headers and adds their `*D` layouts and helpers. Both
scripts are idempotent. Do not edit the generated headers by hand; change the
generators or the source structures instead.

## Running from a build tree

Mandelbulber resolves its program data relative to the executable
(`../share/mandelbulber2`). A raw qmake build has no `share` directory there, so
it can fall back to `/usr/share/mandelbulber2`, which may not match the build.
Install the build or stage the source tree data next to the executable before
testing.

## Validation notes

- Single and double kernels compile and render on NVIDIA GPUs with FP64.
- Deep-zoom checks (`msltoe_donut_001`, 90x90) show double closer to the CPU
  render than single.
- Mesh (PLY) and voxel slice export complete in both single and double mode.
- DOF, SSAO, HDR blur, chromatic aberration and the Nebula renderer remain
  single precision.
