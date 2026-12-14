# Making levels

[← Back to the README](../README.md)

A level is a text file, `LEVEL1.TXT` to `LEVEL99.TXT`, in a map pack: a folder in `LEVELS` (`levels/` here), such as `LEVELS\PACK1`. The register lists each pack under its name, and in it every level it finds, in order. `BLUEPRT /LEVEL=MINE.TXT` plays any other file. (`LEVELS\SCENES.TXT` is the first level as it was, kept for the scripted scenes and the benchmark; it isn't on the register.)

## Map packs

A pack's folder has an 8.3 name, and a `SET.TXT` with its name on the register and its place there:

```
@SET MAP PACK 1
@ORDER 2
```

Packs are listed by `@ORDER`, lowest first (a folder without a `SET.TXT` is listed by its own name, after the rest). Each pack numbers its own levels from 1, so a new pack is a new folder, with its own `LEVEL1.TXT`. Finishing a level opens the next in its pack. There are two:

| Folder | On the register | |
|---|---|---|
| `TRAIN` | TRAINING | 1 the test range; 2 the optics lab (the laser); 3 the blasting range (TNT); 4 the waterworks; 5 the acid works; 6 the control room |
| `PACK1` | MAP PACK 1 | 1 the office block; 2 the jumbo jet; 3 the yacht; 4 the oil rig; 5 the walker; 6 the factory; 7 the fortress |
| `PACK2` | MAP PACK 2 | the levels at other scales, coming over from 0.21.0 one at a time, reworked: 1 inside the 486 (1:5); 2 the loft railway (1:10); 3 the greenhouse (1:25); 4 the coal mine (1:100); 5 the space station (1:100) |

## The map

One character a tile (8×8 pixels), up to 160 tiles wide and 64 tall. The edges are always bedrock, unless the level says `@EDGES OPEN`.

| | |
|---|---|
| `.` | air |
| `#` | bedrock: indestructible, holds everything up |
| `R` | concrete: indestructible too, and spans as far as anything can (the fortress) |
| `S` | steel: only rockets dent it |
| `s` `B` | stone, brick |
| `W` | wood: burns |
| `A` | aluminium: an airliner's skin, a yacht's upper decks |
| `G` `\|` `H` | glass: double, a thin pane, thick |
| `D` | door: shoot it until it bursts (touching door tiles share the damage) |
| `C` | gas canister: shoot it to let the gas out, then light it |
| `F` | frame: holds things up, but you walk and shoot straight through it |
| `I` | timber prop: a frame of wood, so fire takes it too (the coal mine) |
| `<` `>` | a conveyor belt, carrying whoever stands on it that way |
| `P` | where the player starts |
| `g` `b` `t` | a grunt (pistol), a brute (shotgun), a trooper (machine gun, shield, grenades) |
| `T` | the walker, a boss (one a level at most) |
| `2` to `6` | a spot for a weapon pickup; which weapon is chosen each game (but see `@WEAPONS FIXED`) |
| `+` `=` `j` | health, shield, jetpack fuel |

**Doorways need frames.** A wall stands on its door, so if the door is all that's under it, shooting the door brings the wall down. Put a frame (`F`) beside the doorway, standing on the ground, to carry the wall above it.

**Or build it to stand as built.** Whatever is joined to nothing on the ground when the level loads is fixed where it is, and never falls (an *anchor*). The fortress uses that: each gate is a tile shorter than its passage, so the wall over it doesn't touch it, and the keep stops a tile short of the level's edge, so it touches nothing; shoot out its door, its hatch or anything else, and it stands. In a side view, a wall over a passage at ground level can stand on nothing else: steps up to it, or a pier, would stand in the way.

**Everything needs support.** A tile is held up by bedrock or by tiles under it, and each material only reaches so far sideways from its support (its *span*). Shoot out what holds something up, and it creaks, then falls. A level stands as it's built; the [design notes](design.md#the-world) explain the rules.

## The header

Lines starting `@` go above the map:

| | |
|---|---|
| `@TITLE`, `@NUMBER`, `@SHEET`, `@SCALE`, `@REV`, `@DATE` | the title block shown as the level starts |
| `@RULER 12 M` | the scale bar: pixels to one unit, then the unit (the player is 22 px, about 1.8 m); `@RULER 12 5 CM`, pixels to so many units |
| `@LABEL x y TEXT` | a room's name, centred on tile (x, y) |
| `@NOTE x y ax ay TEXT` | a note: its lines (`\|` between them) from the top left of tile (x, y), the first in white, and a leader to tile (ax, ay), or none if ax is 0. Keep them off the walls: tiles draw over them |
| `@WEAPONS FIXED` | each weapon spot holds the weapon its digit names: 2 shotgun, 3 machine gun, 4 rockets, 5 flamer, 6 grenades |
| `@DATUM x y NAME` | a floor's level marker, with its height |
| `@REACH x y NAME` | where the Reach mission sends you |
| `@ITEM x y NAME` | what the Retrieve mission sends you for |
| `@CLOCK seconds` | the time allowed against the clock (240 if there's none) |
| `@PRESS x y drop` | a press: its housing on tiles x to x+2 of row y, its ram coming down *drop* tiles, crushing |
| `@LEAK x y` | a broken pipe at tile (x, y), letting out gas all the time |
| `@FURNACE x y` | a furnace's mouth, 2 by 2 tiles from (x, y), always on fire |
| `@GRAVITY percent` | gravity, as a percentage of the earth's (the space station's is 25) |
| `@EDGES OPEN` | the edges are open space, not bedrock: whatever goes off the sheet (within 2 tiles of its edge) is lost, a body dead, a piece or a shot gone (the space station) |
| `@VACUUM` | outside the back walls is vacuum: a hole from inside to out, or a gate opened, is a breach, and the air rushes out through it for 3 seconds |

Lines starting `;` are comments. [levels/TRAIN/LEVEL1.TXT](../levels/TRAIN/LEVEL1.TXT) has the whole key at its top.

## The background layer

After a line `@BACK` comes a second grid the same size. `:` is inside a building (the back wall), `~` is water, and letters are drawings: trees, lights, pictures and clouds, and furniture that's cover you can shoot. The full list is in [design.md](design.md#the-world). On a `@VACUUM` level, `:` is also where the air is: a room without it (an airlock) has none.

## The editor

The [level editor](https://maverickuk.github.io/Blueprint/) draws a level as the game does and lets you paint it. It runs in the browser, with nothing to install. Choose one of the game's levels from the list, open a file of your own (or drop it on the page), or start a new one.

- **The map and the background** are two layers: Tab switches between them. The palette has what each layer can hold, named as the game names it.
- **Drawing:** the left button draws and the right one erases. Draw with the pencil, a rectangle, a line or a flood fill. Type a character to pick it, or Alt+click on the map to pick up what's there. Ctrl+Z and Ctrl+Y undo and redo, and Ctrl+wheel zooms.
- **The title block** is a form: title, number, sheet, scale, revision, date, ruler, clock, weapons and gravity, and vacuum and open edges. Each field is its `@` line: filling one in writes the line, and emptying it takes the line out.
- **Labels, datums and notes** are placed on the map with the Labels tool. Click on nothing to add one, or drag one to move it, and give its kind and text beside the map. The arrow keys nudge it a tile, Delete or a right click takes it away, and Shift+click puts a note's leader where you click.
- **The rest of the header** (comments, and the other `@` lines) is edited as text. What the `@` lines place is drawn over the map as you type: the mission's places, controls and machines too.
- **The checks** list what the game would trip on: no player start, or more than one; too many spawns, labels or notes; a size outside 40×25 to 160×64; characters it doesn't know; `@` lines it doesn't know, or that point off the map.
- **Save** downloads the file and **Copy text** copies it. A level you open and save unchanged comes out the same, byte for byte. The browser keeps a copy of what you're editing until you open something else.

The page is in `editor/`. `python3 tools/editor.py --serve` builds it into `build/editor` and serves it on http://localhost:8000. The palette is read from the game's sources (`materials[]` in `src/world.c` and `prop_kinds[]` in `src/prop.c`), so it can't fall behind the game. A push to `main` publishes it with GitHub Pages (`.github/workflows/pages.yml`).

## Checking a level

`BLUEPRT /LEVEL=LEVELS\PACK2\LEVEL1.TXT /MAP=M.BIN`, then `tools/dump2png.py M.BIN M.PNG`, draws a level whole. `tools/check_levels.py levels/*/LEVEL*.TXT` finds spawns and furniture with nothing under them. `tools/levelgen/` has the scripts that made most of the levels (each says which file it writes). A tour (`tools/tours/PACK/LEVELn.TXT`, beside the level it plays, format in `src/tour.h`) plays a level from end to end; `BLUEPRT /LEVEL=LEVELS\TRAIN\LEVEL1.TXT /MISSION=3 /TOUR=...` plays it as a mission, which is how the first level is checked to be finishable on what it hands out.
