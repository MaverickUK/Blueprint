# Writes levels/PACK1/LEVEL7.TXT, the fortress: a concrete stronghold, almost none of it breakable,
# held by troopers (machine gun, shield, grenades) and grunts. Left to right: the approach,
# with low concrete blocks for cover; a dry moat; the curtain wall, its gate the only way
# through at ground level, its wall walk crenellated; the courtyard, with a wooden barracks,
# a fuel store and a firing step; and the keep, two storeys and a roof, with an armoury
# behind a steel shutter. What breaks: the gates (yellow doors), the barracks (wood), the
# canisters, the keep's brick cover and windows, the shutter (blasts only) and the hatch to
# the roof. Cover is a wall a tile high: duck behind it, stand to shoot over it.
#
# Run from the repo root: python3 tools/levelgen/level8.py. It overwrites the file: once the
# level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from levels345 import Level  # noqa: E402

W, H = 160, 44
G = 36              # the top of the ground: you stand in row 35
L = Level(W, H)
notes = []          # (x, y, ax, ay, text)
labels = []         # (x, y, text)


def note(x, y, text, ax=0, ay=0):
    notes.append((x, y, ax, ay, text))


def block(x0, x1, y0, y1, ch='R'):
    L.fill(x0, x1, y0, y1, ch)


# ---- The ground: earth (stone) on the approach, concrete from the moat on, rock below
L.fill(1, 34, G, G + 3, 's')
L.fill(35, W - 2, G, G + 3, 'R')
L.fill(1, W - 2, G + 4, H - 2, '#')

# ---- The approach: the start behind a bunker wall, then low blocks, a grunt and a trooper
L.put(3, G - 1, 'P')
block(7, 7, G - 2, G - 1)                       # the bunker wall: two high, out of sight
L.put(10, G - 1, '2')                           # a weapon, behind it
block(14, 15, G - 1, G - 1)                     # cover a tile high
L.put(17, G - 1, 'g')                           # a grunt behind it
L.put(20, G - 1, '+')
block(23, 25, G - 1, G - 1)
L.put(27, G - 1, 't')                           # a trooper, using the block
labels.append((22, G - 8, 'THE APPROACH'))
note(2, G - 14, "1. TROOPERS|MACHINE GUN + SHIELD +|GRENADES. THE SHIELD IS UP|"
     "BETWEEN BURSTS: SHOOT WHEN|"
     "IT DROPS - OR LOB OVER IT.", 27, G - 2)

# ---- The moat: dry, four deep, with a step up out of it on the far side
L.fill(35, 41, G, G + 3, '.')
block(41, 41, G + 2, G + 3)
L.put(37, G + 3, 'j')
L.put(39, G + 3, '+')
labels.append((38, G + 1, 'MOAT'))

# ---- The curtain wall: six high, six thick; the gate through it, the wall walk on top
WALK = G - 6                                    # the wall walk's surface: stand in WALK - 1
block(42, 47, WALK, G - 1)
# The gate passage, four high, and the gate three: it doesn't touch the wall above, so the
# wall isn't standing on it (when it loads, the wall is joined to nothing, and stays up as
# built, whatever's shot away under it). Through a wall at ground level, in a side view,
# nothing else could hold it up.
L.fill(42, 47, G - 4, G - 1, '.')
L.fill(44, 44, G - 3, G - 1, 'D')
block(42, 42, WALK - 1, WALK - 1)               # a merlon on the outer edge
L.put(44, WALK - 1, 't')                        # a trooper behind it
# No steps up to it from inside: they'd have to stand where the gate comes out. The one on
# it can be fought from the courtyard (they can see you there, and you them), or flown up
# to with the jetpack, with the fuel in the moat.
labels.append((45, WALK - 8, 'CURTAIN WALL'))
note(26, G - 14, "2. CONCRETE|NOTHING BREAKS IT. THE|GATES (YELLOW) DO.", 44, G - 3)

# ---- The courtyard
block(58, 59, G - 1, G - 1)                     # cover
L.put(50, G - 1, '+')                           # health, inside the gate
L.put(63, G - 1, 't')                           # a trooper in the open: behind its shield
L.put(60, G - 1, '3')
# the barracks: wood, a doorway each side, a window over the right one
block(66, 74, G - 7, G - 7, 'W')                # roof
block(66, 66, G - 6, G - 4, 'W')                # walls, over the doorways
block(74, 74, G - 6, G - 4, 'W')
block(74, 74, G - 5, G - 5, 'G')                # a window
L.put(71, G - 1, 'g')
L.put(72, G - 1, '6')
labels.append((70, G - 10, 'BARRACKS'))
# the fuel store: canisters a tile high are someone's cover
L.put(77, G - 1, '=')
block(80, 81, G - 1, G - 1, 'C')
L.put(83, G - 1, 't')
labels.append((81, G - 5, 'FUEL STORE'))
L.put(86, G - 1, '+')
# the firing step: four up, a step to it, a merlon on its edge
block(88, 88, G - 2, G - 1)
block(89, 96, G - 4, G - 1)
block(89, 89, G - 5, G - 5)
L.put(91, G - 5, 't')
L.put(98, G - 1, '4')
L.put(97, G - 1, '+')                           # before the keep
labels.append((80, G - 16, 'COURTYARD'))

