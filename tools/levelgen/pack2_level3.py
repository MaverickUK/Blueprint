# Writes levels/PACK2/LEVEL3.TXT: the greenhouse and shed, at 1:25, where you're 45 cm tall:
# a garden robot against the garden's pests. The most open level: sky, clouds, birds. A
# pond in the lawn; a long greenhouse of thin glass on a brick dwarf wall, its staging wood on
# long spans; the vegetable patch, the water butt and the compost heap; the shed, wood, with
# tins of paint and a can of petrol; and the end of the garden, the barbecue behind a brick
# wall and an oak with a treehouse in it. Measured in cm.
#
# Revision B, after A (0.21.0's level 11): one flat walk along the ground, the sky over it
# empty, a water butt of solid steel, and nothing to work.
#   - The pond: dug into the lawn, deep at this scale, the shield on its bottom.
#   - The greenhouse goes up: pots to the staging, the staging to a shelf, and the shelf to
#     the roof, through the vents, which the VENTS lever by the door opens. Snipers on the
#     ridge, on glass: shoot it out from under them. The paraffin heater at the far end is
#     alight all the time, its can beside it: shoot the can, and the gas finds the flame.
#   - The water butt is real water: its BUTT TAP opens its side, and it floods the vegetable
#     patch, where grunts are dug in. Its lid is the step up to the shed roof.
#   - The shed's weedkiller is acid, in a carboy of thick glass on the shelf over the
#     workbench, where its guards stand: shoot the carboy and it pours on them, and eats
#     through the bench and the shed's walls. Paint and petrol are still gas.
#   - The far end: the barbecue's gas bottle leaks all the time behind the brick wall the
#     troopers hold; the GRILL lever, on the wall, lights the grill. Then the oak: climbed by
#     its branches from the shed roof, snipers on them, the treehouse at the top (Reach).
#
# Run from the repo root: python3 tools/levelgen/pack2_level3.py. It overwrites the file:
# once the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 48
S = Sheet(W, H)
G = 36                          # the top of the ground: stand in row 35

# ---- The garden: earth, rock below
S.fill(1, W - 2, G, G + 3, 's')
S.fill(1, W - 2, G + 4, H - 2, '#')

# ---- The lawn, where you start, and the pond dug into it: deep, at 45 cm tall
S.put(4, G - 1, 'P')
S.put(6, G - 1, '2')
PX0, PX1, PDEEP = 9, 21, 6
S.fill(PX0, PX1, G, G + PDEEP - 1, '~')
S.put(15, G + PDEEP - 1, '=')                       # the shield, on the bottom
S.put(24, G - 1, 'g')                               # on the far bank
S.back(4, G - 1, 'f')
S.label(15, G + PDEEP + 1, 'POND')

# ---- The greenhouse: a dwarf wall of brick, thin glass on it, a glass roof on glazing bars
GX0, GX1, RIDGE, EAVE = 28, 100, 12, 21
MID = (GX0 + GX1) // 2


def roof_y(x):
    return EAVE - (MID - GX0 - abs(x - MID)) * (EAVE - RIDGE) // (MID - GX0)


for x in (GX0, GX1):
    S.fill(x, x, G - 2, G - 1, 'B')
    S.fill(x, x, EAVE + 1, G - 3, '|')
for x in range(GX0, GX1 + 1):
    y = roof_y(x)
    S.fill(x, x, y, y, 'G')
    S.back_fill(x, x, y + 1, G - 1)
for x in range(GX0 + 12, GX1, 12):                  # glazing bars: frames, up to the roof
    S.fill(x, x, roof_y(x) + 1, G - 1, 'F')
