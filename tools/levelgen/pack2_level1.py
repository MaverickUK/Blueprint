# Writes levels/PACK2/LEVEL1.TXT: inside the 486, at 1:5, where you're 9 cm tall. A tower
# case drawn as a section: the power supply at the top of the back, the drive bays at the
# top of the front, the motherboard behind everything (chips and tracks drawn on the back
# wall), the CPU's heatsink (steel fins), expansion cards (aluminium shelves out from the
# back panel) and ribbon cables (frames, which you pass through). You climb the cards, then
# jet between the bays; the boot floppy is in the top one.
#
# Revision B, after playing A (which was 0.21's level 9): it was an empty climb, a guard a
# shelf. Now the case works against them:
#   - capacitors that leak acid (glass cans of it) stand on the cards among the guards:
#     shoot one, and the acid runs along the card, burning them, and eats through the
#     aluminium, dropping them;
#   - the guards stand in twos and threes, behind chips (steel blocks);
#   - the power supply is full of capacitor gas and guards, its transformer (a furnace) off:
#     its POWER switch is out of reach, in a slot by the roof, but the CD-ROM drive has a
#     laser in it, and there's a mirror over the slot's mouth;
#   - the floppy bay is shut behind a gate, and the EJECT button in the tape bay opens it
#     for six seconds.
#
# Run from the repo root: python3 tools/levelgen/pack2_level1.py. It overwrites the file:
# once the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 120, 62
S = Sheet(W, H)
FLOOR = 57                      # the case's floor: stand in row 56
BACK, FRONT = 3, 116            # the back panel and the front, steel
ROOF = 3


def acid_can(x0, x1, y0, y1):
    """A capacitor that leaks acid: a glass can from (x0, y0) to (x1, y1), full of it."""
    S.box(x0, x1, y0, y1, 'G')
    S.fill(x0 + 1, x1 - 1, y0 + 1, y1 - 1, '%')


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
# one's end is a jump from the one below; brackets (frames) holding them apart.
CARDS = [(53, 4, 22), (49, 14, 34), (45, 4, 24), (41, 14, 38), (37, 4, 26)]
for y, x0, x1 in CARDS:
    S.fill(x0, x1, y, y, 'A')
S.fill(14, 14, 50, 52, 'F')
S.fill(14, 14, 42, 44, 'F')
S.back(9, 52, 'U')
S.back(26, 48, 'U')
S.back(12, 44, 'U')
S.back(30, 40, 'U')
S.label(30, 54, 'ISA CARDS')

S.put(8, 52, 'g')                               # card 1: one, to start
# card 2: two in a trough between a chip and a lip at the card's end, a can of acid at that
# end. A glass can shatters whole, so the acid pools round them, and eats the card.
S.fill(35, 35, 49, 49, 'A')
S.put(35, 48, 'S')
S.fill(26, 26, 47, 48, 'S')                     # a chip, two high
S.put(20, 48, 'S')
S.put(27, 48, 'g')
S.put(30, 48, 'g')
acid_can(31, 34, 42, 48)
# card 3: two behind a chip; health and fuel
S.put(8, 44, '+')
S.put(22, 44, 'j')
S.put(15, 44, 'S')
S.put(12, 44, 'g')
S.put(18, 44, 'g')
# card 4: a brute and a grunt in a trough, and a tall can at its end, over card 2: its acid
# eats through card 4, and down onto card 2's
S.fill(39, 39, 41, 41, 'A')                     # a lip at its end
S.put(39, 40, 'S')
S.fill(27, 27, 39, 40, 'S')
S.put(29, 40, 'g')
S.put(32, 40, 'b')
acid_can(35, 38, 33, 40)
# card 5: the shotgun's spot, a grunt behind a chip, a capacitor of gas by him
S.put(10, 36, '3')
S.put(17, 36, 'S')
S.put(21, 36, 'g')
S.fill(24, 25, 35, 36, 'C')

# the floor: capacitors of gas, a grunt between them
S.fill(55, 56, 55, 56, 'C')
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
S.put(47, HS_Y - 4, 'g')                        # two among the fins
S.put(55, HS_Y - 4, 'g')
S.put(51, HS_Y - 4, '=')
# the way up to it: RAM sticks, standing on the board's edge (aluminium, upright)
for x, y0 in ((58, 53), (64, 49), (70, 45), (76, 41)):
    S.fill(x, x + 3, y0, y0, 'A')
    S.fill(x + 1, x + 1, y0 + 1, FLOOR - 1, 'F')   # held up on a frame you pass through
S.label(70, 52, 'SIMMS')
S.fill(62, 74, 37, 37, 'A')                    # a step from the RAM over to the heatsink
S.put(66, 36, 'g')

