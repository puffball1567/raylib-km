# 3D maze

Find the golden exit. Turn with the Left and Right arrow keys or A and D, and
walk with Up and Down or W and S. The map in the corner shows where you are.
Enter starts a new game.

<DemoPlayer name="maze3d" title="3D maze" poster="/images/maze3d.gif" />

This example shows a first-person view with a 3D camera, walls drawn as
cubes, collisions on a grid, and a 2D map drawn over the 3D scene. The
source is
[`examples/maze3d`](https://github.com/puffball1567/raylib-km/tree/main/examples/maze3d):

| File | Contents |
|---|---|
| `game.km` | The maze and the player's movement. |
| `main.km` | The camera, the 3D scene, the map and the main loop. |

The code below is taken from those files, which import raylib-km as
`"../../raylib"` and raymath as `"../../raymath"`; in your own project,
import `"raylib-km"` and `"raylib-km/raymath"`.

## The maze

The maze is text, as in the [Platformer](platformer.md). Each cell is one
unit wide in the 3D world, and walls are one unit tall.

<<< @/../examples/maze3d/game.km#map{ts}

<<< @/../examples/maze3d/game.km#maze{ts}

## Walking

The player moves on the ground, so the position is a `Vector2` whose `x` and
`y` are the world's x and z. The angle is the direction the player faces.

<<< @/../examples/maze3d/game.km#state{ts}

<<< @/../examples/maze3d/game.km#settings{ts}

The player turns, then moves along each axis separately. When a move along
one axis would enter a wall, only that axis is stopped, so walking into a
wall at an angle slides along it.

<<< @/../examples/maze3d/game.km#update{ts}

<<< @/../examples/maze3d/game.km#collision{ts}

## The camera

A `Camera3D` looks from `position` toward `target`, with `up` as the up
direction and a vertical field of view of `fovy` degrees. Here it is at the
player's eyes and looks one unit ahead.

<<< @/../examples/maze3d/main.km#camera{ts}

## The 3D scene

Between `beginMode3D` and `endMode3D`, drawing is in 3D: `drawPlane` draws
the floor, `drawCube` and `drawCubeWires` each wall, and `drawSphere` the
exit.

<<< @/../examples/maze3d/main.km#world{ts}

## The map

After `endMode3D`, drawing is in 2D again, on top of the 3D scene. The map
draws each cell as a small rectangle, the exit, and the player with a line
for the direction it faces.

<<< @/../examples/maze3d/main.km#minimap{ts}

<<< @/../examples/maze3d/main.km#loop{ts}

## Run it

In a clone of the repository:

```sh
keika run examples/maze3d/main.km
```

Ideas to try: look around with the mouse using `disableCursor` and
`getMouseDelta`, or give the walls a texture with `loadTexture` and a cube
mesh from `genMeshCube`.
