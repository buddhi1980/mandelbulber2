## Tool-scripts for Mandelbulber
This folder contains maintaining and packaging commands & scripts for the mandelbulber project.
This file describes how to work with these commands & scripts and when to use them.

### (1) Ongoing changes
The project should be kept updated and clean with the following steps (when necessary):
- 1. Refactoring of the codebase
  - `mandelbulber2/tools/code_style_check.py # this makes a dry run, check output`
  - `mandelbulber2/tools/code_style_check.py nondry # this applies changes`
  - needs Python 3.6+, git and clang-format; set `CLANG_FORMAT` to its path when it isn't on `PATH`
- 2. Updating the fractal ui files with code information
  - `mandelbulber2/tools/populate_ui_information.py # this makes a dry run, check output`
  - `mandelbulber2/tools/populate_ui_information.py nondry # this applies changes`
- 3. Updating the opencl files with autogeneration from cpp code
  - `mandelbulber2/tools/populate_opencl.py # this makes a dry run, check output`
  - `mandelbulber2/tools/populate_opencl.py nondry # this applies changes`
  - needs Python 3.6+ and clang-format; set `CLANG_FORMAT` to its path when it isn't on `PATH`
- 4. `mandelbulber2/tools/dos2unix.sh # fix file formatting issues`
- 5. Add new language snippets, see also "(3) language system"
- 6. Add new formula images, see also "(4) formula images"
- 7. Check the examples for formulas left in disabled or unused formula slots
  - `mandelbulber2/tools/find_disabled_formula_slots.py # read-only, lists the findings and a summary`
  - `--empty` also lists unused slots without formula which still carry parameters,
    `--csv <file>` also writes the findings as CSV; other files or folders can be given as arguments

### (2) Packaging for new version
When a new version is prepared for release, the following steps should be taken:
- 1. Everything from "(1) ongoing changes"
- 2. Update README / NEWS (check for newer dependencies, supported platforms, ...)
  - `mandelbulber2/tools/update_readme_and_co.py # this makes a dry run, check output`
  - `mandelbulber2/tools/update_readme_and_co.py nondry # this writes the current --help output to the READMEs`
- 3. Run build CI's / code coverage / any code validating software
- 4. Testing
  - Add test cases for new introduced features
  - Run `mandelbulber --test` with valgrind and check for memory leaks
  - Run `mandelbulber --benchmark` and check for performance regressions 
  - Run `mandelbulber2/tools/regression_test.sh <before program> <after program>` to compare the
    renders of every regression scene between a build without a change and one with it (Linux and
    macOS; about an hour on 8 cores). The regression workflow on GitHub does the same, split
    over several machines.
- 6. Tag current point in master as release

from here on only working on the tag:
- 5. package binaries for different OS's and deploy to sourceforge / github
- 6. contact package maintainer / mailing list / internal publish
- 7. let people know at: fractalforums / google plus / facebook / ...

### (3) language system
The language system requires language tools of qt.

Updating of ts files (first step before editing language entries)

`lupdate mandelbulber2/formula/ui/*.ui -ts mandelbulber2/language/formula_*.ts`

`lupdate mandelbulber2/qmake/mandelbulber-opencl-no-installer.pro`

Modify language files
`linguist mandelbulber2/language/[language to edit].ts`

Generation of binary files used by the program
`lrelease mandelbulber2/language/[language to generate].ts`

### (4) formula images
Each fractal has a big dropdown with all available formulas.
Each entry has a small thumbnail image, to give a hint, what the formula does.

steps to take for adding new thumbnails:
- 1. For each new formula create a "descent" new image, which shows the most striking property of the new formula
  When the formula is a transform, it should base on the menger sponge to be comparable with other transforms
- 2. Save the image as 256x256 png16alpha to the folder mandelbulber2/formula/img
  the filename should equal the formula name
- 3. Test if application shows the new thumbnail in the formula dropdown
- 4. Resave the image with gimp (this reduces the filesize)
- 5. Add the image to git

### (5) new program icons
The used icons are part of the tango theme.
In order to add new icons those need to be shipped for non linux systems

