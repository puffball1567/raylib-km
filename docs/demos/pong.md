# Pong

Play the game, then see how it is made. Move the left paddle with W and S or
the Up and Down arrow keys; the computer plays the right paddle. The first to
five points wins, and R restarts.

<DemoPlayer name="pong" title="Pong" poster="/images/pong.gif" />

The source is [`examples/pong`](https://github.com/puffball1567/raylib-km/tree/main/examples/pong)
in the repository, about 200 lines in three files:

| File | Contents |
|---|---|
| `game.km` | The game's state and rules. It does not call raylib's drawing or input functions. |
| `render.km` | Drawing a frame of the game. |
| `main.km` | The window and the main loop: input, update, draw. |

Keeping the rules apart from the drawing and input makes each part short,
and lets the rules be read and tested on their own.

The code below is taken from those files. In the repository they import
raylib-km as `"../../raylib"`, its location there; in your own project, import
`"raylib-km"`, as in [Getting started](../getting-started.md).

## Settings

The sizes and speeds are constants at the top of `game.km`. Speeds are in
pixels per second, so the game runs at the same speed at any frame rate.

<<< @/../examples/pong/game.km#settings{ts}

raylib's drawing functions take `int32` coordinates and `float32` positions,
so the constants have those types and need no conversion where they are used.

## The game state

Everything that changes during a game is in one struct. The paddles are
raylib `Rectangle`s and the ball is a `Vector2`, so they can be passed
straight to raylib's drawing and collision functions.

<<< @/../examples/pong/game.km#state{ts}

`newGame` places both paddles in the middle and serves the ball toward the
computer:

<<< @/../examples/pong/game.km#new-game{ts}

`serve` puts the ball back in the center. It is a `pointer` method because it
changes the game; `finished` only reads it.

<<< @/../examples/pong/game.km#serve{ts}

## Moving the paddles

`update` advances the game by `dt`, the seconds since the last frame. The
player's paddle moves while a key is held. The computer's paddle follows the
ball at a lower top speed, which is what lets the player score.

<<< @/../examples/pong/game.km#paddles{ts}

`clampPaddle` keeps a paddle inside the window, with Kinmokusei's built-in
`min` and `max`.

## Moving the ball

The ball moves by its velocity times `dt`. At the top and bottom edges its
vertical velocity is reversed; at a paddle, its horizontal velocity. The ball
is also moved back out of the wall or paddle, so that it cannot bounce twice.

<<< @/../examples/pong/game.km#ball{ts}

`hits` finds the point of the paddle nearest to the ball's center and checks
whether it is within the ball's radius. raylib's `checkCollisionCircleRec`
does the same; this version shows the calculation.

<<< @/../examples/pong/game.km#hits{ts}

## Scoring

A ball that leaves the window on one side is a point for the other side,
which serves toward the player who lost the point.

<<< @/../examples/pong/game.km#score{ts}

## Drawing

`drawGame` in `render.km` draws a whole frame: it clears the window, then
draws the center line, the paddles, the ball and the scores.

<<< @/../examples/pong/render.km#draw{ts}

- `drawRectangleRec` and `drawCircleV` take the `Rectangle` and `Vector2`
  from the game state as they are.
- `strconv.Itoa` from Go's standard library turns a score into text; the
  file imports it with `import go strconv from "strconv"`.
- `drawCentered` centers a text with `measureText`, which returns its width
  in pixels.

## The main loop

`main.km` opens the window and runs the loop that every raylib program has:
read the input, update the game, draw.

<<< @/../examples/pong/main.km#loop{ts}

- `initWindow` returns a `Result`; `?` returns its error from `run`, and
  `main` prints it.
- `isKeyDown` reports a key in every frame while it is held, and
  `isKeyPressed` only in the frame where it goes down. Holding R restarts the
  game once.
- `getFrameTime` returns `dt`. Together with speeds in pixels per second, it
  makes the game independent of the frame rate, which matters in browsers,
  where `setTargetFPS` has no effect.

## Run it

In a clone of the repository:

```sh
keika run examples/pong/main.km
```

The same source builds for the browser, which is how it runs on this page;
see [Web](../web.md). To build it for your own system, see
[Platforms](../platforms/linux.md).
