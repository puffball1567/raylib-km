# Getting started

This page creates a Kinmokusei application, adds raylib-km and opens a
window. It assumes the tools from [Installation](installation.md).

## 1. Create a project

```sh
keika new app my-game
cd my-game
```

`keika new app` creates `kinmokusei.toml`, `main.km` and a `.gitignore`.

## 2. Add raylib-km

```sh
keika deps add github.com/puffball1567/raylib-km@v0.4.0
```

This records the package in `kinmokusei.toml` and `kinmokusei.lock`, and
registers the short import name `raylib-km`:

```toml
[dependencies]
"github.com/puffball1567/raylib-km" = "v0.4.0"

[imports]
"raylib-km" = "github.com/puffball1567/raylib-km"
```

Commit both files. After cloning the project, `keika deps fetch` restores the
same dependencies; on a different operating system or architecture from the
one that wrote the lock, run `keika deps lock` instead.

## 3. Open a window

Replace `main.km` with:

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

- `initWindow` returns a `Result`, because opening a window can fail on a
  machine without a display. `?` returns the error from `run`, and `main`
  prints it.
- The loop runs once per frame until the window is closed or Escape is
  pressed. `setTargetFPS(60)` makes `endDrawing` wait so that it runs 60
  times a second.
- Everything between `beginDrawing` and `endDrawing` draws one frame.

## 4. Run it

```sh
keika run
```

The first build compiles raylib and takes a minute or two; Go caches the
result. A window opens with the text. Close it, or press Escape.

## 5. Build an executable

```sh
keika build -o my-game
```

On Windows, name the output `my-game.exe`. [Linux](platforms/linux.md),
[macOS](platforms/macos.md), [Windows](platforms/windows.md) and
[Web](web.md) describe each platform's build and how to share the program. This writes the program and a
directory `my-game-licenses` with the license notices of everything compiled in,
including raylib. raylib and raylib-km use the zlib license, which does not
require shipping the notices, but other dependencies may.

## Next steps

- The [tutorial](tutorial.md) builds a small game step by step from this
  window.
- The [guide](guide.md) explains where raylib-km differs from raylib's C API:
  errors, resources, text and arrays.
- The [API reference](api/index.md) lists every function with its raylib name.
- raylib's [cheatsheet](https://www.raylib.com/cheatsheet/cheatsheet.html)
  and [examples](https://www.raylib.com/examples.html) apply, with function
  names in lowerCamelCase.
