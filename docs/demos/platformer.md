# Platformer

Run with the arrow keys or A and D, and jump with Space, Up or W; hold the
key for a higher jump. Collect the coins and reach the flag. Falling into a
pit starts again from the beginning. Enter starts a new game.

<DemoPlayer name="platformer" title="Platformer" poster="/images/platformer.gif" />

This example shows a level made of tiles, gravity and jumping, collisions
with the tiles, and a 2D camera that scrolls with the player. The source is
[`examples/platformer`](https://github.com/puffball1567/raylib-km/tree/main/examples/platformer):

| File | Contents |
|---|---|
| `level.km` | The level as text, and the tiles it describes. |
| `game.km` | The player's movement and collisions, and the coins. |
| `main.km` | The camera, drawing and the main loop. |

The code below is taken from those files, which import raylib-km as
`"../../raylib"`; in your own project, import `"raylib-km"`.

## The level as text

Each character of `MAP` is a tile of 32 by 32 pixels. Text is easy to edit,
and the level is more than twice as wide as the window.

<<< @/../examples/platformer/level.km#map{ts}

`loadLevel` reads the text once: which tiles are ground, where the coins
are, and where the player starts and the flag stands. `line[column:column + 1]`
is the character at `column`, as a string.

<<< @/../examples/platformer/level.km#load{ts}

`solidAt` answers whether a tile is ground. Asking about a tile outside the
level is not an error: the sides are walls, and above and below is open, so
the player can jump above the top and fall into pits.

<<< @/../examples/platformer/level.km#level{ts}

## Gravity and jumping

<<< @/../examples/platformer/game.km#settings{ts}

Each frame sets the sideways speed from the keys, starts a jump when the
player stands on the ground, and lets gravity pull the player down.
Releasing the jump key while rising cuts the upward speed, so a short press
makes a short jump.

<<< @/../examples/platformer/game.km#update{ts}

`min(dt, MAX_STEP)` limits the time step. When a browser tab comes back from
the background, the first frame can be long; without the limit, the player
would move far enough in one step to pass through the ground.

## Colliding with tiles

The player moves sideways first, then up or down, and each move is undone as
far as a tile is in the way. Separating the two directions makes each case
simple: a tile hit while moving right must be to the right.

<<< @/../examples/platformer/game.km#collisions{ts}

Landing on a tile is what puts the player on the ground, which allows the
next jump. `math.Floor` from Go's standard library rounds down, so a position
left of the level gives a negative tile index instead of 0.

## Coins

<<< @/../examples/platformer/game.km#coins{ts}

## The camera

A `Camera2D` shows part of a larger world. `target` is the point of the
world that appears at `offset` on the screen; following the player means
setting `target` to the player's position, here limited so that the camera
stops at the ends of the level.

<<< @/../examples/platformer/main.km#camera{ts}

Everything drawn between `beginMode2D` and `endMode2D` is in world
coordinates and moves with the camera. The text drawn after `endMode2D`
stays in place on the screen.

<<< @/../examples/platformer/main.km#draw{ts}

## The main loop

The jump uses both `isKeyPressed`, for the start of the jump, and
`isKeyDown`, for whether the key is still held.

<<< @/../examples/platformer/main.km#loop{ts}

## Run it

In a clone of the repository:

```sh
keika run examples/platformer/main.km
```

Ideas to try: add enemies that walk between two tiles, or load the level
from a text file with `loadFileText` so it can be edited without rebuilding.
