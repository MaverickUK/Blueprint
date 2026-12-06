# Writes levels/PACK1/LEVEL2.TXT (jumbo jet), PACK1/LEVEL3.TXT (yacht) and PACK1/LEVEL4.TXT (oil rig).
# Run from the repo root: python3 tools/levelgen/levels345.py. It overwrites the files:
# once a level has been edited by hand, edit that instead.

class Level:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.m = [['.'] * w for _ in range(h)]
        self.b = [['.'] * w for _ in range(h)]
        for y in range(h):
            self.m[y][0] = self.m[y][w - 1] = '#'
        for x in range(w):
            self.m[0][x] = self.m[h - 1][x] = '#'

    def fill(self, x0, x1, y0, y1, ch, layer='m'):
        g = self.m if layer == 'm' else self.b
        for y in range(max(y0, 0), min(y1, self.h - 1) + 1):
            for x in range(max(x0, 0), min(x1, self.w - 1) + 1):
                g[y][x] = ch

    def put(self, x, y, ch, layer='m'):
        (self.m if layer == 'm' else self.b)[y][x] = ch

    def back(self, x, y, ch):
        self.b[y][x] = ch

    def write(self, path, head):
        with open(path, 'w', newline='\r\n') as f:
            f.write(head)
            for row in self.m:
                f.write(''.join(row) + '\n')
            f.write('@BACK\n')
            for row in self.b:
                f.write(''.join(row) + '\n')

def header(comment, title, number, labels, datums):
    s = comment
    s += '@TITLE %s\n@NUMBER %s\n@SHEET 1 OF 1\n@SCALE 1:100\n@RULER 12 M\n@REV A\n@DATE 28.11.26\n' % (title, number)
    for x, y, t in labels:
        s += '@LABEL %d %d %s\n' % (x, y, t)
    for x, y, t in datums:
        s += '@DATUM %d %d %s\n' % (x, y, t)
    return s

KEY = """; The keys for the tiles and the background are in TRAIN/LEVEL1.TXT and PACK1/LEVEL1.TXT; new here:
;   A  aluminium (riveted plate)                     ~  water, in the background layer
;   background: o locker (hangs)  J wing and engine (hangs)  u landing gear  R control tower
;   q ship's wheel  r lifebuoy  M radar mast  K crane  X flare stack  n cabin window
;   i pipework  z cross-bracing;  furniture: e seat  a sofa  b bed
"""

