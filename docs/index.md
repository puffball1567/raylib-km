---
layout: home
title: raylib-km
titleTemplate: raylib 6.2 for Kinmokusei

hero:
  name: raylib-km
  text: raylib 6.2 for Kinmokusei
  tagline: Write games with raylib's simple API in Kinmokusei. Programs read like raylib's C examples, and incorrect calls are caught before they reach raylib.
  image:
    src: /images/pong.gif
    alt: The Pong example played by two computer players
  actions:
    - theme: brand
      text: Get started
      link: /getting-started
    - theme: alt
      text: Play the demos
      link: /demos/
    - theme: alt
      text: Guide
      link: /guide
    - theme: alt
      text: API reference
      link: /api/

features:
  - title: Complete
    details: All 619 functions of raylib 6.2 are covered. 603 are bound, and 16 are not needed because the binding manages raylib's memory.
    link: /coverage
    linkText: Coverage
  - title: Tested
    details: Every bound function is tested, in CI without a window or GPU on Linux, macOS and Windows, or in a real window for what the software renderer cannot show.
    link: /coverage
    linkText: How each function is tested
  - title: Safe to call
    details: Using a released resource, a NaN coordinate or an out-of-range key throws RaylibError instead of reaching raylib. Known raylib 6.2 issues that would corrupt memory are worked around.
    link: /known-issues
    linkText: Known raylib issues
  - title: Self-contained
    details: raylib's C sources are compiled with your program. There is no raylib library to install.
    link: /installation
    linkText: Installation
---

## A first window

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

The animation above is the Pong example from the repository
(`examples/pong`), played by two computer players and rendered by raylib-km
with raylib's software renderer.

[Install the tools](installation.md), then follow
[Getting started](getting-started.md) to build this window in a new project.
