# Writes levels/PACK2/LEVEL2.TXT: the loft railway, at 1:10, where you're 18 cm tall. A model
# railway in an attic, held by toy soldiers: a baseboard on legs, the track on it (its trains
# are belts that carry you), cottages and a station of balsa, a hill with a tunnel, and the
# signal box; under the board, boxes and paint tins; the cat asleep under the eaves. The
# drawing measures in millimetres.
#
# Revision B, after A (0.21.0's level 10): two flat corridors walked left to right, the roof
# empty, the trains doing nothing, and fire, in a loft of wood, that burned it all down.
#   - The signal box works the railway: POWER stops and starts both lines, REVERSE turns
#     them round, TUNNEL opens the gates at the tunnel's mouths, with soldiers dug in
#     between. Take the box, then use it.
#   - The level crossing at the end of the up line shuts behind anyone on the track circuit
#     just past it (a pressure plate), the station's brute ahead: an ambush.
#   - The header tank up on the collar beam is real water: its STOPCOCK opens its side, and
#     it pours onto the hill and the tunnel's mouths, putting out what burns there.
#   - Fire is in pieces now: the roof is slate and the floor is the plaster of the ceiling
#     below; the hill is a skin of wood over rock; the belts don't burn. Paint tins beside
#     the soldiers in the cottages.
#   - The roof is used: snipers on the collar beam, and on a shelf of boxes hung from the
#     rafters.
#
# Run from the repo root: python3 tools/levelgen/pack2_level2.py. It overwrites the file:
# once the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 48
S = Sheet(W, H)
FLOOR = 40                  # the loft's floor: stand in row 39
BOARD = 30                  # the baseboard's top: stand in row 29
RIDGE, EAVES = 4, 30        # the roof's height at the middle, and at the ends


