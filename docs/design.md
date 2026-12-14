# How Blueprint works

## The shape of it

```
main.c      the command line and the main loop
game.c      a level being played: the player's controls, each tick, the camera, the HUD
world.c     the tile grid: materials, collision, damage, doors, collapse, fire and gas
body.c      the player and the enemies: movement, AI, damage, dismemberment, drawing
weapon.c    the weapon profiles, firing, projectiles in flight
prop.c      the background drawings (trees, lights...) and furniture you can shoot
particle.c  sparks, blood, debris, smoke, fire, shell cases, chunks
gib.c       tumbling pieces: limbs, heads, dropped guns, falling blocks
fx.c        explosions, flashes, screen shake
annotate.c  the blueprint's annotations: aim line, tags, dimensions, exploded views
boss.c      the boss: the walker, an assembly of parts with its own hit points each
pickup.c    weapons, health and the item, to walk into
mission.c   the missions: objectives as notes, stats, and the approved sheet
machine.c   machinery: presses, broken gas pipes, furnaces
sound.c     sound effects: which device, priorities, distance, the Blaster's mixer
gfx.c       drawing into a frame in the EGA's planes (8 pixels a word), and a 3x5 font
screen.c    which words of each line each frame changed: what to put back and compare
sheet.c     the level's unchanging drawing, made once and copied into each frame
demo.c      scripted scenes, for screenshots and timing
menu.c      the level register: choose a level
plat_dos.c  the hardware: EGA, keyboard, timer, mouse            (DOS build only)
planar.asm  its hot loops: putting back, comparing, sending      (DOS build only)
particles.asm  the particles' commonest step and drawing          (DOS build only)
plat_host.c no hardware: for the scripted scenes on a modern PC  (host build only)
```

Everything but `plat_dos.c` (and its assembly) is plain C with no DOS in it. It draws into a frame (`gfx_frame`) and reads an `Input`; [plat.h](../src/plat.h) is the whole interface to the machine. So the same game builds with gcc on a modern machine (`make host`), which runs the scripted scenes in a blink, gives the compiler a second opinion, and checks the DOS build: the screenshots from both match byte for byte.

## 32-bit, protected mode

PetiteGUI is a 16-bit real-mode program for any 8088. Blueprint is different: it's for a 386 or later, so it's built as a 32-bit protected-mode program (`wcc386`, the flat model) and started by a *DOS extender*, DOS/32A, which switches the CPU into protected mode, runs the program, and passes DOS and BIOS calls back down to real mode. The program gets:

- one flat address space, with no segments, no `far`, and no 64 KB limits: the particle pool, the level and the frame buffer are just arrays;
- 32-bit `int`s, which is what fixed-point maths wants;
- the first megabyte mapped where it really is, so video memory is a pointer to `0xA0000`.

Interrupt handlers are still written as Watcom `__interrupt` functions and installed with `_dos_setvect`; the extender sends hardware interrupts to them whichever mode the CPU is in. DOS/32A is free and open source and comes with Open Watcom: it runs DOS/4G-style ("LE") programs, which is what `system dos4g` makes, and is smaller and quicker than DOS/4GW. The extender is bound into the EXE as its stub (`system dos32a` in the Makefile), so `BLUEPRT` runs by itself.

## Time: fixed ticks

The game runs at 70 ticks a second, always. The timer chip (the PIT) is sped up from its usual 18.2 Hz to 70 Hz, and our handler counts ticks; it still calls the BIOS's handler every 18.2th of a second, so DOS's clock keeps time. The main loop runs as many ticks as have passed (at most 4, after which it slows down rather than jump) and then draws one frame. A slow machine draws fewer frames, but things move at the same speed, and the physics, being stepped by a fixed amount, behaves the same on every machine. It's also deterministic: a scripted scene plays the same every time, on DOS or the host.

## Numbers: fixed point

There's no floating point: a 386 has no FPU unless someone fitted a 387. Positions and velocities are `int`s in 24.8 fixed point, so `FIX(1)` (256) is one pixel and a velocity of 128 is half a pixel a tick. Angles are bytes (256 to the circle) with a sine table; directions are unit vectors scaled by 256. See [common.h](../src/common.h).

Gravity is 46 (0.18 px/tick²); a jump takes off at 922 (3.6 px/tick) and rises about 36 pixels, four and a half tiles. Nothing goes faster than 7 px/tick, less than a tile, so nothing passes through a wall between ticks; bullets, which are faster, are moved in steps of 3 pixels. A shot starts at the gun's muzzle, which reaches up to 12 pixels from the shoulder, more than a tile; so if something solid is between the shoulder and the muzzle (a door or a pane you're standing against), the shot starts just short of it instead, and hits it.

## The look: an annotated blueprint

The game is drawn as an engineer's drawing: blue paper with a grid that scrolls with the world, materials told apart by their hatching (bedrock dense, steel cross-hatched, stone stippled, brick diagonal, wood in planks), outlined on the sides that face air. Bodies are line drawings, guns are yellow, and the only warm colours are what the violence makes: fire, blood, sparks. It was chosen from [six concepts](https://claude.ai/artifact/MAnPCyWSa4hHRaXCb5yswU) and [five Blueprint studies](https://claude.ai/artifact/3ZCcsNG65uvBLB8aine5vJ).

The annotations ([annotate.c](../src/annotate.c)) are what make it useful in play. All of them come from what the game already knows:
- **The aim line:** dashed from the gun to whatever it will hit, labelled with the material and its hit points (red with a third left), so you can see a wall's weak point. A shotgun or flamer also shows its cone. For the grenade launcher it's the arc the shell will fly, dotted, worked out tick by tick the way the shell itself will move, to the first thing it hits; if the fuse runs out first, a circle shows what the blast will cover.
- **Dimensions on the level:** the undersides of ledges, roofs and platforms, and the faces of walls, measured as on a drawing (extension lines, a dimension line with arrowheads, the length on it) in the level's own units, from the title block's ruler: a 6-tile ledge reads 4.0 M at 1:100. Up to three, the longest first, of edges at least 4 tiles long and wholly on the screen, none overlapping. Only structure is measured (steel, stone, brick, wood), not bedrock, doors, glass or canisters. They're worked out from the tiles on screen, again whenever the screen moves onto other tiles or the structure changes (`world_version`), so they follow the structure as it's shot away; between times they're kept, since scanning the screen every frame cost a 386 a fifth of its frame rate. A span in danger of falling (see "Structural collapse") is drawn in yellow, shown first and measured however short: stand on it and it goes.
- **Tags** on enemies: what they are and their hit points.
- **Gas** as dots, with contour lines where it crosses two densities, and its density labelled where it's thickest. **"Unsupported"** on tiles that are about to fall.
- **The exploded view** (switched off for now: in play it was more distracting than fun; see the roadmap): for 3 seconds after a body dies, its parts are numbered with balloons on leader lines, in a row above the highest piece (each over its own, pushed apart so none touch), with a parts list in the corner. Only the latest death gets one. `exploded_view` in annotate.c turns it back on.

Labels move up out of each other's way, and out of the exploded view's, which is placed first.

**The title block.** Each level is a drawing sheet, and shows its title block in the bottom right corner as it starts, as a real drawing has: the title (twice the size of the other text), the drawing number, the sheet, the scale with a scale bar, the date and the revision. After four seconds it slides away off the bottom of the screen. It comes from `@` lines at the top of the level file (see below), and is left out if the level has no `@TITLE`. The scale bar is in the level's own units: `@RULER 12 M` makes 12 pixels a metre (the player, 22 pixels tall, is about 1.8 m), and `@RULER 12 5 CM` 12 pixels to 5 cm, so a level set inside a PC or among skyscrapers can say so. Every length on the drawing goes through `world_length` (world.c): the dimensions, the level markers, the walker's height, a mission's distance; in tenths of a unit, or whole units when the ruler counts in tens of them ("120 MM"). The scripted scenes hide it, except the one that shows it.

## The world

The level is a grid of 8x8 tiles, read from a text file: one character a tile, with comment lines starting `;` and title block lines starting `@` (`@TITLE`, `@NUMBER`, `@SHEET`, `@SCALE`, `@RULER`, `@REV`, `@DATE`, each followed by its value). Each cell has a material, hit points, fire and gas, which of its sides face air (cached, for the outlines), and whether it's creaking.

