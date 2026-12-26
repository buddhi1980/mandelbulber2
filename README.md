<!-- PROPOSAL DRAFT - replace README.md with this content after review.
     TODO before publishing:
     1. Add a current 2.35 screenshot (Objects Tree visible) to the wiki assets,
        e.g. mandelbulber2.35-ui.png, and update the screenshots section below.
-->

![Banner](https://raw.githubusercontent.com/buddhi1980/mandelbulber2/wiki/assets/images/mandelbulberBanner.png)

<p align="center">
  <a href="https://github.com/buddhi1980/mandelbulber2/releases/latest">
    <img alt="Latest release" src="https://img.shields.io/github/v/release/buddhi1980/mandelbulber2"></a>
  <a href="https://github.com/buddhi1980/mandelbulber2/actions/workflows/linux.yml">
    <img alt="Linux build" src="https://github.com/buddhi1980/mandelbulber2/actions/workflows/linux.yml/badge.svg?branch=master"></a>
  <a href="https://github.com/buddhi1980/mandelbulber2/actions/workflows/windows.yml">
    <img alt="Windows build" src="https://github.com/buddhi1980/mandelbulber2/actions/workflows/windows.yml/badge.svg?branch=master"></a>
  <a href="https://github.com/buddhi1980/mandelbulber2/actions/workflows/macos.yml">
    <img alt="macOS build" src="https://github.com/buddhi1980/mandelbulber2/actions/workflows/macos.yml/badge.svg?branch=master"></a>
  <a href="https://scan.coverity.com/projects/mandelbulber-v2">
    <img alt="Coverity Scan" src="https://scan.coverity.com/projects/4723/badge.svg?flat=1"></a>
  <a href="https://github.com/buddhi1980/mandelbulber2/blob/master/LICENSE">
    <img alt="License: GPL v3" src="https://img.shields.io/badge/license-GPLv3-blue"></a>
</p>

# Mandelbulber — infinite 3D fractals, yours to explore

**Official website: [mandelbulber.com](https://mandelbulber.com)**

Mandelbulber turns mathematics into worlds. It creates true **three-dimensional
fractals** — objects of such intricacy that modelling them by hand would take a
lifetime, yet here they are: real, solid, lit and ready to render.

You don't sculpt surfaces here. You compose a scene from fractal formulas,
combine them like a painter mixes colors, add lights, fog and materials —
and Mandelbulber calculates what a camera would see if this impossible world
actually existed. The result can be a mathematically precise object, a moody
alien landscape, or a photograph that no one will believe is not real.

## Features

**Build scenes your way**
- A modern **Objects Tree**: nest fractals, geometric primitives and groups in
  a hierarchy, drag and drop to rearrange, no limit on the number of objects
- Transforms and materials flow down the tree — move a group, and everything
  inside moves with it, just like in real 3D software
- Combine objects with boolean operations: union, subtraction, intersection
  and smooth blends, set per object
- Hundreds of built-in fractal formulas — Mandelbulb, Mandelbox, IFS, Kleinian,
  trigonometric, hyper-complex and many more — plus folding and transformation
  effects to distort them in endless ways
- Write your own fractals in a simple, shader-like formula language
- One-click **fractal randomizer**: from a gentle tweak to a total remix

**Make it look real**
- Real light behavior: reflections, refractions, colored transparency and
  **Monte Carlo global illumination** — light bouncing off surfaces and tinting
  everything it touches, the way it does in reality
- Studio-style camera effects: depth of field, chromatic aberration, lens
  dispersion, soft shadows, ambient occlusion, and a built-in denoiser
- A full material system: metallic, glossy, glass, emissive surfaces; textures
  and displacement mapped onto fractals — including **HDR textures**, so real
  HDRI environment maps light and reflect off your scenes with true high-dynamic
  range
- Atmosphere on demand: volumetric fog (by distance or by iteration depth),
  animated clouds, glow, and orbit trap lights hidden inside the fractals
  themselves
- Photographic post-processing: brightness, contrast, vibrance, curves, tone
  mapping — finish the image without leaving the program

**Render big, render together**
- Two rendering engines — CPU and OpenCL — producing identical images; throw
  all your graphics cards at one frame
- **Network Rendering**: turn every machine in the house into one render farm
- Fully headless rendering from the command line, for servers and render farms

**Animate and export**
- Keyframe animation of (almost) every parameter, with smooth spline
  interpolation, or let the music write the keyframes for you
- Fly through your fractals interactively — with the mouse or **with a
  gamepad** — and turn the flight into a camera animation
- A rendering queue for overnight image batches and full animations
- Image formats with real HDR: JPEG XL, OpenEXR, Radiance HDR, plus the usual
  PNG, JPEG, TIFF and BMP
- Export meshes (.ply) or voxel layers to **3D print** your fractals
- Create for VR headsets: 360° equirectangular and fisheye panoramas with
  stereo modes (side-by-side, top-bottom, anaglyph, per-eye)

**A program that respects your time**
- Built-in HTML user manual with a (?) button next to the options — help
  where you actually need it
- Interface available in 8 languages
- Undo/redo everywhere, thumbnail browser with hundreds of ready-made
  example scenes

## Screenshots

![image](https://user-images.githubusercontent.com/11696990/52135525-4c3ad100-2646-11e9-920b-770747cb90c0.png)

![Test Render](https://raw.githubusercontent.com/buddhi1980/mandelbulber2/wiki/assets/images/mandelbulberTestrender.jpg)

## Download

Grab the latest release from the
[Releases page](https://github.com/buddhi1980/mandelbulber2/releases/latest).
Ready-to-run packages:

| Platform | Package |
| --- | --- |
| Windows | Setup installer or standalone zip |
| macOS | DMG (Apple Silicon) |
| Linux | AppImage, plus [AUR packages](https://aur.archlinux.org/packages/mandelbulber2/) and scripts in [deploy/linux](mandelbulber2/deploy/linux) |

## Documentation

- **In-app manual**: press <kbd>Ctrl</kbd>+<kbd>H</kbd> — the full HTML handbook
  ships with the program, including a chapter on building scenes with the
  Objects Tree
- [Manual sources](https://github.com/buddhi1980/mandelbulber_doc) — the LaTeX
  sources of the handbook, contributions welcome
- [Video tutorials](https://www.youtube.com/playlist?list=PLOwamUnstvZF0Y9sjxvwHNvrHHF1ZzFql)

## Building from source

Requirements: Qt >= 6.4, a C++17 compiler; optional OpenCL SDK for GPU rendering.

1. Clone the repository (or download a
   [release tarball](https://github.com/buddhi1980/mandelbulber2/releases))
2. Follow the instructions in
   [mandelbulber2/deploy/README](mandelbulber2/deploy/README)
3. Linux shortcuts: environment-preparation scripts in
   [mandelbulber2/tools](mandelbulber2/tools/prepare_for_dev_debian_testing.sh)
4. Windows: an MSVC solution is provided in the `msvc` directory
5. macOS: build scripts are in [mandelbulber2/mac](mandelbulber2/mac), see
   [mandelbulber2/deploy/README-osx.txt](mandelbulber2/deploy/README-osx.txt)

The canonical Qt Creator project file is
[mandelbulber2/qmake/mandelbulber-opencl.pro](mandelbulber2/qmake/mandelbulber-opencl.pro).

## Community

- **[Facebook group](https://www.facebook.com/groups/mandelbulbers)** — the
  main gathering place: share renders, ask questions, get feedback
- [Official website](https://mandelbulber.com) — news, galleries, examples
- [Image gallery](https://www.deviantart.com/krzysztofmarczak/gallery) by the author

## Support the project

Mandelbulber is developed in spare time. If it brings you joy, consider
supporting its development:
[patreon.com/krzysztofmarczak](https://www.patreon.com/cw/krzysztofmarczak)

## License

GNU GPL v3.