# ---------------------------------------------------------------- Level 3: a jumbo jet
def jumbo():
    L = Level(150, 48)
    L.fill(1, 148, 44, 46, 's')                      # the apron
    TAIL, NOSE = 34, 128                             # the cabin's ends
    CROWN, MAIN, BELLY = 25, 33, 39                  # skin above the main deck, its floor, the belly
    L.fill(TAIL, NOSE, CROWN, CROWN, 'A')
    L.fill(TAIL, NOSE, MAIN, MAIN, 'A')
    L.fill(TAIL, NOSE, BELLY, BELLY, 'A')
    L.fill(TAIL, TAIL, CROWN, BELLY, 'A')            # the rear pressure bulkhead
    L.fill(TAIL, TAIL, 29, 32, 'D')                  # the rear door, at the top of the steps
    for y in range(27, 38):                          # the tail cone, open at the door
        if not 29 <= y <= 33:
            L.fill(TAIL - 1 - min(y - 27, 37 - y) // 2, TAIL - 1, y, y, 'A')
    for r in range(10, CROWN):                       # the fin
        left = TAIL + (CROWN - r) // 4
        right = TAIL + 10 - (CROWN - r) // 2
        if right >= left:
            L.fill(left, right, r, r, 'A')
    # the upper deck, in its hump at the front
    L.fill(98, NOSE, 19, 19, 'A')
    L.fill(98, 98, 19, CROWN, 'A')
    L.fill(102, 104, CROWN, CROWN, '.')             # the stairs up
    L.fill(105, 107, 29, 29, 'A')                    # a landing halfway
    # the nose: solid, with the windscreen
    for x in range(NOSE + 1, NOSE + 10):
        top = 19 + (x - NOSE) * 13 // 10
        bottom = BELLY - (x - NOSE) // 2
        if top <= bottom:
            L.fill(x, x, top, bottom, 'A')
    L.fill(NOSE + 1, NOSE + 2, 20, 21, 'G')
    L.fill(NOSE, NOSE, 20, 24, 'G')                  # the cockpit's windscreen
    # into the hold: a hatch in the floor, a crate under it
    L.fill(50, 51, MAIN, MAIN, '.')
    L.fill(52, 53, 37, 38, 'W')
    for x in (40, 41, 74, 75, 112, 113):            # crates in the hold
        L.fill(x, x, 37, 38, 'W')
    L.fill(66, 67, 38, 38, 'C')                      # fuel
    # landing gear: steel legs to the apron
    for x in (70, 71, 86, 87, 122):
        L.fill(x, x, BELLY + 1, 43, 'S')
    # the airstairs up to the rear door
    for k in range(5):                               # steps, on a steel frame
        L.fill(24 + 2 * k, 25 + 2 * k, 41 - 2 * k, 41 - 2 * k, 'A')
    L.fill(23, 23, 41, 43, 'S')
    L.fill(31, 31, 36, 43, 'S')
    L.put(6, 43, 'P')
    for x, y, ch in [(45, 32, 'g'), (80, 32, 'g'), (95, 32, 'g'), (116, 24, 'b'), (62, 38, 'g'),
                     (92, 38, 'g'), (100, 43, 'g'), (120, 32, 'g')]:
        L.put(x, y, ch)
    # background
    L.fill(TAIL + 1, NOSE, CROWN + 1, MAIN - 1, ':', 'b')
    L.fill(TAIL + 1, NOSE, MAIN + 1, BELLY - 1, ':', 'b')
    L.fill(99, NOSE, 20, CROWN - 1, ':', 'b')
    for x in range(38, 98, 3):
        if not 58 <= x <= 66 and not 49 <= x <= 54:
            L.back(x, 32, 'e')
    for x in (60, 62, 64):
        L.back(x, 32, 'c')                           # the galley
    for x in range(38, 126, 5):
        if not 98 <= x <= 108:
            L.back(x, CROWN + 1, 'o')
    for x in range(37, 126, 4):
        L.back(x, 30, 'n')
    for x in (108, 112, 116):
        L.back(x, 24, 'e')
    L.back(110, 20, 'o'); L.back(115, 20, 'o')
    L.back(122, 24, 'e'); L.back(125, 24, 'd')       # the cockpit
    L.back(70, BELLY + 1, 'J'); L.back(92, BELLY + 1, 'J')
    for x in (70, 86, 122):
        L.back(x, 43, 'u')
    L.back(10, 43, 'R')
    L.back(145, 43, 'L'); L.back(140, 43, 'L')
    for x, y in [(20, 4), (60, 3), (100, 6), (135, 2)]:
        L.back(x, y, 'O')
    L.back(80, 8, 'w')
    for x in (14, 16, 132):
        L.back(x, 43, 'v')
    head = header("""; Blueprint level 3: a jumbo jet on the apron. Up the steps and through the rear door,
; then along the main deck to the upper deck in the hump at the front, or down the hatch
; into the hold. The fuselage is aluminium; the landing gear is steel.
""" + KEY, 'JUMBO JET', 'BP-003',
        [(80, 27, 'MAIN DECK'), (62, 28, 'GALLEY'), (112, 21, 'UPPER DECK'), (124, 21, 'COCKPIT'),
         (85, 35, 'CARGO HOLD')],
        [(140, 44, 'APRON'), (140, 39, 'HOLD'), (140, 33, 'MAIN DECK'), (140, 25, 'UPPER DECK')])
    L.write('levels/PACK1/LEVEL2.TXT', head)

# ---------------------------------------------------------------- Level 4: a yacht
def yacht():
    L = Level(150, 48)
    WATER = 37
    L.fill(1, 24, 34, 46, 's')                       # the quay
    STERN, BOW = 34, 128
    MAIN, LOWER = 32, 38                              # deck floors
    # the hull: steel, raked at the bow
    for y in range(MAIN, 43):
        right = BOW - max(0, y - MAIN) * 2
        left = STERN + max(0, y - WATER) * 2
        if y == MAIN:
            L.fill(STERN, BOW, y, y, 'W')            # the teak main deck
        elif y >= LOWER:
            L.fill(left, right, y, y, 'S')
        else:
            L.fill(STERN, STERN + 1, y, y, 'S')
            L.fill(right - 1, right, y, y, 'S')
    # the superstructure: salon, then the bridge deck, then the sun deck on top
    L.fill(44, 110, 25, 25, 'A')                     # the salon's roof
    L.fill(44, 44, 26, 31, 'A'); L.fill(44, 44, 28, 31, 'G')    # the aft wall, a glass door
    L.fill(110, 110, 26, 31, 'A'); L.fill(110, 110, 27, 29, 'G')
    L.fill(56, 104, 19, 19, 'A')                     # the bridge deck's roof: the sun deck
    L.fill(56, 56, 20, 24, 'A'); L.fill(56, 56, 22, 24, '|')
    L.fill(104, 104, 20, 24, 'A'); L.fill(104, 104, 21, 23, 'H')  # the bridge's windscreen
    L.fill(56, 56, 17, 18, '|'); L.fill(104, 104, 17, 18, '|')    # glass rails on the sun deck
    # between decks: openings and landings
    L.fill(50, 51, MAIN, MAIN, '.'); L.fill(52, 53, 36, 37, 'W')
    L.fill(60, 61, 25, 25, '.'); L.fill(62, 64, 29, 29, 'A')
    L.fill(70, 71, 19, 19, '.'); L.fill(72, 74, 22, 22, 'A')
    for x in (62, 86):                               # cabin bulkheads, hung from the deck
        L.fill(x, x, 33, 34, 'W')
    L.fill(25, 33, 33, 33, 'W')                       # the gangway
    L.put(6, 33, 'P')
    for x, y, ch in [(38, 31, 'g'), (70, 31, 'g'), (95, 31, 'b'), (96, 24, 'g'), (80, 18, 'g'),
                     (75, 37, 'g'), (110, 37, 'g'), (118, 31, 'g')]:
        L.put(x, y, ch)
    # background: water, then the rooms
    L.fill(25, 148, WATER, 45, '~', 'b')
    L.fill(STERN + 2, BOW - 4, 33, 37, ':', 'b')
    L.fill(45, 109, 26, 31, ':', 'b')
    L.fill(57, 103, 20, 24, ':', 'b')
    for x, ch in [(40, 'b'), (50, 'f'), (70, 'b'), (78, 'h'), (100, 'b'), (108, 'f')]:
        L.back(x, 37, ch)
    for x, ch in [(47, 'a'), (58, 't'), (68, 'a'), (76, 'h'), (80, 't'), (84, 'h'), (100, 'a')]:
        L.back(x, 31, ch)
    for x in (54, 74, 94):
        L.back(x, 26, 'l')
    for x in (48, 90):
        L.back(x, 28, 'r')
    L.back(66, 29, 'p'); L.back(86, 29, 'p')
    for x, ch in [(62, 'a'), (78, 't'), (90, 'e'), (97, 'd'), (101, 'q')]:
        L.back(x, 24, ch)
    for x in (66, 86):
        L.back(x, 20, 'l')
    for x, ch in [(62, 'a'), (80, 'M'), (94, 'a')]:
        L.back(x, 18, ch)
    L.back(36, 31, 'r')
    L.back(8, 33, 'L'); L.back(16, 33, 'T'); L.back(22, 33, 'L')
    for x, y in [(15, 5), (55, 3), (95, 6), (130, 3)]:
        L.back(x, y, 'O')
    L.back(110, 9, 'w')
    for x in (12, 18, 122):
        L.back(x, 33 if x < 30 else 31, 'v')
    head = header("""; Blueprint level 4: a yacht at the quay. Over the gangway onto the aft deck, into the
; salon, up to the bridge and the sun deck, or down to the cabins. The hull is steel, the
; deck teak (it burns), the superstructure aluminium; the bridge's windscreen is thick glass.
""" + KEY, 'YACHT', 'BP-004',
        [(38, 27, 'AFT DECK'), (77, 27, 'SALON'), (95, 21, 'BRIDGE'), (74, 15, 'SUN DECK'),
         (50, 34, 'CABINS'), (100, 34, 'MASTER CABIN')],
        [(132, 37, 'WATERLINE'), (132, 32, 'MAIN DECK'), (132, 25, 'BRIDGE DECK'), (132, 19, 'SUN DECK')])
    L.write('levels/PACK1/LEVEL3.TXT', head)

# ---------------------------------------------------------------- Level 5: an oil rig
def rig():
    L = Level(150, 64)
    SEA, BED = 44, 60
    L.fill(1, 148, BED, 62, '#')
    LEGS = (30, 60, 90, 120)
    CELLAR, PROD, MAIN, HELI = 40, 32, 24, 14
    for x in LEGS:                                    # the legs, from the seabed to the cellar deck
        L.fill(x, x + 1, CELLAR + 1, BED - 1, 'S')
    for y in (CELLAR, PROD, MAIN):                    # the decks, steel, closed at the ends
        L.fill(30, 121, y, y, 'S')
    L.fill(30, 31, MAIN + 1, CELLAR - 1, 'S')
    L.fill(120, 121, MAIN + 1, CELLAR - 1, 'S')
    # the helideck, on trusses over the right of the main deck, and out over the sea
    L.fill(108, 142, HELI, HELI, 'S')
    for x in (110, 118):
        L.fill(x, x, HELI + 1, MAIN - 1, 'S')
    L.fill(111, 113, 19, 19, 'A')                     # a landing, down to the main deck
    # the flare boom, out to the left
    L.fill(8, 29, MAIN, MAIN, 'S')
    # the accommodation block on the main deck
    L.fill(30, 58, 15, 15, 'A')
    L.fill(58, 58, 16, 23, 'A'); L.fill(58, 58, 20, 23, '.')    # its door: a doorway
    L.fill(58, 58, 17, 18, 'G')
    # between decks: openings, and landings halfway
    L.fill(70, 72, MAIN, MAIN, '.'); L.fill(73, 75, 28, 28, 'A')
    L.fill(100, 102, PROD, PROD, '.'); L.fill(103, 105, 36, 36, 'A')
    # gas: tanks of it on the production deck, more in the cellar
    for x in (64, 65, 80, 81, 96, 97):
        L.fill(x, x, 30, 31, 'C')
    for x in (44, 45, 84, 85):
        L.fill(x, x, 38, 39, 'C')
    L.fill(50, 52, 38, 39, 'W'); L.fill(110, 112, 38, 39, 'W')    # crates
    L.put(130, 13, 'P')
    for x, y, ch in [(40, 23, 'g'), (85, 23, 'b'), (100, 23, 'g'), (45, 31, 'g'), (75, 31, 'b'),
                     (110, 31, 'g'), (60, 39, 'g'), (95, 39, 'g'), (138, 13, 'g')]:
        L.put(x, y, ch)
    # background: the sea, the rooms, the bracing, the kit
    L.fill(1, 148, SEA, BED - 1, '~', 'b')
    L.fill(32, 57, 16, 23, ':', 'b')
    for bay in (30, 60, 90):                          # X braces in each bay, behind the legs
        for y in (BED - 1 - 8, BED - 1):
            L.back(bay + 9, y, 'z')
            L.back(bay + 23, y, 'z')
    for x, ch in [(34, 'b'), (40, 'k'), (46, 't'), (44, 'h'), (48, 'h'), (54, 'd')]:
        L.back(x, 23, ch)
    L.back(36, 16, 'l'); L.back(48, 16, 'l')
    L.back(42, 19, 'n'); L.back(52, 19, 'n')
    for x in (40, 56, 88):
        L.back(x, 31, 'i')
    for x, ch in [(36, 'c'), (52, 'c'), (106, 'c'), (114, 'c')]:
        L.back(x, 31, ch)
    for x in (66, 100):
        L.back(x, 39, 'i')
    for x, ch in [(36, 'c'), (70, 'c'), (78, 'd')]:
        L.back(x, 39, ch)
    L.back(92, 23, 'K')
    L.back(12, 23, 'X')
    L.back(62, 23, 'M')
    for x, y in [(20, 3), (70, 5), (115, 4), (140, 6)]:
        L.back(x, y, 'O')
    L.back(40, 8, 'w')
    for x in (114, 116):
        L.back(x, 23, 'v')
    head = header("""; Blueprint level 5: an oil rig at sea. You land on the helideck; below it are the main
; deck (accommodation, the crane, the flare boom), the production deck with its gas tanks,
; and the cellar deck over the sea. The decks are steel: rockets dent them, bullets don't.
""" + KEY, 'OIL RIG', 'BP-005',
        [(44, 17, 'ACCOMMODATION'), (128, 12, 'HELIDECK'), (78, 27, 'PRODUCTION DECK'),
         (74, 35, 'CELLAR DECK'), (85, 20, 'CRANE'), (18, 18, 'FLARE')],
        [(123, 44, 'SEA LEVEL'), (123, 40, 'CELLAR'), (123, 32, 'PRODUCTION'), (123, 24, 'MAIN'),
         (143, 14, 'HELIDECK')])
    L.write('levels/PACK1/LEVEL4.TXT', head)

if __name__ == '__main__':             # not when another script borrows Level
    jumbo()
    yacht()
    rig()
