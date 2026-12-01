# Writes levels/LEVEL14.TXT: the suspension bridge, at 1:100: 150 m across a river, almost all
# of it spans. Two towers of concrete, the main cables of steel slung over them from the
# anchorages on the banks, the hangers frames (only a blast cuts one), the road deck steel,
# hung from them. Cut the right hangers and a stretch of deck falls, with the enemy convoy
# on it. Below is the river: fall in and it's a long climb back up the piers. Sparse and
# horizontal, the towers and cables a silhouette against the sky.
#
# Run from the repo root: python3 tools/levelgen/level14.py. It overwrites the file: once
# the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 48
S = Sheet(W, H)
DECK = 29                       # the road: stand in row 28
BED = 43                        # the river bed
BANK_L, BANK_R = 18, 142        # the banks' edges
TOWERS = (48, 110)              # each tower's left column; four wide
TOP = 8                         # the towers' tops
SAG = 22                        # the main span's cable at its lowest

# ---- The banks and the river bed; the river
S.fill(1, BANK_L, DECK, H - 2, 's')
S.fill(BANK_R, W - 2, DECK, H - 2, 's')
S.fill(1, W - 2, BED, H - 2, 's')
S.fill(1, W - 2, BED + 3, H - 2, '#')
for x in range(BANK_L + 1, BANK_R):
    for y in range(38, BED):
        S.back(x, y, '~')

# ---- The towers: concrete, a portal for the road, the pier under it to the river bed
for t in TOWERS:
    S.fill(t, t + 3, TOP, BED - 1, 'R')
    S.fill(t, t + 3, DECK - 5, DECK - 1, '.')       # the portal
    S.fill(t - 1, t + 4, TOP, TOP, 'R')             # its saddle, where the cable sits
    # ledges up the pier from the river, to the hatch in the deck beside it
    for k, y in enumerate((39, 35, 31)):
        x = t - 2 if k % 2 == 0 else t - 4
        S.fill(x, x + 1, y, y, 's')
S.label(TOWERS[0] + 2, TOP - 2, 'NORTH TOWER')
S.label(TOWERS[1] + 2, TOP - 2, 'SOUTH TOWER')

# ---- The deck: steel, from bank to bank, through the portals; a hatch by each tower
S.fill(BANK_L + 1, BANK_R - 1, DECK, DECK, 'S')
for t in TOWERS:
    S.fill(t - 4, t - 3, DECK, DECK, '.')


# ---- The main cable: from the anchorages up over the towers, sagging between, a step a column
def cable_y(x):
    a, b = TOWERS[0] + 1, TOWERS[1] + 2
    if x <= a:                                      # the side span down to the north bank
        return TOP + (a - x) * (DECK - 4 - TOP) // (a - 6)
    if x >= b:
        return TOP + (x - b) * (DECK - 4 - TOP) // (W - 7 - b)
    mid = (a + b) // 2
    return SAG - (abs(x - mid) * abs(x - mid)) * (SAG - TOP) // ((mid - a) * (mid - a))


for x in range(6, W - 6):
    if not any(t <= x <= t + 3 for t in TOWERS):
        S.put(x, cable_y(x), 'S')
# the anchorages, on the banks: blocks of concrete the cables run into, over the road
S.fill(1, 5, DECK - 8, DECK - 4, 'R')
S.fill(W - 6, W - 2, DECK - 8, DECK - 4, 'R')
S.label(4, DECK - 10, 'ANCHORAGE')
S.label(W - 5, DECK - 10, 'ANCHORAGE')
# the hangers: frames from the cable down to the deck, every third column over the water
for x in range(BANK_L + 2, BANK_R - 1, 3):
    if any(t - 4 <= x <= t + 4 for t in TOWERS):
        continue
    y = cable_y(x)
    if y < DECK - 1:
        S.fill(x, x, y + 1, DECK - 1, 'F')

# ---- The convoy, held up on the deck: trucks (a steel cab, wooden crates) and the escort
for x0, face in ((66, 1), (90, 1), (126, -1)):
    S.fill(x0, x0 + 4, DECK - 2, DECK - 1, 'W')     # the load
    cab = x0 + 5 if face > 0 else x0 - 2
    S.fill(cab, cab + 1, DECK - 3, DECK - 1, 'S')
S.put(64, DECK - 1, 'g')
S.put(74, DECK - 1, 't')
S.put(84, DECK - 1, 'g')
S.put(88, DECK - 1, 'b')
S.put(98, DECK - 1, 't')
S.put(122, DECK - 1, 'g')
S.put(134, DECK - 1, 'b')
S.put(150, DECK - 1, 't')
S.put(36, DECK - 1, 'g')
S.put(68, DECK - 4, 'g')                            # on a truck

# ---- Your end: the north bank
S.put(3, DECK - 1, 'P')
S.put(10, DECK - 1, '4')
S.put(14, DECK - 1, '+')
S.put(28, DECK - 1, '6')
S.put(22, DECK - 1, 'j')
S.put(40, DECK - 1, '2')
S.put(56, DECK - 1, '=')
S.put(80, DECK - 1, '+')
S.put(104, DECK - 1, '3')
S.put(118, DECK - 1, '+')
S.put(146, DECK - 1, '5')
S.put(TOWERS[0] + 1, TOP - 1, 'j')                  # on a tower top
S.put(TOWERS[1] + 1, TOP - 1, '+')
# down in the river: fuel, to get back up
S.put(40, BED - 1, 'j')
S.put(100, BED - 1, 'j')
S.put(90, BED - 1, 'g')
S.back(150, DECK - 1, 'L')
S.back(156, DECK - 1, 'T')
S.back(10, DECK - 1, 'L')

# ---- The sky
for x, y in ((14, 6), (40, 3), (72, 6), (98, 2), (130, 5), (150, 9)):
    S.back(x, y, 'O')
S.back(80, 12, 'w')
S.back(TOWERS[1] + 2, TOP - 1, 'v')

S.datum(2, DECK, 'DECK')
S.datum(BANK_L + 3, BED, 'RIVER BED')
S.note(60, 32, "1. THE HANGERS|FRAMES: A BLAST CUTS ONE.|CUT ENOUGH AND THE DECK|"
       "FALLS, WITH THE CONVOY.", 78, 26)
S.note(21, 32, "2. THE RIVER|FALL IN AND IT IS A LONG|CLIMB BACK UP THE PIER|"
       "TO THE HATCH.", 44, 31)
S.note(120, 32, "3. THE TOWERS|JET UP ALONG THE CABLES|TO THEIR TOPS.", 120, 14)

S.write(14, """; Blueprint level 14: the suspension bridge, at 1:100. Made by tools/levelgen/level14.py,
; but it's a plain level file: edit it by hand as you like. Key as in LEVEL1.TXT.
""", 'RIVER BRIDGE', '1:100', '12 M', reach=(W - 10, DECK - 1, 'THE SOUTH BANK'),
        item=(TOWERS[0] + 2, TOP - 1, 'SURVEY PEG'), clock=240)
