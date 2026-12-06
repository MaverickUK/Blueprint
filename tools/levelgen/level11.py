# Writes levels/TRAIN/LEVEL4.TXT, the waterworks: a test sheet for water. A lesson each, left to
# right:
#   1. the start: what water does to you, and your air;
#   2. a pool, deep, with the grenades at the bottom of it: dive for them;
#   3. a wooden hut, the flamer to set it alight, and a tank of water over it;
#   4. the flush: grunts between a pit and a tank; its glass shot, the water carries them in;
#   5. the drain: a flooded room in the way, a wooden floor, a drain under it, and TNT;
#   6. the dam: brick, a reservoir behind it, a valley in front with enemies in it.
#
# '~' is a tile full of water. The weapons are fixed (@WEAPONS FIXED): each spot holds the
# weapon its digit names.
#
# Run from the repo root: python3 tools/levelgen/level11.py. It overwrites the file: once the
# level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from levels345 import Level  # noqa: E402

W, H = 160, 44
G = 36              # the top of the ground: you stand in row 35; the ground is 7 deep
L = Level(W, H)
notes = []          # (x, y, ax, ay, text)
labels = []         # (x, y, text)
machines = []       # @ lines


def note(x, y, text, ax=0, ay=0):
    notes.append((x, y, ax, ay, text))


L.fill(1, W - 2, G, H - 2, '#')

# ---- 1. The start
L.put(4, G - 1, 'P')
note(2, 16, '1. WATER|IT SLOWS YOU. HOLD JUMP TO SWIM UP|AND JUMP AT THE TOP TO GET OUT.|HEAD UNDER: MIND YOUR AIR.')

# ---- 2. The pool: six deep, the grenades at the bottom
L.fill(13, 24, G, G + 5, '~')
L.put(19, G + 5, '6')
note(13, 24, '2. DIVE FOR IT', 19, G + 4)

# ---- 3. The hut: wood, a tank of water over it, and the flamer to try it with
HX0, HX1, ROOF = 32, 40, G - 7
L.fill(HX0, HX0, ROOF + 1, G - 4, 'W')         # the left wall, a doorway under it
L.fill(HX1, HX1, ROOF + 1, G - 4, 'W')          # and the right, another
L.fill(HX0, HX1, ROOF, ROOF, 'W')
L.put(36, G - 1, '+')
L.put(28, G - 1, '5')
TB = ROOF - 3                                   # the tank's glass floor
L.fill(HX0 + 1, HX1 - 1, TB, TB, 'G')
L.fill(HX0 + 1, HX0 + 1, TB - 4, TB - 1, 'G')
L.fill(HX1 - 1, HX1 - 1, TB - 4, TB - 1, 'G')
L.fill(HX0 + 2, HX1 - 2, TB - 4, TB - 1, '~')
labels.append((36, ROOF + 3, 'THE HUT'))
note(26, 16, '3. FIRE|SET THE HUT ALIGHT (THE FLAMER).|THEN SHOOT THE TANK OVER IT.', 36, TB - 2)

# ---- 4. The flush: a pit, grunts beyond it, a tank of glass beyond them on a plinth
PX0, PX1 = 52, 55                               # the pit: four wide, five deep
L.fill(PX0, PX1, G, G + 4, '.')
L.put(58, G - 1, 'g')
L.put(61, G - 1, 'g')
T0, T1 = 65, 73                                 # the tank, on its plinth
L.fill(T0, T1, G - 3, G - 1, '#')
L.fill(T0, T1, G - 4, G - 4, 'G')
L.fill(T0, T0, G - 14, G - 5, 'G')
L.fill(T1, T1, G - 15, G - 1, '#')              # its back: bedrock, so it all comes this way
L.fill(T1, T1, G - 6, G - 4, 'D')               # and a door in it, the way on
L.fill(T0 + 1, T1 - 1, G - 14, G - 5, '~')
labels.append((69, G - 16, 'THE TANK'))
note(44, 16, '4. THE FLUSH|SHOOT THE GLASS OF THE TANK.|THE WATER CARRIES WHAT IS IN|ITS WAY. THE DOOR: TNT STICKS.', T0, G - 8)

