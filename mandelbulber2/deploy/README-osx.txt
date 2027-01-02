
                              MANDELBULBER 2.30

1. What is Mandelbulber
-----------------------

In summary, Mandelbulber generates three-dimensional fractals.
Explore  trigonometric, hyper-complex, Mandelbox, IFS, Kleinian  and many other
3D fractals.  Render with a great palette  of customizable materials  to create
stunning images and videos. The possibilities are literally   i n f i n i t e !

2. Project Members and Links
----------------------------

PROJECT LEADER:  Krzysztof Marczak
PROJECT MEMBERS: Sebastian Jennen, Graeme McLaren, Bernardo Martelli,
                 Robert Pancoast, knighty, makemeunsee, Marius Schilder,
                 Ryan Hitchman, Jeff Epler, Martin Reinecke, Quazgaa, Adrian Meyer
                 github:rikardfalkeborn, github:orbitcowboy, github:brunetton,
                 github:biberino, github:luchansky, github:jeroenrijckaert,
                 github:KoviRobi, github:psyriccio, github:valera-rozuvan, 
                 github:probonopd, github:mia-0, github:gitter-badger, 
                 github:danuni, github:Starmute

CONTACT:         buddhi1980@gmail.com
DOWNLOAD:        https://sourceforge.net/projects/mandelbulber/
DEVELOPMENT:     https://github.com/buddhi1980/mandelbulber2/
COMMUNITY:       https://fractalforums.org/
                 https://www.facebook.com/groups/mandelbulber/
FANSITE:         https://www.mandelbulber.com

LICENCE:         GNU GPL v3.0

3. REQUIREMENTS
---------------

- macOS 11 or later
- Mac with Apple Silicon (arm64) or an Intel processor (x86_64)
- 2GB RAM

4. COMPILING
------------

The scripts in mandelbulber2/mac build the program and all the libraries it
needs. Homebrew is not used.

Needed first: Apple's compiler, from Xcode or from the Command Line Tools:

xcode-select --install

Get the source:

git clone https://github.com/buddhi1980/mandelbulber2.git
cd mandelbulber2/mandelbulber2/mac

WARNING: the scripts delete everything in the folders given to them. Use two
different folders, which are used for nothing else.

Build the libraries and download Qt. This is needed only once. The next time a
finished folder is left alone, but it is deleted and made again when it was not
finished, or was made for another processor or macOS version, or with other
versions of the libraries:

./build_deps.sh ~/mandelbulber-deps

Build and pack the program:

./build_package.sh ~/mandelbulber-deps ~/mandelbulber-build

If build_package.sh finds no Qt, delete the folder of the libraries and run
build_deps.sh again.

The results:

~/mandelbulber-build/mandelbulber2.app
~/mandelbulber-build/artifacts/mandelbulber2-macOS-<arch>.dmg
~/mandelbulber-build/artifacts/mandelbulber2-macOS-<arch>.zip

Both scripts build for the processor of the machine. The environment variables
ARCH and MACOSX_DEPLOYMENT_TARGET change the processor and the oldest supported
macOS version; they are described at the beginning of each script. Give both
scripts the same values.

The libraries for EXR and JPEG XL images are not included, so a program built
this way can't save these two formats.

5. INSTALLATION
---------------

Open the .dmg file and copy mandelbulber2.app to the Applications folder.

6. TESTED ON:
------------

- macOS 27.2.1, Apple M5 Max

7. USAGE
--------

The main documentation is the PDF file  Mandelbulber_Manual.pdf,  which you can
find in this very folder.
Also you can open it from Mandelbulber under: [Menu > Help > User Manual]
A lot of useful information you can find  in the tooltips.  Just hover with the
mouse pointer over the edit fields.
The documentation of the old Mandelbulber (v1) wiki is no longer online;
its content is now part of the user manual shipped with the program.

8. COMMAND LINE INTERFACE
-------------------------

The program can be used "headless" from the console. This way the program can
be integrated in scripts or toolchains and even be run without a x-server
completely.

Usage: ./mandelbulber2 [options] settings_file

Options:
  -h, --help             Displays this help.
  -v, --version          Displays version information.
  -n, --nogui            Starts the program without a GUI.
  -o, --output <N>       Saves rendered image(s) to this file / folder.
  --logfilepath <N>      Specify custom system log filepath (default is:
                         ~/.mandelbulber_log.txt).
  -K, --keyframe         Renders keyframe animation.
  -F, --flight           Renders flight animation.
  -X, --never-delete     Never delete data, instead Exit CLI application.
  -s, --start <N>        Starts rendering from frame number <N>.
  -e, --end <N>          Stops rendering on frame number <N>.
  -L, --list             Lists all possible parameters '<KEY>' with
                         corresponding default value '<VALUE>'.
  -f, --format <FORMAT>  Image output format:
                          jpg  - JPEG format (default)
                          png  - PNG format
                          exr  - EXR format
                          tiff - TIFF format
                         Legacy formats for still frames:
                          png16 - 16-bit PNG format
                          png16alpha - 16-bit PNG with alpha channel format
  -r, --res <WxH>        Overrides image resolution. Specify as width and
                         height separated by 'x'
  --fpk <N>              Overrides frames per key parameter.
  -S, --server           Sets application as a server listening for clients.
  -H, --host <N.N.N.N>   Sets application as a client connected to server of
                         given host address (Host can be of type IPv4, IPv6 and
                         Domain name address).
  -p, --port <N>         Sets network port number for netrender (default 5555).
  -C, --no-cli-color     Starts program without ANSI colors, when execution on
                         CLI.
  -q, --queue            Renders all images from common queue.
  -t, --test             Runs testcases on the mandelbulber instance
  -b, --benchmark        Runs benchmarks on the mandelbulber instance, specify
                         optional parameter difficulty (1 -> very easy, > 20 ->
                         very hard, 10 -> default). When [output] option is set
                         to a folder, the example-test images will be stored
                         there.
  -T, --touch            Resaves a settings file (can be used to update a
                         settings file)
  -V, --voxel <FORMAT>   Renders the voxel volume. Output formats are:
                          slice - stack of PNG images into one folder (default)
                          ply   - Polygon File Format (single 3d file)

  -O, --override <...>   <KEY=VALUE> overrides item '<KEY>' from settings file
                         with new value '<VALUE>'.
                         Specify multiple KEY=VALUE pairs by separating with a
                         '#': <KEY1=VALUE1#KEY2=VALUE2>. Quote whole expression
                         to avoid whitespace parsing issues
                         Override fractal parameter in the form
                         'fractal<N>_KEY=VALUE' with <N> being index of fractal
  --stats                Shows statistics while rendering in CLI mode.
  -g, --gpu              Runs the program in opencl mode and selects first
                         available gpu device.
  -G, --gpuall           Runs the program in opencl mode and selects all
                         available gpu devices.
  --help-input           Shows help about input.
  --help-examples        Shows example commands.
  --help-opencl          Shows commands regarding OpenCL.

Arguments:
  settings_file          file with fractal settings (program also tries
                         to find file in ./mandelbulber/settings directory)
                         When settings_file is put as a command line argument
                         then program will start in noGUI mode<settings_file>
                         can also be specified as a list, see all options with
                         --help-input