def roof_y(x):
    return RIDGE + abs(x - W // 2) * (EAVES - RIDGE) // (W // 2)


# ---- The house: the ceiling below the loft (its plaster, stone, is the floor), and the
# roof over it, slate on its rafters
S.fill(1, W - 2, FLOOR + 1, H - 2, '#')
S.fill(1, W - 2, FLOOR, FLOOR, 's')
for x in range(1, W - 1):
    S.fill(x, x, roof_y(x), roof_y(x), 's')
    S.back_fill(x, x, roof_y(x) + 1, FLOOR - 1)
S.fill(38, 40, roof_y(39) - 1, roof_y(39), 'G')     # a dormer window in the roof
S.fill(118, 120, roof_y(119) - 1, roof_y(119), 'G')
S.label(24, 14, 'SLATES')

# the collar beam, high in the roof, hung from the king post and a queen post
S.fill(60, 100, 13, 13, 'W')
S.fill(78, 82, roof_y(80) + 1, 12, 'F')             # the king post, to the ridge
S.fill(97, 97, roof_y(97) + 1, 12, 'F')             # a queen post
S.put(64, 12, 'g')                                  # snipers on it
S.put(72, 12, 'g')
S.put(68, 12, 'j')

# the header tank on the beam: real water, its right side a gate on the STOPCOCK
S.fill(84, 84, 8, 12, 'S')
S.fill(85, 93, 9, 12, '~')
S.line('GATE 94 9 4 S')
S.line('LEVER 83 10 S STOPCOCK')
S.label(89, 7, 'HEADER TANK')

# a shelf of boxes hung from the rafters on the left
S.fill(36, 48, 22, 22, 'W')
S.fill(37, 37, roof_y(37) + 1, 21, 'F')
S.fill(47, 47, roof_y(47) + 1, 21, 'F')
S.fill(39, 40, 20, 21, 'W')                        # boxes on it: cover
S.put(43, 21, 'g')
S.put(45, 21, '+')

# ---- The start: on the floor at the left, boxes up to the baseboard
S.put(6, FLOOR - 1, 'P')
S.put(10, FLOOR - 1, '2')
S.fill(12, 15, 36, FLOOR - 1, 'W')                  # a cardboard box: a step up
S.fill(16, 19, 33, FLOOR - 1, 'W')                  # and a bigger one, to the board
S.label(13, 34, 'BOXES')

# ---- The baseboard: a table on legs, the track on it
BX0, BX1 = 20, 142
S.fill(BX0, BX1, BOARD, BOARD, 'W')
for x in (BX0, 36, 52, 68, 84, 98, 112, 128, BX1):
    S.fill(x, x, BOARD + 1, FLOOR - 1, 'F')         # legs: frames, so you walk under it
# the trains: belts along the track, one each way, worked from the signal box: running
# while POWER is off, turned round while REVERSE is on
UP0, UP1, DN0, DN1 = 24, 58, 88, 134
S.fill(UP0, UP1, BOARD, BOARD, '>')
S.fill(DN0, DN1, BOARD, BOARD, '<')
S.line('BELT %d %d %d !P V' % (UP0, BOARD, UP1 - UP0 + 1))
S.line('BELT %d %d %d !P V' % (DN0, BOARD, DN1 - DN0 + 1))
S.back(32, BOARD - 1, 'N')
S.back(120, BOARD - 1, 'N')
S.label(41, BOARD + 2, 'UP LINE')
S.label(111, BOARD + 2, 'DOWN LINE')

# the cottages: balsa boxes with card roofs, a door each side; soldiers by paint tins
for x0 in (26, 44):
    S.fill(x0, x0 + 6, 24, 24, 'W')
    S.fill(x0, x0, 25, BOARD - 1, 'W')
    S.fill(x0 + 6, x0 + 6, 25, BOARD - 1, 'W')
    S.fill(x0, x0, 27, BOARD - 1, 'D')              # doors you shoot through
    S.fill(x0 + 6, x0 + 6, 27, BOARD - 1, 'D')
    S.fill(x0 + 3, x0 + 3, 23, 23, 'W')             # a chimney
S.put(29, BOARD - 1, 'g')
S.put(31, BOARD - 1, 'C')
S.put(46, BOARD - 1, 'g')
S.put(48, BOARD - 1, 'C')
S.put(38, BOARD - 1, 'g')
S.label(38, 25, 'COTTAGES')

# the level crossing: a gate at the end of the up line, open until someone stands on the
# track circuit just past it (a plate): then it shuts behind them, the station's brute ahead
S.line('GATE 59 26 4 !K')
S.line('PLATE 60 30 2 K')
S.label(59, 24, 'CROSSING')

# the station: a long balsa shed, glazed, a frame each end, a canopy over the platform
S.fill(62, 78, 21, 21, 'W')
S.fill(62, 62, 22, 25, 'W')
S.fill(78, 78, 22, 25, 'W')
S.fill(62, 62, 26, BOARD - 1, 'F')
S.fill(78, 78, 26, BOARD - 1, 'F')
S.fill(66, 74, 23, 24, '|')                         # its windows, behind: card and acetate
S.put(68, BOARD - 1, 'b')
S.put(74, BOARD - 1, '3')
S.put(63, BOARD - 1, 'j')
S.fill(64, 76, 17, 17, 'W')                         # a sign over it, on the roof
S.put(70, 20, 'g')                                  # on the station roof
S.label(70, 15, 'STATION')

# the hill: papier mache, a skin of wood over rock, a tunnel through it for the down line,
# gated at each mouth from the signal box (TUNNEL), soldiers dug in between
for y in range(20, BOARD):
    half = (y - 20) * 2 + 2
    S.fill(104 - half, 104 + half, y, y, 'W')
    if y >= 22:                                     # rock inside, the wood two tiles thick
        S.fill(104 - half + 2, 104 + half - 2, y, y, 's')
S.fill(82, 126, 26, BOARD - 1, '.')                 # the tunnel, right through it
S.fill(92, 92, 26, BOARD - 1, 'F')                  # its props
S.fill(116, 116, 26, BOARD - 1, 'F')
S.line('GATE 89 26 4 T')
S.line('GATE 117 26 4 T')
S.put(104, 19, 't')                                 # on the top
S.put(98, BOARD - 1, 'g')                           # in the tunnel
S.put(104, BOARD - 1, 'g')
S.put(108, BOARD - 1, '6')
S.label(104, 16, 'TUNNEL HILL')

# the signal box: up on legs at the end of the hill, under the roof, its levers on the wall
SB0, SB1 = 118, 130
S.fill(SB0, SB1, 26, 26, 'W')                       # its floor
S.fill(SB0, SB1, 21, 21, 'W')                       # its roof
S.fill(SB0, SB0, 22, 22, 'W')
S.fill(SB0, SB0, 23, 25, 'D')                       # its door
S.fill(SB1, SB1, 22, 22, 'W')                       # a doorway on the right, and steps up
for k in range(4):                                  # to it from the board, as signal boxes have
    S.fill(SB1 + 1 + k, SB1 + 1 + k, 26 + k, BOARD - 1, 'W')
S.fill(SB0 + 1, SB0 + 1, 27, BOARD - 1, 'F')
S.fill(SB1 - 1, SB1 - 1, 27, BOARD - 1, 'F')
S.line('LEVER %d 22 P POWER' % (SB0 + 2))
S.line('LEVER %d 22 V REVERSE' % (SB0 + 6))
S.line('LEVER %d 22 T TUNNEL' % (SB0 + 10))
S.put(129, 25, 'g')
S.put(140, 29, '4')
S.label(124, 19, 'SIGNAL BOX')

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
# the old tank, empty now, on bearers: the cat asleep beside it
S.fill(146, 154, 32, 37, 'S')
S.fill(146, 146, 38, FLOOR - 1, 'W')
S.fill(154, 154, 38, FLOOR - 1, 'W')
S.put(138, FLOOR - 1, 'g')
S.back(143, FLOOR - 1, 'Z')
S.put(148, 31, '+')

# ---- The background: bulbs hung from the collar beam
S.back(70, 14, 'l')
S.back(90, 14, 'l')
S.back(50, 26, 'l')

S.datum(2, FLOOR, 'FLOOR')
S.datum(BX1 + 2, BOARD, 'BASEBOARD')
S.note(2, 16, "1. AT 1:10|YOU ARE 18 CM TALL, THE|ENEMY TOY SOLDIERS.", 16, 33)
S.note(2, 22, "2. BALSA AND CARD|IT BURNS. THE TANK'S STOPCOCK|POURS ITS WATER ON THE HILL.", 31, 29)
S.note(106, 4, "3. THE SIGNAL BOX|ITS LEVERS STOP, START AND|TURN THE TRAINS, AND OPEN|THE TUNNEL.", 120, 22)
S.note(48, 3, "4. THE CROSSING|IT SHUTS BEHIND ANYONE ON THE|TRACK CIRCUIT JUST PAST IT.", 59, 26)

S.write('levels/PACK2/LEVEL2.TXT', 202, """; Blueprint map pack 2, level 2: the loft railway, at 1:10. Made by
; tools/levelgen/pack2_level2.py, but it's a plain level file: edit it by hand as you like.
; Key as in TRAIN/LEVEL1.TXT; background: N a locomotive, Z a cat. @RULER 12 100 MM: 12
; pixels to 100 mm. The trains are belts on the signal box's levers (@BELT, control.h).
""", 'LOFT RAILWAY', '1:10', '12 100 MM', reach=(124, 25, 'THE SIGNAL BOX'),
        item=(150, 31, 'CLOCKWORK KEY'), clock=300)
