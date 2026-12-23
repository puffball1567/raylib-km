# Demos

Games of different kinds made with raylib-km, each on a page where you can
play it and then see how it is made, with its code. They run in the browser
as described in [Web](../web.md), and the same source runs on the desktop.

Click a game to start it. It receives the keyboard while it has the focus, so
click it again after clicking elsewhere on the page.

| Game | Kind | What it shows |
|---|---|---|
| [Pong](pong.md) | Arcade | Paddles and a ball, a computer player, rules kept apart from drawing |
| [Coin catcher](../tutorial.md) | Arcade | Built step by step in the tutorial |
| [Snake](snake.md) | Arcade | A grid, moving at a fixed interval, enums |
| [Breakout](breakout.md) | Ball and paddle | Bouncing, aiming with the paddle, a wall of bricks, raymath |
| [Platformer](platformer.md) | Action | A tile map, gravity and jumping, tile collisions, a scrolling 2D camera |
| [Asteroids](asteroids.md) | Shooter | Angles and vectors, drifting, screen wrapping, splitting rocks |
| [Minesweeper](minesweeper.md) | Puzzle | The mouse, left and right clicks, recursion |
| [3D maze](maze3d.md) | 3D | A first-person camera, cubes, grid collisions, a map over the 3D scene |

## Pong

[![Pong](/images/pong.gif)](pong.md)

## Coin catcher

[![Coin catcher](/images/coin-catcher.gif)](../tutorial.md)

## Snake

[![Snake](/images/snake.gif)](snake.md)

## Breakout

[![Breakout](/images/breakout.gif)](breakout.md)

## Platformer

[![Platformer](/images/platformer.gif)](platformer.md)

## Asteroids

[![Asteroids](/images/asteroids.gif)](asteroids.md)

## Minesweeper

[![Minesweeper](/images/minesweeper.gif)](minesweeper.md)

## 3D maze

[![3D maze](/images/maze3d.gif)](maze3d.md)

## Licenses

Each game's page includes code under several licenses: raylib-km and raylib
(zlib), Kinmokusei's and Go's runtimes, and the Emscripten runtime and C
library. The notices of each game's `app.wasm` are in the `app.wasm-licenses`
directory next to it, such as `play/pong/app.wasm-licenses/` on this site;
see [Distributing](../web.md#distributing).
