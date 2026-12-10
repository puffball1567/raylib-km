# raylib-km

raylib-km binds [raylib](https://www.raylib.com/) 6.2 for
[Kinmokusei](https://github.com/puffball1567/kinmokusei). Programs read like
the C examples and cheatsheet, with raylib's function names in lowerCamelCase.

![The Pong example played by two computer players](images/pong.gif)

The Pong example (`examples/pong`), rendered by raylib-km with raylib's
software renderer.

- **Complete:** all 619 functions of raylib 6.2 are covered. 603 are bound
  and 16 are not needed because the binding manages raylib's memory
  ([coverage](coverage.md)).
- **Tested:** every bound function is tested, in CI without a window or GPU,
  or in a real window for the rendering features the software renderer
  cannot show.
- **Safe to call:** incorrect calls, such as using a released resource, a NaN
  coordinate or an out-of-range key, throw `RaylibError` instead of reaching
  raylib. The binding works around known raylib 6.2 issues that would corrupt
  memory ([known issues](known-issues.md)).
- **Self-contained:** raylib's C sources are compiled with your program. No
  raylib installation is needed.

## Requirements

- Kinmokusei 0.4.15 or later with its Go toolchain.
- A C compiler for cgo: GCC or Clang on Linux, the Xcode command line tools
  on macOS, MinGW-w64 GCC on Windows.
- On Linux, the X11 and OpenGL development headers. On Debian and Ubuntu:

  ```sh
  sudo apt-get install libgl1-mesa-dev libx11-dev libxrandr-dev \
    libxinerama-dev libxcursor-dev libxi-dev
  ```

Web and mobile targets are not supported.

## Getting started

Add the package to a Kinmokusei application, and enable cgo in its
`kinmokusei.toml`:

```sh
keika deps add github.com/puffball1567/raylib-km@v0.1.1
```

```toml
[target]
cgo = "enabled"
```

`keika deps add` registers the short import name `raylib-km`. A first
program:

```ts
import {
  RAYWHITE,
  LIGHTGRAY,
  beginDrawing,
  clearBackground,
  closeWindow,
  drawText,
  endDrawing,
  initWindow,
  setTargetFPS,
  windowShouldClose,
} from "raylib-km";
import go fmt from "fmt";
import go os from "os";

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

function main(): void {
  const [err] = run();
  if (err != nil) {
    fmt.Fprintln(os.Stderr, err);
    os.Exit(1);
  }
}
```

```sh
keika run
```

The first build compiles raylib and takes a while; Go caches the result.

## Documentation

- [Guide](guide.md): how raylib maps to Kinmokusei, errors, resources, text,
  callbacks, threads, and testing without a window.
- [API reference](api/index.md): every function, type and constant.
- [Known raylib 6.2 issues](known-issues.md) and how the binding handles them.
- [Coverage](coverage.md): the status and tests of each raylib function.

## License

raylib-km is licensed under the zlib/libpng license, the same as raylib.
Programs built with it can be distributed without including the license text.
It includes raylib under raylib's own license (`ffi/raylib/LICENSE`).
