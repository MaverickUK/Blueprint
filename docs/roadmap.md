# Roadmap

## Where things stand (27 November 2026)

**0.3.0 is committed and pushed**: the grenade launcher with its arc preview, the exploded view switched off, the HUD naming only the weapon in hand. Also in it, found while chasing the problem below:
- **Fixed: the aim label read outside the map.** When the aim line (or a grenade's arc) ended past the map's edge, it indexed `world[ty][tx]` out of bounds and passed a garbage string to `sprintf`. Now bounds-checked.
- **Fixed: quick key taps could be missed.** Keys were sampled once a tick; a press and release in between was lost (at a 386's 12 fps, a real risk for weapon keys). The keyboard handler now latches presses in `key_hit`, and `plat_input` takes them with interrupts off.
- `FIX(n)` multiplies instead of shifting, since shifting a negative number left is undefined C.
- **`BLUEPRT /TRACE`** writes a line to `TRACE.TXT` at each step of each frame (and each key the game sees), flushed, for hunting hangs.

**Open: `tools/smoke.sh` fails about one run in five.** What's known:
- The game doesn't hang: with `/TRACE` it keeps drawing frames until DOSBox-X is killed. It just stops receiving keys partway through the typed sequence (7, 8 or 9 of the 12 arrive, then none), so it never sees Esc.
- It happens with Esc alone too, rarely, and with the 0.1.0 build (1 run in 10, against about 3 in 10 now). So it isn't new, but may have got more likely.
- Not yet known: whether DOSBox-X's `autotype` stops typing, or keyboard interrupts stop reaching our INT 9 handler. Next steps:
  1. Count IRQ 1s in the handler (a counter, traced) as well as the keys, to see if interrupts stop or only the keys do.
  2. Try chaining to the BIOS's INT 9 handler after ours (or acknowledging the keyboard controller through port 61h, as on an XT), in case DOSBox-X waits for something we don't do.
  3. Check `plat_input`'s INT 33h mouse call each tick: a PS/2 mouse shares the keyboard controller.
  4. Compare with a trivial DOS program reading the keyboard under the same `autotype`.
- Until it's fixed, rerun the smoke test when it fails; a pass still means the loop works.
- Helpful scratch code (not committed): a host fuzzer that plays randomly for thousands of ticks under gcc's undefined-behaviour checker, `-fsanitize=undefined -fno-sanitize=alignment -fsanitize-undefined-trap-on-error`, run under `gdb` for a backtrace. 300,000 ticks ran clean after the fixes above. Worth making a `tools/fuzz.sh`.

**0.4.0 adds** the title block, a sense of weight and the jetpack, from [5](#5-gameplay-ideas). **0.5.0** gives collapse spans: a structure only reaches so far from its support (see design.md, "Structural collapse"). **0.6.0** makes them gameplay: a damaged span at its limit shows a yellow dimension, and gives way under anyone standing on it. **0.7.0** adds glass in panes, a background layer, furniture, and level 2, an office block. **0.8.0** adds clouds, birds, room labels and level markers.

**Open: `make dosshots` doesn't match `make shots` in scenes where anything moves.** Two causes were found. The first is fixed in 0.7.0: `gfx_tile` copied a tile's rows as `unsigned long`s, 64 bits on the host, so the host smeared every tile 8 pixels into the next (the "ladders" on bedrock in old host shots); now the still scenes match. The second is the order C evaluates a call's arguments in, which C leaves open: Watcom goes right to left, clang left to right. So `particle_spawn(..., rnd_pm(320), -rnd(400), 120 + rnd(100), ...)` hands the same random numbers to different arguments in the two builds, and from the first particle on, the games drift apart (fire particles light things, so it reaches the game itself). There are about 45 such calls. The fix: never call `rnd()` twice in one expression; give `particle.c` helpers that take ranges and draw the random numbers themselves, in a fixed order (`particle_burst(type, x, y, spread, vx, vy, vspread, life, lspread, colour)`), and use them everywhere.

**Seen once: `make bench` stuck for 49 minutes** at 386 speed with nothing written, and its 300-second watchdog (`dosbox_run` in tools/dosbox.sh) didn't stop it. Run again, the same build finished normally, so it's DOSBox-X or the watchdog, not the game. If it happens again, check whether the watchdog's `sleep` loop runs at all.

**Asked for next, after the above:** nothing specific yet; the roadmap below has the candidates.

What's next, roughly in order. How things work now is in [design.md](design.md).

1. [Cheap speed-ups](#1-cheap-speed-ups): faster everywhere, no change of architecture.
2. [Redrawing only what changed](#2-redrawing-only-what-changed): the Commander Keen approach, so a 386 runs smoothly.
3. [The visual style](#3-the-visual-style): chosen (Annotated Blueprint, in 0.2.0), with what's still to come.
4. [Later](#4-later): fix the exploded view; spawns plotted in, by difficulty; a tutorial with notes as objectives.
5. [Gameplay ideas](#5-gameplay-ideas): objectives per level, bosses, levels at other scales, drawing platforms, hidden lines, layers and water, enemy revisions, a rope, jetpack fuel (the title block, weight and jetpack are in 0.4.0).

Measure everything with `make bench` before and after. Today (0.2.0, the blueprint look), in DOSBox-X: a 386DX-33 draws 12–14 frames a second, a 486DX-33 25–29, and a 486DX2-66 49–58. The game logic is 1–10% of that; the rest is drawing pixels (about 46%) and getting them to the EGA (about 48%).

## 1. Cheap speed-ups

Done in 0.1.2, taking a 386 from 11–12 frames a second to 14–17:
- **The planar conversion** works on pairs of pixels (4 lookups per 8 pixels, not 8), in assembly ([planes.asm](../src/planes.asm)).
- **Small rectangles and 2-pixel-thick lines** write their pixels directly instead of calling `memset` per row, which is how bodies and particles are drawn.
- **Tiles** copy as two 32-bit words a row, and **text** finds its glyphs in a table instead of by searching.

Tried and dropped: not clearing the frame, drawing empty tiles instead. It was slower, because one 64 KB clear beats hundreds of small copies.

Still to do:
- **Four-colour styles draw in half the planes.** If the style uses four colours (see [3](#3-a-visual-style)), draw with indices 0–3 and set the attribute controller's palette registers so those show the colours wanted. Planes 2 and 3 are then always zero: convert and copy only planes 0 and 1, half the work to the screen.

## 2. Redrawing only what changed

### The idea

Today every frame draws all 64,000 pixels and copies all 32,000 bytes to the EGA. But most of the screen is level tiles, which only move because the camera does, and only change when something breaks.

Commander Keen ran on an 8088 by:
- **letting the EGA scroll:** the tiles stay in video memory, and the CRT controller is told to start showing them from a different address, plus a pixel offset;
- **redrawing only the tiles under anything that changed:** the "adaptive tile refresh".

A frame then costs in proportion to what's moving, not to the size of the screen.

**The catch for Blueprint:** a big explosion can cover most of the screen in particles, and then nearly every tile is dirty. Quiet moments get much faster, but the busiest moments still cost about what they do now. Keep that in mind when choosing particle counts.

### Memory layout

- **A 256 KB EGA is needed:** 64 KB in each of the four planes. `plat_init` already asks the BIOS how much there is (INT 10h AH=12h BL=10h returns 0–3 in BL for 64–256 KB). Refuse, or fall back to the full redraw, with less.
- **Two pages, A and B,** each in its own 32 KB half of each plane: one is shown while the other is drawn. (Today there are three, 8 KB apart; see design.md. With hardware scrolling each page needs room to crawl, so two is simpler; or three in thirds, if the retrace timing calls for it.)
- **A page is a window bigger than the screen:** W = 44 bytes (352 pixels) wide and 26 tile rows (208 lines) tall, 9,152 bytes a plane. It needs 41 columns of tiles, so that one can be partly scrolled into view, and 26 rows for the same reason. 44 leaves some slack.
- **The row width is the CRT controller's Offset register** (index 13h at 3D4h). Mode 0Dh sets it to 20 for its 40-byte rows: in this mode a row is 2 × Offset bytes, so W = 44 is Offset 22.
- **A page has an origin O:** the address of its top-left cell. Screen cell (i, j), the tile i across and j down from the camera's top-left tile, is at `O + j*8*W + i` in each plane: one byte a row, 8 rows.

### Scrolling

The camera is at tile (cx, cy) plus a pixel remainder (px, py), each 0–7.

- **Fine scroll** is in hardware:
  - *Vertically:* show the page from `O + py*W` (CRT controller registers 0Ch and 0Dh, as now).
  - *Horizontally:* the attribute controller's Horizontal Pel Panning register (13h) is px. To write it: read 3DAh to reset the attribute controller's flip-flop, write `13h | 20h` to 3C0h (20h keeps the screen on), then write px to 3C0h.
- **Whole-tile scroll** moves the origin:
  - *Right one tile:* O += 1, and the column that comes into view at the right (i = 40) is new: mark its cells dirty.
  - *Left:* O −= 1, and column 0 is new.
  - *Down:* O += 8W, and row 25 is new.
  - *Up:* O −= 8W, and row 0 is new.
  - Everything else is already in the right place.
- **Each page catches up on its own turn.** A page records the (cx, cy) it was last drawn at. When it's drawn again, it steps its origin once for each tile the camera moved since, marking each uncovered column or row. If the camera moved more than a screen (a restart, a respawn), mark everything.
- **Pages crawl.** As O drifts, the window eventually reaches the end of its 32 KB half. Then *relocate*: put O back at the start of the half and redraw. Either mark everything dirty (one frame at today's cost), or copy the window with the latches (below). A level 36 tiles tall crawls a long way before that happens.
- **Screen shake** can be pixels added to the start address and panning, for free. Keep it within the window's slack.

### Timing: when to write what

The CRT controller takes a new start address only at the start of a vertical retrace, but a new pel panning value takes effect straight away. So:

1. write the start address while the screen is being drawn (before the retrace);
2. wait for the retrace to begin (3DAh bit 3);
3. write the pel panning during it.

Get this wrong and the picture jumps by up to 8 pixels for a frame. Michael Abrash's *Graphics Programming Black Book* covers it in detail.

This means waiting for the retrace every frame again, so the frame rate rounds down to 60, 30, 20 … Hz, unlike now (see design.md, "getting it on the screen"). On a 386 aiming at 30, that's fine. Real EGA cards can raise IRQ 2 at each vertical retrace (CRT controller register 11h, bits 4 and 5), which would let an interrupt handler write the panning instead of waiting. Many VGA cards don't wire that up, so it can only be an option.

### Dirty cells

Track cells (8x8 squares of the screen, 42 × 27 to cover the window) in three bitmaps:

| | what it holds |
|---|---|
| `now` | cells something moving covers this frame |
| `was[page]` | cells something moving covered when this page was last drawn: they still show it, so they must be restored |
| `forced[page]` | cells that must be redrawn whatever: tiles that changed (broken, burning, gas), columns and rows uncovered by scrolling, the HUD |

Redraw `now | was[page] | forced[page]`; then `was[page] = now` and clear `forced[page]`. Two `was` bitmaps are needed because with two pages, what you overwrite was drawn two frames ago, not one.

**Shift `was[page]` when the page's origin moves.** Its cells are what that page's *memory* still shows. When the origin steps a tile right, that leftover picture moves a cell left on the screen, and so must its bits. Forget this and the old picture is never restored: the classic ghost trail. (Equivalently, keep `was` in page-memory coordinates rather than screen cells.)

- **Marking moving things.** Everything moving can say what it covers cheaply: a particle is its pixel (2x2, 4x4 for chunks); a body is its box plus the gun (about ±12 pixels); a gib is its centre ± (len/2 + thick); a flash its radius; a projectile its tracer's line. Mark in one pass before drawing anything.
- **Marking tiles.** `world.c` records each tile that changes (hit points, material, fire, gas) in a list. Each frame, map those to cells and set them in both pages' `forced`. Burning tiles and gas flicker, so they're forced every frame while they last.
- **The HUD.** On an EGA the split screen (line compare: CRT controller 18h, with bit 8 in register 07h) pans along with pel panning. A VGA has a bit to stop that; an EGA doesn't. So a split-screen HUD would wobble on an EGA. Instead, force the HUD's two rows of cells every frame: about 80 cells, cheap.

### Drawing only dirty cells

Keep `gfx_fb` and all the drawing code as they are, and only change what reaches the screen:

1. Mark (above).
2. For each dirty cell, draw its background tile into `gfx_fb`: the 8x8 tile bitmaps already exist (`tile_gfx`).
3. Draw everything moving, as now. Everything it touches is dirty, by step 1.
4. Convert and copy only the dirty cells, plane by plane. Set the map mask once per plane, then for each dirty cell, 8 bytes at a stride of W. Converting a cell is 8 lookups a row with the same table as now. Neighbouring dirty cells along a row can go out as 2 or 4 bytes at a time.

No background copy is kept in video memory at all: a dirty cell is redrawn from the tile bitmaps in RAM. The EGA's latches are only needed if relocating a page by copying:
- set write mode 1 (graphics controller register 05h, at 3CEh) with all four planes enabled;
- then each byte read loads the four latches, and each byte written stores them, so each byte moved moves 8 pixels in all four planes;
- put write mode 0 back afterwards. The mouse driver, and our own code, expect the BIOS defaults.

### Testing it

Smears and ghosts are the typical bugs, so:

- **Emulate the EGA's memory in the host build.** `plat_host.c` gets four 64 KB planes, the start address, the panning and the Offset, and dumps exactly the window the CRT controller would show. The dirty-cell logic lives in pure C (a new `screen.c`) shared by both builds. `make dosshots` must still match `make shots` byte for byte, and a frame from the dirty path must match one drawn in full.
- **A full-redraw switch** (`/FULL`) to compare against, and to fall back to on a 64 KB card.
- **A debug key** that tints redrawn cells, to see what each frame costs.
- **More benchmark scenes:** standing still, running and scrolling, a big explosion.
- **Real hardware or 86Box** before trusting the timing: DOSBox-X is forgiving about when registers are written.

### Steps

Each step leaves the game working and the screenshots matching:

1. `screen.c`: dirty-cell bookkeeping and marking, still presenting the full frame. Check the marked cells cover everything that changed (the debug tint).
2. Present only dirty cells, with the camera's pixel position fixed to whole tiles.
3. Hardware scrolling: Offset, origin, start address, pel panning, retrace timing, each page catching up.
4. Crawling and relocation, the HUD, shake.
5. Measure, then tune: particle counts, chunk sizes, bigger runs.

## 3. The visual style

**Chosen: Annotated Blueprint,** with the Exploded View when an enemy dies, and structural collapse. Done in 0.2.0; see design.md, "The look". The blueprint costs about 15% of the frame rate on a 386 (the paper's grid, outlines and annotations), so the four-colour trick in [1](#1-cheap-speed-ups) doesn't apply: it uses eight colours.

How it was chosen: six concepts, drawn live in the EGA's 16 colours from one scripted moment, with notes on how each would work on the EGA: [Chaos Style Concepts](https://claude.ai/artifact/MAnPCyWSa4hHRaXCb5yswU) (CGA Riot, Terminal, Blueprint, Ember Silhouette, Red Ink, Neon Vector).

**Blueprint is the front-runner.** Five studies take it further, each turning a technical-drawing convention into a look and a mechanic: [Chaos Blueprint Studies](https://claude.ai/artifact/3ZCcsNG65uvBLB8aine5vJ).
- *Annotated:* aim lines, and tags with hit points on enemies and walls.
- *Exploded View:* severed parts get numbered balloons, and a parts list works as the kill feed.
- *Redline:* damage in red with revision clouds, the revision count as a score, and the title block as the HUD.
- *Whiteprint:* blue on white, with standard section hatches.
- *Free-Body Diagram:* force and velocity vectors, as a "survey" key that slows time.

The studies also suggest structural collapse (unsupported tiles fall) and objectives written as a drawing's numbered notes.

- **Make a style a table, like PetiteGUI's Theme.** Colours per material, tile patterns, colours per particle type and part of a body, plus a few drawing hooks (outlines, glyphs). Physics never looks at it, so styles can be swapped, even at run time.
- **On an EGA in 320x200, only the 16 standard colours can be shown.** The monitor runs in its CGA-compatible mode for 200-line modes. The palette registers can still choose which of the 16 each index shows. A four-colour style can therefore use indices 0–3 and draw in half the planes (see [1](#1-cheap-speed-ups)).
- **Set the palette registers directly** at the attribute controller: 3C0h, indices 0–15. INT 10h AX=1002h would need a table in real-mode memory, which from protected mode means a DPMI call.
- **Terminal could run in the EGA's real 40x25 text mode.** A frame would be 2,000 bytes, so even a 386 would be fast. But everything would move in 8-pixel steps, and the physics would have to be drawn at cell resolution. The EGA can load its own font (INT 10h AX=1110h).

## 4. Later

- **Fix the exploded view.** It's in the game but switched off (`exploded_view` in annotate.c), because in play it was more distracting than fun: balloons and leader lines over the action, and a parts list in the corner, just when you're looking for the next enemy. Ideas to try: only for the kill that ended a fight (no enemy in sight); smaller, without the parts list; drawn only while time is slowed (with Free-Body Diagram's survey key); or kept for a slow-motion replay of the last kill.
- **Plotted in, by difficulty.** New enemies (and pickups, when there are any) are drawn in stroke by stroke, like a pen plotter, before they become real. That warns you a spawn is coming, and spreads the cost of drawing it over several frames. Tie it to a difficulty setting: slow plotting on easy, quick on hard, perhaps none at all on the hardest. Needs: spawning during play (today enemies only come from the level file), and a difficulty setting.
- **A tutorial map with notes as objectives.** A real drawing has numbered notes; a level's objectives can be those notes ("NOTE 2: GATE IS STEEL, ROCKETS ONLY"), shown in a title block and struck through in red when done. Needs: objectives in the level file (a new kind of line), checks for each kind (reach a place, break a tile, kill everyone), and the title block.
- **Other Blueprint studies, kept in mind:** Redline's revision clouds and count (destruction as a score), Free-Body Diagram as a key that slows time and shows forces, Whiteprint as a second sheet colour for some levels.

## 5. Gameplay ideas

Ideas from 27 November 2026, not yet in order. Most take a convention of technical drawing and make it a mechanic, as the studies did.

### The sheet: each level a drawing

- **A title block when a level starts.** *Done in 0.4.0, without the notes or a revision count yet.* Real drawings have one in the bottom-right corner: drawing title, drawing number, sheet ("SHEET 2 OF 6"), scale, revision, drawn by, checked by, date. Show the level's title block as the level starts, then shrink it away or fade it to a corner. It's also where the tutorial's numbered notes ([4](#4-later)) and Redline's revision count would live. Needs: a header in the level file (title, number, scale…) above the tile map, and a few drawing calls; it's all text and lines.
- **A scale, shown and played with.** *The scale and its bar are in 0.4.0's title block; levels at other scales are still to come.* A scale bar ("SCALE 1:2", with a ruled bar) tells you how big the world is. Levels can change it: the player inside a gearbox at 10:1, small among the gear teeth, or a giant at 1:500, smashing through a city. The tiles stay 8 pixels, so the physics doesn't change; what changes is what the tiles *are*. A city's materials are buildings and cars (and break by the block), a gearbox's are teeth and shafts. Each scale wants its own materials (or reskins in the style table) and maybe its own gravity and damage numbers, all from tables. Moving gears would need moving tiles, which we don't have yet.

### Objectives

- **Each level its own objectives.** Written as the drawing's numbered notes (see the tutorial idea in [4](#4-later)), listed in the title block, and struck through in red as they're done; the level is finished when all are. Kinds to start with:
  - *Clear the sheet:* destroy every enemy (or every enemy of a revision, or in a room).
  - *Retrieve:* get an item from a room and bring it out: a briefcase, a set of drawings, a hard drive. A pickup, drawn as a small part with a leader line and its name, carried on your back (it could slow you, or stop the jetpack).
  - *Reach:* get to a place, such as the roof or out of the building.
  - *Demolish:* bring a structure down (a marked tower, a bridge), which the span rule makes a puzzle: find its load path and cut it.
  - *Preserve:* the reverse: get through without bringing down a marked structure, or breaking a marked pane of glass.
  - *Against the clock:* any of these within a time, the clock drawn in the title block.
  Needs: `@NOTE` lines in the level file, each a kind and its target (a place in the map, or a letter in the background layer for an item), a check for each kind each tick, pickups (a new pool, like props but carried), and an end-of-level screen. Pickups would also serve health and, later, shield repairs and jetpack fuel.

### Enemies

- **Bosses.** A boss is a machine drawn as an assembly, with its parts numbered and listed in a parts list in the corner, as the exploded view does for a body. Each part has its own hit points and a tag; some are armoured (only rockets hurt them), some are weak points that show only at moments (a vent that opens before it fires). Destroying a part takes it off: it flies away as a gib with its number, and the boss loses what it did (a gun arm, a leg, its shield generator). It's beaten when its core goes, or all its parts. Ideas:
  - *A walker* on two or four legs, too big for doors, which breaks through walls; shoot its legs off and it falls, and its weight brings down the floor it lands on.
  - *A crane or demolition machine* on the roof of a building, swinging a wrecking ball through the level's structure: the span rule does the rest. Cut its counterweight and it topples.
  - *A prototype:* "REV X", a grunt revision with everything, on the top floor of the office block.
  Needs: multi-part bodies (a body with a table of parts, each with its own box, hit points and drawing), bigger boxes than a tile for collision, and AI with phases. The exploded view's balloons and parts list (switched off for ordinary deaths) fit a boss well.

- **Revisions: REV A, REV B, REV C.** An enemy's tag reads "GRUNT REV A 30". Later revisions are better built: more hit points, faster or more accurate fire, better parts. A level can mix revisions as a difficulty curve, and the tag tells you what you're facing before you fight it. Needs: a revision on each enemy in the level file, and per-revision numbers in `kinds[]` (or a multiplier table).

### Moving

- **A jetpack.** *Done in 0.4.0, without fuel.* Double-tap jump (the second press within a few ticks, in the air) lights it; holding jump keeps thrusting. Thrust is an upward push each tick, capped by `MAX_SPEED`. Its exhaust can be fire particles, so it can light gas: useful and dangerous. A fuel gauge can come later; give the jetpack its numbers in a table from the start, so fuel is a line in it. Key presses are already latched (`key_hit`), so a quick double-tap isn't lost on a slow 386.
- **A sense of weight.** *Done in 0.4.0: the squat, the stretch, the skid and the lean; the gun arm doesn't lag yet.* Small touches, never enough to make control feel sluggish:
  - a squat of a tick or two on landing, deeper after a long fall, and a stretch on take-off;
  - when turning round at speed, a short skid (a few ticks of slowing down, with dust) before running the other way;
  - the gun arm lagging a little behind the aim, and the body leaning into a run.
  Keep these mostly in how the player is drawn, from the player's state, so the physics stays easy to tune. A skid does change movement: give it its own numbers (acceleration, deceleration) in `kinds[]`, and keep it to a few ticks.
- **Glass in panes, backgrounds and furniture** are in 0.7.0, with level 2 to try them. Still to come: lights that go out when shot (and rooms that darken), furniture that falls with its floor rather than just falling apart, and a few more pieces (sofas, monitors on their own, a water cooler that leaks).
- **A shield.** Hold the right mouse button to bring out a shield that blocks enemy fire from the way you're facing (or aiming). It has a strength meter that drops with each hit it takes, by the hit's damage. Two ways to bring it back, to try:
  - *It recharges,* like Halo's: after a couple of seconds without a hit, it fills again over a few seconds. Simple, and it keeps fights moving.
  - *It needs repairing* with pickups. That makes it a resource to manage, but needs pickups, which don't exist yet (see "Plotted in" in [4](#4-later)).
  Questions to settle: can you fire while it's up (probably not, or only the pistol), does it slow you, and does it stop blasts and fire or only bullets. Recoil makes it interesting: a shotgun blast on the shield could push you back. Drawn as a line-drawn plate in front of the body with its strength as a dimension (`SHIELD 60%`), cracking like a tile as it weakens. Its numbers belong in a table like `kinds[]`. Needs: the right button read from INT 33h (it's already in the button bits `plat_input` gets), a `shield` field in `Input`, and a hit test for the shield before the body in `body_hit`.
- **Fall damage,** for you and enemies alike. A body landing faster than a safe speed is hurt by how much faster: say a fall of up to 5 tiles is free, and anything more costs, up to a lethal drop from the top of the office block. `move()` in body.c already knows the speed it landed at (the landing squat uses it), so it's a line or two plus numbers in `kinds[]` (a safe speed and damage per px/tick over it; a brute could be tougher). It makes the structure a weapon: shoot out a skylight or a glass roof, or the floor under someone, and they fall to their death, or to a floor below and a fight with whoever's there. Ideas to go with it: a hard landing can take a leg off (as a blast does); landing on another body hurts both, so an enemy can be dropped onto another; falling glass shards cut; the jetpack, lit just before landing, breaks a fall (so it's worth fuel later). The annotations could show it: the drop under you as a dimension, in red when it's more than a safe fall.
- **A rope.** A weapon that fires a hook; where it hits a solid tile, the rope pins there and the player swings. Each tick the player is pulled back to the rope's length if they move past it: a distance constraint, needing an integer square root but no floating point. Let go to fly off with the swing's speed. Later: hook an enemy and pull them in, or hook a loose tile and pull it down; shoot the rope to cut it.

### Drawing on the drawing

- **Draw your own platforms.** Drag with the mouse from one point to another and a line is drawn there, tile by tile: a bridge over a gap, a ledge to climb, a lid to trap enemies under. Limited by ink (a meter, or a few lines per level) so it's a puzzle, not a way round every level. A drawn line is its own material in `materials[]`: weak, so it can be shot away, and perhaps exempt from structural collapse, or not (a bridge needs support at both ends). It can't be drawn through a body.
- **Hidden lines.** On a real drawing, hidden edges are drawn dashed. Dashed platforms and walls aren't solid until something makes them drawn: a switch, shooting a marker, finishing a note, a kill. Then they're inked in (plotted stroke by stroke, like spawns in [4](#4-later)). Needs: a "hidden" flag on tiles, a way to say in the level file what reveals them, and a rule for a tile appearing where a body stands (push it out).
- **Layers.** CAD drawings keep plumbing, electrics and structure on separate layers. A key shows a layer over the level, and on it you can work what it carries: valves, switches, fuses. Turn lights off to sneak past, power a door or a lift, flood a room. A level's layers are extra tile maps in its file.
- **Water.** It flows down and sideways and fills spaces, like gas in reverse, as a quantity per tile rather than particles, so it's cheap enough for a 386. It puts out fire (a sprinkler on the plumbing layer, turned on to save you from a fire you started), and could drown or carry things later. It needs a new colour; light cyan is the obvious one, if it can be told apart from the drawing's own lines.

