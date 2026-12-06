# Writes levels/TRAIN/LEVEL5.TXT, the acid works: a test sheet for acid. A lesson each, left to
# right:
#   1. the start: what acid does;
#   2. a brick wall too high to climb, and a tank of acid on a plinth at its foot: the acid
#      eats the brick, and the wall comes down;
#   3. a moat of acid too wide to jump, and a tank of water over it: water kills acid;
#   4. grunts on a steel deck, a vat of acid over them: it burns them, and eats the steel,
#      slowly;
#   5. a brick house with enemies in it, a vat of acid on its roof: it eats its way in.
#
# '%' is a tile full of acid, '~' of water. The weapons are fixed (@WEAPONS FIXED).
#
# Run from the repo root: python3 tools/levelgen/level12.py. It overwrites the file: once the
# level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from levels345 import Level  # noqa: E402

W, H = 110, 44
G = 36              # the top of the ground: you stand in row 35; the ground is 7 deep
L = Level(W, H)
notes = []          # (x, y, ax, ay, text)
labels = []         # (x, y, text)
machines = []       # @ lines


def note(x, y, text, ax=0, ay=0):
    notes.append((x, y, ax, ay, text))


def tank(x0, x1, top, floor, liquid):
    """A glass tank: walls at x0 and x1 from top to floor, a glass floor, the liquid in it."""
    L.fill(x0, x0, top, floor, 'G')
    L.fill(x1, x1, top, floor, 'G')
    L.fill(x0, x1, floor, floor, 'G')
    L.fill(x0 + 1, x1 - 1, top, floor - 1, liquid)


L.fill(1, W - 2, G, H - 2, '#')

# ---- 1. The start
L.put(4, G - 1, 'P')
note(2, 16, '1. ACID|IT EATS WHAT IT TOUCHES: WOOD FAST,|STEEL AND STONE SLOWLY, NOT GLASS,|CONCRETE OR BEDROCK. IT BURNS YOU.')

# ---- 2. The wall: brick, too high to climb, standing in a pit two tiles deep, so that all
# that holds it up is the bedrock under its foot. Left of the foot, acid, under a glass lid
# you can walk on, kept from the brick by glass; right of it, nothing, under another lid
WX = 27
L.fill(22, WX + 5, G + 1, G + 2, '.')           # the pit
L.fill(WX, WX, G - 14, G + 2, 'B')              # the wall, down to the pit's floor
L.fill(22, WX - 2, G + 1, G + 2, '%')           # the acid
L.fill(WX - 1, WX - 1, G + 1, G + 2, 'G')       # the glass between it and the brick
L.fill(22, WX - 1, G, G, 'G')                   # its lid
L.fill(WX + 1, WX + 5, G, G, 'G')               # the other lid, over nothing
labels.append((WX, G - 16, 'BRICK'))
note(12, 22, '2. A WALL|SHOOT THE GLASS AT ITS FOOT: THE|ACID EATS THE BRICK. KEEP OUT.', 24, G)

# ---- 3. The moat: acid, eight wide, four deep; a tank of water over it
M0, M1 = 35, 42
L.fill(M0, M1, G, G + 3, '%')
tank(M0, M1, G - 12, G - 6, '~')
L.put(46, G - 1, '+')
note(31, 16, '3. A MOAT OF ACID|WATER KILLS IT: SHOOT THE TANK|OVER IT. THEN SWIM.', M0 + 2, G - 8)

# ---- 4. The deck: steel, grunts on it, a vat of acid over them
D0, D1, DECK = 54, 67, G - 8
L.fill(D0, D1, DECK, DECK, 'S')
L.put(57, DECK - 1, 'g')
L.put(64, DECK - 1, 'g')
tank(56, 65, DECK - 9, DECK - 4, '%')
labels.append((60, DECK + 2, 'THE DECK'))
L.fill(D0 + 1, D1 - 1, G, G, '.')               # a sump under it, as wide, and drains:
machines += ['@DRAIN %d %d' % (x, G) for x in (D0 + 2, D0 + 6, D1 - 3)]  # the path mustn't stay acid
L.put(D1 + 2, G - 1, '#')                       # and a curb, to keep any from the house
note(50, 14, '4. STEEL|SLOWER TO EAT. THE ACID BURNS|WHOEVER STANDS IN IT.', 60, DECK - 6)

# ---- 5. The house: brick, enemies in it, doors, a vat of acid on its roof; grenades first
L.put(76, G - 1, '6')
H0, H1, ROOF = 80, 94, G - 9
L.fill(H0, H0, ROOF, G - 1, 'B')
L.fill(H1, H1, ROOF, G - 1, 'B')
L.fill(H0, H1, ROOF, ROOF, 'B')
L.fill(H0, H0, G - 3, G - 1, 'D')
L.fill(H1, H1, G - 3, G - 1, 'D')
L.put(84, G - 1, 'g')
L.put(87, G - 1, 'b')
L.put(91, G - 1, 'g')
tank(84, 90, ROOF - 9, ROOF - 1, '%')            # tall: its glass stands well above the parapets
L.fill(H0, H0, ROOF - 2, ROOF - 1, 'R')          # parapets of concrete, which acid
L.fill(H1, H1, ROOF - 2, ROOF - 1, 'R')          # can't eat: it stays on the roof
labels.append((87, ROOF + 3, 'THE HOUSE'))
L.fill(85, 89, G, G, '.')                       # a sump in its floor, and drains
machines += ['@DRAIN 86 %d' % G, '@DRAIN 88 %d' % G]
note(76, 14, '5. THE VAT|ACID ON THE ROOF EATS ITS WAY IN.|THE DOORS: GRENADES.', 87, ROOF - 3)

head = """; Blueprint level 12: the acid works, a test sheet for acid. Made by
; tools/levelgen/level12.py, but it's a plain level file: edit it by hand as you like.
; The keys for the tiles are in TRAIN/LEVEL1.TXT; new here:
;   %%  a tile full of acid
;   ~  a tile full of water
@TITLE ACID WORKS
@NUMBER BP-012
@SHEET 1 OF 1
@SCALE 1:100
@RULER 12 M
@REV A
@DATE 03.12.26
@WEAPONS FIXED
@REACH %d %d THE FAR WALL
@ITEM 89 %d THE SAMPLE
@CLOCK 240
""" % (W - 3, G - 1, G - 1)
for m in machines:
    head += m + '\n'
for x, y, t in labels:
    head += '@LABEL %d %d %s\n' % (x, y, t)
for x, y, ax, ay, t in notes:
    head += '@NOTE %d %d %d %d %s\n' % (x, y, ax, ay, t)
L.write('levels/TRAIN/LEVEL5.TXT', head)
