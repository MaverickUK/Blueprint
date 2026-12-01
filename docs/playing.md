# Playing Blueprint

[← Back to the README](../README.md)

## Controls

| | |
|---|---|
| A / D or ← → | walk |
| W, ↑ or Space | jump (let go early for a lower jump) |
| S or ↓ | duck, while held: behind low cover, out of sight |
| jump again in the air | jetpack, while held |
| mouse | aim |
| left button or Ctrl | fire |
| right button or Left Shift | shield, while held: it faces the way you aim, so it goes overhead against a falling roof, or under you, over a grenade, for a jump |
| 1 – 6 | pistol, shotgun, machine gun, rockets, flamer, grenades |
| mouse wheel | the next or the previous weapon you have shots for (needs a wheel-aware mouse driver, such as CuteMouse, or DOSBox-X's own: MS-DOS's `MOUSE.COM` has no wheel). In DOSBox-X, set `mouse_wheel_key=0` in its `[sdl]` section, or it turns the wheel into the arrow keys: jump and duck |
| R | restart the level |
| F1 | frame rate and particle count |
| Esc | back to the level register; there, quit |

Every shot pushes you back, so each weapon handles differently:
- *The shotgun* fired at the floor lifts you.
- *A rocket* at your feet is a jump. It costs you a quarter of the damage it does to anyone else.

**Gas** from a holed canister chokes whoever's in it, you too: it drains your health while your head is in it. Lit, it explodes, and anyone in it dies. Grunts **take cover** behind low walls: they duck, and come up to shoot. So do troopers, who also carry a shield and grenades (the fortress, below).

**Ducking** lowers you from 22 pixels tall to 14, and you walk slowly. Behind a wall a tile high, right up against it, enemies can't see you or hit you, and you can't shoot over it either: stand up to shoot, and duck again. Ducked, you can crawl under anything two tiles up, such as the block on the yacht's bridge. A jump stands you up, once you're out from under it.

Your aim is a dashed line, labelled with what it will hit and how much is left of it. For grenades it's the arc the shell will fly.

## The register and the levels

The game starts at the drawing register: the levels, listed as the sheets of a drawing set.
- *Choosing:* up and down (or W and S, or the mouse) choose a sheet, left and right choose a mission, and Enter, Space or a click opens it.
- *Leaving:* Esc in a level comes back to the register.
- *Settings:* down past the last sheet is the SETTINGS row; Enter or a click opens the settings sheet. There, up and down choose a setting, left, right or Enter change it, and Esc goes back. They're kept in `BLUEPRT.CFG`.

| Setting | | |
|---|---|---|
| Sound | off; PC speaker; Sound Blaster | starts on the Blaster if there is one |
| Detail | full; essential; off | *Essential* keeps what you play by (the aim and what it's on, enemy tags, the warnings, the walker's numbered parts) and drops the dimension lines, the walker's parts list and its height. *Off* keeps only the aim line |
| Screen | full; letterbox | the letterbox puts the HUD in a band at the top and the sheet's title in one at the foot, so there's less to send to the screen while you move |
| Particles | all; half | half draws every other spark and puff of smoke; they all still burn and light gas |

None of them changes the game, only what's drawn. Until you change one, a 386 starts with essential detail, the letterbox and half the particles, and anything faster with everything full.

| | |
|---|---|
| 1 Test range | a guided course: a numbered note at each lesson, the weapons handed out one at a time, live fire at the end |
| 2 Office block | four floors of offices, furniture and windows, a stairwell up the left end |
| 3 Jumbo jet | an airliner on the apron: up the steps, along two decks, down into the hold |
| 4 Yacht | moored at a quay: aft deck, salon, bridge, sun deck, and the cabins below |
| 5 Oil rig | steel decks over the sea, gas tanks everywhere, a crane and a flare stack |
| 6 Walker | the first boss, a walker of numbered parts |
| 7 Factory | abandoned: a conveyor under presses that crush, a boiler room filling with gas, a furnace |
| 8 Fortress | concrete nothing breaks: a moat, a gate, a courtyard and a keep, held by troopers |

