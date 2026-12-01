# Writes levels/LEVEL10.TXT: the loft railway, at 1:10, where you're 18 cm tall. A model
# railway in an attic, held by toy soldiers. The roof is pitched (wood rafters, a dormer of
# glass); the railway is on a baseboard on legs, its trains belts that carry you; its scenery
# is balsa and card: a station, cottages, a hill with a tunnel, a signal box. Nearly all of
# it is wood, so fire spreads wildly: the flamer will burn the level down round you. Under
# the baseboard, boxes, paint tins (gas) and a water tank, and a cat asleep under the eaves.
# The drawing measures in millimetres.
#
# Run from the repo root: python3 tools/levelgen/level10.py. It overwrites the file: once
# the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 48
S = Sheet(W, H)
FLOOR = 40                  # the loft's floor (joists): stand in row 39
BOARD = 30                  # the baseboard's top: stand in row 29
RIDGE, EAVES = 4, 30        # the roof's height at the middle, and at the ends


def roof_y(x):
    return RIDGE + abs(x - W // 2) * (EAVES - RIDGE) // (W // 2)


# ---- The house: the ceiling below the loft, its floor, and the roof over it
S.fill(1, W - 2, FLOOR + 1, H - 2, '#')
S.fill(1, W - 2, FLOOR, FLOOR, 'W')                 # the joists and boards
for x in range(1, W - 1):
    S.fill(x, x, roof_y(x), roof_y(x), 'W')         # the rafters, a step a column
    S.back_fill(x, x, roof_y(x) + 1, FLOOR - 1)
S.fill(38, 40, roof_y(39) - 1, roof_y(39), 'G')     # a dormer window in the roof
S.fill(118, 120, roof_y(119) - 1, roof_y(119), 'G')
S.fill(60, 100, 13, 13, 'W')                        # the collar beam, high in the roof
S.fill(78, 82, roof_y(80) + 1, 12, 'F')             # the king post, to the ridge

# ---- The start: on the floor at the left, boxes up to the baseboard
S.put(6, FLOOR - 1, 'P')
S.put(10, FLOOR - 1, '2')
S.fill(12, 15, 36, FLOOR - 1, 'W')                  # a cardboard box: a step up
S.fill(16, 19, 33, FLOOR - 1, 'W')                  # and a bigger one, to the board
S.label(13, 34, 'BOXES')

# ---- The baseboard: a table on legs, the track on it
BX0, BX1 = 20, 142
S.fill(BX0, BX1, BOARD, BOARD, 'W')
for x in (BX0, 52, 84, 112, BX1):
    S.fill(x, x, BOARD + 1, FLOOR - 1, 'F')         # legs: frames, so you walk under it
# the trains: belts along the track, one each way
S.fill(24, 58, BOARD, BOARD, '>')
S.fill(88, 134, BOARD, BOARD, '<')
S.back(32, BOARD - 1, 'N')
S.back(120, BOARD - 1, 'N')
S.label(41, BOARD + 2, 'UP LINE')
S.label(111, BOARD + 2, 'DOWN LINE')

# the cottages: balsa boxes with card roofs, a door each
for x0 in (26, 44):
    S.fill(x0, x0 + 6, 24, 24, 'W')
    S.fill(x0, x0, 25, BOARD - 1, 'W')
    S.fill(x0 + 6, x0 + 6, 25, BOARD - 1, 'W')
    S.fill(x0, x0, 27, BOARD - 1, 'D')              # doors you shoot through
    S.fill(x0 + 6, x0 + 6, 27, BOARD - 1, 'D')
    S.fill(x0 + 3, x0 + 3, 23, 23, 'W')             # a chimney
S.put(29, BOARD - 1, 'g')
S.put(47, BOARD - 1, '+')
S.put(38, BOARD - 1, 'g')
S.label(40, 21, 'COTTAGES')

# the station: a long balsa shed, glazed, a frame each end, a canopy over the platform
S.fill(62, 78, 21, 21, 'W')
S.fill(62, 62, 22, 25, 'W')
S.fill(78, 78, 22, 25, 'W')
S.fill(62, 62, 26, BOARD - 1, 'F')
S.fill(78, 78, 26, BOARD - 1, 'F')
S.fill(66, 74, 23, 24, '|')                         # its windows, behind: card and acetate
S.put(68, BOARD - 1, 'b')
S.put(72, BOARD - 1, '3')
S.put(65, BOARD - 1, 'j')
S.fill(64, 76, 17, 17, 'W')                         # a sign over it, on the roof
S.put(70, 20, 'g')                                  # on the station roof
S.label(70, 15, 'STATION')

# the hill: papier mache over a wooden frame, a tunnel through it for the down line
for y in range(20, BOARD):
    half = (y - 20) * 2 + 2
    S.fill(104 - half, 104 + half, y, y, 'W')
S.fill(82, 126, 26, BOARD - 1, '.')                 # the tunnel, right through it
S.fill(92, 92, 26, BOARD - 1, 'F')                  # its props
S.fill(116, 116, 26, BOARD - 1, 'F')
S.put(104, 19, 't')                                 # on the top
S.put(100, BOARD - 1, 'g')                          # in the tunnel
S.put(108, BOARD - 1, '6')
S.label(104, 16, 'TUNNEL HILL')

# the signal box: up on legs at the end of the hill, under the roof, a jump up from the line
S.fill(120, 128, 26, 26, 'W')                       # its floor
S.fill(120, 128, 22, 22, 'W')                       # its roof
S.fill(120, 120, 23, 25, 'D')                       # its door
S.fill(128, 128, 23, 25, '|')                       # its window
S.fill(121, 121, 27, BOARD - 1, 'F')
S.fill(127, 127, 27, BOARD - 1, 'F')
S.put(126, 25, 't')
S.put(123, 25, '4')
S.label(124, 20, 'SIGNAL BOX')

# ---- Under the board, and the far end of the loft
S.fill(30, 33, 37, FLOOR - 1, 'W')                  # boxes
S.fill(60, 61, 38, FLOOR - 1, 'C')                  # paint tins
S.fill(64, 64, 39, 39, 'C')
S.put(42, FLOOR - 1, 'g')
S.put(56, FLOOR - 1, 'j')
S.put(74, FLOOR - 1, 'b')
S.put(92, FLOOR - 1, '=')
S.put(98, FLOOR - 1, 'g')
S.fill(118, 120, 37, FLOOR - 1, 'C')                # a can of thinners, and the glue
S.put(126, FLOOR - 1, '5')
S.put(104, FLOOR - 1, '+')
S.label(80, 36, 'UNDER THE BASEBOARD')
# the water tank: steel, on bearers, the cat asleep beside it
S.fill(146, 154, 32, 37, 'S')
S.fill(146, 146, 38, FLOOR - 1, 'W')
S.fill(154, 154, 38, FLOOR - 1, 'W')
S.put(138, FLOOR - 1, 'g')
S.back(143, FLOOR - 1, 'Z')
S.put(148, 31, '+')
S.label(150, 29, 'TANK')

# ---- The background: a bulb hung from the collar beam, cobwebbed rafters
S.back(70, 14, 'l')
S.back(90, 14, 'l')
S.back(50, 26, 'l')

S.datum(2, FLOOR, 'FLOOR')
S.datum(BX1 + 2, BOARD, 'BASEBOARD')
S.note(4, 14, "1. AT 1:10|YOU ARE 18 CM TALL, THE|ENEMY TOY SOLDIERS.", 16, 33)
S.note(42, 6, "2. BALSA AND CARD|NEARLY ALL OF IT IS WOOD:|IT BURNS. CAREFUL WITH|"
       "THE FLAMER.", 62, 21)
S.note(100, 6, "3. THE TRAINS|BELTS: RIDE THEM, OR|FIGHT AGAINST THEM.", 120, 29)

S.write(10, """; Blueprint level 10: the loft railway, at 1:10. Made by tools/levelgen/level10.py, but
; it's a plain level file: edit it by hand as you like. Key as in LEVEL1.TXT; background:
; N a locomotive, Z a cat. @RULER 12 100 MM: 12 pixels to 100 mm.
""", 'LOFT RAILWAY', '1:10', '12 100 MM', reach=(124, 25, 'THE SIGNAL BOX'),
        item=(150, 31, 'CLOCKWORK KEY'), clock=300)
