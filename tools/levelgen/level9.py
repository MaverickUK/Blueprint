# Writes levels/LEVEL9.TXT: inside the 486, at 1:5, where you're 9 cm tall. A tower case drawn
# as a section: the power supply at the top of the back (a furnace, with its fan), the drive
# bays at the top of the front, the motherboard behind everything (chips and tracks drawn on
# the back wall), the CPU's heatsink (steel fins), expansion cards (aluminium shelves out
# from the back panel), capacitors (gas canisters) and ribbon cables (frames, which you pass
# through). Almost all of it is up: you climb the cards, then jetpack between the bays. The
# boot floppy is in the top bay.
#
# Run from the repo root: python3 tools/levelgen/level9.py. It overwrites the file: once the
# level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 120, 62
S = Sheet(W, H)
FLOOR = 57                      # the case's floor: stand in row 56
BACK, FRONT = 3, 116            # the back panel and the front, steel
ROOF = 3

# ---- The case, and the desk it stands on
S.fill(1, W - 2, FLOOR + 1, H - 2, '#')        # the desk
S.fill(BACK, FRONT, FLOOR, FLOOR, 'S')
S.fill(BACK, FRONT, ROOF, ROOF, 'S')
S.fill(BACK, BACK, ROOF, FLOOR, 'S')
S.fill(FRONT, FRONT, ROOF, FLOOR, 'S')
S.back_fill(BACK + 1, FRONT - 1, ROOF + 1, FLOOR - 1)
S.label(60, FLOOR + 2, 'DESK')

# ---- The start: the floor of the case, by the back panel
S.put(6, FLOOR - 1, 'P')
S.put(10, FLOOR - 1, '2')

# ---- Expansion cards: shelves out from the back panel, a step up each, staggered so each
# one's end is a jump from the one below. Chips on them; capacitors between.
CARDS = [(53, 4, 22), (49, 14, 34), (45, 4, 24), (41, 14, 38), (37, 4, 26)]
for y, x0, x1 in CARDS:
    S.fill(x0 if x0 > 4 else BACK + 1, x1, y, y, 'A')
S.fill(14, 14, 50, 52, 'F')                     # the cards' brackets, holding them apart
S.fill(14, 14, 42, 44, 'F')
S.back(9, 52, 'U')
S.back(26, 48, 'U')
S.back(12, 44, 'U')
S.back(30, 40, 'U')
S.fill(32, 33, 47, 48, 'C')                     # capacitors on the cards, where they're
S.fill(34, 35, 39, 40, 'C')                     # clear of the card above: gas
S.put(8, 52, 'g')
S.put(29, 48, 'g')
S.put(8, 44, '+')
S.put(22, 44, 'j')
S.put(30, 40, 'b')
S.put(10, 36, '3')
S.label(30, 54, 'ISA CARDS')

# the floor: capacitors and a brute, the board's battery
S.fill(40, 41, 55, 56, 'C')
S.fill(64, 65, 55, 56, 'C')
S.put(52, 56, 'g')
S.put(74, 56, 'j')
S.put(80, 56, '+')

# ---- The CPU: under its heatsink (steel fins on a base), a fan over it
HS_X0, HS_X1, HS_Y = 44, 58, 37                 # the base; fins above it
S.fill(HS_X0, HS_X1, HS_Y, HS_Y, 'S')
for x in range(HS_X0, HS_X1 + 1, 2):
    S.fill(x, x, HS_Y - 3, HS_Y - 1, 'S')
S.back(51, HS_Y - 4, 'F')                       # its fan
S.back(50, HS_Y + 4, 'U')                       # the 486 itself, under it
S.label(51, HS_Y + 7, 'CPU 486DX2')
S.put(48, HS_Y - 4, 'g')
S.put(54, HS_Y - 4, '=')
# the way up to it: RAM sticks, standing on the board's edge (aluminium, upright)
for x, y0 in ((58, 53), (64, 49), (70, 45), (76, 41)):
    S.fill(x, x + 3, y0, y0, 'A')
    S.fill(x + 1, x + 1, y0 + 1, FLOOR - 1, 'F')   # held up on a frame you pass through
S.label(70, 52, 'SIMMS')
S.fill(62, 74, 37, 37, 'A')                    # a step from the RAM over to the heatsink
S.put(66, 36, 'g')

