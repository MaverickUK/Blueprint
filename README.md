# Blueprint

A side-scrolling platform shooter for DOS PCs with EGA graphics, about physics: recoil, particles that bounce and smoke, walls you can blast through and buildings that collapse when you do, wood that burns, gas that explodes, doors you shoot to pieces and enemies that come apart. It's drawn as an annotated blueprint: your aim is a dashed line labelled with what it'll hit and how much is left of it, or for the grenade launcher the arc the shell will fly.

It's a 32-bit protected-mode program (Open Watcom C, the DOS/32A extender) for a 386 or later. It plays smoothly on a 486; a 386 manages 12 to 14 frames a second for now (see [Speed](docs/design.md#speed)).

| | |
|---|---|
| ![A grenade lobbed onto a platform: its arc, dotted](docs/img/grenade.png) | ![Two pistol shots cut a balcony loose: it creaks, then falls](docs/img/collapse.png) |
| ![Gas from a canister, lit with the flamer](docs/img/gas-fire.png) | ![A rocket through the house's wall brings the house down](docs/img/rocket-after.png) |
| ![The level's title block, as the level starts](docs/img/title.png) | ![Flying with the jetpack](docs/img/jetpack.png) |
| ![Inside the office block: desks, chairs, lights and pictures](docs/img/office.png) | ![A desk shot to pieces](docs/img/furniture.png) |
| ![The drawing register: choose a level](docs/img/register.png) | ![Inside the jumbo jet: seats, lockers, the galley, the hold below](docs/img/jumbo.png) |
| ![The yacht at its quay](docs/img/yacht.png) | ![The oil rig's decks and gas tanks](docs/img/rig.png) |
| ![The walker, the first boss, its parts numbered, with the aim line on its front leg](docs/img/walker.png) | |

## Playing

| | |
|---|---|
| A / D or ← → | walk |
| W, ↑ or Space | jump (let go early for a lower jump) |
| jump again in the air | jetpack, while held |
| mouse | aim |
| left button or Ctrl | fire |
| right button or Left Shift | shield, while held |
| 1 – 6 | pistol, shotgun, machine gun, rockets, flamer, grenades |
| R | restart the level |
| F1 | frame rate and particle count |
| Esc | back to the level register; there, quit |

Every shot pushes you back, so weapons handle differently: the shotgun fired at the floor lifts you, and a rocket at your feet is a jump (it costs a quarter of the damage it does to anyone else). In the first level: shoot the glass, shoot out the balcony's support and drop it on the grunt below, shoot the house's door until it bursts, let the gas out of a canister and light it, burn the wooden bridge, and blast through the steel wall with rockets (nothing else dents it).

It starts at the drawing register, a list of the levels as sheets of a drawing set: choose one with the arrow keys (or W and S) or the mouse, and open it with Enter, Space or a click. Esc goes back to the register. There are six levels:

| | |
|---|---|
| 1 Test range | everything to try: glass, a door, gas, a wooden bridge, a house to bring down |
| 2 Office block | four floors of offices, furniture and windows, a stairwell up the left end |
| 3 Jumbo jet | an airliner on the apron: up the steps, along two decks, down into the hold |
| 4 Yacht | moored at a quay: aft deck, salon, bridge, sun deck, and the cabins below |
| 5 Oil rig | steel decks over the sea, gas tanks everywhere, a crane and a flare stack |
| 6 Walker | the first boss: a walker of numbered parts. Shoot off a leg to bring it down, get behind it to the vent, then the hull |

`BLUEPRT /LEVEL=LEVEL3.TXT` plays one level straight away (and Esc quits), as does `tools/run.sh 486dx2 LEVEL3.TXT`.

**Missions.** Choose one on the register with left and right before you open a level:

| | |
|---|---|
| Free play | every weapon, no objective |
| Clear the sheet | destroy every enemy (and the boss) |
| Against the clock | the same, in a time limit |
| Reach | get to the place marked on the drawing |
| Retrieve | find the item and bring it back to where you started |

Outside free play you start with the pistol, which never runs out, and pick up others in the level: three of the five, chosen at random each game, each pickup good for a few shots. There's health and shield to pick up too. The objectives are the drawing's notes, bottom left; when they're all done the drawing is approved, with your time, kills, accuracy and the tiles you destroyed, and Enter goes on to the next sheet.

Levels are text files, one character a tile, with `@` lines at the top for the title block that shows as the level starts (its title, drawing number, scale and so on) and the missions' places: see the key at the top of [levels/LEVEL1.TXT](levels/LEVEL1.TXT). `BLUEPRT /LEVEL=MINE.TXT` plays another in free play; add `/MISSION=n` (1 to 4) for a mission.

## Building

You need [Open Watcom v2](https://github.com/open-watcom/open-watcom-v2) (unpacked in `~/opt/openwatcom`, or say where with `WATCOM=`), GNU make (`mingw32-make` on Windows), and [DOSBox-X](https://dosbox-x.com) to run it.

```sh
make                # build/BLUEPRT.EXE, with DOS32A.EXE and the levels next to it
tools/run.sh        # play it in DOSBox-X, as a 486DX2-66 (or: tools/run.sh 386)
```

On a real PC, copy `BLUEPRT.EXE`, `DOS32A.EXE` and the `LEVEL*.TXT` files to one directory and run `DOS32A BLUEPRT`. It needs an EGA or VGA, and a mouse driver for aiming (without one, you aim straight ahead).

## Tools

| | |
|---|---|
| `make host` | the same game built with this machine's C compiler (gcc or clang): no screen, for the scripted scenes |
| `make shots` | screenshots of the scripted scenes (`BLUEPRT /DEMO=n`), from the host build, in `build/shots/` |
| `make dosshots` | the same through DOSBox-X, read back from the EGA's memory; they should match the host's byte for byte |
| `make bench` | the frame rate at 386 and 486 speeds, and where the time goes |
| `tools/smoke.sh` | plays the real loop in DOSBox-X with typed keys, through the register, and checks Esc gets back to DOS |
| `tools/video.sh [n]` | a video of each level (or level n) being played, from a scripted tour in `tools/tours/`, in `build/video/` (needs ffmpeg) |
| `tools/check_levels.py` | checks level files for spawns and furniture with nothing under them |
| `tools/levelgen/` | the scripts that made levels 2 to 5 (they overwrite them: edit the levels by hand after) |

How it works: [docs/design.md](docs/design.md). What's next: [docs/roadmap.md](docs/roadmap.md).
