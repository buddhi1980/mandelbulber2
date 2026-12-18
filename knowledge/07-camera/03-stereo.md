# Stereoscopic Rendering

Stereoscopic output is implemented in `src/stereo.h/.cpp` (class `cStereo`) on the CPU side and
mirrored in `opencl/engines/stereo.cl` on the GPU side. A stereo "mode" only decides **how the two
eye views are laid out in the final image**; the two virtual eyes themselves are always generated
the same way: by offsetting the primary ray origin sideways by `stereo_eye_distance` and,
optionally, converging the rays with `stereo_infinite_correction`. There is no third-eye/6DoF/VR
device mode - VR headsets are served indirectly by combining equirectangular/fisheye projection
with the side-by-side or top-bottom layouts.

## Modes

The real enum is `cStereo::enumStereoMode` (`src/stereo.h` L52-L60) - note it lives in the class,
not in `fractal_enums.h`:

| Enum value | Number | UI label (Image adjustments dock) | Layout |
| --- | --- | --- | --- |
| `stereoDisabled` | -1 | (group unchecked) | single view |
| `stereoLeftRight` | 0 | "Left - right" | left eye in left half, right eye in right half (glasses-free SBS displays/TVs); image width doubled |
| `stereoTopBottom` | 1 | "Top - bottom" | left eye in the top half (imagePoint.y ≥ 0), right eye in the bottom half; image height doubled |
| `stereoRedCyan` | 2 | "Anaglyph - red/cyan" | single full-size image mixed for red/cyan glasses |
| `stereoLeftEyeOnly` | 3 | "Left eye only" | one full-resolution image containing only the view that `stereoLeftRight` puts on the **left half** (tooltip: "the same image as the corresponding half of the Left-right mode", so both eyes can be rendered separately, e.g. on two computers). Internally `WhichEye` returns `eyeRight` here (source comment at `src/stereo.cpp` L138) - the eye enum naming is mirrored relative to screen halves, see note below |
| `stereoRightEyeOnly` | 4 | "Right eye only" | the other half's view, same trick |

Note on eye naming vs screen halves: `cStereo::WhichEye` maps image x ≥ 0 to `eyeLeft` and
top-bottom y ≥ 0 to `eyeLeft` (`src/stereo.cpp` L129-L143), while `CalcEyePosition` offsets
`eyeLeft` along `viewVector × top` (i.e. opposite to `camera − side` for `eyeRight`), so the
**left half of the final canvas ends up showing the view from the camera's left side** - the
standard SBS layout; only the enum names read mirrored.

Where configured: **"Image adjustments" dock** (`qt/dock_image_adjustments.*`), group
`groupCheck_stereo_enabled` ("Stereoscopic rendering"), containing `comboBox_stereo_mode`,
`logedit_stereo_eye_distance`, `spinbox_stereo_infinite_correction`,
`checkBox_stereo_swap_eyes` (the dock, not the menu; the File menu only has the save-related
"stereoscopic in separate files" option inside the image save dialog). The widgets are plain
automated widgets bound to scene parameters, so stereo state can be keyframed/randomized.

## Parameters

| Parameter | Default | Role |
| --- | --- | --- |
| `stereo_enabled` | false | master switch (`cRenderJob::Init` maps it to `stereoDisabled`) |
| `stereo_mode` | `stereoLeftRight` | layout enum above |
| `stereo_eye_distance` | 0.1 | half-separation: each eye is offset **±distance** along the ray's side vector; tooltip recommends ~1-5% of distance to the object |
| `stereo_swap_eyes` | false | negates distance and correction (fixes crossed eyes) |
| `stereo_infinite_correction` | 0.0..10 | convergence/parallax of the far background (see below) |
| `stereo_actual_eye` | eyeNone | `paramOnlyForNet`: forces a single eye on netrender clients |
| `stereoscopic_in_separate_files` | false | app parameter: when saving, an L/R image is split into `<name>_left.png` / `<name>_right.png` (`src/files.cpp` ~L279) |

## Eye ray geometry

In `cRenderWorker::doWork()` (`src/render_worker.cpp` L156-L310) and the OpenCL engines
(`fast_engine.cl` ~L241-L295):

1. **Which eye renders this pixel**: `WhichEye(imagePoint)` by the sign of the image point
   (x for left-right, y for top-bottom); on GPU this is `StereoWhichEye()` selected by the
   `STEREO_LEFTRIGHT` / `STEREO_TOPBOTTOM` compile defines (`src/opencl_engine_render_fractal.cpp`
   `SetParametersForStereoscopic`, ~L914). For anaglyph, see the mixing section.
2. **Coordinate fold**: `ModifyImagePoint()` maps the pixel back to the full-eye normalized range
   (left-right: `x = fmod((x+0.5)*2, 1) − 0.5`; top-bottom mirrored on y), while
   `ModifyAspectRatio()` halves/doubles the aspect so each eye keeps the scene's true proportions.
3. **Ray origin**: `CalcEyePosition(camera, viewVector, top, stereo_eye_distance, eye)`
   (`src/stereo.cpp` L57): `side = normalize(viewVector × top)`; left eye = camera + side·d,
   right = camera − side·d. For **equirectangular** the offset is attenuated near the poles:
   `stereoIntensity = 1 − (imagePoint.y·2)^10`. For **fish-eye-cut** (fulldome) the offset is
   instead the average of camera-right and per-ray side vectors, `±0.5·(right + side)·d`
   (`render_worker.cpp` L272-L295; the layout is a circular fisheye so the halves are wedges, not
   rectangles).
