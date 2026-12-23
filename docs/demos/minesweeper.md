# Minesweeper

Left-click a cell to open it, and right-click to flag a mine. A number tells
how many of the eight cells around it hide mines. Open every safe cell to
win; after the game ends, click to play again.

<DemoPlayer name="minesweeper" title="Minesweeper" poster="/images/minesweeper.gif" />

This example shows a mouse-driven puzzle: finding the cell under the
pointer, left and right clicks, and opening an empty area with a recursive
function. The source is
[`examples/minesweeper`](https://github.com/puffball1567/raylib-km/tree/main/examples/minesweeper):

| File | Contents |
|---|---|
| `game.km` | The board and the rules. |
| `main.km` | The layout, mouse input, drawing and the main loop. |

The code below is taken from those files, which import raylib-km as
`"../../raylib"`; in your own project, import `"raylib-km"`.

## The board

<<< @/../examples/minesweeper/game.km#settings{ts}

Each cell knows whether it hides a mine, whether it is open or flagged, and
how many mines are next to it. `State` is an enum of the game's stages.

<<< @/../examples/minesweeper/game.km#types{ts}

## Placing the mines

The mines are placed at the first click, never on or next to the clicked
cell, so the first click always opens an area. Then each cell counts the
mines around it.

<<< @/../examples/minesweeper/game.km#mines{ts}

## Opening cells

Opening a mine loses. Opening a cell with no mines around it also opens its
eight neighbors, and those with no mines around them open theirs: `flood`
calls itself, and stops at cells that are open, flagged, or next to a mine.

<<< @/../examples/minesweeper/game.km#open{ts}

<<< @/../examples/minesweeper/game.km#flag{ts}

## From the mouse to a cell

`getMousePosition` returns the pointer's position in the window. Dividing by
the cell size gives the column and row; the bar at the top is not part of the
board.

<<< @/../examples/minesweeper/main.km#layout{ts}

## Drawing

A closed cell is gray, with a flag if it is flagged; an open one shows its
number in the number's own color. When the game is lost, the remaining mines
are shown.

<<< @/../examples/minesweeper/main.km#draw{ts}

## The main loop

`isMouseButtonPressed` reports a click once, in the frame where the button
goes down. In the browser, the page keeps the right button from opening its
menu.

<<< @/../examples/minesweeper/main.km#loop{ts}

## Run it

In a clone of the repository:

```sh
keika run examples/minesweeper/main.km
```

Ideas to try: open all neighbors of a numbered cell when it already has as
many flags around it as its number, or add a choice of board sizes.
