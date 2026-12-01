# Writes levels/LEVEL12.TXT: the coal mine, at 1:100. Underground: no sky, rock from edge to
# edge, galleries cut through it, a level at a time, joined by shafts with ledges to climb.
# The rock between the galleries spans from pillar to pillar on timber props ('I': frames
# you walk through, that fire and blasts take out): bring one down and the roof comes with
# it, on you or on them. Broken pipes leak firedamp, which chokes and which the flamer
# lights. Mine carts run on belts. You start at the bottom, and the way out is the cage at
# the top; the safety lamp is down in the flooded sump.
#
# Run from the repo root: python3 tools/levelgen/level12.py. It overwrites the file: once
# the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 50
S = Sheet(W, H)
S.fill(1, W - 2, 1, 46, 's')                    # the coal measures
S.fill(1, W - 2, 47, H - 2, '#')                # and the rock under them

# The galleries: (top row, first x, last x). Four rows of air, the floor under them.
GALLERIES = [(6, 60, 154), (13, 8, 118), (20, 30, 140), (27, 8, 128), (34, 20, 152),
             (41, 50, 110)]
NAMES = ['TOP ROAD', 'NO 2 SEAM', 'MAIN HAULAGE', 'NO 4 SEAM', 'PIT BOTTOM', 'SUMP']
# The shafts between them: (upper gallery, lower gallery, x): five wide, a ledge in each.
SHAFTS = [(3, 4, 24), (2, 3, 120), (1, 2, 36), (0, 1, 110), (4, 5, 70)]


def floor(g):
    return GALLERIES[g][0] + 4


for (top, x0, x1), name in zip(GALLERIES, NAMES):
    S.fill(x0, x1, top, top + 3, '.')
    S.label((x0 + x1) // 2, top + 1, name)
for up, low, s in SHAFTS:
    S.fill(s, s + 4, floor(up), floor(up) + 2, '.')   # through the rock between
    S.put(s, GALLERIES[low][0], 's')                    # a ledge, a jump up from below
    S.put(s + 1, GALLERIES[low][0], 's')

# Timber props, every 8 tiles, but clear of the shafts and the ends
for top, x0, x1 in GALLERIES:
    for x in range(x0 + 6, x1 - 3, 8):
        if any(s - 3 <= x <= s + 7 for _, _, s in SHAFTS):
            continue
        S.fill(x, x, top, top + 3, 'I')

# ---- The pit bottom: you start here, by the shaft you came down
S.put(148, 37, 'P')
S.put(144, 37, '2')
S.put(132, 37, 'g')
S.put(120, 37, '+')
S.put(106, 37, 'b')
S.put(90, 37, 'j')
S.put(56, 37, 'g')
S.put(40, 37, '3')
S.put(30, 37, 't')
S.back(150, 37, 'V')
S.back(140, 37, 'V')

# ---- No 4 seam: a belt with carts on it, coal faces
S.fill(40, 100, floor(3), floor(3), '<')
S.back(60, 30, 'V')
S.back(84, 30, 'V')
S.put(16, 30, '+')
S.put(30, 30, 'g')
S.put(52, 30, 'g')
S.put(76, 30, 'j')
S.put(110, 30, 'b')
S.put(124, 30, '6')

# ---- The main haulage: the long belt, the most firedamp
S.fill(50, 110, floor(2), floor(2), '>')
S.back(64, 23, 'V')
S.back(96, 23, 'V')
S.put(44, 23, 'g')
S.put(78, 23, 't')
S.put(132, 23, 'g')
S.put(136, 23, '5')
S.put(104, 23, '=')

# ---- No 2 seam, and the top road to the cage
S.put(14, 16, '4')
S.put(20, 16, 'b')
S.put(56, 16, 'g')
S.put(84, 16, 't')
S.put(100, 16, '+')
S.put(70, 9, 'g')
S.put(96, 9, 'g')
S.put(126, 9, 't')
S.put(140, 9, 'j')
# the cage: frames, its shaft up to the surface
S.fill(150, 150, 2, 9, 'F')
S.fill(154, 154, 2, 9, 'F')
S.fill(151, 153, 1, 5, '.')
S.label(152, 3, 'CAGE')

# ---- The sump: flooded, the lamp lost down there
for x in range(50, 111):
    S.back(x, 44, '~')
S.put(96, 44, 'g')
S.put(60, 44, '+')

# firedamp, leaking from broken pipes, and the pipes along the roads
S.line('LEAK 80 20 0')
S.line('LEAK 62 27 0')
S.line('LEAK 100 34 0')
S.line('LEAK 90 13 0')
for x, y in ((80, 23), (62, 30), (100, 37), (90, 16)):
    S.back(x, y, 'i')
for top, x0, x1 in GALLERIES:
    for x in range(x0 + 10, x1 - 3, 22):
        S.back(x, top, 'l')

S.datum(21, 38, 'PIT BOTTOM')
S.datum(61, 10, 'TOP ROAD')
# the old workings: worked out and sealed, an empty chamber in the rock: the notes are here
S.fill(3, 54, 2, 9, '.')
S.label(28, 9, 'OLD WORKINGS (SEALED)')
S.note(4, 3, "1. TIMBER PROPS|THEY HOLD UP THE ROOF:|FIRE OR A BLAST TAKES|"
       "ONE, AND IT COMES DOWN.")
S.note(22, 3, "2. FIREDAMP|BROKEN PIPES LEAK GAS.|IT CHOKES. THE FLAMER|LIGHTS IT.")
S.note(40, 3, "3. THE SUMP|AT THE BOTTOM. THE|SAFETY LAMP IS DOWN|THERE.")

S.write(12, """; Blueprint level 12: the coal mine, at 1:100. Made by tools/levelgen/level12.py, but it's
; a plain level file: edit it by hand as you like. Key as in LEVEL1.TXT, and:
;   I  a timber prop: a frame of wood (you walk through it; fire and blasts take it)
;   background: V a mine cart
""", 'COAL MINE', '1:100', '12 M', reach=(152, 9, 'THE CAGE'),
        item=(104, 44, 'SAFETY LAMP'), clock=300)
