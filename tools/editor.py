#!/usr/bin/env python3
"""Builds the level editor's site: editor/ (the page), levels/ (every map pack, so the
existing levels can be opened), and data.js, made here from the game's own sources so the
editor's palette can't drift from the game:

  - the materials, their symbols, colours and hatching, from materials[] in src/world.c
  - the background drawings and furniture, from prop_kinds[] in src/prop.c
  - the weapons' names (for @WEAPONS ONLY), from weapons[] in src/weapon.c
  - the map packs, from levels/*/SET.TXT, and each level's title

    python3 tools/editor.py                 the site in build/editor
    python3 tools/editor.py --out site      somewhere else (the Pages workflow does this)
    python3 tools/editor.py --serve         and serve it on http://localhost:8000

The page fetches the levels, which a browser won't do from a file:// page: serve it.
"""
import argparse
import functools
import http.server
import json
import os
import re
import shutil
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))

# The EGA's 16 colours, as the game's C_ names (src/gfx.h) and dump2png.py have them.
COLOURS = ['BLACK', 'BLUE', 'GREEN', 'CYAN', 'RED', 'MAGENTA', 'BROWN', 'LGREY',
           'DGREY', 'LBLUE', 'LGREEN', 'LCYAN', 'LRED', 'LMAGENTA', 'YELLOW', 'WHITE']
RGB = ['#000000', '#0000aa', '#00aa00', '#00aaaa', '#aa0000', '#aa00aa', '#aa5500', '#aaaaaa',
       '#555555', '#5555ff', '#55ff55', '#55ffff', '#ff5555', '#ff55ff', '#ffff55', '#ffffff']

# What the map's other characters are (world_load in src/world.c: spawns, water and acid).
SPAWNS = [
    ('P', 'player start', 'WHITE'),
    ('g', 'grunt (pistol)', 'LCYAN'),
    ('b', 'brute (shotgun)', 'LMAGENTA'),
    ('t', 'trooper (machine gun, shield, grenades)', 'LCYAN'),
    ('T', 'the walker, a boss (one a level)', 'LRED'),
    ('2', 'weapon spot: shotgun', 'YELLOW'),
    ('3', 'weapon spot: machine gun', 'YELLOW'),
    ('4', 'weapon spot: rockets', 'YELLOW'),
    ('5', 'weapon spot: flamer', 'YELLOW'),
    ('6', 'weapon spot: grenades', 'YELLOW'),
    ('7', 'weapon spot: laser', 'YELLOW'),
    ('8', 'weapon spot: TNT', 'YELLOW'),
    ('+', 'health (35 HP)', 'LRED'),
    ('=', 'shield', 'LCYAN'),
    ('j', 'jetpack fuel', 'YELLOW'),
]
LIQUIDS = [('~', 'water (air full of it)', 'LCYAN'), ('%', 'acid (air full of it)', 'LGREEN')]
FILLS = [(':', 'inside: the back wall (on @VACUUM levels, where the air is)'),
         ('~', 'water')]


def c_char(lit):
    """A C character literal's body ('A', '\\\\', '\\1') as its character."""
    if lit.startswith('\\'):
        rest = lit[1:]
        if rest.isdigit():
            return chr(int(rest, 8))
        return {'\\': '\\', "'": "'", 'n': '\n', 't': '\t'}.get(rest, rest)
    return lit


def read(path):
    with open(os.path.join(ROOT, path), encoding='latin-1') as f:
        return f.read()


def materials():
    src = read('src/world.c')
    table = src[src.index('const Material materials[M_COUNT]'):]
    table = table[:table.index('\n};')]
    table = re.sub(r'/\*.*?\*/', '', table, flags=re.S)
    out = []
    for m in re.finditer(r'\{"([^"]*)",\s*\'((?:\\.|[^\'])+)\',\s*C_(\w+),\s*C_(\w+),'
                         r'([^{]*)\{([^}]*)\}\}', table):
        name, sym, colour, detail, nums, pattern = m.groups()
        flags = nums.split(',')[-2].strip()
        sym = c_char(sym)
        if ord(sym) < 32:
            continue                            # controls and gates: placed by @ lines
        bits = [int(b, 0) for b in pattern.split(',') if b.strip()]
        bits += [0] * (8 - len(bits))
        out.append({'symbol': sym, 'name': name, 'colour': RGB[COLOURS.index(colour)],
                    'detail': RGB[COLOURS.index(detail)], 'pattern': bits,
                    'solid': 'MF_SOLID' in flags, 'pane': 'MF_PANE' in flags,
                    'noedge': 'MF_NOEDGE' in flags})
    if len(out) < 10:
        sys.exit('editor.py: materials[] in src/world.c no longer reads as expected')
    return out


