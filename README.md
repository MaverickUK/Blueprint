# Blueprint

A side-scrolling platform shooter for DOS PCs with EGA graphics, about physics: recoil, particles that bounce and smoke, walls you can blast through and buildings that collapse when you do, wood that burns, gas that explodes, doors you shoot to pieces and enemies that come apart. It's drawn as an annotated blueprint: your aim is a dashed line labelled with what it'll hit and how much is left of it, or for the grenade launcher the arc the shell will fly.

It's a 32-bit protected-mode program (Open Watcom C, the DOS/32A extender) for a 386 or later. It plays smoothly on a 486; a 386 manages 12 to 14 frames a second for now (see [Speed](docs/design.md#speed)).

| | |
|---|---|
| ![A grenade lobbed onto a platform: its arc, dotted](docs/img/grenade.png) | ![Two pistol shots cut a balcony loose: it creaks, then falls](docs/img/collapse.png) |
| ![Gas from a canister, lit with the flamer](docs/img/gas-fire.png) | ![A rocket through the house's wall brings the house down](docs/img/rocket-after.png) |
| ![The level's title block, as the level starts](docs/img/title.png) | ![Flying with the jetpack](docs/img/jetpack.png) |
| ![Inside the office block: desks, chairs, lights and pictures](docs/img/office.png) | ![A desk shot to pieces](docs/img/furniture.png) |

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
| Esc | quit |

Every shot pushes you back, so weapons handle differently: the shotgun fired at the floor lifts you, and a rocket at your feet is a jump (it costs a quarter of the damage it does to anyone else). In the first level: shoot the glass, shoot out the balcony's support and drop it on the grunt below, shoot the house's door until it bursts, let the gas out of a canister and light it, burn the wooden bridge, and blast through the steel wall with rockets (nothing else dents it).

There are two levels: the first (`LEVEL1.TXT`) is a test range, and the second (`LEVEL2.TXT`) an office block, four floors of furniture and windows to shoot to pieces, with a stairwell up the left end: `BLUEPRT /LEVEL=LEVEL2.TXT`, or `tools/run.sh 486dx2 LEVEL2.TXT`.

Levels are text files, one character a tile, with `@` lines at the top for the title block that shows as the level starts (its title, drawing number, scale and so on): see the key at the top of [levels/LEVEL1.TXT](levels/LEVEL1.TXT). `BLUEPRT /LEVEL=MINE.TXT` plays another.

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
| `tools/smoke.sh` | plays the real loop in DOSBox-X with typed keys, and checks Esc gets back to DOS |

How it works: [docs/design.md](docs/design.md). What's next: [docs/roadmap.md](docs/roadmap.md).