| | material | hit points | armour | span | laser | acid | |
|---|---|---|---|---|---|---|---|
| `#` | bedrock | | indestructible | | never | never | holds everything up |
| `R` | concrete | | indestructible | 200 | 2 s | never | the fortress: nothing breaks it, and with that span it stands while anything joins it to the ground |
| `S` | steel | 30 | 16 | 12 | 1 s | 4 s | bullets do nothing; about 4 rockets |
| `s` | stone | 120 | 4 | 6 | 0.6 s | 6 s | |
| `B` | brick | 40 | 2 | 4 | 0.4 s | 2 s | a rocket blows a hole |
| `W` | wood | 24 | 1 | 3 | 0.14 s | 0.8 s | burns |
| `\|` | pane | 1 | 1 | | through | never | a thin pane of glass: any hit |
| `G` | glass | 4 | 1 | | through | never | double glazed: one shot |
| `H` | thick glass | 30 | 2 | | through | never | laminated: five pistol shots |
| `A` | aluminium | 30 | 2 | 8 | 0.5 s | 1.5 s | riveted plate: an airliner's skin, a yacht's upper decks |
| `F` | frame | 30 | 4 | 8 | through | 4 s | structure you pass through: ring frames in the jumbo, the yacht's frames. Only blasts break it |
| `I` | timber prop | 24 | 1 | 3 | through | 0.8 s | a frame of wood, in a mine: it holds the roof up and you pass through it; blasts break it and fire burns it |
| `<` `>` | conveyor | 30 | 8 | 12 | 1 s | 4 s | a belt, carrying whoever stands on it that way at 0.55 px/tick (`BELT_SPEED`), on top of their own walking. Its chevrons move |
| `D` | door | 90 | 2 | 2 | 0.5 s | 2 s | the whole door shares the damage, and bursts into chunks |
| `C` | canister | 6 | 1 | 1 | 0.09 s | 0.4 s | lets out gas |
| `/` `\` | mirror | 3 | 1 | 2 | never | never | turns the laser as a mirror at 45° would; a bullet or a blast breaks it |
| `M` | flat mirror | 3 | 1 | 2 | never | never | sends the laser back off whichever face it meets; a bullet breaks it |

**The laser** cuts by time, not by damage: `cut` in `materials[]` is the ticks of beam a whole tile takes (70 is a second), armour or not, so steel and concrete go too, given time; bedrock never. The tile loses its hit points in step, so its cracks and the aim line's label show the cut going in, and a beam that comes back to a tile carries on from what it has left. A door's tiles share the cut, as they share a bullet's damage: they all lose their hit points together, and the door bursts when the cut is through. Wood catches fire halfway through. Glass and frames let the beam through; mirrors turn it (see Weapons).

**Acid** eats by time too: `acid` in `materials[]` is the ticks a cell of acid touching a tile takes to eat a whole one (two seconds for brick), each update taking a hit point at a time at random, so that on average it takes that long, and spending `ACID_SPENT` (3) of the acid for each, so a spill doesn't eat for ever. Glass, concrete, bedrock and mirrors resist it, which is why it's kept in glass. A door goes all at once when one of its tiles is eaten through; a canister lets its gas out. (See Water and acid, under Fire and gas.)

**Glass** is drawn as it is on a section drawing: its panes as fine lines across the opening, with the paper showing either side, upright in a window (a wall above and below) and flat in a skylight (air above and below). Thin glass is one line, double glazing two, thick glass three with the middle one white. Damaged, the lines break up. Glass breaks a pane at a time: the damage is shared by every glass tile of the same kind joined to the one hit, as a door's is, and when it goes the whole pane shatters into shards that fly on the way the shot went. Glass bears no load: a window in a one-tile wall cuts it right through, so if glass carried the wall above, every window shot out would bring a floor down. It holds nothing up, and nothing but its frame holds it, so it never falls; it can only be broken.

**The background layer.** After a line `@BACK`, a level file can have a second grid the same size: `:` is inside a building, drawn as a finer dotted paper (the back wall), and letters are drawn there ([prop.c](../src/prop.c)): outside, `T` trees and `L` lampposts; inside, `l` ceiling lights (the electrical-plan symbol, hung from the ceiling), `p` pictures, `k` bookcases and `f` plants. These are background, in light blue, and nothing touches them. Each is a few strokes (lines, boxes, circles, arcs) from its anchor, in a table. Some move:
- `O` *clouds,* drawn as a drawing's revision cloud (a row of scallops), drift with the wind, a pixel every 8 ticks, round and round the level;
- `w` a *flock* of three birds circles, wings flapping;
- `v` a *perched bird* flies off, away and up out of the level, when you come within 40 pixels or anything explodes within 120.

Clouds and the flock are worked out from the tick count when they're drawn; a perched bird's flight is game logic, so a scene plays the same however many frames are drawn.

More background, for the factory: `Q` a cog on the wall, and `Y` a hook on a chain, hung from the roof.

More background, for map pack 2 (the levels at other scales): `U` a chip, `x` a circuit board's tracks, `F` a case fan, `N` a model locomotive, `Z` a cat asleep, `y` stars, `E` the earth far below, `m` a firework rocket and `V` a mine cart. (`F` in the map itself is a frame; in the background layer, a fan.)

More background, for the later levels: `~` is water (little waves, like `:` a fill rather than a drawing), and the drawings `o` overhead locker and `J` wing and engine (both hung), `u` landing gear, `R` control tower, `q` ship's wheel, `r` lifebuoy, `M` radar mast, `K` crane, `X` flare stack (its flame flickers), `n` cabin window, `i` pipework and `z` cross-bracing; and furniture: `e` an airliner's seat, `a` a sofa, `b` a bed.

**Notes.** `@NOTE x y ax ay TEXT` is a note on the drawing: lines of text (`|` between them) from the top left of tile (x, y), the first in white as its heading, with a leader line to tile (ax, ay) ending in a dot (none if ax is 0). The first level, a guided course, is taught by them: a numbered note at each lesson. They're drawn in the background with the labels, so they're in the sheet and cost nothing a frame, and the tiles draw over them; a level places them clear of its walls.

**Captions.** `@LABEL x y TEXT` names a room, centred on tile (x, y), and `@DATUM x y NAME` is an architectural level marker on the top of floor row y, from tile x: a line with a triangle on it and the floor's name and height above the lowest datum, from the level's ruler (`SECOND +10.6 M`). Both are drawn in the background, on a patch of plain paper so the back wall's dots don't hide them.

**Furniture** stands in front of the back wall, in white: `t` tables, `h` chairs, `d` desks, `c` filing cabinets. Bodies walk past it, but bullets, rockets and flames hit it, so it's cover, for both sides, and the aim line names it with what's left ("DESK 18/30"). Blasts hurt it, the wooden pieces burn (a filing cabinet doesn't), and when it breaks, the strokes of its drawing fly apart as pieces, with chips and dust. If the floor under it goes, it falls apart. A table of which tile each piece covers keeps bullets from having to test every piece of furniture at every step.

Bullet and blast damage is divided by the armour (rounding down), so a weak weapon against a strong wall does nothing at all. A damaged tile shows cracks at two thirds and a third. A broken tile throws debris (chips of its own colours that bounce, settle and fade) and dust.

**Structural collapse.** A solid tile needs support, and only reaches so far from it. Each solid tile has a *reach*: how many tiles sideways or hanging down it is from something that holds it up from below. Bedrock is reach 0; resting on top of a supported tile costs nothing (so a tower, or a canister on a bridge, needs no span of its own); each step sideways or down costs one. A tile reached sideways or hanging must be within its material's *span*: a stone ledge reaches 6 tiles out from its wall, a wooden one 3. A beam held at both ends reaches from whichever end is nearer, so a wooden bridge can be 7 tiles long.

Levels aren't always built to code: in the scenes' level (`SCENES.TXT`, the first level as it was), a 50-tile stone ceiling hangs from one steel column, and a 17-tile wooden bridge crosses the pit. So a tile further out than its span when the level loads keeps that reach as an *allowance*, and the level stands as built. But such tiles stand together: when a tile beside one breaks, or one of them is reached the long way round because something it relied on has gone, every tile joined to it that's over its span loses the allowance. Cut the bridge near one end and everything more than 3 tiles from the other end falls, not just the cut; put a hole in the house's roof and only the 4 tiles nearest its wall stay up.

**Damage is local.** A tile broken by a shot, a blast or a falling block weakens the structure only within 6 tiles of it (`WEAK_RADIUS`). There, tiles are held to their span or their allowance, and lose the allowance as above. Further away, the load can go round: a tile stands if it's now reached no more than 4 tiles (`DETOUR`) further than it was as built.

**What it costs.** After a tick in which a load-bearing tile went, `check_support` brings every tile's reach up to date, repeated while tiles lose allowances. Since 0.22.2 it does that by repairing, not searching again. Between checks the structure only ever loses (tiles go, allowances shrink, the weak zone grows), so reaches only lengthen, and only those whose shortest way to support went through something that changed. Each change is noted as it happens (`note_change`). The check then takes the *set*: each changed tile, and every tile whose reach came from one in the set (the tile below it at the same reach, a free step up; one beside or above it at one less), and so on. A tile outside the set still has its way to support untouched, so it's as it was. The set's reaches are forgotten and found again as the whole search finds them, layer by layer, starting from the tiles round the set at their reaches (`repair_set`); shortest distances don't depend on the order they're found in, so they come out the same. Only the set's tiles (and any waiting to start creaking, when the falling list was full) are then looked at for creaking and damage, in the same map order as the whole loop took them, so the same random numbers go to the same tiles. Over every tour, every check was a repair, of 1 to 154 tiles (36 at most on average), where the whole search walks thousands; a set of more than 4,000 falls back to the whole search. `BLUEPRT /CHECKREACH` does the whole search after every repair too, and counts the tiles where they differ: every tour and scene counts 0. In DOSBox-X at 386 speed, gas burning's worst frame fell from 103 ms to 77, the office's from 58 to 50. Before the repair, the whole search was the dearest thing the logic did, 40-55 ms on a 386 in DOSBox-X for a level with a thousand load-bearing tiles (70-130 ms on the real 386), and it was kept lean (0.20.0-alpha.4): whether a material bears load is a table, not two looks at the material; the bedrock and anchors are listed once, when the level's reset, not found by a scan every time; the scan for tiles losing allowances looks only in a box round the weak zone; and the scan for what's now out of reach is skipped when the search reached as many tiles as there are bearing load. All in the same order as before, so it falls the same way.
- *A hole in a fuselage's side* only lengthens the way round a little, so it brings down the panels round it, not the whole aircraft.
- *A roof that's lost one of its two walls* is suddenly twice as far from support, so it comes down: a rocket through the wall of the scenes' house still brings the house down.

Tiles that fall don't weaken what's round them, or a collapse would run on for ever. Breaking glass, or a door, weakens nothing: glass holds nothing up, and a doorway is made to be open. A door still holds up what stands only on it.

**Frames** (`F`) are structure you pass through. A fuselage is a tube, and in tiles its roof is one long beam between the nose and the tail; without something between them, shooting out the door's frame at the tail would leave the roof hanging from the nose alone, and it fell. A real fuselage has ring frames every metre or so that carry the roof down to the floor. A frame tile bears load like aluminium (span 8), but bodies, bullets, gas and the aim line go through it as if it were air, and only a blast breaks it. It's drawn as a pillar, two light blue lines down its tile with what's behind showing between them, and in red while it creaks. The jumbo and the yacht have a frame every 8 tiles between each deck and the one above it.

**Timber props** (`I`, since 0.23.0) are frames of wood, for the coal mine: they bear load and you pass through them as through a frame, but they burn (fire and the flamer take them, and gas burning round them lights them) as well as breaking to a blast. A prop is drawn as a frame is, in white, with a wedge across it. A level that uses them has to decide how much they hold up: the coal mine (map pack 2, level 4) holds its rock between the galleries on pillars of bedrock every 12 tiles, so stone (span 6) stands on them alone, and leaves a pillar out only in a few *live bays*, whose middles stand on a pair of props. Revision A of the mine stood every gallery's roof on props alone, a prop every 8 tiles, each gallery's props on the roof of the one below: lit firedamp burnt them all, and 2,022 tiles of 4,434 (45%) came down, the particles at their limit (800) for 13.7 seconds, which a 386 can't draw. Revision B, with every prop lit at once: 251 tiles of 4,044 (6%), at the limit for 3.8 seconds; blasted, 275; each fall between two pillars. At 386 speed in DOSBox-X the pit bottom's bay coming down (scene `mine-firedamp`) is 39.3 ms a frame, the worst 66.7, and particles top its profile, not the props. The live bays are chosen so that one never lies under another gallery's props, so one fall can't start the next. `tools/collapse.sh` measures that for any level: every prop (or a box of them) lit or blasted, the level run, the tiles that fall counted.

**Spans in danger.** A tile is *damaged* once something beside it breaks, or its path to support gets longer. A damaged tile that's now exactly as far out as it can reach (its span, or its allowance) is *stressed*: the structure is at its limit. Weight is the last straw: a body standing on a span with a stressed tile in it (the run of tiles between its supports, under whatever rests on it) sets the whole span creaking, and it falls a few seconds later, taking the body with it if it hasn't got off. Enemies count, so a grunt can walk onto a weakened ledge and bring it down. Nothing is damaged as built, so a level never falls under the people standing on it at the start. The dimensions show it: a span in danger is measured in yellow, first, and however short.

When a tile is removed, the reaches that depended on it are worked out again (a breadth-first search, level by level of reach, from the bedrock and anchors, as the level loads; after that, a repair of only what changed: below), and any solid tile out of reach of support starts to creak. Those tiles creak (they shake, outlined in red, with dust trickling) for 2.5 to 3.5 seconds (`CREAK_TICKS`, plus up to a second), long enough to get out from under them, then let go one by one as falling blocks. A falling block crushes any body it lands on (20 damage plus 8 for each px/tick it's falling at, as a blast, so limbs come off) and shatters into chunks where it lands; a canister lets its gas out. Anything already floating when the level loads, like a platform in the air, counts as hung from something (an *anchor*, reach 0) and stays up. So level design has to think about load paths and spans: in the scenes' level, the house's roof hangs from its left wall alone (the right wall stops short of the ground at its doorway), and a rocket through that wall brings the house down.

**Gravity** (since 0.23.0) is a level's: `@GRAVITY 25` is a quarter of the earth's, and a level without it has the earth's. `GRAV(g)` scales every pull by it (bodies, swimmers sinking, pieces, particles, grenades and TNT), and the arcs worked out ahead (an enemy's grenade, the walker's mortars, the aim line's dots) use it too, so they still land where they're aimed. It's out of 256 (`world_gravity`, set as the level loads), so it's a multiply and a shift, not a divide; the particles' gravities, which the assembly reads from a table, are scaled once, when the level starts.

**Vacuum** (since 0.23.0). With `@VACUUM`, outside the back walls (`:`) is no air. When a tile goes, or a gate opens, with air (back wall) on one side of it and vacuum on another, it's a *breach*: for 3 seconds (`BREACH_TICKS`) the air rushes out through it.
- Inside, it pulls bodies, pieces, grenades and particles towards the hole (`world_suction`): up to `BREACH_PULL`, 160 fixed px/tick/tick close by, fading to nothing 224 px away and as the breach weakens, and only where there's air.
- Through the hole, on the vacuum side, the stream of air goes on outwards: within 96 px of the hole (`BREACH_JET`) and 24 px of the line out through it (`BREACH_WIDE`), things are blown on outwards. Without it, what was pulled to a hole stopped dead in it, and a guard drawn to a door sat in the doorway.
- A body pulled at 48 or more (`BREACH_SWEEP`) loses its footing, and goes with the air rather than standing against it with its friction.
- It halves the gas near it each tick, and dust streams to it, to show the air going.

A breach beside one that's open (within 2 tiles) keeps that one open, rather than making another; there are 8 at most. An airlock is a room with no back wall: shooting its inner door lets the room's air out into it, and on out through its outer door if that's open. With none open (`world_breaches` 0) none of this costs anything. While one is, every particle is stepped by the C (`update_one`), which asks for the pull, rather than by the assembly, which knows nothing of it.

**Open edges** (since 0.23.0). A level's edges are bedrock, whatever its file says, so nothing falls out of the world. With `@EDGES OPEN` (the space station) they're open space instead, and anything that goes off the sheet is lost: within `EDGE_LOST` (2 tiles) of the map's edge, a body dies whole, without bursting (there's nothing left on the sheet to draw an exploded view from), and a piece, a falling block, a shot or a charge is gone. Past the map still counts as solid to the collision grid (`world_solid`), so nothing ever reads outside the map's arrays. What's lost is taken out before it can stand on that: a body moves at most 7 px a tick, and is lost the tick after it comes within 16 px. Everything that changes tiles already leaves the outermost ring alone. The test is `WORLD_OFF_EDGE`, which a level without open edges answers from its flag alone.

**Doors.** All the door tiles that touch share their hit points: hitting any of them damages the whole door. When it breaks, every tile bursts into its four quarters, 4x4 chunks thrown the way the shot was going, which bounce, settle on the floor and fade after about 3 seconds.

**Fire and gas** move 17.5 times a second (every 4th tick), and only in the rectangle of the map where something is burning or there is gas, so a quiet level costs nothing.

- A burning wooden tile throws flames and smoke, loses a hit point now and then (about 4 seconds to burn through), and lights the wood next to it: upwards most readily, down least. Burnt through, it leaves flames in the air for a moment.
- Gas spreads into the air around it, upwards a little faster, and slowly thins away. Fire particles, flames, the flamer and explosions light it. Burning gas flashes through the cloud cell by cell; where it was dense (40 or more) it explodes, damaging walls and throwing bodies, up to 3 blasts a sweep.
- Gas chokes. A body with its head in gas at least `GAS_CHOKE` (4) dense loses 1 + density / `GAS_CHOKE_PER` (12) hit points every `GAS_CHOKE_EVERY` (10) ticks: from 7 to over 30 a second. A holed canister in the open thins out in about two seconds and costs someone standing by it 15 to 20. In a closed room it lingers, and kills.
- Anyone in a cell of gas when it explodes takes `GAS_KILL` (200) damage there and then, the player too: no surviving it. Bodies outside the cloud only get the blast.

**Water** (since 0.23.0) is an amount in each cell of air, a byte (`WATER_FULL` 255 a full tile), kept in an array of its own beside the map (`world_water`): first it was a byte in each `Cell`, which made it 8 bytes rather than 7, and that alone made every benchmark scene 1-2% slower at 386 speed, water or none (a padding byte did the same). It moves 35 times a second (every 2nd tick), and only where it's moving, in blocks of 8 by 8 tiles: an update looks only in the blocks woken for it, and a cell that changes wakes its block for the next, and the block beside it if it's on its edge. A pool that's found its level drops out, and costs nothing until a tile beside it goes (`remove_tile` wakes the water round it) or a tap pours in. (A rectangle round all the moving water, as fire and gas have, swept the whole of a draining reservoir every update; blocks leave out the still water under its surface.) In a block that's woken, a full cell with full water or solid below and on each side is passed over at once, and only the cells that changed (noted as they change, with the one below each) are looked at again for how they're drawn.
- Each update goes up from the bottom row, so water that falls into a row isn't moved again in the same update, and along each row one way, then the other way next time, so it doesn't lean. A cell's water falls into the one below as far as that has room; what's left, if it's resting on something (a floor, or water within `WATER_SETTLE` of full), levels out with each side lower by `WATER_SETTLE` (3) or more, by half the difference. On a floor, less than `WATER_FILM` (16, half a pixel) dries up, so a spill ends in puddles, not a film over everything.
- No pressure: it finds its level in a pool and pours over edges and through holes, but it doesn't climb a U-bend, and a wall of water coming down slumps as a slope that flattens over a second or two, rather than as a wave. Pressure would mean work in every still pool every update.
- It puts out fire: a tile with `WATER_DOUSE` (64) or more in it or beside it can't be lit, and stops burning; flames in it go out; the flamer's go out in a puff of steam. Gas doesn't go into it, and gas in a cell that fills is pushed up out of it.
- A body whose middle is under water (`WATER_DEEP`, half a tile) is swimming: it walks at half speed, sinks at a quarter of gravity, slowed by the water's drag, and holding jump swims it up; with its head out, jump takes it out as from the ground. Its fire goes out. With its head under it holds its breath for `WATER_BREATH` (6 s), shown over the player as AIR, light red in the last two; then it loses `WATER_DROWN` (8) every `WATER_DROWN_EVERY` (20) ticks. Out of the water it gets its breath back four times as fast. Enemies don't swim: in deep water they drown.
- Each update notes how much water went across each cell sideways (`water_flow`), and that pushes a body standing or swimming in it (where there's `WATER_DOUSE` or more): a wave carries grunts along, into a pit. A charge of TNT in it slows and sinks.
- **Acid** (since 0.23.0) is the same liquid, flowing the same way: `world_water` is a cell's liquid of either kind, and `world_acid` (a byte array of its own beside it) says it's acid. Where acid and water meet, poured into each other or lying beside or on each other, they neutralise each other, amount for amount, with a puff of steam: water kills acid. A cell of acid eats the tiles it touches, below and beside it, and above if it's full (see Materials: `acid`), and stays awake while it does. It burns a body with it at its feet or round its middle, `ACID_BURN` (6) every `ACID_BURN_EVERY` (10) ticks, with fumes: a grunt lasts half a second in it, the player under two. It puts out fire and keeps out gas as water does, and you swim and drown in it the same, burning the while. It's drawn in light green, with dots for bubbles where water has dashes, and the water-level mark is light green over it. `%` in a level file is a tile full of it. Costs, at 386 speed in DOSBox-X: in a level without acid, water doesn't look for it (`any_acid`: the reactions, the kinds when pouring, the eating), so the dam costs what it did, 28.1 ms a frame (a little less than before: each look's water pattern is made once, not row by row as it's drawn). The acid deck (scene `acid-deck`, the busiest) averages 23.2 ms; acid's own work there is the flow (3.7%), reactions (0.7%) and pouring (0.4%), and the eating too little to list. The top of that scene's profile is the aim line (8.3%), walked its whole length into the sky every frame: not acid's, and a thing to look at. Wiring is drawn into the sheet a run at a time, clipped to what the sheet needs (control.c, `run`), its dashes where the whole wire has them (`gfx_dashed_line_from`): drawn whole, a wire the width of a level was drawn pixel by pixel off the screen every time water redrew a strip it crossed, a fifth of the loft's frame. The loft's header tank emptying onto the hill (scene `loft-tank`) is 37.1 ms a frame on average (43.1 before), the worst 89.4: a waterfall twenty tiles tall, the sheet redrawn round it. Its fire in the cottages (`loft-fire`) is 35.6 ms. The heaviest scene of all is acid's too: inside the 486's tall can shot (scene `pc-acid`), card 4 flooded, eaten through and falling, the acid dripping onto card 2's guards: 42.6 ms a frame on average, the worst 85.9 ms (204 particles, 7 gibs), against gas burning's 40.1. Acid's own work there is 1.4% (`update_water`); the time is what it sets off: the structure (`world_stressed`, `world_stand`, the repair), the debris and fumes, the sheet drawn again round the eaten tiles. It plays at about 23 frames a second on a 386DX-33, as gas burning does.
- It's drawn into the sheet, like a tile: a light cyan line where its surface is (air above), and short staggered dashes below, as water is drawn in section. A cell is drawn again only when its height, in steps of two pixels, or its surface changes, so a still pool costs nothing to draw. Over the deepest water on the screen, the water-level mark, a triangle point down, with the depth ("2.6 M"), looked for every 8th frame.
- Costs, measured at 386 speed in DOSBox-X: in a level without water nothing asks about it (`world_any_water`), and the ten benchmark scenes cost what they did (within 0.1 ms; some a little less, since 0.23.0-alpha.4's text and sheet changes). The dam bursting (scene `water-dam`, the busiest) averages 28.4 ms a frame; its worst frame, the blast, 97 ms, as TNT's are. In 0.23.0-alpha.4: from 31.4 ms, the logic from 5.4 to 5.1 ms (blocks, the full cells passed over, the changed cells noted) and the sheet from 9.3 to 6.6 (runs of rows; the notes measured once; off-screen letters skipped). Not assembly: the flow is 4% of the scene, branches and table lookups that Watcom compiles well, and the lesson of 0.22.4 on the real 386 was that doing less pays and fewer instructions for the same work hardly does. In 0.23.0-alpha.3, its first profile had the water's own work at about a fifth of the scene: the flow (`update_water`), the look down each column for the level mark, and the sheet drawn again where the water had changed. Three things took it from 34.8 ms a frame to 31.4: the mark looked for every 8th frame, not every frame; dry cells skipped when looking for what's changed; and the height drawn in steps of two pixels, so a cell is drawn again half as often while the water moves.
- Bodies standing in or against fire catch fire: they burn for a while, take damage, and (enemies) run about.

## The level register

`BLUEPRT` on its own starts at the register ([menu.c](../src/menu.c)): the levels listed as the sheets of a drawing set, with their sheet, drawing number, title and scale, read from each level's title block (`world_peek` reads just the `@` lines). The levels are in map packs, a folder each in `LEVELS` (`levels/` in the repository, copied to `build/LEVELS/`), each with a `SET.TXT` giving the name it's listed under and its place (`@SET MAP PACK 1`, `@ORDER 2`), and its levels, `LEVEL1.TXT` to `LEVEL99.TXT`: so a new pack is a new folder, numbering its own levels from 1. The folders are found with `plat_folders` (DOS's own search, INT 21h 4Eh and 4Fh, through Watcom's `_dos_findfirst`; `opendir` on the host), so the register finds a pack it has never heard of. Each pack is listed under its heading, in `@ORDER` (then by folder); in a pack its levels in order, numbered from 1 in the SHEET column. TRAINING (`TRAIN`) is the test range and the sheets that each teach one thing (the laser, TNT, water, acid, the controls); MAP PACK 1 (`PACK1`) the levels to play. Finishing a level opens the next in its pack, and after the pack's last, the register. The table shows eight rows at a time, headings counted, and scrolls to keep the one chosen in it (and its pack's heading, if it's the pack's first); up and down pass over the headings; arrows at the table's side show there's more above or below, and the column heads count the packs and levels. Up and down (or W and S, the mouse wheel, or the mouse over a row) choose, and Enter, Space or a click opens; Esc in a level comes back to the register, and Esc there quits. `BLUEPRT /LEVEL=FILE.TXT` skips the register (Esc then quits), which the scripts use; `BLUEPRT /MENU /DUMP=F.BIN` draws the register for a screenshot. Esc and the register's keys are taken as presses, not held, so one press doesn't go back and then quit.

## Missions and pickups

A mission is chosen on the register, with left and right (or a click on the mission's row), and applies to whatever level is opened next ([mission.c](../src/mission.c)):

| | objective | weapons |
|---|---|---|
| free play | none | all six, and they never run out; endless jetpack fuel |
| clear the sheet | destroy every enemy, and the boss | the pistol, and the shots and fuel you find |
| against the clock | the same, within the level's `@CLOCK` seconds (240 if none) | the same |
| reach | get within 12 px of the level's `@REACH x y NAME` | the same |
| retrieve | pick up the level's `@ITEM x y NAME`, and bring it back to where you started | the same |

A level without a place to reach or an item falls back to clearing the sheet. The scripted scenes and tours play in free play, so they don't change; `/MISSION=n` plays a level from the command line as mission n.

**The notes.** The objectives are the drawing's numbered notes, in a box in the bottom left: what to do, and how it stands (enemies left, time left, the distance in the level's units). A done note is struck through in red. A place to go has a mark in the level, a survey target on a flag, and an arrow at the edge of the screen when it's off it.

**Pickups** ([pickup.c](../src/pickup.c)) are taken by walking into them. Each is drawn as a part on a leader line with its name.
- *Weapons:* '2' to '6' in a level file is a spot for a weapon (outside free play); '7' is always the laser, and '8' TNT. With `@WEAPONS ONLY TNT` (a weapon by name), that's the only weapon you have, not even the pistol, and it never runs out: for a level that teaches it, as the blasting range does TNT. With `@WEAPONS FIXED` in its header, each spot holds the weapon its digit names (2 the shotgun, 3 the machine gun, 4 rockets, 5 the flamer, 6 grenades), so a level can hand them out in order; the first level does, a weapon at each of its lessons. Otherwise, each game, three of the five are chosen at random, at least one of them rockets or grenades (for steel, and the walker). Each of the three is put in a spot of its own, chosen at random, and each spot left over holds one of them, or nothing, at even odds. The generator is seeded from the clock when a level is opened from the register, so every game differs; the scripted scenes and tours keep their fixed seed.
- *Ammo:* a weapon pickup gives its *pickup* shots, a column of the weapon table; picking up more of one you have adds to it, up to three pickups' worth. A shot is a pull of the trigger, so a shotgun shell is all its pellets. The pistol never runs out. When a weapon runs dry the pistol goes back in your hands, and the weapon leaves the HUD, which shows the shots left of the one you hold (in white, after its number and name in yellow). A new weapon goes straight into your hands, and the number keys only choose weapons you have shots for; so does the mouse wheel, a notch to the next or the previous one, with a driver that has CuteMouse's Wheel API (INT 33h AX=11h answers 574Dh; the wheel's turn comes back in BH). What you have stays yours when you die.
- *Health and shield:* '+' gives back 35 HP, and '=' 50 of the shield's strength, mending it if it was broken. Each is left alone while you're full.
- *Fuel:* 'j' is a jerrycan of jetpack fuel, 3 seconds of thrust (`FUEL_PICKUP`), up to the tank's *fuel*. You start with none, and it stays yours when you die. It's left alone while the tank is full. Free play has none in the level, as its fuel never runs out.
- *The item:* it rides on your back once taken, and goes back where it was if you die.

**The end.** When every note is done, the game runs on for 1.5 seconds (so the last explosion finishes), then stops under a sheet: the level's title, the notes struck through, and how it went: time, kills, shots fired, accuracy (hits by your bullets and rockets on enemies, against shots fired, at most 100%), tiles destroyed and deaths, all counted as they happen in `stats`. A half second later it's stamped APPROVED, in red. Enter (or a click) goes on to the next sheet in the register, R plays it again, Esc goes back to the register. Against the clock, running out of time stamps it REJECTED instead, and Enter plays it again.

## Machines

Machinery that works by itself ([machine.c](../src/machine.c)), from `@` lines in the level file, run on the game's ticks so a level plays the same every time. Its numbers are in `machine_spec`.

- **`@PRESS x y drop`:** a press. Its housing is on tiles x to x+2 of row y, and its ram (as wide, a tile tall) comes down *drop* tiles and goes back up.
  - *The cycle:* it waits at the top for 120 ticks, flashing red for the last 35. It comes down at 6 px/tick, rests on the floor for 30 ticks with a thud, a shake and dust, then rises at half a pixel a tick. Several presses start 50 ticks apart, so a run through them has a rhythm.
  - *Crushing:* whatever is under it as it comes down takes 200 damage, so you, a grunt or a brute are crushed.
  - *Resting or rising:* it's in the way, and whoever walks into it is pushed back out to the nearer side.
- **`@LEAK x y`:** a broken pipe at tile (x, y), letting out 45 of gas every 6 ticks, all the time. In an open hall that thins away; in a closed room it builds up, and chokes, and the first spark sets it off. When the fire burns back to the pipe it flames out, and stops for 105 ticks (a second and a half) so that the flame dies, rather than burning there for good on its own gas; then it leaks again.
- **`@FURNACE x y`:** a furnace's mouth, tiles (x, y) to (x+1, y+1), kept on fire. It burns whoever goes in, and lights gas that reaches it.
- **`@TAP x y`:** a pipe pouring water into tile (x, y), 40 every 2 ticks, all the time.
- **`@DRAIN x y`:** a grate in the floor of tile (x, y): any water that reaches it goes.
- **A channel at the end** of any of these, `@TAP 45 10 D`, makes it work only while that channel is on (`!D`: while it's off), and draws a valve on it, as a piping diagram draws one, white open and light red shut (see Controls, below).
- **`~`** in the main layer is a tile of air full of water, and **`%`** one full of acid. (In the background layer after `@BACK`, `~` is the sea, drawn, as before.) A drain takes either.

Level 7, the factory, has three presses over a conveyor, a boiler room that two leaks fill with gas, and a furnace next door. The door between them is shut: shoot it open and the gas meets the fire.

**Controls** (since 0.23.0, `control.c`): levers, buttons and pressure plates set *channels*, the letters A to Z, and gates, hatches and machines follow them, so a level can be wired like a building's services.
- `@LEVER x y A`: a lever on a tile. Shot (a bullet, a blast, the laser's beam), it flips its channel; it can't flip again for `CONTROL_REARM` (30) ticks, so a shotgun's pellets or a held beam flip it once (a beam held longer flips it back). `@BUTTON x y s A`: a button, shot, holds its channel on for s seconds, counted down over it. Both are tiles that nothing breaks and that bear no load; they're solid, so a level puts them above head height, and above the arc of any jump made near them. `@PLATE x y n A`: a plate on the floor tiles x to x+n-1 of row y, holding its channel on while anything with weight is on it: a body standing on it, a gib or a stuck charge of TNT lying on it. A channel is on while any of its controls is.
- `@GATE x y n A`: a powered door, tile (x, y) and the n-1 below it, that slides up into its housing a tile every `GATE_STEP` (5) ticks while its channel is on, and down again while it's off, waiting while a body or a charge is in the way: it never crushes. `@HATCH x y n A`: the same lying flat, tile (x, y) and the n-1 to its right, as a trapdoor. `!A` works either the other way round. Gate tiles bear no load and nothing breaks them, so opening one never sets the structure searching; the tiles are set and cleared by `world_set_tile`, which keeps collision, outlines, the sheet and any water in step. It doesn't tell the structure, so the structure as built is worked out after the controls are placed (`world_as_built`, from `game_restart`): a gate or lever where the map has a wall (the greenhouse's BUTT TAP, in the butt's steel side) bears nothing from the start.
- `@BELT x y n A B`: belt tiles (x, y) to x+n-1 (the map's `<` or `>`) running while A is on and still while it's off, and, if B is given, the other way round while B is on: a model railway's trains, worked from its signal box. A still belt is a material of its own (`M_BELT_STOP`, a conveyor in every way but its chevrons); `world_set_belt` switches a tile between the three, its damage kept, and only while it's still a belt, so a stretch shot away stays gone. The tiles change only when the channels do: a belt costs nothing a tick. Wires are drawn to belts as to gates, from both channels.
- Machines (`@TAP`, `@DRAIN`, `@LEAK`, `@FURNACE`, `@PRESS`) take a channel too (above).
- A lever is drawn as one mounted on a wall: its plate, and the handle through its slot, down when it's off and up when it's on (white). A word or two after a control's channel, `@LEVER 72 31 F GAS`, is written under it, to say what each of several side by side is for.
- The wiring is drawn on the sheet, under the tiles, as services are: a dashed light blue line from each control to each device on its channel, up from the control to a height of its channel's own (so that wires from controls side by side never run along one line), across, and down or up to the device, with the channel's letter where it turns. A plate, a gate's housing and a button's seconds are drawn each frame, over it.
- Costs: the channels are a word of bits, worked out each tick from the controls (32 at most); a plate looks at the bodies, gibs and charges each tick; a gate changes a tile now and then. A level without controls asks nothing. The wiring is in the sheet: free.

The coal mine (map pack 2, level 4, `tools/levelgen/pack2_level4.py`) has three: PUMP drains its flooded sump (three drains on a channel), BELT stops No 4 seam's belt (`!B`), and REVERSE turns the main haulage's (on `!Z`, a channel nothing sets, so it runs until R reverses it). The greenhouse (map pack 2, level 3, `tools/levelgen/pack2_level3.py`) has three levers: VENTS opens a hatch in its glass roof, BUTT TAP the water butt's side (a gate) over the vegetable patch, and GRILL lights the barbecue (a furnace on a channel) under a gazebo where a leak's gas gathers. The loft railway (map pack 2, level 2, `tools/levelgen/pack2_level2.py`) is worked from its signal box: POWER stops and starts both lines (belts on `!P`), REVERSE turns them round (`V`), TUNNEL opens the gates at the tunnel's mouths; a level crossing shuts behind whoever stands on the track circuit (a plate) just past it; and the header tank's STOPCOCK opens its side onto the hill. Inside the 486 (map pack 2, level 1, `tools/levelgen/pack2_level1.py`) uses them in earnest: the floppy bay behind a gate, opened for six seconds by the EJECT button in the tape bay; and the power supply's POWER switch, in a slot by the roof that only a beam turned by a mirror reaches (the laser is in the CD-ROM bay), lighting its transformer (a furnace) and venting a capacitor's gas among its guards. Its capacitors on the expansion cards are glass cans of acid: shot, a can shatters whole, the acid pools in a trough between a chip and a lip at the card's end, burning whoever stands in it, and eats through the aluminium card, which falls with them; the tall one on card 4 floods it, eats through, and drips onto card 2's.

The control room (level 13, made by `tools/levelgen/level13.py`) is their test sheet: a lever and its gate; a button and three seconds to get through its gate; a pressure plate that opens a hatch under a grunt, over acid; a pit too deep to climb out of, a button opening the valve on a tap over it for three seconds, and a swim up; a boiler room of guards, with a lever for its gas, one for its furnace and one for its doors; a lever in a box of bedrock behind thick glass, reached with the laser off a mirror; and a vat of acid over a yard of guards, its floor a hatch on one lever and the yard's drains on another.

## Sound

The game raises a sound where something happens, with `sound_play(id, x, y)` ([sound.c](../src/sound.c)). Sound never feeds back into the game, so it plays the same with sound on or off, and the scripted scenes and tours stay deterministic.

**The sounds** are made once, by [tools/soundgen.py](../tools/soundgen.py), into `data/SOUNDS.DAT`; `make sounds` makes them again after a change. The game does no floating point, and the recipes need it. They're the ones on the [sound sheet](https://claude.ai/artifact/CooU3x5nHmjq3CrgesZyZ4), where each can be heard both ways. Each sound has:
- *a priority,* 2 for an impact up to 10 for death and the approved sheet;
- *a gap:* the ticks before it can start again, so the flamer and jetpack play on instead of restarting each tick, and a burst of hits isn't a wall of noise;
- *a speaker script:* a timer divisor for each tick, or 0 for silence;
- *Blaster samples:* 8-bit, at 11,025 a second.

| | events |
|---|---|
| weapons | each of the six, as it fires (for anyone) |
| impacts | a bullet on steel or aluminium, on stone or brick, on wood or a door or furniture; on a body; on a shield (steel) |
| explosions | any blast; gas going up; a canister holed |
| structure | a span starting to creak; a falling block landing; a door bursting; a pane shattering |
| the player | the jetpack; hurt; death; picking up a weapon, health or shield (or the item) |
| the walker | a footstep; a mortar; the vent opening |
| the mission | APPROVED or REJECTED, as the stamp comes down |

**Distance.** A sound is placed in the level. Up to two thirds of a screen from the middle of the view it plays at full volume, to a screen away at half, then at a quarter. Beyond a screen and a half it isn't heard. The approved sheet and pickups are everywhere.

**The PC speaker** ([plat_dos.c](../src/plat_dos.c)) is the timer chip's channel 2, gated to the speaker through port 61h. Our 70 Hz timer interrupt writes it the next divisor of the script playing, a new pitch each tick. It plays one sound at a time: a new one cuts in only if its priority is at least that of the one playing, and only if it's near the screen. That costs nothing measurable: three port writes a tick.

**The Sound Blaster** is found from DOS's `BLASTER` setting (`A220 I5 D1`: port, IRQ, 8-bit DMA channel), and confirmed by resetting its DSP.
- *The buffer:* 512 bytes in the first megabyte, from DPMI, placed so it doesn't cross a 64 KB boundary (which an 8-bit DMA channel can't).
- *Playing it:* the DMA controller feeds the card round and round ("auto-init"), at 11 kHz, and the card interrupts at the end of each half. Our handler mixes the next 256 samples into the half that has just finished.
- *Mixing:* up to six voices are added together, each halved for distance, then clipped to 8 bits. When all six are busy, a new sound takes the voice of the least important one playing (the oldest, of equals), if it matters at least as much.
- *The cost:* the mixing is the only cost, a few per cent of a 386.
- *Which cards:* it needs a DSP of version 2 or later (a Sound Blaster 2.0, Pro or 16, or compatible): its version is asked when it's found, and a 1.x is left alone for the speaker.
- *Its own stack:* the handler calls the mixer on a stack of its own (`call_mixer`). The compiler takes SS to be DS, and builds addresses from EBP, which go through SS. Under DOS/32A's own host an interrupt runs on the program's stack, so that holds. Under a DPMI host such as HDPMI32i, an interrupt comes in on the host's stack, and the mixer read the wrong memory and crashed. That's the host the Sound Blaster emulators for PCI and HDA sound cards need (SBEMU, VSBHDA).
- *Under an emulator:* SBEMU and VSBHDA trap the Blaster's ports through HDPMI32i. DOS/32A looks for VCPI before DPMI, and can't be told otherwise. Under JEMM, which offers VCPI, it runs its own host and the emulator never sees it. So `JEMMEX NOVCPI` (or `JEMM386 NOVCPI`) has to come after the emulator is loaded and before the game ([Playing](playing.md#sound-on-a-newer-pc)).

**Choosing.** The settings sheet, off the register, has a SOUND row (off, PC speaker, Sound Blaster). It starts on the Blaster if there is one, else the speaker, and plays a sound when you change it. The choice is kept in `BLUEPRT.CFG` (see Speed, Settings); if it was the Blaster and there's none now, it falls back.

**Recording.** The host build has no audio hardware. With `BP_WAV` set, it pretends to have a Blaster and writes what it would play to that file as a WAV, a game tick's worth at a time. So `tools/video.sh` gives the tour videos their sound.

## Particles

Up to 800 at once, in a packed array: a dead particle's slot gets the last one, so updating and drawing are a straight loop. When it's full, a new one replaces one at random. Each type has a gravity, a drag, and what it does at a wall:

| type | | at a wall |
|---|---|---|
| spark | from bullets hitting things, and blasts | bounces, or (35%) turns to smoke |
| blood | from hits | bounces once or twice, then sticks where it lands |
| debris | from broken and chipped tiles | bounces, settles, fades after 2 to 3 seconds |
| smoke | | rises, drifts, stops |
| fire | rises; turns to smoke when it burns out | lights the wood (sometimes) and gas it touches |
| shell | the cartridge thrown from a gun | bounces |
| chunk | a 4x4 piece of a broken door or a shattered block | bounces, settles, fades after about 3 seconds |

A particle that has settled stops being simulated until it dies or its floor goes.

## Bodies and dismemberment

The player and the enemies are the same thing, a `Body`: a 6x22 box for physics, and parts for drawing (a head, a torso, two arms and two legs). Each tick it wants to move left or right, jump and fire. The player's keys set those wants; for an enemy, the AI does. Walking accelerates up to a top speed, and friction on the ground slows anything faster, such as recoil. In the air there's only a little drag, so recoil carries you.

Each kind's movement is a row of `kinds[]` in [body.c](../src/body.c):

| | speed | jump | skid | jet | jet rise | fuel | shield | crouch | cover down, up |
|---|---|---|---|---|---|---|---|---|---|
| player | 410 (1.6 px/tick) | 922 | 36 | 100 | 448 (1.75 px/tick) | 630 (9 s) | 100 | 160 (0.6 px/tick) | |
| grunt | 180 | 800 | 0 | 0 | 0 | 0 | 0 | 100 | 80, 50 ticks |
| brute | 140 | 700 | 0 | 0 | 0 | 0 | 0 | 0 | 0, 0 |
| trooper | 150 | 800 | 0 | 0 | 0 | 0 | 40 | 90 | 70, 35 ticks |

And how each fights:

| | hp | weapon | sight | reaction | aim error | burst, gap | grenade, every |
|---|---|---|---|---|---|---|---|
| grunt | 30 | pistol | 150 px | 35 ticks | 30 | | |
| brute | 80 | shotgun | 120 | 50 | 20 | | |
| trooper | 40 | machine gun | 180 | 50 | 44 | 4 shots, 60 ticks | 40 damage, 350 ticks |

**The shield.** Hold the right mouse button (or Left Shift) and it comes up: a plate held the way you aim, square to the aim, 17 pixels long, drawn edge on with the arm that holds it. Its centre swings round the shoulder on an oval: 6 pixels out ahead of you, 8 up (just over your head), 12 down (by your shins, so it goes under your feet) (`body_shield_centre`). Behind it you can't fire (the gun's put away, and the aim line goes), and you walk at half speed. It stops whatever reaches it: a bullet or a flame loses its damage from the shield's strength, and pushes you half as hard across and a quarter as hard up or down as it would have; a rocket or a grenade goes off against it. A blast within about 70 degrees of the aim is taken by the shield, damage and all, and the plate catches its push like a sail: 1.5 times what it would have given you (`SHIELD_CATCH`). So a grenade at your feet with the shield held under you is a *grenade jump*, about twice as high as a jump, for some of the shield and none of your health. A falling block that meets the plate shatters on it and takes half what it would have done to you from the shield, so held up, it keeps a collapsing roof off you. Everything that misses the plate gets through. Its strength is a bar on the right of the HUD; hit, it flashes red, and with a third left it's drawn dashed. At none it breaks, in a burst of pieces, and can't be raised again: it doesn't recharge (yet). For a projectile stepping 3 pixels at a time not to slip through, the plate counts as 5 pixels deep, and a falling block (up to 7 pixels a tick) is looked for over the last 6 pixels it fell (`body_shield_at`).

**Ducking.** Hold S or Down on the ground and you duck: the top of what can be hit comes down 8 pixels (`CROUCH_DROP`), so you're 14 tall, and the shoulder comes down with it. You aim from the shoulder, and enemies look for it and aim at it. Your feet stay where they are, and the box you move with is shorter too, so you can crawl under anything two tiles up or more, such as the block on the yacht's bridge. Ducked, you walk at *crouch* at most. A jump stands you up, if there's room: under something low you stay down, and can't jump, until you're out from under it.
- *Behind a wall a tile high,* right up against it, your shoulder is below its top: enemies can't see you, so they stop shooting once they've lost you, and you can't shoot over it either. Stand to shoot, duck again.
- *Further back,* an enemy taller than you sees over the wall to your lowered shoulder, as it would.

It's drawn as a deep squat, the knees up by the hips, the body shortened. Brutes (*crouch* 0) don't duck; grunts duck behind cover (below).

**The jetpack.** Press jump again in the air (a double tap, or a single press after walking off a ledge) and it lights; it burns while jump is held, and goes out when you let go or land. It pushes up by *jet* a tick, against gravity's 46, so it climbs at up to *jet rise*; it doesn't slow a faster rise, so lighting it early in a jump keeps the jump's speed. Its flame is short-lived fire particles, so it lights gas you fly through, but doesn't reach the floor to set the wood you stand on alight. It burns a tick of *fuel* a tick, and goes out when the tank is dry. Outside free play you start with none, and find it as pickups (above, Missions and pickups); the HUD shows what's left, left of the shield. In free play it never runs out. Only a new press of jump lights it: a key held down repeats its press about ten times a second (the keyboard's *typematic* repeat), and the keyboard handler ignores the repeats.

**A sense of weight,** kept small so the controls stay sharp:
- *Turning round at a run* (faster than half speed, on the ground) slows by *skid* a tick instead of the usual 64, until it's down to half speed, so stopping takes about 9 ticks (an eighth of a second) instead of 6 before it runs the other way. The body leans back with its feet braced ahead, and kicks up dust. Enemies (*skid* 0) turn on the spot, as before.
- *Landing* squats for up to 10 ticks, longer the harder it came down: the upper body drops by up to 3 pixels and the knees bend. It's only drawn: it doesn't slow you.
- *Rising fast* from a jump, the legs are drawn together; *running* at full speed, the body leans into it.
- *Flying* with the jetpack, the legs trail behind, swept back against the way it's going (up to 5 pixels, more the faster it goes sideways, the feet coming up as they swing out); rising straight up, they hang together.

A bullet that hits a body hurts it and pushes it. If the body can lose parts (enemies always; the player only at a quarter of their health or less), the part at the height it hit may come off: the chance is 3% a point of damage (2% for the head). A blast can take off every part. A part that comes off becomes a gib with the body's velocity plus the hit's, spinning and bleeding; the gun goes with the front arm. Without a head or both legs a body dies. Losing one leg halves your speed and lowers your jump; losing your gun arm means firing from the hip with the other hand, which is slower and wilder. An enemy that loses its gun arm stops shooting.

A body that dies bursts apart: every part left on it, and its gun, becomes its own gib, thrown up and out the way it was hit at up to 3 px/tick (4 from a blast). That spreads them across a room, so the exploded view has room to number them. Gibs vanish after 5 or 6 seconds, flickering for the last half second. Each gib remembers which body it came off and its number, for the exploded view.

Enemies patrol, turning at walls and edges, and look for you every 8 ticks along a line of sight (walls and glass block it). Once they see you they wait for their reaction time, then shoot. Brutes come at you; grunts stand. On fire, they run about.

**Enemies in cover.** A grunt fighting you with low cover just ahead of it (a wall one tile high with air above, within 3 tiles the way it faces, so a shot that knocks it back doesn't lose it the wall) uses it. It ducks for *cover down* ticks (and up to half as many again), then stands for *cover up* ticks (and up to half again) to shoot, and repeats. Hit while standing, it ducks at once. Ducked, it doesn't shoot. Brutes (0) don't take cover; they come at you. Against a grunt behind a low wall, the pistol takes about five seconds, against one in the open less than one: you time your shots for when it comes up.

**Troopers** (`t`, since 0.20.0-alpha.7) carry a machine gun, a shield and grenades, and hold their post: they don't patrol. Behind low cover they fight as grunts do, and don't fire at the wall when they can't see you. In the open, with shield left, they keep it up towards you, walking at half speed towards you if you're further than half their sight, then lower it for a *burst* (four shots) and raise it again for *gap* ticks (and up to half again) (`fight_with_shield`). Shot while it's up, the shield takes the damage; with it broken, they fight like grunts. Their *grenades* are the player's, lobbed the way the walker lobs its mortars (a flight time from the distance, the launch speed from it), at where they last saw you: mostly once you've gone out of sight behind cover, now and then anyway, from 40 to 200 pixels away, and no more often than every *every* ticks (and up to half again). Each throw is flown through first, tick by tick as the grenade will fly, and only made if it would come down within a tile and a half of there before hitting anything; else a flatter one is tried, and failing that it waits two seconds (`throw_grenade`). The fuse is the flight and 40 ticks more: time to move. They do 40 at the centre, against the player's 130. Only troopers draw random numbers for any of this, so levels without them play exactly as before.

## The boss: the walker

A boss is a machine made of parts, not a body. The first, the walker TW-1 ([boss.c](../src/boss.c)), stands on two reverse-jointed legs with a hull on top: a chin gun under its nose, a mortar pod on its back, a cooling vent at its tail. `T` (for TW-1) in a level puts it there (at most one); level 6 is its own. Each part has hit points, and a balloon with its number on a leader line. The parts list in the top left corner is the walker's health. Parts are drawn and hit-tested in the walker's own frame (pixels from the middle of the hull's underside, facing left), which `to_world` turns round, tilts and places.

| | part | HP | armour |
|---|---|---|---|
| 1 | hull | 400 | 3: the core. Can't be hurt while the vent is on |
| 2 | front leg | 240 | 3 |
| 3 | rear leg | 240 | 3 |
| 4 | chin gun | 120 | 2 |
| 5 | rocket pod | 160 | 2 |
| 6 | vent | 60 | 1: only while it's open |

Bullets do their damage divided by the armour; blasts do all of it. A direct hit by a rocket or grenade does its full damage to the part it hits; the blast after it does half to the parts near it.

**How it moves.** Each leg is two bones of 32 px; the knee is found from the hip and the foot (an integer square root) and bends backwards. A foot swings 12 px either side of its hip, lifted as it comes forward, and stands on whatever is under it. The hull stands 58 px above the higher of its feet, so it steps over anything up to 26 px high (low walls, rubble). Anything taller, in the way of its hull, it walks into and breaks: 30 blast damage a tick to the tiles at its front. It won't break bedrock, and won't step off an edge deeper than it can step down. A foot coming down shakes the screen a little, and does 40 damage to whoever is under it. You can't walk through its hull.

The legs' pose (hips, knees, feet) is worked out once and kept (`legs_update` in boss.c) until the walker moves, steps, tilts or turns, or the ground changes (`world_version`). The aim line asks "is this pixel the walker?" every 2 pixels along its length, and each question used to work the legs out again, with a square root and a search for the ground under each foot.

**How it fights.** It looks for you every 8 ticks along a line of sight, from 260 px. Once it has seen you it hunts you for 5 seconds after losing sight. It turns to face you and keeps 100 to 170 px away, backing off if you come closer. The chin gun fires 6 shots in a burst every 110 ticks (6 damage each). Every 300 ticks the pod lobs three mortars, grenades aimed to come down on you (80 damage at the centre). Then the vent opens for 150 ticks (about 2 s) and blows out fire and smoke.

**Losing parts.** A lost part flies off as gibs, and a note says so ("FRONT LEG OFF").
- *A leg:* the walker goes over towards it, tilting 20°, and falls. Its landing does 640 blast damage to every tile under its hull, enough to break stone, and shakes everything near. If what it lands on gives way, it keeps falling. Down, it can't walk or turn, or aim behind itself.
- *The gun or the pod:* it stops firing them. Without the pod it still overheats, so the vent still opens.
- *The vent:* the hull is open.
- *The hull:* the walker blows apart.

All of these numbers are in `walker_spec` and `walker_parts[]`.

## Weapons

A weapon is a row of numbers in [weapon.c](../src/weapon.c), the *profile*:

| | every | pellets | spread | speed | damage | recoil | a pickup | |
|---|---|---|---|---|---|---|---|---|
| pistol | 16 ticks | 1 | small | 7 px/tick | 12 | 0.6 | never runs out | |
| shotgun | 48 | 8 | wide | 6 ± 1 | 7 each | 2.5 | 10 shots | a shotgun jump |
| machine gun | 5 | 1 | some | 7.5 | 6 | 0.4 a shot | 100 (7 s) | sustained fire pushes you steadily |
| rockets | 55 | 1 | none | 3, speeding up to 6 | 160 at the centre | 2.0 | 5 | blast radius 30 px |
| flamer | 2 | 1 | wide | 3.5, slowing | 2, and sets things alight | 0.1 | 140 (4 s) | floats up |
| grenades | 40 | 1 | tiny | 5, in an arc | 130 at the centre | 1.2 | 5 | blast radius 26 px; bounces; a 1.5 s fuse |
| laser | every tick, held | a beam | none | at once, 400 px | 2 a tick to a body; tiles by their cut | 0 | 210 ticks (3 s) of beam | through glass, turned by mirrors |
| TNT | 35 | 1, thrown | none | 4, in an arc | 600 at the centre | 0 | 5 charges | sticks where it lands; a 3 s fuse; blast radius 40 px |

**The laser** (since 0.23.0) is a beam, not a projectile: each tick the trigger's held, `beam_trace` (weapon.c) walks it from the muzzle a pixel at a time, up to 400 pixels, to the first solid tile, body, raised shield, part of the boss or furniture, and that takes the tick's damage. Its charge is ticks: one a tick it's on. Nothing travels, so `MAX_SPEED` doesn't come into it. To keep the walk cheap: the bodies it could reach are found once, with the range of tiles each one's box (or shield) covers; whether a tile is solid, and whether anything at all is in it (a body, furniture, the boss), is worked out once, as the beam enters it; and across a tile with nothing in it, the beam jumps straight to its last pixel there (a division each way), as stepping would have, so only the pixels of tiles with something in them are walked one by one. While it's on, the aim line uses the path the game traced, not a trace of its own. Measured at 386 speed in DOSBox-X, that took `beam_trace` from the busiest function in the bank-shot scene (10.8% of the time) to 3.1%, and the scene from 22.0 to 19.3 ms a frame; scenes without the laser cost exactly what they did. Glass and frames let it through, and it lights any gas it passes. **Mirrors** turn it: `/` and `\` where it crosses their diagonal, as a mirror at 45° would ((dx, dy) becomes (-dy, -dx), or (dy, dx)), and `M` off whichever face it meets, back from the pixel before; at most eight turns. It's drawn in yellow, a white point at each turn and a flickering flare where it ends, ringed light red on a tile it's cutting. With the laser in hand, the aim line is the same trace, dashed, so you can see where the mirrors will send it before you fire. On a body it's 2 a tick as a bullet hits, so each tick it has the small chance a bullet has of taking off the limb it's on. It isn't one of the five chosen at random each game: a `7` in a level file is always the laser, so a level has it only where it says so. The optics lab (level 9, made by `tools/levelgen/level9.py`) is its test sheet: lessons first (cutting, mirrors, gas, glass), then a bank shot off a mirrored ceiling, a concrete vault with a window, and a wooden watchtower to cut down.

**TNT** (since 0.23.0) is thrown, not fired: a charge leaves the hand at 4 px/tick and falls as a grenade does, but it doesn't bounce. It sticks to the first solid thing it touches, floor, wall or ceiling, a pixel short of it, and if that tile goes it falls again. Its fuse is 3 seconds, the weapon's life, counted down beside it in tenths, and its blast is 40 px across the tiles, 600 at the centre: brick and wood go for most of that, stone and steel only beside it (a tile or two), concrete and bedrock never. Around it is drawn a ring as far as the blast reaches a body's middle (`TNT_RING`, 48 px: `bodies_blast` reaches 8 further than the tiles), dotted in light cyan, flashing light red in its last second, and while you hold TNT the aim line is the arc it will fly, to where it will stick, with that ring there. Outside the ring you're safe; inside, your own blast hurts you as a rocket's does (a quarter), and at its centre that's still more than you have. A blast that reaches another charge sets it off a moment later, 4 ticks plus a tick for every 3 px between them, so a row of charges goes off one after another; a bullet that hits one sets it off at once. The charges are a pool of their own (`charges[]`, six), not projectiles, and while it's full another can't be thrown: nothing makes way for a lit fuse. Costs: a charge is a few tests a tick; `fx_explode` asks the six about each blast; a bullet asks them only when there are any. Measured at 386 speed in DOSBox-X: the ten benchmark scenes cost what they did without it (within 0.1 ms). Three charges against the stone wall (scene `tnt-chain`) average 18.3 ms a frame and the chimney coming down (`tnt-chimney`) 25.7; the frame they go off in is about 90-100 ms, most of it the tiles breaking and the structure repaired (logic, 28 ms) and the broken tiles drawn into the sheet (14 ms), as for any big blast. The rings were first drawn whole, and `gfx_circle` off the edge of the screen called `gfx_pixel` for each point: the top of the profile. Now the clipped circle tests each point inline, and a charge's ring is dotted, a point in three (`gfx_dotted_circle`), which took the scene from 22.1 ms a frame to 18.3. The blasting range (level 10, made by `tools/levelgen/level10.py`) is its test sheet, with TNT as its only weapon: a brick wall to bring down from its foot, a stone wall that needs a row of charges, grunts behind cover to throw over, a steel deck on one stone pillar, a gas store, a concrete bunker with a steel roof to blow a way in through and a door to blow a way out, and a chimney.

The waterworks (level 11, made by `tools/levelgen/level11.py`) is water's test sheet, its weapons fixed (`@WEAPONS FIXED`): a deep pool with the grenades at the bottom; a wooden hut, the flamer, and a tank of water over it; the flush, grunts between a pit and a tank on a plinth, whose glass shot sends the water through them and them into the pit, where they drown, and a door in the tank's back for TNT; a flooded cistern with a wooden floor over a drain, the Retrieve mission's key at its bottom, to drain with a charge or dive for; and a brick dam holding a reservoir over a valley with enemies in it, blown from a hill, then a swim to the far wall.

The acid works (level 12, made by `tools/levelgen/level12.py`) is acid's test sheet, its weapons fixed: a brick wall too high to climb standing in a pit, with acid behind glass at its foot, under a glass lid, to shoot and let eat the wall's foot out; a moat of acid too wide to jump under a tank of water, to shoot and swim across; grunts on a steel deck under a vat of acid, with a sump and drains below to take the acid away from the path; and a brick house with enemies in it and a vat on its roof, behind concrete parapets that keep the acid up there to eat its way in.

**Grenades** fly under gravity (`GRENADE_GRAVITY`, a little less than a body's, so they carry), bounce off walls and floors keeping 43% of their speed, roll to a stop, and go off when the fuse runs out, or at once if they touch an enemy. Lobbed, they reach over walls and onto platforms that a straight shot can't.

Recoil is a velocity: firing pushes the shooter back along the line of fire by that many px/tick. A bullet also pushes what it hits (its *knock*).

## Drawing, and getting it on the screen

**Frames are in the EGA's own format.** The EGA doesn't store a pixel as a byte: in mode 0Dh its memory is four *planes*, one for each bit of the colour, 8 pixels to a byte of each. Since 0.22.0 the game draws in that format too ([gfx.h](../src/gfx.h)), so nothing has to be converted on the way to the screen:
- **A word is 8 pixels.** A 32-bit `Planes` word holds 8 pixels side by side, its byte p their bits in plane p (bit 7 the leftmost). A pixel is drawn by masking it into its word (`GFX_PUT`), and a run of 8 by writing the word.
- **A frame is fixed to the world.** It's 200 lines of 64 words (41 used: 320 pixels panned up to 7; 64 so that a line's start is a shift, not a multiply). Word 0 starts at the camera's x rounded down to 8, and the screen starts `gfx_pan` pixels into it, the camera's x & 7, as the EGA's pel panning shows it. So the sheet copies into a frame in whole words, tiles land on whole words, and two frames from cameras a few pixels apart line up word for word.
- **The drawing calls are the same.** `gfx_rect`, `gfx_line`, `gfx_text` and the rest take screen pixels and clip to the screen; they add the panning themselves. Text on paper (`gfx_label`) is drawn in one pass, each word written once; a tile-sized pattern in one colour (gas, a creaking tile's dashes) is a word a row (`gfx_ink_tile`); hatching is spans through a mask of every other pixel.
- **Flames** are drawn as two patterns, one a colour, then a word a row; their random numbers are drawn in the same order as ever.
- **The palette is rearranged.** Which bit pattern shows as which colour is up to the palette registers, so the patterns are chosen to make the commonest changes touch the fewest planes, since each plane is a separate write to the card: the blue paper is 0000; light blue, light cyan, white and light red are one plane each; yellow and light green two. In the BIOS's order a yellow spark on blue paper changed all four. `gfx_pattern` and `gfx_colour_of` (gfx.c) translate; screenshots and read-backs translate back, so they show the real colours.
- **One renderer for everything.** The register, the settings sheet and the levels all draw this way, and the host build draws through the same code, unpacking a frame to a byte a pixel only for its screenshots and recordings (`gfx_unpack`). So `make shots` and the tours test exactly what DOS shows. It needs an EGA with 256 KB (or a VGA): three pages and room to scroll.

Each material at each damage stage, with each of the 16 combinations of outlined sides, is made once into an 8x8 block and packed into plane words as the level loads, so a tile is 8 words.

**The sheet.** Most of a frame is the same every time: the paper and its grid, the back walls, the room labels, the background drawings that don't move, and the tiles. So as a level starts, all of that is drawn once for the whole level into the *sheet* ([sheet.c](../src/sheet.c)), in plane words like a frame (a word a tile column a line: up to 320 KB). A frame starts as a copy of the window of it the camera sees: 41 words a line (or, with the camera still, only the words drawn over last time: below). Then, over that:
- the moving background: clouds, birds, the flare's flame (`props_draw(..., PROPS_MOVING)`), with the tiles in front of them copied back from the sheet (`sheet_restore`), so a cloud passes behind a building;
- what changes on the tiles (`world_draw_overlay`): creaking tiles shaking, belt chevrons, fire, gas. It looks only where these can be: the active part that `world_update` keeps for fire and gas, the creaking tiles' list, and the belts' part, found when the level is reset; a quiet screen looks at no tiles;
- furniture's fire, then gas, gibs, bodies, projectiles, particles, flashes, the annotations, the crosshair, the HUD.

Furniture itself is in the sheet too, drawn over the tiles, as it looks now: when a piece breaks, or gets badly damaged and is drawn fainter, its tiles are marked and the sheet drawn again there (`look_changed` in prop.c).

When a tile's look changes (it breaks, cracks or chars further, or a neighbour goes, changing its outline), world.c calls `sheet_mark` on it and its four neighbours. Before the next frame, `sheet_refresh` redraws, in each screenful of the level that has marks in it, only the parts round the marked tiles, and copies back only those tiles' words: one box round each run of rows with marks in it, a run ending at two rows without (since 0.23.0, for water: one box round all of them, with a reservoir's surface falling in one place and a valley's rising in another, took in all the still water between; and fixed bands of rows drew the paper and the notes once for each band when a blast changed the whole screen). A note's size is measured as the level is read, not each time it's drawn, and `gfx_text` skips a letter that's wholly off the screen or outside the part that's needed, rather than trying each of its pixels. The drawing knows what part is needed (`gfx_need_x0` to `gfx_need_y1`, gfx.h): the paper fills only that, the tile loops visit only the tiles in it and one round it, and captions, notes and props that lie wholly outside it are skipped. `/CHECKCELLS` draws each such screenful again whole afterwards and counts the tiles that differ from the sheet. If there isn't the memory for a sheet, or the camera is shaken off the level's edge, the static layer is drawn directly.

**Only what changed goes to the screen** ([screen.c](../src/screen.c)):
- **Marks, by the line, in blocks of 32 pixels.** Each of a frame's 200 lines has a mask of 11 bits, one for each 4 of its words. Every drawing call in gfx.c marks what it draws on, so nothing that draws has to remember to. A dimension line marks its one line, a label the 7 lines of its patch (with 8 x 8 cells, as before 0.22.0, they marked 8 and 16). A word not drawn on is the sheet's, so putting back or comparing the whole block is always right, and each mask's runs of words are in a table made once (`screen_runs`): no bits are looked for one by one. (0.22.0 marked single words, 41 bits a line: exact, but finding them cost more than the words it saved.)
- **Four frame buffers, in turn.** With three pages, the buffer a page last showed is never the one being drawn, so it's still there to compare with. Each buffer keeps its books: the words drawn on when it was drawn (*drawn*), those whose sheet changed since (*owed*: a tile broke), and the camera it was drawn from.
- **A frame begins as its buffer's last frame.** With the camera where it was then, only the blocks drawn on then, and owed, are copied back from the sheet (`sheet_draw_marked`; `restore_marked` in [planar.asm](../src/planar.asm)), a run of words at a time.
- **Only some words can differ** from what the page shows: those drawn on in this frame or in the page's last one, or owed by it. They're compared with the page's last frame (`compare_marked` and `scan` in planar.asm: `repe cmpsd`, 9 clocks a word on a 386), a run of words at a time, and of each word that differs, only the plane bytes that differ are listed, a list a plane. Then each plane's list is written (`send_writes`): the map mask is set four times a frame, and a pixel that changed one plane costs one write. Marking alone would send too much: the HUD, the labels and the dimension lines are drawn again every frame in the same place, and come out the same.
- **The HUD is a band** (`screen_band`): drawn last, covering its 9 lines, and the same picture until what it shows changes. Its lines aren't marked, aren't put back from the sheet, and aren't drawn again if the buffer holds that picture already; and they aren't compared with a page whose frame has the same band from the same camera. Where a line is compared with an old frame's band, it's compared whole, since a band's words aren't the sheet's though unmarked (a bug /CHECKSCREEN caught on the way).

**Hardware scrolling** ([plat_dos.c](../src/plat_dos.c)), the way Commander Keen ran on an 8088. With 256 KB the EGA has 64 KB in each plane, room for each page to be a window onto something bigger than the screen:
- **Wide lines.** The CRT controller's Offset register makes each line of video memory 42 bytes long (it counts in 2-byte words: 21). The screen shows 41 of them, 328 pixels: a frame's line, a word to a byte.
- **Panning.** The camera's x is a byte of video memory, times 8, plus 0-7 pixels: the attribute controller's *pel panning* register shifts the picture left by those pixels. Its y is a line. So each page has an *origin*, the address the screen starts from (CRT controller registers 0Ch and 0Dh), and when the camera moves, the origin moves with it: a line down is 42 bytes on, a byte across is 1. What's already in video memory stays where it is in the world.
- **What's sent when it moves.** A word can only differ from what the page showed if something was drawn on it, in this frame or (where it is now) in the page's last one; or the sheet changed there; or it wasn't on the screen before: new lines at the top or bottom, and the edge words the panning showed only part of. Frames are fixed to the world, so a word now is compared with the old frame's word dbyte words and dy lines on, exactly, and the old marks move with it (a shift of the line's mask).
- **The flip.** The start address is taken at the start of the next vertical retrace, but the panning at once. So when the panning changes, the start address is written first, and the panning once that retrace has begun, or the picture would jump sideways for a moment.
- **Wandering.** Each page has a third of each plane, 21,845 bytes, and the screen needs 8,400: room to scroll about 160 lines either way from the middle. When the origin would leave its third, what the page shows is moved within video memory so that the new origin is back in the middle (`relocate`). The EGA moves it four planes at once: in *write mode 1* (graphics controller register 5) a write puts down the *latches*, which the last read filled with that byte of each plane, so a byte is one read and one write. It has to be a byte at a time: a 16- or 32-bit read on the ISA bus is split into bytes, and leaves only the last one in the latches. Only when the camera jumps more than 4 bytes across or half a screen down (a restart, a new level) is the frame sent whole (`send_plane` in planar.asm).
- **Tiles that change while the camera moves.** Each frame keeps the words whose sheet has changed since it was drawn (*owed*). A change is recorded as a rectangle, and each other frame is owed it where it was on *that* frame's screen, from that frame's camera. (Past 512 changes in a frame, a big collapse, the other frames are given up.)
- **Shake stays on the level.** Past the level's edge there's no sheet, and a frame drawn without it can't be compared with anything, so it's sent whole. So the shaken camera is kept on the level, as the camera itself is, and near a wall the shake only moves away from it.

Video memory has to stay as it was left. So nothing else may write to it while a level is shown: a tour's progress, printed with `printf`, is drawn by DOS straight into video memory, with black behind it, and it stays there. On DOS, send a tour's output to a file (`BLUEPRT /LEVEL=LEVELS\PACK1\LEVEL1.TXT /TOUR=TOUR.TXT > TOUR.LOG`).

`BLUEPRT /CHECKCELLS` checks the marking: after every frame, any line with a word that differs from the sheet where the screen shows it but isn't marked drawn on is counted. It also checks what world.c keeps in step with the map (which tiles are solid, and the dimensions' edges) against the map itself. Something drawn without marking would leave a ghost on the screen; this finds it the frame it happens. Every scripted scene and tour should count 0. It also checks the sheet itself (above).

`BLUEPRT /CHECKSCREEN` (DOS) reads each page back from the EGA after it's sent, as the screen will show it (origin, panning and palette all), and counts the frames that don't match what was drawn. It also says how many frames were sent whole, and how many pages were moved. Every tour should count 0, with 3 sent whole (each page's first).

`BLUEPRT /FULL` sends every frame whole, to compare against.

There are three pages: the page about to be drawn was last shown two flips ago, so it's safe once the flip before last has taken effect. `plat_present` knows whether it has from a clock finer than the ticks, the timer chip's own counter: if a whole 60 Hz frame has passed since that flip, a retrace has certainly come and gone, and there's no waiting at all.

**Assembly, and the C it stands in for.** Three files, in Watcom's `wasm` (MASM syntax), each routine's registers declared by a `#pragma aux` beside its C prototype:
- [planar.asm](../src/planar.asm): putting the sheet back, comparing and listing the changed plane bytes, writing them, and sending a whole frame.
- [particles.asm](../src/particles.asm): the particles' commonest step (alive, in flight: gravity, drag and the move; smoke and fire stopping dead at a wall, fire trying to light it and the gas it's in through the same C functions the C calls, at the same point) and their commonest drawing (a point, a smoke cross, a flame of two pixels, inside the screen). Each does what it can from the first particle on, and hands the first it can't (one dying, resting, bouncing off a wall, a chip of debris, one at the screen's edge) to particle.c's C, which then calls it again from the next. Once the step has called into the C for a particle, it finishes that particle itself: handing it back would have the C do it all again. So the particles are taken strictly in order, which matters because the C draws random numbers, and the host build, which has only the C, plays and draws exactly the same: the tours and `make dosshots` check it.
- The numbers that make particles behave and look as they do aren't in the assembly. Gravity, drag, which kinds light gas, and each kind's look (its shape, colours, and the life at which they change) come from particle.c's tables (`ptypes[]`, `looks[]`), so they're tuned there as before. What the assembly does have is where things are in memory: the `Particle` and `Cell` structs and the map's width. particle.c checks those as it compiles (`STATIC_CHECK`, common.h): change a struct, and the build stops there until the `equ`s are changed to match.

