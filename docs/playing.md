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
| right button or Left Shift | shield, while held |
| 1 – 6 | pistol, shotgun, machine gun, rockets, flamer, grenades |
| R | restart the level |
| F1 | frame rate and particle count |
| Esc | back to the level register; there, quit |

Every shot pushes you back, so each weapon handles differently:
- *The shotgun* fired at the floor lifts you.
- *A rocket* at your feet is a jump. It costs you a quarter of the damage it does to anyone else.

**Gas** from a holed canister chokes whoever's in it, you too: it drains your health while your head is in it. Lit, it explodes, and anyone in it dies. Grunts **take cover** behind low walls: they duck, and come up to shoot.

**Ducking** lowers you from 22 pixels tall to 14, and you walk slowly. Behind a wall a tile high, right up against it, enemies can't see you or hit you, and you can't shoot over it either: stand up to shoot, and duck again. Ducked, you can crawl under anything two tiles up, such as the block on the yacht's bridge. A jump stands you up, once you're out from under it.

Your aim is a dashed line, labelled with what it will hit and how much is left of it. For grenades it's the arc the shell will fly.

## The register and the levels

The game starts at the drawing register: the levels, listed as the sheets of a drawing set.
- *Choosing:* up and down (or W and S, or the mouse) choose a sheet, left and right choose a mission, and Enter, Space or a click opens it.
- *Leaving:* Esc in a level comes back to the register.
- *Sound:* down past the last sheet is the SOUND row: left and right choose off, the PC speaker, or a Sound Blaster (if you have one). It starts on the Blaster if there is one.

| | |
|---|---|
| 1 Test range | everything to try: glass, a door, gas, a wooden bridge, a house to bring down |
| 2 Office block | four floors of offices, furniture and windows, a stairwell up the left end |
| 3 Jumbo jet | an airliner on the apron: up the steps, along two decks, down into the hold |
| 4 Yacht | moored at a quay: aft deck, salon, bridge, sun deck, and the cabins below |
| 5 Oil rig | steel decks over the sea, gas tanks everywhere, a crane and a flare stack |
| 6 Walker | the first boss, a walker of numbered parts |

Things to try in the test range:
- Shoot the glass.
- Shoot out the balcony's support and drop it on the grunt below.
- Shoot the house's door until it bursts.
- Let the gas out of a canister and light it.
- Burn the wooden bridge.
- Blast through the steel wall with rockets; nothing else dents it.

**The walker** keeps its distance and fires bursts and mortars. Its hull is armoured until you shoot out the vent on its back, which only opens for a couple of seconds after each salvo. Shoot off a leg and it falls over; then get round behind it.

## Missions

| | |
|---|---|
| Free play | every weapon, no objective |
| Clear the sheet | destroy every enemy (and the boss) |
| Against the clock | the same, in a time limit |
| Reach | get to the place marked on the drawing |
| Retrieve | find the item and bring it back to where you started |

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
| `BLUEPRT /LEVEL=LEVEL3.TXT /MISSION=n` | the same as mission n: 1 clear the sheet, 2 against the clock, 3 reach, 4 retrieve |

`tools/run.sh 486dx2 LEVEL3.TXT` does the same in DOSBox-X.
