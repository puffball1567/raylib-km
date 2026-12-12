# Installation

raylib-km needs three things: Kinmokusei, the Go toolchain that Kinmokusei
uses, and a C compiler that Go uses to build raylib. raylib itself is not
installed; its C sources come with the package.

| Requirement | Version |
|---|---|
| Kinmokusei (`keika`) | 0.4.15 or later |
| Go | 1.23 to 1.27, as Kinmokusei supports |
| C compiler | GCC or Clang on Linux, Xcode command line tools on macOS, MinGW-w64 GCC on Windows |
| Operating system | 64-bit Linux (X11), macOS or Windows |

## 1. Install Go and Kinmokusei

Install Go from [go.dev/dl](https://go.dev/dl/), then install Kinmokusei by
following its [installation guide](https://puffball1567.github.io/kinmokusei/learn/installation).
Kinmokusei is a release archive with one command, `keika`, for Linux, macOS
and Windows.

Check that both are on your `PATH`:

```sh
go version
keika version
```

## 2. Install a C compiler

Go compiles raylib's C sources with cgo the first time you build, so it needs
a C compiler. On Linux, raylib also needs the X11 and OpenGL development
headers.

::: code-group

```sh [Debian / Ubuntu]
sudo apt-get install build-essential libgl1-mesa-dev libx11-dev \
  libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
```

```sh [macOS]
xcode-select --install
```

```sh [Windows]
# Install MinGW-w64 GCC, for example with MSYS2 (https://www.msys2.org/),
# and put its bin directory on PATH. Then check, in the shell that runs keika:
gcc --version
```

:::

macOS includes OpenGL and the other frameworks raylib uses, and Windows
includes OpenGL, so they need no further packages.

## 3. Check the setup

[Getting started](getting-started.md) creates a project, adds raylib-km and
opens a window. The first build compiles raylib and takes a minute or two;
Go caches the result, and later builds are fast.

If the build fails:

| Message | Cause |
|---|---|
| `requires a working C toolchain`, followed by `cgo: C compiler "gcc" not found` | No C compiler on `PATH`. Install one as above. Further errors such as `unknown Go package alias "ffi"` follow from this one |
| A missing header, such as `X11/Xlib.h: No such file or directory` | The Linux development headers are missing |
