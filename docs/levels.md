# Making levels

[← Back to the README](../README.md)

A level is a text file, `LEVEL1.TXT` to `LEVEL9.TXT`; the register lists every one it finds. `BLUEPRT /LEVEL=MINE.TXT` plays any other.

## The map

One character a tile (8×8 pixels), up to 160 tiles wide and 64 tall. The edges are always bedrock.

| | |
|---|---|
| `.` | air |
| `#` | bedrock: indestructible, holds everything up |
| `S` | steel: only rockets dent it |
| `s` `B` | stone, brick |
| `W` | wood: burns |
| `A` | aluminium: an airliner's skin, a yacht's upper decks |
| `G` `\|` `H` | glass: double, a thin pane, thick |
| `D` | door: shoot it until it bursts (touching door tiles share the damage) |
| `C` | gas canister: shoot it to let the gas out, then light it |
| `F` | frame: holds things up, but you walk and shoot straight through it |
| `P` | where the player starts |
| `g` `b` | a grunt (pistol), a brute (shotgun) |
| `T` | the walker, a boss (one a level at most) |
| `2` to `6` | a spot for a weapon pickup; which weapon is chosen each game |
| `+` `=` | health, shield |

**Everything needs support.** A tile is held up by bedrock or by tiles under it, and each material only reaches so far sideways from its support (its *span*). Shoot out what holds something up, and it creaks, then falls. A level stands as it's built; the [design notes](design.md#the-world) explain the rules.

## The header

Lines starting `@` go above the map:

| | |
|---|---|
| `@TITLE`, `@NUMBER`, `@SHEET`, `@SCALE`, `@REV`, `@DATE` | the title block shown as the level starts |
| `@RULER 12 M` | the scale bar: pixels to one unit, then the unit (the player is 22 px, about 1.8 m) |
| `@LABEL x y TEXT` | a room's name, centred on tile (x, y) |
| `@DATUM x y NAME` | a floor's level marker, with its height |
| `@REACH x y NAME` | where the Reach mission sends you |
| `@ITEM x y NAME` | what the Retrieve mission sends you for |
| `@CLOCK seconds` | the time allowed against the clock (240 if there's none) |

Lines starting `;` are comments. [levels/LEVEL1.TXT](../levels/LEVEL1.TXT) has the whole key at its top.

## The background layer

After a line `@BACK` comes a second grid the same size. `:` is inside a building (the back wall), `~` is water, and letters are drawings: trees, lights, pictures and clouds, and furniture that's cover you can shoot. The full list is in [design.md](design.md#the-world).

## Checking a level

`tools/check_levels.py levels/*.TXT` finds spawns and furniture with nothing under them. `tools/levelgen/` has the scripts that made levels 2 to 5.
