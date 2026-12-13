# Mandelbulber2 — Knowledge Base

Hierarchical documentation of how Mandelbulber2 works, from the general picture down to
individual algorithms and features. The content is derived from a direct analysis of the
program sources (`src/` core, `qt/` UI, `opencl/` GPU kernels, `formula/` data-driven
formula library). Documents describe algorithms, data flow and usage — not the code
itself — but they reference real class, function, parameter and enum names so you can
find them in the sources quickly.

Suggested reading order: start with the overview, then follow the pipeline of a render
job (parameters -> fractal math -> objects -> rendering -> effects), and use the last
chapters for interactive features (camera, animation, UI).

Conventions used throughout:

- Statements describe the code as of Mandelbulber **2.36** development (master branch after the
  2.35 release, December 2026; the version string in `src/system.hpp` still reads "2.35" until the
  release-time bump, but features merged to master are slated for 2.36).
- Real class, parameter and enum names are used (`cRenderJob`, `params::enumAOMode`, ...).
  Where a plausible-sounding name does **not** exist in the sources (a common source of
  folklore about this program), the documents call that out explicitly — e.g. there is no
  `sFractalParams` struct (it is `sParamRender`), no "fusion modes" (hybrid sequences
  replaced them), no keyframe `eKeyframeTrackType` (it is `enumMorphType`).
- Each file ends with a "See also" list of relative links to related topics.

Total: 38 topic documents in 9 numbered areas.

## 01 — Overview

- [What is Mandelbulber](01-overview/01-what-is-mandelbulber.md) — purpose, features, platforms, builds, runtime modes.
- [Code architecture](01-overview/02-code-architecture.md) — module map, main classes, startup and data flow.
- [CPU and OpenCL engines](01-overview/03-cpu-and-opencl-engines.md) — the dual-implementation strategy, GPU kernel assembly, device handling.

## 02 — Parameters and files

- [Parameter system](02-parameters-and-files/01-parameter-system.md) — sFractalParams, cOneParameter, defaults, UI synchronization, undo.
- [.fract file format](02-parameters-and-files/02-fract-file-format.md) — sections, encoding, thumbnails, saving/loading.
- [Compatibility and import](02-parameters-and-files/03-compatibility-and-import.md) — legacy versions, Mandelbulb3D import.

## 03 — Fractal core

- [Distance estimator and iteration engine](03-fractal-core/01-distance-estimator.md) — the DE math, orbit traps, Julia/Mandel, 4D.
- [Formula library](03-fractal-core/02-formula-library.md) — how formulas are defined and organized; catalogue.
- [Fusions and sequences](03-fractal-core/03-fusions-and-sequences.md) — combining formulas, hybrid sequences, morphing.
- [Transformations](03-fractal-core/04-transformations.md) — foldings, DIFS, iterative transforms.
- [Custom formulas](03-fractal-core/05-custom-formulas.md) — the user formula scripting system.

## 04 — Objects

- [Object tree](04-objects/01-object-tree.md) — scene graph, transforms, boolean composition.
- [Primitives](04-objects/02-primitives.md) — geometric primitive catalogue.
- [Materials](04-objects/03-materials.md) — material properties, presets, blending.
- [Textures and mapping](04-objects/04-textures.md) — procedural textures, mapping modes.
- [Export](04-objects/05-export.md) — mesh and voxel export.

## 05 — Rendering

- [Render pipeline](05-rendering/01-pipeline.md) — from settings to pixels: jobs, tiles, rays, shading passes.
- [Calculation modes and optimizations](05-rendering/02-calculation-modes.md) — engines, antialiasing, threading, denoising.
- [Netrender](05-rendering/03-netrender.md) — distributed rendering over the network.
- [Non-determinism and comparing renders](05-rendering/04-nondeterminism.md) — sources of render noise, the regression harness, statistical and vision-LLM comparison methods.

## 06 — Visual effects

- [Surface coloring](06-visual-effects/01-coloring.md) — coloring modes, orbit traps, gradients.
- [Lights and normals](06-visual-effects/02-lights.md) — light types, shading, normal computation, bumps.
- [Ambient occlusion and GI](06-visual-effects/03-ao-gi.md) — AO modes, global illumination, path tracing.
- [Depth of field and lens effects](06-visual-effects/04-dof.md) — classic/Monte-Carlo DoF, chromatic aberration, bloom.
- [Volumetrics](06-visual-effects/05-volumetrics.md) — fog, volumetric objects, clouds, nebulae, background.
- [Postprocessing](06-visual-effects/06-postprocessing.md) — image adjustments pipeline.

## 07 — Camera and navigation

- [Camera model](07-camera/01-camera.md) — projection, perspective, camera parameters.
- [Navigation](07-camera/02-navigation.md) — mouse/keyboard/gamepad interaction in the live view.
- [Stereoscopic rendering](07-camera/03-stereo.md) — anaglyph, interlace, side-by-side.

## 08 — Animation

- [Keyframes](08-animation/01-keyframes.md) — parameter tracks and interpolation.
- [Flights and paths](08-animation/02-flights.md) — camera fly-throughs and frame animations.
- [Audio sync](08-animation/03-audio.md) — audio-reactive parameters.
- [Queue and automation](08-animation/04-automation.md) — batch rendering, scripts, randomizer, gamepad.

## 09 — Interface

- [Main window](09-interface/01-main-window.md) — render view, menus, tabs, navigator.
- [Docks](09-interface/02-docks.md) — every dock panel and what it controls.
- [Dialogs and tools](09-interface/03-dialogs.md) — settings browser, export dialogs, editors.
- [Assets, help and translations](09-interface/04-assets-help.md) — data folders, i18n, documentation.
- [Preferences](09-interface/05-preferences.md) — application options and environment.
