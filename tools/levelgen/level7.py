# Writes levels/PACK1/LEVEL6.TXT, the abandoned factory. Run from the repo root:
# python3 tools/levelgen/level7.py. It overwrites the file: once the level has been edited
# by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from levels345 import Level  # noqa: E402

W, H = 150, 44
FLOOR = 38          # the top of the ground floor; you stand in row 37
ROOF = 7            # the hall's roof
DECK = 24           # the catwalk, and the roof of the boiler and furnace rooms
L = Level(W, H)

# The ground: stone, with bedrock under it
L.fill(1, W - 2, FLOOR, FLOOR + 3, 's')

# ---- The hall: brick walls, a steel roof with skylights, rusted frames holding it up
L.fill(13, 14, ROOF, FLOOR - 1, 'B')                 # the west wall
L.fill(136, 137, ROOF, FLOOR - 1, 'B')               # the east wall
L.fill(13, 14, 34, 37, 'D')                          # the way in
L.fill(136, 137, 34, 37, 'D')                        # the way out
L.fill(13, 14, 16, 19, 'G')                          # windows, some broken out
L.fill(136, 137, 16, 19, 'G')
L.fill(13, 137, ROOF, ROOF, 'S')                     # the roof
for x0 in (38, 82):                                  # skylights
    L.fill(x0, x0 + 7, ROOF, ROOF, 'G')
for x in (62, 120, 128):                             # frames from the roof to the floor
    for y in range(ROOF + 1, FLOOR):
        if L.m[y][x] == '.':
            L.put(x, y, 'F')

# ---- The press line: steps up to the catwalk, a conveyor, three presses over it
for i, x in enumerate(range(17, 25, 2)):             # steps, 3 tiles up each, to the catwalk
                                                     # (clear of the door: room to jump)
    top = FLOOR - 3 * (i + 1)
    L.fill(x, x + 1, top, FLOOR - 1, 's')
L.fill(25, 52, FLOOR, FLOOR, '>')                    # the belt: it carries you east
PRESSES = (28, 36, 44)                               # the presses' housings, 3 wide
PRESS_ROW = 31

# The catwalk: rotten wood, on frames, from the steps to the boiler room's roof
L.fill(25, 71, DECK, DECK, 'W')
for x in (27, 33, 41, 49, 56, 63, 69):
    for y in range(DECK + 1, FLOOR):
        if L.m[y][x] == '.':
            L.put(x, y, 'F')

# Crates on the open floor: low cover
for x0, w in ((55, 2), (60, 1), (66, 2)):
    L.fill(x0, x0 + w - 1, FLOOR - 1, FLOOR - 1, 's')

# ---- The boiler room: shut, gas leaking into it
L.fill(72, 110, DECK, DECK, 'S')                     # its roof, and the furnace room's
L.fill(72, 73, DECK, FLOOR - 1, 'B')
L.fill(72, 73, 34, 37, 'D')                          # its door, from the hall
L.fill(91, 92, DECK, FLOOR - 1, 'B')                 # the wall between it and the furnace
L.fill(91, 92, 34, 37, 'D')                          # and its door
L.fill(76, 79, 33, 37, 'S')                          # boilers
L.fill(84, 87, 33, 37, 'S')
L.fill(77, 78, 29, 32, 'S')                          # their stacks
L.fill(85, 86, 30, 32, 'S')
L.put(81, 37, 'C')                                   # a canister, for luck
L.put(89, 37, 'C')

# ---- The furnace room
L.fill(109, 110, DECK, FLOOR - 1, 'B')
L.fill(109, 110, 34, 37, '.')                        # open to the loading bay
L.fill(98, 103, 31, FLOOR - 1, 'B')                  # the furnace
L.fill(100, 101, 35, 36, '.')                        # its mouth
L.fill(99, 102, 31, 31, 'S')

# ---- The loading bay, and the control room up a step from the furnace room's roof
L.fill(114, 134, 20, 20, 'S')                        # the control room's floor
L.fill(114, 134, 12, 12, 'S')                        # its ceiling
L.fill(134, 134, 12, 19, 'B')
L.fill(114, 114, 12, 16, 'B')                        # open at the bottom of its west wall
L.fill(124, 127, 12, 12, 'G')                        # a skylight
L.fill(111, 113, 22, 22, 'S')                        # a step up from the deck
L.fill(116, 123, FLOOR - 1, FLOOR - 1, 'W')          # pallets
L.fill(117, 118, FLOOR - 2, FLOOR - 2, 'W')

