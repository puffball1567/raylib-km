# Web

A raylib-km program can run in a web browser. The program's source does not
change: the [tutorial's](tutorial.md) game, for example, builds for the
browser as it is. In a browser build, raylib draws with WebGL into a canvas on
the page.

Browser builds are new, and not every function is available yet; see
[Available functions](#available-functions).

## Requirements

- Kinmokusei 0.4.18 or later.
- Go 1.24 or later, installed as the `go` command. keika runs the installed
  Go and does not download a newer toolchain, so a `GOTOOLCHAIN` setting does
  not satisfy this requirement.
- [Emscripten](https://emscripten.org/docs/getting_started/downloads.html),
  to compile raylib for the browser (the `emcc` command).
- A copy of the raylib-km repository at the version the program uses, for
  the script that compiles raylib.

## How a browser build works

The page loads two WebAssembly modules:

- `app.wasm`, the program, built by keika.
- `raylib-km.wasm`, raylib and raylib-km's checks of each call, compiled by
  Emscripten.

`loader.js` connects them. It gives the program the raylib functions it
imports and copies text and results between the two modules' memories.
`wasm_exec.js`, from the Go toolchain, runs the program.

## 1. Build the program

Set the program's target in its `kinmokusei.toml`. Browser builds also need
Go 1.24 as the project's Go version:

```toml
[project]
# ...
go-version = "1.24"

[target]
goos = "js"
goarch = "wasm"
cgo = "disabled"
```

Update the lock, then build:

```sh
keika deps lock
keika build -o app.wasm
```

`keika build` also writes `app.wasm-licenses`, the license notices of the
code in `app.wasm`.

## 2. Compile raylib

In the raylib-km repository, at the version the program uses:

```sh
scripts/build_web.sh <site-directory>
```

The script writes `raylib-km.mjs`, `raylib-km.wasm`, `loader.js` and
`signatures.js` to the directory. `signatures.js` describes the functions of
this raylib-km version, so use the files with programs built against the
same version.

## 3. Make the page

Copy the program and Go's `wasm_exec.js` into the same directory. Use the
`wasm_exec.js` of the Go toolchain that built the program:

```sh
cp app.wasm <site-directory>/
cp "$(go env GOROOT)/lib/wasm/wasm_exec.js" <site-directory>/
```

Add an `index.html`:

```html
<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>Coin catcher</title>
<canvas id="canvas"></canvas>
<script src="./wasm_exec.js"></script>
<script type="module">
import createRaylib from "./raylib-km.mjs";
import { run } from "./loader.js";
await run({ program: "./app.wasm", canvas: document.querySelector("#canvas"), createRaylib });
</script>
</html>
```

`initWindow` sizes the canvas. raylib receives the page's keyboard input.

Browsers do not load JavaScript modules from a page opened as a file, so
open the page through a web server. For local testing:

```sh
python3 -m http.server --directory <site-directory> 8000
```

Then open `http://localhost:8000/`. The directory can be published as it is
on any static host, such as GitHub Pages.

## Differences from desktop builds

- **The main loop.** `windowShouldClose` waits for the browser's next
  animation frame and returns `false`. While it waits, the page shows the
  previous frame and receives input. A page closes when the user leaves it;
  Escape does not end the loop.
- **Frame rate.** The browser sets the frame rate, usually to the display's
  refresh rate. `setTargetFPS` has no effect. Use `getFrameTime` for
  movement, as the tutorial does, so that speed does not depend on the frame
  rate.
- **Errors.** Incorrect use throws `RaylibError` with the same message as on
  the desktop.

## Available functions

296 functions are available in browser builds: those whose arguments and
results are numbers, text arguments and plain structs such as `Vector2`,
`Rectangle`, `Color` and `Camera2D`. This covers drawing shapes and text,
2D and 3D cameras, input, collisions, colors and timing. The Browser column of
[Coverage](coverage.md) lists them.

All of [raymath](api/raymath.md) and [rcamera](api/rcamera.md) is available
too; these modules run in the program itself. [rlgl](api/rlgl.md) is not
available yet.

Functions that use resources held by raylib, such as `Image`, `Font`,
`Sound`, `Music`, `Shader` and `Model`, are not available yet, nor are
functions with array or callback arguments or text results, and audio.
Programs cannot load files yet. A browser build that calls an unavailable
function fails to compile:

```text
main.km:1:1: module "raylib-km" does not declare "loadImage"
```

## Distributing

The published directory contains code under several licenses. Include their
notices:

- `app.wasm`: the notices in `app.wasm-licenses`.
- `raylib-km.wasm` and `raylib-km.mjs`: raylib-km and raylib (zlib), and the
  Emscripten runtime and C library (see Emscripten's `LICENSE`: MIT, or the
  University of Illinois/NCSA license).
- `wasm_exec.js`: Go (BSD-3-Clause).

## Verification

`scripts/test_web.sh` builds `tests/web/main.km` for the desktop and for the
browser, runs it in headless Chrome, and checks that both print the same
results. The program covers text, numbers, nested structs, results from 1
to 64 bytes (a 4×4 matrix), error messages and the frame loop. CI builds the
same program for the browser; running it needs Emscripten and Chrome, so
`scripts/test_web.sh` is run locally.
