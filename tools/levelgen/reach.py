#!/usr/bin/env python3
"""Where can you get to on foot? A rough check of a level, for designing one:

    tools/levelgen/reach.py levels/LEVEL9.TXT

From the start (P) it walks, falls and jumps (up to 4 tiles up and 4 along, or 6 along from
a low jump: the player's), and lists the pickups, enemies and the @REACH and @ITEM places it never stood
beside. Those need the jetpack (or something shot away first), which may be the point, but
then there should be fuel ('j') that can be reached first. It knows nothing of doors,
belts or what breaks (but doors and glass it takes as shot open), so it errs on the side of saying a thing can't be reached.
"""
import sys
from collections import deque

SOLID = set('#SsBWGDC|HAR<>*')
SHOT_THROUGH = set('DG|H')            # doors and glass: shot open, so they don't stop you


def load(path):
    head, grid = [], []
    for line in open(path):
        line = line.rstrip('\r\n')
        if line.startswith(';'):
            continue
        if line.startswith('@BACK'):
            break
        if line.startswith('@'):
            head.append(line)
        else:
            grid.append(line)
    return head, grid


def main(path):
    head, grid = load(path)
    h, w = len(grid), max(map(len, grid))
    grid = [row.ljust(w, '.') for row in grid]

    def solid(x, y):
        return x < 0 or y < 0 or x >= w or y >= h or grid[y][x] in SOLID

    def open_(x, y):
        return not solid(x, y) or grid[y][x] in SHOT_THROUGH

    def room(x, y):                     # a body (3 tiles high) fits with its feet in row y
        return open_(x, y) and open_(x, y - 1) and open_(x, y - 2)

    def stand(x, y):
        return room(x, y) and solid(x, y + 1)

    def land(x, y):                     # falling from row y in column x: where it lands
        while y < h - 1 and open_(x, y + 1) and not solid(x, y + 1):
            y += 1
        return (x, y) if stand(x, y) else None

    # Lower gravity (@GRAVITY), higher jumps: 4.5 tiles at 100, as high again at a quarter
    gravity = 100
    for line in head:
        if line.startswith('@GRAVITY'):
            gravity = max(1, int(line.split()[1]))
    jump = min(16, 4 * 100 // gravity)
    start = None
    for y, row in enumerate(grid):
        for x, ch in enumerate(row):
            if ch == 'P':
                start = (x, y)
    seen, todo = {start}, deque([start])
    while todo:
        x, y = todo.popleft()
        nxt = []
        for dx in (-1, 1):
            if room(x + dx, y):
                nxt.append((x + dx, y) if stand(x + dx, y) else land(x + dx, y))
        # jumps: up to 4 tiles up, then along up to 4 (6 from a low jump: a running jump
        # clears about 8), then down onto anything
        for up in range(1, jump + 1):
            if not room(x, y - up):
                break
            for dx in (-1, 1):
                for along in range(1, (7 if up <= 2 else 5) * 100 // gravity):
                    nx = x + dx * along
                    if not room(nx, y - up):
                        break
                    nxt.append((nx, y - up) if stand(nx, y - up) else land(nx, y - up))
        for p in nxt:
            if p and p not in seen:
                seen.add(p)
                todo.append(p)

    def near(x, y):                     # stood within a tile of (x, y) (its feet's row)
        return any((x + dx, y + dy) in seen for dx in (-1, 0, 1) for dy in (-1, 0, 1))

    missing = []
    for y, row in enumerate(grid):
        for x, ch in enumerate(row):
            if ch in 'gbtT23456+=j' and not near(x, y):
                missing.append('%s at %d,%d' % (ch, x, y))
    for line in head:
        parts = line.split()
        if parts[0] in ('@REACH', '@ITEM') and not near(int(parts[1]), int(parts[2])):
            missing.append('%s at %s,%s' % (' '.join(parts[3:]), parts[1], parts[2]))
    print('%s: %d places on foot; not reached on foot: %s'
          % (path, len(seen), ', '.join(missing) if missing else 'none'))


if __name__ == '__main__':
    for p in sys.argv[1:]:
        main(p)
