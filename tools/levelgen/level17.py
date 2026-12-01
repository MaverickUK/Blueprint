# Writes levels/LEVEL17.TXT: the container port, at 1:500, where you're a 9 m mech, the size
# of the walker, which is here too. Shipping containers (aluminium, two tiles long) stacked
# into loose towers on the quay: shoot one out of the bottom and the rest come down. A
# gantry crane over the yard and a ship-to-shore crane at the quay's edge, on legs of frames
# (a blast takes one) with steps up them; and a container ship at the quay, its deck stacked
# high, its bridge at the stern. Clear the port.
#
# Run from the repo root: python3 tools/levelgen/level17.py. It overwrites the file: once
# the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 48
S = Sheet(W, H)
G = 40                          # the quay: stand in row 39
EDGE = 105                      # the quay's edge; the dock beyond it
DECK = 32                       # the ship's deck: stand in row 31

S.fill(1, EDGE, G, H - 2, 'R')                  # the quay: concrete
S.fill(EDGE + 1, W - 2, H - 3, H - 2, '#')      # the dock's floor
for x in range(EDGE + 1, W - 1):
    for y in range(G - 1, H - 3):
        S.back(x, y, '~')


def stack(x, height):
    """A stack of containers, two tiles wide, height high, on the quay or the ship's deck."""
    base = G if x <= EDGE else DECK
    S.fill(x, x + 1, base - height, base - 1, 'A')


# ---- The gate, where you come in
S.put(3, G - 1, 'P')
S.put(11, G - 1, '2')
S.fill(9, 9, G - 5, G - 1, 'F')                 # the gate's barrier post
S.back(11, G - 1, 'L')
S.label(6, G - 8, 'GATE')

# ---- The container yard: stacks in rows, alleys between, heights a jump apart
YARD = [(14, 2), (16, 4), (18, 6), (23, 3), (25, 5), (27, 8), (32, 4), (34, 7), (36, 5),
        (41, 2), (43, 6), (45, 9), (47, 6)]
for x, h in YARD:
    stack(x, h)
S.put(21, G - 1, 'g')
S.put(30, G - 1, '+')
S.put(28, G - 9, 'b')                           # on top of a stack
S.put(39, G - 1, '3')
S.put(46, G - 10, 't')
S.put(35, G - 8, 'j')
S.put(50, G - 1, 'g')
S.label(30, 22, 'CONTAINER YARD')

# ---- The gantry over the yard: legs of frames, steps up one, a beam across
for x in (13, 49):
    S.fill(x, x, 14, G - 1, 'F')
for k, y in enumerate(range(G - 4, 15, -4)):
    S.put(12 if k % 2 == 0 else 11, y, 'S')       # steps up the left leg, outside the yard
S.fill(13, 51, 14, 14, 'S')                     # the beam, from the leg the steps are by
S.put(30, 13, 'g')
S.put(40, 13, '4')
S.label(30, 11, 'YARD GANTRY')

# ---- The open quay: the walker's ground
S.put(56, G - 1, '+')
S.put(60, G - 1, '6')
S.put(78, G - 1, 'T')
S.put(92, G - 1, '=')
S.fill(64, 65, G - 2, G - 1, 'C')               # fuel bowsers: gas
S.fill(88, 89, G - 2, G - 1, 'C')
stack(68, 2)                                    # odd boxes, for cover
stack(94, 3)

# ---- The ship-to-shore crane: legs on the quay, the boom out over the ship, its cab
for x in (96, 104):
    S.fill(x, x, 10, G - 1, 'F')
for k, y in enumerate(range(G - 4, 11, -4)):
    S.put(97 if k % 2 == 0 else 98, y, 'S')       # steps up inside the legs
