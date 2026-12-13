# Geometric Primitives

Primitives are non-fractal scene objects with closed-form distance estimators: planes, boxes,
spheres, cylinders, etc. They are ordinary leaves of the [objects tree](01-object-tree.md)
(`enumNodeType::primitive`) and participate in boolean composition, materials and shading exactly
like fractals. Several of the distance functions are adaptations of the well-known articles at
iquilezles.org (noted in the header comment of `src/primitives.h`).

Key files:

| Area | Files |
| --- | --- |
| Type enum | `src/object_types.hpp` (auto-mirrored to `opencl/object_type_cl.h` by `tools/populate_opencl.py`) |
| CPU structs + DE | `src/primitive.hpp`, `src/primitive.cpp` |
| CPU container/loader | `src/primitives.h/.cpp` (`cPrimitives`) |
| OpenCL structs | `opencl/primitives_cl.h` |
| OpenCL DE kernels | `opencl/engines/primitives.cl` |
| Parameter defaults | `src/initparameters.cpp` (`InitPrimitiveParams`) |
| Legacy tab UI | `qt/primitives_manager.*` + `formula/ui/primitive_<type>.ui` |
| Tree UI | `qt/objects_tree_widget.cpp` (`s_primitiveSelectorItems`, `showPrimitiveSelectionDialog`) |

## Complete primitive list

The authoritative enum is `fractal::enumObjectType` (`src/object_types.hpp`, identical values in
`opencl/object_type_cl.h`):

| Value | Name | Shape |
| --- | --- | --- |
| -1 | `objNone` | placeholder / not a primitive |
| 0 | `objFractal` | marks fractal objects (not a primitive) |
| 1 | `objPlane` | infinite plane (local z = 0) |
| 2 | `objWater` | animated water surface plane with waves |
| 3 | `objSphere` | solid ball / shell |
| 4 | `objBox` | cuboid with rounded corners / shell |
| 5 | `objRectangle` | flat rectangle (XY card) |
| 6 | `objCircle` | flat disc (XY card) |
| 7 | `objCone` | cone, capped or open |
| 8 | `objCylinder` | cylinder, capped or open |
| 9 | `objTorus` | torus / supertoroid |
| 10 | `objPrism` | prism/wedge from triangular profile (tetrahedra, pyramids at 60 deg etc.) |
| 11 | `objEllipsoid` | sphere with independent per-axis radii |

The prompt's candidate list (corner, elongation, quadric, tetrahedron, hexahedron, "intersection
of sphere & box", ...) refers to the Mandelbulber 1 era primitive set — **none of those names exist
in this codebase**; the current set is the 11 types above (verified by grep over `src/` and
`opencl/`). Composite shapes ("intersection of sphere & box") are made by combining primitive
leaves under a `booleanMul` group node.

## Representation

Every primitive is a C++ object derived from `sPrimitiveBasic` (`src/primitive.hpp`), which itself
derives from `cObjectData` (`src/object_data.hpp`) — the common per-object state: `materialId`,
`objectType`, `worldToLocalMatrix`, `rotationMatrix`, `size`, `repeat`, `absScale`,
`wallThickness`, `detailLevelMultiplier`, `usedForVolumetric`. So position/rotation/scale/repeat
are **not** stored in the primitive structs themselves in the modern pipeline: the objects-tree
node supplies the transform (`worldToLocalMatrix`), exactly as for fractals
([object tree doc](01-object-tree.md)); the legacy flat keys `primitive_<type>_<NNN>_{position,
rotation, scale, repeat}` and the global `all_primitives_{position,rotation}` survive only as file
format / compatibility parameters (the migrator copies them onto nodes, and `cPrimitives` still
exposes `mRotAllPrimitivesRotation`, `allPrimitivesPosition/Rotation`).

Per-type specific fields (from `src/primitive.hpp`; mirrored one-to-one as `sPrimitive<Type>Cl`
structs collected in the `uPrimitiveCl` union of `sPrimitiveCl { sObjectDataCl object; uPrimitiveCl
data; enumClPrimitiveBooleanOperator booleanOperator; }` in `opencl/primitives_cl.h`):

