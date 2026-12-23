# Snake

Steer the snake with the arrow keys or WASD, eat the red food to grow, and
do not hit the walls or yourself. Enter starts a new game.

<DemoPlayer name="snake" title="Snake" poster="/images/snake.gif" />

This example shows a game on a grid that moves in steps at a fixed interval,
whatever the frame rate. The source is
[`examples/snake`](https://github.com/puffball1567/raylib-km/tree/main/examples/snake):

| File | Contents |
|---|---|
| `game.km` | The grid, the snake and the rules. |
| `main.km` | Input, drawing and the main loop. |

The code below is taken from those files, which import raylib-km as
`"../../raylib"`; in your own project, import `"raylib-km"`.

## The grid

The window is 32 by 18 cells of 25 pixels. The snake moves one cell every
0.11 seconds.

<<< @/../examples/snake/game.km#settings{ts}

A position on the grid is a `Cell`, and the snake is a slice of cells with
its head first. `Direction` is an enum: a type with four named values.

<<< @/../examples/snake/game.km#types{ts}

## Moving at a fixed interval

The frame rate is up to the display, or in a browser up to the browser, so
the snake does not move every frame. `update` adds up the time and moves the
snake once for every 0.11 seconds that has passed.

<<< @/../examples/snake/game.km#update{ts}

A move puts a new head in front of the snake and drops the tail, unless the
snake eats: then the tail stays, and the snake is one cell longer. The tail
cell is left out when checking whether the head hits the body, because the
tail moves away in the same step.

<<< @/../examples/snake/game.km#step{ts}

Structs with only comparable fields can be compared with `==`, as
`head == this.food` does.

## Turning

A key press only records the direction of the next move, so two presses
between moves cannot turn the snake back into itself.

<<< @/../examples/snake/game.km#turn{ts}

The helpers find the next cell in a direction, check the edges, and place new
food on a free cell with raylib's `getRandomValue`.

<<< @/../examples/snake/game.km#cells{ts}

## Drawing

Every frame draws the whole grid: a checkerboard background, the food, then
the snake, with its head in a darker green.

<<< @/../examples/snake/main.km#draw{ts}

## The main loop

`isKeyPressed` reports a key once, in the frame where it goes down, which
suits turning: holding a key does not repeat the turn.

<<< @/../examples/snake/main.km#loop{ts}

## Run it

In a clone of the repository:

```sh
keika run examples/snake/main.km
```

Ideas to try: speed the snake up as it grows by making the interval a field
of `Game`, or let it wrap around the edges instead of hitting them.
