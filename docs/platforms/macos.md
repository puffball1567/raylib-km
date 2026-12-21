# macOS

raylib-km builds desktop programs for macOS. raylib is compiled into the
program, so it runs without raylib installed. macOS includes OpenGL and the
other frameworks raylib uses.

## Requirements

- Go and Kinmokusei, as in [Installation](../installation.md).
- Xcode's command line tools, for the C compiler:

```sh
xcode-select --install
```

## Build and run

In the project directory:

```sh
keika run                  # build and run
keika build -o my-game     # build an executable
./my-game
```

The first build compiles raylib and takes a minute or two. Go caches the
result, so later builds are fast.

## The main thread

macOS requires the window to belong to the process's main thread. raylib-km
locks the program's main goroutine to it when the program starts, so run the
game loop in `main`, as every example does, and call raylib-km only from
there. See [Threads](../guide.md#threads).

## Files the program loads

Relative paths, such as `loadTexture("assets/player.png")`, start at the
directory the program is started from. To find the files next to the
executable wherever it is started from, change to its directory first:

<<< @/snippets/platforms/assets.km{ts}

## Sharing the program

Copy these to the other Mac:

- The executable.
- The directory `my-game-licenses`, which `keika build` writes next to it,
  with the license notices of everything compiled in.
- The files the program loads, such as an `assets` directory.

The other Mac needs the same architecture as yours: Apple silicon (arm64) or
Intel (x86-64).

macOS checks programs downloaded from the internet, and may refuse to open
one that is not signed and notarized by Apple. raylib-km builds a plain
executable; packaging it as an application bundle, signing and notarizing
are done with Apple's tools and are not covered here.

## How macOS builds are tested

On every change, CI builds raylib-km on macOS (arm64) and runs the test suite
without a window, with raylib's memory framebuffer and software renderer.
Intel Macs and real windows on macOS are not tested.

raylib 6.2's `GetTime` always returns 0 on macOS, which would make
`waitTime` and the frame limit of `setTargetFPS` wait forever; raylib-km
reads the clock itself. See [Known raylib 6.2 issues](../known-issues.md).
