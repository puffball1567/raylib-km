# Space rocks

Turn the ship with the Left and Right arrow keys or A and D, thrust with Up
or W, and shoot with Space. Every rock breaks into two smaller ones until the
smallest disappear. Clear the rocks for the next wave. Enter starts a new
game.

<DemoPlayer name="space-rocks" title="Space rocks" poster="/images/space-rocks.gif" />

This example shows movement with angles and vectors: a ship that turns and
drifts, bullets, rocks that split, and a screen whose edges wrap around. The
source is
[`examples/space-rocks`](https://github.com/puffball1567/raylib-km/tree/main/examples/space-rocks):

| File | Contents |
|---|---|
| `game.km` | The ship, the bullets, the rocks and the rules. |
| `main.km` | Drawing and the main loop. |

The code below is taken from those files, which import raylib-km as
`"../../raylib"` and raymath as `"../../raymath"`; in your own project,
import `"raylib-km"` and `"raylib-km/raymath"`.

## Ships, bullets and rocks

<<< @/../examples/space-rocks/game.km#settings{ts}

Every object has a position and a velocity, both `Vector2`. The ship also
has an angle, in degrees.

<<< @/../examples/space-rocks/game.km#types{ts}

## Each frame

<<< @/../examples/space-rocks/game.km#update{ts}

## Turning and drifting

`facing` turns the vector that points up by the ship's angle, with
raymath's `vector2Rotate`, which takes radians; `DEG2RAD` converts degrees.
Thrust adds to the velocity in that direction, so the ship keeps drifting
after the key is released, and slows down only through drag.

<<< @/../examples/space-rocks/game.km#ship{ts}

`pow(DRAG, dt)` makes the drag independent of the frame rate: after one
second the ship keeps 45% of its speed, however many frames that second had.

## Wrapping around

Objects that leave one edge come back at the other. raymath's `wrap` keeps a
value in a range by adding or subtracting the range's size.

<<< @/../examples/space-rocks/game.km#helpers{ts}

## Bullets

A bullet starts at the ship's nose, moves at the ship's velocity plus its
own, and disappears after 0.9 seconds.

<<< @/../examples/space-rocks/game.km#bullets{ts}

## Breaking rocks

A rock hit by a bullet gives two smaller rocks, flying 40 degrees to each
side of its course and faster. Both the rock and the bullet disappear.

<<< @/../examples/space-rocks/game.km#rocks{ts}

The ship crashes when its center comes closer to a rock than the rock's
radius plus most of the ship's; the ship's corners may graze a rock. After a
crash, it is safe for two seconds.

<<< @/../examples/space-rocks/game.km#crash{ts}

Each wave places one more large rock than the last, away from the ship:

<<< @/../examples/space-rocks/game.km#waves{ts}

## Drawing

The ship is computed from its angle: the nose ahead, the wings behind and to
the sides. `drawTriangleLines` draws its outline; the flame of the thrust is
a filled triangle.

<<< @/../examples/space-rocks/main.km#ship{ts}

The rocks are heptagons, drawn by `drawPolyLines`, turned to each rock's
rotation.

<<< @/../examples/space-rocks/main.km#draw{ts}

<<< @/../examples/space-rocks/main.km#loop{ts}

## Run it

In a clone of the repository:

```sh
keika run examples/space-rocks/main.km
```

Ideas to try: add a sound for shots with `loadSound` and `playSound`, or a
saucer that shoots back.
