# Demos

Games made with raylib-km, built for the browser as described in
[Web](../web.md). Each page lets you play the game and then shows how it is
made, with its code. The same source runs on the desktop.

The games are played with a keyboard. Click a game to start it; it receives
the keyboard while it has the focus, so click it again after clicking
elsewhere on the page.

## Pong

[![Pong](/images/pong.gif)](pong.md)

The classic game against the computer: paddles and a ball as raylib
rectangles and vectors, movement that does not depend on the frame rate, and
a game state kept apart from drawing.

[Play Pong and see how it is made](pong.md)

## Coin catcher

[![Coin catcher](/images/coin-catcher.gif)](../tutorial.md)

Catch falling coins with a basket. The tutorial builds this game one step at
a time, from an empty window to scores, lives and restarting.

[Play Coin catcher and build it in the tutorial](../tutorial.md)

## Licenses

Each game's page includes code under several licenses: raylib-km and raylib
(zlib), Kinmokusei's and Go's runtimes, and the Emscripten runtime and C
library. The notices of each game's `app.wasm` are in the `app.wasm-licenses`
directory next to it, such as `play/pong/app.wasm-licenses/` on this site;
see [Distributing](../web.md#distributing).
