# Textures and Mapping

Mandelbulber's texture support is **image-texture based**: each material can bind bitmap files to
several functional slots (color, diffuse, luminosity, displacement, normal map, reflectance,
transparency, transparency alpha, roughness), project them onto surfaces with one of four mapping
modes, and modulate almost every channel with a per-material Perlin noise generator. There is no
library of "procedural texture types" (no voronoi/simplex/fbm texture kinds, no texture-formula
files — verified against `src/texture*.{hpp,cpp}`, `opencl/` and `formula/`); the procedural pieces
that do exist are Perlin noise and orbit-based texture fractalization.

| Area | Files |
| --- | --- |
| Bitmap container | `src/texture.hpp`, `src/texture.cpp` (`cTexture`) |
| Cache | `src/texture_cache.h/.cpp` (`cTextureCache`, global `gTextureCache`) |
| Mapping | `src/texture_mapping.hpp/.cpp`, `opencl/engines/texture_mapping.cl` |
| Texture enums | `src/texture_enums.hpp`, `opencl/texture_enums_cl.h` |
| CPU application | `src/shader_texture.cpp` (`cRenderWorker::TextureShader`), `src/shader_normal_map.cpp`, `src/displacement_map.cpp`, `src/shader_roughess_texture.cpp` [sic] |
| GPU application | `opencl/engines/shader_texture.cl`, `shader_texture_pixel_address.cl`, `shader_normal_map_texture.cl`, `bicubic_interpolation.cl`, `perlin_noise.cl`, `displacement_map.cl` |
| GPU data staging | `src/opencl_textures_data.cpp`, `opencl/material_cl.h` |
| Perlin noise | `src/perlin_noise_octaves.h`, `src/shader_perlin_noise_for_shaders.cpp`, `opencl/engines/perlin_noise.cl` |

## Image textures (`cTexture`)

`cTexture` (`src/texture.hpp`) holds an `sRGBFloat` bitmap (`bitmapFloat`) plus an 8-bit HDR copy
(`bitmapHDR`, `sRGBA8`, produced by `ComputeHDRBItmap()` for GPU upload). Loading (`texture.cpp`
constructor) tries in order:

1. **PNG** via a dedicated `LoadPNG()` path (accepts 16-bit depth images, converted /65536);
2. **Radiance HDR** (`.hdr`) via `cRadianceHDR`;
3. **anything Qt's `QImage` can read** (JPEG, PNG, ...) converted to `Format_RGB888` (/256).

File resolution before loading: NetRender client receives the file from the server
(`gNetRender->GetFileFromNetRender`); otherwise `AnimatedFileName()` expands frame numbers,
`FilePathHelperTextures()` resolves relative names against the shared/user textures folders -
except `http://`/`https://` values, which it returns unchanged (PR #1155; converting them to
native separators broke them on Windows, and the alternate-path search could silently substitute
a local file that happens to have the same name) - and such URLs are then fetched/cached by
`cResourceHttpProvider`. `FromQByteArray()` builds a texture from network data.

Sampling quality: `Pixel(x, y, pixelSize)` wraps coordinates (`WrapInt` — repeating addressing),
selects a **mipmap level** (`CreateMipMaps()`, halving pyramid; pixelSize ~ texel footprint, used
for GI/reflection rays to avoid aliasing) and applies **bicubic interpolation**
(`BicubicInterpolation`; GPU equivalent `opencl/engines/bicubic_interpolation.cl`), or
`LinearInterpolation` at finest level; `FastPixel(x,y)` is raw nearest access.
`Blend(other, weight, mode)` mixes two same-size textures — used for image-sequence animation
(see below). `NormalMap()` / `NormalMapFromBumpMap()` convert a texture into a tangent-space normal
perturbation on CPU.

Cache: `cTextureCache` (`src/texture_cache.h`) is a `QCache<QString, cTexture>` with a mutex;
`gTextureCache` is sized at startup from `maximum_texture_cache_size` MB (`src/main.cpp` ~L177).
Every successful load inserts into the cache, and constructors check it first.

**Animated textures**: a file name may embed `%` digits (e.g. `texture_%%%.png`);
`AnimatedFileName(filename, frameNo)` (`src/files.cpp` ~L621) substitutes the frame number
zero-padded to the width of the `%` run. Per material, `texture_animation_speed` maps render frame
(`frame_no`) to a sequence position `floor(frameNo*speed + 1e-9)`, and `texture_animation_blend`
additionally loads frame+1 and linearly mixes by the fractional part
(`AnimatedTextureFrames()` `src/files.cpp` ~L739, blending done in `cMaterial::setParameters`'
`loadTexture` lambda via `cTexture::Blend`).

## Texture slots (from-material enum)

`texture::enumTextureSelection` (`src/texture_enums.hpp`):

| Value | Slot | Role |
| --- | --- | --- |
| 0 | `texColor` | albedo / surface color modulation |
| 1 | `texDiffuse` | diffuse shading multiplier |
| 2 | `texLuminosity` | emission modulation |
| 3 | `texDisplacement` | bump/displacement of the DE distance |
| 4 | `texReflectance` | reflection strength modulation |
| 5 | `texTransparency` | transparency (color/absorption) modulation |
| 6 | `texTransparencyAlpha` | alpha transparency modulation |

