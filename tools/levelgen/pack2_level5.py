# Writes levels/PACK2/LEVEL5.TXT: the space station, at 1:100. Aluminium modules in orbit,
# joined by tubes and by trusses of frames, with solar arrays (thick glass) on them; no
# ground at all, the earth far below. Gravity is a quarter of the earth's (@GRAVITY 25): a
# jump takes you to the ceiling, and recoil is how you get about (the shotgun fired down
# throws you up). Outside is vacuum (@VACUUM): shoot through a module's skin, a window or
# a door, and the air rushes out through the hole for a few seconds, taking bodies and
# debris with it.
#
# Revision B, after A (0.21.0's level 13), with the controls:
#   - The lab's airlock has a real outer door now: a gate, worked by the AIRLOCK lever over
#     the porch outside it, where the truss arrives. There's no air in the airlock; the
#     inner door is a door, to shoot down, and the lab's air goes out through it. With the
#     outer door shut, what it takes piles up in the airlock; open, it goes out into space,
#     past whoever's on the porch.
#   - The reactor's PURGE lever, under its roof by the tube from the lab, opens a hatch in
#     its floor onto space: the air goes, and the guards round the core with it.
#   - The command module's windows come down to its upper deck, so that shooting them out
#     takes the bridge's crew with the air (in A they were a row too high, and the crew
#     stayed pinned under the sill). A step outside the reactor's door, to stand on.
#   - The edges are open (@EDGES OPEN): fall or be blown off the sheet and you're lost in
#     orbit, as is anyone else. In A they were bedrock, and the bottom was a floor.
#   - The weapons are fixed: the shotgun at the start, for its recoil.
#
# Run from the repo root: python3 tools/levelgen/pack2_level5.py. It overwrites the file:
# once the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 50
S = Sheet(W, H)