## Speed

`make bench` (`BLUEPRT /BENCH`) draws every tick of ten scenes (level 1's start, its door and a gas fire (level 1 here and below is the first level as it was up to 0.18.0-alpha.4, kept for the scenes as `SCENES.TXT`, so the numbers still compare), the office, the jumbo's cabin, the rig's deck, the walker and the factory, and two with the camera moving: the jetpack and, since 0.19.0, the climb up the office block) and says where the time went, in DOSBox-X at the speed of each CPU. In 0.16.0, frames a second, before the sheet and the strips and after:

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

These are with every setting full (see below). The 486DX2 now draws faster than the screen refreshes, so some of its frames wait for a retrace. The game's logic is 3–24% of a frame, drawing half to three quarters, and getting it to the EGA a fifth to a half. Gas burning gains least, because its cost is the physics and the particles, not the background.

**Where a frame goes.** Since 0.17.3 the benchmark times each part of a frame with the PIT itself (`plat_clock`, 1,193,182 counts a second, where the game's ticks are 14 ms apart), and prints milliseconds a frame for each. The parts are the `PROF_` sections in plat.h, marked with `prof_mark`, which does nothing outside `/BENCH`:

| | |
|---|---|
| logic | `game_tick`: physics, AI, everything that happens |
| sheet | the frame begun as a copy of the sheet, changed tiles redrawn |
| world | fire, gas, creaking, props, machines, the boss |
| actors | gibs, bodies, projectiles, particles, flashes, pickups |
| notes | annotations, the mission's notes, the title block, the HUD |
| compare | which words may differ (`find_writes`; *cells* in the bench's output) |
| convert | comparing them, for the plane bytes that differ (`compare_marked`) |
| wait | waiting for a retrace, when the page might still be on the screen |
| send | copying to video memory, and the flip |

In DOSBox-X at 386DX-33 speed, level 1's start takes 33 ms: logic 2, sheet 3.8, world 4.5, actors 2.3, notes 9, compare 4, convert 5.6, send 1.4. The annotations are the biggest part of the drawing, and with the walker's parts list, 17.5 ms.

**Against 86Box and a real 386** (29 November 2026, 0.17.0, level 1's start; the 386 is the owner's):

| | still camera | sending every frame whole (`/FULL`) |
|---|---|---|
| DOSBox-X, 386DX-33 | 33 ms: drawing 19, to the screen 11 | 56 ms: to the screen 35 |
| 86Box, 386DX-33 (ASUS ISA-386C), IBM EGA | 34 ms: drawing 16, to the screen 16 | 71 ms: to the screen 52 |
| a real 386 | 139 ms: drawing 60, to the screen 75 | |

86Box charges the EGA on the ISA bus for its writes, so sending a whole frame costs half as much again as DOSBox says. The real 386 is about four times slower than 86Box's DX-33 at drawing too, which touches no hardware, so it's a slower 386 than that. (A later run on the same machine took half the time, 75 ms a frame at level 1's door; the first is unexplained.)

**On the real 386, 0.18.0-alpha.3** (cells, hardware scrolling, the HUD kept), against 0.17.3 on the same machine, ms a frame:

| | 0.17.3 | alpha.3 |
|---|---|---|
| the door | 75.1 | 73.7 |
| the office | 73.2 | 79.4 |
| the walker | 101.6 | 110.6 |
| gas burning | 130.2 | 143.6 |
| the jetpack climb, camera moving | 101.8 (`/NOSCROLL`) | 80.3 |

Moving, converting and sending fell from 42 ms to 12; choosing the cells cost 15–18 ms, against the old comparison's 12, so still scenes were no faster. On that machine the biggest part of a frame was *world* (fire, gas, furniture: 15–19 ms with furniture about), which is why furniture went into the sheet in alpha.4, and the cells' comparison into assembler.

**On the real 386, 0.19.0** (30 November 2026), against alpha.3 on the same machine, ms a frame:

| | alpha.3 | 0.19.0 | worst frame | sent whole |
|---|---|---|---|---|
| level 1's start | | 60.8 | 68.6 | 3 |
| the door | 73.7 | 69.1 | 119.1 | 3 |
| the office | 79.4 | 66.3 | 169.0 | 3 |
| the walker | 110.6 | 103.7 | 297.0 | 3 |
| gas burning | 143.6 | 138.8 | 344.5 | 3 |
| the jetpack climb, camera moving | 80.3 | 76.9 | 168.0 | 3 |
| the climb up the office block | | 72.6 | 136.3 | 3 (6 moved) |

Every scene sends a frame whole only for each page's first, as in DOSBox-X, and the climb moves its pages six times: the latch copy works on a real EGA, not only in an emulator. The office gains most (−17%), from furniture in the sheet. The real 386 takes about 1.8 times DOSBox-X's 386DX-33 (level 1's start: 61 ms against 33), and never waits for the retrace (`wait` 0.0): every scene is bound by its own work. Where that goes now: the notes (13–15 ms in most scenes, 30 with the walker's parts list), *world* (9–19 ms) and choosing the cells (11–15 ms) are the biggest parts of drawing, and in gas burning the logic (34 ms). The worst frames are two to three times the average, worst of all in gas burning and with the walker (not yet broken down: probably explosions and fire); they're the next thing a player would notice.

**On the real 386, 0.20.0-alpha.9** (30 November 2026), against 0.19.0 on the same machine, ms a frame:

| | 0.19.0 | alpha.9 | | worst frame, 0.19.0 | alpha.9 |
|---|---|---|---|---|---|
| level 1's start | 60.8 | 49.4 | -19% | 68.6 | 57.2 |
| the door | 69.1 | 56.5 | -18% | 119.1 | 99.8 |
| the office | 66.3 | 53.9 | -19% | 169.0 | 128.3 |
| the walker | 103.7 | 87.9 | -15% | 297.0 | 224.1 |
| gas burning | 138.8 | 120.3 | -13% | 344.5 | 271.0 |
| the jetpack climb, camera moving | 76.9 | 65.3 | -15% | 168.0 | 154.2 |
| the climb up the office block | 72.6 | 59.1 | -19% | 136.3 | 122.1 |

Still about 1.9 times DOSBox-X's 386DX-33 (level 1's start: 49 ms against 25.5), so what DOSBox-X measured carried over. Most still scenes now draw 17-20 frames a second. The worst frames are of two kinds. Some come a few ticks into a scene (the office, the jet's cabin, the rig, the factory: 128-143 ms), when every note and label is first drawn and sent: notes 36-39 ms, cells, convert and send 18, 20 and 32; a player sees that once, as the level appears. In play, the worst are the logic with many particles (gas burning: 129 ms with 617 particles) and the walker's parts list rewritten when a part is hit (notes 57 ms, logic 69 with 180 particles). On average the notes (7-14 ms, 27 with the walker), choosing the cells (9-12) and the sheet (about 8) are the biggest parts of drawing.

**The worst frames, broken down** (since 0.20.0-alpha.1 the bench prints the worst frame's sections as it does the average's, with its tick and how many particles and gibs there were). In DOSBox-X at 386DX-33 speed they came from three things: the sheet redrawing a whole screenful for one changed tile (41-56 ms in the office and on the rig; fixed in 0.20.0-alpha.1, now 4); particles (gas burning: logic 69-71 ms with 600-800 particles, the walker 42 with 180); and the notes and what they send (about 20 ms of notes and 20 of sending in one frame, when the labels move).

**Since 0.19.0, the bench also says** how many frames each scene sent whole and how many pages it moved (`whole`, `moved`), and its *worst* frame (after the first three, which fill the pages), since a hitch is what a player notices and an average hides it. A tenth scene, `climb` (36), flies the jetpack up the outside of the office block and falls back down: about 350 pixels each way, so its pages wander far enough to be moved. In DOSBox-X at 386DX-33 speed, 0.18.1 against 0.19.0:

| | sent whole | worst frame, ms |
|---|---|---|
| the walker | 38 → 3 | 167 → 142 |
| gas burning | 10 → 3 | 167 → 162 |
| the climb | 9 → 3 (6 moved) | 78 → 69 |
| the rocket jump | 10 → 3 | 123 → 123 |
| the grenade jump | 10 → 3 | 117 → 83 |

The averages hardly move in DOSBox (1–3%), which charges video memory like any other: a whole frame costs more on real hardware, and on the ISA bus most of all. The worst frames that don't change are other spikes (an explosion, the sheet redrawn), and DOSBox-X's clock comes in steps of about 16.7 ms, so read them roughly. Over every tour, each level now sends a frame whole only three times, each page's first.

**The bench's cameras are mostly still,** and a still camera is where the strips save most. To see the other case, a build that sent every frame as if the camera had moved drew 17–18 frames a second on a 386DX-33 (55 ms a frame, against about 33 ms still), 14 with the walker. Scrolling is now the slow case, and what [2 in the roadmap](roadmap.md#2-redrawing-only-what-changed) is for. `BLUEPRT /BENCH=n` times one scripted scene.

**0.22.0: frames in the EGA's planes** (2 December 2026). The renderer above, one for everything, with the assembly; and the logic's dearest searches made cheaper without changing what they find (the structure's reach, the dimensions' edges, the aim line by the tile, the hit tests only as far as the bodies go). Ideas from [a pull request](https://github.com/MaverickUK/Blueprint/pull/1) by Vetz (retrogcom on GitHub; Vetz on VOGONS), who measured his on a 486DLC and showed what was possible. In DOSBox-X at 386DX-33 speed, ms a frame:

| | 0.20.1 | 0.22.0 | | worst frame, 0.20.1 | 0.22.0 |
|---|---|---|---|---|---|
| level 1's start | 25.5 | 18.3 | -28% | 29.7 | 21.8 |
| gas burning | 61.3 | 47.0 | -23% | 133.4 | 109.0 |
| the door | 28.9 | 20.5 | -29% | 59.1 | 50.0 |
| the office | 27.0 | 19.1 | -29% | 66.7 | 60.9 |
| the jumbo's cabin | 27.2 | 17.4 | -36% | 75.5 | 56.9 |
| the rig's deck | 29.7 | 20.8 | -30% | 66.7 | 50.0 |
| the walker | 45.4 | 36.8 | -19% | 108.6 | 84.9 |
| the factory | 29.0 | 23.6 | -19% | 83.4 | 66.7 |
| the jetpack climb | 33.5 | 26.3 | -21% | 91.6 | 51.3 |
| the climb up the office block | 29.7 | 21.6 | -27% | 62.4 | 46.2 |

**0.22.1** (2 December 2026): marks in blocks of 32 pixels with a table of runs, particle marks without `bts`, smoke and fire stopped at a wall handled in the assembly, flames as patterns, and `rnd()` and `vrnd()` inline (defined once, in common.h). Level 1's start 16.1 ms (-37% against 0.20.1), gas burning 43.1 (-30%), the door 17.9 (-38%), the office 16.7 (-38%), the jumbo's cabin 15.4 (-43%), the rig's deck 18.5 (-38%), the walker 34.2 (-25%), the factory 20.9 (-28%), the jetpack climb 23.8 (-29%), the climb 19.8 (-33%).

**0.22.4, and what it taught** (2 December 2026): the last ideas from the pull request, each removing a multiply, a divide or a square root a real 386 pays for and DOSBox-X counts as one instruction: each kind of particle's drag as a table, a gas blast's damage to the tiles round it kept for its radius and damage, damage over armour as a table (`armoured[]`), and a tile's damage stage by comparisons. On the real 386 they made no difference at all: every scene within ±1.6% of 0.22.3, half up and half down, gas burning's logic 18.8 ms in both. A 386's `imul` stops early with a small multiplier (a drag fits in 8 bits: nearer 10 clocks than 38), and gas blasts (at most three an update, every fourth tick) and hits are too few to show in a frame. So 0.22.5 took the drag tables and the blast cache out again (code for nothing), and kept the armour table and `stage_of`, which are smaller and no less clear. The lesson, from all of 0.22 on the real machine: what pays is less work and less memory traffic (fewer tiles searched, fewer words compared, fewer bytes sent, fewer lookups), not one instruction swapped for a cheaper one; and the real 386's profile, like DOSBox-X's, says where the work is (particles drawn and moved, frames compared, rectangles and labels).

**0.22.3** (2 December 2026): which tiles are solid kept as a grid of bytes (`world_solid_at`, rows of 256), so asking is one look, for the particles' assembly and every `world_solid` in C; and the tiles with a measured edge kept as bits along rows and down columns (`world_dims_down` and the rest), so finding the dimensions after a change passes 32 tiles at a time where there are none. Both are kept by world.c where tiles change (`remove_tile`, `set_edges`, `world_reset`), and `/CHECKCELLS` checks both against the map every frame. In DOSBox-X at 386 speed: the start 15.9 ms, gas burning 40.1 (worst 71.7), the door 17.7, the walker 32.7 (worst 83.4), the climb 18.5 (worst 37.2).

**On the real 386, 0.22.1** (2 December 2026), against 0.20.0-alpha.9 on the same machine, ms a frame:

| | alpha.9 | 0.22.1 | | worst frame, alpha.9 | 0.22.1 |
|---|---|---|---|---|---|
| level 1's start | 49.4 | 31.8 | -36% | 57.2 | 36.9 |
| the door | 56.5 | 35.7 | -37% | 99.8 | 75.6 |
| the office | 53.9 | 34.7 | -36% | 128.3 | 124.7 |
| the walker | 87.9 | 68.4 | -22% | 224.1 | 156.9 |
| gas burning | 120.3 | 86.0 | -29% | 271.0 | 214.2 |
| the jetpack climb, camera moving | 65.3 | 49.5 | -24% | 154.2 | 97.7 |
| the climb up the office block | 59.1 | 42.4 | -28% | 122.1 | 93.3 |

The jumbo's cabin 31.5, the rig's deck 37.2, the factory 42.8. Most still scenes now draw 26-31 frames a second, against 17-20. The real 386 is twice DOSBox-X's 386DX-33 in every scene (it was 1.9 times), so what DOSBox-X measured carried over. Its profile of gas burning (`/PROFILE`) matches DOSBox-X's function for function, nearly to the percent (particle drawing 8.5% against 8.6%, comparing 8.4% against 8.8%, the particles' step 6.8% against 6.9%), so `tools/profile.sh` is a fair guide to the real machine. The worst frames are now of two kinds: the logic when something breaks (gas burning, 130 ms of a 214 ms frame; the office, 72 of 125: the structure's search for support, and the particles), and a level's first few frames, when every note and label is drawn and sent for the first time (about 30 ms of notes and 45 of comparing and sending), which a player sees once, as the level appears.

**On the real 386, 0.22.2 and 0.22.3** (2 December 2026), against 0.22.1 and 0.20.0-alpha.9 on the same machine, ms a frame:

| | alpha.9 | 0.22.1 | 0.22.2 | 0.22.3 | | worst frame: alpha.9 | 0.22.1 | 0.22.2 | 0.22.3 |
|---|---|---|---|---|---|---|---|---|---|
| level 1's start | 49.4 | 31.8 | 31.8 | 31.9 | -35% | 57.2 | 36.9 | 37.0 | 37.7 |
| gas burning | 120.3 | 86.0 | 81.9 | 79.0 | -34% | 271.0 | 214.2 | 149.0 | 129.7 |
| the door | 56.5 | 35.7 | 35.4 | 35.1 | -38% | 99.8 | 75.6 | 76.3 | 73.4 |
| the office | 53.9 | 34.7 | 34.4 | 33.1 | -39% | 128.3 | 124.7 | 99.8 | 85.5 |
| the jumbo's cabin | | 31.5 | 31.5 | 30.3 | | | 99.8 | 99.8 | 71.3 |
| the rig's deck | | 37.2 | 37.3 | 36.1 | | | 99.9 | 99.8 | 85.5 |
| the walker | 87.9 | 68.4 | 66.8 | 64.9 | -26% | 224.1 | 156.9 | 157.7 | 142.6 |
| the factory | | 42.8 | 42.8 | 41.4 | | | 114.1 | 114.1 | 85.5 |
| the jetpack climb, camera moving | 65.3 | 49.5 | 49.2 | 46.2 | -29% | 154.2 | 97.7 | 96.2 | 85.5 |
| the climb up the office block | 59.1 | 42.4 | 42.1 | 38.9 | -34% | 122.1 | 93.3 | 93.5 | 76.2 |

The repair of the structure (0.22.2) did what it was for: gas burning's worst frame fell from 214 ms to 149, its logic from 130 ms to 25, and the office's worst frame's logic from 72 ms to 5; the averages hardly moved, as breaks are occasional. The solidity grid and the dimensions' bits (0.22.3) did better here than in DOSBox-X: 3-8% off most averages (DOSBox-X: 1-6%) and 10-28% off several worst frames, since what they save is memory lookups and divides, which a real 386 pays for and DOSBox-X counts as one instruction each. Against alpha.9, most scenes take 61-66% of the time, the walker 74%, and gas burning's worst frame under half.

Read the real 386's worst frames to about a tick (14.3 ms): many come out as whole multiples of one (71.3, 85.5, 99.8, 114.1), as if the benchmark's clock there sometimes only counts ticks, so a difference of one step may be nothing. The averages, over hundreds of frames, aren't affected. Run the benchmark from the game's own directory (`BLUEPRT /BENCH > BENCH.TXT`): DOS doesn't redirect what a batch file's commands print, so `BP223 /BENCH > BENCH.TXT` leaves an empty file. And write the disk cache out (`SMARTDRV /C`) before switching off, or a file written just before can be lost.

DOSBox-X counts instructions, so it undersells most of this: there are no multiplies or divides left in the drawing and the hot logic (a 386 takes 9-38 clocks to multiply and 43 to divide, DOSBox one), no conversion, and a quarter to a half fewer writes to the card on the ISA bus. A real 386 should gain more.

**Where the time goes, function by function.** `BLUEPRT /BENCH=n /PROFILE=PROF.BIN` (DOS) samples, a thousand times a second, the instruction the timer interrupted (Watcom hands an interrupt function the registers it interrupted); `tools/profile.py build/BLUEPRT.MAP PROF.BIN` turns the samples into functions, with the link map (linked with `option statics`, so static functions are in it). `tools/profile.sh n [386|486|486dx2]` does both in DOSBox-X. The frame timings of a profiled run are wrong (the timer runs fast); the shares aren't. On a real PC, copy PROF.BIN back and run profile.py on it.

**Small things that count on a 386:**
- **No divides in the drawing.** A 386 or 486 takes 43 clocks to divide (DOSBox, and a modern machine, count it as one instruction, so neither shows it). Text found each glyph's pixels with `i / 3` and `i % 3`, two divides a pixel, and dashed lines took `n % (on + off)` a pixel. Glyphs are now 15-bit masks, drawn a row at a time with shifts; dashed lines keep a counter.
- **The walker's pose** (hips, knees, feet and each part's centre) is worked out once and kept until it moves (`pose_update` in boss.c); its parts list is kept as pixels until a part is hit; each enemy's tag is written only when its health changes.
- **A breach's pull** (0.23.0-alpha.14) is asked for by every particle, piece and body each tick while the breach is open, so the part that depends only on the breach (how far it has weakened, `BREACH_PULL * ticks / BREACH_TICKS`) is kept in it and worked out once a tick, a divide saved on each. At 386 speed in DOSBox-X the space station's window shot out (`station-window`, the busiest of its scenes) is 32.9 ms a frame (worst 86.6), within what the other levels cost. In its profile `world_suction` is second, at 5.7%, behind the sheet's `scan` (7.2%), and the C step of the particles (`update_one`, which stands in for the assembly while a breach is open) 3.4%. The lab emptying through the airlock (`station-airlock`) is 32.2 ms (worst 83.1), and the reactor purged (`station-purge`) 22.5 ms (worst 30.3).

The blueprint look (0.2.0) cost about 15% against the plain look before it: the paper's grid, the outlines and the annotations. Waiting for the retrace costs nothing. The physics is cheap, even with hundreds of particles and a gas fire. The cost is pixels.

Read the numbers with care:
- **DOSBox's cycles count instructions, not real time.** A memory access costs the same as a register operation, and so does a `rep stosd` over 64 KB. On a real 386, with slow memory, reads and writes count for more, and video memory on the ISA bus most of all, so "to the screen" will take longer there.
- **So compare runs with each other, and check anything close on real hardware** or a cycle-accurate emulator like 86Box.

Read the strips' gain with the most care, because DOSBox gets it wrong both ways:
- **It flatters the comparison.** DOSBox charges `repe cmpsd` a cycle a word; a real 386 takes 9 clocks, against about 20 for the loop it replaced. So the comparison costs a real machine more than it costs DOSBox.
- **It undersells the saving.** DOSBox charges a write to video memory like any other. On a real machine an ISA write to the EGA takes several times longer than a read from RAM, so not sending 80% of the frame saves more there.

Real hardware or 86Box will say which wins by how much. Moving, a frame costs what it always did.

One experiment that lost: drawing empty tiles instead of clearing the frame first was slower, because hundreds of small copies cost more than one big clear (the sheet replaced both).

What's planned to make a 386 smooth, including the Keen-style hardware scrolling and redrawing only what changed, is in [roadmap.md](roadmap.md).

### Settings

The register's settings sheet ([settings.c](../src/settings.c), kept in `BLUEPRT.CFG`) trades looks for speed. Each changes only what's drawn, never the game, so the scripted scenes, tours and benchmark ignore the file and take settings only from the command line (`/DETAIL=`, `/LETTERBOX`, `/HALF`):

| | |
|---|---|
| Detail: full, essential, off | which annotations: *essential* drops the dimension lines and the walker's parts list and height; *off* keeps only the aim line |
| Screen: full, letterbox | 16-row bands, top and bottom, that don't scroll: the HUD and the sheet's title. `gfx_view_top` and `gfx_view_bottom` tell `plat_present` which rows show the level; when the camera moves, only those are sent whole, and the rest is compared |
| Particles: all, half | every other particle is drawn, chosen as each is spawned (so none flicker as the pool is packed) |

On a 386DX-33 in DOSBox-X, all three together (a 386's defaults) take the walker from 20 to 22 frames a second and gas burning from 15 to 17; the other scenes, with still cameras, hardly change, because there was little left to save. The letterbox alone saves about 2 ms of a 55 ms frame while scrolling, and costs a little with the camera still (the bands are drawn, and the strips had already skipped those rows). DOSBox undersells the letterbox: what it saves is writes to video memory, which DOSBox charges as cheap. A background setting was planned too, but the sheet made the background all but free, so it would save nothing.

With no `BLUEPRT.CFG`, `plat_cpu` decides: a 386 starts with essential detail, the letterbox and half the particles, and anything faster with everything full. It tells them apart as Intel said to before the CPUID instruction: a 486 can set the alignment-check flag, bit 18 of EFLAGS, and a 386 can't.

## Testing

- `make shots`: the scripted scenes from the host build. Look at them after a change to the drawing or the physics.
- `BLUEPRT /LEVEL=F /MAP=M.BIN`: the whole level drawn as it starts (with `/TOUR`, as the tour leaves it), put together from frames as the game draws them, for `tools/dump2png.py` to make a PNG: to see a level whole while making it.
- `make dosshots`: the same in DOSBox-X, read back from the EGA's planes. They're identical to the host's, byte for byte (compare the PNGs): this checks the whole video path, the assembly against the C, and that the game is deterministic across compilers. (Up to 0.21.0 the scenes where anything moved didn't match: C leaves the order of a call's arguments to the compiler, and Watcom and clang handed a call's random numbers to different arguments. Now no expression calls `rnd()` or `vrnd()` twice: see common.h.)
- The tours: on the host and in DOS their logs must match (where the player is, each second), and with `/CHECKSCREEN /CHECKCELLS` count 0.
- `tools/profile.sh n`: where scene n's time goes, by function (see Speed).
- `BLUEPRT /CHECKREACH` (with a tour or a scene): the structure's repair checked against the whole search after every break. Every tour should count 0.
- `tools/smoke.sh`: plays the real loop with keys typed into DOSBox-X's keyboard, which the demos don't use, and checks Esc returns to DOS after the right number of seconds.
- `make bench`: before and after anything meant to be faster.
