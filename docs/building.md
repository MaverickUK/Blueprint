# Building Blueprint

[← Back to the README](../README.md)

## What you need

- **[Open Watcom v2](https://github.com/open-watcom/open-watcom-v2):** unpacked in `~/opt/openwatcom`, or say where with `WATCOM=`.
- **GNU make:** `mingw32-make` on Windows.
- **[DOSBox-X](https://dosbox-x.com),** to run it.
- **For the scripted scenes and videos:** a C compiler for the machine you're on (gcc or clang), Python 3, and ffmpeg.

```sh
make                # build/BLUEPRT.EXE (DOS/32A bound in), with the levels next to it
tools/run.sh        # play it in DOSBox-X, as a 486DX2-66 (or: tools/run.sh 386)
```

It's a 32-bit protected-mode program: Open Watcom C, running under the DOS/32A extender, for a 386 or later. It plays smoothly on a 486; a 386 manages 12 to 14 frames a second for now (see [Speed](design.md#speed)).

## On a real PC

Copy `BLUEPRT.EXE` and `SOUNDS.DAT` to one directory, and `levels/` beside them as `LEVELS` (the map packs' folders in it), and run `BLUEPRT`. The DOS/32A extender is bound into the EXE, so nothing else is needed. It needs an EGA with 256 KB of video memory (the most an EGA could have; every VGA has it), and a mouse driver for aiming; without one, you aim straight ahead. For a Sound Blaster (2.0 or later), DOS's `BLASTER` setting has to say where it is, as its install sets it: `SET BLASTER=A220 I5 D1`. On a newer PC with SBEMU or VSBHDA, see [Sound on a newer PC](playing.md#sound-on-a-newer-pc). Each [release](https://github.com/MaverickUK/Blueprint/releases) has these files zipped, ready to run.

## Releases

GitHub Actions ([`.github/workflows/build.yml`](../.github/workflows/build.yml)) builds every push and pull request on Linux, with the same Open Watcom build pinned (2026-11-01), runs every demo scene on the host build as a test, and keeps the zip and the screenshots with the run. To publish a version, push its tag:

```sh
git tag -a v0.20.0 -m "Blueprint 0.20.0" && git push origin v0.20.0
```

The tag has to match `src/version.h`. The release gets the zip, and its notes from that version's section of `CHANGELOG.md`; a version with a `-` (`0.20.0-alpha.1`) is a pre-release. Edit the notes on GitHub afterwards if they want a shorter summary.

## Tools

| | |
|---|---|
| `make host` | the same game built with this machine's C compiler (gcc or clang): no screen, for the scripted scenes |
| `make shots` | screenshots of the scripted scenes (`BLUEPRT /DEMO=n`), from the host build, in `build/shots/` |
| `make dosshots` | the same through DOSBox-X, read back from the EGA's memory; they match the host's byte for byte |
| `make bench` | the frame rate at 386 and 486 speeds, and where the time goes |
| `tools/profile.sh n` | where benchmark scene n's time goes, function by function, in DOSBox-X (`BLUEPRT /BENCH=n /PROFILE=F.BIN` on a real PC, then `tools/profile.py build/BLUEPRT.MAP F.BIN`) |
| `tools/smoke.sh` | plays the real loop in DOSBox-X with typed keys, through the register, and checks Esc gets back to DOS |
| `tools/video.sh [PACK/LEVELn]` | a video of each level (or that one, `TRAIN/LEVEL3`) being played, from its scripted tour in `tools/tours/PACK/`, in `build/video/` (needs ffmpeg) |
| `make sounds` | makes the sound effects again (`tools/soundgen.py`, into `data/SOUNDS.DAT`) after a change to their recipes |
| `tools/check_levels.py` | checks level files for spawns and furniture with nothing under them |
| `tools/editor.py --serve` | builds the level editor (`editor/`, with the palette from the sources) into `build/editor` and serves it on http://localhost:8000 ([levels.md](levels.md#the-editor)) |
| `tools/levelgen/` | the scripts that made levels 2 to 5 (they overwrite them: edit the levels by hand after) |

How the game works inside is in [design.md](design.md).