def props():
    src = read('src/prop.c')
    table = src[src.index('static const PropKind prop_kinds[]'):]
    table = table[:table.index('\n};')]
    out = []
    for m in re.finditer(r'\{"([^"]*)",\s*\'(.)\',\s*(\d),\s*(\d),\s*\d+,\s*\d,\s*\w+,\s*C_(\w+)',
                         table):
        name, sym, front, hang, ink = m.groups()
        out.append({'symbol': sym, 'name': name, 'furniture': front == '1',
                    'hangs': hang == '1', 'colour': RGB[COLOURS.index(ink)]})
    if len(out) < 10:
        sys.exit('editor.py: prop_kinds[] in src/prop.c no longer reads as expected')
    return out


def packs():
    out = []
    levels = os.path.join(ROOT, 'levels')
    for folder in sorted(os.listdir(levels)):
        path = os.path.join(levels, folder)
        if not os.path.isdir(path):
            continue
        name, order = folder, 1000
        set_file = os.path.join(path, 'SET.TXT')
        if os.path.exists(set_file):
            for line in open(set_file, encoding='latin-1'):
                if line.startswith('@SET '):
                    name = line[5:].strip()
                elif line.startswith('@ORDER '):
                    order = int(line[7:].strip())
        found = []
        for f in os.listdir(path):
            m = re.fullmatch(r'LEVEL(\d+)\.TXT', f)
            if m:
                title = ''
                for line in open(os.path.join(path, f), encoding='latin-1'):
                    if line.startswith('@TITLE '):
                        title = line[7:].strip()
                        break
                found.append((int(m.group(1)), f, title))
        found.sort()
        out.append({'folder': folder, 'name': name, 'order': order,
                    'levels': [{'file': f, 'number': n, 'title': t} for n, f, t in found]})
    out.sort(key=lambda p: (p['order'], p['folder']))
    return out


def weapons():
    src = read('src/weapon.c')
    table = src[src.index('const Weapon weapons[WEAPON_COUNT]'):]
    table = table[:table.index('\n};')]
    names = re.findall(r'^\s*\{"([^"]+)"', table, flags=re.M)
    if len(names) < 5:
        sys.exit('editor.py: weapons[] in src/weapon.c no longer reads as expected')
    return [n.upper() for n in names]


def version():
    m = re.search(r'BLUEPRINT_VERSION "([^"]+)"', read('src/version.h'))
    return m.group(1) if m else ''


def build(out):
    if os.path.exists(out):
        shutil.rmtree(out)
    shutil.copytree(os.path.join(ROOT, 'editor'), out)
    shutil.copytree(os.path.join(ROOT, 'levels'), os.path.join(out, 'levels'))
    data = {'version': version(), 'colours': dict(zip(COLOURS, RGB)),
            'materials': materials(), 'props': props(), 'packs': packs(),
            'weapons': weapons(),
            'spawns': [{'symbol': s, 'name': n, 'colour': RGB[COLOURS.index(c)]}
                       for s, n, c in SPAWNS],
            'liquids': [{'symbol': s, 'name': n, 'colour': RGB[COLOURS.index(c)]}
                        for s, n, c in LIQUIDS],
            'fills': [{'symbol': s, 'name': n} for s, n in FILLS]}
    with open(os.path.join(out, 'data.js'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('// Made by tools/editor.py from the game\'s sources: don\'t edit.\n')
        f.write('window.BLUEPRINT = ' + json.dumps(data, indent=1) + ';\n')
    n = sum(len(p['levels']) for p in data['packs'])
    print('%s: the editor, %d materials, %d drawings, %d levels in %d packs'
          % (out, len(data['materials']), len(data['props']), n, len(data['packs'])))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--out', default=os.path.join(ROOT, 'build', 'editor'))
    ap.add_argument('--serve', action='store_true', help='serve it on http://localhost:PORT')
    ap.add_argument('--port', type=int, default=8000)
    args = ap.parse_args()
    out = os.path.abspath(args.out)
    build(out)
    if args.serve:
        handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=out)
        print('http://localhost:%d/ (Ctrl+C to stop)' % args.port)
        http.server.ThreadingHTTPServer(('127.0.0.1', args.port), handler).serve_forever()


if __name__ == '__main__':
    main()
