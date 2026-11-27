# How Chaos works

## The shape of it

```
main.c      the command line and the main loop
game.c      a level being played: the player's controls, each tick, the camera, the HUD
world.c     the tile grid: materials, collision, damage, doors, fire and gas
body.c      the player and the enemies: movement, AI, damage, dismemberment, drawing
weapon.c    the weapon profiles, firing, projectiles in flight
particle.c  sparks, blood, debris, smoke, fire, shell cases
gib.c       tumbling pieces: limbs, heads, dropped guns
fx.c        explosions, flashes, screen shake
gfx.c       drawing into the frame buffer (320x200, a byte a pixel), and a 3x5 font
demo.c      scripted scenes, for screenshots and timing
plat_dos.c  the hardware: EGA, keyboard, timer, mouse            (DOS build only)
plat_host.c no hardware: for the scripted scenes on a modern PC  (host build only)
```

Everything but `plat_dos.c` is plain C with no DOS in it. It draws into `gfx_fb` and reads an `Input`; [plat.h](../src/plat.h) is the whole interface to the machine. So the same game builds with gcc on a modern machine (`make host`), which runs the scripted scenes in a blink, gives the compiler a second opinion, and checks the DOS build: the screenshots from both match byte for byte.

## 32-bit, protected mode

PetiteGUI is a 16-bit real-mode program for any 8088. Chaos is different: it's for a 386 or later, so it's built as a 32-bit protected-mode program (`wcc386`, the flat model) and started by a *DOS extender*, DOS/32A, which switches the CPU into protected mode, runs the program, and passes DOS and BIOS calls back down to real mode. The program gets:

- one flat address space, with no segments, no `far`, and no 64 KB limits: the particle pool, the level and the frame buffer are just arrays;
- 32-bit `int`s, which is what fixed-point maths wants;
- the first megabyte mapped where it really is, so video memory is a pointer to `0xA0000`.

Interrupt handlers are still written as Watcom `__interrupt` functions and installed with `_dos_setvect`; the extender sends hardware interrupts to them whichever mode the CPU is in. DOS/32A is free and open source and comes with Open Watcom: it runs DOS/4G-style ("LE") programs, which is what `system dos4g` makes, and is smaller and quicker than DOS/4GW. `DOS32A CHAOS` runs it; the extender can be bound into the EXE later with its `SB` tool.

## Time: fixed ticks

The game runs at 70 ticks a second, always. The timer chip (the PIT) is sped up from its usual 18.2 Hz to 70 Hz, and our handler counts ticks; it still calls the BIOS's handler every 18.2th of a second, so DOS's clock keeps time. The main loop runs as many ticks as have passed (at most 4, after which it slows down rather than jump) and then draws one frame. A slow machine draws fewer frames, but things move at the same speed, and the physics, being stepped by a fixed amount, behaves the same on every machine. It's also deterministic: a scripted scene plays the same every time, on DOS or the host.

## Numbers: fixed point

There's no floating point: a 386 has no FPU unless someone fitted a 387. Positions and velocities are `int`s in 24.8 fixed point, so `FIX(1)` (256) is one pixel and a velocity of 128 is half a pixel a tick. Angles are bytes (256 to the circle) with a sine table; directions are unit vectors scaled by 256. See [common.h](../src/common.h).

Gravity is 46 (0.18 px/tick²); a jump takes off at 922 (3.6 px/tick) and rises about 36 pixels, four and a half tiles. Nothing goes faster than 7 px/tick, less than a tile, so nothing passes through a wall between ticks; bullets, which are faster, are moved in steps of 3 pixels.

## The world

The level is a grid of 8x8 tiles, read from a text file. Each cell has a material, hit points, fire and gas.

| | material | hit points | armour | |
|---|---|---|---|---|
| `#` | bedrock | | indestructible | |
| `S` | steel | 30 | 16 | bullets do nothing; about 4 rockets |
| `s` | stone | 120 | 4 | |
| `B` | brick | 40 | 2 | a rocket blows a hole |
| `W` | wood | 24 | 1 | burns |
| `G` | glass | 4 | 1 | one shot |
| `D` | door | 90 | 2 | the whole door shares the damage, and bursts into chunks |
| `C` | canister | 6 | 1 | lets out gas |

Bullet and blast damage is divided by the armour (rounding down), so a weak weapon against a strong wall does nothing at all. A damaged tile shows cracks at two thirds and a third. A broken tile throws debris (chips of its own colours that bounce, settle and fade) and dust.

**Doors.** All the door tiles that touch share their hit points: hitting any of them damages the whole door. When it breaks, every tile bursts into its four quarters, 4x4 chunks thrown the way the shot was going, which bounce, settle on the floor and fade after about 3 seconds.

**Fire and gas** move 17.5 times a second (every 4th tick), and only in the rectangle of the map where something is burning or there is gas, so a quiet level costs nothing.

- A burning wooden tile throws flames and smoke, loses a hit point now and then (about 4 seconds to burn through), and lights the wood next to it: upwards most readily, down least. Burnt through, it leaves flames in the air for a moment.
- Gas spreads into the air around it, upwards a little faster, and slowly thins away. Fire particles, flames, the flamer and explosions light it. Burning gas flashes through the cloud cell by cell; where it was dense (40 or more) it explodes, damaging walls and throwing bodies, up to 3 blasts a sweep.
- Bodies standing in or against fire catch fire: they burn for a while, take damage, and (enemies) run about.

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
| chunk | a 4x4 piece of a broken door | bounces, settles, fades after about 3 seconds |

A particle that has settled stops being simulated until it dies or its floor goes.

## Bodies and dismemberment