steps to take:
- 1. Get the tango icon pack from here: https://gitlab.freedesktop.org/tango/tango-icon-theme
- 2. Get the desired icon from scalable folder and add it to mandelbulber2/qt/icons
- 3. Add reference analog to other system icons in mandelbulber2/qt/icons.qrc
- 4. Use icon analogue to other icons in ui file
- 5. Add svg file to git

### (6) optimization of images ###
Optimize jpg images and compress to 80%
`find . -name '*.jp*g' -print0 | xargs -0 jpegoptim -ftn -m80`

Optimize png images
`find . -name '*.png' -print0 | xargs -0 optipng -o7`

### (7) new libraries ###
- add the library to ... and check compilation
  - mandelbulber/qmake/common.pri
  - mandelbulber/cmake/CMakeLists.txt
  - mandelbulber/msvc/mandelbulber2.sln
- add information to mandelbulber2/deploy/README
- add dependencies to
  - mandelbulber2/tools/prepare_for_dev_debian_testing.sh
  - mandelbulber2/tools/prepare_for_dev_ubuntu.sh
  - mandelbulber2/deploy/setup-cross-compile-to-windows.sh
- add to package
  - mandelbulber2/deploy/cross-compile-windows.sh
- add to ci and check compilation
  - .github/workflows/linux.yml
  - .github/workflows/windows.yml
  - .github/workflows/macos.yml
  - .circleci/config.yml

### (8) flythrough animation generator ###
`mandelbulber2/tools/fractal_flythrough.py` plans a collision-free camera flythrough of any
scene and writes it as a `[keyframes]` section (camera + target + camera_top, morphAkima,
airplane-style banking into turns). It works entirely through the CLI: a clearance grid and all
collision checks run through `-D/--distance-points` (with `-O DE_thresh=<v>` so the `inside`
column is an absolute surface test), and every candidate animation is validated against its own
`--export-camera-path` output, i.e. the real interpolated frames the renderer would see.

- usage: `fractal_flythrough.py --scene in.fract --out fly.fract --start x,y,z --end x,y,z
  --keys 120 --de-thresh 1e-5 --clearance 1.6e-3 [--inside-radius R] [--prefer-thin W]
  [--waypoints "x,y,z; x,y,z; ..."] [--wp-nudge 0.02] [--frame-clearance 1.5e-4]
  [--nudge-radius 0.002] [--verbose 2] [--lookahead 0.42]
  [--key-min-spacing 0.09 --key-max-spacing 0.34] [--bank-strength 0.16 --bank-max 30]
  [--grid 176] [--workdir DIR] [--test-frames 0,6500]`
- `--de-thresh` is the physical "never inside the material" criterion; `--clearance` is the
  planned minimum DE (default 40x de-thresh). Tiny values thread the camera through slits.
- validation is a two-stage repair: stage-5 rounds INSERT keys at violation spots, but the
  insertion SPLITS the containing segment's frame budget instead of re-deriving the timing,
  so global frame alignment is preserved and morphAkima locality (a knot moves at most two
  neighbouring segments) lets each round re-check only the affected frame windows through
  `--export-camera-path -s/-e` - a few thousand frames instead of the whole animation, and
  strictly monotone progress. One final full-scope pass confirms the result. The program's
  own exported frames remain the only collision oracle throughout.
- if short violation runs persist after insertion, they sit on whole SEGMENTS whose
  corridor and chord cut a thin channel together: the reroute round splits each bracket
  into ~10 mm sub-chords, re-searches every one with the same A* on a tiny local grid
  whose resolution is derived from the frame margin (cell step ~= --frame-clearance,
  plus one lattice step of Lipschitz headroom on the cell gate), and lays ~3 mm-spaced
  keys along the new route so the spline can follow an mm-scale tube. A sub-reroute is
  kept when the window export STRICTLY improves - partial progress is built upon by the
  next round (an own-clean bar used to revert measured 10->8 gains). Then the nudge pass
  relocates leftover single anchors with DE-gradient ascent (radius ladder via
  --nudge-radius), two nearest unpinned anchors per run, window-verified, round-level
  rollback. Start/end/waypoint keys hold user coordinates and never move - unless
  `--wp-nudge <r>` explicitly allows nudging a stubborn waypoint pin by up to r (the residual
  then appears in `waypoint_shift`, while `waypoint_hit_deviation` stays measured against the
  original request).
