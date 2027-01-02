# Object Tree (Scene Graph)

Since settings-format v2.35 the whole scene is described by a single **objects tree**: every fractal,
every primitive and every grouping/boolean operation is a *node* with its own local transform,
material and flags. The old flat fields (`formula_N`, `primitive_type_N_*`, `boolean_operator_N`,
`formulaPosition/formulaRotation/formulaRepeat/formulaScale`) were removed; legacy files are rebuilt
into the tree at load time by `cObjectsTreeMigrator`.

Core files:

| Area | Files |
| --- | --- |
| Scene graph model | `src/objects_tree.h`, `src/objects_tree.cpp` |
| Node type enum | `src/object_node_type.h` |
| Distance traversal (CPU) | `src/calculate_distance.cpp`, `src/calculate_distance.hpp` |
| Distance traversal (OpenCL) | `opencl/engines/calculate_distance.cl`, `opencl/node_data_cl.h` |
| Parameter defaults / serialization | `src/initparameters.cpp` (`InitNodeParams`, `DeleteAllNodeParams`) |
| Legacy migration | `src/objects_tree_migrator.hpp/.cpp` (driven by `cSettings`) |
| UI | `qt/objects_tree_widget.h/.cpp/.ui` |

## Node types

`enumNodeType` (`src/object_node_type.h`) is small — there are **no dedicated transformation or
generic-group node types**; transformations are attributes carried by every node, and grouping is
done with hybrid/boolean group nodes. Light nodes (`light`, value 3, 2.36+) are leaf
"non-geometry" nodes: `CalculateDistanceFromObjectsTree()` and the OpenCL twin skip them with an
explicit `continue` (like disabled nodes), and the `sParamRender`/`cPrimitives` objectData mapping
filters by node type so a light numbered N never hijacks fractal slot N
(`WriteInternalNodeID(..., enumNodeType, ...)` takes the expected type since 2.36):

| Value | Name | Role |
| --- | --- | --- |
| 1 | `fractal` | Leaf: one formula (or the tail of a hybrid sequence), evaluated with the full fractal iteration pipeline |
| 2 | `primitive` | Leaf: one geometric primitive (see [primitives](02-primitives.md)) |
| 3 | `light` | Leaf: one light source (new in 2.36). Carries no geometry - it is skipped by the distance estimators of both engines. Its `objectId` is the light number N, linking it to the `lightN_*` parameter set; the accumulated node transform is baked into the light vectors by `cLights::Set()` (see [lights](../06-visual-effects/02-lights.md)) |
| 10 | `hybrid` | Group whose fractal children are iterated as one combined DE sequence (see fusions/sequences doc) |
| 11 | `booleanAdd` | Group: union (min of distances) |
| 12 | `booleanMul` | Group: intersection (max of distances) |
| 13 | `booleanSub` | Group: subtraction (smooth cut-out of later children from the first) |

