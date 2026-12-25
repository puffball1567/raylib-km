# Farm

Dig the soil with the hoe, plant seeds, water them, and harvest the crops
when they are ripe. Sell crops at the shipping crate, and buy more seeds from
the seed bags. Save the game at the barn's door; **Continue** on the title
screen loads it, also in the browser after the page is closed.

| | One player | Two players: left | Two players: right |
|---|---|---|---|
| Walk | Arrow keys or WASD | WASD | Arrow keys |
| Use the selected item | Space or Enter | Space | Enter |
| Select an item | Q and E, or 1 to 8 | Q and E, or 1 to 8 | Comma and period |
| Inventory | Tab or I | Tab | Right Shift |

<DemoPlayer name="farm" title="Farm" poster="/images/farm.gif" />

This example is a small farming game with the parts that bigger games are
made of: sprites from a tile sheet, a map, an inventory, saving and loading,
a minimap, and two players on a split screen. The source is
[`examples/farm`](https://github.com/puffball1567/raylib-km/tree/main/examples/farm):

| File | Contents |
|---|---|
| `world.km` | The map as text, and the soil and crops of each tile. |
| `items.km` | The crops, the items and the inventory. |
| `game.km` | The players and animals: walking, and using items and things. |
| `save.km` | Saving the game to a text file and loading it. |
| `main.km` | Drawing, the cameras and split screen, the minimap, the inventory screen, input and the main loop. |
| `assets/tiles.png` | The sprites: [Tiny Farm](https://kenney.nl/assets/tiny-farm) by Kenney, under [CC0](https://creativecommons.org/publicdomain/zero/1.0/) (`assets/License.txt`). |

The code below is taken from those files, which import raylib-km as
`"../../raylib"`; in your own project, import `"raylib-km"`.

## Sprites from a tile sheet

All the sprites are in one image, a tile sheet of 12 by 11 sprites of 16 by
16 pixels. The program loads it once with `loadTexture` and draws a part of
it with `drawTexturePro`: the source rectangle picks the sprite, and the
destination rectangle places it in the world.

<<< @/../examples/farm/main.km#sprites{ts}

Some things are larger than one sprite. The barn is 18 sprites, one for each
of its tiles; where the roof ends, the barn's front is drawn first and the
roof over it.

<<< @/../examples/farm/main.km#barn{ts}

The world is drawn 3 times its size by the camera (see below), so a sprite
covers 48 by 48 pixels of the screen. raylib scales textures without
smoothing unless a filter is set with `setTextureFilter`, so the pixels stay
sharp.

## The ground

Tilled tiles next to each other join into a bed. The tile sheet has the
pieces of a bed: its two ends and its middle, in a row or in a column, and a
bed of one tile, each in a light color for dry soil and a dark one for
watered soil. Looking at the four neighbors chooses the piece.

<<< @/../examples/farm/main.km#ground{ts}

The sheet has no sprites for paths, water or meadow, so they are drawn with
rectangles of single world pixels in the sheet's colors. Where a path or
water meets another tile, a one-pixel edge is drawn, and the outer corners
are cut off to look round. Meadow gets a ragged edge instead. Small marks,
such as blades of grass, are placed by a number computed from the tile's
position, so they are at the same places in every frame without being
stored.

## The map

As in the [Platformer](platformer.md), the map is text, one character for
each tile. Grass, meadow and paths can be walked on, and the soil can be dug
on grass and meadow.

<<< @/../examples/farm/world.km#map{ts}

## Soil and crops

Each grass tile has a `Plot`: whether it is tilled and watered, and the crop
growing on it.

<<< @/../examples/farm/world.km#plots{ts}

A watered crop grows by one stage in each of its growing times until it is
ripe. `version` counts the changes, so that the minimap knows when to draw
the farm again.

<<< @/../examples/farm/world.km#growth{ts}

The crops are a table. Each crop's sprites are in one row of the tile sheet,
in the same order, so a crop needs only its row.

<<< @/../examples/farm/items.km#crops{ts}

## Items and the inventory

An item is a number. Tools have their own numbers, and the seeds and harvest
of crop `i` are `10 + i` and `20 + i`, so a few functions answer what an
item is, and numbers are easy to save.

<<< @/../examples/farm/items.km#items{ts}

The inventory is 16 slots, each an item and a count. The first 8 are the
hotbar at the bottom of the screen; the selected one is the item the player
uses.

<<< @/../examples/farm/items.km#inventory{ts}

Adding items fills the slots that already hold the same item first, then
empty slots, and returns how many did not fit, so that a full inventory is
not an error the caller can miss.

<<< @/../examples/farm/items.km#add{ts}

The inventory screen rearranges the slots: the use key picks up the item
under the cursor and puts it down in another slot, swapping the two.

<<< @/../examples/farm/game.km#inventory-screen{ts}

<<< @/../examples/farm/main.km#inventory-screen{ts}

## Walking

<<< @/../examples/farm/game.km#settings{ts}

<<< @/../examples/farm/game.km#player{ts}

The player collides with the map by a small box at the feet, not the whole
sprite, so the head can overlap a tree behind the player, as it would in a
picture. Moving one axis at a time lets the player slide along a tree when
walking into it at an angle. A walk in a new direction starts by turning in
place for a tenth of a second, so a short press turns the player toward a
tile without leaving the current one.

<<< @/../examples/farm/game.km#walk{ts}

## Using items and things

The player works on the tile in front, which has a white outline on the
screen.

<<< @/../examples/farm/game.km#target{ts}

What the use key does depends on that tile and on the selected item: the
barn's door saves the game, the crate and the seed bags trade, and on grass
or meadow the hoe digs, the watering can waters, seeds are planted, and a
ripe crop is harvested.

<<< @/../examples/farm/game.km#use{ts}

`plot` is a copy of the tile's plot. The changed copy is written back with
`setPlot`, which also counts the change for the minimap.

<<< @/../examples/farm/game.km#trade{ts}

## Saving and loading

The game is saved as text, one line for each player and for each tilled
plot. Text is easy to read and fix while making a game, and a header line
with a version number lets a later version of the game recognize old saves.

<<< @/../examples/farm/save.km#save{ts}

Loading checks every line, and a file that is not a saved game is an error
instead of a game with missing parts. The title screen shows the error.

<<< @/../examples/farm/save.km#load{ts}

`saveFileText` and `loadFileText` are raylib's functions. On the desktop,
`farm-save.txt` is in the directory the program was started from. In a
browser, the files of a program are in memory; the page lists the file in
the loader's `saves` option, which keeps it in the browser's local storage,
as described in [Web](../web.md#saved-files).

## Cameras and the split screen

Each player has a camera that follows the player and stops at the edges of
the map. `zoom: 3` draws the world 3 times its size, and the target is
rounded to whole screen pixels so the sprites' edges stay sharp.

<<< @/../examples/farm/main.km#camera{ts}

For two players, the screen is two views side by side. Each view is drawn
with its own camera, in scissor mode: `beginScissorMode` limits drawing to a
rectangle of the screen, so one view's world cannot spill into the other.
The camera's `offset`, the middle of its view, places the world in the view.

<<< @/../examples/farm/main.km#split{ts}

## The minimap

The minimap is a picture of the whole farm, 3 pixels for each tile. Drawing
1,120 rectangles in every frame is not needed, as the farm changes only when
the soil does, so the picture is drawn once into a render texture, a texture
that raylib draws into as it draws on the screen. Each frame draws that
texture and the players' dots over it.

<<< @/../examples/farm/main.km#minimap{ts}

## The hotbar and messages

The hotbar is drawn after `endMode2D`, in screen coordinates, so it stays in
place in its view. The text above it shows the last message, or what the use
key does on the tile in front of the player.

<<< @/../examples/farm/main.km#hud{ts}

## Input for one and two players

The input of a player is a struct, `Input`, so the game's rules do not read
the keyboard. One player gets both sets of keys; two players get one set
each.

<<< @/../examples/farm/game.km#input{ts}

<<< @/../examples/farm/main.km#input{ts}

## The title screen and the main loop

<<< @/../examples/farm/main.km#title{ts}

The main loop shows the title screen until a game starts, then updates and
draws the game. It saves the game when a player uses the barn's door, and
draws the minimap again after the soil changes. When started from another
directory, the program looks for `assets/` next to the executable, as on the
[platform pages](../platforms/linux.md#files-the-program-loads).

<<< @/../examples/farm/main.km#loop{ts}

## Run it

In a clone of the repository, run it from its directory, where it finds
`assets/` and writes `farm-save.txt`:

```sh
cd examples/farm
keika run main.km
```

Ideas to try: add a day and night cycle in which crops grow overnight, a
fence the animals cannot cross, or a shop screen that lists the seeds with
their prices.
