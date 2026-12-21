# Linux

raylib-km builds desktop programs for 64-bit Linux with X11. raylib is
compiled into the program, so it runs without raylib installed.

## Requirements

- Go and Kinmokusei, as in [Installation](../installation.md).
- GCC or Clang, and the X11 and OpenGL development headers. On Debian and
  Ubuntu:

```sh
sudo apt-get install build-essential libgl1-mesa-dev libx11-dev \
  libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
```

Other distributions name these packages differently; raylib needs the
headers of libGL, libX11, libXrandr, libXinerama, libXcursor and libXi.

## Build and run

In the project directory:

```sh
keika run                  # build and run
keika build -o my-game     # build an executable
./my-game
```

The first build compiles raylib and takes a minute or two. Go caches the
result, so later builds are fast.

## Files the program loads

Relative paths, such as `loadTexture("assets/player.png")`, start at the
directory the program is started from. To find the files next to the
executable wherever it is started from, change to its directory first:

<<< @/snippets/platforms/assets.km{ts}

## Sharing the program

Copy these to the other computer:

- The executable.
- The directory `my-game-licenses`, which `keika build` writes next to it,
  with the license notices of everything compiled in.
- The files the program loads, such as an `assets` directory.

The other computer needs the same architecture as yours, and the OpenGL and
X11 libraries, which desktop systems include.

To make a program for macOS or Windows, build it on that system; see
[macOS](macos.md) and [Windows](windows.md). raylib's C sources are compiled
with the program, so building for another system needs a C compiler for that
system, which raylib-km does not set up or test.

## How Linux builds are tested

On every change, CI builds raylib-km on Linux (x86-64) and runs the test
suite without a window, with raylib's memory framebuffer and software
renderer. Outside CI, the API tests also run in a real OpenGL window, rendered by Mesa's software rasterizer. See [Coverage](../coverage.md)
for how each function is tested.
