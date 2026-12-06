# What the generators of map pack 2 share: the levels at other scales (docs/levels.md,
# "Scales"). The tiles and the player are always the same size, so the scale says what you
# are: at 1:5 a 9 cm figure inside a PC, at 1:1000 an 18 m giant in a city. The ruler says
# the same: "@RULER 12 5 CM" is 12 pixels to 5 cm.
#
# Each levelN.py builds its map with Level (levels345.py) and writes it with write() below.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from levels345 import Level  # noqa: E402,F401


class Sheet:
    """A level's map, and the words on it, written out as a level file."""

    def __init__(self, w, h):
        self.L = Level(w, h)
        self.w, self.h = w, h
        self.labels, self.notes, self.datums, self.extra = [], [], [], []

    # the map
    def fill(self, x0, x1, y0, y1, ch):
        self.L.fill(x0, x1, y0, y1, ch)

    def put(self, x, y, ch):
        self.L.put(x, y, ch)

    def back(self, x, y, ch):
        self.L.back(x, y, ch)

    def back_fill(self, x0, x1, y0, y1, ch=':'):
        self.L.fill(x0, x1, y0, y1, ch, 'b')

    def box(self, x0, x1, y0, y1, ch):
        """The outline of a rectangle, a tile thick."""
        self.fill(x0, x1, y0, y0, ch)
        self.fill(x0, x1, y1, y1, ch)
        self.fill(x0, x0, y0, y1, ch)
        self.fill(x1, x1, y0, y1, ch)

    def at(self, x, y):
        return self.L.m[y][x]

    # the words
    def label(self, x, y, text):
        self.labels.append((x, y, text))

    def note(self, x, y, text, ax=0, ay=0):
        self.notes.append((x, y, ax, ay, text))

    def datum(self, x, y, text):
        self.datums.append((x, y, text))

    def line(self, text):
        """Any other header line, without its @: "LEAK 40 12 0"."""
        self.extra.append(text)

    def write(self, path, number, comment, title, scale, ruler, date='06.12.26', rev='B', **info):
        """path: levels/PACK2/LEVEL1.TXT; number: the drawing number, BP-201. info:
        reach=(x, y, NAME), item=(x, y, NAME), clock=secs, quota=percent, gravity=percent,
        vacuum=True, fixed=True."""
        head = comment
        head += '@TITLE %s\n@NUMBER BP-%03d\n@SHEET 1 OF 1\n@SCALE %s\n@RULER %s\n@REV %s\n@DATE %s\n' % (
            title, number, scale, ruler, rev, date)
        if 'reach' in info:
            head += '@REACH %d %d %s\n' % info['reach']
        if 'item' in info:
            head += '@ITEM %d %d %s\n' % info['item']
        for key in ('clock', 'quota', 'gravity'):
            if key in info:
                head += '@%s %d\n' % (key.upper(), info[key])
        if info.get('vacuum'):
            head += '@VACUUM\n'
        if info.get('fixed'):
            head += '@WEAPONS FIXED\n'
        for e in self.extra:
            head += '@%s\n' % e
        for x, y, t in self.labels:
            head += '@LABEL %d %d %s\n' % (x, y, t)
        for x, y, t in self.datums:
            head += '@DATUM %d %d %s\n' % (x, y, t)
        for x, y, ax, ay, t in self.notes:
            head += '@NOTE %d %d %d %d %s\n' % (x, y, ax, ay, t)
        self.L.write(path, head)
        with open(path, 'rb') as f:                     # the other levels' line ends: LF
            data = f.read().replace(b'\r\n', b'\n')
        with open(path, 'wb') as f:
            f.write(data)
        print(path)
