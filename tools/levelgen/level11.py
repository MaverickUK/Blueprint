# Writes levels/LEVEL11.TXT: the greenhouse and shed, at 1:25, where you're 45 cm tall: a
# garden robot against the garden's pests. The most open level: sky, clouds, birds. A long
# greenhouse of thin glass on a brick dwarf wall, its staging wood on long spans that give
# way under you, its pots stone; a fence; a compost heap and a water butt up to the shed
# roof; and the shed, wood, with tins of paint and a can of petrol (gas). Measured in cm.
#
# Run from the repo root: python3 tools/levelgen/level11.py. It overwrites the file: once
# the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 44
S = Sheet(W, H)
G = 36                          # the top of the ground: stand in row 35

# ---- The garden: earth, rock below
S.fill(1, W - 2, G, G + 3, 's')
S.fill(1, W - 2, G + 4, H - 2, '#')

# ---- The lawn, where you start
S.put(4, G - 1, 'P')
S.put(10, G - 1, '2')
S.put(21, G - 1, 'g')
S.back(14, G - 1, 'T')
S.back(25, G - 1, 'f')
S.label(14, G + 2, 'LAWN')

# ---- The greenhouse: a dwarf wall of brick, thin glass on it, a glass roof on glazing bars
GX0, GX1, RIDGE, EAVE = 28, 100, 12, 21
MID = (GX0 + GX1) // 2
for x in (GX0, GX1):
    S.fill(x, x, G - 2, G - 1, 'B')
    S.fill(x, x, EAVE + 1, G - 3, '|')
for x in range(GX0, GX1 + 1):
    y = EAVE - (MID - GX0 - abs(x - MID)) * (EAVE - RIDGE) // (MID - GX0)
    S.fill(x, x, y, y, 'G')
    S.back_fill(x, x, y + 1, G - 1)
for x in range(GX0 + 12, GX1, 12):                  # glazing bars: frames, up to the roof
    top = EAVE - (MID - GX0 - abs(x - MID)) * (EAVE - RIDGE) // (MID - GX0)
    S.fill(x, x, top + 1, G - 1, 'F')
S.fill(GX0, GX0, G - 4, G - 1, 'D')                 # the door, at the lawn end
# the staging: wood benches on frame legs, long spans that give way under you
for x0, x1 in ((32, 58), (70, 96)):
    S.fill(x0, x1, 30, 30, 'W')
    for x in (x0, (x0 + x1) // 2, x1):
        S.fill(x, x, 31, G - 1, 'F')
for x in (36, 42, 50, 74, 88, 94):                  # pots on it, stone, with plants in them
    S.put(x, 29, 's')
    S.back(x, 28, 'f')
S.fill(60, 61, G - 3, G - 1, 's')                   # big pots on the floor: steps up
S.fill(66, 67, G - 3, G - 1, 's')
# a shelf hung high, under the roof, on frames from the staging
S.fill(40, 56, 24, 24, 'W')
S.fill(40, 40, 25, 29, 'F')
S.fill(56, 56, 25, 29, 'F')
S.put(48, 23, '=')
S.put(46, 29, 'g')
S.put(76, 29, 't')
S.put(90, 29, 'b')
S.put(80, G - 1, 'g')
S.put(50, G - 1, '3')
S.put(64, G - 1, '+')
S.put(84, G - 1, 'j')
S.put(34, G - 1, 'g')
S.label(MID, 16, 'GREENHOUSE')
S.label(45, 33, 'STAGING')

# ---- Between them: a fence, the compost, the water butt and a plank up to the shed roof
for x in (103, 105, 107):
    S.fill(x, x, G - 3, G - 1, 'W')
S.fill(103, 107, G - 4, G - 4, 'W')
S.fill(109, 111, G - 2, G - 1, 's')                 # the compost heap
S.fill(109, 110, G - 3, G - 3, 's')
S.fill(112, 113, 29, G - 1, 'S')                    # the water butt
S.fill(114, 114, 25, 25, 'W')                       # a ledge, by the shed's roof
S.put(105, G - 5, 'g')                             # on the fence
S.label(110, G + 2, 'COMPOST')

# ---- The shed: wood, a flat roof, a door, a window; shelves of tins, petrol, a bench
SX0, SX1, SROOF = 116, 140, 23
S.fill(SX0 - 1, SX1 + 1, SROOF, SROOF, 'W')
S.fill(SX0, SX0, SROOF + 1, G - 1, 'W')
S.fill(SX1, SX1, SROOF + 1, G - 1, 'W')
S.fill(SX0, SX0, G - 4, G - 1, '.')                 # its doorway, the door a tile short of it
S.fill(SX0, SX0, G - 3, G - 1, 'D')
S.fill(SX1, SX1, 27, 29, '|')                       # a window
S.back_fill(SX0 + 1, SX1 - 1, SROOF + 1, G - 1)
S.fill(117, 124, 29, 29, 'W')                       # a shelf: tins of paint
S.fill(118, 119, 28, 28, 'C')
S.fill(122, 122, 28, 28, 'C')
S.fill(126, 127, G - 3, G - 1, 'W')                 # a crate, a step to the bench
S.fill(128, 136, 31, 31, 'W')                       # the workbench
S.fill(128, 128, 32, G - 1, 'F')
S.fill(136, 136, 32, G - 1, 'F')
S.fill(137, 138, G - 2, G - 1, 'C')                 # the petrol can
S.put(124, G - 1, 'b')
S.put(120, G - 1, 'g')
S.put(134, 30, '4')
S.put(130, 30, '+')
S.put(124, SROOF - 1, 't')                          # on the roof
S.put(136, SROOF - 1, 'j')
S.label(128, 26, 'SHED')

# ---- The far end: a tree, a brick wall to fight behind
S.back(146, G - 1, 'T')
S.fill(150, 151, G - 3, G - 1, 'B')
S.put(148, G - 1, '6')
S.put(155, G - 1, 't')
S.put(144, G - 1, 'g')

# ---- The sky: clouds, a flock, birds on the ridge
for x, y in ((10, 4), (34, 7), (62, 3), (88, 6), (112, 4), (136, 8), (154, 3)):
    S.back(x, y, 'O')
S.back(120, 12, 'w')
S.back(30, 14, 'w')
S.back(MID - 2, RIDGE - 1, 'v')
S.back(MID + 3, RIDGE - 1, 'v')
S.back(128, SROOF - 1, 'v')

S.datum(2, G, 'GROUND')
S.datum(SX1 + 2, SROOF, 'SHED ROOF')
S.note(2, 16, "1. AT 1:25|YOU ARE 45 CM TALL:|A GARDEN ROBOT.", 4, 33)
S.note(30, 3, "2. THIN GLASS|A SHOT BREAKS A WHOLE|PANE. THE STAGING IS ON|"
       "LONG SPANS: IT GIVES.", 45, 30)
S.note(116, 13, "3. THE SHED|PAINT AND PETROL ARE GAS.", 137, 34)

S.write(11, """; Blueprint level 11: the greenhouse and shed, at 1:25. Made by tools/levelgen/level11.py,
; but it's a plain level file: edit it by hand as you like. Key as in LEVEL1.TXT.
; @RULER 12 25 CM: 12 pixels to 25 cm.
""", 'GREENHOUSE', '1:25', '12 25 CM', reach=(128, SROOF - 1, 'THE SHED ROOF'),
        item=(120, 28, 'SEED PACKETS'), clock=240)