There is also an implicit root: the UI shows a "World" sentinel item (nodeId 0) and any node with
`parentId == 0` attaches to it. Nodes store no sibling pointers — the hierarchy is purely
`id`/`parentId` references kept in a `QHash<int, sNodeData>`. The World root behaves as a
**booleanAdd group by default** (the evaluation stack's level-0 frame is initialized with
`nodeType = booleanAdd` in both engines), even though no `node_0000_*` parameters exist and the
scene therefore contains no explicit boolean node. The OpenCL kernel compile must account for
that: several standalone fractal nodes directly under World mean several formula slots, so the
`switch (globalSequence)` iteration dispatch is generated whenever more than one formula slot
exists, not only for hybrid/boolean groups (fixed in 2.36 — previously the GPU ran every object
through the first node's formula, rendering e.g. a Menger sponge as a ball).

## Node structure

Three structs live in `cObjectsTree` (`src/objects_tree.h`):

- **`sNodeData`** — parsed from parameters: `name`, `id`, `type`, `parentId`, `objectId` (the
  associated fractal/primitive/group object id), `level`, `displayOrder`, local transform
  (`position`, `rotation`, `repeat`, `scale`), `material`, `enabled`,
  `detailLevelMultiplier`, plus per-node "common fractal" parameters shared by all node types:
  `juliaMode`, `juliaConstant`, `fractalConstantMultiplier`, `initialWAxis`,
  `smoothDECombineEnable/Distance`, `formulaMaxiter`.
- **`sNodeDataForRendering`** — the same node after hierarchy resolution: adds
  `userObjectId`/`internalObjectId`/`primitiveIdx` (internal index into `sRenderData` arrays,
  filled later via `WriteInternalNodeID`), `hybridSequenceIndex`, accumulated world-space
  `position`/`rotation`/`scale`, `rotationMatrix`, precomputed `worldToLocalMatrix`, `absScale`,
  and the effective (inherited) `material`.
- **`sNodeListItem`** — lightweight row for UI listings (built by `GetListOfNodes` from
  `node_XXXX_definition` only, without reading other parameters).

## Hierarchical transform pipeline

`CreateNodeDataFromParameters()` parses every `node_XXXX_*` parameter set; `GetSortedNodeDataList()`
orders nodes breadth-first with a topological sort (roots sorted by `displayOrder`, children pushed
on a FILO stack) and assigns `level`. `GetNodeDataListForRendering()` then, per node
(`src/objects_tree.cpp` ~L305-537):

1. Computes the **effective enabled** state; disabled nodes are dropped and their whole subtree
   stops producing rendering data (enable propagates from ancestors).
2. Builds the node's own local-to-parent matrix
   `p_parent = R * (s * p_local) + t` (rotation in degrees via `CRotationMatrix::SetRotation2`),
   and **accumulates**: `worldMatrix = parentWorldMatrix * localMatrix`.
3. Extracts world-space `position` (translation column), `scale` (norm of a rotation*scale row) and
   `rotation` (3x3 block divided by scale, decomposed by `CRotationMatrix::GetRotation2()` - the
   result is in **radians**). The accumulated `rotationMatrix` is rebuilt directly from those
   radians (`SetRotation2(worldRotation)`); do not apply a second `/180*PI` conversion here - the
   pre-2.36 code did exactly that and shrank the world rotation ~57x, so lights (spot/projection
   aim) and texture-mapping normals barely rotated with their parent group (fixed in
   `GetNodeDataListForRendering`, `src/objects_tree.cpp` ~L485).
4. Resolves material: an ancestor group with `material != -1` overrides all descendants (the
   accumulated parent material wins over the node's own value).
5. Stores the node's **own** `repeat` — repeat is not inherited from parents.
6. Precomputes the affine inverse `worldToLocalMatrix = worldMatrix.InverseAffine()` and the
   absolute accumulated scale `absScale = fabs(worldScale)`.
7. Assigns a tentative `hybridSequenceIndex` (one sequence per hybrid group and per standalone
   fractal node); `cHybridFractalSequences::CreateSequences()` is the authority and rewrites the
   list afterwards.

The static helpers `NodeLocalToWorldMatrix()` and `GetParentWorldMatrix()` exist so the UI can
convert a world-space point (e.g. a viewport click) into the node's parent space when placing
objects.

### Order of inverse transform and repeat (rendering)

`CalculateDistanceFromObjectsTree()` (`src/calculate_distance.cpp`, pipeline comment ~L222-241)
evaluates the tree in preorder over the flat node list. For every **leaf**:

```text
pointLocal        = node.worldToLocalMatrix.TransformPoint(worldPoint)   // world -> local FIRST
pointTransformed  = pointLocal.repeatMod(node.repeat / node.absScale)    // repeat in LOCAL space SECOND
distance          = leafDE(pointTransformed) * node.absScale             // scale back to world units
```

Dividing `repeat` by `absScale` keeps the tiling period in world-space units, so a scaled object's
repetition moves with its scale. The same order is mirrored in OpenCL
(`opencl/engines/calculate_distance.cl`: `pointTransformed` per leaf, merged through boolean
frames; see [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)). The leaf also
records `transformedPoint`/`hasTransformedPoint` which propagate to the shaders as
`GetFractalPoint()` — the *local* hit point used for palette/fractal coloring, while texture
mapping uses the world point (double-transform bug guard, see
[coloring](../06-visual-effects/01-coloring.md)).

`node.detailLevelMultiplier` scales the effective `detailSize` (`nodeIn.detailSize =
in.detailSize / absScale / detailMult`), giving per-object LOD control. `sParamRender`-level limit
box (`params.limitsEnabled`) early-outs outside the bounding box, mirroring the OpenCL
`LIMITS_ENABLED` path.

### Lock to camera

`node_XXXX_lock_to_camera` makes the matrix of the camera (`CameraToWorldMatrix()`: x right, y forward,
z up) take the place of the parent's matrix, so the node and everything inside it keep their place in
the view while the camera moves. The matrix is built from the camera of the current parameters, so it
follows animations. `GetParentWorldMatrix()` uses the same rule, which keeps placing objects with the
mouse correct. `SetLockToCamera()` converts position, rotation and scale when the option is switched in
the objects tree, so the object doesn't jump. Values which are animated are converted in every flight
frame and keyframe with the camera of this frame. Nothing is changed when one of them can't be converted.

## Boolean composition via stack frames

The tree is flattened for evaluation with a stack of `ObjectTreeStackFrame`
(`src/calculate_distance.hpp` ~L62): `{level, closestObjectId, closestObjectSequence,
cumulativeDistance, detailSize, nodeType, transformedPoint, hasTransformedPoint,
smoothCombineEnable, smoothCombineDistance, smoothCombineType, smoothCombineWeight,
cumulativeWeight}`.

- Boolean group nodes **push** a frame initialised to the operation identity: `+1e20` for
  add/sub, `-1e20` for mul (`stack[...]` sized by `GetObjectTreeRequiredStackDepth()` = max node
  level + 2, preallocated per render thread — no allocation in the hot loop).
- Leaf results are wrapped as a frame and **merged** into the current top frame
  (`mergeChildIntoParent()`):
  - `booleanMul` (intersection): keep the **max** distance.
  - `booleanAdd` (union): keep the **min**; when `smooth_de_combine_enable` is set, blend with
    `opSmoothUnion(a, b, smooth_de_combine_distance)` (iq/iquilezles smooth-min family).
    With per-node `smooth_de_combine_type == 1` the blend switches to the **weight morph**
    kernel: a degree-3 (cbrt) root-form smooth min solved by 24-step bisection
    (`smoothMorphUnion` in `opencl/engines/calculate_distance.cl`), mirroring the solid
    path of the morphs custom formula. On the GPU the heavy bisection code is compiled
    only with `-DSMOOTH_MORPH_UNION` (set in `SetDefines()` of
    `src/opencl_engine_render_fractal.cpp` when any node has the morph type enabled),
    following the same pattern as `-DBOOLEAN_MUL`/`-DBOOLEAN_SUB`. Each child contributes
    `smooth_de_combine_weight` (default 1); the merged-mass `cumulativeWeight` of the
    parent frame sets the asymmetric reach denominators
    (`denomP = C·kc/kP`, `denomC = C·kP/kc`, `C = smooth_de_combine_distance`), and the
    shading identity (material/color) is won by the closest leaf in the weighted metric
    `d_child/kc < d_parent/kP`. A child with weight 0 (or an empty distance) is skipped
    by the union entirely; equal weights give a symmetric fusion.
  - `booleanSub`: the first child initializes the result; later children cut it out with a smooth
    transition inside `1.5 * detailSize` (`max(limitDist - childDist, parentDist)`), clamped to
    `limitDist` during ray-marching and sloped during normal computation (so the DE gradient stays
    correct near cut surfaces).
- When a node's `level` drops below the stack depth, frames pop and merge upward until the
  root frame at level 0 holds the final scene distance.
- A `hybrid` node evaluates the whole combined sequence at once and marks its fractal children to
  be skipped (`numberOfFractalsToSkip`).
- `closestObjectId`/`closestObjectSequence` (and the transformed point) bubble up with the winner,
  so shading, displacement and normals know which object was hit. If no leaf resolved, output is
  `objectId=0, seqIndex=-1, hasTransformedPoint=false`.

## Per-node material and blending

Each node has a `node_XXXX_material` parameter (see `InitNodeParams`); `material == -1` means "no
material" (object renders black — guard in `render_worker.cpp`), and group nodes may carry a
material that overrides all descendants. The hit object's material is resolved through
`objectData[objectId].materialId` at shading time (see [materials](03-materials.md)). Geometry
blending between objects of a union group is the per-node `smooth_de_combine_enable` /
`smooth_de_combine_distance` pair; there is no spatial *material* blending — the closest leaf's
material is used for the whole surface patch.

## Serialization in .fract files

There is no separate tree section and no `oT_` prefix in the current codebase: the tree is a flat
set of ordinary parameters named `node_XXXX_*`, where `XXXX` is the zero-padded node id:

| Parameter | Content |
| --- | --- |
| `node_XXXX_definition` | `"name,id,type,parentId,objectId,displayOrder"` (comma-separated string) |
| `node_XXXX_position` / `_rotation` / `_scale` / `_repeat` | local transform (double/vec3) |
| `node_XXXX_material` | material id (int, -1 = none) |
| `node_XXXX_enabled` | visibility flag (bool) |
| `node_XXXX_detail_level_multiplier` | per-node LOD |
| `node_XXXX_julia_mode` / `_julia_c` / `_fractal_constant_factor` / `_initial_waxis` / `_formula_maxiter` | fractal params owned by the node |
| `node_XXXX_smooth_de_combine_enable` / `_distance` / `_type` / `_weight` | blending of this node's result into its parent group (`_type`: 0 polynomial, 1 weight morph; `_weight`: morph influence share) |
| `node_XXXX_formula_stop_iteration` | iteration-range restriction (used by hybrid sequences / migrated `repeat_from`) |

All are registered by `InitNodeParams(nodeId, par)` (`src/initparameters.cpp` ~L2126); the UI's
`StoreTreeToParams()` rewrites definitions (embedding DFS `displayOrder` as 6th field), syncs
`_enabled`, and deletes `node_*` parameters of removed nodes. Fractal leaves keep their formula and
formula-specific values in the per-fractal containers (see
[fract file format](../02-parameters-and-files/02-fract-file-format.md)); primitives keep theirs in
`primitive_<type>_<NNN>_*` parameters referenced by the node's `objectId`.

## Migration from legacy settings

`cObjectsTreeMigrator` (`src/objects_tree_migrator.*`) rebuilds the tree from files up to v2.34.
Highlights (verified in code):

- While decoding, temporary legacy parameter names (`boolean_operator_N`, `julia_mode_N`,
  `formula_position_N`, `primitive_*_N_position`, `repeat_from`, ...) are injected/recognised
  (`InjectTemporaryLegacy*Params`, `IsTemporaryLegacyParamName`,
  `TryResolveLegacyFractalParam` redirects e.g. `formula_2` to the base name in fractal container
  #2). The raw file text is scanned to distinguish explicit values from injected defaults.
- `MigrateToObjectsTree()` creates node trees: single fractal -> one node; boolean mode with m
  fractals -> a left-associative chain of boolean nodes (legacy op ints: 0->Mul, 2->Sub, else Add)
  with fractal leaves; hybrid mode -> a `hybrid` root carrying the legacy `formula_material_id` and
  global `fractal_position/rotation/repeat`, plus fractal children. Legacy `repeat_from` wrap-around
  is emulated by per-formula `formula_stop_iteration` ranges (`MigrateRepeatFromToIterationRanges`).
- Primitives are sorted by `calculation_order` (stable sort preserving legacy tie-breaking), get
  auto-assigned object ids, and are chained onto the fractal root through boolean nodes mapping
  legacy `AND/OR/SUB/RevSUB`; RevSUB operand order is reproduced with `displayOrder` swaps. Vector
  primitive scale is reduced to its first component (nodes store a uniform double scale).
- `FlattenBooleanAddGroups()` merges nested union groups into one (reparenting leaves, creating a
  new `booleanAdd` root named "fractals"/"primitives" that receives the global
  `fractal_*`/`all_primitives_*` transforms when the group is homogeneous), deletes empty groups,
  and temporary legacy parameters are finally removed.
- **Light nodes (2.36+)**: `cObjectsTreeMigrator::CreateLightNodesForLegacyLights()` runs for every
  file `fileVersion < 2.36` (a block in `Compatibility2()` after the pre-2.35 tree migration). For
  each `lightN_is_defined` with no bound light node it appends a `light` leaf at the World root with
  `objectId = N`; the node position is seeded from the legacy `lightN_position` (camera-relative
  lights keep the node at the origin), so the node reproduces the exact pre-tree world position -
  in absolute mode `cLight::ApplyNodeTransform()` uses the node position as the light position and
  ignores `lightN_position` (old values otherwise unchanged). It also folds the two enable switches
  into one:
  `node_XXXX_enabled = lightN_enabled`, then `lightN_enabled := true` (the tree Enable checkbox
  becomes the master). Files written by the current 2.36-dev tree before this feature are not
  migrated; since a light without a node is ignored by `cLights::Set()`, such dev-stage scenes
  render without their lights (accepted, development-version only).

## Objects tree UI

`cObjectsTreeWidget` (dock content of [interface/docks](../09-interface/02-docks.md)):

- `QTreeWidget` with columns `Icon | Name | Type | Material | Enable | ID | Object ID`
  (`treeCol`/`treeData` indices in the header). Nodes are editable by name; the Type column shows
  a label per node type.
- Toolbar/slots: **Add group** (dialog: Hybrid fractal / Boolean ADD / Boolean MUL / Boolean SUB,
  each with a purpose tooltip), **Add fractal**, **Add primitive** (icon+description selector, see
  [primitives](02-primitives.md)), **Add light** (since 2.36: type dialog directional/point/spot/
  projection/beam; allocates the next free light number as the node objectId and calls
  `InitLightParams`, so node and `lightN_*` set are created together), **Delete object** (a light
  node also deletes its whole `lightN_*` parameter set), **Duplicate object** (deep subtree copy
  via `CollectSubtreeFromParams()`/`DuplicateNodesInParams()` which reallocates node ids, object
  ids, per-fractal containers — and, for light nodes, the light number plus the `lightN_*` values).
- **Drag & drop** re-parenting (`cDragDropTreeWidget`: drop above/on/below an item), context menu
  with *Rename* and *Change boolean operator* (converts ADD/MUL/SUB in place and rewrites
  `node_XXXX_definition`). Leaf-only placements are validated: primitives and lights cannot be
  dropped into a `hybrid` group, and lights (like primitives) are leaves - they cannot become a
  parent (drop-on-item requires a group type).
- **Enable checkbox** per node (writes `node_XXXX_enabled`; disabled nodes are skipped entirely by
  the renderer, together with their subtree).
- **Material thumbnail** per node (mini `cMaterialWidget`; hidden for children of hybrid groups and
  for `material == -1`); left-click opens the modal material manager which writes
  `node_XXXX_material`. Light nodes instead show a **rectangular light-color swatch** in that
  column (click → color dialog writing `lightN_color`), and their tree icon reflects the current
  `lightN_type` (`:/navigation/icons/light_*.svg`).
- **Node editor** below the tree (rebuilt on selection, values read back on change): fractal nodes
  embed the standard formula editor (`cFractalObject`, bound to the per-fractal container) plus
  general object parameters and fractal calculation parameters renamed to the `node_XXXX_` prefix;
  primitive nodes load `formula/ui/primitive_<type>.ui`; light nodes embed a `cLightEditor` in tree
  placement mode (`SetPlacementMode(true)`: the light-local position inputs are hidden while the
  node owns the world placement; the camera-relative and target-point checkboxes are restored and,
  when set, re-expose camera-frame position offsets / an absolute world target point - see
  [lights](../06-visual-effects/02-lights.md)) plus the general object parameters with the
  geometry-only fields hidden (repeat, detail level multiplier and the whole smooth DE combine
  group make no sense for a light); group nodes
  show the general parameters
  (repeat fields hidden for boolean groups), calculation parameters, and for hybrids a **sequence
  preview** table (iteration number -> formula icon, generated with the real
  `cHybridFractalSequences` logic).
  Editor bindings are plain widget object names (`node_XXXX_*`, `primitive_<type>_<n>_*`), so the
  widget keeps its names even when the parameter set is gone. To protect against that the widget
  stores the editor's bound node identity (`currentEditorNodeId/Type/ObjectId`) and
  `cObjectsTreeWidget::SynchronizeInterface()` drops a **stale editor** (`discardEditorWidget()`,
  validated by `editorMatchesCurrentTree()`): in write mode the tree is rebuilt first (UpdateTree)
  and the editor is discarded if its node vanished or changed type/object id - this is what used to
  flood the log with `Get()/HasScript()/Set(): element ' "node_0003_..." ' doesn't exists` warnings
  after File -> New (or any settings load) while a box/primitive node from the previous scene was
  selected. Read mode applies the same guard defensively before writing widget values back.
 - **Tree rebuild and index widgets**: `UpdateTree()` attaches per-cell widgets (`cMaterialWidget`
   thumbnails, type `QLabel`s, enable `QCheckBox`es) with `QTreeWidget::setItemWidget()`. Qt documents
   the view as taking ownership, but `QTreeWidget::clear()` does not delete them - they remain children
   of the tree's viewport. Because write-mode synchronization runs on **every animation frame**
   (`UpdateCameraAndTarget` → `cInterface::SynchronizeInterface`), the orphaned widgets used to
   accumulate linearly, slowing down widget-tree traversal (interface sync, event delivery, painting)
   and leaking memory throughout a UI-mode animation. `UpdateTree()` therefore deletes the first-level
   viewport children right after `clear()` (`qDeleteAll(viewport()->findChildren<QWidget*>(
   Qt::FindDirectChildrenOnly))`; recursive deletion would double-free, since a parent cell widget
   already deletes its own children).
- **Viewport preview**: the rendered image widget overlays primitive wireframes (`wireFrameShape`,
  24 segments per circle) and object origin crosses for the selected node; light nodes get no
  generic gizmo (the per-light markers from `DisplayAllLights` already include their own wireframe
  and cross, so `DisplayAllPrimitives` skips `enumNodeType::light`). The checkbox state is persisted
  (`show_wireframe_lights`, `paramApp`) and re-applied to the `RenderedImage` in
  `cObjectsTreeWidget::AssignSpecialWidgets`, so the overlay is active right after startup;
  a single-shot `autoRefreshTimer` (period `auto_refresh_period`) re-renders the preview when object parameters
  change; the mouse-click function combo lists tree objects (built from `GetListOfNodes`), and
  the chosen node can be dragged directly in the viewport (`clickPlaceObject` →
  [Navigation: dragging objects](../07-camera/02-navigation.md#dragging-objects-primitives-and-lights-with-the-mouse)).

## See also

- [Primitives](02-primitives.md) — the `primitive` leaf nodes
- [Materials](03-materials.md) — per-node material assignment and resolution
- [Hybrid fusions and sequences](../03-fractal-core/03-fusions-and-sequences.md)
- [Distance estimator](../03-fractal-core/01-distance-estimator.md) and
  [transformations](../03-fractal-core/04-transformations.md)
- [Fract file format](../02-parameters-and-files/02-fract-file-format.md) and
  [compatibility/import](../02-parameters-and-files/03-compatibility-and-import.md)
- [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md)
- [Code architecture](../01-overview/02-code-architecture.md)
