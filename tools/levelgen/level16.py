# Writes levels/LEVEL16.TXT: the tower going up, at 1:200, where you're a 3.6 m exosuit. A
# skyscraper half built: concrete floors (stone: it breaks, slowly) on steel columns (frames:
# you pass through them, and a blast takes one, and the floor it held with it), the top
# storeys only beams, and two tower cranes over it, each with a load of steel hanging from
# its jib on a cable (frames). Cut a cable and the load falls, crushing whoever's under it.
# Climb it by the stairwells, then jet up to the crane's cab at the top.
#
# Run from the repo root: python3 tools/levelgen/level16.py. It overwrites the file: once
# the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 120, 64
S = Sheet(W, H)
G = 58                                  # the ground: stand in row 57
X0, X1 = 30, 90                         # the building's ends
SLABS = [51, 44, 37, 30, 23]            # its floors, from the first up
COLUMNS = [30, 45, 60, 75, 90]

S.fill(1, W - 2, G, H - 2, 's')
S.fill(1, W - 2, G + 3, H - 2, '#')

# ---- The site office: a cabin, where you start
S.fill(3, 13, 52, 52, 'W')
S.fill(3, 3, 53, G - 1, 'W')
S.fill(13, 13, 53, 54, 'W')
S.fill(13, 13, 55, G - 1, 'D')
S.back_fill(4, 12, 53, G - 1)
S.put(6, G - 1, 'P')
S.put(10, G - 1, '4')
S.back(9, G - 1, 'd')
S.label(8, 50, 'SITE OFFICE')
S.put(16, G - 1, '2')
S.put(24, G - 1, 'g')

# ---- The building: slabs on columns; the lower floors have their walls' backs
for i, y in enumerate(SLABS):
    x1 = X1 if y > 23 else 62                   # the top slab is only half poured
    S.fill(X0, x1, y, y, 's')
for i, y in enumerate([G] + SLABS[:-1]):
    top = SLABS[i]
    for x in COLUMNS:
        if top == 23 and x > 62:
            continue
        S.fill(x, x, top + 1, y - 1, 'F')
    if i < 2:
        S.back_fill(X0 + 1, X1 - 1, top + 1, y - 1)
# above the top slab, only the steel beams of the next floor, on their columns
S.fill(X0, 62, 16, 16, 'S')
for x in (30, 45, 60):
    S.fill(x, x, 17, 22, 'F')
# the stairwells: an opening in each slab, a landing under it, at alternate ends
for i, y in enumerate(SLABS):
    s = 36 if i % 2 == 0 else 80
    if y == 23:
        s = 50
    S.fill(s, s + 4, y, y, '.')
    S.fill(s, s + 1, y + 3, y + 3, 's')
S.fill(55, 58, 16, 16, '.')                     # and through the beams, to the top
S.fill(55, 56, 19, 19, 's')

S.datum(X1 + 2, G, 'GROUND')
for n, y in enumerate(SLABS):
    S.datum(X1 + 2 if y > 23 else 64, y, 'LEVEL %d' % (n + 1))

# ---- Who's in it, what's in it
S.put(40, G - 1, 'g')
S.put(66, G - 1, 'b')
S.put(84, G - 1, '+')
S.put(52, G - 1, 'j')
S.put(34, 50, 'g')                              # level 1
S.put(58, 50, 't')
S.put(72, 50, '6')
S.put(86, 50, 'g')
S.put(40, 43, 'b')                              # level 2
S.put(64, 43, '3')
S.put(70, 43, 't')
S.put(32, 43, '+')
S.put(48, 36, 'g')                              # level 3
S.put(62, 36, 'j')
S.put(74, 36, 'g')
S.put(34, 36, '=')
S.put(78, 29, 't')                              # level 4: under the second crane's load
S.put(74, 29, 'g')
S.put(40, 29, '5')
S.put(66, 29, '+')
S.put(34, 22, 't')                              # level 5, the half slab
S.put(44, 22, 'j')
S.put(40, 15, 'g')                              # on the beams
S.put(48, 15, '4')
S.fill(64, 70, 29, 29, 'W')                     # timber stacked on level 4
S.fill(64, 70, 28, 28, '.')

# ---- The cranes: lattice masts (frames) from the ground, steel jibs, a load on a cable
S.fill(20, 21, 7, G - 1, 'F')                   # the first: its mast
S.fill(4, 64, 6, 6, 'S')                        # its jib, out over the building
S.fill(4, 8, 7, 8, 's')                         # the counterweight, at the back
S.fill(22, 22, 7, 10, 'A')                      # the cab, under the jib by the mast
S.fill(23, 26, 11, 11, 'A')
S.fill(26, 26, 7, 10, 'H')
S.back_fill(23, 25, 7, 10)
S.label(24, 4, 'CAB')
S.fill(50, 50, 7, 8, 'F')                       # its cable ...
S.fill(47, 53, 9, 10, 'S')                      # ... and its load, over the beams
S.label(50, 12, 'LOAD 1')
S.fill(104, 105, 10, G - 1, 'F')                # the second: over the right of the building
S.fill(72, 116, 10, 10, 'S')
S.fill(112, 116, 11, 12, 's')
S.fill(80, 80, 11, 21, 'F')
S.fill(77, 83, 22, 23, 'S')                     # its load, over level 4
S.label(80, 25, 'LOAD 2')
S.put(110, G - 1, 'g')
S.put(98, G - 1, '+')

# ---- The sky
for x, y in ((8, 2), (40, 3), (70, 6), (100, 3), (112, 20)):
    S.back(x, y, 'O')
S.back(90, 14, 'w')
S.back(70, 9, 'v')

S.note(2, 14, "1. AT 1:200|YOU ARE A 3.6 M EXOSUIT.|CLIMB IT BY THE|STAIRWELLS.", 36, 50)
S.note(66, 14, "2. THE CRANES|A BLAST CUTS A CABLE:|ITS LOAD FALLS ON|WHOEVER IS UNDER IT.", 80, 18)
S.note(94, 32, "3. THE COLUMNS|FRAMES. BLAST ONE AND|THE FLOOR FALLS.", 90, 40)

S.write(16, """; Blueprint level 16: the tower going up, at 1:200. Made by tools/levelgen/level16.py, but
; it's a plain level file: edit it by hand as you like. Key as in LEVEL1.TXT.
; @RULER 12 2 M: 12 pixels to 2 m.
""", 'TOWER GOING UP', '1:200', '12 2 M', reach=(24, 10, 'THE CRANE CAB'),
        item=(42, 15, 'SITE PLANS'), clock=300)
