# Writes levels/TRAIN/LEVEL1.TXT, the test range: a guided course through what the game does, a
# lesson at a time, each with a numbered note on the drawing. Along the surface to the right,
# down a shaft, then back left along a tunnel underneath, to the live firing range at its far
# end, and up a shaft to where you started. Each obstacle needs what its note has just shown
# you, and the weapons are where the notes say (@WEAPONS FIXED). Run from the repo root:
# python3 tools/levelgen/level1.py. It overwrites the file: once the level has been edited by
# hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from levels345 import Level  # noqa: E402

W, H = 160, 52
GROUND = 26         # the top of the surface; you stand in row 25
ROCK = 30           # bedrock from here down to the tunnel's roof
TUNNEL = 35         # the tunnel's top row: air from here ...
FLOOR = 47          # ... to here, its floor; you stand in row 46
L = Level(W, H)
notes = []          # (x, y, ax, ay, text): see @NOTE in docs/levels.md
labels = []


def note(x, y, text, ax=0, ay=0):
    notes.append((x, y, ax, ay, text))


# ---- The ground, the rock under it, the tunnel and its floor
L.fill(1, W - 2, GROUND, ROCK - 1, 's')
L.fill(1, W - 2, ROCK, TUNNEL - 1, '#')
L.fill(1, W - 2, FLOOR, FLOOR + 2, 's')
L.fill(1, W - 2, FLOOR + 3, H - 1, '#')

# ---- 1-2. The start: the controls, the aim line
L.put(7, GROUND - 1, 'P')
# Notes sit in two bands over the surface, rows 13 and 17 (up to 4 and 3 lines), clear of
# the walls, which are 6 tiles high: too high to jump.
UP, LOW = 13, 17
TALL = GROUND - 6

# ---- 1-2. The start: the controls, the aim line
L.put(7, GROUND - 1, 'P')
note(3, UP, "1. CONTROLS|A D: WALK   W: JUMP   S: DUCK|MOUSE: AIM   LEFT BUTTON: FIRE|"
     "R: START AGAIN")
note(5, LOW, "2. THE AIM LINE|IT ENDS ON WHAT YOU WOULD HIT:|SAYING WHAT IT IS AND ITS HP.")

# ---- 3. A low wall to jump
L.fill(24, 25, GROUND - 3, GROUND - 1, 's')
note(19, UP, "3. JUMP|HOLD W: JUMP HIGHER.|TAP IT: A HOP.", 24, GROUND - 4)

# ---- 4. A block to duck under: it hangs, two tiles clear of the ground (floating as built,
# so it stays up)
L.fill(31, 36, GROUND - 12, GROUND - 3, 's')
note(40, LOW, "4. DUCK|HOLD S TO CRAWL UNDER|ANYTHING TWO TILES UP.", 36, GROUND - 2)

# ---- 5. Glass: three panes, thin, double and thick
for x, ch, name in ((52, '|', 'THIN'), (56, 'G', 'DOUBLE'), (60, 'H', 'THICK')):
    L.fill(x, x, TALL, GROUND - 1, ch)
    labels.append((x, TALL - 1, name))
note(46, UP, "5. GLASS|A HIT BREAKS THE WHOLE PANE.|THIN OR DOUBLE: ONE SHOT.|THICK: A FEW.")

# ---- 6. Wood
L.fill(68, 69, TALL, GROUND - 1, 'W')
note(63, LOW, "6. WOOD|TWO SHOTS A TILE. SHOOT IT|LOW AND THE REST FALLS.", 68, TALL - 1)

# ---- 7. The shotgun, and a brick wall
L.put(73, GROUND - 1, '2')
L.fill(80, 80, TALL, GROUND - 1, 'B')
note(67, UP, "7. BRICK + THE SHOTGUN (2)|EIGHT PELLETS A SHOT.|FIRED DOWN: IT LIFTS YOU.",
     73, GROUND - 2)

# ---- 8. The machine gun, and a door
L.put(84, GROUND - 1, '3')
L.fill(90, 91, TALL, GROUND - 4, 's')                 # the wall over the doorway, carried by
L.fill(90, 91, GROUND - 3, GROUND - 1, 'D')          # frames either side of it
L.fill(89, 89, TALL, GROUND - 1, 'F')
L.fill(92, 92, TALL, GROUND - 1, 'F')
note(79, LOW, "8. DOOR + MACHINE GUN (3)|SHOOT A DOOR TILL IT BURSTS:|ALL OF IT TAKES THE HITS.",
     90, GROUND - 4)

