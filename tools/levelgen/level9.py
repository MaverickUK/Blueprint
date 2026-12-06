# Writes levels/TRAIN/LEVEL2.TXT, the optics lab: a test sheet for the laser and mirrors, to play
# with and tune them. The first half teaches, a lesson each; the second puts them together.
#
# Left to right:
#   1. the start, with the laser;
#   2. a row of samples of each material to cut, softest first;
#   3. the mirror course, where two mirrors take the beam over a bedrock wall
#   4. and down into a gas store, with grunts;
#   5. the glass hall: a trooper behind thick glass (the beam goes through it), a brute, and a
#      wall of flat mirror that sends the beam back, with a door under it;
#   6. the bank shot: grunts and a brute behind a bedrock wall four high, too high to jump,
#      with a ceiling of flat mirror over it to bounce the beam off and down behind it;
#   7. the vault: concrete walls (two seconds a tile: more than one charge to cut a way in), a
#      steel roof (a second a tile, if you can get up there: there's fuel), and a window of
#      thick glass to shoot the guard through. The prism inside is the Retrieve mission's item;
#   8. the watchtower: wood, a brute and a grunt on top. Cut its legs, and it comes down.
#
# Free play has the laser and everything else, for ever; the missions start with the pistol,
# and the laser is in the '7' spots.
#
# Run from the repo root: python3 tools/levelgen/level9.py. It overwrites the file: once the
# level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from levels345 import Level  # noqa: E402

W, H = 160, 40
G = 36              # the top of the ground: you stand in row 35
T = G - 28          # the first half was drawn for G = 28: its heights, moved down by this
L = Level(W, H)
notes = []          # (x, y, ax, ay, text)
labels = []         # (x, y, text)


def note(x, y, text, ax=0, ay=0):
    notes.append((x, y, ax, ay, text))


# ---- The ground: bedrock, so a beam aimed down only glows
L.fill(1, W - 2, G, H - 2, '#')

# ---- 1. The start, and the laser
L.put(4, G - 1, 'P')
L.put(9, G - 1, '7')
note(2, 12 + T, '1. THE LASER (7)|HOLD FIRE FOR A BEAM: ITS CHARGE|RUNS DOWN WHILE IT IS ON.|IT CUTS ANYTHING BUT BEDROCK.', 9, G - 1)

# ---- 2. The samples: two high, so you can hop over them, softest first
SAMPLES = [('W', 'WOOD'), ('B', 'BRICK'), ('A', 'ALUMINIUM'), ('s', 'STONE'), ('S', 'STEEL'),
           ('R', 'CONCRETE'), ('#', 'BEDROCK')]
x = 17
for ch, name in SAMPLES:
    L.fill(x, x, G - 2, G - 1, ch)
    labels.append((x, G - 4 if len(labels) % 2 == 0 else G - 6, name))
    x += 4
note(20, 9 + T, '2. CUTTING|THE LONGER THE BEAM IS ON A TILE|THE DEEPER IT CUTS: WOOD AT ONCE.|STEEL IN A SECOND. CONCRETE IN TWO.')

# ---- 3, 4. The mirror course: stand under the first mirror and aim straight up. The beam
# turns right, over the wall, and down into the gas store.
WALL0, WALL1 = 56, 69
L.fill(WALL0, WALL0, 13 + T, G - 1, '#')
L.fill(WALL1, WALL1, 13 + T, G - 1, '#')
L.fill(WALL0, WALL0, G - 3, G - 1, 'D')        # doors, the slow way in
L.fill(WALL1, WALL1, G - 3, G - 1, 'D')
L.put(50, 10 + T, '/')                          # up to right
L.put(62, 10 + T, '\\')                         # right to down
for cx, cy in ((61, G - 1), (62, G - 1), (63, G - 1), (62, G - 2)):
    L.put(cx, cy, 'C')
L.put(59, G - 1, 'g')
L.put(66, G - 1, 'g')
L.put(47, G - 1, '7')
labels.append((62, 17 + T, 'GAS STORE'))
note(37, 14 + T, '3. MIRRORS|THEY TURN THE BEAM. THE BEAM|NEVER HURTS THEM: A SHOT DOES.|STAND UNDER THIS ONE. AIM UP.', 50, 10 + T)
note(71, 8 + T, '4. GAS|THE BEAM LIGHTS ANY GAS|IT GOES THROUGH.', 63, 13 + T)