| Type | Shape parameters | Common extras |
| --- | --- | --- |
| box | `size` (from `cObjectData`), `rounding` | `limitsMax/Min` + `limitsEnable`, `empty`, `wallThickness` |
| sphere | `radius` | same |
| ellipsoid | per-axis `size` | same |
| cylinder | `radius`, `height`, `caps` | same |
| cone | `radius`, `height`, `caps`, `wallNormal` (2D) | same |
| torus | `radius`, `tubeRadius`, `radiusLPow`, `tubeRadiusLPow` | same |
| plane | — | `empty` |
| rectangle | `width`, `height` | limits |
| circle | `radius` | — |
| prism | `triangleHeight`, `height`, `prismAngle`, `normals` (derived) | `empty`, wall |
| water | `relativeAmplitude`, `length`, `animSpeed`, `animProgressionSpeed`, `iterations`, `animFrame`, `waveFromObjectsEnable`, `waveFromObjectsRelativeAmplitude` | `empty`, limits, wall |

`empty` turns a solid into a shell/hollow (`fabs(distance)`), `wall_thickness` insets the surface,
`limits_enable` + `limits_{min,max}` clip the primitive by an axis-aligned box (distance is maxed
with the box-outside distance). The legacy per-primitive `enumPrimitiveBooleanOperator`
(`primBooleanOperatorAND/OR/SUB/RevSUB`, `src/primitive.hpp`) is kept on the struct for the old
path; in the tree the same role is played by parent boolean nodes.

Parameter registration for files is done by `InitPrimitiveParams()` (`src/initparameters.cpp`
~L1333): `<fullName>_object_id` (default 1234 = "not yet renumbered"), `_enabled`, `_name`
("type #N"), `_material_id`, legacy `_color`/`_reflection`, then the shape/limits/wall keys above.
`cPrimitives::GetListOfPrimitives()` discovers instances by scanning the container for the
`primitive_<type>_<NNN>_*` key pattern into `sPrimitiveItem {type, id, fullName, typeName,
objectID, ...}` (`src/primitive_item.h`).

## Distance estimators (high level)

All CPU implementations are `sPrimitive*::PrimitiveDistance(CVector3 point)` in
`src/primitive.cpp` (~L472-699), evaluated in the node's local space with the hit distance scaled
back by `absScale` in `CalculateDistanceFromObjectsTree` (`case enumNodeType::primitive` selects by
`primitiveIdx` and special-cases `sPrimitiveWater::PrimitiveDistanceWater`). The OpenCL mirror is
`opencl/engines/primitives.cl` (`PrimitivePlane/Box/Sphere/...` + `PrimitiveDistanceByType()`
dispatch switch, each type behind a `USE_PRIMITIVE_<TYPE>` compile-time define so only used
primitives are compiled into the kernel).

- **Plane**: `z` (signed half-space); `fabs(z)` when `empty`.
- **Box**: per-axis `max(|p.axis| - size/2)` combined by max; solid offset uses
  `length(max(...,0)) - rounding`, i.e. **rounded corners/edges** by shrinking the field
  (`rounding` param); `empty` -> `fabs`. This is the "primitive box" with corner radius.
- **Sphere**: `|p| - radius`.
- **Cylinder**: 2D radial distance `|(x,y)| - radius`, combined by max with the cap distance
  `|z| - height/2`; when `caps` is false the caps are removed (`fabs` of the radial part) -> open
  tube.
- **Cone**: reduce to 2D `(q = sqrt(x^2+y^2), z)`, then a signed half-plane distance
  `wallNormal . (q, z)` (the precomputed wall normal encodes the taper), clipped by the base cap
  like the cylinder.
- **Torus**: nested 2D distances using **p-norms** — `LengthPow(2^lpow)` on `(ring section, z)`;
  `radius_lpow`/`tube_radius_lpow` morph it into a *supertoroid* (square sections at lpow > 0).