# ---- 9. Load paths: a wooden bridge over a pit, longer than wood can span
L.fill(98, 106, GROUND, GROUND + 2, '.')
L.fill(98, 106, GROUND, GROUND, 'W')
note(95, UP, "9. LOAD PATHS|NOTHING STANDS UNSUPPORTED.|WOOD SPANS 3 TILES: STONE 6.|"
     "THIS BRIDGE IS LONGER: HOLE IT.", 102, GROUND - 1)

# ---- 10. The flamer, and a wooden wall
L.put(110, GROUND - 1, '5')
L.fill(116, 117, TALL, GROUND - 1, 'W')
note(106, LOW, "10. THE FLAMER (5)|IT SETS WOOD ALIGHT:|FIRE SPREADS. STAND BACK.", 110,
     GROUND - 2)

# ---- 11. Gas: two canisters in a pen
L.put(122, GROUND - 1, 's')
L.fill(124, 125, GROUND - 2, GROUND - 1, 'C')
L.put(127, GROUND - 1, 's')
L.put(129, GROUND - 1, '+')
note(116, UP, "11. GAS|SHOOT A CANISTER: OUT COMES|GAS. IT CHOKES. LIT IT BLOWS|"
     "UP: LIGHT IT FROM AFAR.", 124, GROUND - 3)

# ---- 12. The jetpack: fuel, and a tower too high to jump, the rockets on top
L.put(132, GROUND - 1, 'j')
L.put(137, GROUND - 1, 'j')
L.fill(143, 146, GROUND - 14, GROUND - 1, 's')
L.put(144, GROUND - 15, '4')
L.put(145, GROUND - 15, '=')
note(128, LOW, "12. THE JETPACK|JUMP AGAIN IN THE AIR: HOLD.|IT BURNS FUEL: PICK UP CANS.",
     133, GROUND - 2)

# ---- 13. Down the shaft, under the rock, to the tunnel
SHAFT = 152
L.fill(SHAFT, SHAFT + 2, GROUND, TUNNEL - 1, '.')
note(148, UP, "13. DOWN|THE RANGE GOES ON|UNDERGROUND.", SHAFT + 1, GROUND - 1)

# ---- 14. Steel: a bulkhead across the tunnel, the only way on. Blast a hole as high as you
# need; what's above it hangs from the rock (steel spans 12 tiles)
L.put(146, FLOOR - 1, '4')
L.put(150, FLOOR - 1, '4')
L.fill(139, 139, TUNNEL, FLOOR - 1, 'S')
L.fill(134, 146, FLOOR, FLOOR + 2, '#')             # where the rockets land: no crater to fall in
note(141, TUNNEL + 1, "14. STEEL + ROCKETS (4)|BULLETS DO NOTHING TO IT.|ONLY A BLAST DENTS IT:|"
     "IT TAKES SEVERAL.", 140, FLOOR - 2)

# ---- 15. Grenades: a low wall, and wooden crates behind it to lob one onto
L.put(133, FLOOR - 1, '6')
L.fill(129, 129, FLOOR - 2, FLOOR - 1, 's')
L.fill(124, 125, FLOOR - 2, FLOOR - 1, 'W')
note(126, TUNNEL + 1, "15. GRENADES (6)|THEY BOUNCE: THE ARC|SHOWS WHERE. LOB ONE|OVER THE WALL.",
     125, FLOOR - 3)

# ---- 16. Aluminium, between two frames
L.fill(120, 120, TUNNEL, FLOOR - 1, 'F')
L.fill(117, 117, TUNNEL, FLOOR - 1, 'A')
L.fill(114, 114, TUNNEL, FLOOR - 1, 'F')
note(101, TUNNEL + 1, "16. ALUMINIUM + FRAMES|ALUMINIUM: A THIN SKIN.|FRAMES HOLD THINGS UP:|"
     "YOU PASS THROUGH THEM.", 114, TUNNEL + 4)

# ---- 17. Health and the shield, before the door to the firing range
L.put(97, FLOOR - 1, '+')
L.put(93, FLOOR - 1, '=')
L.fill(84, 84, TUNNEL, FLOOR - 4, 's')               # the wall over the door hangs from the rock
L.fill(84, 84, FLOOR - 3, FLOOR - 1, 'D')
note(87, TUNNEL + 3, "17. HEALTH + THE SHIELD|HOLD THE RIGHT BUTTON (OR|LEFT SHIFT): IT FACES YOUR|"
     "AIM. UP FOR A FALLING ROOF.|DOWN ON A GRENADE: A JUMP.|NEXT: LIVE FIRE.")

# ---- 18. The live firing range: grunts behind low walls, a brute at the far end
for x in (76, 62, 48, 34):
    L.put(x, FLOOR - 1, 's')                         # cover a tile high