def module(x0, x1, y0, y1, name):
    """A module: a shell of aluminium, air inside (the back wall)."""
    S.box(x0, x1, y0, y1, 'A')
    S.back_fill(x0 + 1, x1 - 1, y0 + 1, y1 - 1)
    S.label((x0 + x1) // 2, y0 + 2, name)


def opening(x0, x1, y0, y1):
    """A way through a shell (where a tube joins it): air, inside."""
    S.fill(x0, x1, y0, y1, '.')
    S.back_fill(x0, x1, y0, y1)


# ---- The docking module, where you start, and the tube to the habitat
module(4, 28, 18, 30, 'DOCKING')
S.put(8, 29, 'P')
S.put(12, 29, '2')
S.put(24, 29, 'g')
S.fill(16, 18, 26, 26, 'A')                     # a console to stand on
S.put(17, 25, 'j')
S.fill(4, 4, 22, 25, 'D')                       # the docking port: a door to space
S.fill(4, 4, 27, 28, 'H')                       # a porthole
S.box(29, 44, 23, 28, 'A')                      # the tube
S.label(36, 22, 'TUBE')

# ---- The habitat: two decks
module(45, 76, 12, 30, 'HABITAT')
opening(28, 45, 24, 27)                         # the tube's ends, through both shells
S.fill(46, 70, 21, 21, 'A')                     # the upper deck, a gap at its end to go up
S.fill(76, 76, 16, 18, 'H')                     # a window, out to the truss
S.fill(50, 52, 29, 29, 'A')                     # bunks
S.put(56, 29, 'g')
S.put(66, 29, 'b')
S.put(72, 29, '+')
S.put(50, 20, 't')
S.put(62, 20, '3')
S.put(68, 20, 'g')
S.back(58, 20, 'b')                             # a bunk (furniture), and a table
S.back(48, 29, 't')

# ---- The truss out to the lab: frames, solar arrays on it
for x in range(77, 80):
    S.put(x, 17, 'F')
S.fill(80, 92, 17, 17, 'A')                     # and its deck, a porch at the lab's outer door
S.fill(80, 89, 9, 9, 'H')                       # a solar array above the truss
S.fill(84, 85, 10, 16, 'F')
S.fill(80, 89, 26, 26, 'H')                     # and one below it
S.fill(84, 85, 18, 25, 'F')
S.put(86, 8, 'j')                               # fuel, on the top array

# ---- The lab, its airlock on the truss side
module(93, 119, 8, 24, 'LAB')
S.fill(93, 93, 14, 16, '.')                     # the outer door: a gate (control.c puts it)
S.line('GATE 93 14 3 L')
S.put(92, 11, 'A')                              # and its lever, outside, on a bracket over
S.line('LEVER 92 12 L AIRLOCK')                 # the porch (from inside you can't hit it)
S.fill(97, 97, 9, 17, 'A')                      # the airlock's inner wall ...
S.fill(97, 97, 14, 17, 'D')                     # ... and inner door
S.back_fill(94, 96, 9, 23, '.')                 # the airlock: no air in it, its floor level
S.fill(94, 96, 17, 23, 'A')                     # with the porch, so what's blown out goes
S.back_fill(97, 119, 18, 23)
S.fill(98, 118, 18, 18, 'A')                    # the lab's floor, a hatch down to the reactor
S.fill(113, 116, 18, 18, '.')
S.put(102, 17, 'g')
S.put(110, 17, 't')
S.put(106, 17, '5')
S.put(117, 17, '+')
S.fill(100, 101, 16, 17, 'C')                   # oxygen bottles: gas
S.fill(119, 119, 11, 13, 'H')                   # a window
S.label(112, 20, 'STORES')
S.put(100, 23, '=')
S.put(108, 23, 'g')

# ---- The reactor module, under the lab: the tube down to it
S.fill(112, 112, 25, 27, 'A')
S.fill(117, 117, 25, 27, 'A')
module(108, 150, 28, 42, 'REACTOR')
opening(113, 116, 24, 28)
S.line('FURNACE 128 39 0')                      # the core, always burning
S.fill(126, 131, 37, 37, 'S')                   # its shielding
S.fill(126, 126, 38, 40, 'S')
S.fill(131, 131, 38, 40, 'S')
S.fill(138, 140, 40, 41, 'C')                   # its fuel
S.fill(110, 118, 35, 35, 'A')                   # a gallery
S.put(120, 41, 'b')
S.put(116, 41, 'g')
S.put(135, 41, 't')
S.put(145, 41, '4')
S.put(147, 41, '+')
S.put(110, 34, 'j')
S.fill(150, 150, 33, 36, 'D')                   # an airlock door out to the command truss,
S.fill(151, 153, 37, 37, 'A')                   # with a step outside it (rev. B)
S.fill(133, 136, 42, 42, '.')                   # the purge hatch, in the floor onto space,
S.line('HATCH 133 42 4 U')                      # between the core and its fuel
S.line('LEVER 121 29 U PURGE')                  # under the roof, by the tube from the lab

# ---- The command module, up on its own, reached from outside
module(124, 154, 4, 18, 'COMMAND')
S.fill(124, 124, 12, 16, 'D')                   # its door, from space
S.fill(130, 130, 19, 27, 'F')                   # the truss down to the reactor
S.fill(148, 148, 19, 27, 'F')
S.fill(126, 152, 12, 12, 'A')                   # its upper deck, the bridge
S.fill(126, 129, 12, 12, '.')
S.put(140, 11, 't')
S.put(148, 11, 'g')
S.put(136, 17, 'b')
S.put(150, 17, '6')
S.put(144, 17, '+')
S.label(139, 7, 'BRIDGE')
S.back(134, 11, 'd')
S.back(144, 11, 'd')
S.fill(154, 154, 8, 11, 'H')                    # its windows, down to the deck (rev. B): shot,
                                                # they take the bridge's crew with the air

# The edges are open (rev. B): fall, or be blown, off the sheet and you're lost in orbit
S.line('EDGES OPEN')

# outside: grunts on the hulls, in vacuum
S.put(60, 11, 'g')
S.put(20, 17, 'g')
S.put(100, 7, 'g')

# ---- Space: stars all over, the earth far below
for y in range(3, 47, 7):
    for x in range(6 + (y * 7) % 13, W - 4, 26):
        if S.L.b[y][x] == '.' and S.at(x, y) == '.':
            S.back(x, y, 'y')
S.back(80, H - 2, 'E')

S.datum(29, 31, 'DOCK')
S.note(4, 34, "1. LOW GRAVITY|A QUARTER OF THE EARTH.|RECOIL IS HOW YOU GET|"
       "ABOUT: FIRE THE SHOTGUN|DOWN, OR BEHIND YOU.", 12, 29)
S.note(56, 34, "2. VACUUM|SHOOT THROUGH THE SKIN,|A WINDOW OR A DOOR: THE|"
       "AIR GOES OUT OF THE HOLE,|AND TAKES WHAT IS LOOSE.", 76, 17)
S.note(84, 28, "3. THE AIRLOCK|ITS LEVER WORKS THE OUTER|DOOR. NO AIR INSIDE: SHOOT|"
       "THE INNER DOOR, AND THE|LAB EMPTIES INTO SPACE.", 97, 16)

S.write('levels/PACK2/LEVEL5.TXT', 205, """; Blueprint map pack 2, level 5: the space station, at 1:100. Made by tools/levelgen/pack2_level5.py,
; but it's a plain level file: edit it by hand as you like. Key as in TRAIN/LEVEL1.TXT; background:
; y stars, E the earth. @GRAVITY 25: a quarter of the gravity. @VACUUM: outside the back
; walls there's no air, and a hole through to it is a breach. @EDGES OPEN: the bedrock round
; the edges is open space instead, and whatever goes off the sheet is lost.
""", 'SPACE STATION', '1:100', '12 M', date='14.12.26', reach=(139, 11, 'THE BRIDGE'),
        item=(110, 23, 'STAR CHART'), clock=300, gravity=25, vacuum=True, fixed=True)
