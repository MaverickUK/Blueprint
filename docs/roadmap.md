# Roadmap

## Where things stand (2 December 2026)

**0.22.5 is the latest: much faster on a 386.** Frames are drawn in the EGA's own planes, with assembly for sending them and for the particles' commonest step, from the ideas in [pull request 1](https://github.com/MaverickUK/Blueprint/pull/1) by Vetz on VOGONS (design.md, "Drawing"). It needs an EGA with 256 KB, or any VGA. On the owner's real 386 every benchmark scene takes 26–39% less time a frame than 0.20, most quiet scenes draw 26–33 frames a second, and gas burning's worst frame went from 271 ms to 130 (design.md, "Speed"). The host and DOS builds now play the same game, byte for byte: shots and tours.

Before that: 0.20.1 fixed the Sound Blaster under SBEMU and VSBHDA; 0.20.0 brought troopers, the fortress and the first tuning for a 386; 0.19.0 the shield held where you aim, and crawling and relocating pages; 0.18.0 hardware scrolling; 0.17.0 jetpack fuel; 0.16.0 the sheet, the settings and level 7, the factory; 0.15.0 ducking and choking gas; 0.14.0 sound effects; 0.13.0 local damage and frames; 0.12.0 missions, pickups and the walker. The changelog has the details.

**Levels at other scales, coming over as map pack 2** (from `feature/scales`, 0.21.0): one level at a time, each reviewed and reworked with the newer mechanics (0.23.0-alpha.9: inside the 486; alpha.10: the loft railway, and belts on channels; alpha.11: the greenhouse; alpha.12: the coal mine, with timber props, and pillars so that it can't all come down; alpha.13: the tours of both; alpha.14: the space station, with gravity and vacuum). Still to come: the river bridge, the fireworks works (powder), the tower going up, the container port and the city (the Demolition mission).

**Speed is done for now.** [2](#2-redrawing-only-what-changed) is finished, and the last round (0.22.4) measured no faster on the real 386, so further gains would need something new: fewer particles drawn in the busiest moments, or less drawn each frame (see "Still worth trying" below). Measure with `make bench`, `tools/profile.sh n`, and on the owner's 386; DOSBox-X counts instructions, and the 386 rewards less memory traffic instead.

**Still worth trying for speed** (each measured with `tools/profile.sh` first):
- **Words drawn the same every frame** (labels, the aim line) are still put back, drawn and compared each frame. A cache by position was looked at and left: a label's words can't be left unput-back unless it's certain, as the frame begins, that it'll be drawn again the same, and getting that wrong leaves it showing through what's drawn over it. About 1 ms at 386 speed.

**Found: why `tools/smoke.sh` failed about one run in eight** (2 December 2026). Not the game: DOSBox-X's `autotype` types from a thread of its own, which calls into the emulated keyboard without a lock (its source says so, in a TODO above `class Typer`), and now and then the two collide and the keyboard stops sending for good. Traced with keyboard interrupts counted and the PIC and the 8042 read once a second, the game runs on with IRQ 1 unmasked, nothing in service or pending and the 8042's buffer empty; it just never hears another key, sometimes mid-key (a `d` pressed and never released). Failures came 9 in 72, with the sound on or off. `smoke.sh` now tries up to three times; a real fault in the game's keyboard fails every time. Two things learned on the way:
- The end of a `/TRACE` file can't be trusted when DOSBox-X is killed: it buffers what DOS writes to a mounted folder, and `kill -9` loses up to the last few kilobytes (traces cut at exact multiples of 4096 bytes). That's what made it look, before, as if the trace stopped. `fsync(fileno(trace))` after each line (INT 21h function 68h, commit) makes DOSBox-X write it through.
- `BLUEPRT /TRACE` writes a line to `TRACE.TXT` at each step of each frame (and each key the game sees), flushed, for hunting hangs.
- If it ever matters to be rid of the retries: the 8042's command D2h ("write output buffer"), which DOSBox-X supports, makes a byte arrive as if typed, through the emulation's own thread. A small real-mode TSR on INT 1Ch could type the sequence that way.
- Worth making a `tools/fuzz.sh`: a host build that plays randomly for thousands of ticks under gcc's undefined-behaviour checker (`-fsanitize=undefined -fno-sanitize=alignment -fsanitize-undefined-trap-on-error`), run under `gdb` for a backtrace. 300,000 ticks ran clean in 0.3.0.

**Seen once: `make bench` stuck for 49 minutes** at 386 speed with nothing written, and its 300-second watchdog (`dosbox_run` in tools/dosbox.sh) didn't stop it. Run again, the same build finished normally, so it's DOSBox-X or the watchdog, not the game. If it happens again, check whether the watchdog's `sleep` loop runs at all.

**Asked for next:** the laser and mirrors, with a test level (on `feature/laser`); TNT, with a test level where it's the only weapon (on `feature/tnt`); water, with one of its own (on `feature/water`); acid, with one of its own (on `feature/acid`); controls, with one of their own (on `feature/controls`) (see [Weapons](#weapons) and [Liquids](#liquids-acid-and-controls)). Also waiting: rebase `feature/scales` and release it.

What's next, roughly in order. How things work now is in [design.md](design.md).

1. [Cheap speed-ups](#1-cheap-speed-ups): done (0.1.2, 0.16.0).
2. [Redrawing only what changed](#2-redrawing-only-what-changed): the Commander Keen approach; done (0.18.0 to 0.22.5).
3. [The visual style](#3-the-visual-style): chosen (Annotated Blueprint, in 0.2.0), with what's still to come.
4. [Later](#4-later): fix the exploded view; spawns plotted in, by difficulty; a tutorial with notes as objectives.
5. [Gameplay ideas](#5-gameplay-ideas): objectives per level, bosses, enemy revisions, the shield, fall damage, a rope, levels at other scales, more for buildings, drawing platforms, hidden lines, layers; new weapons (a laser and mirrors, explosives from Worms and Liero); water, acid and controls.
6. [Sound](#6-sound): effects done (0.14.0); AdLib music still to come.
7. [A level editor](#7-a-level-editor): in the browser, hosted on GitHub Pages, for anyone to make levels.
8. [On Steam, and the Steam Deck](#8-on-steam-and-the-steam-deck): an ambition: Blueprint on Steam, played on a Steam Deck.
9. [Rated for the machine](#9-rated-for-the-machine): levels that say what they need, so some can ask more than a 386.

Measure everything with `make bench` before and after. For today's numbers see design.md, "Speed". In 0.16.0, in DOSBox-X, with the bench's mostly still cameras, a 386DX-33 draws 15–31 frames a second, a 486DX-33 31–62, and a 486DX2-66 62–91. The game logic is 3–24% of a frame; drawing is 46–74%, and getting it to the EGA 19–48%.

## 1. Cheap speed-ups

Done in 0.1.2, taking a 386 from 11–12 frames a second to 14–17:
- **The planar conversion** works on pairs of pixels (4 lookups per 8 pixels, not 8), in assembly (`planes.asm`, gone since 0.22.0: frames are now drawn in planes to begin with).
- **Small rectangles and 2-pixel-thick lines** write their pixels directly instead of calling `memset` per row, which is how bodies and particles are drawn.
- **Tiles** copy as two 32-bit words a row, and **text** finds its glyphs in a table instead of by searching.

Tried and dropped: not clearing the frame, drawing empty tiles instead. It was slower, because one 64 KB clear beats hundreds of small copies.

### Done in 0.16.0

- **The sheet** ([sheet.c](../src/sheet.c)): the paper, back walls, labels, still drawings and tiles drawn once for the whole level, and each frame begun as a copy of the camera's window of it. Changed tiles are marked and redrawn into it. This replaced "the paper, by the row" below, and most of the tiles' cost.
- **Only the changed strips to the EGA:** each page's last frame is kept (four frame buffers, taking turns), found different with `repe cmpsd`, and only the 80-pixel strips that differ are converted and copied. When the camera has moved, the frame is sent whole without comparing. `/FULL` always sends it whole.
- **The walker's pose, kept** until it moves or the ground changes, and a cheaper "is this pixel the walker?" (a box test first, no square roots).
- **The benchmark** times a scene from every level, and runs once per CPU (the `/NOVSYNC` pass made no difference).

Frames a second, before and after:

| | 386DX-33 | 486DX-33 | 486DX2-66 |
|---|---|---|---|
| level 1, the start | 14 → 30 | 28 → 60 | 56 → 85 |
| level 1, the door | 14 → 28 | 28 → 56 | 55 → 90 |
| level 1, gas burning | 10 → 15 | 21 → 31 | 42 → 62 |
| level 2, the office inside | 9 → 28 | 19 → 56 | 38 → 81 |
| level 3, the jumbo's cabin | 12 → 29 | 25 → 58 | 50 → 86 |
| level 5, the rig's deck | 13 → 28 | 26 → 55 | 52 → 79 |
| level 6, the walker | 9 → 20 | 19 → 40 | 38 → 79 |
| level 7, the factory | 12 → 31 | 23 → 62 | 47 → 91 |

In DOSBox, which flatters the comparison and undersells the saving on video memory (see design.md, Speed). Drawing is now the larger part of a frame again, half to three quarters. What's in it, from the host build: the annotations (the aim line, enemy tags, dimension lines: nearly half of what remains in level 1; the walker's parts list and aim line, more), the HUD, and the copy of the sheet. One cosmetic change: a creaking tile shakes over the sheet's copy of itself, so a sliver of its old outline can show beside it.

### Measured before, 29 November 2026

`make bench` in DOSBox-X, frames a second:

| | 386DX-33 | 486DX-33 | 486DX2-66 |
|---|---|---|---|
| level 1, the start | 14 | 28 | 57 |
| level 1, the door | 14 | 28 | 56 |
| level 1, gas burning | 10 | 21 | 42 |
| level 2, the office inside | 9 | 19 | 38 |

The game's logic is 2–4% of a frame (16% with gas burning). Drawing is 46–63%, and getting the frame to the EGA is 34–50%. The benchmark doesn't time levels 3 to 6 yet: add a scene from each, the walker's above all.

What the drawing is spent on, from the host build with each layer left out in turn (as a share of drawing alone):

| | tiles | paper and back wall | furniture and drawings | annotations | HUD and title | particles |
|---|---|---|---|---|---|---|
| level 1, the start | 35% | 14% | 0% | 28% | 14% | 0% |
| level 1, gas burning | 40% | 10% | 0% | 21% | 10% | 13% |
| level 2, the office | 39% | 18% | 24% | 6% | 9% | 0% |
| level 3, the jumbo | 39% | 23% | 10% | 10% | 14% | 0% |
| level 5, the rig | 26% | 23% | 15% | 16% | 14% | 0% |
| level 6, the walker | 12% | 6% | 0% | 58% | 6% | 5% |

### Done in 0.16.0, after the sheet

**Quick fixes, no change to what you see:**
- **No divides in text and dashed lines.** A divide is 43 clocks on a 386 or 486, and text took two for every pixel. DOSBox counts a divide as one instruction, so this won't show in `make bench`, only on real hardware.
- **The walker's pose** is kept whole (each part's centre too), so the aim line's tests read it; its parts list is kept as pixels until a part is hit; enemy tags are written only when health changes. The walker: 16 → 20 fps on a 386DX-33.
- **Dimension lines** were already kept (until the structure changes or the camera moves a tile); **the paper** is in the sheet.

**Settings** ([settings.c](../src/settings.c), in `BLUEPRT.CFG`, on a settings sheet off the register): detail (full, essential, off), screen (full, letterbox) and particles (all, half), with the sound. A 386 (found with the alignment-check flag) starts with essential, letterbox and half; anything faster, full. See design.md, Speed, for what each saves.

Dropped: **a background setting.** The sheet made the background all but free, so plain paper would save nothing.

### Still to do
- **Four-colour styles draw in half the planes.** If the style uses four colours (see [3](#3-a-visual-style)), draw with indices 0–3 and set the attribute controller's palette registers so those show the colours wanted. Planes 2 and 3 are then always zero: convert and copy only planes 0 and 1, half the work to the screen.

## 2. Redrawing only what changed

*Done: steps 1 to 3 in 0.18.0, step 4 in 0.19.0, and step 5, the tuning, in 0.20.0 and 0.22.0 to 0.22.5 (frames in the EGA's planes, marks in 32-pixel blocks, the HUD band, the sheet restored by assembly). Kept below as the record of how it was planned.*

### The idea

Every frame draws all 64,000 pixels (since 0.16.0 mostly by copying them from the sheet) and, when the camera moves, copies all 32,000 bytes to the EGA. But most of the screen is level tiles, which only move because the camera does, and only change when something breaks.

**What 0.16.0 has already:** the sheet is the background a dirty cell is redrawn from, and `sheet_mark` is the list of tiles that changed. The strip comparison in `plat_present` is a crude, automatic dirty-cell scheme: it finds what changed by comparing, rather than by marking, and it saves nothing once the camera moves. Hardware scrolling is what makes a moving camera cheap, so that's the step that matters now. Measure on real hardware or 86Box first: how much a still camera gains there says how much the rest of this is worth.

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

*Step 4 is done in 0.19.0: a page that wanders to the end of its third is moved back within video memory with the latches; a tile changing while the camera moves is owed to each frame where it was on that frame's screen; and shake stays on the level. Each tour now sends a frame whole only for each page's first, and `/CHECKSCREEN` reads every page back to prove it. Step 5, measured in DOSBox-X and on the owner's real 386 (design.md, "Speed"): 60–104 ms a frame outside gas burning, three frames sent whole per scene, pages moved correctly. What's left to tune is the notes, world, choosing the cells and the worst frames.*

*Steps 1 to 3 are released in 0.18.0. Step 3, hardware scrolling, is in 0.18.0-alpha.2 (design.md, "Hardware scrolling"): 42-byte lines, an origin per page that moves with the camera, pel panning, and only what's new or drawn on sent. Relocating is a whole frame from the middle of the page's third; shake is just the camera moving; the HUD is sent because it differs from the old frame shifted. Still to do from step 4: crawling without a whole frame, and recording the sheet's changes in the world rather than on the screen, so a tile breaking while the camera moves doesn't cost a whole frame.*

*Steps 1 and 2 are in 0.18.0-alpha.1, on the `perf/keen-scrolling` branch, with two changes from the plan below. Cells are marked by the drawing calls themselves (`gfx.c`), not by each thing that moves, so marking can't be forgotten; `/CHECKCELLS` checks it. And marking alone sent too much: the HUD, labels and dimension lines are drawn again in the same place every frame. So the marks only say which cells can differ, and those are compared with what the page shows; only the cells that differ are sent. In 86Box (386DX-33, IBM EGA) it's about even with 0.17.3 with still cameras (−7% to +11% a frame): it's the ground for step 3, where the gain is.*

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
- **A demo mode.** Left on the register for 30 seconds without a key, the game plays a recorded demo: a level being played, with DEMO over it in the corner, as arcade games and the old DOS games did. Any key or click goes back to the register. Several demos, played in turn.
  - *What a demo is:* not a video, but the inputs. The level, the mission, the seed of the random numbers, and then, tick by tick, the keys held and the mouse. The game is deterministic, so playing the same inputs from the same start plays the same game. The file is small: run-length coded, a few kilobytes a minute.
  - *Recording:* `BLUEPRT /RECORDDEMO=DEMO1.DEM` plays a level as usual and writes its inputs. The tours (`src/tour.h`) already drive the game from a script; a demo is the same, from a recording instead of a hand-written script.
  - *The seed:* seeded from the clock, every game differs. A demo saves the seed it was recorded with, and playing it seeds the generator with that, before the level loads, so the random weapon pickups come out the same too. The drawing's generator (`vrnd`) needn't match: it only changes what's drawn.
  - *What can break one:* any change to the game logic, a number in a table, or a level changes what happens, and a demo plays on into a different game: the player walks into a wall, or dies. So each demo records the version it was made with, and the register only plays demos made with this one. `make demos` plays each and checks it still ends where it did (the score, the player's position); after a change to the physics, record them again.
  - *The two builds:* since 0.22.0 the host and DOS builds play the same game (no expression draws two random numbers), so a demo recorded on either plays back on both, and `make demos` can run on the host.
  - *The overlay:* DEMO in the top right, blinking, in the title block's style, and the level's title block shown as it starts, as in play. The HUD, the annotations and the sound are all as in play.
- **A kill cam.** After an interesting kill, play it again in slow motion in a picture-in-picture box in a corner, while the game goes on.
  - *What counts as interesting:* a boss part shot off, several enemies in one blast, a fall to death, a collapse that crushes someone, a long shot.
  - *Recording:* keep the last couple of seconds of the world round the kill. The game is deterministic, so a replay could instead be re-simulated from a saved state and the inputs since. That costs a snapshot of the pools every second or so (bodies, gibs, particles, projectiles, the tiles that changed), not frames.
  - *Drawing:* the box is a second, smaller camera, drawn at half scale into a corner with a frame and a caption ("REPLAY: FRONT LEG, 1:4 SPEED"), like a detail view on a drawing.
  - *Cost on a 386:* this is the expensive part, a second view drawn each frame. Perhaps every other frame, or only once the fight is over.
- **Plotted in, by difficulty.** New enemies (and pickups, when there are any) are drawn in stroke by stroke, like a pen plotter, before they become real. That warns you a spawn is coming, and spreads the cost of drawing it over several frames. Tie it to a difficulty setting: slow plotting on easy, quick on hard, perhaps none at all on the hardest. Needs: spawning during play (today enemies only come from the level file), and a difficulty setting.
- **A tutorial map with notes as objectives.** A real drawing has numbered notes; a level's objectives can be those notes ("NOTE 2: GATE IS STEEL, ROCKETS ONLY"), shown in a title block and struck through in red when done. Needs: objectives in the level file (a new kind of line), checks for each kind (reach a place, break a tile, kill everyone), and the title block.
- **Other Blueprint studies, kept in mind:** Redline's revision clouds and count (destruction as a score), Free-Body Diagram as a key that slows time and shows forces, Whiteprint as a second sheet colour for some levels.

## 5. Gameplay ideas

Ideas from 27 November 2026, not yet in order. Most take a convention of technical drawing and make it a mechanic, as the studies did.

### The sheet: each level a drawing

- **A title block when a level starts.** *Done in 0.4.0, without the notes or a revision count yet.* Real drawings have one in the bottom-right corner: drawing title, drawing number, sheet ("SHEET 2 OF 6"), scale, revision, drawn by, checked by, date. Show the level's title block as the level starts, then shrink it away or fade it to a corner. It's also where the tutorial's numbered notes ([4](#4-later)) and Redline's revision count would live. Needs: a header in the level file (title, number, scale…) above the tile map, and a few drawing calls; it's all text and lines.
- **A scale, shown and played with.** *The scale and its bar are in 0.4.0's title block; levels at other scales are on the `feature/scales` branch (0.21.0), not yet merged.* A scale bar ("SCALE 1:2", with a ruled bar) tells you how big the world is. Levels can change it: the player inside a gearbox at 10:1, small among the gear teeth, or a giant at 1:500, smashing through a city. The tiles stay 8 pixels, so the physics doesn't change; what changes is what the tiles *are*. A city's materials are buildings and cars (and break by the block), a gearbox's are teeth and shafts. Each scale wants its own materials (or reskins in the style table) and maybe its own gravity and damage numbers, all from tables. Moving gears would need moving tiles, which we don't have yet.

### Objectives

- *In 0.12.0: missions chosen on the register (clear the sheet, against the clock, reach, retrieve), the notes, weapons (a random three a game, with limited shots), health and shield as pickups, and the approved sheet at the end; see design.md, "Missions and pickups". Still to come: demolish and preserve, several notes in one level, and the item slowing you.*
- **Each level its own objectives.** Written as the drawing's numbered notes (see the tutorial idea in [4](#4-later)), listed in the title block, and struck through in red as they're done; the level is finished when all are. Kinds to start with:
  - *Clear the sheet:* destroy every enemy (or every enemy of a revision, or in a room).
  - *Retrieve:* get an item from a room and bring it out: a briefcase, a set of drawings, a hard drive. A pickup, drawn as a small part with a leader line and its name, carried on your back (it could slow you, or stop the jetpack).
  - *Reach:* get to a place, such as the roof or out of the building.
  - *Demolish:* bring a structure down (a marked tower, a bridge), which the span rule makes a puzzle: find its load path and cut it.
  - *Preserve:* the reverse: get through without bringing down a marked structure, or breaking a marked pane of glass.
  - *Against the clock:* any of these within a time, the clock drawn in the title block.
  Needs: `@NOTE` lines in the level file, each a kind and its target (a place in the map, or a letter in the background layer for an item), a check for each kind each tick, pickups (a new pool, like props but carried), and an end-of-level screen. Pickups would also serve health and, later, shield repairs and jetpack fuel.

### Enemies

- **Bosses.** Designed on 28 November 2026, each drawn live in the game's style with its parts to shoot off: [Blueprint Bosses](https://claude.ai/artifact/5pEGCAToz27KRzepuJGoTa). *The walker is in 0.12.0, on its own level (6), to see what a boss fight feels like; design.md has how it works.*

  **What every boss shares:**
  - *Parts, not a health bar.* A boss is a machine drawn as an assembly. Each part has hit points, a material and a drawing, a numbered balloon, and a row in a parts list in the corner. The parts list is the boss's health.
  - *Losing a part changes the fight.* A destroyed part comes off as a gib with its number, and the boss loses what it did: a gun, a leg, its lift. It's beaten when its core goes.
  - *Armour and windows.* Some parts can only be hurt at moments: a vent that opens after a salvo, a shield lowered to fire, a fan below 70% power. A hit outside the window does nothing, and the drawing says why ("VENT SHUT").
  - *Weight and structure.* Bosses are heavy. When one falls, it breaks what it lands on and the span rule does the rest.

  **The six:**

  | Boss | Level | Parts (HP) | How it fights, and how it's beaten |
  |---|---|---|---|
  | **Walker TW-1** | 1, the test range | hull 400 (core), front leg 240, rear leg 240, chin gun 120, rocket pod 160, vent 60 | Reverse-jointed legs, too tall for doors; it walks out of the test hall through the wall. The chin gun fires bursts, and the pod fires three mortars in an arc. Then the vent opens for about 2 s to dump heat. The hull is armoured until the vent is shot out, and the vent can only be hit while open. Shooting off a leg makes it fall: its landing cracks the slab, and it fights on from the ground. |
  | **Grunt REV X** | 2, the boardroom | helmet 80, chest plate 150, shield 200, jetpack 100, rocket arm 120, grunt 60 (core) | A grunt with everything, hopping round on its jetpack. Its chest is open only while it lowers its shield to fire. Its plates come off one by one until it's an ordinary grunt. Its tag carries the revision triangle. |
  | **Engine 3** | 3, under the jumbo's wing | fan 300 (core), fuel line 60, thrust reverser 120, pylon bolts 250, run-up panel 80 | A hazard with a crew. At high power the intake pulls in dust, crates and you, and the exhaust blasts everything behind it; now and then the reverser sends the blast forward. The fan can only be hit below 70% power. Shooting the panel makes it idle for good. The pylon bolts drop the engine off the wing, and the fuel line sets the wing on fire. |
  | **Gunship H-6** | 4, off the yacht's stern | main rotor 250, tail rotor 100, door gun 80, rocket pod 120, fuel tank 60, cockpit 300 (core) | A door gunner sweeps the deck and the pod fires rockets in pairs. Its downwash throws spray, dust, gas and fire about. The cockpit is armoured, so it has to be brought down. Without its main rotor it drops straight down, and through the deck if it's over it. Without its tail rotor it spins until it hits something. Hit the fuel tank and it burns, then blows up 3 s later. Where it falls matters. |
  | **Derrick D-1** | 5, the drill floor | top drive 300, pipe arm 180, flare valve 80, blowout preventer 400, derrick leg 250, doghouse 150 (core) | The pipe arm throws drill pipe, which stays where it lands as cover. Killing the driller in the doghouse stops it all. Shooting the flare valve vents gas, and the next rocket lights it, taking the top drive with it. Blowing the well ends the fight, badly. Taking a leg off topples the derrick. |
  | **Crane DC-40** | a new sheet: a building site | cab 200 (core), hoist cable 40, counterweight bolts 150, jib tie 120 | You're inside a building being knocked down. The wrecking ball takes the facade down a storey at a time, then swings into the room. Cutting the cable mid-swing sends 2.5 t where the swing was taking it. Cutting the tie droops the jib onto the roof. Without its counterweight bolts the crane tips onto the building, with you in it. |

  **What the engine needs:**
  - A boss module: a table of parts, posed each tick by the boss's own code, with hit tests for projectiles and blasts.
  - Boxes bigger than a tile.
  - Phases and timers kept in a table.
  - Several bosses lean on systems the game already has: fire, gas, the span rule, and pushes like recoil.
  - New pieces:
    - push fields (the engine's suction and blast, the rotor's downwash);
    - a pendulum (the crane's ball, which the rope would also need);
    - thrown props that stay as platforms (the derrick's pipes);
    - structures that rotate as one body about a pivot. The span rule can only drop tiles straight down.

- **Troopers, and the fortress.** *Done in 0.20.0-alpha.7:* a trooper (`t`) has a machine gun, a shield and grenades: in the open it keeps the shield up towards you between bursts, behind cover it ducks as grunts do, and when you go to ground it lobs a grenade at where it last saw you. Level 8, the fortress, is built for them: concrete (`R`) nothing breaks, low walls and crenellations for cover on both sides, and only the gates, a wooden barracks, canisters, brick, windows, a hatch and a steel shutter to break. Still to try: troopers that advance from cover to cover, and that duck a grenade's blast behind their shield.
- **Revisions: REV A, REV B, REV C.** An enemy's tag reads "GRUNT REV A 30". Later revisions are better built: more hit points, faster or more accurate fire, better parts. A level can mix revisions as a difficulty curve, and the tag tells you what you're facing before you fight it. Needs: a revision on each enemy in the level file, and per-revision numbers in `kinds[]` (or a multiplier table).

### Moving

- **A jetpack.** *Done in 0.4.0; fuel, with pickups and a gauge, in 0.17.0.* Double-tap jump (the second press within a few ticks, in the air) lights it; holding jump keeps thrusting. Thrust is an upward push each tick, capped by `MAX_SPEED`. Its exhaust can be fire particles, so it can light gas: useful and dangerous. A fuel gauge can come later; give the jetpack its numbers in a table from the start, so fuel is a line in it. Key presses are already latched (`key_hit`), so a quick double-tap isn't lost on a slow 386.
- **A sense of weight.** *Done in 0.4.0: the squat, the stretch, the skid and the lean; the gun arm doesn't lag yet.* Small touches, never enough to make control feel sluggish:
  - a squat of a tick or two on landing, deeper after a long fall, and a stretch on take-off;
  - when turning round at speed, a short skid (a few ticks of slowing down, with dust) before running the other way;
  - the gun arm lagging a little behind the aim, and the body leaning into a run.
  Keep these mostly in how the player is drawn, from the player's state, so the physics stays easy to tune. A skid does change movement: give it its own numbers (acceleration, deceleration) in `kinds[]`, and keep it to a few ticks.
- **A shield.** *Done in 0.9.0: the plate, its strength bar, no firing behind it; it doesn't recharge yet, and there are no pickups to repair it.* Hold the right mouse button to bring out a shield that blocks enemy fire from the way you're facing (or aiming). It has a strength meter that drops with each hit it takes, by the hit's damage. Two ways to bring it back, to try:
  - *It recharges,* like Halo's: after a couple of seconds without a hit, it fills again over a few seconds. Simple, and it keeps fights moving.
  - *It needs repairing* with pickups. That makes it a resource to manage, but needs pickups, which don't exist yet (see "Plotted in" in [4](#4-later)).
  Questions to settle: can you fire while it's up (probably not, or only the pistol), does it slow you, and does it stop blasts and fire or only bullets. Recoil makes it interesting: a shotgun blast on the shield could push you back. Drawn as a line-drawn plate in front of the body with its strength as a dimension (`SHIELD 60%`), cracking like a tile as it weakens. Its numbers belong in a table like `kinds[]`. Needs: the right button read from INT 33h (it's already in the button bits `plat_input` gets), a `shield` field in `Input`, and a hit test for the shield before the body in `body_hit`.
- **A shield held where you aim** (Ceci's idea). *Done in 0.19.0, at any angle rather than eight, with the grenade jump; a block that lands on it pushes you down a quarter of its fall, but doesn't slide off a tilted plate yet. See design.md, "The shield".* It was a plate held upright in front of you, the way you face. Held the way you aim instead, it could go overhead: an umbrella against what falls. Debris from a collapse, a ceiling coming down, the walker's mortars and grenades lobbed onto you.
  - *Its angle:* the plate is held at right angles to the aim, 4 to 8 pixels from the body, snapped to eight directions (ahead, up and ahead, up, and so on behind), so it's drawn cleanly at 320×200. Turned, it covers what it faces: overhead, from above, and you can still be shot from the side.
  - *Hit test:* the plate is a short thick line, so `body_shield_at` asks whether a point is within 2 or 3 pixels of that line, rather than inside a box ahead of the body.
  - *What it stops:* bullets, flames and blasts from that side, as now. Also falling blocks: a block landing on the plate is stopped, takes its crushing damage off the shield's strength instead of you, and shatters there (or slides off, if it's tilted). And the walker's mortars and grenades, which go off against it, as rockets do now.
  - *Its weight:* holding a block up should push you down. A big one could make you squat, as a landing does, and a broken shield lets the rest through.
  - *Its cost:* still no firing while it's up, so holding it overhead under a collapse is a choice between shelter and fighting.
- **Fall damage,** for you and enemies alike. A body landing faster than a safe speed is hurt by how much faster: say a fall of up to 5 tiles is free, and anything more costs, up to a lethal drop from the top of the office block. `move()` in body.c already knows the speed it landed at (the landing squat uses it), so it's a line or two plus numbers in `kinds[]` (a safe speed and damage per px/tick over it; a brute could be tougher). It makes the structure a weapon: shoot out a skylight or a glass roof, or the floor under someone, and they fall to their death, or to a floor below and a fight with whoever's there. Ideas to go with it: a hard landing can take a leg off (as a blast does); landing on another body hurts both, so an enemy can be dropped onto another; falling glass shards cut; the jetpack, lit just before landing, breaks a fall (so it's worth fuel later). The annotations could show it: the drop under you as a dimension, in red when it's more than a safe fall.
- **A rope.** A weapon that fires a hook; where it hits a solid tile, the rope pins there and the player swings. Each tick the player is pulled back to the rope's length if they move past it: a distance constraint, needing an integer square root but no floating point. Let go to fly off with the swing's speed. Later: hook an enemy and pull them in, or hook a loose tile and pull it down; shoot the rope to cut it.

### Weapons

From a player's feedback (3 December 2026), and from Worms and Liero: weapons for a physics sandbox, each a row in `weapons[]` and a little code in weapon.c. Each new weapon gets a test level of its own to tune it in (see the laser's).

- **A laser, and mirrors.** *In progress on `feature/laser`; the test level is the optics lab (level 9): lessons, then a bank shot, a vault and a watchtower.* A beam that's there at once, from the muzzle to whatever stops it, while the trigger's held: high power, its charge running down every tick it's on, so it's short. It's traced, not moved (nothing travels, so `MAX_SPEED` doesn't come into it): a pixel at a time, a few hundred pixels, at most eight reflections.
  - *It cuts anything but bedrock,* by heat, over time: the tile it's on loses hit points tick by tick, armour or no, and goes when the beam has been on it for its material's `cut` ticks (a column in `materials[]`): wood a moment, steel a second, concrete longer. Wood catches fire on the way. Bodies, shields, furniture and the boss take its damage each tick.
  - *Glass lets it through,* and frames; it lights any gas it passes through.
  - *Mirrors turn it:* `/` and `\`, diagonal, turn it as a mirror at 45° would, and `M`, a flat mirror, sends it back off whichever face it meets. The laser never hurts them; a bullet or a blast breaks them. So a turret's beam can be turned back on it, or a mirror shot out of the way.
  - *Drawn* in yellow, a light red heat where it cuts; held, the aim line shows the path it will take, bounces and all.
  - Later: laser turrets for enemies, beams as tripwires (for alarms, doors), the angles written at each reflection as on an optics diagram.
- **Explosives,** each a small change to how a projectile behaves:

  | Weapon | What it does | What the engine needs |
  |---|---|---|
  | Cluster bomb | bursts into five or six bomblets, each a small blast | a projectile that makes projectiles; a cap, as the pool has |
  | Bouncing bomb | skips along in arcs, a small blast at each landing, a big one at the end | bounces counted (grenades bounce already) |
  | Sticky bomb | sticks to the first tile or body it meets, and goes off on a timer | stuck to a tile (falling with it, if it falls) or a body |
  | TNT | *Done, on `feature/tnt` (0.23.0-alpha.2): thrown, it sticks where it lands, its seconds counted down beside it and its reach drawn round it; charges set each other off. Its test level is the blasting range (level 10), with TNT the only weapon.* | a pool of charges of its own |

- **Others that suit the physics,** roughly in order:

  | Weapon | From | Here |
  |---|---|---|
  | Mine | Worms, Liero | set off by anyone near it, enemies too; one shaken loose by a collapse falls with it |
  | Petrol bomb, napalm | Worms | burning liquid spread along a floor: fire does the rest |
  | Gas grenade | Worms' skunk | a cloud of choking gas: the gas exists, this is a projectile |
  | Rope | both | already in [Moving](#moving) |
  | Foam gun | Worms' girder, Liero's dirtball | it makes material, not breaks it: foam that sets into a platform, or blocks a door. "Draw your own platforms" (below), as a weapon |
  | Drill, blowtorch | Worms | a short-range tool that tunnels; the laser mostly covers it |
  | Bouncing laser | Liero's zimm | a pulse that bounces off everything; once mirrors exist |
  | Banana bomb | Worms | cluster bombs whose bomblets are cluster bombs: a "modern machine" weapon (see [9](#9-rated-for-the-machine)) |
  | Air strike | Worms | bombs along a line you mark: for an outdoor level |

  Not Worms' sheep or old woman: they're its own jokes. A Blueprint one instead: a wind-up surveying robot that walks along a floor and goes off at a wall.
- **Where weapons come from.** Today a game has three of the five at random. A level should be able to say which it has (a mirror level needs the laser), as `@WEAPONS FIXED` does for the test range; the laser stays out of the random three until there are levels for it. *Started: `7` is always the laser and `8` TNT, and `@WEAPONS ONLY TNT` makes a level for one weapon.*

### Liquids, acid and controls

From the same feedback. Water (below, in [Drawing on the drawing](#drawing-on-the-drawing)) first, then the rest on top of it.

- **Water,** an amount a tile, flowing down and sideways, gas in reverse. *Done on `feature/water` (0.23.0-alpha.3): it falls and levels out (no pressure), puts fire out, pushes gas up, carries what's in its way, and drowns; drawn in section in the sheet; `@TAP`, `@DRAIN`; the waterworks (level 11) to try it. Still to come: furniture and gibs floating, and the weight of water on a floor.*
  - A tank shot open floods the room below it. Its flow pushes bodies and props along (the push recoil uses), so it can wash enemies, or you, out of a room or off a ledge.
  - It puts fire out: the flamer and napalm against it.
  - Bodies in it deep float, or drown; props float.
  - It costs about what gas does, if only tiles with liquid in them are worked each tick.
- **Acid:** the same flow, and each tick it eats the tiles it touches, by a resistance per material (a column in `materials[]`). Glass resists it, which is why it's kept in glass. Eating through a floor brings it down by the span rule: a broken acid tank slowly takes the room below with it. *Done on `feature/acid` (0.23.0-alpha.5): the same flow as water, eating by time at a rate per material (`acid` in `materials[]`), spending itself as it eats; water neutralises it; it burns; the acid works (level 12) to try it.*
- **Controls:** switches, valves and levers, linked in the level file (say `@LINK`) to doors, hatches and tanks. *Done on `feature/controls` (0.23.0-alpha.6): levers, buttons and pressure plates set channels (A to Z); gates, hatches and valves on the machines follow them; the wiring drawn on the sheet; the control room (level 13) to try them. Belts on channels came with the loft railway (0.23.0-alpha.10). Still to come: enemies using levers, AND and OR of channels.* Doors then come in two kinds: the ones you shoot down, and powered ones that slide. A first step towards [layers](#drawing-on-the-drawing), without the layer view.

### Buildings

- **Glass in panes, backgrounds and furniture** are in 0.7.0, and clouds, birds, room labels and level markers in 0.8.0, with level 2 to try them. Still to come: lights that go out when shot (and rooms that darken), furniture that falls with its floor rather than just falling apart, and a few more pieces (sofas, monitors on their own, a water cooler that leaks).

### Drawing on the drawing

- **Draw your own platforms.** Drag with the mouse from one point to another and a line is drawn there, tile by tile: a bridge over a gap, a ledge to climb, a lid to trap enemies under. Limited by ink (a meter, or a few lines per level) so it's a puzzle, not a way round every level. A drawn line is its own material in `materials[]`: weak, so it can be shot away, and perhaps exempt from structural collapse, or not (a bridge needs support at both ends). It can't be drawn through a body.
- **Hidden lines.** On a real drawing, hidden edges are drawn dashed. Dashed platforms and walls aren't solid until something makes them drawn: a switch, shooting a marker, finishing a note, a kill. Then they're inked in (plotted stroke by stroke, like spawns in [4](#4-later)). Needs: a "hidden" flag on tiles, a way to say in the level file what reveals them, and a rule for a tile appearing where a body stands (push it out).
- **Layers.** CAD drawings keep plumbing, electrics and structure on separate layers. A key shows a layer over the level, and on it you can work what it carries: valves, switches, fuses. Turn lights off to sneak past, power a door or a lift, flood a room. A level's layers are extra tile maps in its file.
- **Water.** It flows down and sideways and fills spaces, like gas in reverse, as a quantity per tile rather than particles, so it's cheap enough for a 386. It puts out fire (a sprinkler on the plumbing layer, turned on to save you from a fire you started), and could drown or carry things later. It needs a new colour; light cyan is the obvious one, if it can be told apart from the drawing's own lines.


## 6. Sound

Ideas from 28 November 2026. Effects through either the PC speaker (gritty, and every PC has one) or a Sound Blaster (sampled, and several at once), whichever the player chooses. Music on an AdLib, which most Sound Blasters include.

*Effects are in 0.14.0:*
- *28 sounds, on the speaker or the Blaster, chosen on the register;*
- *recorded under the tour videos;*
- *designed on the [sound sheet](https://claude.ai/artifact/CooU3x5nHmjq3CrgesZyZ4) and made by `tools/soundgen.py`.*

*design.md has how they work. The choice is kept in `BLUEPRT.CFG` (0.16.0), and the Blaster works under SBEMU and VSBHDA (0.20.1); the owner's 386 has an AdLib, so a real Sound Blaster is still untried. Still to come: AdLib music, and FM effects for an AdLib-only machine.*

### The shape of it

- **Sound is output, like drawing.** The game logic raises *sound events*: a shot, a hit, an explosion, glass breaking, a creak, a landing. Each event has a kind and a position, and goes into a small queue each tick. It never reads anything back, so sound can't change the game, and `make shots` and `make dosshots` stay as they are. Anything random in how a sound plays uses `vrnd()`, never `rnd()`.
- **The sounds go in a table.** Each one is a row in `sounds[]` (in a new `sound.c`): a priority, and how it plays on each device. That's a pitch sweep for the speaker, a sample and volume for the Blaster, and an FM instrument for the AdLib. Tune them there, as with `weapons[]`.
- **Distance matters.** Events far from the camera are quieter or dropped. A 386 can't mix forty grenade fragments, and the speaker can only play one sound at a time anyway. Use a priority per sound, with the nearer sound winning a tie.
- **Only `plat_dos.c` touches the hardware**, through a few new `plat_` calls: start a sound, stop it, and step it each tick. Each device's code lives behind them.
- **The 70 Hz timer drives it.** The INT 8 handler already runs 70 times a second whatever the frame rate. Stepping the speaker's sweeps and the music from it keeps them steady on a slow 386.
- **The host build writes the sound out.** `plat_host.c` mixes the same events into a WAV file alongside `/RECORD`, so `tools/video.sh` can give the videos sound. That's the easiest way to hear a change without DOSBox.

### Choosing the device

- **Detect, then let the player choose.** A Sound Blaster announces itself in the `BLASTER` environment variable (for example `A220 I5 D1 T4`: port, IRQ, DMA channel, card type). Reset its DSP to confirm it's really there. An AdLib is found by poking the OPL2's timers at port 388h and reading its status back.
- **A line on the register.** Add a row of notes below the drawing list, `SOUND: SPEAKER / BLASTER / OFF` and `MUSIC: ADLIB / OFF`, changed with the left and right keys and remembered in a small `BLUEPRT.CFG`. A `/SOUND=` option overrides it, for testing and for `tools/run.sh`.

### PC speaker

- **How it works.** The speaker is driven by PIT channel 2. Write a divisor (1,193,182 ÷ the frequency) to ports 43h and 42h, and set bits 0 and 1 of port 61h to connect it. That gives one square wave, one sound at a time.
- **Grit comes from sweeps.** Each sound is a short script stepped at 70 Hz:
  - *A shot:* a falling chirp.
  - *An explosion:* a new random divisor every tick, which sounds like noise, slowing and falling as it fades.
  - *Glass:* high random blips.
  - *A creak:* a slow wobble.
  - *A landing:* a click.

  A new sound interrupts the current one only if its priority is higher.
- **Sampled sound through the speaker** (pulse-width tricks, as some games did) needs the PIT running at 10–20 kHz, and an interrupt each time. That would cost too much on a 386, so leave it out.
- **Always turn it off on exit,** including on a crash path. A speaker left on keeps screaming in DOS.

### Sound Blaster

- **8-bit mono at 11,025 Hz** is enough for the grit and cheap to mix. Use auto-init DMA:
  - A buffer of two halves; the card raises its IRQ at the end of each half, and the handler mixes the next half.
  - With halves of about 1/70 s (158 samples), the mixing work matches the tick rate and the latency stays small.
- **Protected-mode details** (DOS/32A):
  - The DMA buffer must be in conventional memory (below 1 MB), and must not cross a 64 KB boundary. Get it with DPMI `INT 31h AX=0100h`.
  - The IRQ handler is installed like the timer's. Acknowledge it at the PIC (and the second PIC for IRQ 8 and up), and at the DSP by reading port 2xEh.
- **A small mixer:** four to six voices added into a 16-bit buffer, then clipped to 8 bits. Measure it with `make bench`; 11 kHz × 6 voices is about 66,000 additions a second, which a 386 should manage.
- **Make the samples rather than shipping them.** Generate them at start-up from short recipes: noise, decay, filters and pitch bends, all in integer maths. That keeps the game small, and keeps the sounds in a table like everything else. Recorded samples can come later if the made ones are too thin.

### AdLib music

- **The chip:** the OPL2 (Yamaha YM3812) at ports 388h and 389h, with 9 FM voices, on the AdLib card and on nearly every Sound Blaster.
- **Register writes need waits.** Wait about 3.3 µs after writing a register number and 23 µs after writing its value. The usual way is to read the status port 6 and 35 times. Keep the number of writes per tick small.
- **The player is stepped at 70 Hz from INT 8**, which conveniently is also id's IMF music rate in some of its games. Store the music in our own simple format: a list of `(delay, register, value)` writes, which any tracker's output can be converted to. Writing the player is easy; the hard part is the music itself.
- **Effects on the AdLib too.** A machine with an AdLib but no Blaster could play its effects as FM sounds on the voices the music isn't using, a third choice beside the speaker and the Blaster.

### Finding the music

It must be ours, or clearly licensed for this; not music from other games. Ways to get it:
- **Write it in an OPL tracker** and convert the result. Reality AdLib Tracker (RAD) and AdLib Tracker II both run in DOSBox, and export formats with documented layouts.
- **Use licensed tracks.** OpenGameArt.org and The Mod Archive have OPL and tracker music under CC0 and CC-BY. Check each track's licence, and credit it (in `README.md` and the register).
- **Commission a chiptune musician.** The OPL scene is active, and a few short loops wouldn't be a big job.

The mood fits the drawing office: sparse, mechanical and a little tense. One loop for the register and one per level would do to start. It could build with the chaos, adding a percussion voice while enemies are in sight or something is burning.

### Steps

1. Sound events and `sounds[]`, with the host build writing a WAV, so the videos get sound before any DOS code.
2. The PC speaker: sweeps from INT 8, the priority rule, and silence on exit.
3. Detection, the register's settings line and `BLUEPRT.CFG`.
4. The Sound Blaster: DSP reset, DMA buffer, IRQ, mixer and generated samples. Run `make bench` before and after.
5. The AdLib player and a first piece of music. Then FM effects, if wanted.
6. `tools/smoke.sh` after each DOS step, and checks on real hardware or 86Box. DOSBox-X is forgiving about DMA and IRQ timing.

## 7. A level editor

Ideas from 29 November 2026. Levels are text files today, written by hand or by the scripts in `tools/levelgen/`. An editor in the browser would let anyone make one: a single static page in the repo, served by GitHub Pages, with no server and nothing to install.

### What it edits

Exactly the level file the game reads, so a level made in it plays as it is, and one written by hand opens in it:
- **The map:** a character a tile, at the level's size, up to 160 by 64.
- **The background layer** after `@BACK`: rooms (`:`), water (`~`), furniture and drawings.
- **The `@` lines:**
  - the title block (title, number, sheet, scale, ruler);
  - labels and datums;
  - the missions' `@REACH`, `@ITEM` and `@CLOCK`.

It opens a `.TXT` (from disk, or pasted) and saves one as a download. The six levels in the repo are there to open as examples.

### How it works

- **A palette** of everything there is, each drawn as the game draws it:
  - materials;
  - spawns: the player, grunts, brutes, the walker;
  - pickups: weapon spots, health, shield;
  - background pieces.

  Paint with the mouse, with a rectangle or line tool for walls and floors, flood fill, and undo.
- **Drawn as the game draws it.** The same EGA colours on blue paper, the materials' 8×8 patterns, outlines on the faces that meet air. Layers can be turned on and off: tiles, background, spawns, notes.
- **One source for what things are.** The tables it needs (each material's symbol, colours, pattern, hit points, armour and span; what each background character draws) are generated from `materials[]` in world.c and the drawings in prop.c into a JSON file by a small script. It runs as part of the build, so the editor can't drift from the game.
- **Checks as you go.** The same as `tools/check_levels.py`, and more:
  - a spawn or pickup with nothing to stand on;
  - furniture with no floor under it;
  - a tile beyond its material's span from support, which would fall as soon as the level starts;
  - a mission place or item that can't be stood on;
  - no player start.

  Each is marked on the map and listed.
- **Annotations, as in the game.** Dimensions between floors in the level's units, the span each material reaches from its support, and the jump and jetpack heights next to a ledge, so you can see what's reachable.

### Playing it

- **Play-test in the page.** Better than download-then-DOSBox, and two ways to do it:
  - *The real game:* the DOS build in [js-dos](https://js-dos.com) (DOSBox compiled to WebAssembly), with the level dropped into its file system as `LEVEL1.TXT` and the game started on it. It's exactly the DOS build, though slow to start, and needs the release zip.
  - *A web build:* the game compiled to WebAssembly with Emscripten. It already builds without DOS (`make host`): a `plat_web.c` would draw `gfx_fb` to a canvas and read the keyboard and mouse. It starts at once, at any size, and could play from the cursor's position.

  The web build is the better editor. It also makes Blueprint playable on the project's page.
- **Sharing.** A level small enough could go in the page's address (compressed into the `#`), so a link opens it. Otherwise a download, or a pull request adding it to `levels/`.

### Hosting

- **The editor lives in the repo** (say `editor/`: an `index.html`, its script, the generated tables, the example levels), served by GitHub Pages.
- **A GitHub Actions workflow** regenerates the tables, builds the web version of the game if there is one, and publishes the page on every push to `main`. The README links to it.

### Steps

1. The generated tables, and a page that opens a level and draws it as the game does. A viewer, which checks the drawing matches.
2. Painting and saving: tiles first, then spawns and pickups, then the background layer and the `@` lines.
3. The checks and the annotations.
4. GitHub Pages and the workflow.
5. Play-testing: js-dos first (no changes to the game), then the WebAssembly build.

## 8. On Steam, and the Steam Deck

An ambition (30 November 2026): Blueprint on Steam, for anyone to get, and played on a Steam Deck through Steam.

### Two ways to get there

- **The DOS build in a bundled DOSBox.** How GOG and many Steam re-releases ship DOS games: DOSBox (Staging or DOSBox-X) set up to start `BLUEPRT`, with a launcher. It's exactly the game as it is, and the least work. But it's mouse and keyboard only (on the Deck, Steam Input would map the controls onto them), it can't use Steam's features, and DOSBox is GPL: shipping it means shipping its source, or a written offer of it, alongside.
- **A native build: `plat_sdl.c`.** The game already builds without DOS (`make host`): only `plat_dos.c` touches hardware. A `plat_sdl.c` beside it, on [SDL](https://libsdl.org) (zlib licence), would put `gfx_fb` in a window through the EGA palette, read the keyboard, mouse and gamepads, and play the sound effects (the Blaster's 8-bit samples, already in `SOUNDS.DAT`) through SDL's audio. One codebase builds for Windows and Linux; the Deck runs the Linux build natively, or the Windows one through Proton. **This is the better way:** proper gamepad controls, any screen size, Steam's features, and a chance at *Steam Deck Verified*. The DOS build stays the reference, and the SDL build's screenshots must match the host's byte for byte, as the DOS ones do.

### The Steam Deck

- **The screen fits exactly.** The Deck is 1280 x 800, and 320 x 200 times four is 1280 x 800: every pixel a 4 x 4 square, no blur. (On a CRT, mode 0Dh filled a 4:3 screen, its pixels a little taller than wide; 4:3 on the Deck would be 1067 x 800, letterboxed at the sides. Offer both.)
- **Controls for a gamepad,** a twin-stick shooter's: left stick to walk, right stick to aim (the crosshair a fixed distance out from the shoulder, along the stick), right trigger to fire, left trigger the shield, A to jump (again in the air for the jetpack), B or the left stick pressed down to duck, the bumpers for the previous and next weapon (as the mouse wheel does), Start for the register. The Deck's right trackpad can still be the mouse, for aiming precisely. The register and the settings sheet need the d-pad and A and B too.
- **Verified** asks for: gamepad controls by default, with the on-screen glyphs to match (the notes in level 1 say "A D: WALK"; with a gamepad they'd need to say otherwise); text readable at 1280 x 800 (the 3 x 5 font at 4x is 12 x 20 pixels: fine); no launcher that needs a mouse; and settings kept where Steam Cloud can sync them (`BLUEPRT.CFG`).

### What Steam costs

From Valve's terms as of 2026 (check before paying):
- **A Steamworks partner account,** with bank and tax details and an identity check.
- **The Steam Direct fee: US$100 per game,** paid back to you once the game has made US$1,000 on Steam. A free game pays it too, and doesn't get it back unless it sells something.
- **Valve's share of sales: 30%,** less on very large sales (25% past US$10 million, 20% past US$50 million).
- **Time:** at least 30 days between paying the fee and releasing, and a store page "coming soon" for at least two weeks. Valve reviews the store page and the build before either goes live.
- **Also needed:** store art (capsule images in several fixed sizes), screenshots, a trailer (`tools/video.sh` makes the start of one), a description, and a name: "Blueprint" is a common word, so check Steam and trademarks for one already taken.
- **Licences to check:** Open Watcom's (the compiler; its run-time is linked in) and DOS/32A's (bound into `BLUEPRT.EXE`) for the DOS build; SDL's (zlib, which asks nothing) for a native one; DOSBox's (GPL) if it's bundled.

### Before then: the Deck as it is

Without Steam's store, it plays on a Deck today, free: in desktop mode, install DOSBox-X or DOSBox Staging from the Discover store, copy the release's `BLUEPRT` folder over, and add DOSBox, with a config that mounts the folder and runs `BLUEPRT`, to Steam as a *non-Steam game*. Back in game mode, Steam Input maps the Deck's sticks, trackpads and buttons onto keys and the mouse. In DOSBox-X's config, set `mouse_wheel_key=0`, or the wheel jumps and ducks (see playing.md).

### Steps

1. **Play it on the Deck as a non-Steam game** (above), with a Steam Input layout. Free, and it shows what the controls need.
2. **`plat_sdl.c`:** a window, the palette, keyboard and mouse, sound; `make sdl` for Windows and Linux. Its screenshots and tours match the host's.
3. **Gamepad controls,** the register and settings included, and notes that name the buttons for whichever is in use.
4. **Steam:** the partner account and fee; the store page, its art and trailer; builds uploaded with Steamworks' tools; Steam Cloud for `BLUEPRT.CFG`; achievements, maybe (a level approved, each mission, the walker). Then ask Valve to review it for the Deck.

## 9. Rated for the machine

From the same feedback (3 December 2026): some effects and levels may be too much for a 386, and should say so, rather than be left out.

**The rule underneath:** the game logic must play the same on every machine. Tours, demos and the DOS and host builds matching all depend on it. So a 386 can't work water more coarsely than a Pentium: they'd be playing different games. That gives two layers:

1. **Levels are rated, not effects.** A level file says what it needs (say `@RATED 486`), and the register shows it in the title block (REQUIRES 486DX2). The game knows a 386 already (the alignment-check flag); on a machine below a level's rating it marks the level "will be slow", and still lets you play it. A level with a big flood, or an arsenal of banana bombs, is rated higher; the levels there are now stay 386.
2. **What's only drawn can scale by machine,** as the detail setting does: spray, splashes, the beam's glow, smoke. They cost frames, never the game.

Check first: whether "half particles" (a setting) changes only the drawing, or the game too (if particles light things, it's the game). Anything that changes the game belongs in a level's rating, not a setting.

What there is to spend, from design.md's Speed: a real 386DX-33 draws quiet scenes at 26-33 frames a second, and burning gas at its worst at 130 ms a frame. Water should cost about what gas does; the laser and the explosives little; showers of bomblets are the particles' cost.