The player and the enemies are the same thing, a `Body`: a 6x22 box for physics, and parts for drawing (a head, a torso, two arms and two legs). Each tick it wants to move left or right, jump and fire. The player's keys set those wants; for an enemy, the AI does. Walking accelerates up to a top speed, and friction on the ground slows anything faster, such as recoil. In the air there's only a little drag, so recoil carries you.

A bullet that hits a body hurts it and pushes it. If the body can lose parts (enemies always; the player only at a quarter of their health or less), the part at the height it hit may come off: the chance is 3% a point of damage (2% for the head). A blast can take off every part. A part that comes off becomes a gib with the body's velocity plus the hit's, spinning and bleeding; the gun goes with the front arm. Without a head or both legs a body dies. Losing one leg halves your speed and lowers your jump; losing your gun arm means firing from the hip with the other hand, which is slower and wilder. An enemy that loses its gun arm stops shooting.

A body that dies from a blast flies apart. Otherwise it keels over as one plank, the way it was hit, with its head and gun falling beside it. Gibs vanish after 5 or 6 seconds, flickering for the last half second.

Enemies patrol, turning at walls and edges, and look for you every 8 ticks along a line of sight (walls and glass block it). Once they see you they wait for their reaction time, then shoot. Brutes come at you; grunts stand. On fire, they run about.

## Weapons

A weapon is a row of numbers in [weapon.c](../src/weapon.c), the *profile*:

| | every | pellets | spread | speed | damage | recoil | |
|---|---|---|---|---|---|---|---|
| pistol | 16 ticks | 1 | small | 7 px/tick | 12 | 0.6 | |
| shotgun | 48 | 8 | wide | 6 ± 1 | 7 each | 2.5 | a shotgun jump |
| machine gun | 5 | 1 | some | 7.5 | 6 | 0.4 a shot | sustained fire pushes you steadily |
| rockets | 55 | 1 | none | 3, speeding up to 6 | 160 at the centre | 2.0 | blast radius 30 px |
| flamer | 2 | 1 | wide | 3.5, slowing | 2, and sets things alight | 0.1 | floats up |

Recoil is a velocity: firing pushes the shooter back along the line of fire by that many px/tick. A bullet also pushes what it hits (its *knock*).

## Drawing, and getting it on the screen

Each frame is drawn into `gfx_fb`, 320x200 at a byte a pixel: clear it, the visible tiles (each material at each damage stage is made once into an 8x8 block, and copied a row at a time), gas (an ordered dither, denser where the gas is), gibs, bodies, projectiles, particles, flashes, the crosshair, the HUD.

The EGA doesn't store pixels as bytes. In mode 0Dh its memory is four *planes*, one for each bit of the colour number, with 8 pixels in a byte of each, so one frame is 4 x 8000 bytes. `plat_present` converts with a table of *pairs* of pixels:
- Two neighbouring pixels, read as a 16-bit word, make a number below 0x1000, which is the index.
- An entry holds both pixels' colour bits, packed as the first two pixels of a byte in each of the four planes.
- Four lookups (the next pair is the same entry shifted right by 2, and so on), ORed together, give 8 pixels: a byte for each plane.

The loop is the hottest code in the game, so it's written by hand in [planes.asm](../src/planes.asm). Watcom's version of the same C ran out of registers and spilled to the stack. Then each plane is copied to video memory, picking the plane with the sequencer's map mask.

There's room in video memory for several frames, so it draws into one while the other is shown (*page flipping*), and then tells the CRT controller where the new one starts. The controller takes the new address at the next vertical retrace. The old page can't be drawn on until that has happened, or you'd see it being drawn, so `plat_present` waits for a retrace if one may not have happened yet. It knows from a clock finer than the ticks: the timer chip's own counter. If a whole 60 Hz frame has passed since the flip, there's no waiting at all. So a frame that takes a little longer than a retrace isn't held back to half the refresh rate.

## Speed

`make bench` (`CHAOS /BENCH`) draws every tick of three scenes and says where the time went, in DOSBox-X at the speed of each CPU:

| | frames a second | the game | drawing | to the screen |
|---|---|---|---|---|
| 386DX-33 | 14 – 17 | 2 – 10% | 36 – 40% | 49 – 60% |
| 486DX-33 | 27 – 34 | 2 – 11% | 36 – 41% | 47 – 60% |
| 486DX2-66 | 47 – 60 | 3 – 7% | 32 – 35% | 57 – 64% |

60 is the EGA's refresh rate, so the 486DX2-66's fastest scenes are as fast as can be shown. The physics is cheap, even with hundreds of particles and a gas fire. The cost is pixels: drawing 64,000 of them a frame, then converting and copying them all to the EGA.

Read the numbers with care:
- **DOSBox's cycles count instructions, not real time.** A memory access costs the same as a register operation, and so does a `rep stosd` over 64 KB. On a real 386, with slow memory, reads and writes count for more, and video memory on the ISA bus most of all, so "to the screen" will take longer there.
- **So compare runs with each other, and check anything close on real hardware** or a cycle-accurate emulator like 86Box.

One experiment that lost: drawing empty tiles instead of clearing the frame first was slower, because hundreds of small copies cost more than one big clear.

What's planned to make a 386 smooth, including the Keen-style hardware scrolling and redrawing only what changed, is in [roadmap.md](roadmap.md).

## Testing

- `make shots`: the scripted scenes from the host build. Look at them after a change to the drawing or the physics.
- `make dosshots`: the same in DOSBox-X, read back from the EGA's planes. They should be identical to the host's (compare the PNGs): this checks the whole video path, and that the game is deterministic across compilers.
- `tools/smoke.sh`: plays the real loop with keys typed into DOSBox-X's keyboard, which the demos don't use, and checks Esc returns to DOS after the right number of seconds.
- `make bench`: before and after anything meant to be faster.
