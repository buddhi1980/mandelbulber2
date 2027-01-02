# Materials

A **material** describes how a surface/object looks: base colors, shading response, transparency,
texture slots, fractal-coloring settings and gradient palettes. Materials are stored as ordinary
scene parameters (`mat<N>_*`), collected into a `std::vector<cMaterial>` at render-start, and bound
to scene nodes by id ([object tree](01-object-tree.md)).

| Area | Files |
| --- | --- |
| Material container | `src/material.h`, `src/material.cpp` (`cMaterial`, `CreateMaterialsVector`) |
| Parameter defaults | `src/initparameters.cpp` (`InitMaterialParams`, `DeleteAllMaterialParams`) |
| List model | `src/material_item_model.*`, `src/material_item_view.*` |
| Widgets | `qt/material_editor.*`, `qt/material_manager_view.*`, `qt/material_selector.*`, `qt/material_widget.*` |
| Preset files | `deploy/share/mandelbulber2/materials/*.fract` (user copies under the data dir `materials/`) |
| GPU structs | `opencl/material_cl.h` (`sMaterialCl`, built by `src/opencl_textures_data.cpp` and the OpenCL buffer writer) |

> Note: the struct is `cMaterial` (`src/material.h`) — the older name `sObjectMaterial` no longer
> exists in the tree.

## Structure of `cMaterial`

Fields of `cMaterial` grouped by role (exact member names from `src/material.h`; every one maps to
a `mat<N>_<name>` parameter via `cMaterial::Name(name, materialId) == "mat%1_" + name`):

**Colors**

| Field | Parameter example | Meaning |
| --- | --- | --- |
| `color` | `mat1_surface_color` | base surface color |
| `specularColor` | `mat1_specular_color` | specular highlight color |
| `luminosityColor` | `mat1_luminosity_color` | emission color |
| `transparencyColor`, `transparencyInteriorColor` | `mat1_transparency_color`, `..._interior_color` | filter colors for surface/volume transparency |
| `reflectionsColor` | `mat1_reflections_color` | tint applied to reflections |
| `gradientSurface/Specular/Diffuse/Luminosity/Roughness/Reflectance/Transparency` | `mat1_surface_color_gradient`, `mat1_specular_gradient`, ... | 7 `cColorGradient` palettes, enabled by the matching `*_gradient_enable` flags |

**Shading response**

| Field | Parameter | Meaning |
| --- | --- | --- |
| `shading` | `mat1_shading` | diffuse shading amount (0 = unlit color) |
| `specular`, `specularWidth`, `specularPlasticEnable` | `mat1_specular*` | plastic-style specular |
| `specularMetallic`, `specularMetallicRoughness`, `specularMetallicWidth`, `metallic` | `mat1_specular_metallic*` | metallic BRDF-ish highlight |
| `surfaceRoughness`, `roughSurface` | `mat1_surface_roughness`, `mat1_rough_surface` | normal perturbation for rough surfaces |
| `reflectance`, `fresnelReflectance` | `mat1_reflectance*` | mirror reflection strength (+ Fresnel falloff toggle) |
| `luminosity`, `luminosityEmissive` | `mat1_luminosity*` | self-emission and whether it lights GI |
| `iridescenceEnabled`, `iridescenceIntensity`, `iridescenceSubsurfaceThickness` | `mat1_iridescence_*` | thin-film iridescence (`shader_iridescence.*`) |
| `subsurfaceScattering`, `insideColoringEnable` | `mat1_subsurface_scattering`, `mat1_inside_coloring` | SSS flag / coloring of transparent interiors |

**Transparency / volume absorption**

| Field | Parameter | Meaning |
| --- | --- | --- |
| `transparencyOfSurface` | `mat1_transparency_of_surface` | surface refraction pass-through |
| `transparencyOfInterior` | `mat1_transparency_of_interior` | volumetric absorption strength in the interior |
| `transparencyIndexOfRefraction` | `mat1_transparency_index_of_refraction` | IOR (n1 material vs air) |

There are no fields literally named "absorption/scattering"; the volumetric roles are covered by
`transparencyOfInterior` (+ interior color, fog system) and `subsurfaceScattering`.

**Palette / fractal coloring**: `useColorsFromPalette`, `coloring_speed`, `paletteOffset`
(`mat1_coloring_palette_offset`), and a full `sFractalColoring fractalColoring` struct populated
from the 61 `mat<N>_fractal_coloring_*` parameters registered in `InitMaterialParams` (algorithm,
orbit trap, xyz/rad channels, weights, min/max color value, ...). When `use_colors_from_palette` is
on, the shader runs the fractal coloring with the *material* as palette owner and maps the result
onto this material's gradients — details in [coloring](../06-visual-effects/01-coloring.md).

