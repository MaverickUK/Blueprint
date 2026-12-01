# Writes levels/LEVEL15.TXT: the fireworks works, at 1:100. Timber sheds and brick stores
# full of powder ('*': it burns, and when it goes it blasts, with stars of every colour,
# and sets off the powder beside it), each between concrete blast walls that a blast
# doesn't get through. Fuses, trails of powder laid in the ground, run under the walls from one
# building to the next: light one and the chain runs on to the end, unless there's a gap.
# You decide the order things blow, and where to shoot a gap in a fuse; but the enemy shoot
# too, and can set off a store you were saving for later.
#
# Run from the repo root: python3 tools/levelgen/level15.py. It overwrites the file: once
# the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 44
S = Sheet(W, H)
G = 36                          # the top of the ground: stand in row 35

S.fill(1, W - 2, G, G + 3, 's')
S.fill(1, W - 2, G + 4, H - 2, '#')


def shed(x0, x1, name, material='W'):
    """A building: walls and a roof of material, a doorway each end (its door a tile short
    of it, so the wall over it stands on the roof, not the door), back walls inside."""
    top = 28 if material == 'B' else 27
    S.fill(x0, x1, top, top, material)
    S.fill(x0, x0, top + 1, G - 1, material)
    S.fill(x1, x1, top + 1, G - 1, material)
    for x in (x0, x1):
        S.fill(x, x, G - 4, G - 1, '.')
        S.fill(x, x, G - 3, G - 1, 'D')
    S.back_fill(x0 + 1, x1 - 1, top + 1, G - 1)
    S.label((x0 + x1) // 2, top - 2, name)


def bund(x0):
    """A blast wall: concrete (nothing breaks it, even with a fuse going off under it), four
    high, a jump to get over."""
    S.fill(x0, x0 + 3, G - 3, G - 1, 'R')
    S.fill(x0 + 1, x0 + 2, G - 4, G - 4, 'R')


def fuse(x0, x1):
    """A fuse: powder laid in the ground's top row."""
    S.fill(x0, x1, G, G, '*')


# ---- The gate, where you start
S.put(4, G - 1, 'P')
S.put(10, G - 1, '2')
S.put(13, G - 1, '+')
S.back(10, G - 1, 'L')
S.label(8, G - 8, 'GATE')

# ---- The filling shed: benches of powder, being filled
shed(18, 32, 'FILLING SHED')
for x0 in (21, 27):
    S.fill(x0, x0 + 1, G - 1, G - 1, '*')           # kegs of powder on the floor, on the fuse
S.fill(24, 26, 31, 31, 'W')                         # a bench, its powder out of the way
S.fill(24, 26, 30, 30, '*')
S.put(25, G - 1, 'g')
S.put(30, G - 1, 'j')
bund(35)
fuse(20, 44)                                        # to the first store

# ---- The first powder store: brick, kegs of powder stacked in it
shed(42, 54, 'POWDER STORE', 'B')
S.fill(45, 51, G - 3, G - 1, '*')
S.fill(46, 50, G - 4, G - 4, '*')
S.put(43, G - 1, 'g')
bund(57)
fuse(52, 74)                                        # to the rocket shed's crate

# ---- The rocket shed: racks of rockets, their powder on shelves
shed(64, 80, 'ROCKET SHED')
S.fill(66, 72, 31, 31, 'W')                         # a shelf
S.fill(67, 71, 30, 30, '*')
S.fill(74, 78, G - 2, G - 1, '*')                   # a crate of rockets
for x in range(66, 73, 2):
    S.back(x, G - 1, 'm')
S.put(70, G - 1, 'b')
S.put(66, G - 1, '3')
S.put(76, 30, 'g')                                  # on the rack's end
S.fill(75, 78, 31, 31, 'W')
bund(83)
fuse(78, 98)                                        # and on, to the mixing house

# ---- The mixing house: chemicals (gas) and the powder they make
shed(90, 104, 'MIXING HOUSE')
S.fill(92, 93, G - 2, G - 1, 'C')
S.fill(96, 98, G - 2, G - 1, '*')
S.put(95, G - 1, 't')
S.put(102, 30, '+')
S.fill(100, 103, 31, 31, 'W')                       # a shelf, over the way through
bund(107)
# no fuse from the mixing house on: a gap, so the magazine is yours to set off (or not)
fuse(114, 118)

# ---- The magazine: the biggest store, brick, its key on a shelf at the back
shed(112, 128, 'MAGAZINE', 'B')
S.fill(115, 121, G - 3, G - 1, '*')
S.fill(116, 120, G - 4, G - 4, '*')
S.fill(123, 127, 32, 32, 'B')                       # a shelf, the key on it
S.put(60, G - 1, '=')
S.put(124, G - 1, 'g')
S.put(113, G - 1, '4')
bund(131)

# ---- The display ground: mortar tubes, the firing point at the end in a steel bunker
for x in (138, 141, 144):
    S.fill(x, x, G - 2, G - 1, 'S')
    S.put(x, G - 3, '*')                            # a shell in each
S.back(147, G - 1, 'm')
S.fill(150, 157, 28, 28, 'S')                       # the bunker's roof
S.fill(157, 157, 29, G - 1, 'S')
S.fill(150, 150, 29, 31, 'S')                       # its slit, then its door
S.fill(150, 150, 32, G - 1, '.')
S.put(148, G - 1, 't')
S.put(154, G - 1, '6')
S.put(152, G - 1, '+')
S.label(146, 24, 'DISPLAY GROUND')
S.label(153, 26, 'FIRING POINT')

# ---- The sky: clouds, birds, and rockets drawn going up over it
for x, y in ((16, 5), (46, 9), (78, 4), (110, 8), (140, 5)):
    S.back(x, y, 'O')
S.back(60, 14, 'w')

S.datum(2, G, 'GROUND')
S.note(2, 12, "1. POWDER (MAGENTA)|IT BURNS AND IT BLOWS,|AND SETS OFF WHAT IS|"
       "BESIDE IT.", 24, 32)
S.note(38, 12, "2. FUSES|TRAILS OF POWDER IN THE|GROUND, UNDER THE WALLS.|"
       "SHOOT A GAP TO STOP ONE.", 40, 36)
S.note(84, 12, "3. BLAST WALLS|CONCRETE: A BLAST DOES NOT|GET THROUGH. THE ENEMY|"
       "CAN SET OFF A STORE.", 84, 32)

S.write(15, """; Blueprint level 15: the fireworks works, at 1:100. Made by tools/levelgen/level15.py,
; but it's a plain level file: edit it by hand as you like. Key as in LEVEL1.TXT, and:
;   *  powder: it burns, and when it's broken or burnt it goes off, setting off the next
;   background: m a firework rocket
""", 'FIREWORKS WORKS', '1:100', '12 M', reach=(153, G - 1, 'THE FIRING POINT'),
        item=(126, 31, 'FIRING KEY'), clock=240)
