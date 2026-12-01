# Writes levels/LEVEL18.TXT: the city, at 1:1000, where you're 18 m tall: a ten-storey block
# is five tiles. A whole skyline, left to right: the suburbs (wooden houses you step over),
# the old town (brick and stone, a church), the river and its bridge, downtown (an elevated
# motorway on piers over the mid-rise, a glass tower), and the gasworks (a holder full of
# gas, chimneys). Everything but the ground breaks. Its mission is Demolition (@QUOTA): break
# 40 percent of it against the clock.
#
# Run from the repo root: python3 tools/levelgen/level18.py. It overwrites the file: once
# the level has been edited by hand, edit that instead.
import os
import random
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 48
S = Sheet(W, H)
G = 40                                  # the street: stand in row 39
rng = random.Random(18)                 # the same city every time

S.fill(1, W - 2, G, H - 2, '#')         # the ground: nothing breaks it, so the quota is
                                        # all city


def block(x0, w, h, ch, windows=None):
    """A building, w wide and h high, of ch; windows (a pane material) in every other column
    of every other row, inside its walls."""
    S.fill(x0, x0 + w - 1, G - h, G - 1, ch)
    if windows and w >= 3:
        for y in range(G - h + 1, G - 1, 2):
            for x in range(x0 + 1, x0 + w - 1, 2):
                S.put(x, y, windows)


# ---- The suburbs: wooden houses, a step high, gardens between
S.put(3, G - 1, 'P')
S.put(7, G - 1, '6')
x = 9
while x < 24:
    w = rng.choice((3, 4))
    block(x, w, rng.choice((2, 3)), 'W')
    x += w + rng.choice((2, 3))
for x in (8, 15, 22):
    S.back(x, G - 1, 'f')                       # trees, at this scale
S.put(32, G - 7, 'g')
S.label(14, G - 7, 'SUBURBS')

# ---- The old town: brick and stone, rising to the church, falling to the river
OLD = [(26, 4, 4, 'B'), (31, 3, 6, 's'), (35, 4, 8, 'B'), (40, 3, 11, 's'),
       (44, 4, 7, 'B'), (49, 3, 4, 's')]
for x0, w, h, ch in OLD:
    block(x0, w, h, ch, '|')
S.fill(41, 41, G - 14, G - 12, 's')             # the church's steeple: a jump to get over
S.put(41, G - 15, 'B')
S.put(28, G - 5, 'g')
S.put(36, G - 9, 't')
S.put(45, G - 8, '+')
S.put(50, G - 5, '4')
S.put(25, G - 1, 'j')
S.label(38, G - 22, 'OLD TOWN')

# ---- The river and its bridge: a long steel span, bank to bank
S.fill(53, 69, G, G + 4, '.')
for x in range(53, 70):
    for y in range(G + 1, G + 5):
        S.back(x, y, '~')
S.fill(53, 69, G, G, 'S')
S.fill(53, 69, G - 3, G - 3, 'S')               # its girders, over the road
for x in range(53, 70, 4):
    S.fill(x, x, G - 2, G - 1, 'F')
S.put(60, G - 4, 'g')
S.label(61, G - 6, 'RIVER BRIDGE')

# ---- Downtown: a tower, the elevated motorway over the mid-rise, the glass tower
DECK = 30
S.fill(77, 112, DECK, DECK, 'S')                # the motorway, and its ramp up from the bank
for k, x in enumerate(range(71, 77, 2)):
    S.fill(x, x + 1, DECK + 6 - 3 * k, DECK + 6 - 3 * k, 'S')
    S.fill(x, x, DECK + 7 - 3 * k, G - 1, 'F')
for x in (80, 90, 100, 110):
    S.fill(x, x, DECK + 1, G - 1, 'F')          # its piers
MID = [(81, 4, 4, 'B'), (86, 3, 6, 'A'), (92, 4, 4, 's'), (97, 2, 6, 'B'), (102, 4, 4, 'A'),
       (107, 2, 3, 'B')]                        # low enough to stand on under the deck
for x0, w, h, ch in MID:
    block(x0, w, h, ch, '|')
S.put(84, G - 5, 'g')
S.put(94, G - 5, 'b')
S.put(104, G - 5, 'g')
S.put(88, DECK - 1, 't')
S.put(98, DECK - 1, '+')
S.put(106, DECK - 1, '4')
S.put(78, DECK - 1, '=')
S.label(95, DECK - 4, 'MOTORWAY')
# the glass tower: a curtain wall of glass on an aluminium frame, the tallest thing here
TX0 = 113
block(TX0, 7, 28, 'G')
for x in (TX0, TX0 + 6):
    S.fill(x, x, G - 28, G - 1, 'A')
for y in [G - 28] + list(range(DECK - 12, G, 4)):    # its roof, and floors: one level with
    S.fill(TX0, TX0 + 6, y, y, 'A')                  # the motorway
S.fill(TX0, TX0, DECK - 3, DECK - 1, 'G')       # where the motorway meets it: glass,
S.fill(TX0 + 6, TX0 + 6, DECK - 3, DECK - 1, 'G')   # and out the other side
S.put(TX0 + 3, G - 29, 't')
S.label(TX0 + 3, G - 32, 'TOWER')
S.label(95, G - 20, 'DOWNTOWN')

# ---- The gasworks: the holder (gas), a yard, chimneys, sheds
S.fill(123, 128, G - 3, G - 1, 'C')             # the gas holder, low: it's nearly empty
S.fill(122, 122, G - 4, G - 1, 'F')             # its guide frame
S.fill(129, 129, G - 4, G - 1, 'F')
S.fill(122, 129, G - 4, G - 4, 'S')
S.label(125, G - 7, 'GAS HOLDER')
S.put(133, G - 1, '+')
S.put(136, G - 1, '6')
S.put(142, G - 1, 'T')                          # the army's walker, in the yard
for x0, h in ((150, 16), (154, 13)):
    S.fill(x0, x0 + 1, G - h, G - 1, 'B')       # chimneys
block(147, 3, 4, 'W')
block(156, 2, 3, 'B')
S.put(145, G - 1, 'g')
S.label(150, G - 19, 'GASWORKS')

# ---- The sky
for x, y in ((10, 4), (40, 8), (70, 3), (100, 6), (135, 4)):
    S.back(x, y, 'O')
S.back(60, 12, 'w')


S.note(2, 10, "1. AT 1:1000|YOU ARE 18 M TALL. A TEN|STOREY BLOCK IS FIVE TILES.|"
       "EVERYTHING BUT THE GROUND|BREAKS.", 12, 36)
S.note(46, 3, "2. DEMOLITION|THE MISSION HERE: BREAK|40 PERCENT OF THE CITY|"
       "BEFORE THE CLOCK RUNS OUT.", 38, 20)
S.note(126, 10, "3. THE GASWORKS|THE HOLDER IS FULL OF GAS.", 125, 34)

S.write(18, """; Blueprint level 18: the city, at 1:1000. Made by tools/levelgen/level18.py, but it's a
; plain level file: edit it by hand as you like. Key as in LEVEL1.TXT.
; @RULER 12 10 M: 12 pixels to 10 m. @QUOTA 40: Demolition breaks 40 percent of it.
""", 'THE CITY', '1:1000', '12 10 M', reach=(TX0 + 3, G - 29, 'THE TOWER TOP'),
        clock=180, quota=40)