**The test range** teaches the game a lesson at a time, each with a numbered note on the drawing, and each obstacle needs what its note has just shown: jumping, ducking, glass (thin, double and thick), wood, brick and the shotgun, a door and the machine gun, a bridge longer than wood can span, the flamer, gas, the jetpack (fuel first) up a tower to the rockets, then down a shaft to a tunnel back underneath: a steel bulkhead, grenades, aluminium and frames, health and the shield. Only then, behind a door, live fire: four grunts behind low walls and a brute. The way out is up a shaft to the start, through a wooden hatch. Outside free play the weapons are where the notes say.

![The test range: the glass lesson, the thick pane shattering](img/test-range.png)

**In the factory**, the presses flash red just before they come down: run under while they're up. The boiler room's pipes are leaking, so it fills with gas, which chokes. The furnace next door is behind a door; open it and the two meet.

**In the fortress**, almost nothing breaks: the walls are concrete. Cover is everywhere, for both sides: low walls to duck behind, crenellations on the wall walk. **Troopers** hold it: a machine gun, a shield and grenades. In the open they keep the shield up towards you between bursts, so shoot when it drops, or get a grenade or a rocket round it. Go to ground behind cover and they lob a grenade over it at where they last saw you: when one lands, move. Only the gates (yellow), the barracks, the canisters, the brick, the windows, the hatch to the roof and the armoury's steel shutter (a blast opens it) break.

![A trooper in the fortress's courtyard, its shield up between bursts](img/trooper.png)

**Levels 9 to 18 play at other scales.** The tiles and you are always the same size, so the scale on the title block says what you are: at 1:5 a 9 cm figure inside a PC, at 1:1000 an 18 m giant in a city, and the drawing measures in centimetres or tens of metres to match. Inside the 486, you climb the expansion cards and jet between the drive bays. In the loft railway the scenery is balsa: the flamer burns it down round you. The greenhouse is thin glass that shatters a pane at a time. In the coal mine, timber props hold the roof up: fire or a blast takes one, and the roof comes down. The space station has a quarter of the gravity, so recoil is how you get about, and shooting through its skin lets the air out, pulling everything loose towards the hole. On the bridge, a blast cuts a hanger and the deck between falls. In the fireworks works, powder (magenta) blows and sets off the powder beside it, along fuses in the ground from store to store; shoot a gap in a fuse to stop a chain. In the tower going up, a blast cuts a crane's cable and its load falls on whoever's under it. In the container port you're the size of the walker, which is there too. And in the city everything breaks. Every level, whole, is on [the level maps](maps.md).

**The walker** keeps its distance and fires bursts and mortars. Its hull is armoured until you shoot out the vent on its back, which only opens for a couple of seconds after each salvo. Shoot off a leg and it falls over; then get round behind it.

## Missions

| | |
|---|---|
| Free play | every weapon, no objective |
| Clear the sheet | destroy every enemy (and the boss) |
| Against the clock | the same, in a time limit |
| Reach | get to the place marked on the drawing |
| Retrieve | find the item and bring it back to where you started |
| Demolition | break a share of the level (the city's 40%) before the time runs out; levels without a quota are cleared instead |

The objectives are the drawing's notes, in the bottom left, struck through as they're done. A place to go has a marker in the level, and an arrow at the edge of the screen when it's out of sight. When every note is done, the drawing is stamped APPROVED, with your time, kills, accuracy and the tiles you destroyed. Enter goes on to the next sheet. Against the clock, running out of time gets it REJECTED.

**Pickups.** Outside free play you start with only the pistol, which never runs out.
- *Weapons:* each game, three of the other five weapons are chosen at random, at least one of them rockets or grenades, and placed in the level. Each pickup is good for a few shots: the HUD shows how many are left, and when a weapon runs dry you're back on the pistol.
- *Health* gives back 35 HP.
- *Shield* gives back 50 of the shield's strength, and mends it if it was broken.

## From the command line

| | |
|---|---|
| `BLUEPRT` | start at the register |
| `BLUEPRT /LEVEL=LEVEL3.TXT` | play one level straight away, in free play (Esc quits) |
| `BLUEPRT /LEVEL=LEVEL3.TXT /MISSION=n` | the same as mission n: 1 clear the sheet, 2 against the clock, 3 reach, 4 retrieve, 5 demolition |
| `... /DETAIL=ESSENTIAL /LETTERBOX /HALF` | play with these settings this time, instead of `BLUEPRT.CFG`'s (`/DETAIL=FULL`, `ESSENTIAL` or `OFF`) |

`tools/run.sh 486dx2 LEVEL3.TXT` does the same in DOSBox-X.