4. **Ray convergence** ("infinite distance correction", `ViewVectorCorrection`, stereo.cpp L216
   and stereo.cl L52): in three-point mode the view vector is tilted sideways in camera space by
   `correction/10 · sqrt(1 − rxz²)` (left eye −, right eye +), which rotates the two frusta
   inward so that the *background* separates by roughly that many tenths of the image width; in
   the other projections the view vector is rotated around the camera's up axis by
   `±correction/(10π)`. Higher values push far objects "behind" the screen plane; the tooltip
   suggests ≈0.4 for a 24" display.

## Anaglyph (red/cyan) algorithm

Color mixing (`MixColorsRedCyan`, stereo.cpp L75):

```
out.R = right.R;   out.G = left.G;   out.B = left.B
```

i.e. the red channel carries the right eye and green+blue the left eye - standard
red(left)/cyan(right) anaglyph. Two assembly paths exist:

- **Single pass inside the pixel loop** (used when no post-effects need full-frame data): the
  pixel loop repeats `GetNumberOfRepeats()` = 2 times per pixel (`render_worker.cpp` L175,
  `WhichEyeForAnaglyph(&eye, repeat)` L271); OpenCL does the same with `STEREO_REYCYAN` inside
  one work item (`full_engine.cl` ~L533-L560: first eye stores its s1/s2, second stores s0 then
  writes the mixed pixel).
- **Two full passes** (`twoPassStereo`) when screen-space AO or classic DoF is active, because
  those post-effects cannot be computed per-pixel from one eye's data
  (`cRenderJob::GetNumberOfRepeatsOfStereoLoop`, render_job.cpp ~L814): pass 1 renders the left
  eye into a copy (`StoreImageInBuffer`), pass 2 renders the right eye and `MixImages()` blends
  the buffers pixel-wise with `MixColorsRedCyan16`. During the passes `ForceEye(left/right)` and
  the `stereo_actual_eye` parameter pin a single eye (also used by netrender clients,
  `SetupStereoEyes`, render_job.cpp L828-L860).

Thumbnail previews (`qt/thumbnail_widget.cpp` ~L168) always force `stereo_mode` to red/cyan when
they render thumbnails of stereo-enabled scenes.

## Post-effects and the eye halves

Because left-right / top-bottom packs two independent views into one buffer, every post-pass that
reads neighbourhoods is run **twice, once per eye half**, so blurs never bleed across the eye
divide:

- CPU `cRenderer::RenderSSAO()` and `RenderDOF()` (`src/render_image.cpp` ~L289-L335) call
  `stereo.GetRegion(resolution, eye)` and set that region before each pass; the DoF blur radius is
  additionally scaled by the region size (`DOFRadius * (region.width + region.height) / 2000`).
- The OpenCL job does the same for SSAO and the post-filter chain (`RenderSSAOWithOpenCl`,
  `RenderPostFiltersWithOpenCl` per region, `src/render_job.cpp` ~L622-L660). MC-DoF
  (`RenderDOFWithOpenCl`) works per pixel and needs no split.
- This is exactly why the anaglyph mode tooltip recommends "Fast" AO over SSAO while exploring:
  with SSAO (or classic DoF) anaglyph rendering switches to the full-frame two-pass mode instead
  of the cheap per-pixel repeat loop.

## Live display behaviour

With mode = red/cyan and stereo enabled, the main window simply shows the mixed image:
`anaglyphMode` is computed from the scene parameters (`src/rendered_image_widget.cpp` ~L355) and
`paintEvent()` then skips drawing the mouse crosshair overlay (`if (!anaglyphMode)
DisplayCrosshair();`, ~L116) so the white cursor lines do not split into two ghost images.
With left-right mode the crosshair overlay instead draws its guides at 1/4, 1/2 and 3/4 of the
canvas (L953-L964), and the "sweet spot" angles (see [01-camera.md](01-camera.md)) exist to offset
the stereo sweet spot for panorama viewing.

## Output assembly summary

| Stage | Function | Notes |
| --- | --- | --- |
| resolution | `ModifyImageResolution` | ×2 width (LR) or ×2 height (TB), applied in `cRenderJob::InitImage`-path so the saved file contains both eyes |
| per-pixel eye selection | `WhichEye` / `StereoWhichEye` | sign of folded image point |
| region mapping (post-effects/saving) | `GetRegion(imageResolution, eye)` | left/right or top/bottom quadrant of the final canvas |
| anaglyph mix | `MixColorsRedCyan[16]` / kernel | R=right, G+B=left |
| file split | `SaveImage` + `stereoscopic_in_separate_files` | writes `_left` / `_right` files via `GetStereoLeftRightImages` (`src/files.cpp` L279+) |

## Related parameters and animation

`stereo_enabled`, `stereo_mode`, `stereo_swap_eyes` are `paramStandard` with linear morph and
`stereo_eye_distance` / `stereo_infinite_correction` use Akima morphing (`src/initparameters.cpp`
L173-L179) - all of them are keyframeable, so convergence/parallax can be animated across a
keyframe flight. `stereo_actual_eye` is `paramOnlyForNet` (never user-edited; netrender and
two-pass machinery only).

## See also

- [01-camera.md](01-camera.md) - base camera/ray model the eyes are derived from
- [02-navigation.md](02-navigation.md) - anaglyph while exploring live
- [../09-interface/02-docks.md](../09-interface/02-docks.md) - Image adjustments dock
- [../06-visual-effects/04-dof.md](../06-visual-effects/04-dof.md) and
  [../06-visual-effects/03-ao-gi.md](../06-visual-effects/03-ao-gi.md) - why these force the two-pass anaglyph path
- [../05-rendering/03-netrender.md](../05-rendering/03-netrender.md) - one eye per client
- [../09-interface/03-dialogs.md](../09-interface/03-dialogs.md) - save dialog stereo option
