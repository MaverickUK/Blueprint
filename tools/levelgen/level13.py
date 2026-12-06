# Writes levels/TRAIN/LEVEL6.TXT, the control room: a test sheet for levers, buttons, pressure
# plates, gates, hatches and valves (control.h). A lesson each, left to right:
#   1. a lever and the gate it's wired to;
#   2. a button: three seconds to get through its gate;
#   3. a pressure plate, and the hatch it opens under a grunt, over acid;
#   4. the lift: a pit too deep to climb out of, and a button that opens the valve on a tap
#      over it for eight seconds;
#   5. gas and fire: a room of guards, a lever for its gas, a lever for its furnace;
#   6. out of reach: a lever behind glass, and a mirror to turn the laser onto it;
#   7. the vat: acid over a yard of guards, its floor a hatch, and the lever that opens it.
#
# Levers and buttons sit above head height: they're solid, and nothing breaks them.
#
# Run from the repo root: python3 tools/levelgen/level13.py. It overwrites the file: once the
# level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from levels345 import Level  # noqa: E402

W, H = 160, 44
G = 36              # the top of the ground: you stand in row 35; the ground is 7 deep
HIGH = G - 5        # above head height, for levers and buttons
L = Level(W, H)
notes = []          # (x, y, ax, ay, text)
labels = []         # (x, y, text)
lines = []          # @ lines: controls and machines


def note(x, y, text, ax=0, ay=0):
    notes.append((x, y, ax, ay, text))


def wall_with_gate(x, channel):
    """A bedrock wall up to row 20, and a gate four high at its foot on channel."""
    L.fill(x, x, 20, G - 5, '#')
    lines.append('@GATE %d %d 4 %s' % (x, G - 4, channel))


L.fill(1, W - 2, G, H - 2, '#')

# ---- 1. A lever and a gate
L.put(4, G - 1, 'P')
lines.append('@LEVER 10 %d A' % HIGH)
wall_with_gate(16, 'A')
note(2, 22, '1. A LEVER|SHOOT IT: ITS GATE|OPENS. SHOOT IT|AGAIN: IT SHUTS.', 10, HIGH)

# ---- 2. A button: three seconds
lines.append('@BUTTON 21 %d 3 B' % HIGH)
wall_with_gate(30, 'B')
note(19, 22, '2. A BUTTON|SHOOT IT AND RUN:|THE GATE SHUTS|IN THREE SECONDS.', 21, HIGH)

# ---- 3. A plate and a hatch over acid, a grunt on the hatch
L.fill(42, 47, G + 1, G + 3, '%')               # the acid, under the hatch
L.fill(42, 47, G, G, '.')                       # (the hatch's tiles: control.c puts them)
lines.append('@HATCH 42 %d 6 C' % G)
lines.append('@PLATE 37 %d 2 C' % G)
L.put(45, G - 1, 'g')
labels.append((44, G + 5, 'ACID'))
note(33, 16, '3. A PRESSURE PLATE|ANYTHING ON IT OPENS THE HATCH.|STEP ON IT. STEP OFF TO CROSS.', 37, G - 1)

# ---- 4. The lift: a pit six deep; a button opening a tap's valve for eight seconds
L.fill(56, 64, G, G + 5, '.')
lines.append('@TAP 60 %d D' % (G - 6))
lines.append('@BUTTON 56 %d 3 D' % (G + 1))
note(52, 22, '4. THE LIFT|THE BUTTON OPENS THE VALVE ON THE|TAP FOR THREE SECONDS. SWIM UP.', 56, G + 1)

