# Writes levels/TRAIN/LEVEL3.TXT, the blasting range: a test sheet for TNT, the only weapon on it
# (@WEAPONS ONLY TNT: no pistol, and the charges never run out). A lesson each, left to right:
#   1. the start: what a charge does, and its ring;
#   2. a brick wall, too high to climb: one charge at its foot, and what's above comes down;
#   3. a stone wall, three thick: a charge bites a tile or two of stone, so several, in a row,
#      one setting off the next;
#   4. cover: grunts behind a wall, to throw a charge over;
#   5. a steel deck on one stone pillar, with guards on it: blow the pillar;
#   6. a gas store: a blast lights the gas;
#   7. the bunker: concrete, which nothing breaks, with a steel roof to get onto, up the
#      steps, and blow a way in through; a trooper inside with the item, and a door out;
#   8. the chimney, in the way: take out its foot.
#
# Run from the repo root: python3 tools/levelgen/level10.py. It overwrites the file: once the
# level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from levels345 import Level  # noqa: E402

W, H = 160, 40
G = 36              # the top of the ground: you stand in row 35
TALL = 22           # the top of the walls you can't climb
L = Level(W, H)
notes = []          # (x, y, ax, ay, text)
labels = []         # (x, y, text)


def note(x, y, text, ax=0, ay=0):
    notes.append((x, y, ax, ay, text))


# ---- The ground: bedrock, so a charge on the floor only throws things
L.fill(1, W - 2, G, H - 2, '#')

# ---- 1. The start
L.put(4, G - 1, 'P')
note(2, 16, '1. TNT (8)|FIRE TO THROW A CHARGE. AIM DOWN|TO DROP IT. IT STICKS WHERE IT|LANDS. IN THREE SECONDS IT GOES:|THE RING IS ITS REACH.')

# ---- 2. A brick wall, too high to climb
L.fill(24, 25, TALL, G - 1, 'B')
note(27, 16, '2. A WALL|STICK ONE TO ITS FOOT.|STAND BACK: WHAT IS ABOVE|COMES DOWN.', 25, G - 2)

# ---- 3. A stone wall, two thick
L.fill(44, 45, TALL, G - 1, 's')
note(48, 16, '3. STONE|A CHARGE BITES A TILE OR TWO.|THROW SEVERAL: EACH SETS OFF|THE NEXT.', 45, G - 4)

# ---- 4. Cover: grunts behind a wall
L.fill(60, 60, G - 3, G - 1, '#')
L.put(64, G - 1, 'g')
L.put(67, G - 1, 'g')
note(52, 26, '4. COVER|AIM HIGH: IT GOES OVER.', 60, G - 3)

# ---- 5. A steel deck on one stone pillar, with guards on it
P = 80
DECK = G - 8
L.fill(P, P, DECK + 1, G - 1, 's')
L.fill(P - 6, P + 6, DECK, DECK, 'S')
L.put(P - 4, DECK - 1, 'g')
L.put(P + 4, DECK - 1, 'b')
labels.append((P + 4, DECK + 3, 'THE DECK'))
note(70, 17, '5. BRING IT DOWN|BLOW WHAT HOLDS IT UP.', P, G - 2)

# ---- 6. A gas store
for cx, cy in ((94, G - 1), (95, G - 1), (96, G - 1), (95, G - 2), (100, G - 1), (101, G - 1)):
    L.put(cx, cy, 'C')
L.put(98, G - 1, 't')
L.put(104, G - 1, 'g')
note(92, 25, '6. GAS|A BLAST LIGHTS IT.', 95, G - 2)

# ---- 7. The bunker: steps up to it, concrete walls, a steel roof, a door out
V0, V1, VTOP = 118, 134, G - 7
for k in range(1, 8):                       # the steps: bedrock, one high to seven
    L.fill(108 + k, 108 + k, G - k, G - 1, '#')
L.fill(V0, V0, VTOP, G - 1, 'R')
L.fill(V1, V1, VTOP, G - 1, 'R')
L.fill(V0, V1, VTOP, VTOP, 'S')             # the roof: steel spans 12, wall to wall
L.fill(V1, V1, G - 3, G - 1, 'D')           # the way out
L.put(126, G - 1, 't')
L.put(V0 + 2, G - 1, '+')
labels.append((126, VTOP - 4, 'THE BUNKER'))
note(110, 17, '7. THE BUNKER|CONCRETE: NOTHING BREAKS IT.|THE ROOF IS STEEL: DROP ONE ON IT.|THE DOOR GOES AS BRICK DOES.', 126, VTOP)

# ---- 8. The chimney, in the way
C0 = 144
L.fill(C0, C0 + 2, 10, G - 1, 'B')
note(134, 21, '8. THE CHIMNEY|TAKE OUT ITS FOOT.|THEN STAND CLEAR:|IT ALL COMES DOWN.', C0, G - 2)

head = """; Blueprint level 10: the blasting range, a test sheet for TNT. Made by
; tools/levelgen/level10.py, but it's a plain level file: edit it by hand as you like.
; The keys for the tiles are in TRAIN/LEVEL1.TXT; new here:
;   8  TNT: always this weapon (and not on this level, where you have nothing else)
@TITLE BLASTING RANGE
@NUMBER BP-010
@SHEET 1 OF 1
@SCALE 1:100
@RULER 12 M
@REV A
@DATE 03.12.26
@WEAPONS ONLY TNT
@REACH 156 %d THE FAR WALL
@ITEM 126 %d THE DETONATOR
@CLOCK 300
""" % (G - 1, G - 1)
for x, y, t in labels:
    head += '@LABEL %d %d %s\n' % (x, y, t)
for x, y, ax, ay, t in notes:
    head += '@NOTE %d %d %d %d %s\n' % (x, y, ax, ay, t)
L.write('levels/TRAIN/LEVEL3.TXT', head)
