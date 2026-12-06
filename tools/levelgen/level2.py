# Writes levels/PACK1/LEVEL1.TXT, the office block. Run from the repo root: python3 tools/levelgen/level2.py
# It overwrites the file: once a level has been edited by hand, edit that instead.
W, H = 120, 52
FLOORS = [46, 38, 30, 22]          # the top of each floor (a tile row), ground first
ROOF = 14
LW, RW = 26, 95                    # the outside walls
SHAFT = range(28, 31)              # the stairwell: open through every slab

m = [['.'] * W for _ in range(H)]
b = [['.'] * W for _ in range(H)]
def put(g, x, y, ch): g[y][x] = ch

for y in range(H):                 # the frame
    m[y][0] = m[y][W - 1] = '#'
for x in range(W):
    m[0][x] = '#'
    for y in range(49, H):
        m[y][x] = '#'
    for y in range(46, 49):
        m[y][x] = 's'              # the street and the ground floor

for F in FLOORS[1:] + [ROOF]:      # slabs: stone to walk on, a steel beam under it
    for x in range(LW, RW + 1):
        m[F][x] = 's'
        m[F + 1][x] = 'S'
for F in FLOORS[1:] + [ROOF]:
    for x in SHAFT:
        m[F][x] = m[F + 1][x] = '.'
for x in range(56, 64):            # the skylight
    m[ROOF][x] = 'G'
    m[ROOF + 1][x] = '.'

for y in range(ROOF, 46):          # the outside walls
    m[y][LW] = m[y][RW] = 'B'
left = {46: 'D', 38: '|', 30: 'G', 22: 'H'}
right = {46: 'G', 38: 'H', 30: '|', 22: 'G'}
for F in FLOORS:
    if left[F] == 'D':             # the front door
        for y in range(F - 3, F):
            m[y][LW] = 'D'
    else:                          # low windows, under the landing
        for y in range(F - 3, F - 1):
            m[y][LW] = left[F]
    for y in range(F - 5, F - 2):
        m[y][RW] = right[F]
    for x in (27, 28, 29):         # a landing halfway up, fixed to the stairwell wall
        m[F - 4][x] = 'W'
for y in range(24, 30):            # glass partitions
    m[y][60] = 'G'
for y in range(32, 38):
    m[y][70] = '|'
m[21][80] = 'C'                    # a gas canister on the top floor

m[45][4] = 'P'
for x, y, ch in [(45, 45, 'g'), (78, 45, 'g'), (52, 37, 'g'), (86, 37, 'b'), (40, 29, 'g'),
                 (82, 29, 'g'), (50, 21, 'b'), (88, 21, 'g'), (72, 13, 'g')]:
    m[y][x] = ch

# The background: inside the building, then what's drawn there.
for F in FLOORS:
    for y in range(F - 6, F):
        for x in range(LW + 1, RW):
            b[y][x] = ':'
for x in range(LW + 1, RW):
    for F in FLOORS[1:]:
        b[F - 8 + 7][x] = b[F - 8 + 7][x]     # (rows are set per floor above)
for x, ch in [(6, 'T'), (10, 'L'), (14, 'T'), (19, 'L'), (22, 'T'),
              (109, 'L'), (114, 'T')]:
    b[45][x] = ch
for x, y in [(12, 4), (44, 2), (78, 6), (104, 3)]:   # clouds, drifting
    b[y][x] = 'O'
b[8][60] = 'w'                     # a flock circling over the building
for x, y in [(38, 13), (40, 13), (88, 13), (101, 45), (103, 45)]:   # birds, perched
    b[y][x] = 'v'
furniture = {
    46: [(36, 'k'), (40, 'd'), (42, 'h'), (52, 't'), (50, 'h'), (54, 'h'), (64, 'c'), (66, 'c'), (84, 'd'), (86, 'h'), (91, 'f')],
    38: [(35, 'f'), (44, 'd'), (46, 'h'), (58, 'd'), (60, 'h'), (66, 'k'), (76, 't'), (74, 'h'), (78, 'h'), (90, 'c')],
    30: [(36, 'c'), (46, 'd'), (48, 'h'), (54, 'k'), (66, 't'), (64, 'h'), (68, 'h'), (76, 'd'), (78, 'h'), (91, 'f')],
    22: [(34, 'k'), (42, 't'), (40, 'h'), (44, 'h'), (58, 'd'), (60, 'h'), (70, 'c'), (72, 'c'), (90, 'd')],
}
for F, items in furniture.items():
    for x, ch in items:
        b[F - 1][x] = ch
    for x in range(36, 94, 10):    # ceiling lights, and pictures on the back wall
        b[F - 6][x] = 'l'
    for x in (39, 57, 81):
        b[F - 3][x] = 'p'

head = """; Blueprint level 2: an office block. Made by a script, but it's a plain level file: edit it
; by hand as you like. The key for the tiles is in TRAIN/LEVEL1.TXT; new here:
;   |  a thin pane of glass    G  double glazing    H  thick glass (takes a few shots)
;   A hit that breaks glass breaks the whole pane: every glass tile of its kind joined to it.
; After @BACK comes the background layer, the same size: ':' is inside the building (its
; back wall shows), and these are drawn there:
;   T tree   L lamppost   l ceiling light (hangs)   p picture   k bookcase   f plant
;   t table   h chair   d desk   c filing cabinet   (furniture: it can be shot to pieces)
; Floors are a stone slab on a steel beam: bullets can't hurt the beams, but rockets can,
; and a floor that loses its beam far from the walls comes down. The stairwell is at the
; left end: jump from landing to landing, or use the jetpack.
; Also in the background: O a cloud (drifts), v a bird (flies off if you come near, or
; at a bang), w a flock circling. @LABEL x y TEXT names a room, centred on tile (x, y);
; @DATUM x y NAME marks a floor's level at tile row y, with its height above the lowest.
@TITLE OFFICE BLOCK
@NUMBER BP-002
@SHEET 1 OF 1
@SCALE 1:100
@RULER 12 M
@REV A
@DATE 28.11.26
@LABEL 29 40 STAIR
@LABEL 50 42 RECEPTION 0.01
@LABEL 72 42 POST ROOM 0.02
@LABEL 50 34 OPEN OFFICE 1.01
@LABEL 85 34 OFFICE 1.02
@LABEL 48 26 MEETING 2.01
@LABEL 72 26 STUDIO 2.02
@LABEL 49 18 BOARDROOM 3.01
@LABEL 72 18 ARCHIVE 3.02
@DATUM 96 46 GROUND
@DATUM 96 38 FIRST
@DATUM 96 30 SECOND
@DATUM 96 22 THIRD
@DATUM 96 14 ROOF
"""
with open('levels/PACK1/LEVEL1.TXT', 'w', newline='\r\n') as f:
    f.write(head)
    for row in m:
        f.write(''.join(row) + '\n')
    f.write('@BACK\n')
    for row in b:
        f.write(''.join(row) + '\n')
