# Windows

raylib-km builds desktop programs for 64-bit Windows. raylib is compiled
into the program, so it runs without raylib installed. Windows includes
OpenGL.

## Requirements

- Go and Kinmokusei, as in [Installation](../installation.md).
- MinGW-w64 GCC. Go compiles raylib's C sources with GCC or Clang, not with
  Visual Studio's compiler. One way to install it is
  [MSYS2](https://www.msys2.org/); put its `bin` directory, such as
  `C:\msys64\ucrt64\bin`, on `PATH`, and check in the shell that runs keika:

```sh
gcc --version
```

## Build and run

In the project directory:

```sh
keika run                      # build and run
keika build -o my-game.exe     # build an executable
.\my-game.exe
```

The first build compiles raylib and takes a minute or two. Go caches the
result, so later builds are fast.

`keika build` makes a console program: started from Explorer, it opens a
console window next to the game's window. Messages that the program and
raylib print appear there.

## Files the program loads

Relative paths, such as `loadTexture("assets/player.png")`, start at the
directory the program is started from. To find the files next to the
executable wherever it is started from, change to its directory first:

<<< @/snippets/platforms/assets.km{ts}

Paths are limited to 256 bytes on Windows, because raylib copies them into
fixed buffers; longer paths throw `RaylibError`.

## Sharing the program

Copy these to the other computer:

- `my-game.exe`.
- The directory `my-game-licenses`, which `keika build` writes next to it,
  with the license notices of everything compiled in.
- The files the program loads, such as an `assets` directory.

Before sharing it, try the program on a computer without MSYS2, to check
that it needs none of MSYS2's files.

## How Windows builds are tested

On every change, CI builds raylib-km on Windows (x86-64) and runs the test suite without a window, with raylib's memory framebuffer
and software renderer. Real windows on Windows are not tested.