# ---- The power supply: a low steel box at the top of the back, its door (a vent you shoot
# open) on its side. Off, nothing in it works; the POWER switch heats its transformer (a
# furnace) and a capacitor beside it vents gas: the two meet among its guards, and flare
# every second or so (a lit leak flames out, and leaks again).
PSU_X1, PSU_Y1 = 28, 14
S.fill(BACK + 1, PSU_X1, PSU_Y1, PSU_Y1, 'S')
S.fill(PSU_X1, PSU_X1, ROOF + 1, PSU_Y1, 'S')
S.fill(PSU_X1, PSU_X1, PSU_Y1 - 3, PSU_Y1 - 1, 'D')
S.fill(BACK + 1, PSU_X1 - 1, PSU_Y1 - 5, PSU_Y1 - 5, 'S')     # its lid: inside, four high
S.line('FURNACE 10 12 0 P')                     # its transformer, on the switch
S.line('LEAK 15 12 P')                          # a capacitor, venting, on the switch
S.back(22, PSU_Y1 - 1, 'F')
S.put(18, PSU_Y1 - 1, 'g')
S.put(21, PSU_Y1 - 1, 'g')
S.put(25, PSU_Y1 - 1, '4')
S.put(5, PSU_Y1 - 1, '+')
S.label(15, 7, 'POWER SUPPLY')
# the switch: on the power supply's side, in a slot by the roof that nothing reaches but a
# beam turned in at its mouth by a mirror (\: a beam going up turns left)
S.fill(29, 35, 4, 4, 'S')                       # the slot's top
S.fill(29, 34, 6, 6, 'S')                       # and its floor
S.put(35, 5, '\\')
S.line('LEVER 29 5 P POWER')

# a shelf under it, to get to its door from the cards
S.fill(18, 34, 26, 26, 'A')
S.put(30, 25, 't')
S.fill(30, 40, 30, 30, 'A')                     # and a step down from that to the heatsink:
S.put(38, 29, 'j')                              # stand on it under the mirror

# ---- The drive bays: shelves out from the front, on a rail (frames: the ribbon cables come
# down through them). From the bottom: the hard disk, the CD-ROM, the tape, and the floppy at
# the top, behind a gate.
RAIL = 86
BAYS = [(31, 'HARD DISK'), (24, 'CD-ROM'), (17, 'TAPE'), (10, 'FLOPPY')]
for y, name in BAYS:
    S.fill(RAIL, FRONT - 1, y, y, 'S')
    S.fill(104, FRONT - 1, y - 2, y - 1, 'S')   # the drive, a steel box at the back of its bay
    S.label(110, y - 3, name)
S.fill(RAIL, RAIL, ROOF + 1, 31, 'F')
S.fill(104, 104, 8, 9, 'D')                     # the floppy drive's door
S.put(92, 30, 'g')                              # the hard disk's bay
S.put(96, 30, 'g')
S.put(99, 30, '+')
S.put(90, 23, 't')                              # the CD-ROM's: its laser
S.put(100, 23, '7')
S.put(94, 16, 'b')                              # the tape's: the eject button
S.put(89, 16, 'j')
S.line('BUTTON 100 12 6 E EJECT')                # over the brute's head
S.line('GATE 87 4 6 E')                         # the floppy bay's gate
S.put(97, 9, 'g')
S.put(100, 9, '5')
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
for x, y in ((38, 52), (88, 50), (34, 30), (64, 28), (40, 20), (70, 18), (56, 12),
             (90, 40), (24, 34), (74, 10)):
    S.back(x, y, 'x')
for x, y in ((30, 56), (90, 56), (60, 22), (40, 10), (110, 56)):
    S.back(x, y, 'U')
S.label(60, 26, 'MOTHERBOARD')

S.datum(100, FLOOR, 'FLOOR')
S.datum(19, 26, 'SHELF')
S.note(40, 44, "1. AT 1:5|YOU ARE 9 CM TALL. CLIMB THE|CARDS, THEN JET BETWEEN THE BAYS.", 24, 50)
S.note(44, 14, "2. CAPACITORS|THE GLASS ONES LEAK ACID: IT EATS|THE CARDS. THE GREEN ONES ARE GAS.", 32, 44)
S.note(40, 6, "3. THE POWER SUPPLY|ITS SWITCH IS OUT OF REACH, BUT THE|CD-ROM HAS A LASER, AND A MIRROR...", 35, 5)
S.note(60, 19, "4. THE FLOPPY BAY|THE EJECT BUTTON IN THE TAPE BAY|OPENS IT FOR SIX SECONDS.", 100, 12)

S.write('levels/PACK2/LEVEL1.TXT', 201, """; Blueprint map pack 2, level 1: inside the 486, at 1:5. Made by
; tools/levelgen/pack2_level1.py, but it's a plain level file: edit it by hand as you like.
; Key as in TRAIN/LEVEL1.TXT; background: U a chip, x circuit tracks, F a fan.
; @RULER 12 5 CM: 12 pixels to 5 cm. '%' is acid.
""", 'INSIDE THE 486', '1:5', '12 5 CM', reach=(95, 9, 'THE FLOPPY BAY'),
        item=(96, 9, 'BOOT FLOPPY'), clock=300, fixed=True)