**Texture slots** (each a `cTexture` + `use_*` flag + intensity, details in
[textures](04-textures.md)): color, diffusion(albedo), luminosity, displacement
(`displacementTextureHeight`), normal map (`normalMapTextureHeight`,
`normalMapTextureFromBumpmap`, `normalMapTextureInvertGreen`), reflectance, transparency
(+ `transparencyAlphaTexture`), roughness — with extra `*_intensity_vol` weights for the volumetric
pass. Mapping geometry per material: `textureMappingType`, `textureCenter`, `textureScale`,
`rotMatrixTexture` (`mat1_texture_rotation`), `textureFractalize` + start iteration + cube size,
animation: `mat1_texture_animation_blend/speed`.

**Per-material Perlin noise** (procedural channel modulator): `perlinNoiseEnable`, iterations,
period, position offset, rotation, value offset, `perlinNoiseAbs`, and per-channel enable/intensity/
invert triples for color, luminosity, displacement, reflectance, transparency color/alpha (+vol) —
computed in `src/shader_perlin_noise_for_shaders.cpp` / `opencl/engines/perlin_noise.cl`.

## Building and resolving materials

- `InitMaterialParams(materialId, par)` registers all defaults; the static list
  `cMaterial::paramsList` enumerates every material parameter name (used for save/load filtering).
- `CreateMaterialsVector(params, materials, loadTextures, quiet, useNetRender)`
  (`src/material.cpp` ~L720): scans `mat<N>_is_defined` to find the maximum index, resizes the
  vector (so **material ids are direct array indices**, gaps hold default-constructed materials),
  constructs each defined `cMaterial(id, ...)` — the constructor copies all fields from the
  container and optionally loads the texture files — and force-defines `mat1` when missing (it is
  the default fractal material).
- Shading-time resolution: the distance traversal returns the hit `objectId`; the worker looks up
  `data->objectData[objectId].materialId` and takes `&data->materials[matId]`
  (`src/render_worker.cpp` ~L1065-1070 surface pass, ~L1352-1357 volumetric pass). A negative or
  out-of-range id yields `material == nullptr` and the shader renders the object black / skips it.
- Assignment: objects-tree nodes store `node_XXXX_material`; a group node with a material (id != -1)
  overrides every descendant, "no material" is `-1` (see `GetNodeDataListForRendering`). The legacy
  `formula_material_id` / `primitive_*_material_id` keys exist only for the pre-v2.35 migration.

## Blending between objects

Materials themselves are **not blended spatially**: a surface sample gets exactly one material (the
closest leaf's). What *looks* like material blending comes from geometry:

- `node_XXXX_smooth_de_combine_enable` / `node_XXXX_smooth_de_combine_distance` produce a smooth
  union (opSmoothUnion) inside boolean groups, so two objects with different materials merge with a
  fillet; the winner's material is chosen by the closer raw distance (`mergeChildIntoParent` in
  `src/calculate_distance.cpp`).
- The same blending logic exists in OpenCL (`opencl/engines/calculate_distance.cl` frame merges).
- Texture *animation* blending (`mat1_texture_animation_blend`) is unrelated to objects — it mixes
  consecutive image frames (see [textures](04-textures.md)).

## Morphing over time

There is no dedicated "material morph" engine; material parameters are normal parameters, and each
is registered with a per-parameter interpolation type
(`parameterContainer::enumMorphType`: `morphNone`, `morphLinear`, `morphLinearAngle`,
`morphCatMullRom(Angle)`, `morphAkima(Angle)` — `src/one_parameter.hpp` ~L53). Colors, intensities
and texture parameters mostly use `morphAkima`/`morphLinear`, so a keyframe animation carrying
several `mat<N>_*` rows smoothly morphs one material into another across frames
([keyframes](../08-animation/01-keyframes.md)). `morphNone` entries (`mat1_name`, texture file
paths, `is_defined`, ...) switch hard.

## Presets: files on disk, load and save

- Shipped presets are **`.fract` settings files, not `.json`** (verified: 19 files in
  `deploy/share/mandelbulber2/materials/`, e.g. `gold.fract`, `glass.fract`, `metal.fract`,
  `water.fract`, `example of textured material.fract`). Format = a normal compact Mandelbulber
  settings file (`# Mandelbulber settings file`, `# only modified parameters`,
  `[main_parameters]`) containing only `mat1_*` keys, e.g.:

  ```text
  mat1_fresnel_reflectance true;
  mat1_name gold;
  mat1_reflectance 0,72;
  mat1_surface_color ff00 b200 1700;
  mat1_specular_metallic_roughness 0,2;
  ```