# ---- 5. The drain: steps up to a flooded room open at the top, a wooden floor over a
# shaft, a drain at the bottom of the shaft, doors in its walls, and TNT
R0, R1, RTOP = 83, 95, G - 7
for k in range(1, 8):
    L.fill(R0 - 8 + k, R0 - 8 + k, G - k, G - 1, '#')
L.fill(R0, R0, RTOP, G - 1, 'R')
L.fill(R1, R1, RTOP, G - 1, 'R')
L.fill(R0, R0, G - 3, G - 1, 'D')
L.fill(R1, R1, G - 3, G - 1, 'D')
L.fill(R0 + 1, R1 - 1, RTOP, G - 1, '~')
L.fill(R0 + 1, R1 - 1, G, G, 'W')               # its floor
L.fill(R0 + 4, R1 - 4, G + 1, G + 3, '.')       # the shaft under it: three deep
machines.append('@DRAIN %d %d' % ((R0 + R1) // 2, G + 3))
L.put(63, G - 1, '8')                           # TNT, past the grunts
L.put(62, G - 1, '+')                           # and health
labels.append(((R0 + R1) // 2, RTOP - 2, 'THE CISTERN'))
note(74, 16, '5. THE DRAIN|DROP A CHARGE IN (TNT): IT|SINKS. THE FLOOR IS WOOD. THERE|IS A DRAIN UNDER IT. OR DIVE.', (R0 + R1) // 2, G - 1)

# ---- 6. The dam: a hill to throw from, a valley with enemies, a brick dam, and behind it
# a reservoir, to the far wall
L.fill(100, 108, G - 6, G - 1, '#')             # the hill
for k in range(1, 3):                           # and steps up it, two high each
    L.fill(97 + k, 97 + k, G - 2 * k, G - 1, '#')
L.put(113, G - 1, 'g')
L.put(117, G - 1, 'g')
L.put(120, G - 1, 'b')
D0 = 123
L.fill(D0, D0 + 1, G - 12, G - 1, 'B')
L.fill(D0 + 2, W - 6, G - 11, G - 1, '~')
L.fill(W - 5, W - 2, G - 12, G - 1, '#')        # the far wall, and the reservoir's end
for k in range(1, 12):                          # steps up it, under the water
    L.fill(W - 5 - 12 + k, W - 5 - 12 + k, G - k, G - 1, '#')
labels.append((D0, G - 14, 'THE DAM'))
note(100, 16, '6. THE DAM|BRICK. BLOW ITS FOOT FROM THE HILL|AND STAY UP THERE: BEHIND IT IS A|RESERVOIR.', D0, G - 2)

head = """; Blueprint level 11: the waterworks, a test sheet for water. Made by
; tools/levelgen/level11.py, but it's a plain level file: edit it by hand as you like.
; The keys for the tiles are in TRAIN/LEVEL1.TXT; new here:
;   ~  a tile full of water
@TITLE WATERWORKS
@NUMBER BP-011
@SHEET 1 OF 1
@SCALE 1:100
@RULER 12 M
@REV A
@DATE 03.12.26
@WEAPONS FIXED
@REACH %d %d THE FAR WALL
@ITEM %d %d THE VALVE KEY
@CLOCK 300
""" % (W - 4, G - 13, R0 + 2, G - 1)
for m in machines:
    head += m + '\n'
for x, y, t in labels:
    head += '@LABEL %d %d %s\n' % (x, y, t)
for x, y, ax, ay, t in notes:
    head += '@NOTE %d %d %d %d %s\n' % (x, y, ax, ay, t)
L.write('levels/TRAIN/LEVEL4.TXT', head)
