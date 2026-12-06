# CLAUDE.md: context for working on Blueprint

Blueprint is an experiment: a side-scrolling platform shooter for DOS with EGA graphics (mode 0Dh, 320×200, 16 colours; an EGA with 256 KB, or any VGA), about physics: recoil, particles, destructible tiles, fire, gas, doors you shoot down, dismemberment. Written in C, built with Open Watcom v2 as a 32-bit protected-mode program run by DOS/32A, tried in DOSBox-X. It should run on a 386, and certainly on a 486. How it works: [docs/design.md](docs/design.md); what's next: [docs/roadmap.md](docs/roadmap.md).

The owner is an experienced software architect (C#/.NET, TypeScript, Python) who is new to DOS and to C on old hardware. Explain DOS- and hardware-specific decisions briefly, and favour clear, idiomatic code over clever code.

## Scope

Gameplay and the physics engine first. The look is an annotated blueprint (docs/design.md, "The look"): blue paper, hatched materials, line-drawn bodies, annotations drawn from the game's own data. Keep to its palette: blue, light blue, light cyan and white for the drawing, yellow for guns and aim, light green for gas, light red and yellow for what the violence makes.

## Rules

- **C89 style for `wcc386`:** declarations at the top of a block. `int` is 32 bits (on the host too), so fixed-point maths fits in `int`.
- **No floating point.** Fixed point, 8 bits of fraction (`FIX`, `UNFIX`, `FMUL` in `common.h`); byte angles with `SIN`/`COS`.
- **The game is pure C; only `plat_dos.c` (and its `planar.asm`) touches hardware.** Everything else draws into a frame (`gfx_frame`, in the EGA's planes: gfx.h) and reads an `Input`, so it also builds on the host (`make host`), whose screenshots unpack the same frames. Keep it that way.
- **Fixed 70 Hz ticks.** Logic runs per tick, drawing per frame; nothing in the logic may depend on the frame rate.
- **Deterministic.** Game logic uses `rnd()`; drawing uses `vrnd()` and never `rnd()`, so how many frames are drawn can't change the game. Never two calls of either in one expression (C leaves the order of a call's arguments open: Watcom and clang differ); draw them into locals first. `make dosshots` must match `make shots` byte for byte, and the tours must play the same in DOS as on the host.
- **Nothing moves faster than 7 px/tick** (`MAX_SPEED`, the particle clamp): less than a tile, so nothing tunnels through walls. Projectiles step 3 px at a time.
- **Gameplay numbers live in tables**: `materials[]` (world.c), `weapons[]` (weapon.c), `kinds[]` (body.c), `ptypes[]` (particle.c). Tune there, and keep the tables in docs/design.md matching.
- **Every feature pays its way on a 386.** Performance is part of the design of a new weapon, material, hazard or effect, not a pass afterwards:
  - `make bench` before and after: the standard scenes must not get slower. A feature that is unused must cost nothing.
  - Give it a benchmark scene of its own when it is at its busiest, and run `tools/profile.sh` on that scene. Nothing new should top the profile.
  - Do per-tile work per tile, not per pixel. Skip what's empty. Bound every loop by a pool or a table.
  - Something that can't be made cheap enough is rated in docs/design.md as for faster machines (a 486 or better), and is kept out of the levels a 386 should play.
  - Put the numbers in docs/design.md (Speed) and in the changelog.
- **Pools are fixed arrays** (particles, gibs, projectiles, bodies), packed with swap-remove; when full, something old makes way.
- **Watcom keywords:** `near`, `far`, `huge` and friends can't be names, even in a 32-bit build.

## Toolchain

- `make` (`mingw32-make` on Windows): Open Watcom in `~/opt/openwatcom`, or `WATCOM=`. On Windows the WinLibs `mingw32-make` and gcc are in `%LOCALAPPDATA%/Microsoft/WinGet/Packages/BrechtSanders.WinLibs…/mingw64/bin`; DOSBox-X comes from scoop (`tools/dosbox.sh` finds it).
- `make shots`: every demo scene from the host build, in `build/shots/`. After any change to drawing or physics, take them and look; copy good ones to `docs/img/` when they show something new.
- `make dosshots`: the same through DOSBox-X; compare with `cmp` against the host shots.
- `tools/smoke.sh`: the real game loop with typed keys. Run it after any change to `plat_dos.c` or `main.c`.
- `make bench`: before and after anything meant to make it faster. DOSBox counts instructions, not memory timing, so a change that saves memory accesses may show little there, and the reverse (see docs/design.md, Speed).
- Assembly (Watcom's `wasm`, MASM syntax): `src/planar.asm`, sending frames (`plat_dos.c`), and `src/particles.asm`, the particles' commonest step and drawing (`particle.c`, which has the C for the host and for what the assembly hands back). Registers are declared by each `#pragma aux`; struct layouts the assembly assumes are checked with `STATIC_CHECK`; gameplay numbers stay in the C tables. Change one, and run `make dosshots` and the tours in DOS.
- `tools/profile.sh n`: where benchmark scene n's time goes, by function, in DOSBox-X. Before optimising anything, look here first.
- `tools/run.sh [386|486|486dx2|fast]`: play it.
- `make sounds` (`tools/soundgen.py`): the sound effects, into `data/SOUNDS.DAT`, which is committed so building needs no Python. Change a sound there, and keep the order of `SND_` in `src/sound.h` the same as the file's. Sound never feeds back into the game.
- `tools/video.sh [PACK/LEVELn]`: MP4s of the levels played by the scripted tours in `tools/tours/PACK/` (format in `src/tour.h`), in `build/video/`. Levels are in map packs, a folder each in `levels/` with a `SET.TXT` (docs/levels.md); the build copies them to `build/LEVELS/`. Tours are chaotic: change one step and everything after it plays out differently, so check the progress it prints (and a contact sheet) after any change to a tour, or to the physics.
- From Git Bash on Windows, pass the host build `-DEMO=` rather than `/DEMO=` (MSYS turns `/…` into a path).

## Versioning

SemVer in `src/version.h` and a [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) section in `CHANGELOG.md` for every version. Any change to `src/`, `levels/` or the `Makefile` bumps the version and adds to the changelog in the same commit.
