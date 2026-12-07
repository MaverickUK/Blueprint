<p align="center"><img src="docs/img/logo.svg" alt="Blueprint: a physics shooter for DOS" width="100%"></p>

A side-scrolling platform shooter for DOS built around physics and particle effects. Recoil throws you about, walls blast open, buildings collapse when you cut what holds them up, wood burns and gas explodes. It's all drawn as an annotated blueprint in beautiful 16 colour EGA.

<p align="center"><a href="https://www.youtube.com/watch?v=3McXPRz7_0E"><img src="https://img.youtube.com/vi/3McXPRz7_0E/hqdefault.jpg" alt="Watch Blueprint in action on YouTube" width="480"></a><br><a href="https://www.youtube.com/watch?v=3McXPRz7_0E">▶ Watch it in action on YouTube</a></p>

| | |
|---|---|
| ![A rocket through the house's wall brings the house down](docs/img/rocket-after.png) | ![Gas from a canister, lit with the flamer](docs/img/gas-fire.png) |
| ![The walker, the first boss, its parts numbered](docs/img/walker.png) | ![Inside the jumbo jet](docs/img/jumbo.png) |

## Play

Download the latest [release](https://github.com/MaverickUK/Blueprint/releases), unzip it, and run `BLUEPRT` in [DOSBox-X](https://dosbox-x.com) or on a real vintage PC. Choose a level and a mission, then: A and D to walk, W to jump (again in the air for the jetpack), S to duck and use the mouse to aim and fire ([Full controls](docs/playing.md))

### Minimum specs
- 386 processor (486 recommended)
- EGA graphics card with 256KB of video memory
- PC Speaker sound (Sound Blaster also available)

## Build

With [Open Watcom v2](https://github.com/open-watcom/open-watcom-v2) and GNU make:

```sh
make            # build/BLUEPRT.EXE
tools/run.sh    # play it in DOSBox-X
```

## More

- [Playing](docs/playing.md): controls, the levels, missions and pickups
- [Building](docs/building.md): the toolchain, running on a real PC, and the tools
- [Making levels](docs/levels.md): the level file format
- [Gallery](docs/gallery.md): more screenshots
- [How it works](docs/design.md) · [Roadmap](docs/roadmap.md) · [Changelog](CHANGELOG.md)