# Door frames: a wall stands on its door, so a frame beside each doorway carries the
# wall above it (and the roof's end) once the door's gone. You pass through a frame.
for x, top in ((12, ROOF + 1), (138, ROOF + 1), (71, DECK + 1), (90, DECK + 1), (108, DECK + 1)):
    for y in range(top, FLOOR):
        if L.m[y][x] == '.':
            L.put(x, y, 'F')

# ---- Spawns, pickups
L.put(4, 37, 'P')
for x, y, ch in [
        (9, 37, '2'), (21, 28, '3'), (58, 37, '4'), (67, 23, '6'), (122, 36, '5'),
        (36, 23, '+'), (95, 37, '+'), (124, 19, '+'), (46, 23, '='), (112, 21, '='),
        (121, 19, 'j'), (33, 23, 'j'), (64, 23, 'j'), (119, 36, 'j'), (1, 37, 'j'),
        (40, 23, 'g'), (60, 23, 'g'), (57, 37, 'g'), (64, 37, 'b'), (68, 37, 'g'),
        (96, 37, 'b'), (106, 37, 'g'), (117, 19, 'g'), (130, 19, 'g'), (126, 37, 'b'),
        (131, 37, 'g'), (100, 23, 'g')]:
    L.put(x, y, ch)

# ---- The background: inside, pipework, cogs, hooks, lights, the crane
L.fill(15, 135, ROOF + 1, FLOOR - 1, ':', 'b')
for x in (20, 46, 60, 96, 116, 130):
    L.back(x, ROOF + 1, 'l')                         # lights, hung from the roof
for x in (34, 54, 90, 104):
    L.back(x, ROOF + 1, 'Y')                         # hooks, on chains
for x, y in ((22, 20), (70, 14), (106, 16)):
    L.back(x, y, 'Q')                                # cogs
for x, y in ((40, 22), (80, 28), (88, 22), (122, 30)):
    L.back(x, y, 'i')                                # pipework
L.back(125, 37, 'K')                                 # the crane
for x, y in ((118, 19), (122, 19)):
    L.back(x, y, 'd')                                # desks, in the control room
L.back(130, 19, 'c')

head = """; Blueprint level 7: an abandoned factory. Keys in TRAIN/LEVEL1.TXT; new here:
;   < >  a conveyor belt, carrying whoever stands on it that way
;   background: Q a cog  Y a hook on a chain (hangs)
;   @PRESS x y drop: a press, its housing on tiles x to x+2 of row y, its ram coming down
;   drop tiles, crushing what's under it; @LEAK x y: a broken pipe letting gas out, all the
;   time; @FURNACE x y: a furnace's mouth (2 by 2 tiles), on fire, all the time
@TITLE FACTORY
@NUMBER BP-007
@SHEET 1 OF 1
@SCALE 1:100
@RULER 12 M
@REV A
@DATE 29.11.26
@REACH 128 19 THE CONTROL ROOM
@ITEM 82 37 SHIFT LOG
@CLOCK 300
"""
for x in PRESSES:
    head += '@PRESS %d %d %d\n' % (x, PRESS_ROW, FLOOR - PRESS_ROW - 1)
head += '@LEAK 75 27 0\n@LEAK 89 30 0\n@FURNACE 100 35 0\n'
for x, y, t in ((6, 33, 'YARD'), (36, 13, 'PRESS LINE'), (82, 26, 'BOILER ROOM'),
                (104, 27, 'FURNACE'), (124, 26, 'LOADING BAY'), (124, 14, 'CONTROL ROOM')):
    head += '@LABEL %d %d %s\n' % (x, y, t)
head += '@DATUM 2 38 GROUND\n@DATUM 16 24 CATWALK\n@DATUM 116 20 CONTROL\n'
L.write('levels/PACK1/LEVEL6.TXT', head)
print('levels/PACK1/LEVEL6.TXT')