# ---- 5. The glass hall: a trooper behind thick glass, a brute, and a wall of flat mirror,
# with a door under it to go on
MW = 97                                         # the mirror wall: two thick
L.fill(80, 80, G - 7, G - 1, 'H')
L.put(86, G - 1, 't')
L.put(92, G - 1, 'b')
L.fill(MW, MW + 1, 12 + T, G - 4, 'M')
L.fill(MW, MW + 1, G - 3, G - 1, 'D')
L.fill(MW, MW + 1, 4 + T, 11 + T, '#')          # above it, to the ceiling's height
L.put(74, G - 1, '7')
L.put(76, G - 1, '+')
labels.append((80, G - 9, 'THICK GLASS'))
note(73, 12 + T, '5. GLASS AND THE FLAT MIRROR|GLASS LETS THE BEAM THROUGH.|THE FLAT MIRROR SENDS IT BACK.', MW, 16 + T)

# ---- 6. The bank shot: a bedrock wall four high, and over it, a ceiling of flat mirror.
# From about eight tiles back, a beam at 45 degrees comes off the ceiling just short of the
# wall, clears its top, and comes down on what's behind it: grunts and a brute.
CEIL = G - 9
BW = 110                                        # the wall
L.fill(100, 121, CEIL, CEIL, 'M')
L.fill(BW, BW, G - 4, G - 1, '#')
L.put(114, G - 1, 'g')
L.put(117, G - 1, 'b')
L.put(120, G - 1, 'g')
L.put(102, G - 1, '7')
L.put(104, G - 1, 'j')
labels.append((BW, CEIL - 2, 'BANK SHOT'))
note(99, CEIL - 8, '6. THE BANK SHOT|THE CEILING IS A MIRROR: AIM UP AT IT|AND THE BEAM COMES DOWN BEHIND THE|WALL. OR GO OVER IT: THERE IS FUEL.', BW - 3, CEIL)

# ---- 7. The vault: concrete walls and a steel roof; a thick glass window in its left
# wall; canisters in the corners; the prism, and a trooper to guard it
V0, V1, VTOP = 125, 139, G - 7
L.fill(V0, V0, VTOP, G - 1, 'R')
L.fill(V1, V1, VTOP, G - 1, 'R')
L.fill(V0, V1, VTOP, VTOP, 'S')                 # the roof: steel spans 12, wall to wall
L.fill(V0, V0, G - 3, G - 2, 'H')               # the window, at shoulder height
L.put(V0 + 1, G - 1, 'C')
L.put(V1 - 1, G - 1, 'C')
L.put(129, G - 1, 't')
L.put(123, G - 1, '7')
L.put(122, G - 1, '+')
L.put(121, G - 1, 'j')
labels.append((132, VTOP - 2, 'THE VAULT'))
note(122, VTOP - 13, '7. THE VAULT|CONCRETE WALLS: TWO SECONDS A TILE.|THE ROOF IS STEEL: ONE. THE WINDOW|LETS THE BEAM IN. MIND THE GAS.', V0, VTOP)

# ---- 8. The watchtower: wooden legs, a platform, a brute and a grunt on it. Wood spans
# three, so with one leg cut half the platform goes; with both, all of it.
TOP = G - 9
L.fill(146, 146, TOP + 1, G - 1, 'W')
L.fill(152, 152, TOP + 1, G - 1, 'W')
L.fill(145, 153, TOP, TOP, 'W')
L.fill(145, 145, TOP - 1, TOP - 1, 'W')         # rails
L.fill(153, 153, TOP - 1, TOP - 1, 'W')
L.put(148, TOP - 1, 'b')
L.put(151, TOP - 1, 'g')
L.put(142, G - 1, '7')
labels.append((149, TOP - 4, 'WATCHTOWER'))
note(140, TOP - 9, '8. THE WATCHTOWER|WOOD SPANS THREE TILES.|CUT ITS LEGS.', 146, G - 3)

head = """; Blueprint level 9: the optics lab, a test sheet for the laser and mirrors. Made by
; tools/levelgen/level9.py, but it's a plain level file: edit it by hand as you like.
; The keys for the tiles are in TRAIN/LEVEL1.TXT; new here:
;   /  a mirror, corner to corner: the laser turns off it as off a mirror at 45 degrees
;   \\  the other way
;   M  a flat mirror: the laser comes back off whichever face it meets
;      (the laser never hurts a mirror; a bullet or a blast breaks it)
;   7  the laser: always this weapon, never one chosen at random
@TITLE OPTICS LAB
@NUMBER BP-009
@SHEET 1 OF 1
@SCALE 1:100
@RULER 12 M
@REV B
@DATE 03.12.26
@REACH 157 %d THE FAR WALL
@ITEM 131 %d THE PRISM
@CLOCK 300
""" % (G - 1, G - 1)
for x, y, t in labels:
    head += '@LABEL %d %d %s\n' % (x, y, t)
for x, y, ax, ay, t in notes:
    head += '@NOTE %d %d %d %d %s\n' % (x, y, ax, ay, t)
L.write('levels/TRAIN/LEVEL2.TXT', head)
