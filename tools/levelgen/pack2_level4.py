# Writes levels/PACK2/LEVEL4.TXT: the coal mine, at 1:100. Underground: no sky, rock from
# edge to edge, six galleries cut through it, a level at a time, joined by shafts with ledges
# to climb. You start at the pit bottom; the way out is the cage at the top of the mine, and
# the safety lamp is at the bottom of the flooded sump.
#
# Revision B, after A (0.21.0's level 12): A's rock between the galleries stood on nothing but
# timber props, a prop every 8 tiles the whole length of every gallery, and the props of each
# gallery stood on the roof of the one below. Firedamp lit in one gallery burnt all its props,
# its roof came down, the props above lost their footing, and so on up: nearly half the mine
# fell, the particles at their limit for fifteen seconds, which a 386 can't draw.
#   - Pillars: the rock between the galleries is held by pillars of hard rock (bedrock), two
#     tiles wide, every 12 tiles: stone reaches 6 tiles from its support (its span), so all
#     of it stands on the pillars alone, props or not.
#   - Props only where they matter: a few bays are left twice as wide, a pillar missing, and
#     the middle of each is held up by a pair of props. Fire or a blast takes one, and a
#     little of the bay comes down; both, and its middle, 10 tiles by 3 (the whole bay, if
#     someone's standing on it). Never more: the pillars either side stand. A live bay never
#     lies over or under another one's props, so one fall can't bring down the next
#     gallery's roof (the pillars of the rock above and below are offset by half a bay, and
#     the live bays chosen where the next layers stand on their pillars). Check it after any
#     change with tools/collapse.sh PACK2/LEVEL4 lit (and blast): every prop at once brings
#     down 251 tiles of 4,044, against revision A's 2,022 of 4,434.
#   - Firedamp gathers under the live bays, where the guards stand: light it and the props
#     go, and the roof with them.
#   - The sump is flooded, real water to its roof, the lamp at the bottom: dive for it, or
#     throw the PUMP lever at the pit bottom and wait for it to drain.
#   - The belts: No 4 seam's runs against you, and its BELT lever stops it; the main
#     haulage's runs against you too, and its REVERSE lever turns it to carry you along.
#   - A fall of ground blocks the top road short of the cage: blast it. TNT is in No 2 seam;
#     rockets, from the main haulage, take a while (stone has 120 hit points).
#   - The old workings are sealed by a brick stopping off the top road; break in, and
#     there's health and fuel among the notes.
#
# Run from the repo root: python3 tools/levelgen/pack2_level4.py. It overwrites the file:
# once the level has been edited by hand, edit that instead.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from scales import Sheet  # noqa: E402

W, H = 160, 50
S = Sheet(W, H)
S.fill(1, W - 2, 1, 46, 's')                    # the coal measures
S.fill(1, W - 2, 47, H - 2, '#')                # and the rock under them

# The galleries: (top row, first x, last x). Four rows of air, the floor under them.
GALLERIES = [(6, 57, 154), (13, 8, 118), (20, 30, 140), (27, 8, 128), (34, 20, 152),
             (41, 50, 110)]
NAMES = ['TOP ROAD', 'NO 2 SEAM', 'MAIN HAULAGE', 'NO 4 SEAM', 'PIT BOTTOM', 'SUMP']
# The shafts between them: (upper gallery, lower gallery, x): five wide, a ledge in each.
SHAFTS = [(3, 4, 24), (2, 3, 120), (1, 2, 36), (0, 1, 110), (4, 5, 70)]
# The pillars in the roof of gallery g are every 12 tiles from PILLAR_AT[g]: those of the
# layers above and below a layer are offset from its own by half that.
PILLAR_EVERY, PILLAR_W = 12, 2
PILLAR_AT = [None, 0, 6, 0, 6, 0]
# The live bays: (gallery, x of the pillar left out of its roof). The props stand either side
# of where it would be, and the middle of the bay, from x - 4 to x + 5, is theirs to hold.
LIVE = [(1, 96), (2, 66), (3, 84), (4, 54), (4, 102)]