S.fill(GX0, GX0, G - 4, G - 1, 'D')                 # the door, at the lawn end
# the staging: wood benches on frame legs, long spans that give way under you
for x0, x1 in ((32, 58), (70, 96)):
    S.fill(x0, x1, 30, 30, 'W')
    for x in (x0, (x0 + x1) // 2, x1):
        S.fill(x, x, 31, G - 1, 'F')
for x in (36, 42, 74, 88, 94):                      # pots on it, stone, with plants in them
    S.put(x, 29, 's')
    S.back(x, 28, 'f')
S.fill(60, 61, G - 3, G - 1, 's')                   # big pots on the floor: steps up
S.fill(66, 67, G - 3, G - 1, 's')
# a tower of pots on the staging, and a shelf hung high on frames from it, under the vent
S.fill(55, 56, 27, 29, 's')
S.fill(52, 53, 24, 29, 's')
S.fill(44, 50, 21, 21, 'W')
S.fill(44, 44, 22, 29, 'F')
S.fill(50, 50, 22, 29, 'F')
S.put(48, 20, '=')
S.put(46, 29, 'g')
S.put(76, 29, 't')
S.put(90, 29, 'b')
S.put(80, G - 1, 'g')
S.put(50, G - 1, '3')
S.put(64, G - 1, '+')
S.put(84, G - 1, 'j')
S.put(34, G - 1, 'g')
# the vents: hatches in the roof, opened by the VENTS lever inside the door
S.line('HATCH 44 %d 4 V' % roof_y(44))              # over the shelf
S.line('LEVER 30 32 V VENTS')
S.put(61, RIDGE, 'g')                               # snipers on the ridge, on glass
S.put(67, RIDGE, 'g')
S.put(56, roof_y(56) - 1, 'j')
# the paraffin heater, alight all the time, and its can
S.line('FURNACE 97 34 0')
S.put(94, G - 1, 'C')
S.put(99, G - 1, 'g')
S.label(MID, 9, 'GREENHOUSE')
S.label(45, 33, 'STAGING')

# ---- The compost heap, the water butt on it, and the vegetable patch, sunk, grunts dug in
S.fill(102, 105, G - 3, G - 1, 's')                 # the compost heap: steps to the butt's lid
S.fill(104, 105, G - 6, G - 4, 's')
S.label(103, G + 2, 'COMPOST')
BX0, BX1, BTOP = 106, 111, 26                       # the butt: steel, a lid you stand on
S.fill(BX0, BX1, BTOP, BTOP, 'S')
S.fill(BX0, BX0, BTOP + 1, G - 1, 'S')
S.fill(BX1, BX1, BTOP + 1, G - 1, 'S')
S.fill(BX0 + 1, BX1 - 1, BTOP + 1, G - 1, '~')
S.line('GATE %d 32 4 U' % BX1)                       # its tap: the side opens
S.line('LEVER %d 29 U BUTT TAP' % (BX1 + 3))
S.label(108, BTOP - 2, 'WATER BUTT')
VX0, VX1 = 112, 117
S.fill(VX0, VX1, G, G + 2, '.')
S.put(113, G + 2, 'g')
S.put(116, G + 2, 'g')
S.put(114, G + 2, '6')
S.label(115, G + 4, 'VEG PATCH')

# ---- The shed: wood, a flat roof, a door, a window; tins of paint, petrol, the workbench
SX0, SX1, SROOF = 119, 142, 23
S.fill(SX0 - 4, SX1 + 1, SROOF, SROOF, 'W')     # a lean-to over the patch
S.fill(SX0, SX0, SROOF + 1, G - 1, 'W')
S.fill(SX1, SX1, SROOF + 1, G - 1, 'W')
S.fill(SX0, SX0, G - 4, G - 1, '.')                 # its doorway, the door a tile short of it
S.fill(SX0, SX0, G - 3, G - 1, 'D')
S.fill(SX1, SX1, 27, 29, '|')                       # a window
S.back_fill(SX0 + 1, SX1 - 1, SROOF + 1, G - 1)
S.fill(120, 126, 29, 29, 'W')                       # a shelf: tins of paint, the seed packets
S.fill(120, 121, 28, 28, 'C')
S.fill(125, 125, 28, 28, 'C')
S.fill(131, 140, 31, 31, 'W')                       # the workbench
S.fill(131, 131, 32, G - 1, 'F')
S.fill(140, 140, 32, G - 1, 'F')
S.fill(141, 141, G - 2, G - 1, 'C')                 # the petrol can
# the weedkiller: acid, in a carboy of thick glass on a shelf over the bench
S.fill(133, 139, 27, 27, 'W')
S.fill(133, 139, 26, 26, 'H')
S.fill(133, 133, 24, 25, 'H')
S.fill(139, 139, 24, 25, 'H')
S.fill(134, 138, 24, 25, '%')
S.put(134, 30, 'b')                                 # its guards, at the bench
S.put(138, 30, 't')
S.put(126, G - 1, 'g')
S.put(136, G - 1, '4')
S.put(122, G - 1, '+')
S.put(130, SROOF - 1, 't')                          # on the roof
S.put(126, SROOF - 1, '5')
S.put(140, SROOF - 1, 'j')
S.label(126, 25, 'SHED')

# ---- The end of the garden: the barbecue behind a brick wall, and the oak
S.fill(147, 148, G - 3, G - 1, 'B')
S.fill(147, 156, 29, 29, 'W')                       # the gazebo's roof, on the oak: the gas
S.back_fill(149, 156, 30, G - 1)                    # gathers under it
S.line('LEVER 146 34 Q GRILL')
S.line('FURNACE 150 34 0 Q')
S.line('LEAK 152 35')
S.put(154, G - 1, 't')
S.put(156, G - 1, 't')
S.label(152, G + 2, 'GAZEBO')
# the oak: a trunk of wood, its branches a stair up from the shed roof to the treehouse
S.fill(157, 158, 8, G - 1, 'W')
S.put(154, 28, 'g')
S.fill(145, 156, 20, 20, 'W')
S.put(152, 19, 'g')
S.fill(148, 156, 16, 16, 'W')
S.fill(151, 156, 12, 12, 'W')                       # the treehouse: its floor and roof
S.fill(151, 156, 8, 8, 'W')
S.back_fill(152, 156, 9, 11)
S.put(155, 11, 'g')
S.put(153, 11, '+')
S.label(153, 5, 'TREEHOUSE')

# ---- The sky: clouds, a flock, birds on the ridge
for x, y in ((10, 4), (34, 7), (62, 3), (88, 6), (112, 4), (136, 8)):
    S.back(x, y, 'O')
S.back(120, 12, 'w')
S.back(30, 14, 'w')
S.back(MID - 4, RIDGE - 1, 'v')
S.back(MID + 5, RIDGE - 1, 'v')
S.back(128, SROOF - 1, 'v')

S.datum(2, G, 'GROUND')
S.datum(SX1 + 2, SROOF, 'SHED ROOF')
S.note(2, 16, "1. AT 1:25|YOU ARE 45 CM TALL:|A GARDEN ROBOT. THE POND|IS DEEP.", 15, 38)
S.note(30, 2, "2. THE GREENHOUSE|THIN GLASS, A PANE A SHOT.|VENTS OPENS THE ROOF. THE|"
       "HEATER IS ALIGHT.", 30, 32)
S.note(100, 13, "3. THE WATER BUTT|ITS TAP FLOODS THE PATCH.", 112, 29)
S.note(108, 1, "4. THE SHED|PAINT AND PETROL ARE GAS;|THE WEEDKILLER, ACID.", 136, 24)

S.write('levels/PACK2/LEVEL3.TXT', 203, """; Blueprint map pack 2, level 3: the greenhouse and shed, at 1:25. Made by
; tools/levelgen/pack2_level3.py, but it's a plain level file: edit it by hand as you like.
; Key as in TRAIN/LEVEL1.TXT; ~ water and % acid (the weedkiller). @RULER 12 25 CM: 12
; pixels to 25 cm. Its levers, VENTS, BUTT TAP and GRILL: @LEVER and the rest, control.h.
""", 'GREENHOUSE', '1:25', '12 25 CM', date='07.12.26', reach=(154, 11, 'THE TREEHOUSE'),
        item=(123, 28, 'SEED PACKETS'), clock=300)
