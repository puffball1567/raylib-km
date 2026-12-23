# Brick breaker

Move the paddle with the arrow keys or A and D, and launch the ball with
Space. Clear every brick to win; three missed balls end the game. Enter
starts a new game.

<DemoPlayer name="brick-breaker" title="Brick breaker" poster="/images/brick-breaker.gif" />

This example shows a ball that bounces off walls, a paddle and a wall of
bricks, with raymath's vector functions. The source is
[`examples/brick-breaker`](https://github.com/puffball1567/raylib-km/tree/main/examples/brick-breaker):

| File | Contents |
|---|---|
| `game.km` | The paddle, the ball, the bricks and the rules. |
| `main.km` | Drawing and the main loop. |

The code below is taken from those files, which import raylib-km as
`"../../raylib"` and raymath as `"../../raymath"`; in your own project,
import `"raylib-km"` and `"raylib-km/raymath"`.

## The state

<<< @/../examples/brick-breaker/game.km#settings{ts}

The bricks are a slice of rows, each a slice of `boolean`: whether the
brick is still standing. Until it is launched, the ball rests on the paddle.

<<< @/../examples/brick-breaker/game.km#state{ts}

## Each frame

`update` moves the paddle, keeps the ball on it until Space is pressed, and
otherwise moves the ball and checks what it hits.

<<< @/../examples/brick-breaker/game.km#update{ts}

- `vector2Normalize` makes a vector one unit long, and `vector2Scale`
  multiplies it, so `vector2Scale(vector2Normalize(direction), BALL_SPEED)`
  is a velocity with that direction and speed.
- `vector2Add(this.ball, vector2Scale(this.velocity, dt))` moves the ball by
  its velocity for `dt` seconds.

## Walls

Bouncing reverses one component of the velocity. The ball is also put back
inside the window, so it cannot stay outside and bounce again in the next
frame.

<<< @/../examples/brick-breaker/game.km#walls{ts}

## The paddle

Where the ball hits the paddle decides its new direction: straight up in the
middle, and at a steeper angle toward the ends. This is what lets the player
aim.

<<< @/../examples/brick-breaker/game.km#paddle{ts}

`checkCollisionCircleRec` is raylib's test for a circle overlapping a
rectangle.

## Bricks

The first standing brick that the ball touches is removed. The ball bounces
sideways if it came from beside the brick, and up or down otherwise; its
position in the previous frame tells which.

<<< @/../examples/brick-breaker/game.km#bricks{ts}

`brickRectangle` computes where a brick is from its row and column, so the
bricks need no stored positions:

<<< @/../examples/brick-breaker/game.km#layout{ts}

## Drawing and the main loop

Each row of bricks has its own color, from a fixed-size array of five
colors.

<<< @/../examples/brick-breaker/main.km#draw{ts}

<<< @/../examples/brick-breaker/main.km#loop{ts}

## Run it

In a clone of the repository:

```sh
keika run examples/brick-breaker/main.km
```

Ideas to try: speed the ball up a little with each brick, or add a second
level with a different layout.