def floor(g):
    return GALLERIES[g][0] + 4


def shaft_in_roof(g):
    """The shaft up out of gallery g, if any: its x."""
    for up, low, s in SHAFTS:
        if low == g:
            return s
    return None


for (top, x0, x1), name in zip(GALLERIES, NAMES):
    S.fill(x0, x1, top, top + 3, '.')
    S.label((x0 + x1) // 2, top + 1, name)
for up, low, s in SHAFTS:
    S.fill(s, s + 4, floor(up), floor(up) + 2, '.')   # through the rock between
    S.put(s, GALLERIES[low][0], 's')                    # a ledge, a jump up from below
    S.put(s + 1, GALLERIES[low][0], 's')

# ---- The pillars, in the three rows of rock over each gallery but the top road (whose roof
# hangs from the surface, 5 rows, within stone's span). A shaft's sides are pillars too.
live_x = {}
for g, x in LIVE:
    live_x.setdefault(g, []).append(x)
for g in range(1, len(GALLERIES)):
    top, x0, x1 = GALLERIES[g]
    s = shaft_in_roof(g)
    cols = set()
    for x in range(PILLAR_AT[g], W, PILLAR_EVERY):
        if x in live_x.get(g, []):
            continue
        for k in range(PILLAR_W):
            cols.add(x + k)
    if s is not None:
        cols = {c for c in cols if not s <= c <= s + 4}
        cols |= {s - 1, s + 5}
    for c in sorted(cols):
        if not x0 - 1 <= c <= x1 + 1:
            continue
        for y in range(top - 3, top):
            if S.at(c, y) == 's':
                S.put(c, y, '#')
# the props: a pair in each live bay, floor to roof
for g, x in LIVE:
    top = GALLERIES[g][0]
    for px in (x - 2, x + 3):
        S.fill(px, px, top, top + 3, 'I')

# ---- The pit bottom: you start here, by the shaft you came down
PB = floor(4) - 1                                       # row 37, where they stand
S.put(148, PB, 'P')
S.put(144, PB, '5')                                     # the flamer: props burn
S.put(132, PB, 'g')
S.put(120, PB, '+')
S.back(150, PB, 'V')
S.back(140, PB, 'V')
# the first live bay: firedamp from a broken pipe gathers under it, round its guards
S.line('LEAK 98 34 0')
S.back(98, PB, 'i')
S.put(101, PB, 'b')
S.put(104, PB, 'g')
# the pump, for the sump, by the shaft down to it. Every lever here hangs from the roof: a
# lever is solid, and at a body's height in a gallery four tiles tall it would close it (no
# room to jump it); under the roof, you walk beneath it
S.line('LEVER 78 34 W PUMP')
for x in (58, 84, 108):                                # three drains, on its channel
    S.line('DRAIN %d 44 0 W' % x)
# the second: a trooper under it, by the shaft up
S.put(56, PB, 't')
S.put(40, PB, '3')
S.put(30, PB, 'g')

# ---- The sump: flooded to its roof, the lamp at the bottom, at the far end
top, x0, x1 = GALLERIES[5]
S.fill(x0, x1, top, top + 3, '~')
S.put(84, top + 3, '+')
S.put(96, top + 3, '=')

# ---- No 4 seam: a belt with carts on it, against you; its BELT lever, by the shaft, stops it
F3 = floor(3)
S.fill(40, 100, F3, F3, '<')
S.line('BELT 40 %d 61 !B' % F3)
S.line('LEVER 32 27 B BELT')
S.back(60, F3 - 1, 'V')
S.back(76, F3 - 1, 'V')
S.put(16, F3 - 1, '+')
S.put(52, F3 - 1, 'g')
S.put(84, F3 - 1, 't')                                  # under the live bay
S.put(110, F3 - 1, 'b')
S.put(124, F3 - 1, '6')

# ---- The main haulage: the most firedamp, under its live bay, where the troopers are; the
# long belt runs against you, and its REVERSE lever, by the shaft, turns it your way.
F2 = floor(2)
S.fill(50, 110, F2, F2, '>')
S.line('BELT 50 %d 61 !Z R' % F2)
S.line('LEVER 117 20 R REVERSE')
S.back(56, F2 - 1, 'V')
S.back(96, F2 - 1, 'V')
S.line('LEAK 62 20 0')
S.line('LEAK 72 20 0')
S.back(62, F2 - 1, 'i')
S.back(72, F2 - 1, 'i')
S.put(65, F2 - 1, 't')
S.put(70, F2 - 1, 't')
S.put(44, F2 - 1, 'g')
S.put(100, F2 - 1, 'g')
S.put(136, F2 - 1, '4')                                 # rockets
S.put(104, F2 - 1, 'j')

# ---- No 2 seam: TNT at its far end, and a live bay with firedamp before the shaft up
F1 = floor(1)
S.put(12, F1 - 1, '8')
S.put(18, F1 - 1, 'b')
S.put(56, F1 - 1, 'g')
S.put(80, F1 - 1, 't')
S.line('LEAK 92 13 0')
S.back(92, F1 - 1, 'i')
S.put(96, F1 - 1, 'g')
S.put(100, F1 - 1, 'g')
S.put(116, F1 - 1, '+')

# ---- The top road, to the cage: a fall of ground across it; snipers beyond
F0 = floor(0)
S.fill(128, 129, 6, 9, 's')
S.label(122, 7, 'FALL OF GROUND')
S.put(70, F0 - 1, 'g')
S.put(96, F0 - 1, 'g')
S.put(102, F0 - 1, 'j')
S.put(136, F0 - 1, 't')
S.put(142, F0 - 1, 'g')
S.put(146, F0 - 1, 'b')
# the cage: frames, its shaft up to the surface
S.fill(150, 150, 2, 9, 'F')
S.fill(154, 154, 2, 9, 'F')
S.fill(151, 153, 1, 5, '.')
S.label(152, 3, 'CAGE')

# firedamp's pipes, and the lights along the roads
for top, x0, x1 in GALLERIES[:5]:
    for x in range(x0 + 10, x1 - 3, 22):
        S.back(x, top, 'l')

S.datum(21, 38, 'PIT BOTTOM')
S.datum(61, 10, 'TOP ROAD')
# the old workings: worked out and sealed, an empty chamber in the rock, a brick stopping
# between it and the top road: the notes are here, and what's left behind
S.fill(3, 54, 2, 9, '.')
S.fill(55, 56, 6, 9, 'B')
S.label(61, 8, 'STOPPING')
S.label(28, 9, 'OLD WORKINGS (SEALED)')
S.put(50, 9, '+')
S.put(52, 9, 'j')
S.note(4, 3, "1. TIMBER PROPS|THEY HOLD THE ROOF|BETWEEN THE PILLARS.|FIRE OR A BLAST, AND|IT COMES DOWN.")
S.note(22, 3, "2. FIREDAMP|BROKEN PIPES LEAK GAS.|IT CHOKES, AND IT|GATHERS UNDER THE|ROOF. A FLAME LIGHTS IT.")
S.note(40, 3, "3. THE SUMP|FLOODED. THE LAMP IS|AT THE BOTTOM: DIVE,|OR WORK THE PUMP.")

S.write('levels/PACK2/LEVEL4.TXT', 204, """; Blueprint map pack 2, level 4: the coal mine, at 1:100. Made by tools/levelgen/pack2_level4.py,
; but it's a plain level file: edit it by hand as you like. Key as in TRAIN/LEVEL1.TXT, and:
;   I  a timber prop: a frame of wood (you walk through it; fire and blasts take it)
;   background: V a mine cart
""", 'COAL MINE', '1:100', '12 M', date='14.12.26', reach=(152, 9, 'THE CAGE'),
        item=(108, 44, 'SAFETY LAMP'), clock=360, fixed=True)