S.fill(84, 150, 10, 10, 'S')                    # the boom, a hatch in it over the steps
S.fill(97, 98, 10, 10, '.')
S.fill(84, 88, 11, 13, 's')                     # its counterweight
S.fill(108, 112, 11, 11, 'A')                   # the cab, slung under the boom
S.fill(108, 112, 15, 15, 'A')
S.fill(112, 112, 12, 14, 'H')
S.back_fill(108, 111, 12, 14)
S.put(100, 9, 'g')
S.put(110, 14, '+')
S.label(100, 7, 'SHIP TO SHORE CRANE')

# ---- The ship: a hull of steel, its deck stacked with containers, the bridge at the stern
S.fill(108, 156, DECK, DECK, 'S')
S.fill(108, 108, DECK, H - 4, 'S')
S.fill(156, 156, DECK, H - 4, 'S')
S.fill(109, 155, H - 4, H - 4, 'S')
S.back_fill(109, 155, DECK + 1, H - 5)          # the hold
S.fill(116, 118, DECK, DECK, '.')               # a hatch into the hold
S.fill(116, 117, DECK + 4, DECK + 4, 'S')       # steps up out of it
S.fill(118, 119, DECK + 8, DECK + 8, 'S')
# up from the quay: steps, and a gangway across to the deck
S.fill(100, 102, G - 4, G - 4, 'S')
S.fill(103, 107, DECK, DECK, 'S')
for x, h in ((112, 2), (120, 4), (122, 6), (124, 3), (130, 5), (132, 7), (134, 4), (140, 3)):
    stack(x, h)
S.put(127, DECK - 1, 'g')
S.put(138, DECK - 1, 'b')
S.put(133, DECK - 8, 'g')
S.put(126, H - 5, '5')                          # in the hold
S.put(140, H - 5, 'g')
S.put(148, H - 5, '+')
# the bridge: a deckhouse, its windows, a ladder of steps up its front
S.fill(146, 155, 20, 20, 'A')
S.fill(146, 146, 21, DECK - 1, 'A')
S.fill(155, 155, 21, DECK - 1, 'A')
S.fill(146, 146, DECK - 4, DECK - 1, '.')        # its door, from the deck
S.fill(146, 146, DECK - 3, DECK - 1, 'D')
S.fill(147, 154, 26, 26, 'A')                   # the deck inside: the bridge above
S.fill(147, 150, 26, 26, '.')                   # the way up to the bridge: a step, a hatch
S.fill(149, 150, 29, 29, 'A')
S.fill(155, 155, 22, 24, 'H')
S.back_fill(147, 154, 21, DECK - 1)
S.put(152, 25, 't')
S.put(148, DECK - 1, '+')
S.label(150, 18, 'BRIDGE')
S.back(151, 19, 'M')                            # its radar mast
S.label(132, 36, 'HOLD')
S.label(128, 45, 'DOCK')

# ---- The sky
for x, y in ((10, 4), (44, 6), (70, 3), (120, 4), (150, 7)):
    S.back(x, y, 'O')
S.back(60, 16, 'w')

S.datum(2, G, 'QUAY')
S.datum(EDGE + 2, H - 3, 'DOCK FLOOR')
S.note(52, 18, "1. AT 1:500|YOU ARE A 9 M MECH,|THE WALKER IS YOUR SIZE.", 78, 30)
S.note(2, 15, "2. CONTAINERS|SHOOT ONE OUT OF THE|BOTTOM OF A STACK, AND|"
       "THE REST COME DOWN.", 18, 34)
S.note(56, 3, "3. THE CRANES|LEGS OF FRAMES: A BLAST|BRINGS ONE DOWN.", 96, 30)

S.write(17, """; Blueprint level 17: the container port, at 1:500. Made by tools/levelgen/level17.py, but
; it's a plain level file: edit it by hand as you like. Key as in LEVEL1.TXT.
; @RULER 12 5 M: 12 pixels to 5 m.
""", 'CONTAINER PORT', '1:500', '12 5 M', reach=(150, 25, 'THE BRIDGE'),
        item=(122, DECK - 7, 'MANIFEST'), clock=300)