The material header (`src/material.h`) exposes them as named `cTexture` members — `colorTexture`,
`diffusionTexture`, `luminosityTexture`, `displacementTexture`, `normalMapTexture`,
`reflectanceTexture`, `transparencyTexture`, `transparencyAlphaTexture`, `roughnessTexture` — each
guarded by a `use_*_texture` flag and scaled by a `<slot>_texture_intensity` factor (0 = texture
off, 1 = full; the "inverse" weight `1-intensity` blends with the flat material value).
`transparency*_intensity_vol` variants exist for the volumetric pass. Default file paths point into
the shared `textures/` folder (`InitMaterialParams`, `src/initparameters.cpp`).

The luminosity slot additionally supports a masking mode (`matN_luminosity_texture_multiply`,
bool, default off; PR #1147): instead of the default additive blend
(`base + tex * intensity`), the texture is multiplied with the luminosity colour or gradient —
`base * (tex * intensity + (1 - intensity))` — so dark texture areas extinguish the emission
(same scheme as the colour channel). The flag is applied in `ObjectShader`
(`src/shader_object.cpp` and `opencl/engines/shader_object.cl`) only when a luminosity texture
is loaded, and reaches the GPU kernel through `sMaterialCl::luminosityTextureMultiply`
(`opencl/material_cl.h`, a hand-maintained header); the checkbox lives in the material editor
texture group (`qt/material_editor.ui`).

## Mapping modes

`texture::enumTextureMapping` (`src/texture_enums.hpp`) — exactly four modes, per material
(`mat<N>_texture_mapping_type`, default `mappingPlanar`). The mapping is *from the material*, not
per-face like plane XY/XZ/YZ variants; there are no object-based/UV-mesh modes in the current code:

| Value | Mode | UV derivation (from `src/texture_mapping.cpp::TextureMapping()`) |
| --- | --- | --- |
| 0 | `mappingSpherical` | longitude `alpha/2pi`, latitude `-beta/pi` of the local point |
| 1 | `mappingCubic` | selects the dominant axis of the (object-rotated) **normal vector**, 6 cases pick the (u,v) plane and sign; for *displacement* (normal unknown) a position-based triplanar blend is used instead, see below |
| 2 | `mappingCylindrical` | `alpha/2pi` around, `-z` along the axis |
| 3 | `mappingPlanar` | `(x, y)` of the local point (XY projection; `-x` scaling keeps handedness) |

Common preprocessing for all modes: the point is moved into object-local space
(`objectData.worldToLocalMatrix`), tiling is applied with `repeatMod(repeat / absScale)` (same
convention as the geometry pipeline — [object tree](01-object-tree.md)), divided by the object's
`size`, rotated by the material's `rotMatrixTexture`, then scaled/offset by `textureScale` and
`textureCenter`. `TextureMapping()` can also return the tangent basis vectors (`textureVectorX/Y`)
needed for normal mapping; the OpenCL twin is `opencl/engines/texture_mapping.cl`.

The color texture can have a mapping of its own: with `mat1_color_texture_own_mapping` it uses
`mat1_color_texture_center/_scale/_rotation` instead of the common `mat1_texture_*` values, so a color
pattern can be animated without moving displacement or normal maps. `TextureMapping()` takes a
`colorTexture` flag for this; the mapping mode stays common to all textures.

## Texture fractalization

Per material: `textureFractalize` (bool), `textureFractalizeStartIteration`,
`textureFractalizeCubeSize` (`mat1_texture_fractalize_*`). In `CalculateDistanceFromObjectsTree` /
`FractalizeTexture()` (`src/displacement_map.cpp`) the *world* point is replaced by a point derived
from the fractal orbit (position at the chosen iteration, quantized to the cube size), so the
texture is warped along the fractal structure instead of being projected geometrically; a
`reduceDisplacement` factor comes back so displacement can be attenuated where fractalization
stretches the space. On the GPU the same logic lives in `shader_texture.cl`/`displacement_map.cl`.

## Application in the shaders

CPU side, per surface sample (`src/shader_texture.cpp` `cRenderWorker::TextureShader(input,
texSelect, mat)`): maps the point, reads the slot's `cTexture`, applies intensity blending and
optionally fractalized coordinates; results feed `shader_surface_color.cpp` (color/diffuse/
luminosity/reflectance/transparency), `render_worker.cpp` (roughness: `roughnessTexture` mixes the
surface gradient for `roughSurface` perturbation, ~L1108-1124; normal map applied ~L1131),
displacement inside the distance call, and fog/clouds shaders for transparency slots. The full
effect/usage list belongs to [lighting/shading](../06-visual-effects/02-lights.md) and
[coloring](../06-visual-effects/01-coloring.md).

GPU side: textures are serialized into the kernel input buffer by
`src/opencl_textures_data.cpp` and referenced from `sMaterialCl` (`opencl/material_cl.h`).
**Pixel addressing**: `opencl/engines/shader_texture_pixel_address.cl` provides
`TexturePixelAddress()` (float UV -> integer index) and `TexturePixelAddressInt()`, both wrapping
coordinates with modulo — including correct handling of negative indices (`size + (i % size) - 1`)
— plus a `pixelOffset` argument used by the bicubic tap fetches (`bicubic_interpolation.cl`) and
the normal-map kernel (`shader_normal_map_texture.cl`). Everything is under `#ifdef USE_TEXTURES`.

## Normal maps

`mat<N>_file_normal_map_texture` + `use_normal_map_texture`. The RGB channels encode a tangent-space
normal perturbed by `normal_map_texture_height` (amplitude, default 1.0);
`normal_map_texture_from_bumpmap` derives the normal from the luminance gradient instead
(greyscale bump map), and `normal_map_texture_invert_green` flips the G channel (OpenGL vs DirectX
convention). CPU: `shader_normal_map.cpp` / `cTexture::NormalMap*`; GPU:
`opencl/engines/shader_normal_map_texture.cl`. The result perturbs the shading normal only — the
silhouette is unchanged (compare with displacement below). Tangent basis comes from
`TextureMapping()` (cylindrical/spherical/planar return explicit X/Y vectors; cubic uses face
axes).

## Displacement (bump) maps

`mat<N>_file_displacement_texture` + `use_displacement_texture` + `displacement_texture_height`
(default 0.1, `src/initparameters.cpp`). `DisplacementMap()` (`src/displacement_map.cpp`, header
comment "Bump Map displacement by adding effect to existing distance") samples the texture at the
mapped point and adds `height * (pixel - baseline)` to the DE distance *inside* the distance
function (called from `CalculateDistanceFromObjectsTree` for each leaf hit, with the
`reduceDisplacement` factor from fractalization; GPU `displacement_map.cl`). Because it modifies
the distance field it changes the true silhouette and is sampled during normal computation too —
unlike normal mapping — but large values break the DE Lipschitz assumption and can cause artifacts
(the same caveat as noise perturbation, see
[distance estimator](../03-fractal-core/01-distance-estimator.md)).

### Cubic mapping + displacement (issue #824)

For shading-time channels cubic mapping selects the cube face from the surface normal, but inside
the distance function the normal is not yet known (computing it would require evaluating the
displacement first - circular dependency). The direction is also *not* needed for the push itself:
adding the bump to the DE displaces the surface along its gradient automatically. Only the
**face/UV selection** needs a direction. Solution: `CubicTriplanarBasis()` (`src/texture_mapping.cpp`,
GPU twin in `opencl/engines/texture_mapping.cl`, both mirroring each other) uses the normalized
object-local *position* as the direction proxy and blends the three axis-planar projections (same
uv conventions as the normal-based cubic case) with 4th-power axis weights
(`wi = |di|^4`, normalized). The blend is continuous, so the distance field has no cracks; the
+/- face switch at zero crossings is hidden under a vanishing weight. Cost: 3 texture fetches per
sample (CPU `displacement_map.cpp`, GPU `displacement_map.cl`; each fetch is skipped when its uv
is non-finite, weights renormalized over the valid ones). For convex, origin-centered shapes the
position matches the normal, so the result resembles classic cube mapping. This applies to the
displacement slot only - color/diffuse/etc. still use the normal-based selection in
`TextureMapping()`. Note the fast OpenCL engine (`clRenderEngineTypeFast`) does not compile the
texture/displacement path at all, so GPU tests of this feature must use the full/limited engines.

## Perlin noise (procedural channel modulator)

`src/perlin_noise_octaves.h` implements classic Perlin noise with octaves
(`cPerlinNoiseOctaves`, seedable). It is configured per material (`mat<N>_perlin_noise_*`: enable,
iterations, period, position offset, rotation, value offset, abs, and per-channel
enable/intensity/invert for color, luminosity, displacement, reflectance, transparency color and
alpha, plus `_vol` variants). Shaders mix the noise value into those channels
(`shader_perlin_noise_for_shaders.cpp` CPU; `opencl/engines/perlin_noise.cl` GPU);
`PerlinNoiseDisplacement()` adds it to the distance like a displacement map. This — together with
fractalization — is what plays the "procedural texture" role in the current engine.

## See also

- [Materials](03-materials.md) — where texture slots are defined
- [Object tree](01-object-tree.md) — transform/repeat feeding the mapping
- [Coloring](../06-visual-effects/01-coloring.md), [Lights](../06-visual-effects/02-lights.md),
  [AO/GI](../06-visual-effects/03-ao-gi.md), [Volumetrics](../06-visual-effects/05-volumetrics.md)
- [CPU and OpenCL engines](../01-overview/03-cpu-and-opencl-engines.md)
- [Rendering pipeline](../05-rendering/01-pipeline.md)
- [Assets & help](../09-interface/04-assets-help.md) — textures folder layout
