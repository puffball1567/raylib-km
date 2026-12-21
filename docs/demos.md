# Demos

These games are raylib-km programs built for the browser, as described in
[Web](web.md). The same source runs on the desktop with `keika run`.

They are played with a keyboard. Click a game to start it; it receives the
keyboard while it has the focus, so click it again after clicking elsewhere
on the page.

## Pong

Move the left paddle with W and S or the Up and Down arrow keys. The right
paddle is played by the computer. The first to five points wins; press R to
restart.

<DemoPlayer name="pong" title="Pong" poster="/images/pong.gif" />

Source: [`examples/pong`](https://github.com/puffball1567/raylib-km/tree/main/examples/pong).

## Coin catcher

Move the basket with the Left and Right arrow keys, or A and D, to catch the
falling coins. Three missed coins end the game; press Enter to play again.

<DemoPlayer name="coin-catcher" title="Coin catcher" poster="/images/coin-catcher.gif" />

Source: the last step of the [tutorial](tutorial.md#_7-game-over-and-restart), which
builds this game one step at a time.

## Licenses

Each demo's page includes code under several licenses: raylib-km and raylib
(zlib), Kinmokusei's and Go's runtimes, and the Emscripten runtime and C
library. The notices of each demo's `app.wasm` are in its `app.wasm-licenses`
directory, next to the page; see [Distributing](web.md#distributing).
