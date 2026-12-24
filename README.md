# raylib-km

[raylib](https://www.raylib.com/) 6.2 bindings for
[Kinmokusei](https://github.com/puffball1567/kinmokusei).

![The Pong example played by two computer players](docs/public/images/pong.gif)

The Pong example (`examples/pong`), rendered by raylib-km with raylib's
software renderer. It and the tutorial's game can also be
[played in the browser](https://puffball1567.github.io/raylib-km/demos/).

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

- The whole API of raylib 6.2 is covered, and every bound function is tested.
- raylib's companion headers raymath, rcamera and rlgl are included as modules.
- Incorrect calls throw `RaylibError` instead of reaching raylib, and known
  raylib 6.2 issues that would corrupt memory are worked around.
- raylib's C sources are compiled with your program; no installation is needed.

## Coverage

| raylib header | Functions bound | Module |
|---|---|---|
| `raylib.h`, including gestures | 603 of 619 | `raylib-km` |
| `raymath.h` | 146 of 146 | `raylib-km/raymath` |
| `rcamera.h` | 12 of 12 | `raylib-km/rcamera` |
| `rlgl.h` | 157 of 163 | `raylib-km/rlgl` |

The remaining 22 are not exposed, mostly because the binding does their job
itself, such as freeing memory. [Coverage](docs/coverage.md) gives the reason
for each.

## Platforms

| Platform | Tests in CI | Tests outside CI |
|---|---|---|
| Linux (X11), x86-64 | Build, and the test suite without a window | The API tests in a real OpenGL window, rendered by Mesa's software rasterizer |
| Windows, x86-64 | Build, and the test suite without a window | None |
| macOS, arm64 | Build, and the test suite without a window | None |
| Web | Build | The API tests in headless Chrome, rendered by its software rasterizer |

The test suite without a window uses raylib's memory framebuffer and software
renderer. Browser builds provide everything except callbacks: 750 of the 760
functions of `raylib.h` and `rlgl.h`, and all of raymath and rcamera; see
[Web](docs/web.md).

## Documentation

<https://puffball1567.github.io/raylib-km/>

- [Installation](docs/installation.md)
- [Getting started](docs/getting-started.md)
- [Tutorial: Coin catcher](docs/tutorial.md)
- [Demos](docs/demos/index.md): Pong, Snake, Brick breaker, a platformer,
  Space rocks, Mine finder, a 3D maze, a farming game, a turn-based RPG and a
  quiz, each playable in the browser with an explanation of its code
- [Guide](docs/guide.md)
- Platforms: [Linux](docs/platforms/linux.md), [macOS](docs/platforms/macos.md),
  [Windows](docs/platforms/windows.md), [Web](docs/web.md)
- [Publishing a game](docs/publishing.md)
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
with OpenGL and silent audio; it needs a display. `scripts/test_web.sh` runs the
public API tests in headless Chrome, and compares the results of a check
program with the desktop's; it needs Emscripten and Chrome. The browser checks need Go 1.24 or
later.

`scripts/pong_gif.sh` regenerates the Pong animation above
(`docs/public/images/pong.gif`), and `scripts/coin_catcher_gif.sh` the
tutorial's animation (`docs/public/images/coin-catcher.gif`); both need
ffmpeg. `scripts/web_demos.sh docs/public/play` builds the browser games of
the documentation's demos, as the documentation workflow does before it
builds the site, and `scripts/web_pong_gif.sh` records the Web page's
animation of the Pong demo (`docs/public/images/web-pong.gif`).
`scripts/demo_gifs.sh` records the other demos' animations
(`docs/public/images/<demo>.gif`) in headless Chrome, playing the inputs in
each example's `demo.json`. `scripts/test.sh` also checks the programs in
`docs/snippets/` and `examples/`, which the documentation includes.

Examples are in `examples/`. See [CONTRIBUTING.md](CONTRIBUTING.md) for the
branch and release workflow.

## License

zlib/libpng license (`LICENSE`), the same as raylib. raylib is included
under its own license (`ffi/raylib/LICENSE`).
