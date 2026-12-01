#!/usr/bin/env python3
"""Checks level files for mistakes the game won't tell you about:

    tools/check_levels.py levels/LEVEL*.TXT

- a spawn (P, g, b, t) or fuel (j) with nothing to stand on right under it;
- furniture in the background layer with no floor under it (it falls apart at once).
"""
import sys
for path in sys.argv[1:]:
    rows = [l.rstrip('\r\n') for l in open(path) if not l.startswith(';')]
    grid = []
    for l in rows:
        if l.startswith('@BACK'): break
        if l.startswith('@'): continue
        grid.append(l)
    bad = 0
    for y, row in enumerate(grid):
        for x, ch in enumerate(row):
            if ch in 'Pgbtj':
                below = [grid[y + k][x] for k in range(1, 4) if y + k < len(grid)]
                if not any(c not in '.Pgbt' for c in below[:1]):
                    print(path, 'spawn', ch, 'at', x, y, 'has no floor right under it:', below); bad += 1
    print(path, len(grid), 'rows x', max(map(len, grid)), '- spawn problems:', bad)

# Furniture must stand on something solid (or it falls apart at once).
SOLID = set('#SsBWGDC|HAR<>*')
for path in sys.argv[1:]:
    rows = [l.rstrip('\r\n') for l in open(path) if not l.startswith(';')]
    if '@BACK' not in rows:
        continue
    i = rows.index('@BACK')
    m = [r for r in rows[:i] if not r.startswith('@')]
    b = rows[i + 1:]
    bad = 0
    for y, row in enumerate(b):
        for x, ch in enumerate(row):
            if ch in 'thdceab' and (y + 1 >= len(m) or m[y + 1][x] not in SOLID):
                print(path, 'furniture', ch, 'at', x, y, 'has no floor'); bad += 1
    print(path, '- furniture problems:', bad)