- On first run (or when the user folder is emptied) `RetrieveExampleMaterials()`
  (`src/system.cpp` ~L685) copies them from the shared dir to the *user* materials folder
  (`systemDirectories.GetMaterialsFolder()`, `src/system_directories.hpp` ~L54).
- **Load** (`cMaterialManagerView::slotLoadMaterial`, `qt/material_manager_view.cpp`): file dialog
  with filter `Fractals (*.txt *.fract)`, multi-select, defaults to the materials folder; each file
  is decoded with `cSettings(formatFullText)` into a temp container and inserted via
  `cMaterialItemModel::insertRowWithParameters()` (a free `mat<N>` index is found by the model).
- **Save** (`slotSaveMaterial`): the selected material's settings text is re-decoded, then every
  name in `cMaterial::paramsList` is copied from `mat<N>_*` to `mat1_*` (renumbering to id 1),
  rendered through `cSettings(formatCondensedText)` and written with suggested name
  `mat1_name` + suffix `.fract` into the materials folder.

## UI layer

- `cMaterialItemModel` (`src/material_item_model.*`): a `QAbstractListModel` over the global
  parameter container; one row per defined material; `data()` returns the material's settings text
  (so editing round-trips through `cSettings`), `materialIndex()`/`getModelIndexByMaterialId()`
  translate rows <-> mat ids; `Regenerate()` rescans `mat<N>_is_defined`.
- `cMaterialManagerView` (`qt/material_manager_view.*`): dialog/dock panel with the grid view plus
  buttons New / **No material** (emits selection `-1`) / Delete (last material cannot be deleted) /
  Edit / Load / Save; emits `materialSelected(matIndex)` and `materialEdited()`.
- `cMaterialEditor` (`qt/material_editor.*`): the full parameter form for one material (bound via
  `AssignMaterial(params, index)`); the fractal-coloring algorithm combo drives sub-panel
  visibility. It is embedded by the manager's *Edit* dialog and by the main materials tab.
- `cMaterialWidget` (`qt/material_widget.*`): thumbnail that periodically re-renders a small
  preview of the material applied on a **"default" mandelbulb fractal** (a
  `cThumbnailWidget` subclass; accepts either a container+index or a raw settings string) — used in
  the manager grid and in the objects-tree Material column. The preview builds its own parameter
  container; its light comes from `InitDefaultSceneLight()`, so the scene has both `light1_*`
  parameters and a `light` tree node (2.36+ requirement — without the node the preview object
  renders black). Rendered previews are cached as PNGs under the user `thumbnails/` folder, keyed
  by a hash of the settings text — an outdated cache can mask preview regressions on a developer
  machine; a fresh (isolated) HOME always shows them.
- `cMaterialSelector` (`qt/material_selector.*`): composite widget (thumbnail + label) acting as a
  normal "parameter widget": its value is a material id, synchronized by
  `cSynchronizeInterface` (`src/synchronize_interface.cpp` ~L588); clicking it opens the material
  manager. This is how `.ui` forms (e.g. old object/fractal panels) bind a material to an object.

## Gradient-based coloring from materials

`shader_surface_color.cpp` (and `opencl/engines/shader_surface_color.cl`) per surface point:
computes the palette color index from fractal orbit data when `useColorsFromPalette` (with
`coloring_speed` and `paletteOffset`), then for every channel with `*GradientEnable` replaces the
scalar/vector material value with `gradientX.GetColorFloat(colorPosition)` — surface, specular,
diffuse, luminosity, roughness, reflectance, transparency gradients (`cColorGradient`,
`src/color_gradient.h`, string form `"<pos> <hexRRGGBB> ..."`). See
[coloring](../06-visual-effects/01-coloring.md) for the color-index generation side.

## See also

- [Object tree](01-object-tree.md) — per-node assignment and group override
- [Textures](04-textures.md) — the texture slots referenced here
- [Coloring](../06-visual-effects/01-coloring.md), [Lights](../06-visual-effects/02-lights.md),
  [AO/GI](../06-visual-effects/03-ao-gi.md), [Volumetrics](../06-visual-effects/05-volumetrics.md)
- [Parameter system](../02-parameters-and-files/01-parameter-system.md)
- [Keyframes](../08-animation/01-keyframes.md)
- [Dialogs](../09-interface/03-dialogs.md)