# ---- The power supply: a steel box at the top of the back, a furnace in it, its fan on
# the back panel, a door in its side (a vent you shoot open)
PSU_X1, PSU_Y1 = 28, 14
S.fill(BACK + 1, PSU_X1, PSU_Y1, PSU_Y1, 'S')
S.fill(PSU_X1, PSU_X1, ROOF + 1, PSU_Y1, 'S')
S.fill(PSU_X1, PSU_X1, PSU_Y1 - 3, PSU_Y1 - 1, 'D')
S.line('FURNACE 12 12 0')                       # its transformer, red hot
S.back(20, PSU_Y1 - 1, 'F')
S.put(22, PSU_Y1 - 1, '4')
S.put(6, PSU_Y1 - 1, '+')
S.label(15, 6, 'POWER SUPPLY')
# a shelf under it, to get to its door from the cards
S.fill(18, 34, 26, 26, 'A')
S.put(30, 25, 't')
S.fill(30, 40, 30, 30, 'A')                     # and a step down from that to the heatsink
S.put(38, 29, 'j')

# ---- The drive bays: shelves out from the front, on a rail (frames: the ribbon cables come
# down through them). From the bottom: the hard disk, the CD-ROM, and the floppy at the top.
RAIL = 86
BAYS = [(31, 'HARD DISK'), (24, 'CD-ROM'), (17, 'TAPE'), (10, 'FLOPPY')]
for y, name in BAYS:
    S.fill(RAIL, FRONT - 1, y, y, 'S')
    S.fill(104, FRONT - 1, y - 2, y - 1, 'S')   # the drive, a steel box at the back of its bay
    S.label(110, y - 3, name)
S.fill(RAIL, RAIL, ROOF + 1, 31, 'F')
S.fill(104, 104, 8, 9, 'D')                     # the floppy drive's door
S.put(92, 30, 'g')
S.put(98, 30, '+')
S.put(90, 23, 't')
S.put(100, 23, '6')
S.put(94, 16, 'b')
S.put(89, 16, 'j')
S.put(92, 9, 't')
S.put(88, 9, '5')
# ribbon cables: from the bays down to the board, frames you pass through, and the shelf
# under the bays to get up to them from the heatsink's side
S.fill(80, 80, 32, FLOOR - 1, 'F')
S.fill(96, 96, 32, FLOOR - 1, 'F')
S.fill(78, RAIL - 1, 35, 35, 'A')
S.put(82, 34, 'g')
S.fill(98, FRONT - 1, 45, 45, 'A')               # a shelf low on the front: the speaker,
S.fill(88, 91, 53, 53, 'A')                     # and steps up to it
S.fill(93, 96, 49, 49, 'A')
S.put(108, 44, 'b')
S.put(102, 44, '+')
S.back(108, 50, 'Q')                            # the speaker's cone, drawn as a cog

# ---- The motherboard: tracks and chips all over the back wall
for x, y in ((38, 52), (60, 47), (88, 50), (34, 30), (64, 28), (40, 20), (70, 18), (56, 12),
             (90, 40), (24, 34), (46, 46), (74, 10)):
    S.back(x, y, 'x')
for x, y in ((30, 56), (90, 56), (60, 22), (40, 10), (74, 32), (110, 56)):
    S.back(x, y, 'U')
S.label(60, 26, 'MOTHERBOARD')

S.datum(100, FLOOR, 'FLOOR')
S.datum(15, 37, 'CARD 5')
S.datum(19, 26, 'SHELF')
S.note(36, 14, "1. AT 1:5|YOU ARE 9 CM TALL. THE CASE|IS ALL UP: CLIMB THE CARDS,|"
       "THEN JET BETWEEN THE BAYS.", 24, 44)
S.note(32, 5, "2. THE POWER SUPPLY|ITS TRANSFORMER IS A FURNACE.|"
       "CAPACITORS (GREEN) ARE GAS.", 12, 12)
S.note(60, 5, "3. RIBBON CABLES|ARE FRAMES: YOU PASS|THROUGH THEM.", RAIL, 14)

S.write(9, """; Blueprint level 9: inside the 486, at 1:5. Made by tools/levelgen/level9.py, but it's a
; plain level file: edit it by hand as you like. Key as in LEVEL1.TXT; background: U a chip,
; x circuit tracks, F a fan. @RULER 12 5 CM: 12 pixels to 5 cm.
""", 'INSIDE THE 486', '1:5', '12 5 CM', reach=(95, 9, 'THE FLOPPY BAY'),
        item=(96, 9, 'BOOT FLOPPY'), clock=300)
