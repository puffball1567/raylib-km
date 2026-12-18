# raylib-km

[raylib](https://www.raylib.com/) 6.2 bindings for
[Kinmokusei](https://github.com/puffball1567/kinmokusei).

![The Pong example played by two computer players](docs/public/images/pong.gif)

The Pong example (`examples/pong`), rendered by raylib-km with raylib's
software renderer.

```ts
import { RAYWHITE, LIGHTGRAY, beginDrawing, clearBackground, closeWindow,
  drawText, endDrawing, initWindow, setTargetFPS, windowShouldClose } from "raylib-km";

function run(): Result<void> {
  initWindow(800, 450, "raylib-km: basic window")?;
  setTargetFPS(60);
  while (!windowShouldClose()) {
    beginDrawing();
    clearBackground(RAYWHITE);
    drawText("Congrats! You created your first window!", 190, 200, 20, LIGHTGRAY);
    endDrawing();
  }
  closeWindow();
  return ok();
}
```

- All 619 functions of raylib 6.2 are covered and tested.
- raylib's companion headers raymath, rcamera and rlgl are included as modules.
- Incorrect calls throw `RaylibError` instead of reaching raylib, and known
  raylib 6.2 issues that would corrupt memory are worked around.
- raylib's C sources are compiled with your program; no installation is needed.

## Documentation

<https://puffball1567.github.io/raylib-km/>

- [Installation](docs/installation.md)
- [Getting started](docs/getting-started.md)
- [Tutorial: Coin catcher](docs/tutorial.md)
- [Guide](docs/guide.md)
- [Web](docs/web.md)
- [API reference](docs/api/index.md)
- [Known raylib 6.2 issues](docs/known-issues.md)
- [Coverage](docs/coverage.md)

## Development

The bindings are generated from raylib's API definition by the generator in
`generator/`, which also writes the coverage table and the API reference.

After cloning, restore the dependency state with `keika deps fetch --offline`
(on linux/amd64, the target of the committed lock) or
`keika deps lock --offline` (on other targets).

```sh
keika build -o generator-bin generator/main.km
./generator-bin .
(cd ffi && keika ffi generate --manifest manifest.json -o .)
```

`scripts/test.sh` runs the checks that need no window or GPU, as CI does:
generated files, the C layer with AddressSanitizer, boundary values for every
function, the public API with raylib's memory framebuffer and software
renderer, the arguments passed to raylib, the results of raymath and rcamera
against raylib's C functions, and a browser build.
`scripts/test_desktop.sh` runs the public API tests in a hidden real window
with OpenGL and silent audio; it needs a display. `scripts/test_web.sh` runs a
check program on the desktop and in headless Chrome and compares the
results; it needs Emscripten and Chrome. The browser checks need Go 1.24 or
later.

`scripts/pong_gif.sh` regenerates the Pong animation above
(`docs/public/images/pong.gif`), and `scripts/coin_catcher_gif.sh` the
tutorial's animation (`docs/public/images/coin-catcher.gif`); both need
ffmpeg. `scripts/test.sh` also checks the programs in `docs/snippets/`,
which the documentation includes.

Examples are in `examples/`. See [CONTRIBUTING.md](CONTRIBUTING.md) for the
branch and release workflow.

## License

zlib/libpng license (`LICENSE`), the same as raylib. raylib is included
under its own license (`ffi/raylib/LICENSE`).