# ---- The keep: walls 4 thick, two storeys and a roof
K0, K1 = 100, W - 3                             # its outer wall, and its far end: a tile short
# of the level's edge, so that as built the keep touches nothing joined to the ground (its door
# doesn't touch the wall over it): it stays up whatever's shot out of it, the hatch included
ROOF = G - 14                                   # the roof slab: stand on the roof in ROOF - 1
# the first floor's slab: stand in FIRST - 1; the ground floor is seven high, room to jump
# onto the landing
FIRST = G - 8
block(K0, K0 + 3, ROOF, G - 1)
L.fill(K0, K0 + 3, G - 4, G - 1, '.')           # its door passage: the door doesn't hold up
L.fill(K0 + 1, K0 + 1, G - 3, G - 1, 'D')       # the wall either (it hangs from the roof)
block(K0, K1, ROOF, ROOF)                       # the roof
block(K0 + 4, K1, FIRST, FIRST)                 # the first floor
# The way up: an opening in the first floor, and under it a landing, a slab a tile thick
# three up from the ground floor, so you walk on under it. Up onto the landing, and up again
# through the opening. (Steps would cut the ground floor in two, or stand under the first
# floor, too low to jump from.) It touches nothing as built, so it stays up.
L.fill(147, 150, FIRST, FIRST, '.')             # the opening
block(147, 150, G - 4, G - 4)                   # the landing, under it
block(147, 147, G - 5, G - 5)                   # a step on its left end: three up, then three
#                                                 more, out onto the floor on the left
block(K0, K0, ROOF - 1, ROOF - 1)               # merlons on the roof
block(K0 + 2, K0 + 2, ROOF - 1, ROOF - 1)
L.fill(K0, K0 + 3, FIRST - 3, FIRST - 2, 'H')   # windows, thick glass
labels.append((126, ROOF - 4, 'THE KEEP'))
# the ground floor: brick cover, which breaks, a trooper in the open, a grunt behind it
L.put(112, G - 1, 't')
block(123, 123, G - 1, G - 1, 'B')
L.put(125, G - 1, 'g')
L.put(118, G - 1, '+')
block(136, 136, G - 1, G - 1, 'B')
L.put(138, G - 1, 't')
# the first floor, from the opening back to the left: troopers and a grunt behind brick, the
# plans, and at the far end the armoury, behind a steel shutter only a blast opens
L.put(154, FIRST - 1, 'j')
block(142, 142, FIRST - 1, FIRST - 1, 'B')      # you come from the right up here
L.put(140, FIRST - 1, 't')
L.put(128, FIRST - 1, 'g')
block(122, 122, FIRST - 1, FIRST - 1, 'B')
L.put(120, FIRST - 1, 't')
block(111, 111, ROOF + 1, FIRST - 1)            # the armoury's wall ...
L.fill(111, 111, FIRST - 3, FIRST - 1, 'S')     # ... and its shutter
L.put(106, FIRST - 1, '5')
L.put(108, FIRST - 1, '+')
labels.append((107, ROOF + 3, 'ARMOURY'))
# a wooden hatch to the roof, out of reach without the jetpack
L.fill(132, 133, ROOF, ROOF, 'W')
L.put(118, ROOF - 1, 't')
L.put(146, ROOF - 1, '+')
note(83, G - 14, "3. THE KEEP|A STEEL SHUTTER KEEPS THE|ARMOURY: ONLY A BLAST|"
     "OPENS IT. THE PLANS ARE|"
     "UPSTAIRS. THE ROOF IS UP|THROUGH THE HATCH.", K0 + 1, G - 2)

# ---- The background: clouds and birds over it, furniture in the keep, beds in the barracks
for x, y in ((12, 4), (40, 7), (70, 3), (95, 6), (135, 9)):
    L.back(x, y, 'O')
for x, y in ((30, 12), (58, 10), (84, 14)):
    L.back(x, y, 'v')
L.back(68, G - 1, 'b')
L.back(124, FIRST - 1, 'd')
L.back(134, FIRST - 1, 't')
L.back(156, FIRST - 1, 'c')
L.back(118, G - 1, 't')

head = """; Blueprint level 8: the fortress. Made by tools/levelgen/level8.py, but it's a plain
; level file: edit it by hand as you like. Key as in TRAIN/LEVEL1.TXT, and:
;   R  concrete (nothing breaks it)    t  trooper (machine gun, shield, grenades)
; Almost none of it breaks: the gates, the barracks, the canisters, the brick, the windows,
; the armoury's steel shutter (blasts only) and the hatch to the roof do.
@TITLE FORTRESS
@NUMBER BP-008
@SHEET 1 OF 1
@SCALE 1:100
@RULER 12 M
@REV A
@DATE 30.11.26
@REACH 125 %d THE KEEP ROOF
@ITEM 131 %d FORTRESS PLANS
@CLOCK 360
""" % (ROOF - 1, FIRST - 1)
for x, y, t in labels:
    head += '@LABEL %d %d %s\n' % (x, y, t)
for x, y, ax, ay, t in notes:
    head += '@NOTE %d %d %d %d %s\n' % (x, y, ax, ay, t)
L.write('levels/PACK1/LEVEL7.TXT', head)
with open('levels/PACK1/LEVEL7.TXT', 'rb') as f:            # the other levels' line ends: LF
    data = f.read().replace(b'\r\n', b'\n')
with open('levels/PACK1/LEVEL7.TXT', 'wb') as f:
    f.write(data)
print('levels/PACK1/LEVEL7.TXT')