- **Prism**: max of slab distance `|z| - height` and two slanted half-planes built from
  `prismAngle`/`triangleHeight` — at 60 deg the wedge closes into tetrahedron/pyramid-style solids
  (as the tree's selector description states).
- **Ellipsoid**: approximate analytic DE `k0*(k0-1)/k1` with `k0 = |p/size|`,
  `k1 = |p/size^2|` (the standard iq approximation).
- **Rectangle / circle (flat)**: distance to a zero-thickness card: xy-clamped box distance with
  `|z|`, or `max(|(x,y)| - r, |z|)`.
- **Water**: iterative sum of sin/cos wave octaves (`iterations`, scaled by `length` and
  `relativeAmplitude`, advanced by `animSpeed*animFrame`); additionally, when
  `wave_from_objects_enable`, the *distance to the other object* (`PrimitiveDistanceWater(point,
  distanceFromAnother)`) perturbs the surface and generates splash-like waves around impacts —
  this coupling is why `CalculateDistanceFromObjectsTree` calls the water variant with the running
  combined distance.

`detailSize` handling is uniform: the tree traversal divides it by `absScale`
(× `detailLevelMultiplier`) before calling the DE and multiplies the result back.

## Soft blending and "scale" parameters

- **Scale**: use the node's `scale` (uniform double) for sizing, or the per-axis shape parameters
  (`size`, `radius`, ...). The legacy per-primitive vector scale collapses to its x component
  during migration (documented in `objects_tree_migrator.cpp`).
- **Soft blend between objects**: the per-node pair `smooth_de_combine_enable` /
  `smooth_de_combine_distance` (a union smooth-min, radius 0.1 by default) — see
  [object tree: boolean composition](01-object-tree.md#boolean-composition-via-stack-frames).
  Primitives do not carry their own blend radius anymore; the legacy
  `primitive_*_smooth_de_combine_*` keys are migrated onto the node.

## How the user adds primitives

Two UI paths exist:

1. **Objects tree** (modern): *Add primitive* button -> `showPrimitiveSelectionDialog()` builds a
   grid of icon buttons from `s_primitiveSelectorItems` (`qt/objects_tree_widget.cpp` ~L160-189):
   rectangle, circle, box, cylinder, cone, sphere, torus, plane, water, prism, ellipsoid — each
   with a purpose tooltip ("useful as a wall, card or a light/texture backdrop", "can be capped or
   open", ...). A new `primitive` node + `primitive_<type>_<NNN>` parameters + node parameters are
   created and the primitive editor appears below the tree.
2. **Primitives manager** (legacy tab dock, `qt/primitives_manager.*`): one *add* button per type
   (`pushButton_add_primitive_<type>`), each primitive becomes a tab loaded from
   `formula/ui/primitive_<type>.ui` (runtime data dir, 11 files: box, circle, cone, cylinder,
   ellipsoid, plane, prism, rectangle, sphere, torus, water) with widget names re-prefixed to the
   instance parameter namespace, a per-tab enable checkbox, plus buttons for duplicate, delete,
   *place primitive* (viewport click), *align rotation*, enable/disable all, only-selected, and a
   wireframe-visibility toggle.

Both paths ultimately just manage `primitive_*` parameters plus the tree node linking them.
Once added, a primitive can be positioned by widgets, by the one-click "Place" action, or by
**dragging it in the viewport** with the left mouse button while a "Place" click mode is active
(`primitiveDrag`/`objectDrag` in `src/manipulations.cpp`) - see
[Navigation: dragging objects](../07-camera/02-navigation.md#dragging-objects-primitives-and-lights-with-the-mouse).

## Primitives and other subsystems

- **Materials**: every primitive leaf resolves `materialId` like fractals; the material thumbnail /
  manager behave identically ([materials](03-materials.md)).
- **Volumetrics**: `cPrimitives` keeps `primitiveIndexForBasicFog / DistFog / IterFog / Clouds` —
  designated primitives that bound fog/cloud volumes
  ([volumetrics](../06-visual-effects/05-volumetrics.md)).
- **Textures**: the object's `size` (1,1,1 default — a zero default once broke UV division, see
  comment in `object_data.hpp`) is the divisor in
  [texture mapping](04-textures.md).
- **Water** is also the ocean surface used by the sea workflow and supports displacement interplay
  with other objects as described above.
- **Mesh/voxel export**: primitives are sampled like everything else via
  `CalculateDistance` ([export](05-export.md)).

## See also

- [Object tree](01-object-tree.md) — where primitive nodes live
- [Materials](03-materials.md), [Textures](04-textures.md)
- [Distance estimator](../03-fractal-core/01-distance-estimator.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md) and
  [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Dialogs / docks](../09-interface/03-dialogs.md)
