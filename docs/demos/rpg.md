# RPG

A party of three travels from battle to battle. In a battle, choose each
hero's command, then watch the turn play out, told by messages. Between
battles, the camp menu uses items and healing spells, shows each hero's
status, rests at the inn, and saves the game in one of three slots.

| Key | Action |
|---|---|
| Arrow keys or WASD | Move the cursor |
| Space, Enter or Z | Choose |
| X or Backspace | Go back |

<DemoPlayer name="rpg" title="RPG" poster="/images/rpg.gif" />

This example shows the parts of a classic turn-based role-playing game:
pictures drawn from text, menus that go through steps, a turn ordered by
speed, messages that change the numbers on the screen as they appear, a
party that gains levels, and saving in slots. The source is
[`examples/rpg`](https://github.com/puffball1567/raylib-km/tree/main/examples/rpg):

| File | Contents |
|---|---|
| `monsters.km` | The monsters, and their pictures as text. |
| `party.km` | The heroes, their spells and growth, and the items. |
| `battle.km` | Battles: commands, the order of a turn, actions and messages. |
| `camp.km` | The menu between battles. |
| `save.km` | Saving and loading in three slots. |
| `main.km` | The windows, the battle and camp screens, the title screen and the main loop. |

The code below is taken from those files, which import raylib-km as
`"../../raylib"`; in your own project, import `"raylib-km"`.

## Pictures as text

The monsters are pictures of 16 by 16 pixels, written in the source as text,
one character for each pixel. Each character is a color of a small palette,
and `.` is transparent. A picture in text is easy to change, and needs no
image files.

<<< @/../examples/rpg/monsters.km#art{ts}

`drawArt` draws each pixel as a square, `scale` screen pixels wide; the
boss is drawn larger with a larger scale. The flash, all white, is how a
hit monster blinks.

<<< @/../examples/rpg/monsters.km#monsters{ts}

## The party

The spells and items are tables, and the heroes refer to spells by their
index.

<<< @/../examples/rpg/party.km#spells{ts}

<<< @/../examples/rpg/party.km#items{ts}

<<< @/../examples/rpg/party.km#heroes{ts}

Each hero grows differently: a table gives what a level adds, and which
spells are learned at which level. `expForLevel` is the experience a level
needs, growing with the square of the level.

<<< @/../examples/rpg/party.km#level{ts}

## Windows and menus

Every screen is made of the same window: black, with a white border with
round corners. Lists of choices are windows with a cursor, a triangle that
blinks while its list is the one the keys move.

<<< @/../examples/rpg/main.km#windows{ts}

The heroes' windows show their name, level, HP and MP, in yellow when the
HP is low and red when a hero has fallen.

<<< @/../examples/rpg/main.km#party-windows{ts}

## Choosing commands

A menu that goes through steps keeps a cursor for each step: the command,
then the spell or item, then the target. Confirm goes to the next step, and
cancel goes back one, or to the previous hero's command.

<<< @/../examples/rpg/battle.km#types{ts}

<<< @/../examples/rpg/battle.km#menu{ts}

## The turn

When every hero has a command, the monsters choose theirs, and all the
actions are sorted: guarding first, then by speed with a little luck, so the
order changes from turn to turn.

<<< @/../examples/rpg/battle.km#turn{ts}

## Actions and messages

An action works out what happens at once, and changes the heroes and
monsters, but the screen shows it a message at a time. Each message carries
its effect, such as damage to a hero, and the numbers on the screen,
`shownHp` and `shownMp`, change when the message appears. The player reads
"Ren takes 9 damage." at the moment Ren's HP drops.

<<< @/../examples/rpg/battle.km#actions{ts}

<<< @/../examples/rpg/battle.km#damage{ts}

`update` types the newest message a letter at a time, pauses, and shows the
next. Confirm finishes the typing or ends the pause. When no message is
left, the next action runs; when no action is left, the turn ends.

<<< @/../examples/rpg/battle.km#update{ts}

<<< @/../examples/rpg/battle.km#effects{ts}

## Drawing a battle

The enemies stand side by side on one line. A hit enemy blinks, an
attacking one steps forward, and a defeated one fades out. When a hero is
hit, everything is drawn a few pixels off, a different amount in every
frame, so the screen shakes.

<<< @/../examples/rpg/main.km#battle{ts}

The backdrop is bands of color whose shade follows two sine waves of the
height and the time, so the bands seem to flow.

<<< @/../examples/rpg/main.km#backdrop{ts}

## Encounters

<<< @/../examples/rpg/battle.km#encounter{ts}

## The camp menu

Between battles, the camp menu has the same steps as the command menu: an
item, then the hero to use it on; a caster, a spell, then its target.

<<< @/../examples/rpg/camp.km#screens{ts}

<<< @/../examples/rpg/camp.km#update{ts}

<<< @/../examples/rpg/camp.km#items{ts}

`useItem` keeps an item that would do nothing, such as a herb for a hero
whose HP is full.

<<< @/../examples/rpg/party.km#use{ts}

<<< @/../examples/rpg/camp.km#magic{ts}

<<< @/../examples/rpg/main.km#camp{ts}

## Saving in slots

Each slot is a text file. Saving asks before it replaces a used slot.

<<< @/../examples/rpg/camp.km#save{ts}

<<< @/../examples/rpg/save.km#save{ts}

<<< @/../examples/rpg/save.km#load{ts}

The title screen and the save screen describe each slot by loading it. In
a browser, the page lists the three files in the loader's `saves` option,
which keeps them in the browser's local storage; see
[Web](../web.md#saved-files).

## The title screen and the main loop

The program is in one of three modes: the title screen, the camp or a
battle. After a lost battle, the party wakes at the inn with half of its
gold.

<<< @/../examples/rpg/main.km#title{ts}

<<< @/../examples/rpg/main.km#loop{ts}

## Run it

In a clone of the repository:

```sh
keika run examples/rpg/main.km
```

The saved games, `rpg-save-1.txt` to `rpg-save-3.txt`, are written in the
directory the program is started from.

Ideas to try: add equipment that changes attack and defense, a shop that
sells items, or a map to walk between battles, as in the
[Farm](farm.md) example.