- `--verbose 0|1|2` raises log detail: 1 adds subprocess timings, route segments with detour
  lengths, choke box results and accepted nudge moves; 2 adds every probe candidate, insertion
  decision, repair round statistics and waypoint pin offsets.
- `--waypoints` forces the camera through intermediate points, in the given order: the route
  is chained start -> wp1 -> ... -> wpN -> end on the coarse grid, the exact coordinates are
  spliced into the dense corridor before repair, and every collision-free waypoint becomes a
  pinned keyframe. A waypoint inside the material is reported and the corridor only passes as
  close as safely possible. The report shows `waypoints_pinned` and the per-waypoint
  `waypoint_hit_deviation` — the distance of the real interpolated path to each requested
  point, measured from the `--export-camera-path` frames.
- the scene-shaping knobs are relative to the route geometry, not universal constants:
  `--lookahead` ~1-2x the typical turn radius (long = smooth but sluggish view, short = snappy
  but amplifies path jitter as angle ~ jitter/lookahead); `--key-max-spacing` controls how
  tightly the Akima spline is pinned to the validated corridor (smaller = fewer corner cuts);
  `--inside-radius`/`--prefer-thin` only make sense for bounded body fractals (boxes, sponges).
- flight speed is shaped, not stepped: keys are placed with CLEARANCE-ADAPTIVE spacing
  (open voids sparse up to --key-max-spacing, tight passages dense down to --key-min-spacing,
  total count anchored to --keys by scaling the profile) and the per-key `framesPerKeyframe`
  column carries the speed profile. The profile reads a free-room signal - the clearance grid
  dilated by --room-radius, combined as the geometric mean with the immediate DE - so the
  camera accelerates in chambers even where prefer-thin deliberately hugs the wall; the
  normalization uses the p90 of the observed signal, not its single maximum (one lucky void
  used to flatten the whole profile to speed_min). Transitions are gradual by construction
  (--speed-smooth). The report shows `fpk_range` and the measured `max_speed_jump_fraction`
  (large values usually mean the terminal ease-out, not a defect).
- waypoint approach is flattened BEFORE validation: a probe star fits the local DE gradient
  at each pinned waypoint, the corridor's approach direction is projected onto the iso-DE
  tangent plane, and both neighbour anchors are relocated onto that flat line (the pin never
  moves; variants are judged by the program on the surrounding frame window). This removes
  the dive-into-the-wall kink whose Akima overshoot grazed exactly at tight waypoints.
- `--grid N` samples an N^3 DE cube (`--grid-bounds lo,hi`, default covers both endpoints);
  heavy scenes: start with 128. `--workdir` keeps the grid cache between runs; the cache file
  embeds N and the bounds (incompatible settings re-sample instead of silently mis-indexing),
  and a lock file refuses to run two flythroughs on one workdir (the scratch inputs -
  candidate.fract, the CSVs - have fixed names and would collide).
- `--frame-clearance M` is the VISUAL collision margin: frames with DE below M count as
  violations for the whole validation/repair stack even though they are not inside the
  material. `--de-thresh` alone (e.g. 5e-5) lets the camera hug walls at microns, which on
  paper-thin fractal folds renders as a fly-through (measured: a single frame at DE 5.1e-5
  read as passing through the object). Pick M under the corridor ceiling reported by the
  repair (`choke: clean (min ...)`); the report separates `inside_violations` (margin) from
  `hard_penetrations` (de-thresh).
- `--wp-nudge R` (default 0): when a violation run right at a pinned waypoint survives every
  neighbour fix, relocate the pin itself by up to R; the accepted shift is reported per
  waypoint in `waypoint_shift`, while `waypoint_hit_deviation` stays measured against the
  original request.
- `--test-frames` renders the given animation frames to the workdir for visual checks.
- parameter file: `--config FILE` (keys as long options without dashes, `key = value`, `#`
  comments; command line overrides the file). `--make-template [FILE]` writes a commented
  template with all current defaults, generated from the option definitions themselves.
- needs mandelbulber2 >= 2.36 (set `MANDELBULBER2=/path/to/mandelbulber2`) and numpy.
- the script exits non-zero when any rendered frame is inside the fractal.
