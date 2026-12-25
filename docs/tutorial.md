# Tutorial: Coin catcher

This tutorial builds a small game, one step at a time. Coins fall from the top
of the window; move the basket with the arrow keys (or A and D) to catch them.
Three missed coins end the game.

Play the finished game here first: click it, then use the arrow keys. When
three coins are missed, press Enter to play again.

<DemoPlayer name="coin-catcher" title="Coin catcher" poster="/images/coin-catcher.gif" />

Each step lists the whole `main.km`, with the lines added or changed since the
previous step highlighted. Every step runs as it is, so you can stop at any
step and play what you have.

## Before you start

Follow [Getting started](getting-started.md) to create a project with
raylib-km. This tutorial uses the same project; each step replaces `main.km`
and runs it with:

```sh
keika run
```

## 1. Draw the basket

The window is 800 by 450 pixels. Its origin is the top-left corner, with x
increasing to the right and y increasing downward. The basket is a rectangle
near the bottom of the window.

<<< @/snippets/coin-catcher/step-1.km{ts}

- `Rectangle` is raylib's rectangle struct. Its fields `x`, `y`, `width` and
  `height` are `float32`, so integer constants are converted with
  `float32(...)`.
- `drawRectangleRec` draws a rectangle in one color. `DARKBLUE` and
  `RAYWHITE` are colors from raylib's palette.
- Each frame clears the whole window and draws everything again. This is how
  every raylib program draws.

## 2. Move the basket

<<< @/snippets/coin-catcher/step-2.km{ts}

- `isKeyDown` reports whether a key is held during this frame. Keys are values
  of the `KeyboardKey` enum.
- `getFrameTime` is the time in seconds since the previous frame. Multiplying
  the speed (pixels per second) by it moves the basket at the same speed
  whatever the frame rate.
- `min` and `max` keep the basket inside the window.
- `basket` is now declared with `let`, because the program changes it.

## 3. Drop a coin

<<< @/snippets/coin-catcher/step-3.km{ts}

- `struct Coin` groups the coin's position and speed. `Vector2` is raylib's 2D
  vector, with fields `x` and `y`.
- `getRandomValue(min, max)` returns a random integer between `min` and `max`,
  inclusive. raylib seeds the generator when the window opens, so each run is
  different.
- A coin that leaves the bottom of the window is replaced by a new one.
- The coin is two circles: an orange one and a smaller gold one on top.
  Shapes drawn later cover earlier ones.

## 4. Catch the coin

<<< @/snippets/coin-catcher/step-4.km{ts}

- `checkCollisionCircleRec` reports whether a circle overlaps a rectangle.
  raylib has a function like this for each pair of shapes; see
  [Shapes](api/shapes.md).
- `drawText` draws text with raylib's built-in font. Its arguments are the
  text, the position of its top-left corner, the font size and the color.
  `strconv.Itoa` from Go's standard library converts the score to text.

## 5. Gather the game state

The loop in `run` now handles input, rules and drawing together. Before adding
more rules, this step moves the state into a `Game` struct, the rules into its
`update` method and the drawing into `drawGame`. The game plays exactly as in
step 4.

<<< @/snippets/coin-catcher/step-5.km{ts}

- `update` is a `pointer` method, because it changes the game. `drawGame` only
  reads it.
- `update` receives the keys as two booleans instead of reading the keyboard
  itself, so the rules do not depend on input. The animation at the top of
  this page uses the same `Game` with a computer player that chooses the
  booleans.
- `newGame` builds the starting state. The next steps use it to start over.

## 6. More coins, and lives

<<< @/snippets/coin-catcher/step-6.km{ts}

- `coins` is a slice, `Coin[]`. `append` adds a coin to it.
- `spawnTimer` counts down to the next coin. `spawnInterval` shortens the wait
  as the score grows, so the game gets harder.
- Each frame builds a new slice, `falling`, with the coins that are neither
  caught nor missed. `for (const coin of this.coins)` gives a copy of each
  coin, so the moved coin is a copy, `moved`, that goes into the new slice.
- A missed coin costs a life. Nothing stops the game yet; the next step does.

## 7. Game over and restart

<<< @/snippets/coin-catcher/step-7.km{ts}

- `over` is a method that only reads the game, so it is not a `pointer`
  method.
- When the game is over, `update` returns at once: the basket and the coins
  stop.
- `isKeyPressed` reports a key only in the frame where it goes down, unlike
  `isKeyDown`, which reports it in every frame while it is held. Pressing
  Enter replaces the game with a new one.
- `measureText` returns the width of a text in pixels. `drawCentered` uses it
  to center the messages.

## 8. Share the game

Build an executable, as in [Getting started](getting-started.md#_5-build-an-executable):

```sh
keika build -o coin-catcher
```

raylib is compiled into the program, so it runs on another computer with the
same operating system and architecture without installing raylib. On Linux,
that computer needs the OpenGL and X11 libraries, which desktop systems
include.

The game also builds for the browser, as [Web](web.md) describes; that is how
this page runs it. [Publishing a game](publishing.md) lists places to share
it, such as itch.io and Steam. [Demos](demos/index.md) has more games, each
with how it is made.

## Ideas to try

- Add a red coin that costs a life when caught. `drawCircleV` with `RED`
  draws it, and a field in `Coin` tells the two kinds apart.
- Keep the best score across games in a variable outside `Game`.
- Play a sound when a coin is caught: `initAudioDevice`, `loadSound` and
  `playSound`, as described in the [guide](guide.md) and [Audio](api/audio.md).
- Draw a picture instead of a rectangle: `loadTexture` and `drawTexture`, in
  [Textures](api/textures.md).
