# Changelog

All notable changes to Blueprint (called Chaos up to 0.3.0). The format is [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions are [SemVer](https://semver.org).

## [Unreleased]

### Added
- **A level editor in the browser** (`editor/`), published with GitHub Pages at https://maverickuk.github.io/Blueprint/ from `main`. It opens any of the game's levels, a file of your own, or a new one. It draws the map as the game draws its tiles, with the background layer and what the `@` lines place over it.
  - Draw with a pencil, a rectangle, a line or a flood fill, and erase with the right button. The palette and the names come from the game's own tables.
  - The title block is a form, a field to each `@` line. Labels, datums and notes are placed on the map with the Labels tool: click to add one, drag to move it, and set its kind and text in a panel beside the map. The rest of the header is edited as text. Checks list what the game would trip on.
  - Saves a file the game reads; a level saved unchanged is the same byte for byte.
  - `tools/editor.py` builds the site, with the palette read from `src/world.c` and `src/prop.c`, and serves it locally (`--serve`). The workflow (`.github/workflows/pages.yml`) builds it, checks that every level reads back as it was, and publishes it.

## [0.23.0-alpha.14] - 2026-12-14

### Added
- **Map pack 2, level 5: the space station** (1:100, `tools/levelgen/pack2_level5.py`), revision B. Modules in orbit at a quarter of the gravity, joined by a tube and trusses, in vacuum. Reach the bridge; the star chart is in the lab's stores.
  - **The airlock has a real outer door:** a gate, worked by the AIRLOCK lever on a bracket over the porch where the truss arrives. The airlock has no air in it, and its floor is level with the porch. Shoot the inner door and the lab's air goes out through it: with the outer door shut, what the air takes piles up in the airlock; open, it goes out into space past whoever is on the porch.
  - **The reactor's PURGE lever,** under its roof by the tube from the lab, opens a hatch in its floor onto space, between the core and its fuel. The air goes, and the guards by the core with it.
  - **The command module's windows come down to its upper deck.** Shot out, they take the bridge's crew with the air. In revision A they were a row too high, and the crew stayed pinned under the sill. There is a step outside the reactor's door to stand on.
  - Weapons are fixed (`@WEAPONS FIXED`): the shotgun at the start, for its recoil.
  - **The edges are open** (`@EDGES OPEN`): fall, or be blown, off the sheet and you're lost in orbit, and so is anyone else. In revision A they were bedrock: the bottom was a floor that the purged guards stood on, and the outrush pinned you against the side.
  - Scenes `station-window`, `station-airlock` and `station-purge`. A tour (`tools/tours/PACK2/LEVEL5.TXT`) gets to the bridge in 48 seconds without dying, and plays the same in DOS as on the host.
    - It goes out of the habitat's window with its air, across the truss to the porch, and shotguns the grunt on the lab's roof, whose pellets throw AIRLOCK.
    - It rockets the inner door, hops over the lab's guards as the air brings them out, goes through the lab and down to the reactor, and pulls PURGE.
    - It rockets the reactor's door from the core's top, far enough off that the air doesn't take it too, and jets up outside, braking short of the edge.
    - It shoots out the command module's windows from below their line: the crew goes out with the air and is lost. Then in through the frame, and round by the lower deck to the bridge.
- **Open edges** (`@EDGES OPEN`): a level's edges are open space instead of bedrock, and what goes off the sheet is lost. Within 2 tiles of the edge a body dies whole, and a piece, a falling block, a shot or a charge is gone. Past the map still counts as solid, so nothing reads outside it, and a level without open edges asks nothing more than its flag.
- **Gravity per level** (`@GRAVITY percent`), from 0.21.0. Everything that falls is scaled by it (bodies, swimmers sinking, pieces, particles, grenades and TNT), and so is every arc worked out ahead (an enemy's grenade, the walker's mortars, the aim line). A level without it has the earth's, and plays exactly as before.
- **Vacuum** (`@VACUUM`), from 0.21.0. A tile going, or a gate opening, between air (the back wall) and vacuum is a breach: for 3 seconds the air rushes out through it. It pulls bodies, pieces, grenades and dust towards the hole, and takes the gas near it. What's new since 0.21.0:
  - **The air goes on through the hole.** Past it, within 96 px and 24 px of the line out, things are blown on outwards. Before, what reached a hole stopped dead in it, and a guard pulled to a door stood in the doorway.
  - **A strong pull takes your feet from under you** (`BREACH_SWEEP`, 48), so a body goes with the air rather than standing against it.
  - **Opening a gate makes a breach,** as removing a tile does, so a lever can let the air out.

### Fixed
- A header line with no value (`@VACUUM`) kept its line end, so it never matched. (Also fixed in 0.21.0.)

### Speed
- At 386 speed in DOSBox-X, the habitat's window shot out (`station-window`, the busiest of the station's scenes) is 32.9 ms a frame (worst 86.6), within what the other levels cost. `world_suction` is second in its profile, at 5.7% (the sheet's `scan` is first, at 7.2%). While a breach is open the particles are stepped by the C, which asks for the pull, instead of by the assembly; `update_one` is 3.4%. The lab emptying (`station-airlock`) is 32.2 ms (worst 83.1), and the reactor purged (`station-purge`) 22.5 ms (worst 30.3).
- A breach keeps how far it has weakened, worked out once a tick, instead of each particle, piece and body working it out: a divide saved on each.
- With no breach open, none of it runs, and gravity costs a multiply and a shift. The ten benchmark scenes cost what they did (within 0.1 ms). Every other tour and scene plays as before, and all 79 scenes match between DOS and the host.

### Found by the tour
- The grunt on the lab's roof shoots down at whoever is on the porch, and its shots pass the AIRLOCK lever, so they work it too: the outer door can shut again just as you rocket the inner one, and the rocket bursts on it. Deal with the roof first.
- Holding the pistol on a lever fires more than once, and each hit throws it back.

## [0.23.0-alpha.13] - 2026-12-14

### Added
- **Tours of the greenhouse and the coal mine** (`tools/tours/PACK2/LEVEL3.TXT` and `LEVEL4.TXT`), played end to end through the new mechanics. Both play the same in DOS as on the host.
  - **The greenhouse, 69.5 seconds, every enemy dead.** VENTS opened, the paraffin can shot by the heater, BUTT TAP thrown from the butt's lid and the patch flooded, the weedkiller shot onto the shed's guards. Then up the oak to the treehouse, the barbecue's gas lit from the shed roof, and back in through the vent onto the snipers.
  - **The coal mine, 82 seconds, to the cage.** The pit bottom's firedamp lit and its bay brought down, PUMP thrown and the sump drained, BELT stopped. Then a grenade in the main haulage, whose blast throws REVERSE, and the belt rides west. No 2's firedamp is lit before walking through it, the fall of ground is TNTed and rocketed open, and the guards behind it are rocketed as they come through.

### Fixed
- **The coal mine's levers closed their galleries.** A lever is solid, and nothing breaks it. At a body's height in a gallery four tiles tall it left no room to jump over it, so PUMP walled off the pit bottom and BELT No 4 seam. All three now hang from the gallery roofs (PUMP at row 34, BELT at 27, REVERSE at 20), where you walk under them. The scene `mine-pump` aims at PUMP's new place.
- **The structure was worked out before the controls were placed.** Where a level puts a gate or a lever in a wall on its map (the greenhouse's BUTT TAP, in the butt's steel side), the as-built search counted the wall, which was no longer there, as bearing load. So the butt's side counted as standing on the ground through its tap. The repair after a break kept those stale reaches, and the greenhouse tour's `/CHECKREACH` counted 13 tiles where the repair and the whole search differed. The count of bearing tiles also took in the missing wall, so after every break the scan for tiles out of reach went over the whole level instead of the weak zone. Now `world_as_built` works the structure out once the controls are in (`game_restart`). Every tour and scene counts 0 again, and every tour, scene and benchmark plays out as before.

### Found by the tours
- In the greenhouse, lighting the barbecue's gas burns down the whole oak, the treehouse (Reach) with it. The gazebo's troopers choke on the leaking gas on their own, by about 11 seconds.
- In the coal mine, the main haulage's troopers and No 2 seam's grunts choke on the firedamp on their own. The blasts that open the fall of ground leave a crater in the top road, under a stub of rock still hanging from the roof. The stub is too low to jump the crater under, so you drop in and climb out.

## [0.23.0-alpha.12] - 2026-12-14

### Added
- **Map pack 2, level 4: the coal mine** (1:100, `tools/levelgen/pack2_level4.py`), revision B. In revision A the rock between the galleries stood on timber props alone, a prop every 8 tiles the length of every gallery, and each gallery's props stood on the roof of the one below. Lit firedamp burnt a gallery's props, its roof fell, the props above lost their footing, and so on up the mine.
  - **Pillars:** the rock between the galleries stands on pillars of hard rock (bedrock), two tiles wide, every 12 tiles. Stone reaches 6 tiles from its support, so the rock stands on the pillars alone.
  - **Props only where they matter:** five *live bays*, a pillar left out of each, the middle held by a pair of props. Burn or blast one prop and part of the bay comes down; both, and its middle falls, 10 tiles by 3 (the whole bay, 22, if someone stands on it). It never goes past the pillars either side. The pillars of each layer are offset by half a bay from the layers above and below, and no live bay lies over or under another gallery's props, so one fall never starts the next.
  - **Firedamp** leaks gather under the live bays, where their guards stand: light the gas and the props go, and the roof with them. The flamer is by the start.
  - **The sump is flooded**, real water to its roof, with the safety lamp (Retrieve) at the bottom. Dive for it, or throw the PUMP lever at the pit bottom: three drains empty it in about ten seconds.
  - **The belts run against you.** No 4 seam's BELT lever stops its belt; the main haulage's REVERSE lever turns its belt your way.
  - **A fall of ground** blocks the top road short of the cage (Reach). Blast it: TNT is at the far end of No 2 seam, rockets in the main haulage. Weapons are fixed (`@WEAPONS FIXED`).
  - **The old workings** are sealed off the top road by a brick stopping, with health and fuel inside among the notes.
  - The clock is 360 seconds, not 300.
  - Scenes `mine-firedamp`, `mine-pump` and `mine-fall`. Its tour is still to come.
- **Timber props** (`I`), from 0.21.0: a frame of wood. They bear load and you pass through them like a frame; a blast breaks them, and fire burns them (the flamer, or gas burning round them). Drawn white, with a wedge across, and in flames while it burns.
- **`tools/collapse.sh`**: how much of a level can come down at once. It lights or blasts every prop (or those in a box), runs the level, and counts the tiles that fall each second, with the particles and gibs.

### Speed
- The worst case, every prop in the mine lit at once (`tools/collapse.sh`): revision A lost 2,022 of its 4,434 tiles (45%), with the particles at their limit (800) for 13.7 seconds. Revision B loses 251 of 4,044 (6%), at the limit for 3.8 seconds; with every prop blasted, 275.
- At 386 speed in DOSBox-X: the pit bottom's firedamp lit and the bay's roof down (`mine-firedamp`, the busiest) is 39.3 ms a frame (worst 66.7), within what the other levels cost (the 486's acid, 42.6). Particles top its profile, as in every busy scene; nothing of the props shows. The sump draining (`mine-pump`) is 39.8 ms (worst 71.0), and TNT on the fall of ground (`mine-fall`) 32.8 ms, worst 115.3 (the blast frame; TNT's are usually 90-100).
- The ten benchmark scenes cost what they did (within 0.2 ms).

## [0.23.0-alpha.11] - 2026-12-07

### Added
- **Map pack 2, level 3: the greenhouse** (1:25, `tools/levelgen/pack2_level3.py`), revision B. Revision A was one flat walk along the ground under an empty sky, with a water butt of solid steel and nothing to work; now the garden goes up, and works against its pests.
  - A pond dug into the lawn, six tiles deep at this scale, the shield on its bottom.
  - The greenhouse is climbed: pots to the staging, a tower of pots to a shelf hung under the roof, and through the vent, which the VENTS lever by the door opens (a hatch), onto the roof; snipers on the ridge, standing on glass. A paraffin heater at its far end is alight all the time (a furnace), its can beside it: shoot the can, and the gas finds the flame.
  - The water butt is real water. Its BUTT TAP opens its side (a gate), and it floods the vegetable patch, sunk beside it, where grunts are dug in. Its lid, from the compost heap, is the step up to the shed's lean-to roof.
  - The shed's weedkiller is acid, in a carboy of thick glass on a shelf over the workbench, where a brute and a trooper stand: shot, it shatters and pours on them, and eats the shelf and the bench. Paint and petrol are still gas.
  - The barbecue under a gazebo at the end of the garden: its gas bottle leaks all the time, the gas gathering under the gazebo's roof among the troopers there, and the GRILL lever on the brick wall in front lights the grill (a furnace on a channel).
  - The oak: a trunk of wood with branches from the shed roof up to the treehouse, snipers on them. Reach is the treehouse now, not the shed roof; Retrieve is still the seed packets; the clock 300 seconds, not 240.
  - Scenes `gh-heater`, `gh-butt`, `gh-weedkiller` and `gh-grill`. Its tour is still to come.

### Speed
- At 386 speed in DOSBox-X: the heater going up (`gh-heater`) is 40.1 ms a frame (worst 76.9), the weedkiller (`gh-weedkiller`) 37.2 (worst 85.6), the grill (`gh-grill`) 30.6, the butt emptying (`gh-butt`) 28.5: within what the other levels cost (inside the 486's acid, 42.6).

## [0.23.0-alpha.10] - 2026-12-06

### Added
- **Belts on channels** (`@BELT x y n A B`, control.h): a stretch of belt runs while channel A is on and stands still while it's off, and runs the other way while B is on. A still belt is a conveyor without its chevrons; one shot away stays gone. Wires are drawn to belts as to gates.
- **Map pack 2, level 2: the loft railway** (1:10, `tools/levelgen/pack2_level2.py`), revision B.
  - The signal box works the railway: POWER stops and starts both lines, REVERSE turns them round, TUNNEL opens the gates at the tunnel's mouths, with soldiers dug in between. Steps up to its doorway, as signal boxes have.
  - A level crossing at the end of the up line shuts behind anyone on the track circuit (a pressure plate) just past it, the station's brute ahead.
  - The header tank on the collar beam is real water; its STOPCOCK opens its side onto the hill and the tunnel's mouths.
  - Fire in pieces: the roof is slate, the floor the ceiling's plaster, the hill a skin of wood over rock; paint tins beside the soldiers in the cottages.
  - The roof used: snipers on the collar beam, and on a shelf of boxes hung from the rafters. The baseboard on legs every 16 tiles, not 32, so a stray shot at its end doesn't bring a stretch down.
  - A tour (`tools/tours/PACK2/LEVEL2.TXT`): under the board, up at its end, into the signal box, TUNNEL and REVERSE. Scenes `loft-signal`, `loft-tank` and `loft-fire`.

### Changed
- **The wiring is drawn a run at a time, only where the sheet needs it** (`gfx_dashed_line_from`): the same pixels, without drawing a whole wire off the screen each time water redraws a strip it crosses. The control room's vat 20.6 ms a frame to 19.7; the loft's tank 43.1 to 37.1.

### Speed
- At 386 speed in DOSBox-X the ten benchmark scenes cost what they did. The loft's tank emptying (`loft-tank`) is 37.1 ms a frame (worst 89.4), its cottage fire (`loft-fire`) 35.6, the signal box (`loft-signal`) 20.1.

## [0.23.0-alpha.9] - 2026-12-06

### Added
- **Map pack 2** (`LEVELS\PACK2`): the levels at other scales from 0.21.0, coming over one at a time and reworked where they weren't much fun. **Level 1, inside the 486** (1:5, `tools/levelgen/pack2_level1.py`), revision B: the case now works against its guards.
  - Capacitors on the expansion cards are glass cans of acid: shot, one shatters, the acid pools in a trough among its guards, burning them, and eats through the aluminium card, which falls; the tall one on card 4 eats through and drips onto card 2's.
  - The guards stand in twos and threes behind chips.
  - The power supply is a low box of guards; its POWER switch is in a slot by the roof that only the laser (in the CD-ROM bay) reaches, off a mirror: it lights the transformer and vents a capacitor's gas among them.
  - The floppy bay is behind a gate: the EJECT button in the tape bay opens it for six seconds.
  - A tour (`tools/tours/PACK2/LEVEL1.TXT`), and two scenes, `pc-acid` (the busiest: for `/BENCH=64`) and `pc-power`.
- **A ruler in any unit,** from 0.21.0: `@RULER 12 5 CM` is 12 pixels to 5 cm. Every length on the drawing goes through `world_length`.
- **Drawings** from 0.21.0, for the pack: a chip, circuit tracks, a case fan, a locomotive, a cat, stars, the earth, a firework rocket, a mine cart.
- **`/MAP=M.BIN`**: the whole level drawn as it starts (or as a tour leaves it); `tools/dump2png.py` makes it a PNG.

### Changed
- `tools/shot.sh` gives DOSBox-X four minutes for the scenes, not two: there are 66.

### Speed
- At 386 speed in DOSBox-X the ten benchmark scenes cost what they did (within 0.1 ms). `pc-acid`, the heaviest scene there is, averages 42.6 ms a frame (worst 85.9), against gas burning's 40.1: acid's own work is 1.4% of it, the rest what it sets off (the structure, debris, the sheet redrawn).

## [0.23.0-alpha.8] - 2026-12-06

### Changed
- **Levels are in map packs, a folder each:** `LEVELS\TRAIN`, `LEVELS\PACK1`, each with a `SET.TXT` naming it (`@SET MAP PACK 1`) and placing it (`@ORDER 2`), and its own `LEVEL1.TXT` on. The register finds the folders itself (`plat_folders`: DOS's own search; `opendir` on the host), so a new pack is a new folder.
  - **Training** (`TRAIN`): 1 the test range; 2 the optics lab; 3 the blasting range; 4 the waterworks; 5 the acid works; 6 the control room (levels 1 and 9 to 13 before).
  - **Map Pack 1** (`PACK1`): 1 the office block to 7 the fortress (levels 2 to 8 before).
  - `SCENES.TXT` is `LEVELS\SCENES.TXT`; `/LEVEL=` takes a path (`/LEVEL=LEVELS\PACK1\LEVEL2.TXT`). The tours mirror the folders (`tools/tours/PACK1/LEVEL2.TXT`), and `tools/video.sh` takes `PACK1/LEVEL2`.
- **The register lists the levels by pack,** each under its heading. The sheets are numbered within their pack; up and down pass over the headings; arrows at the side show there's more above or below. Finishing a level opens the next in its pack, and after its last, the register.

## [0.23.0-alpha.7] - 2026-12-03

### Fixed
- A leak whose gas caught fire at the pipe went on burning there for good, a pilot light fed by its own gas, so a room never filled again. Now, lit at the pipe, it flames out: it stops for a second and a half, the flame dies, and it leaks again, filling the room for the next spark.

## [0.23.0-alpha.6] - 2026-12-03

The last of the player's ideas for now: controls, with a test sheet of their own.

### Added
- **Controls** (`control.c`), wired by channels, the letters A to Z, in a level's @ lines. Levers (`@LEVER x y A`): shot (a bullet, a blast, the laser), each flips its channel. Buttons (`@BUTTON x y seconds A`): shot, they hold it on for their seconds, counted down over them. Pressure plates (`@PLATE x y width A`): on while anything with weight is on them, a body, a gib or a stuck charge of TNT. Levers and buttons are tiles that nothing breaks.
- **Gates and hatches** (`@GATE x y height A`, `@HATCH x y width A`): powered doors, standing or lying flat, that slide open a tile at a time while their channel is on and shut while it's off, waiting for anyone in the way; `!A` the other way round. They bear no load, so opening one never moves the structure.
- **Valves:** a tap, drain, leak, furnace or press with a channel at the end of its line works only while that channel is on, and has a valve drawn on it, white open, light red shut.
- **The wiring,** drawn on the sheet as services are: a dashed line from each control to each device on its channel, with its letter, each channel's at a height of its own, so wires from controls side by side don't overlap. A lever is drawn mounted on a wall, its handle down off and up on, and a word after a control's channel is written under it (`@LEVER 72 31 F GAS`).
- **Level 13, the control room** (`tools/levelgen/level13.py`): a lever and its gate; a button and three seconds; a plate that opens a hatch under a grunt, over acid; a pit to swim up out of when a button opens a tap's valve; a boiler room with levers for its gas, its furnace and its doors; a lever behind glass, reached with the laser off a mirror; and a vat of acid over a yard of guards, its floor a hatch on one lever and the drains on another. Five scenes from it for the screenshots and the benchmark, and a tour (`tools/tours/LEVEL13.TXT`) for its video.

### Changed
- A tap pours three times as hard: poured slower, the edges of the puddle it made dried as fast as it spread, and a pit never filled. (No level had a tap before.)
- `materials[]`'s flags are 16 bits, for two more.

### Speed
- At 386 speed in DOSBox-X, the ten benchmark scenes cost what they did (within 0.1 ms). The control room's vat opening on the yard, its busiest, averages 20.1 ms a frame; the controls' own work is under 1%, their wiring in the sheet 4% when water redraws it.

## [0.23.0-alpha.5] - 2026-12-03

The fourth of the player's ideas: acid, with a test sheet of its own.

### Added
- **Acid:** the same liquid as water, flowing the same way, light green with dots for bubbles. It eats the tiles it touches, by time: a new column in `materials[]`, `acid`, the ticks a cell of it takes to eat a whole tile (wood in under a second, brick two, steel four, stone six), and it spends itself as it eats. Glass, concrete, bedrock and mirrors resist it. A door goes all at once; a canister lets its gas out. It burns whoever stands or swims in it, with fumes. Where acid and water meet they neutralise each other, amount for amount: water kills acid. `%` in a level file is a tile full of it; a drain takes it as it takes water.
- **Level 12, the acid works** (`tools/levelgen/level12.py`), acid's test sheet: a brick wall standing in a pit, acid behind glass at its foot under a glass lid, to shoot and let eat the wall down; a moat of acid under a tank of water; grunts on a steel deck under a vat, with a sump and drains to take the acid off the path; and a brick house with enemies and a vat on its roof, behind concrete parapets, that eats its way in. Four scenes from it for the screenshots and the benchmark, and a tour (`tools/tours/LEVEL12.TXT`) for its video.

### Changed
- Water's drawing: each look's pattern is made once, not row by row each time it's drawn.

### Speed
- At 386 speed in DOSBox-X, the ten benchmark scenes cost what they did (within 0.1 ms). In a level without acid, water doesn't look for it: the dam bursting is 28.1 ms a frame (28.4 before). The acid deck, acid's busiest, 23.2.

## [0.23.0-alpha.4] - 2026-12-03

Water, faster on a 386.

### Changed
- **Water moves only in the blocks where it's moving** (8 by 8 tiles), not in a rectangle round all of it: a draining reservoir's still water isn't swept every update. A full cell with nowhere to go is passed over at once, and only the cells that changed are looked at again for how they're drawn. Water now and then moves a cell differently at a block's edge than it did, so level 11's tour was tuned again (it waits, out of sight, for the brute to drown).
- **The sheet is drawn again in runs of rows,** a box round each run's marked tiles, not one box round every marked tile in a screenful: a valley's water rising and a reservoir's falling no longer redraw all the still water between.
- **A note's size is measured once,** as the level is read, not each time it's drawn; and **a letter wholly off the screen** (or outside the part being drawn again) is skipped, not tried a pixel at a time.

### Speed
- At 386 speed in DOSBox-X, the dam bursting: 31.4 ms a frame to 28.4 (its logic 5.4 to 5.1, its sheet 9.3 to 6.6); the frame the blast goes off in, its sheet 15.8 ms to 10.9. The ten benchmark scenes cost what they did, or a little less (the walker 32.3 to 31.9, the jetpack 22.9 to 22.3).

## [0.23.0-alpha.3] - 2026-12-03

The third of the player's ideas: water, with a test sheet to play with it.

### Added
- **Water:** an amount in each tile of air. It falls, and levels out along whatever it rests on, as far as it's lower by more than a little; a film on a floor dries. It only moves where it's moving: a pool that's found its level costs nothing until a tile beside it goes. No pressure: it doesn't climb a U-bend, and a wall of it slumps as a slope that flattens rather than a wave.
- **What it does:** it puts out fire in it and beside it, and the flamer's flames go out in it in a puff of steam. It pushes gas up out of itself. It slows you to half speed; with your middle under, you sink slowly and hold jump to swim up, and at the surface jump takes you out. Your head under, you hold your breath for 6 seconds (AIR, over you, light red in the last two), then drown, 8 every 20 ticks. Enemies don't swim, and drown. The way it flows pushes what's standing or swimming in it, so a wave carries grunts along. A charge of TNT in it slows and sinks.
- **Drawn as in a section:** a light cyan line at its surface and short dashes below, kept in the sheet like a tile, and over the deepest water on the screen the water-level mark, a triangle point down, with its depth.
- **In a level file:** `~` in the main layer is a tile full of water; `@TAP x y` pours water in, all the time; `@DRAIN x y` takes away what reaches it.
- **Level 11, the waterworks** (`tools/levelgen/level11.py`), water's test sheet: a deep pool with grenades at its bottom; a wooden hut, the flamer, and a tank of water over the hut; the flush, a tank of glass on a plinth whose water carries the grunts in front of it into a pit, where they drown, and a door in its back for TNT; a flooded cistern with a wooden floor over a drain, and the Retrieve mission's key at its bottom; and a brick dam holding a reservoir over a valley with enemies in it, to blow from a hill and swim across after. Five scenes from it for the screenshots and the benchmark, and a tour (`tools/tours/LEVEL11.TXT`) for its video.

### Speed
- At 386 speed in DOSBox-X, the ten benchmark scenes are unchanged (within 0.1 ms): levels without water never ask about it. The dam bursting averages 31.4 ms a frame. Water is kept in its own array beside the map: as a byte in each cell, it made the cell 8 bytes rather than 7, and that alone made every scene 1-2% slower.

## [0.23.0-alpha.2] - 2026-12-03

The second of the player's ideas: TNT, with a test sheet where it's the only weapon.

### Added
- **TNT** (weapon 8). Fire throws a charge in a short arc (aim down to drop it at your feet). It sticks to the first thing it touches, floor, wall or ceiling, falls again if that goes, and goes off three seconds later in a blast of 40 px, 600 at the centre: brick and wood go for most of that, stone and steel only beside it, concrete never. Beside each charge, its seconds counting down; round it, the reach of its blast, flashing light red in the last second: outside it you're safe. A blast sets off the charges it reaches a moment later, the nearer the sooner, so a row of them goes off one after another; a bullet sets one off at once. Six can be out at a time. A pickup is 5 charges.
- **The aim line** with TNT in hand is the arc a charge will fly, to where it will stick, with the reach of its blast drawn there.
- **`@WEAPONS ONLY TNT`** in a level's header: that weapon, by name, is the only one, not even the pistol, and it never runs out. `8` in a level file is always TNT.
- **Level 10, the blasting range** (`tools/levelgen/level10.py`), TNT's test sheet, with TNT the only weapon: a brick wall to bring down from its foot, a stone wall that takes a row of charges, grunts behind cover to throw over, a steel deck on a single stone pillar, a gas store, a concrete bunker to get onto, blow a way into through its steel roof and out through its door, and a chimney to fell. Four scenes from it for the screenshots and the benchmark, and a tour of it (`tools/tours/LEVEL10.TXT`) for its video.
- A sound for a fuse lit.

### Changed
- `gfx_circle` tests each point inline when the circle is partly off the screen, rather than calling `gfx_pixel` for it.
- CLAUDE.md: every feature pays its way on a 386 (bench before and after, a scene of its own at its busiest, profiled).

### Speed
- At 386 speed in DOSBox-X, the ten benchmark scenes are unchanged (within 0.1 ms). TNT's own: three charges against stone, 18.3 ms a frame on average; the chimney coming down, 25.7; the frame a big blast goes off in, about 90-100 ms.

## [0.23.0-alpha.1] - 2026-12-03

The first of the ideas from a player's feedback (roadmap, "Weapons"): a laser, and mirrors to turn it, with a test sheet to play with them.

### Added
- **The laser** (weapon 7). Held, it's a beam, there at once from the muzzle to whatever stops it, its charge running down a tick at a time (a pickup is 3 seconds of it): high power, little of it. It cuts anything but bedrock, by time rather than damage: a tile goes when the beam has been on it for its material's `cut` ticks (a new column in `materials[]`), wood in a moment, steel in a second, concrete in two, with its cracks and the aim line's label showing the cut go in. A door's tiles share the cut, as they share a bullet's damage, and the door bursts when it's through. It goes through glass, lights the gas it passes through, and on a body does 2 a tick, with a bullet's chance each tick of taking a limb off. Drawn in yellow, with a flare where it ends.
- **Mirrors:** `/` and `\` turn the beam as a mirror at 45 degrees would, and `M`, a flat mirror, sends it back off whichever face it meets, up to eight turns. The laser never hurts them; a bullet or a blast breaks them.
- **The aim line** with the laser in hand is the beam's path, dashed, turns and all, so you can see where the mirrors will send it before you fire.
- **Level 9, the optics lab** (`tools/levelgen/level9.py`): a test sheet for the laser. The first half teaches, a lesson each: samples of each material to cut, a mirror course that takes the beam over a wall into a gas store, and a trooper behind thick glass in front of a wall of flat mirror. The second half puts them together: a bank shot off a mirrored ceiling onto enemies behind a wall too high to jump; a vault of concrete with a steel roof, a window to shoot its guard through, and the prism inside (the Retrieve mission's item); and a wooden watchtower to bring down by cutting its legs. Seven scenes from it for the screenshots, and a tour of it (`tools/tours/LEVEL9.TXT`) for its video.
- `7` in a level file is always the laser. It isn't one of the five weapons chosen at random each game, so every level there was plays as it did.
- A sound for the laser.

## [0.22.5] - 2026-12-02

**Much faster on a 386.** On the owner's real 386, every benchmark scene takes 26-39% less time a frame than 0.20, and gas burning's worst frame less than half (271 ms to 130); most quiet scenes now draw 26-33 frames a second, where they drew 17-20.

With thanks to **Vetz** on VOGONS (retrogcom on GitHub), whose [pull request](https://github.com/MaverickUK/Blueprint/pull/1), measured on his 486DLC, showed what was possible and where to look. The ideas were his; they were written again here for Blueprint's own ways: one renderer, the gameplay numbers kept in their tables, and everything checked against the C.

This release is 0.22.0 to 0.22.4 below, together:

- **Frames are drawn in the EGA's own format,** its four planes, 8 pixels to a word, fixed to the world: nothing is converted on the way to the screen, and only the plane bytes that changed are written to the card. One renderer for everything, which the host build draws through too, so its screenshots test it. The palette is rearranged so the commonest changes touch the fewest planes, and the HUD isn't sent again while it's the same.
- **Assembly** for sending frames and for the particles' commonest step and drawing, with gravity, drag and each kind's look still in particle.c's tables, and the structs the assembly assumes checked as the C compiles.
- **After a break, the structure is repaired, not searched again:** only what depended on the broken tiles is worked out again (`/CHECKREACH` checks it against the whole search). This is where gas burning's and the office's worst frames went.
- **Cheaper, finding exactly the same:** the dimensions (their edges kept as bits), which tiles are solid (a grid kept with the map), the aim line, the hit tests, labels, gas, flames, hatching, circles, thick lines, the title block.
- **Needs an EGA with 256 KB** (or any VGA).
- **Fixed:** the DOS build and the host build now play and draw exactly the same (`make dosshots` matches `make shots` again): C leaves the order of a call's arguments open, and Watcom and clang handed the same random numbers to different arguments.
- **Added:** `/PROFILE` and `tools/profile.sh`, which say where the time goes function by function, on DOSBox-X or a real PC.

### Changed (since 0.22.4)

- **The particles' drag tables and the gas blasts' kept damage are gone again:** on the real 386 they made no difference (every scene within ±1.6%), so they were code for nothing. The damage-over-armour table and the damage stage by comparisons stay.

## [0.22.4] - 2026-12-02

The 0.22 releases are much faster on a 386: on the owner's real 386, 26-39% less time a frame than 0.20, and gas burning's worst frame under half (271 ms to 130). With thanks to **Vetz** on VOGONS (retrogcom on GitHub), whose [pull request](https://github.com/MaverickUK/Blueprint/pull/1), measured on his 486DLC, showed what was possible and where: drawing in the EGA's planes, sending only the plane bytes that change, assembly for the particles, a repair of the structure instead of a search, and the tables and caches here. They were written again for Blueprint's own ways (one renderer, the gameplay numbers in their tables, everything checked against the C), but the ideas, and the push, were his.

### Changed

- **Each kind of particle's drag is a table** (built from `ptypes[]` with C's own divide; the rare faster particle is still multiplied): no `imul`s in the particles' commonest step.
- **A gas blast's damage to the tiles round it is kept** for its radius and damage: a blast centred on a tile does the same to each tile every time, so the square roots and divides are done once.
- **Damage over armour is a table** (`armoured[]`, from `materials[]`), not a divide for every tile a blast or a bullet reaches.
- **A tile's damage stage** is two comparisons, not a divide.

All four give the same results exactly; they save clocks a real 386 pays and DOSBox-X doesn't count, so they show nothing there.

## [0.22.3] - 2026-12-02

### Changed

- **Which tiles are solid is a grid of bytes,** kept in step with the map (`world_solid_at`): one look, for the particles' assembly and every `world_solid` in the C, which is now inline.
- **The dimensions' edges are kept as bits** along rows and down columns, set where a tile's edges change, so finding the dimensions after a break passes 32 tiles at a time where there are none.
- `/CHECKCELLS` checks both against the map every frame. 1-6% less time a frame at 386 speed in DOSBox-X than 0.22.2; the climb's worst frame 45 ms to 37, gas burning's 77 to 72.

## [0.22.2] - 2026-12-02

### Changed

- **The structure is repaired, not searched again, after a break.** Only the tiles whose way to support went through what changed are worked out again, from the tiles round them; the rest stand as they were. The same reaches as the whole search, exactly: `/CHECKREACH` runs both after every break and counts where they differ, and every tour and scene counts 0. Over the tours a repair is 1 to 154 tiles, against thousands. Gas burning's worst frame 103 ms to 77 at 386 speed in DOSBox-X (its logic 130 ms on the real 386, before), the office's 58 to 50.

### Added

- **`/CHECKREACH`.**
- **The real 386's results for 0.22.1** in design.md: 22-37% less time a frame than 0.20.0-alpha.9, and twice DOSBox-X's 386DX-33 in every scene.

## [0.22.1] - 2026-12-02

Faster again: 25-43% less time a frame than 0.20.1 in every benchmark scene at 386 speed in DOSBox-X (0.22.0: 18-36%).

### Changed

- **Marks in blocks of 32 pixels** (11 bits a line), not single words, with each mask's runs of words in a table made once: putting back and comparing find their words without looking for bits one by one.
- **Particles' marks without `bts`,** slow on a 386: a bit from a table, ORed in.
- **Smoke and fire stopped at a wall** are handled in particles.asm, not handed to the C every tick; fire tries the wall, and lights gas, through the same C functions as the C, at the same point.
- **Flames** are drawn as two patterns, a word a row, with their random numbers drawn in the same order.
- **`rnd()` and `vrnd()` are inline,** defined once in common.h: no call for each of the hundreds a tick.

## [0.22.0] - 2026-12-02

Faster, by drawing in the EGA's own format: 18-36% less time a frame in every benchmark scene at 386 speed in DOSBox-X, which counts instructions and so undersells it (no multiplies or divides left in the drawing, no conversion, fewer writes to the card). From the ideas in [pull request 1](https://github.com/MaverickUK/Blueprint/pull/1) by Vetz (retrogcom on GitHub, Vetz on VOGONS), written again to keep one renderer and the gameplay numbers in their tables. (0.21.0 is the levels at other scales, on its own branch.)

### Changed

- **Needs an EGA with 256 KB** (or any VGA). The 64 KB and 128 KB ways of sending frames are gone, and `/NOSCROLL` with them.
- **Frames are drawn in the EGA's four planes,** 8 pixels to a 32-bit word, fixed to the world, so nothing is converted on the way to the screen and the level's sheet copies in whole words. One renderer for the register, the settings and the levels; the host build draws through it too, and unpacks frames only for screenshots. `gfx_fb` is gone: `gfx_frame` and `gfx_pan`.
- **What changed is kept by the word and the line,** not 8 x 8 cells, and only the plane bytes that differ are written, a plane at a time.
- **The palette is rearranged** so the paper is pattern 0 and the commonest colours one or two planes each: a spark on the paper changes two planes, not four. The colours on the screen are the same.
- **The HUD is a band:** not put back from the sheet, drawn again or compared, while it's the same picture.
- **Assembly:** `planar.asm` (putting back, comparing, sending; it replaces `planes.asm`) and `particles.asm` (the particles' commonest step and drawing). Gravity, drag and each kind's look still come from particle.c's tables; the structs the assembly assumes are checked as the C compiles.
- **Cheaper, finding the same:** the structure's search after a break, the dimensions' edges, the aim line (a tile at a time), the hit tests (only as far as there have been bodies), the gas drift (tables for its divides), labels (in one pass, from ready glyph masks), hatching, circles, thick lines, the balloons' discs, the title block (kept as a picture), tiles (packed once).

### Fixed

- **`make dosshots` matches `make shots`,** in every scene, and the tours play the same in DOS as on the host. C leaves the order of a call's arguments open, and Watcom and clang handed the same random numbers to different arguments; now no expression draws two (57 statements changed, the host's game unchanged).

### Added

- **`/PROFILE=F.BIN`** (DOS) and `tools/profile.sh n`: where a benchmark scene's time goes, function by function.

## [0.20.1] - 2026-12-01

### Fixed

- **The Sound Blaster froze the PC under SBEMU and VSBHDA,** the emulators for newer machines. They need the HDPMI32i DPMI host, which runs interrupts on a stack of its own, and the mixer, called from the Blaster's interrupt, read and wrote the wrong memory on it. It now runs on a stack of the game's own. Reproduced and checked in DOSBox-X under JEMM386 NOVCPI and HDPMI32i.
- **A Sound Blaster 1.x** (or an emulated one) was taken for one the game can play through, and stayed silent. The DSP's version is now asked; below 2.0, the game uses the speaker.

### Added

- [Playing](docs/playing.md#sound-on-a-newer-pc): how to get sound from SBEMU or VSBHDA. The game's DOS extender, DOS/32A, uses VCPI if it can, and the emulators can't see a program that does, so JEMM's NOVCPI option has to be set before the game runs.

## [0.20.0] - 2026-11-30

The `perf/386` and `feature/fortress` branches, merged: the nine alphas below, together.

- **The trooper and level 8, the fortress** (alpha.7): a new enemy with a machine gun, a shield it keeps up between bursts, and grenades it lobs over cover; and a fortress of concrete (`R`, which nothing breaks) with cover for both sides, a gate to shoot down, a keep and an armoury.
- **The level register scrolls** (alpha.8, alpha.9): eight sheets at a time, up to `LEVEL99.TXT`; the wheel moves through them too.
- **Faster on a 386** (alpha.1 to alpha.6): a changed tile no longer redraws a screenful of the sheet; fire, gas and belts are looked for only where they can be; the notes, the check for what's still held up, the particles and choosing the cells to send, all cheaper. On the owner's real 386, every scene 13-19% faster than 0.19.0 (level 1's start from 60.8 ms a frame to 49.4, the office from 66.3 to 53.9), and the worst frames up to a quarter shorter (gas burning from 344.5 ms to 271.0).
- **Fixed:** burning wood didn't show itself charring (alpha.1).

## [0.20.0-alpha.9] - 2026-11-30

### Changed

- **The level register scrolls:** it shows eight sheets at a time, and the table follows the one chosen; with more than eight, the column heads say which (`( 9 TO 16 OF 20 )`). The mouse wheel moves through them too. It reads `LEVEL1.TXT` to `LEVEL99.TXT`, not just to 9. The rows are 10 pixels again.

## [0.20.0-alpha.8] - 2026-11-30

### Fixed

- **The level register with eight levels:** the mission and settings ran into the notes at the foot of the sheet. The heading sits closer under the title, the table starts higher and its rows are 9 pixels, not 10: nine levels, the mission and the settings fit, as the register reads up to nine.

## [0.20.0-alpha.7] - 2026-11-30

The trooper, and a fortress for it, on the `feature/fortress` branch.

### Added

- **The trooper** (`t` in a level): a machine gun, a shield and grenades. It holds its post rather than patrolling. In the open it keeps its shield up towards you between bursts of four, so you shoot when it lowers it, or get a grenade or a rocket round it; behind low cover it ducks and comes up to shoot, as grunts do, and doesn't waste shots on the wall. When you go to ground behind cover, it lobs a grenade over at where it last saw you (and now and then anyway), flown through first so it only throws one that will get there; its grenades do 40 against the player's 130, with a fuse long enough to move. Its numbers are a row in `kinds[]`, with new columns for bursts and grenades (design.md, "Bodies and dismemberment").
- **Concrete** (`R`): nothing breaks it, and it spans as far as anything can, hatched with dots and the little triangles of its stones.
- **Level 8, the fortress** (`tools/levelgen/level8.py`): an approach with low concrete blocks, a dry moat, a curtain wall with a gate and a crenellated wall walk, a courtyard with a wooden barracks, a fuel store whose cover is gas canisters and a firing step, and a keep of two storeys and a roof, with an armoury behind a steel shutter only a blast opens, and a hatch to the roof. Almost all of it is concrete; cover everywhere, for both sides. Three notes on the drawing; reach the keep's roof, or bring back the fortress plans. A tour plays it through to the last trooper (`tools/tours/LEVEL8.TXT`), and two scripted scenes show it (`fortress` 37, `trooper` 38).
- `tools/check_levels.py` knows troopers and concrete; levels.md says how to build a wall over a passage so it stands (the gate is a tile shorter than its passage, so the wall is joined to nothing and fixed as built).

### Changed

- Every level, scene and tour before this plays exactly as it did: only troopers take the new random numbers.

## [0.20.0-alpha.6] - 2026-11-30

### Faster

- **Choosing which cells to send,** the biggest part of drawing on a 386 by then (6-8 ms a frame in DOSBox-X at 386 speed): measured first, it was the comparison (about 3 ms, with 170-320 cells flagged and 40-170 of them differing), the runs (2) and, with the camera moving, merging the old frame's marks (3.3). Most of the screen's 1,000 cells are neither drawn on nor owed, so `compare_cells` (planes.asm) looks at their flags four at a time and passes four 0s in one step, and the runs step past unsent cells four at a time; and the old marks are ORed in shifted, a row at a time (`merge_moved`), rather than as a clipped rectangle for each. Choosing the cells 22-30% cheaper, every frame 4-7% (level 1's start from 26.9 ms a frame to 25.5, the jetpack from 35.9 to 33.3). The same cells: `merge_moved` gives the same flags as before for every move from -20 to 20 pixels each way, the DOS screenshots match the host's, and every tour on DOS reads back as drawn (`/CHECKSCREEN`).

## [0.20.0-alpha.5] - 2026-11-30

### Faster

- **Particles:** measured first, in gas burning at 386 speed: 7.0 ms a tick moving them and 7.3 drawing them, with 600-800 about. A particle asks whether there's a wall where it's going with `WORLD_SOLID_PX` (world.h), inline, from a table of which materials are solid (`world_solid` uses the table too), rather than a call that looks in the materials; and on the screen, its pixels are written and their cells marked directly, rather than through `gfx_pixel`'s call and clipping. Gas burning from 64.2 ms a frame to 62.3; the rest, with few particles, a little. The same game and the same pixels.

## [0.20.0-alpha.4] - 2026-11-30

### Faster

- **The check for what's still held up, after something breaks,** is the biggest hitch the logic has: a search over the whole level, 40-55 ms on a 386. Leaner now, with the same results in the same order: whether a material bears load is a table; the bedrock and anchors it starts from are listed when the level's reset rather than found by a scan each time; the scan for tiles losing their allowance looks only in a box round the weak zone; and the scan for what's out of reach is skipped when everything was reached. In DOSBox-X at 386 speed, the worst frame of gas burning from 150 ms to 133 (its logic 69 to 55), the walker's from 125 to 117. Every tour plays out as before.

## [0.20.0-alpha.3] - 2026-11-30

### Faster

- **The notes, a little:** dimension lines keep their text from when they were chosen, rather than writing it with `sprintf` every frame; numbers in balloons, the parts list, the walker's tag and elsewhere are written by `int_text` (common.h), not `sprintf`; and the aim line works out the walker's box once a frame, asking about its parts only inside it, and steps along by adding rather than multiplying. In DOSBox-X at 386 speed, 0.5-1.5 ms a frame (the walker from 48.7 ms to 47.2). The notes were measured part by part first: the level's own notes cost nothing (they're in the sheet); the aim line (1-3 ms, 7 with the walker), the dimension lines (1-4) and the tags (1-2) are what's left. The drawing is the same, pixel for pixel.

## [0.20.0-alpha.2] - 2026-11-30

### Faster

- **What changes on the tiles is looked for only where it can be.** Fire, gas, creaking and belts were looked for on every tile on the screen, every frame, about a thousand: now only in the part where world_update knows there's fire or gas, round the creaking tiles, and where the belts are. With none on the screen, no tiles are looked at. In DOSBox-X at 386 speed, 3-4.5 ms off every frame: level 1's start from 32.1 ms a frame to 27.6, the office from 33.0 to 28.3, gas burning from 69.8 to 65.9. The drawing is the same, pixel for pixel.

## [0.20.0-alpha.1] - 2026-11-30

Speed on a 386, on the `perf/386` branch, a step at a time. First: the worst frames, measured, and the biggest that wasn't explosions.

### Faster

- **A tile that changes no longer redraws a screenful of background.** The sheet (the level's kept background) was drawn again a whole screenful at a time for any tile that changed in it: paper, back walls, every tile, captions, notes and furniture, tens of milliseconds on a 386 for one cracked brick. Now only the changed tiles and a tile round them are drawn: the drawing skips what lies outside the part that's needed (`gfx_need_x0` and so on, gfx.h). In DOSBox-X at 386 speed the office's worst frame spent 56 ms on it, the rig's 41; now 4.

### Fixed

- Burning wood didn't show itself charring: the fire took its hit points without telling the sheet, so a plank kept its whole look until something else nearby changed. (Found by the new check below.)

### Added

- The bench breaks down each scene's worst frame as it does the average, with the tick it came on and how many particles and gibs there were.
- `/CHECKCELLS` also draws each screenful the sheet changed in again whole, and counts the tiles that don't match: a tile changed without the sheet being told, or one the needed part left out. All scenes and tours: 0.

## [0.19.0] - 2026-11-30

### Changed

- **The shield faces the way you aim,** not the way you face: a plate square to the aim, swinging round your shoulder from ahead of you to over your head or under your feet. Held up, it keeps a collapsing roof off you: a falling block shatters on it and takes half its damage from the shield's strength, not you. A blast is the shield's when it's beyond the plate's line.
- **The grenade jump:** a blast taken on the shield pushes you 1.5 times as hard as it would have (the plate catches it like a sail), so with the shield under you over a grenade, you go up about twice as high as a jump, for some of the shield and none of your health. A new scripted scene, `shield-jump` (35), shows it.
- Bullets and flames on the shield push you as before: half across, a quarter up or down.
- Level 1's note 17 says so; level 3's tour ducks behind its shield, to play out as it did.

### Faster (the last of the Keen work, step 4)

- **A page that scrolls to the end of its part of video memory is moved back,** within video memory, four planes at a time with the EGA's latches, instead of being sent whole.
- **A tile that breaks while the camera moves** costs only its own cells: each frame is owed the change where it was on that frame's screen. It used to cost a whole frame on every page.
- **Screen shake stays on the level:** near a wall it only moves away from it. Off the level there's no sheet, so every shaken frame there was sent whole.
- Together: over each tour, every level now sends a frame whole only three times, for each page's first (the walker's scene went from 38 to 3; its worst frame at 386 speed from 167 ms to 142, the grenade jump's from 117 to 83).

### Added

- `BLUEPRT /CHECKSCREEN` (DOS): reads each page back from the EGA after sending it and counts frames that don't match what was drawn, and how many were sent whole or moved.
- The benchmark says, for each scene, the frames sent whole, the pages moved, and its worst frame; and has a tenth scene, `climb` (36): up the office block on the jetpack and down again.

## [0.18.1] - 2026-11-30

### Added

- **The mouse wheel changes weapon:** towards you the next one you have shots for, away the one before. The DOS mouse interface has no wheel; this uses the CuteMouse driver's "Wheel API" (INT 33h AX=11h, then the wheel's turn in BH), which DOSBox-X's own driver has too. With a driver without it, such as MS-DOS's `MOUSE.COM`, nothing changes. On leaving, the game says whether the driver has a wheel. DOSBox-X turns the wheel into arrow keys (jump and duck) unless `mouse_wheel_key=0`; `tools/run.sh` sets it.

## [0.18.0] - 2026-11-30

The `perf/keen-scrolling` branch, merged: the five alphas below, together.

- **Faster on a 386:** frames are drawn and sent a cell at a time, only the cells that changed (alpha.1); hardware scrolling on an EGA with 256 KB or any VGA, so a moving camera sends only what's new (alpha.2); the HUD kept as pixels (alpha.3); furniture in the background sheet, and the cells compared in assembler (alpha.4). On the owner's real 386, the jetpack climb went from 101.8 ms a frame to 80.3 at alpha.3; DOSBox-X at 386 speed puts alpha.4 at or better than 0.17.3 in every furnished level.
- **Level 1 is a guided course,** with notes on the drawing (`@NOTE`) and the weapons handed out in order (`@WEAPONS FIXED`); the old first level is kept as `SCENES.TXT` for the scenes and the benchmark (alpha.5).
- **Fixed:** standing against a door or a pane, you could shoot through it (alpha.5).

## [0.18.0-alpha.5] - 2026-11-30

### Changed

- **Level 1 is a guided course.** The test range teaches the game a lesson at a time, each with a numbered note on the drawing and an obstacle that needs it: jump, duck, glass (thin, double, thick), wood, brick with the shotgun, a door with the machine gun, a wooden bridge longer than its span, the flamer, gas, the jetpack up a tower to the rockets, then down a shaft to a tunnel back underneath: a steel bulkhead, grenades, aluminium and frames, health and the shield. Enemies only at the end, behind a door: four grunts behind low walls and a brute. Up a shaft through a wooden hatch to the start. Made by `tools/levelgen/level1.py`; its tour (`tools/tours/LEVEL1.TXT`) finishes it in every mission, on only what it hands out.
- The old first level is kept as `levels/SCENES.TXT`, off the register, for the scripted scenes and the benchmark, which load it now: their pictures and timings are as before, and still compare with earlier versions.

### Added

- `@NOTE x y ax ay TEXT` in a level: a note on the drawing, lines split by `|`, a white heading, and a leader line to what it's about. Drawn into the sheet, so free a frame.
- `@WEAPONS FIXED` in a level: each weapon spot holds the weapon its digit names, rather than one chosen at random.

### Fixed

- Standing against a door or a pane, you could shoot straight through it: a shot starts at the muzzle, which reaches past the body by more than a tile, so it started on the far side. Now, with anything solid between the shoulder and the muzzle, it starts just short of that and hits it. The machine gun went through a single pane or door from up to 3 pixels away. Enemies get the same.

## [0.18.0-alpha.4] - 2026-11-30

### Changed

- **Furniture is in the sheet.** It was drawn every frame; now it's drawn into the level's unchanging layer, over the tiles, as it looks now, and only its fire is drawn each frame. When a piece breaks, or gets badly damaged and fainter, its tiles are marked and the sheet drawn again there. Fire, gas and creaking tiles now draw over furniture rather than under it; no scene shows the difference.
- **The cells are compared in assembler** (`compare_cells` in `planes.asm`): 16 compares a cell written out, for all 1,000 cells in one call, each flagged not to send, to compare, or to send. Watcom's C ran out of registers and reloaded its loop from the stack.

### Measured

- On the real 386, alpha.3 against 0.17.3: the jetpack climb, camera moving, 101.8 ms a frame to 80.3 (scrolling off and on); still scenes from 2% faster to 10% slower, choosing the cells costing 15-18 ms against the old comparison's 12. Now in design.md, Speed.
- DOSBox-X, 386DX-33, alpha.3 to alpha.4: the office 40.7 ms a frame to 33.3, the jumbo's cabin 37.1 to 33.2, the rig 40.3 to 35.4, level 1's start 33.6 to 32.0.

## [0.18.0-alpha.3] - 2026-11-29

### Changed

- The HUD's bar is kept as pixels, with everything it shows (health and its blink, the shield and its flash, the fuel and whether the jetpack is lit, the weapon in hand, the shots of each), and drawn again only when one of those changes. Drawing it a pixel at a time cost about 3.5 ms a frame on a 386; now it's a copy of 2,880 bytes. It looks exactly as before.

### Measured

- Timed part by part in DOSBox-X at 386 speed, the annotations cost: the HUD 3.5 ms in every scene; the aim line 1-3 ms, 7 ms with the walker (it tests the walker's parts at every step along it); the dimensions 1-4 ms; the tags up to 2 ms; the walker's own labels 4.7 ms.
- DOSBox-X, 386DX-33: level 1's start 36.7 ms a frame to 33.6, the office 43.5 to 40.7, the jetpack climb 40.8.

## [0.18.0-alpha.2] - 2026-11-29

Hardware scrolling, on the `perf/keen-scrolling` branch: with the camera moving, only what's new is sent to the EGA.

### Added

- **Hardware scrolling** on an EGA with 256 KB, or any VGA (design.md, "Hardware scrolling"). Lines of video memory are 42 bytes (the CRT controller's Offset register); each page has an origin that moves with the camera, a line or a byte at a time, and the pel panning shifts the picture the last 0-7 pixels. When the camera moves, only the new lines, the edge bytes, and the cells drawn on that differ from the old frame where that part of the world was are sent. Each page has a third of video memory to wander in; at its end, or after a jump, the frame is sent whole from the middle again.
- `BLUEPRT /NOSCROLL` sends frames without it, on any card. `BLUEPRT /BENCH` says which it used, and times a ninth scene, the jetpack climb, with the camera moving.

### Changed

- The frame buffers have 8 bytes spare at each end, and `planes.asm` writes planes 8,400 bytes apart (42 x 200).
- Choosing the cells to send is cheaper: the cell compare is written out with no loop or call, and runs are built from the cells in one pass.

### Measured

- 86Box, 386DX-33 with an IBM EGA, against 0.17.3: the jetpack climb, camera moving, 48.5 ms a frame to 39.8 (20 to 25 fps): converting 9.4 to 2.4 ms, sending 15.2 to 4.7. The still scenes from 4% faster (level 1's start) to 10% slower (gas burning): choosing the cells costs more than the comparison it replaced.
- DOS frames read back from the EGA match the host's in all 35 scenes, and at 24 moments in the middle of scenes where the camera moves. Watched in DOSBox-X through level 2's tour, without a glitch.

## [0.18.0-alpha.1] - 2026-11-29

The first step towards Keen-style hardware scrolling, on the `perf/keen-scrolling` branch: frames are drawn and sent a cell at a time.

### Changed

- **Cells** (`src/screen.c`): the screen is 40 x 25 cells of 8 x 8 pixels, a byte wide in each EGA plane. Every drawing call in `gfx.c` marks the cells it draws on, so nothing that draws has to remember to.
- **A frame begins as its buffer's last frame.** The four frame buffers moved from `plat_dos.c` to `screen.c`, each with its books: the cells drawn on, the cells whose sheet changed since (a tile broke), and its camera. With the camera still, only those cells are copied back from the sheet, not all 64,000 bytes. The sheet's own redrawing goes into a scratch screen.
- **Only cells that can have changed are compared** with what the page shows, and only those that differ are converted and sent. The strip comparison (`first_diff`) is gone.
- `BLUEPRT /BENCH`: *compare* is now *cells*: choosing and comparing them.

### Added

- `BLUEPRT /CHECKCELLS` checks the marking: after every frame, it counts the cells that differ from the sheet without being marked (each would be a ghost on the screen). Every scene and tour counts 0.

### Measured

- 86Box, 386DX-33 with an IBM EGA, still cameras: 6–7% faster at level 1's start and door, 2–11% slower in the other six scenes. Sending and converting are cheaper; marking and the books cost about 2 ms a frame. DOSBox-X: about 10% slower. Worth it as the ground for hardware scrolling; to be measured on a real 386.

## [0.17.3] - 2026-11-29

### Changed

- `BLUEPRT /BENCH` says where each frame's time goes, in milliseconds a frame, timed with the PIT (`plat_clock`) rather than the 70 Hz ticks: logic; drawing as sheet, world, actors and notes; and sending to the EGA as compare, convert, wait and send. Two lines a scene, under 80 columns. The sections are `PROF_` in `src/plat.h`, marked with `prof_mark`, which does nothing outside the benchmark.

### Added

- docs/design.md, Speed: the first measurements in 86Box (a 386DX-33 with an IBM EGA) and on a real 386, against DOSBox-X.

## [0.17.2] - 2026-11-29

### Fixed

- F1's frame counter counts by the real clock, and shows the game's speed (`FPS 9  SPEED 55%`). It counted frames per second of game time, and a machine too slow for the game slows it down (at most 4 ticks a frame), so it never showed below 17, however slow the machine.

## [0.17.1] - 2026-11-29

### Fixed

- `BLUEPRT.EXE` runs by itself. The DOS/32A extender is now bound into it (`system dos32a`), where before its stub looked for DOS/4GW and stopped with "Can't run DOS/4G(W)" unless started as `DOS32A BLUEPRT`. `DOS32A.EXE` is no longer copied next to it, and the tools run `BLUEPRT` directly.

## [0.17.0] - 2026-11-29

The jetpack runs on fuel now, and you have to find it.

### Added

- Jetpack fuel. The tank holds 9 seconds of thrust, the new *fuel* column of `kinds[]`. The jetpack goes out when it runs dry.
- Fuel pickups (`j` in a level file): a jerrycan called out as JET FUEL, giving 3 seconds of thrust (`FUEL_PICKUP`). Every level has 4 to 7 of them, near the other pickups. `tools/check_levels.py` checks they have a floor under them.
- A fuel gauge on the HUD, left of the shield. It's yellow while the jetpack burns, light blue when a quarter or less is left, and red when empty.

### Changed

- Outside free play you start with no fuel. Like your shots, what you have stays yours when you die. In free play the fuel never runs out, there are no fuel pickups, and there's no gauge, so the scripted scenes and tours play as before.
- On the HUD, the shots left of the weapon in hand are white, apart from its yellow number and name.
- The register's notes for free play and clear the sheet mention fuel.

## [0.16.0] - 2026-11-29

An abandoned factory, drawing twice as fast or more with the camera still, and settings to trade looks for speed.

### Added

- Level 7, an abandoned factory:
  - **The press line:** a conveyor carrying you under three presses, with a rotten catwalk above it.
  - **The boiler room:** leaking pipes fill it with gas.
  - **The furnace room** is next door, behind a door.
  - **The loading bay and the control room** are at the far end.
  - Steel frames by every doorway hold the walls up.
- Machinery (`src/machine.c`), from new lines in the level file:
  - **Presses** (`@PRESS`) slam down on a cycle, flashing red first, and crush whatever's under them.
  - **Broken pipes** (`@LEAK`) let gas out all the time.
  - **Furnaces** (`@FURNACE`) are always on fire.
- Conveyor belts (`<` and `>`), which carry whoever stands on them.
- Two new background drawings: a cog (`Q`) and a hook on a chain (`Y`).
- A tour of the factory, and scripted scenes of it (33, 34).
- Settings, on a sheet of their own off the register (the SETTINGS row), kept in `BLUEPRT.CFG`:
  - **Sound:** moved here from the register.
  - **Detail:** full; essential (the aim, tags, warnings and the walker's numbered parts, without dimension lines or the parts list); off (the aim line only).
  - **Screen:** full, or a letterbox: bands at the top (the HUD) and foot (the sheet's title) that don't scroll, so less goes to the EGA while you move.
  - **Particles:** all, or half drawn.
  - **Defaults:** a 386 (told from a 486 by the alignment-check flag) starts with essential detail, the letterbox and half the particles; anything faster, full.
  - **Command line:** `/DETAIL=`, `/LETTERBOX` and `/HALF` set them for one run. The scripted scenes, tours and benchmark don't read `BLUEPRT.CFG`.
- `BLUEPRT /BENCH=n` times one scripted scene, and `/MENU=SETTINGS` draws the settings sheet.

### Changed

- Faster drawing: with the camera still, a 386DX-33 in DOSBox-X draws 28–31 frames a second in most levels, where it drew 9–14 (the walker 20, where it drew 9):
  - **The sheet** (`src/sheet.c`): the level's unchanging layer (paper, back walls, labels, still drawings, tiles) is drawn once as the level starts, and each frame begins as a copy of what the camera sees. Tiles that change are redrawn into it.
  - **Only what changed goes to the EGA:** each page's last frame is kept, and only the strips of 80 pixels that differ from it are converted and copied. The frames are found different with `repe cmpsd` (`first_diff` in `src/planes.asm`). When the camera has moved, the frame is sent whole without comparing. `BLUEPRT /FULL` always sends it whole, to compare.
  - **The walker's pose** (and each part's centre) is worked out once and kept until it moves, instead of again for every pixel of the aim line. Its parts list is kept as pixels until a part is hit, and enemy tags are only written again when health changes.
  - **No divides in text or dashed lines:** two divides a pixel of text, 86 clocks on a 386. Glyphs are now bit masks.
- `make bench` times a scene from every level (eight in all), once per CPU; `BENCH_ARGS=/FULL tools/bench.sh` passes it more arguments. The scripted scenes draw and show every tick, so the frame read back from the EGA checks every frame sent before it.
- `gfx_fb` is a pointer: the DOS build draws each frame into one of four buffers.
- A creaking tile shakes over the drawing of itself, so a sliver of its outline can show beside it.

### Fixed

- The register's last row (the sound) was hidden under its notes once there were seven levels. Its rows are 2 pixels closer now, so nine levels fit.
- `tools/levelgen/levels345.py` rewrote levels 3 to 5 whenever another script imported it. It now only does so when it's run.

## [0.15.0] - 2026-11-29

Ducking, for you and the grunts; and gas that chokes.

### Added

- Ducking: hold S or Down.
  - **Lower:** you're 14 pixels tall instead of 22, at a slow walk.
  - **Under things:** you can crawl under anything two tiles up, such as the block on the yacht's bridge. Underneath, you stay down, and can't jump, until you're out.
  - **Hidden:** right up against a wall a tile high, enemies can't see you or hit you, and you can't shoot over it either.
  - **Shown:** it's drawn as a squat.
  - **Tuning:** a new *crouch* speed column in `kinds[]`.
  - **Tours:** a D key, to duck.
- Grunts take cover. Fighting you with a low wall just ahead, a grunt ducks behind it, comes up to shoot, then ducks again. Hit, it ducks at once. Its timings are new *cover down* and *cover up* columns in `kinds[]`. Brutes still charge.
- Gas chokes. With your head in gas you lose health, faster the denser it is: about 15–20 from a holed canister you're standing by. It's the same for enemies.
- Gas going up kills whoever is in it, the player too.

## [0.14.0] - 2026-11-29

### Added

- Sound effects, on the PC speaker or a Sound Blaster:
  - **The sounds:** 28 of them, for weapons, impacts on each material, explosions, gas, creaking and collapsing structure, doors, glass, the jetpack, being hurt and dying, pickups, the walker, and the mission's APPROVED and REJECTED stamps.
  - **The speaker** plays one at a time, a new pitch each tick; the more important sound cuts in.
  - **The Blaster** mixes up to six, 8-bit at 11 kHz.
  - **Distance:** sounds further from the screen are quieter.
  - **Choosing:** a SOUND row on the register picks the device, starting on the Blaster if there is one.
- `tools/soundgen.py`, which makes the sounds into `data/SOUNDS.DAT` (`make sounds`), from the recipes on the sound sheet.
- The tour videos have sound: the host build records what a Blaster would play (`BP_WAV`).
- docs/roadmap.md: the performance measured, quick fixes, and settings to trade looks for speed.

### Changed

- Frames are drawn as pillars, two lines, so they can be seen.
- `make` copies all the levels into `build/`, and `SOUNDS.DAT` with them; the smoke test runs with sound.
- `tools/run.sh` gives DOSBox-X a Sound Blaster 16 and the PC speaker, and copies the sounds. On quitting, the game says which sound device it used.

## [0.13.0] - 2026-11-29

### Added

- Frames (`F`): structure you walk and shoot through. They carry load like aluminium, but bodies, bullets, gas and the aim line pass through, only a blast breaks them, and they're drawn as pillars: two lines. The jumbo and the yacht have one every 8 tiles between decks, as a fuselage's ring frames.
- The level editor in docs/roadmap.md.
- A logo: the wordmark in the game's own 3×5 font, on a drawing sheet with its title block (`docs/img/logo.svg`).

### Changed

- The README is short now: the logo, what the game is, a few screenshots, how to play and build. The detail has moved to new pages: [playing](docs/playing.md), [building](docs/building.md), [making levels](docs/levels.md) and a [gallery](docs/gallery.md).
- **Damage is local.** A broken tile weakens the structure only within 6 tiles of it. Further away, the load can go up to 4 tiles further round than it did as built before anything falls.
  - Shooting open the jumbo's door used to bring down its roof and tail. Now it only takes the door and the wall round it.
  - A rocket through the test range house's wall still brings the house down.
- Breaking glass or a door no longer weakens the structure round it.
- The jumbo's tour backs further off before it fires into the fuel canisters.

## [0.12.0] - 2026-11-28

### Added

- Missions, chosen on the register with left and right:
  - **The five:** free play (every weapon, no objective, as before), clear the sheet, against the clock, reach a place, and retrieve an item.
  - **Notes:** the objectives are the drawing's numbered notes in the bottom left, struck through when done. A place to go has a mark in the level, and an arrow at the screen's edge when it's off-screen.
  - **The end sheet:** when the notes are all done, the game stops under a sheet stamped APPROVED, showing time, kills, shots, accuracy, tiles destroyed and deaths. Enter goes on to the next sheet. Running out of time stamps it REJECTED.
- Pickups, outside free play:
  - **Weapons:** you start with the pistol, which never runs out. Each game, three of the other five weapons are chosen at random (at least one explosive) and put in the level's weapon spots ('2' to '6' in a level file).
  - **Ammo:** a pickup gives a weapon's shots, from a new *pickup* column in `weapons[]`: shotgun 10, machine gun 100, rockets 5, flamer 140, grenades 5. The HUD shows the shots left. A dry weapon drops out of the HUD and hands you back the pistol.
  - **Health and shield:** '+' gives back 35 HP, and '=' gives 50 shield strength, mending a broken shield.
  - **Leader lines:** each pickup has one with its name and amount.
- Play is seeded from the clock when a level is opened, so each game differs.
- `@REACH`, `@ITEM` and `@CLOCK` lines in the level files, and a place to reach, an item, a time limit and pickups in all six levels.
- `/MISSION=n` to play a level from the command line as a mission.
- `<` and `>` in the font. The register's row marker and the mission's arrows use them; the marker was never drawn before.
- The walker, TW-1: the first boss, a machine of six numbered parts, each with its own hit points.
  - **Its parts:** a hull, two reverse-jointed legs, a chin gun, a mortar pod and a vent. A parts list in the corner is its health, with a balloon on each part.
  - **How it moves:** it walks on two-bone legs, stepping over low cover and breaking through walls.
  - **How it fights:** the chin gun fires bursts, and the pod lobs mortars at you. After each salvo the vent opens for 2 seconds.
  - **How to beat it:** the hull is armoured until the vent is shot out, and the vent can only be hit while open. Shoot off a leg and it falls over, breaking the floor it lands on. Its numbers are in `walker_spec` and `walker_parts[]` in `src/boss.c`.
- Level 6, the walker on its own: it comes out of the test hall at the far end, over a slab with a cellar of gas canisters under it.
- The aim line names the part of the walker you're aiming at, and its hit points, or why it can't be hurt ("VENT: SHUT").
- A tour of level 6 for `tools/video.sh`, and a scripted scene of the walker (32). The tours print the boss's state each second.
- `proj_spawn` in `weapon.h`, so something that isn't a body can fire.
- The boss designs in docs/roadmap.md: the walker, REV X, engine 3, the gunship, the derrick and the crane. And a kill cam idea.

## [0.11.0] - 2026-11-28

### Added

- Tours: `BLUEPRT /LEVEL=F /TOUR=T.TXT /RECORD=R.BIN` plays a level from a script of timed inputs (`src/tour.h`), with an aim that can lock on to the nearest enemy in sight, and records every other frame. It prints the player's progress once a second, to help write one.
- `tools/video.sh`, which turns the tours in `tools/tours/` (one for each level) into MP4s in `build/video/` through ffmpeg (`tools/raw2mp4.py`).

## [0.10.0] - 2026-11-28

### Added

- The drawing register: `BLUEPRT` starts at a list of the levels, as the sheets of a drawing set (sheet, drawing number, title, scale). Choose with the arrow keys, W and S, or the mouse; open with Enter, Space or a click. Esc in a level comes back to it, and Esc there quits. `/LEVEL=` still plays one level directly.
- Level 3, a jumbo jet on the apron: airstairs to the rear door, a main deck of seats with lockers, windows and a galley, an upper deck and cockpit in the hump, and a hold of crates and fuel below.
- Level 4, a yacht at a quay: a gangway to the aft deck, the salon, the bridge (with a thick-glass windscreen), the sun deck, and cabins below the waterline.
- Level 5, an oil rig: a helideck to land on, then the main deck (accommodation, a crane, the flare boom), the production deck full of gas tanks, and the cellar deck over the sea.
- Aluminium (`A`), water (`~` in the background), and new drawings: lockers, wings and engines, landing gear, a control tower, a ship's wheel, lifebuoys, a radar mast, a crane, a flare stack, cabin windows, pipework, bracing; and seats, sofas and beds to shoot.
- `tools/check_levels.py`, which finds spawns and furniture with nothing under them, and `tools/levelgen/`, the scripts that made levels 2 to 5.
- Scripted scenes in the new levels (26 to 31), and a screenshot of the register.

### Changed

- Esc is taken as a press, not held.

### Fixed

- A level 64 tiles tall (the most there can be) lost its background layer: reading stopped at the 64th row of the map.

## [0.9.0] - 2026-11-28

### Added

- A shield: hold the right mouse button (or Left Shift) and a plate comes up in front of you. It stops bullets, flames, rockets and grenades from the front, and blasts from that side; behind it you can't fire and you walk at half speed. Its strength (100) is a bar on the right of the HUD, and each hit takes its damage off; at none it breaks for good. It doesn't recharge yet.
- A scripted scene of it: `shield` (25), in the office block, with a grunt firing at it.

## [0.8.1] - 2026-11-28

### Changed

- The office block draws faster: on a 386, 10 frames a second inside it, from 8. The back wall is three more dots a tile on the paper, not a tile drawn over it; level markers' words are made once, not every frame; level and upright lines fill as rectangles, and lines wholly on the screen skip the test at every pixel (all lines, bodies too, the same pixels as before); revision clouds' scallops are 8 strokes, not 32.
- `make bench` times the inside of the office block as well.

## [0.8.0] - 2026-11-28

### Added

- Clouds, drawn as revision clouds, drifting across the sky; a flock of birds circling; birds perched on roofs and the street that fly off when you come near or something goes bang.
- Captions on the drawing: `@LABEL x y TEXT` names a room, and `@DATUM x y NAME` is a level marker giving a floor's height above the ground, from the level's ruler.
- The office block has all of them: clouds and birds over it, every room named and numbered (RECEPTION 0.01, OPEN OFFICE 1.01...), and its floors marked GROUND to ROOF down its right side. A scripted scene of it: `facade` (24), from the roof.

## [0.7.1] - 2026-11-28

### Changed

- Unsupported tiles creak for 2.5 to 3.5 seconds before they fall, not a third to five sixths of a second: time to get out from under them. The collapse scenes run longer to match.
- Flying with the jetpack, your legs trail behind you, swept back against the way you're going.

## [0.7.0] - 2026-11-28

### Added

- Glass in three thicknesses: `|` a thin pane, `G` double glazing, `H` thick glass that takes a few shots. It's drawn as panes in the opening, upright in a window and flat in a skylight, and a pane breaks all at once: every glass tile of its kind joined to the one hit shatters.
- A background layer in the level file, after `@BACK`: the inside of buildings (a back wall), trees and lampposts outside, ceiling lights, pictures, bookcases and plants inside.
- Furniture: tables, chairs, desks and filing cabinets, in front of the back wall. It stops bullets (cover, both ways), blasts and fire break it, and the lines of its drawing fly apart when it does. The aim line names it.
- Level 2, an office block: a street with trees and lampposts, four floors of offices with windows of every thickness, glass partitions and a skylight, and a stairwell up the left end. `BLUEPRT /LEVEL=LEVEL2.TXT`, or `tools/run.sh 486dx2 LEVEL2.TXT`.
- Scripted scenes in it: `office` (19), `office-inside` (20), `window` (21), `furniture` (22), `partition` (23).

### Changed

- Glass bears no load: shooting out a window or a glass partition no longer brings down the floor above. In level 1, the stone over the glass column now stays up when the glass goes.

### Fixed

- The host build drew every tile 16 pixels wide (an `unsigned long` is 64 bits on a 64-bit host), smearing it into the next: the host's screenshots had stray lines that the game never showed. Still scenes from the host and DOSBox now match byte for byte.

## [0.6.0] - 2026-11-27

### Added

- Spans in danger: a damaged structure that's at the limit of its span is stressed, and its dimension turns yellow (it's measured however short, and shown first). Anyone standing on it, you or an enemy, is the last straw: the span creaks and falls. A cut bridge's stub drops under the grunt on it; a gas explosion that breaks part of the bridge brings the rest down under the grunts standing there. Undamaged structure is never in danger, so a level as built doesn't fall under anyone.

## [0.5.0] - 2026-11-27

### Changed

- Structural collapse has spans: each material reaches only so far sideways (or hangs only so far down) from what holds it up: steel 12 tiles, stone 6, brick 4, wood 3, glass and canisters 1, doors 2. Before, anything joined to bedrock by any chain of tiles stayed up, however long, so a structure cut on screen could hang on by something far off screen. Levels stand as built; once damaged, a structure must meet its spans. Cut the wooden bridge near one end and its middle falls; hole the house's roof and only the part near its wall stays up.

- Dimensions are drawn on the level instead of beside you: the undersides of ledges and roofs and the faces of walls are measured, in the level's units (`4.0 M`), up to three at a time. The dimension that showed your jump height is gone.

### Added

- A scripted scene of it: `span` (18), the bridge shot through at one end.

## [0.4.0] - 2026-11-27

### Added

- A title block: each level shows one in the bottom right corner as it starts, like a drawing sheet's (title, drawing number, sheet, scale with a scale bar, date, revision), then it slides away. It comes from new `@` lines at the top of the level file, such as `@TITLE TEST RANGE` and `@RULER 12 M`.
- A jetpack: press jump again in the air and it burns while you hold jump. Its flame lights gas. No fuel yet.
- A sense of weight: a short skid with dust when turning round at a run, a squat on landing (deeper from higher), legs together when rising from a jump, and a lean into a run.
- Scripted scenes of each: `title` (14), `jetpack` (15), `skid` (16), `landing` (17).

### Changed

- Holding a key down no longer counts as pressing it again and again (the keyboard's typematic repeat): F1 no longer flickers the debug view on and off while held.

## [0.3.1] - 2026-11-27

### Changed

- The game is renamed Blueprint, after its look. The program is `BLUEPRT.EXE` (DOS names have at most eight characters), so it runs as `DOS32A BLUEPRT`; the host build is `build/host/blueprt`. The repository is now `MaverickUK/Blueprint`.

## [0.3.0] - 2026-11-27

### Added

- A grenade launcher (6): shells fly in an arc, bounce off walls and floors, and go off after a 1.5-second fuse, or at once on an enemy. Its aim line is the arc, dotted, to where the shell will land. Two scripted scenes of it (`/DEMO=12`, `/DEMO=13`).

### Changed

- The exploded view is switched off: in play it was more distracting than fun. The roadmap has ideas for fixing it.
- The HUD names only the weapon in hand; the others are numbers, so six fit.
- `FIX()` multiplies rather than shifts: shifting a negative number left is undefined.

### Fixed

- The aim line's label read outside the map when the line ended past its edge, and could crash.
- A key tapped and released between two ticks was missed. Presses are now latched by the keyboard handler.

### Added (for debugging)

- `CHAOS /TRACE`: writes each step of each frame, and each key received, to `TRACE.TXT`.

## [0.2.1] - 2026-11-27

### Changed

- A body that dies bursts apart: every part, its gun and its torso fly separately, up and out across the room (harder from a blast), so the exploded view has more to number. Before, an ordinary death fell as one plank.
- The exploded view's balloons sit in a row above the pieces, each over its own and spaced so none touch, and other labels move out of their way.

## [0.2.0] - 2026-11-27

### Added

- The look: an annotated blueprint. Blue paper with a grid that scrolls with the world, materials told apart by their hatching and outlined where they face air, line-drawn bodies.
- Annotations (`src/annotate.c`): an aim line to whatever you'll hit, labelled with its material and hit points; the shotgun's and flamer's cones; a dimension line showing how high you can jump; tags on enemies; gas contours and density; a warning on tiles about to fall.
- The exploded view: for 3 seconds after a body dies, its parts are numbered with balloons on leader lines, and a parts list shows in the corner.
- Structural collapse: tiles cut off from the bedrock creak, then fall as blocks that crush whoever they land on and shatter. Anything floating when the level loads stays up.
- A balcony on the house in the first level, to cut loose; two scripted scenes of it (`/DEMO=10`, `/DEMO=11`).

### Changed

- Explosions are drawn as rings, tracers dashed, smoke as small crosses, blood light red.
- Three pages instead of two, on an EGA with 128 KB or more: a frame that takes a little longer than a refresh no longer waits for a retrace it has already had. A 486DX2-66 shows up to 58 frames a second where it showed 30.
- The smoke test runs the game once before typing keys, so a slow first start doesn't lose them.

## [0.1.2] - 2026-11-27

### Changed

- Faster drawing: about 35% more frames a second on a 386 (14–17, from 11–12) and a 486DX-33 (27–34, from 22–25). The conversion to the EGA's planes works on pairs of pixels and is written in assembly (`src/planes.asm`); small rectangles, thick lines, tiles and text are drawn more directly.

### Added

- `docs/roadmap.md`: the plan for cheap speed-ups, a Keen-style EGA redraw, and a visual style, with links to the style concepts.

## [0.1.1] - 2026-11-27

### Changed

- A door shot through bursts into chunks (each tile's four quarters) that fly the way the shot went, bounce, settle and fade, instead of falling over as one slab.

## [0.1.0] - 2026-11-27

The first playable experiment.

### Added

- A 32-bit protected-mode DOS program (Open Watcom, DOS/32A) for a 386 or later, in EGA mode 0Dh, with page flipping and our own keyboard and 70 Hz timer handlers; the mouse aims.
- The game in plain C, apart from one platform file, so it also builds on the host for scripted screenshots.
- Physics in fixed point at a fixed 70 ticks a second: walking, jumping (shorter if you let go), coyote time, and recoil from every shot.
- Five weapons, each a profile: pistol, shotgun, machine gun, rockets (rocket-jumping included) and flamer.
- Destructible tiles: bedrock, steel (only rockets dent it), stone, brick, wood, glass, doors that the whole door's tiles share damage for and fall as one plank, and gas canisters.
- Fire that spreads through wood and burns bodies; gas that drifts, and burns or explodes when lit.
- Particles: sparks that bounce or turn to smoke, blood that sticks, debris, smoke, fire and shell cases.
- Enemies (grunts and brutes) that patrol, see you and shoot; enemies, and the player at critical health, lose limbs and heads to hits, which tumble away as gibs.
- Levels as text files; the first level shows everything off.
- Tools: scripted scenes and screenshots (`/DEMO=n /DUMP=`) from the host and DOSBox-X, a benchmark at 386 and 486 speeds (`/BENCH`), a smoke test of the real game loop, and a script to play it.

[0.10.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.10.0
[0.9.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.9.0
[0.8.1]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.8.1
[0.8.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.8.0
[0.7.1]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.7.1
[0.7.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.7.0
[0.6.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.6.0
[0.5.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.5.0
[0.4.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.4.0
[0.3.1]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.3.1
[0.3.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.3.0
[0.2.1]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.2.1
[0.2.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.2.0
[0.1.2]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.1.2
[0.1.1]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.1.1
[0.1.0]: https://github.com/MaverickUK/Blueprint/releases/tag/v0.1.0