# ---- 5. Gas and fire: a brick room of guards, doors, a leak and a furnace, each valved
R0, R1, RTOP = 80, 96, G - 9
L.fill(R0, R0, RTOP, G - 5, 'B')
L.fill(R1, R1, RTOP, G - 5, 'B')
L.fill(R0, R1, RTOP, RTOP, 'B')
lines.append('@GATE %d %d 4 I' % (R0, G - 4))      # its doors: gates, on a third lever
lines.append('@GATE %d %d 4 I' % (R1, G - 4))
lines.append('@LEVER 78 %d I DOORS' % HIGH)
lines.append('@LEAK 83 %d F' % (G - 6))
lines.append('@FURNACE 92 %d G' % (G - 2))
lines.append('@LEVER 72 %d F GAS' % HIGH)
lines.append('@LEVER 75 %d G FIRE' % HIGH)
L.put(86, G - 1, 'g')
L.put(89, G - 1, 'g')
labels.append((88, RTOP - 2, 'THE BOILER ROOM'))
note(66, 16, '5. GAS AND FIRE|ONE LEVER OPENS THE GAS. ONE LIGHTS|THE FURNACE. ONE OPENS THE DOORS.', 72, HIGH)

# ---- 6. Out of reach: a lever in a box of bedrock, a window of thick glass on its left; a
# mirror to turn the laser up into it; the gate it opens
LX, LY = 112, G - 14
L.fill(LX - 1, LX + 1, LY - 1, LY - 1, '#')
L.fill(LX - 1, LX + 1, LY + 1, LY + 1, '#')
L.put(LX + 1, LY, '#')
L.put(LX - 1, LY, 'H')
lines.append('@LEVER %d %d J' % (LX, LY))
L.put(104, LY, '/')
L.put(100, G - 1, '7')
L.put(98, G - 1, '+')
wall_with_gate(118, 'J')
note(98, 12, '6. OUT OF REACH|THE LASER (7) TURNS OFF THE MIRROR:|STAND UNDER IT AND AIM UP. A SHORT|BURST: HELD, IT FLIPS THE LEVER BACK.', 104, LY)

# ---- 7. The vat: acid over a yard of guards, its floor a hatch; a curb, and drains
V0, V1, VTOP = 134, 144, G - 14
L.fill(V0, V0, VTOP, G - 11, 'G')
L.fill(V1, V1, VTOP, G - 11, 'G')
L.fill(V0 + 1, V1 - 1, VTOP, G - 11, '%')
lines.append('@HATCH %d %d %d L' % (V0, G - 10, V1 - V0 + 1))
lines.append('@LEVER 124 %d L VAT' % (G - 9))   # higher: you jump the curb here
L.fill(128, 128, G - 2, G - 1, '#')              # a curb, two high
L.fill(V0, V1, G, G, '.')                       # a sump in the yard, and drains
lines += ['@DRAIN %d %d M' % (x, G) for x in (V0 + 2, V0 + 5, V0 + 8)]   # on their own lever
lines.append('@LEVER 121 %d M DRAINS' % (G - 9))
L.put(136, G - 1, 'g')
L.put(139, G - 1, 'b')
L.put(142, G - 1, 'g')
L.fill(W - 4, W - 2, G - 8, G - 1, '#')         # the far wall
labels.append((139, VTOP - 2, 'THE VAT'))
note(120, 14, '7. THE VAT|ITS FLOOR IS A HATCH: ONE LEVER|OPENS IT. THE OTHER OPENS THE DRAINS.', 139, G - 10)

head = """; Blueprint level 13: the control room, a test sheet for levers, buttons, plates, gates,
; hatches and valves. Made by tools/levelgen/level13.py, but it's a plain level file: edit
; it by hand as you like. The keys for the tiles are in TRAIN/LEVEL1.TXT; the controls are @ lines
; (control.h): @LEVER x y A, @BUTTON x y seconds A, @PLATE x y width A, @GATE x y height A,
; @HATCH x y width A; and a machine with a letter at the end follows that channel.
@TITLE CONTROL ROOM
@NUMBER BP-013
@SHEET 1 OF 1
@SCALE 1:100
@RULER 12 M
@REV A
@DATE 03.12.26
@WEAPONS FIXED
@REACH %d %d THE FAR WALL
@CLOCK 300
""" % (W - 6, G - 1)
for l in lines:
    head += l + '\n'
for x, y, t in labels:
    head += '@LABEL %d %d %s\n' % (x, y, t)
for x, y, ax, ay, t in notes:
    head += '@NOTE %d %d %d %d %s\n' % (x, y, ax, ay, t)
L.write('levels/TRAIN/LEVEL6.TXT', head)
