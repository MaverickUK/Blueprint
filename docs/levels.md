# Making levels

[← Back to the README](../README.md)

A level is a text file, `LEVEL1.TXT` to `LEVEL99.TXT`; the register lists every one it finds. [The level maps](maps.md) show every level, whole. `BLUEPRT /LEVEL=MINE.TXT` plays any other. (`SCENES.TXT` is the first level as it was, kept for the scripted scenes and the benchmark; it isn't on the register.)

## The map

One character a tile (8×8 pixels), up to 160 tiles wide and 64 tall. The edges are always bedrock.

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
| `*` | powder: burns, and goes off a moment after it's broken or burnt, setting off the powder beside it (lay it in the ground as a fuse) |
| `F` | frame: holds things up, but you walk and shoot straight through it |
| `I` | timber prop: a frame of wood, which fire takes as well as a blast |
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
| `@RULER 12 M` | the scale bar: pixels to one unit, then the unit (the player is 22 px, about 1.8 m); or pixels, how many units, the unit: `@RULER 12 5 CM` is 12 pixels to 5 cm |
| `@LABEL x y TEXT` | a room's name, centred on tile (x, y) |
| `@NOTE x y ax ay TEXT` | a note: its lines (`\|` between them) from the top left of tile (x, y), the first in white, and a leader to tile (ax, ay), or none if ax is 0. Keep them off the walls: tiles draw over them |
| `@WEAPONS FIXED` | each weapon spot holds the weapon its digit names: 2 shotgun, 3 machine gun, 4 rockets, 5 flamer, 6 grenades |
| `@DATUM x y NAME` | a floor's level marker, with its height |
| `@REACH x y NAME` | where the Reach mission sends you |
| `@ITEM x y NAME` | what the Retrieve mission sends you for |
| `@CLOCK seconds` | the time allowed against the clock, and for Demolition (240 if there's none) |
| `@QUOTA percent` | for the Demolition mission: how much of what can be broken has to be |
| `@GRAVITY percent` | gravity, as a percentage of everywhere else's (the space station's is 25) |
| `@VACUUM` | outside the back walls is vacuum: a hole from inside to out is a breach, and the air rushes out through it |
| `@PRESS x y drop` | a press: its housing on tiles x to x+2 of row y, its ram coming down *drop* tiles, crushing |
| `@LEAK x y` | a broken pipe at tile (x, y), letting out gas all the time |
| `@FURNACE x y` | a furnace's mouth, 2 by 2 tiles from (x, y), always on fire |

Lines starting `;` are comments. [levels/LEVEL1.TXT](../levels/LEVEL1.TXT) has the whole key at its top.

## The background layer

After a line `@BACK` comes a second grid the same size. `:` is inside a building (the back wall), `~` is water, and letters are drawings: trees, lights, pictures and clouds, and furniture that's cover you can shoot. The full list is in [design.md](design.md#the-world). On a `@VACUUM` level, `:` is also where the air is.

## Scales

The tiles and the player are the same size at any scale, so the scale says what you are, and the ruler says what the drawing measures in. Levels 9 to 18 use them:

| scale | ruler | you are | levels |
|---|---|---|---|
| 1:5 | `12 5 CM` | 9 cm | inside the 486 |
| 1:10 | `12 100 MM` | 18 cm | the loft railway |
| 1:25 | `12 25 CM` | 45 cm | the greenhouse |
| 1:100 | `12 M` | 1.8 m | the first eight; the mine, the space station, the bridge, the fireworks works |
| 1:200 | `12 2 M` | 3.6 m | the tower going up |
| 1:500 | `12 5 M` | 9 m | the container port |
| 1:1000 | `12 10 M` | 18 m | the city |

## Checking a level

`tools/check_levels.py levels/*.TXT` finds spawns and furniture with nothing under them. `tools/levelgen/reach.py levels/LEVEL9.TXT` says what you can't get to on foot from the start. `tools/maps.sh 9` draws level 9 whole, into `docs/img/maps/`, to look at. `tools/levelgen/` has the scripts that made levels 1 to 5 and 7 to 18; `scales.py` is what 9 to 18 share. A tour (`tools/tours/`, format in `src/tour.h`) plays a level from end to end; `BLUEPRT /LEVEL=LEVEL1.TXT /MISSION=3 /TOUR=...` plays it as a mission, which is how the first level is checked to be finishable on what it hands out.