for x, ch in ((74, 'g'), (60, 'g'), (46, 'g'), (32, 'g'), (20, 'b')):
    L.put(x, FLOOR - 1, ch)
L.put(68, FLOOR - 1, '+')
L.put(40, FLOOR - 1, '=')
note(60, TUNNEL + 1, "18. LIVE FIRE|GRUNTS DUCK BEHIND LOW WALLS:|SO CAN YOU. THE BRUTE AT|"
     "THE END HAS A SHOTGUN.")

# ---- 19. And up a shaft to the start, through a wooden hatch
L.fill(2, 4, GROUND + 1, TUNNEL - 1, '.')
L.fill(2, 4, GROUND, GROUND, 'W')
L.put(9, FLOOR - 1, 'j')
L.put(12, FLOOR - 1, 'j')
note(6, TUNNEL + 1, "19. THE WAY OUT|UP THE SHAFT. THE HATCH|AT THE TOP IS WOOD.", 3, TUNNEL)

# ---- The background: clouds and birds over the surface, lights along the tunnel
for x, y in ((14, 4), (44, 7), (80, 3), (112, 6), (146, 4)):
    L.back(x, y, 'O')
for x, y in ((25, GROUND - 4), (89, GROUND - 13)):
    L.back(x, y, 'v')
L.back(14, GROUND - 1, 'T')
for x in range(10, 158, 12):
    if L.m[TUNNEL][x] == '.':
        L.back(x, TUNNEL, 'l')

head = """; Blueprint level 1: the test range, a guided course. Made by tools/levelgen/level1.py,
; but it's a plain level file: edit it by hand as you like.
; One character a tile (8x8 pixels); the edges are always bedrock.
;   .  air          #  bedrock (indestructible)     S  steel (only blasts dent it)
;   s  stone        B  brick       W  wood (burns)
;   G  glass (double)   |  a thin pane   H  thick glass (takes a few shots)
;      a hit that breaks glass breaks the whole pane: every glass tile of its kind joined to it
;   D  door: shoot it until it falls (all touching D tiles share the damage)
;   C  gas canister: shoot it to let the gas out, then light it
;   A  aluminium (a skin of riveted plate)    F  frame: holds things up, but you pass through it
;   P  player start    g  grunt (pistol)    b  brute (shotgun)    T  the walker (a boss)
;   t  trooper (machine gun, shield, grenades)    R  concrete (nothing breaks it: PACK1/LEVEL7.TXT)
;   2 to 6  a spot for a weapon to pick up: which, and how many, is chosen each game, unless
;      @WEAPONS FIXED, when each holds the weapon its digit names (2 shotgun, 3 machine gun,
;      4 rockets, 5 flamer, 6 grenades)
;   +  health to pick up (35 HP)     =  shield to pick up     j  jetpack fuel to pick up
; A line starting with ; is a comment. A line starting with @ is for the title block, the
; box of facts about the drawing that shows as the level starts: TITLE, NUMBER, SHEET,
; SCALE, REV, DATE, and RULER, the scale bar: pixels to one unit, then the unit. And for
; the missions: REACH x y NAME (a place to get to), ITEM x y NAME (a thing to bring back to
; the start), CLOCK seconds (the time allowed against the clock). LABEL x y TEXT names
; something, centred on tile (x, y). NOTE x y ax ay TEXT is a note on the drawing: its text
; from the top left of tile (x, y), | between lines, the first line in white, and a leader
; to tile (ax, ay) (0 0 for none). The font has letters, digits and - : . / ! ? % + ( ) < >.
; The player is 22 pixels tall, about 1.8 m, so at this scale 12 pixels is a metre.
; After @BACK comes the background layer (see PACK1/LEVEL1.TXT): O a cloud, v a bird, T a tree,
; l a ceiling light.
@TITLE TEST RANGE
@NUMBER BP-001
@SHEET 1 OF 1
@SCALE 1:100
@RULER 12 M
@REV B
@DATE 30.11.26
@WEAPONS FIXED
@REACH 6 46 THE WAY OUT
@ITEM 16 46 TARGET LOG
@CLOCK 420
"""
for x, y, t in labels:
    head += '@LABEL %d %d %s\n' % (x, y, t)
for x, y, ax, ay, t in notes:
    head += '@NOTE %d %d %d %d %s\n' % (x, y, ax, ay, t)
L.write('levels/TRAIN/LEVEL1.TXT', head)
with open('levels/TRAIN/LEVEL1.TXT', 'rb') as f:            # the other levels' line ends: LF
    data = f.read().replace(b'\r\n', b'\n')
with open('levels/TRAIN/LEVEL1.TXT', 'wb') as f:
    f.write(data)
print('levels/TRAIN/LEVEL1.TXT')
