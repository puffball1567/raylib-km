# Web

A raylib-km program can run in a web browser. The program's source does not
change: the [tutorial's](tutorial.md) game, for example, builds for the
browser as it is; it runs at the top of the tutorial, and the
[Demos](demos/index.md) run the same way. In a browser build, raylib draws
with WebGL into a canvas on the page.

![The Pong demo started and played on this site](/images/web-pong.gif)

Nearly every function is available, including images, fonts, sound, shaders,
3D models and rlgl; see [Available functions](#available-functions).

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
imports and copies text, arrays and results between the two modules' memories.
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

### Files

List the files that the program loads, such as images, fonts and sounds, in
`files`, and copy them into the same directory:

```js
await run({
  program: "./app.wasm",
  canvas: document.querySelector("#canvas"),
  createRaylib,
  files: ["assets/player.png", "assets/jump.wav"],
});
```

The loader downloads them before it starts the program, which then loads them
by the same paths as on the desktop, as in `loadTexture("assets/player.png")`.
To download a file from another address, pass an object of paths and URLs:
`files: { "assets/player.png": "https://example.com/player.png" }`.

The files are in memory. raylib's functions also write files there, such as
`saveFileData`, but the page loses them when it is closed or reloaded,
unless they are listed in `saves`. Kinmokusei and Go functions such as
`os.ReadFile` do not see these files; use raylib's `loadFileData` and
`loadFileText`.

### Saved files

List the files that the program writes and reads again on its next start,
such as a saved game or its settings, in `saves`:

```js
await run({
  program: "./app.wasm",
  canvas: document.querySelector("#canvas"),
  createRaylib,
  saves: ["save.txt"],
});
```

The loader keeps them in the browser's local storage for the page. It puts
each one back before the program starts, so `fileExists("save.txt")` and
`loadFileText("save.txt")` find it as on the desktop, and it stores them
again after each call to a raylib function that writes files, such as
`saveFileText`. A file that the program renames away is removed from the
storage.

Local storage belongs to the page's site and holds a few megabytes. Pages of
the same site share it, so the stored files are kept separately for each
page path. A browser may clear the storage, as when its user clears the
site's data, and in a private window it lasts until the window is closed.
[Farm](demos/farm.md) saves its game this way.

### Serving the page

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
- **Sound.** The page is silent until the user clicks or taps it; a key press
  is not enough. Start a game that uses sound with a click.
- **Shaders.** Browsers use OpenGL ES 2.0, so a program's own shaders must be
  written in GLSL ES 1.00 (`#version 100`). It has no unsigned integers, so
  `setShaderValueUint` has no effect. Choose the source with
  `//km:if js && wasm`. `drawModelWires` draws filled triangles.
- **Window.** With `ConfigFlags.WindowResizable`, the canvas takes the size
  of the page. Window position, icons, monitor details, `getWindowHandle` and
  `getKeyName` have no meaning or no support in raylib's browser platform:
  they do nothing or return empty values.
- **Pointer and fullscreen.** `disableCursor`, `toggleFullscreen` and
  `toggleBorderlessWindowed` need a recent click or key press, as browsers
  require.
- **Clipboard.** The browser reads the clipboard in the background, and may
  ask the user. `getClipboardText` returns the text of an earlier call's
  request, so the first call returns empty text.
- **Errors.** Incorrect use throws `RaylibError` with the same message as on
  the desktop.

## Available functions

750 of the 760 bound functions of `raylib.h` and `rlgl.h` are available in
browser builds. The Browser column of [Coverage](coverage.md) lists them. All
of [raymath](api/raymath.md) and [rcamera](api/rcamera.md) is available too;
these modules run in the program itself.

The functions that install callbacks are not available, because raylib's
module cannot call the program:

- `setTraceLogCallback`
- `setLoadFileDataCallback`, `setSaveFileDataCallback`,
  `setLoadFileTextCallback` and `setSaveFileTextCallback`
- `setAudioStreamCallback` and its variants for other sample types; use
  `updateAudioStream` to play generated sound
- `attachAudioStreamProcessor`, `attachAudioMixedProcessor` and the other
  audio processors; `setMusicEffects` and `setMasterEffects` are available

A browser build that calls one of them fails to compile:

```text
main.km:1:1: module "raylib-km" does not declare "setTraceLogCallback"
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

`scripts/test_web.sh` makes two checks in headless Chrome:

- The behavior checks of the public API, `tests/api/`, run in the browser.
  They are the checks that run in a real window on the desktop: images,
  fonts, sound, textures, shaders, 3D models, files and rlgl, with rendered
  pixels compared. Checks of callbacks, monitors, the window handle, frame
  rate limits and pointer locking are left out.
- `tests/web/main.km` runs on the desktop and in the browser, and both must
  print the same results. It covers text, numbers, nested structs, arrays,
  downloaded files, error messages and the frame loop.

CI builds both programs for the browser. Running them needs Emscripten and
Chrome, so `scripts/test_web.sh` is run locally.
