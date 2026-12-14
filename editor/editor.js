/* Blueprint's level editor: a level file (docs/levels.md) as the game reads it (world_load
 * in src/world.c), drawn the way the game draws its tiles, edited, and written back.
 *
 * Its palette comes from data.js, which tools/editor.py makes from the game's own tables, so
 * the two can't drift apart. Plain script, no build step: the page is served as it is.
 *
 * The level is two layers of characters, each w by h: the map (tiles, enemies, pickups) and
 * the background after @BACK. Everything else in the file (comments and @ lines) is the
 * header, edited as text. Four canvases are stacked: the tiles (at the game's own 8 pixels a
 * tile, scaled up), the marks (what stands on a tile: spawns, drawings), the overlay (what
 * the @ lines place), and the cursor (the pointer, and a rectangle or line being dragged). */
'use strict';

const TILE = 8;
const MAX_W = 160, MAX_H = 64;              /* MAX_MAP_W, MAX_MAP_H (src/world.h) */
const MIN_W = 40, MIN_H = 25;               /* the screen, in tiles */
const AIR = '.';
const LIMITS = { spawns: 64, captions: 32, notes: 24, machines: 16, controls: 32 };
const HEADER_KEYS = ['TITLE', 'NUMBER', 'SHEET', 'SCALE', 'REV', 'DATE', 'LABEL', 'DATUM',
    'NOTE', 'WEAPONS', 'REACH', 'ITEM', 'PRESS', 'LEAK', 'FURNACE', 'TAP', 'DRAIN', 'LEVER',
    'BUTTON', 'PLATE', 'GATE', 'HATCH', 'BELT', 'CLOCK', 'RULER', 'GRAVITY', 'VACUUM', 'EDGES'];

/* ---- Reading and writing level files: pure, so node can test them too ---- */

/* A level file's text as {w, h, map, back, header, eol}, read as world_load reads it: ';'
 * and '@' lines anywhere are the header (kept in order), the rows before @BACK the map, the
 * rest the background. The map is as wide as its longest row; short rows are air. */
function parseLevel(text) {
    const eol = text.indexOf('\r\n') >= 0 ? '\r\n' : '\n';
    const lines = text.split(/\r?\n/);
    if (lines.length > 0 && lines[lines.length - 1] === '')
        lines.pop();                            /* the last line's end isn't another row */
    const header = [], mapRows = [], backRows = [];
    let inBack = false, hasBack = false;
    for (const line of lines) {
        if (line.startsWith(';'))
            header.push(line);
        else if (line.startsWith('@BACK'))
            inBack = hasBack = true;
        else if (line.startsWith('@'))
            header.push(line);
        else if (inBack)
            backRows.push(line);
        else if (mapRows.length < MAX_H)
            mapRows.push(line);
    }
    let w = 0;
    for (const row of mapRows)
        w = Math.max(w, Math.min(MAX_W, row.length));
    const h = mapRows.length;
    return {
        w, h, eol, hasBack, header: header.join('\n'),
        map: toGrid(mapRows, w, h), back: toGrid(backRows, w, h),
    };
}

function toGrid(rows, w, h) {
    const grid = new Array(w * h).fill(AIR);
    for (let y = 0; y < h && y < rows.length; y++)
        for (let x = 0; x < w && x < rows[y].length; x++)
            grid[y * w + x] = rows[y][x] === ' ' ? AIR : rows[y][x];
    return grid;
}

/* The level as a file: the header, the map, and the background after @BACK if it has
 * anything (or the file had one). Blank header lines would read as map rows, so they go;
 * a stray @BACK is the editor's to write. */
function serializeLevel(level, header) {
    const out = [];
    for (const line of header.split(/\r?\n/)) {
        if (line.trim() === '' || line.startsWith('@BACK'))
            continue;
        out.push(line.startsWith(';') || line.startsWith('@') ? line : '; ' + line);
    }
    const rows = grid => {
        for (let y = 0; y < level.h; y++)
            out.push(grid.slice(y * level.w, (y + 1) * level.w).join(''));
    };
    rows(level.map);
    if (level.hasBack || level.back.some(c => c !== AIR)) {
        out.push('@BACK');
        rows(level.back);
    }
    return out.join(level.eol) + level.eol;
}

/* The @ lines that put something on the map, read as read_info reads them. */
function parseHeader(text) {
    const info = { captions: [], notes: [], controls: [], machines: [], reach: null,
        item: null, unknown: [], loose: [], vacuum: false, openEdges: false, title: '' };
    const lines = text.split(/\r?\n/);
    lines.forEach((line, i) => {
        if (line.startsWith(';') || line.trim() === '')
            return;
        if (!line.startsWith('@')) {
            info.loose.push(i + 1);
            return;
        }
        const m = /^@(\S*)\s*(.*)$/.exec(line);
        const key = m[1], value = m[2].trim();
        const nums = value.split(/\s+/);
        const num = k => parseInt(nums[k], 10) || 0;
        const rest = k => nums.slice(k).join(' ');
        switch (key) {
            case 'TITLE': info.title = value; break;
            case 'LABEL': case 'DATUM':
                info.captions.push({ datum: key === 'DATUM', x: num(0), y: num(1), text: rest(2), line: i + 1 });
                break;
            case 'NOTE':
                info.notes.push({ x: num(0), y: num(1), ax: num(2), ay: num(3), text: rest(4), line: i + 1 });
                break;
            case 'REACH': case 'ITEM':
                info[key.toLowerCase()] = { x: num(0), y: num(1), text: rest(2), line: i + 1 };
                break;
            case 'PRESS': case 'LEAK': case 'FURNACE': case 'TAP': case 'DRAIN':
                info.machines.push({ kind: key, x: num(0), y: num(1), a: num(2), channel: nums[3] || '', line: i + 1 });
                break;
            case 'LEVER': case 'BUTTON': case 'PLATE': case 'GATE': case 'HATCH': case 'BELT':
                info.controls.push({ kind: key, x: num(0), y: num(1), n: Math.max(1, num(2)),
                    channel: nums[3] || '', label: rest(4), line: i + 1 });
                break;
            case 'VACUUM': info.vacuum = true; break;
            case 'EDGES': info.openEdges = value === 'OPEN'; break;
            default:
                if (HEADER_KEYS.indexOf(key) < 0)
                    info.unknown.push({ key, line: i + 1 });
        }
    });
    return info;
}

if (typeof module !== 'undefined')
    module.exports = { parseLevel, serializeLevel, parseHeader };

/* ---- The page ---- */

if (typeof document !== 'undefined')
    startEditor(window.BLUEPRINT);

function startEditor(B) {
    const $ = id => document.getElementById(id);
    const PAPER = B.colours.BLUE, LINE = B.colours.LBLUE, CYAN = B.colours.LCYAN;
    const WHITE = B.colours.WHITE, YELLOW = B.colours.YELLOW, RED = B.colours.LRED;
    const GREEN = B.colours.LGREEN;
    const ZOOMS = [1, 2, 3, 4];
    const STORE = 'blueprint-editor';

    const materials = new Map(B.materials.map(m => [m.symbol, m]));
    const spawns = new Map(B.spawns.map(s => [s.symbol, s]));
    const liquids = new Map(B.liquids.map(s => [s.symbol, s]));
    const props = new Map(B.props.map(p => [p.symbol, p]));
    const fills = new Map(B.fills.map(f => [f.symbol, f]));

    const canvases = { tiles: $('tiles'), marks: $('marks'), overlay: $('overlay'), cursor: $('cursor') };
    const ctx = {};
    for (const k in canvases)
        ctx[k] = canvases[k].getContext('2d');
    const headerBox = $('header');

    let level = null;                           /* {w, h, map, back, eol, hasBack} */
    let header = { captions: [], notes: [], controls: [], machines: [] };
    let fileName = '';
    let layer = 'map';
    let tool = 'pencil';
    let brush = { map: 'S', back: ':' };
    let zoom = 2;
    let hover = null;                           /* the tile under the pointer */
    let drag = null;                            /* a stroke being drawn */
    let undoStack = [], redoStack = [];
    let dirty = false;

    /* -- What a character is, on each layer -- */

    function describe(ch, onLayer) {
        if (onLayer === 'map') {
            if (materials.has(ch)) return { kind: 'material', name: materials.get(ch).name };
            if (spawns.has(ch)) return { kind: 'spawn', name: spawns.get(ch).name };
            if (liquids.has(ch)) return { kind: 'liquid', name: liquids.get(ch).name };
            return { kind: 'unknown', name: 'not a map character: read as air' };
        }
        if (ch === AIR) return { kind: 'air', name: 'nothing' };
        if (fills.has(ch)) return { kind: 'fill', name: fills.get(ch).name };
        if (props.has(ch)) {
            const p = props.get(ch);
            return { kind: 'prop', name: p.name + (p.furniture ? ' (furniture)' : '') };
        }
        return { kind: 'unknown', name: 'not a drawing: shows nothing' };
    }

    function solid(x, y) {                      /* off the map counts as solid, as in the game */
        if (x < 0 || y < 0 || x >= level.w || y >= level.h)
            return true;
        const m = materials.get(level.map[y * level.w + x]);
        return !!(m && m.solid);
    }

    /* -- Tile pictures: each material, by which of its sides face something not solid
     *    (make_tile_gfx and make_pane_gfx in src/world.c), in an atlas -- */

    const EDGE_UP = 1, EDGE_DOWN = 2, EDGE_LEFT = 4, EDGE_RIGHT = 8;
    const atlas = document.createElement('canvas');
    const atlasIndex = new Map();
    (function makeAtlas() {
        atlas.width = B.materials.length * TILE;
        atlas.height = 16 * TILE;
        const a = atlas.getContext('2d');
        B.materials.forEach((m, i) => {
            atlasIndex.set(m.symbol, i);
            /* A material drawn in the paper's own colour (frames, timber props) is drawn
             * in the game by other means: here, in its detail colour, so it shows. */
            const colour = m.colour === PAPER ? m.detail : m.colour;
            for (let e = 0; e < 16; e++) {
                const flat = (e & EDGE_UP) && (e & EDGE_DOWN) && !((e & EDGE_LEFT) && (e & EDGE_RIGHT));
                for (let row = 0; row < 8; row++)
                    for (let bit = 0; bit < 8; bit++) {
                        const mask = 0x80 >> bit;
                        let col = null;
                        if (m.pane) {
                            const across = flat ? row : bit;
                            if (m.pattern[0] & (0x80 >> across))
                                col = (across === 3 || across === 4) && m.detail !== m.colour ? m.detail : m.colour;
                        } else {
                            if (m.pattern[row] & mask)
                                col = colour;
                            const edge = ((e & EDGE_UP) && row === 0) || ((e & EDGE_DOWN) && row === 7)
                                || ((e & EDGE_LEFT) && bit === 0) || ((e & EDGE_RIGHT) && bit === 7);
                            if (edge && !m.noedge && m.symbol !== AIR)
                                col = m.detail;
                        }
                        if (col) {
                            a.fillStyle = col;
                            a.fillRect(i * TILE + bit, e * TILE + row, 1, 1);
                        }
                    }
            }
        });
    })();

    function edgesAt(x, y) {
        let e = 0;
        if (!solid(x, y - 1)) e |= EDGE_UP;
        if (!solid(x, y + 1)) e |= EDGE_DOWN;
        if (!solid(x - 1, y)) e |= EDGE_LEFT;
        if (!solid(x + 1, y)) e |= EDGE_RIGHT;
        return e;
    }

    /* -- Drawing -- */

    const showGrid = () => $('show-grid').checked;
    const showBack = () => $('show-back').checked || layer === 'back';
    const showOverlays = () => $('show-overlays').checked;

    function sizeCanvases() {
        const w = level.w * TILE, h = level.h * TILE;
        canvases.tiles.width = w;
        canvases.tiles.height = h;
        canvases.tiles.style.width = w * zoom + 'px';
        canvases.tiles.style.height = h * zoom + 'px';
        for (const k of ['marks', 'overlay', 'cursor']) {
            canvases[k].width = w * zoom;
            canvases[k].height = h * zoom;
        }
        $('zoom-label').textContent = '×' + zoom;
    }

    function drawAll() {
        sizeCanvases();
        for (let y = 0; y < level.h; y++)
            for (let x = 0; x < level.w; x++)
                drawTile(x, y);
        drawOverlay();
        drawCursor();
    }

    /* A tile and what stands on it, on the tiles and the marks. */
    function drawTile(x, y) {
        if (x < 0 || y < 0 || x >= level.w || y >= level.h)
            return;
        const t = ctx.tiles, i = y * level.w + x, px = x * TILE, py = y * TILE;
        const ch = level.map[i], bk = level.back[i];
        t.globalAlpha = 1;
        t.fillStyle = PAPER;
        t.fillRect(px, py, TILE, TILE);
        t.fillStyle = LINE;                     /* the paper's grid dot */
        t.fillRect(px, py, 1, 1);
        if (showBack() && !solid(x, y)) {
            t.globalAlpha = layer === 'back' ? 1 : 0.6;
            if (bk === ':') {                   /* a back wall: a light hatch */
                t.fillStyle = LINE;
                t.fillRect(px + 2, py + 6, 1, 1);
                t.fillRect(px + 6, py + 2, 1, 1);
                t.fillRect(px + 4, py + 4, 1, 1);
            } else if (bk === '~') {            /* the sea */
                t.fillStyle = CYAN;
                t.fillRect(px + 1, py + 4, 2, 1);
                t.fillRect(px + 3, py + 3, 2, 1);
                t.fillRect(px + 5, py + 4, 2, 1);
            }
        }
        t.globalAlpha = layer === 'back' ? 0.35 : 1;
        if (atlasIndex.has(ch) && ch !== AIR)
            t.drawImage(atlas, atlasIndex.get(ch) * TILE, edgesAt(x, y) * TILE, TILE, TILE, px, py, TILE, TILE);
        else if (liquids.has(ch)) {
            t.globalAlpha *= 0.45;
            t.fillStyle = liquids.get(ch).colour;
            t.fillRect(px, py, TILE, TILE);
        }
        t.globalAlpha = 1;
        drawMarks(x, y);
    }

    function drawMarks(x, y) {
        const m = ctx.marks, s = TILE * zoom, px = x * s, py = y * s;
        const i = y * level.w + x, ch = level.map[i], bk = level.back[i];
        m.clearRect(px, py, s, s);
        if (showGrid()) {
            m.fillStyle = 'rgba(85, 85, 255, 0.45)';
            m.fillRect(px, py, s, 1);
            m.fillRect(px, py, 1, s);
        }
        m.textAlign = 'center';
        m.textBaseline = 'middle';
        if (showBack() && bk !== AIR && !fills.has(bk)) {
            const p = props.get(bk);
            m.globalAlpha = layer === 'back' ? 1 : 0.55;
            m.font = (p && p.furniture ? 'bold ' : '') + Math.round(s * 0.8) + 'px monospace';
            m.fillStyle = p ? p.colour : RED;
            m.fillText(p ? bk : '?', px + s / 2, py + s / 2 + 1);
            m.globalAlpha = 1;
        }
        if (layer === 'back' && !spawns.has(ch))
            return;
        if (spawns.has(ch)) {
            const sp = spawns.get(ch);
            m.globalAlpha = layer === 'back' ? 0.4 : 1;
            m.fillStyle = PAPER;
            m.fillRect(px + 1, py + 1, s - 2, s - 2);
            m.strokeStyle = sp.colour;
            m.lineWidth = 1;
            m.strokeRect(px + 1.5, py + 1.5, s - 3, s - 3);
            m.font = 'bold ' + Math.round(s * 0.75) + 'px monospace';
            m.fillStyle = sp.colour;
            m.fillText(ch, px + s / 2, py + s / 2 + 1);
            m.globalAlpha = 1;
        } else if (!materials.has(ch) && !liquids.has(ch)) {
            m.font = 'bold ' + Math.round(s * 0.8) + 'px monospace';
            m.fillStyle = RED;
            m.fillText(ch === '\t' ? '→' : ch, px + s / 2, py + s / 2 + 1);
        }
    }

    function text(c, s, x, y, colour, align) {
        c.textAlign = align || 'left';
        c.textBaseline = 'top';
        c.fillStyle = colour;
        c.fillText(s, x, y);
    }

    /* What the @ lines place, in tile units scaled by the zoom: labels, levels, notes and
     * their leaders, the mission's places, controls and machines. */
    function drawOverlay() {
        const o = ctx.overlay;
        o.setTransform(1, 0, 0, 1, 0, 0);
        o.clearRect(0, 0, canvases.overlay.width, canvases.overlay.height);
        if (!showOverlays())
            return;
        o.setTransform(zoom, 0, 0, zoom, 0, 0);
        o.lineWidth = 1 / zoom;
        o.font = '6px monospace';
        const backing = (x, y, w, h) => {
            o.fillStyle = 'rgba(0, 0, 170, 0.85)';
            o.fillRect(x, y, w, h);
        };
        let base = -1;
        for (const c of header.captions)
            if (c.datum && c.y > base)
                base = c.y;
        for (const c of header.captions) {
            if (!c.datum) {
                const w = o.measureText(c.text).width;
                const x = c.x * TILE + TILE / 2 - w / 2, y = c.y * TILE + 1;
                backing(x - 2, y - 1, w + 3, 8);
                text(o, c.text, x, y, LINE);
                continue;
            }
            const s = c.text + ' (' + (base - c.y) + ' tiles up)';
            const w = o.measureText(s).width, x = c.x * TILE, y = c.y * TILE;
            o.fillStyle = LINE;
            o.fillRect(x, y, w + 12, 1 / zoom * 2);
            o.beginPath();
            o.moveTo(x + 1, y - 3);
            o.lineTo(x + 8, y - 3);
            o.lineTo(x + 4.5, y);
            o.closePath();
            o.fill();
            backing(x + 10, y - 8, w + 1, 7);
            text(o, s, x + 11, y - 7.5, LINE);
        }
        for (const n of header.notes) {
            const lines = n.text.split('|');
            let w = 0;
            for (const l of lines)
                w = Math.max(w, o.measureText(l).width);
            const x = n.x * TILE, y = n.y * TILE, h = lines.length * 7;
            if (n.ax !== 0) {
                const ex = n.ax * TILE + TILE / 2, ey = n.ay * TILE + TILE / 2;
                const sx = Math.min(Math.max(ex, x - 2), x + w), sy = Math.min(Math.max(ey, y - 2), y + h - 1);
                if (sx !== ex || sy !== ey) {
                    o.strokeStyle = LINE;
                    o.beginPath();
                    o.moveTo(sx, sy);
                    o.lineTo(ex, ey);
                    o.stroke();
                    o.fillStyle = LINE;
                    o.fillRect(ex - 1, ey - 1, 3, 3);
                }
            }
            backing(x - 2, y - 2, w + 3, h + 1);
            lines.forEach((l, j) => text(o, l, x, y + j * 7, j === 0 ? WHITE : CYAN));
        }
        for (const [what, colour] of [['reach', GREEN], ['item', YELLOW]]) {
            const r = header[what];
            if (!r)
                continue;
            const cx = r.x * TILE + TILE / 2, cy = r.y * TILE + TILE / 2;
            o.strokeStyle = colour;
            o.lineWidth = 2 / zoom;
            o.beginPath();
            o.moveTo(cx, cy - 6); o.lineTo(cx + 6, cy); o.lineTo(cx, cy + 6); o.lineTo(cx - 6, cy);
            o.closePath();
            o.stroke();
            o.lineWidth = 1 / zoom;
            const s = (what === 'reach' ? 'REACH ' : 'ITEM ') + r.text;
            const w = o.measureText(s).width;
            backing(cx - w / 2 - 1, cy + 8, w + 2, 7);
            text(o, s, cx, cy + 8.5, colour, 'center');
        }
        o.setLineDash([2, 1]);
        for (const c of header.controls) {
            const across = c.kind === 'HATCH' || c.kind === 'PLATE' || c.kind === 'BELT';
            const down = c.kind === 'GATE';
            const w = (across ? c.n : 1) * TILE, h = (down ? c.n : 1) * TILE;
            const x = c.x * TILE, y = c.y * TILE;
            o.strokeStyle = YELLOW;
            o.strokeRect(x + 0.5, y + 0.5, w - 1, h - 1);
            const s = c.kind + ' ' + c.channel + (c.label ? ' ' + c.label : '');
            const tw = o.measureText(s).width;
            const ty = c.kind === 'PLATE' ? y - 8 : y + h + 1;
            backing(x + w / 2 - tw / 2 - 1, ty - 0.5, tw + 2, 7);
            text(o, s, x + w / 2, ty, YELLOW, 'center');
        }
        for (const m of header.machines) {
            const x = m.x * TILE, y = m.y * TILE;
            o.strokeStyle = RED;
            o.strokeRect(x + 0.5, y + 0.5, TILE - 1, TILE - 1);
            const s = m.kind + (m.channel ? ' ' + m.channel : '');
            const tw = o.measureText(s).width;
            backing(x + TILE / 2 - tw / 2 - 1, y - 8.5, tw + 2, 7);
            text(o, s, x + TILE / 2, y - 8, RED, 'center');
        }
        o.setLineDash([]);
    }

    /* The pointer's tile, and a rectangle or line being dragged. */
    function drawCursor() {
        const c = ctx.cursor;
        c.setTransform(1, 0, 0, 1, 0, 0);
        c.clearRect(0, 0, canvases.cursor.width, canvases.cursor.height);
        c.setTransform(zoom, 0, 0, zoom, 0, 0);
        c.lineWidth = 1 / zoom;
        if (drag && (drag.tool === 'rect' || drag.tool === 'line') && drag.end) {
            c.fillStyle = 'rgba(255, 255, 85, 0.45)';
            for (const [x, y] of shapeCells(drag.tool, drag.start, drag.end))
                c.fillRect(x * TILE, y * TILE, TILE, TILE);
        }
        if (hover) {
            c.strokeStyle = WHITE;
            c.strokeRect(hover.x * TILE + 0.5 / zoom, hover.y * TILE + 0.5 / zoom, TILE - 1 / zoom, TILE - 1 / zoom);
        }
    }

    /* -- Editing: every change is a list of cells, before and after, so it can be undone -- */

    function grid(onLayer) {
        return onLayer === 'map' ? level.map : level.back;
    }

    /* A stroke's changes, collected as it goes: cell index to [before, after]. */
    function setCell(stroke, x, y, ch) {
        if (x < 0 || y < 0 || x >= level.w || y >= level.h)
            return;
        const g = grid(stroke.layer), i = y * level.w + x;
        if (g[i] === ch)
            return;
        if (!stroke.cells.has(i))
            stroke.cells.set(i, [g[i], ch]);
        else
            stroke.cells.get(i)[1] = ch;
        g[i] = ch;
        redrawAround(x, y, stroke.layer);
    }

    function redrawAround(x, y, onLayer) {
        drawTile(x, y);
        if (onLayer === 'map') {                /* the neighbours' outlines change too */
            drawTile(x - 1, y);
            drawTile(x + 1, y);
            drawTile(x, y - 1);
            drawTile(x, y + 1);
        }
    }

    function commit(stroke) {
        if (stroke.cells.size === 0)
            return;
        undoStack.push(stroke);
        if (undoStack.length > 500)
            undoStack.shift();
        redoStack = [];
        changed();
    }

    function applyCells(stroke, which) {        /* which: 0 before, 1 after */
        const g = grid(stroke.layer);
        for (const [i, pair] of stroke.cells) {
            g[i] = pair[which];
            redrawAround(i % level.w, Math.floor(i / level.w), stroke.layer);
        }
    }

    /* Changes to the whole level (new, open, resize) are undone by a copy of it. */
    function snapshot() {
        return { level: copyLevel(level), header: headerBox.value, fileName };
    }

    function copyLevel(l) {
        return { w: l.w, h: l.h, eol: l.eol, hasBack: l.hasBack, map: l.map.slice(), back: l.back.slice() };
    }

    function restore(s) {
        level = copyLevel(s.level);
        headerBox.value = s.header;
        fileName = s.fileName;
        headerChanged(false);
        drawAll();
    }

    function replaceLevel(newLevel, newHeader, newName, undoable) {
        const before = level ? snapshot() : null;
        level = newLevel;
        headerBox.value = newHeader;
        fileName = newName;
        if (undoable && before) {
            undoStack.push({ snapshot: true, before, after: snapshot() });
            redoStack = [];
        } else if (!undoable) {
            undoStack = [];
            redoStack = [];
        }
        headerChanged(false);
        drawAll();
    }

    function undo() {
        const s = undoStack.pop();
        if (!s)
            return;
        if (s.snapshot)
            restore(s.before);
        else
            applyCells(s, 0);
        redoStack.push(s);
        changed();
    }

    function redo() {
        const s = redoStack.pop();
        if (!s)
            return;
        if (s.snapshot)
            restore(s.after);
        else
            applyCells(s, 1);
        undoStack.push(s);
        changed();
    }

    /* The cells of a line (Bresenham's) or of a filled rectangle. */
    function shapeCells(kind, a, b) {
        const cells = [];
        if (kind === 'rect') {
            for (let y = Math.min(a.y, b.y); y <= Math.max(a.y, b.y); y++)
                for (let x = Math.min(a.x, b.x); x <= Math.max(a.x, b.x); x++)
                    cells.push([x, y]);
            return cells;
        }
        let x = a.x, y = a.y;
        const dx = Math.abs(b.x - x), dy = -Math.abs(b.y - y);
        const sx = x < b.x ? 1 : -1, sy = y < b.y ? 1 : -1;
        let err = dx + dy;
        for (;;) {
            cells.push([x, y]);
            if (x === b.x && y === b.y)
                break;
            const e2 = 2 * err;
            if (e2 >= dy) { err += dy; x += sx; }
            if (e2 <= dx) { err += dx; y += sy; }
        }
        return cells;
    }

    /* Everything joined to (x, y) through its four sides that's the same character. */
    function floodFill(stroke, x, y, ch) {
        const g = grid(stroke.layer), w = level.w, h = level.h;
        const from = g[y * w + x];
        if (from === ch)
            return;
        const seen = new Uint8Array(w * h);
        const todo = [y * w + x];
        seen[y * w + x] = 1;
        while (todo.length) {
            const i = todo.pop(), cx = i % w, cy = (i - cx) / w;
            setCell(stroke, cx, cy, ch);
            for (const [nx, ny] of [[cx - 1, cy], [cx + 1, cy], [cx, cy - 1], [cx, cy + 1]]) {
                if (nx < 0 || ny < 0 || nx >= w || ny >= h)
                    continue;
                const j = ny * w + nx;
                if (!seen[j] && g[j] === from) {
                    seen[j] = 1;
                    todo.push(j);
                }
            }
        }
    }

    /* -- The pointer -- */

    function tileAt(ev) {
        const r = canvases.cursor.getBoundingClientRect();
        const x = Math.floor((ev.clientX - r.left) / (TILE * zoom));
        const y = Math.floor((ev.clientY - r.top) / (TILE * zoom));
        return x >= 0 && y >= 0 && x < level.w && y < level.h ? { x, y } : null;
    }

    function pick(t) {
        setBrush(grid(layer)[t.y * level.w + t.x]);
    }

    canvases.cursor.addEventListener('contextmenu', ev => ev.preventDefault());

    canvases.cursor.addEventListener('pointerdown', ev => {
        const t = tileAt(ev);
        if (!t || (ev.button !== 0 && ev.button !== 2))
            return;
        canvases.cursor.focus();
        if (ev.altKey || tool === 'pick') {
            pick(t);
            return;
        }
        canvases.cursor.setPointerCapture(ev.pointerId);
        const ch = ev.button === 2 ? AIR : brush[layer];
        drag = { tool, ch, start: t, end: t, last: t, stroke: { layer, cells: new Map() } };
        if (tool === 'pencil')
            setCell(drag.stroke, t.x, t.y, ch);
        else if (tool === 'fill') {
            floodFill(drag.stroke, t.x, t.y, ch);
            commit(drag.stroke);
            drag = null;
        }
        drawCursor();
    });

    canvases.cursor.addEventListener('pointermove', ev => {
        const t = tileAt(ev);
        if (t && (!hover || t.x !== hover.x || t.y !== hover.y)) {
            hover = t;
            showStatus();
            if (drag && drag.tool === 'pencil') {   /* a line from the last tile: no gaps */
                for (const [x, y] of shapeCells('line', drag.last, t))
                    setCell(drag.stroke, x, y, drag.ch);
                drag.last = t;
            } else if (drag)
                drag.end = t;
            drawCursor();
        }
    });

    function endDrag() {
        if (!drag)
            return;
        if (drag.tool === 'rect' || drag.tool === 'line')
            for (const [x, y] of shapeCells(drag.tool, drag.start, drag.end))
                setCell(drag.stroke, x, y, drag.ch);
        commit(drag.stroke);
        drag = null;
        drawCursor();
    }

    canvases.cursor.addEventListener('pointerup', endDrag);
    canvases.cursor.addEventListener('pointercancel', endDrag);
    canvases.cursor.addEventListener('pointerleave', () => {
        if (!drag) {
            hover = null;
            showStatus();
            drawCursor();
        }
    });

    $('sheet').addEventListener('wheel', ev => {
        if (!ev.ctrlKey)
            return;
        ev.preventDefault();
        setZoom(zoom + (ev.deltaY < 0 ? 1 : -1));
    }, { passive: false });

    /* -- The palette -- */

    function swatchPicture(ch, onLayer) {
        const c = document.createElement('canvas');
        c.width = c.height = 24;
        const g = c.getContext('2d');
        g.imageSmoothingEnabled = false;
        g.fillStyle = PAPER;
        g.fillRect(0, 0, 24, 24);
        g.textAlign = 'center';
        g.textBaseline = 'middle';
        if (onLayer === 'map' && atlasIndex.has(ch)) {
            g.drawImage(atlas, atlasIndex.get(ch) * TILE, 15 * TILE, TILE, TILE, 0, 0, 24, 24);
        } else if (liquids.has(ch)) {
            g.globalAlpha = 0.45;
            g.fillStyle = liquids.get(ch).colour;
            g.fillRect(0, 0, 24, 24);
        } else if (spawns.has(ch)) {
            g.strokeStyle = g.fillStyle = spawns.get(ch).colour;
            g.strokeRect(1.5, 1.5, 21, 21);
            g.font = 'bold 16px monospace';
            g.fillText(ch, 12, 13);
        } else if (ch === ':') {
            g.fillStyle = LINE;
            for (let y = 0; y < 3; y++)
                for (let x = 0; x < 3; x++)
                    g.fillRect(x * 8 + 2 + (y % 2) * 4, y * 8 + 2, 2, 2);
        } else if (ch === '~') {
            g.fillStyle = CYAN;
            g.fillRect(2, 12, 6, 2); g.fillRect(8, 10, 6, 2); g.fillRect(14, 12, 6, 2);
        } else if (props.has(ch)) {
            g.fillStyle = props.get(ch).colour;
            g.font = (props.get(ch).furniture ? 'bold ' : '') + '16px monospace';
            g.fillText(ch, 12, 13);
        }
        return c;
    }

    function buildPalette() {
        const box = $('palette');
        box.textContent = '';
        const section = (title, items) => {
            const h = document.createElement('h2');
            h.textContent = title;
            box.appendChild(h);
            for (const it of items) {
                const b = document.createElement('button');
                b.className = 'swatch';
                b.dataset.symbol = it.symbol;
                b.title = (it.symbol === ' ' ? 'space' : it.symbol) + '  ' + it.name;
                b.appendChild(swatchPicture(it.symbol, layer));
                const sym = document.createElement('span');
                sym.className = 'sym';
                sym.textContent = it.symbol;
                const name = document.createElement('span');
                name.className = 'name';
                name.textContent = it.name;
                b.append(sym, name);
                b.addEventListener('click', () => setBrush(it.symbol));
                box.appendChild(b);
            }
        };
        if (layer === 'map') {
            section('Materials', B.materials);
            section('Liquids', B.liquids);
            section('Enemies and pickups', B.spawns);
        } else {
            section('Fills', [{ symbol: AIR, name: 'nothing' }].concat(B.fills));
            section('Drawings', B.props.filter(p => !p.furniture));
            section('Furniture (in front)', B.props.filter(p => p.furniture));
        }
        markBrush();
    }

    function markBrush() {
        for (const b of document.querySelectorAll('.swatch'))
            b.classList.toggle('active', b.dataset.symbol === brush[layer]);
        const d = describe(brush[layer], layer);
        $('status-brush').textContent = 'Brush: ' + brush[layer] + '  ' + d.name;
    }

    function setBrush(ch) {
        if (describe(ch, layer).kind === 'unknown')
            return;
        brush[layer] = ch;
        if (tool === 'pick')
            setTool('pencil');
        markBrush();
    }

    /* -- Controls -- */

    function setLayer(l) {
        layer = l;
        for (const b of document.querySelectorAll('.layer'))
            b.classList.toggle('active', b.dataset.layer === l);
        buildPalette();
        drawAll();
        showStatus();
    }

    function setTool(t) {
        tool = t;
        for (const b of document.querySelectorAll('.tool'))
            b.classList.toggle('active', b.dataset.tool === t);
    }

    function setZoom(z) {
        z = Math.max(ZOOMS[0], Math.min(ZOOMS[ZOOMS.length - 1], z));
        if (z === zoom)
            return;
        zoom = z;
        drawAll();
    }

    for (const b of document.querySelectorAll('.layer'))
        b.addEventListener('click', () => setLayer(b.dataset.layer));
    for (const b of document.querySelectorAll('.tool'))
        b.addEventListener('click', () => setTool(b.dataset.tool));
    $('btn-undo').addEventListener('click', undo);
    $('btn-redo').addEventListener('click', redo);
    $('btn-zoom-in').addEventListener('click', () => setZoom(zoom + 1));
    $('btn-zoom-out').addEventListener('click', () => setZoom(zoom - 1));
    $('show-grid').addEventListener('change', drawAll);
    $('show-back').addEventListener('change', drawAll);
    $('show-overlays').addEventListener('change', drawOverlay);

    document.addEventListener('keydown', ev => {
        const typing = ev.target === headerBox || ev.target.tagName === 'INPUT' || ev.target.tagName === 'SELECT';
        const key = ev.key.toLowerCase();
        if ((ev.ctrlKey || ev.metaKey) && key === 's') {
            ev.preventDefault();
            save();
            return;
        }
        if (typing)
            return;
        if ((ev.ctrlKey || ev.metaKey) && (key === 'z' || key === 'y')) {
            ev.preventDefault();
            if (key === 'y' || ev.shiftKey)
                redo();
            else
                undo();
        } else if (ev.key === 'Tab' && !ev.ctrlKey && !ev.altKey) {
            ev.preventDefault();
            setLayer(layer === 'map' ? 'back' : 'map');
        } else if (ev.key.length === 1 && !ev.ctrlKey && !ev.metaKey && !ev.altKey) {
            if (describe(ev.key, layer).kind !== 'unknown') {
                ev.preventDefault();
                setBrush(ev.key);
            }
        }
    });

    /* -- The header, the checks and the status line -- */

    let headerTimer = 0;
    headerBox.addEventListener('input', () => {
        clearTimeout(headerTimer);
        headerTimer = setTimeout(() => headerChanged(true), 200);
    });

    function headerChanged(edited) {
        header = parseHeader(headerBox.value);
        drawOverlay();
        if (edited)
            changed();
        else
            check();
    }

    function changed() {
        dirty = true;
        check();
        autosave();
    }

    function check() {
        const out = [];
        const say = (cls, s) => out.push([cls, s]);
        const { w, h, map, back } = level;
        say(w >= MIN_W && w <= MAX_W && h >= MIN_H && h <= MAX_H ? 'ok' : 'bad',
            w + ' by ' + h + ' tiles (from ' + MIN_W + ' by ' + MIN_H + ' to ' + MAX_W + ' by ' + MAX_H + ')');
        const count = {};
        let nSpawns = 0;
        const strangeMap = new Set(), strangeBack = new Set();
        for (let i = 0; i < map.length; i++) {
            const ch = map[i];
            count[ch] = (count[ch] || 0) + 1;
            if (spawns.has(ch))
                nSpawns++;
            else if (!materials.has(ch) && !liquids.has(ch))
                strangeMap.add(ch);
            if (back[i] !== AIR && !fills.has(back[i]) && !props.has(back[i]))
                strangeBack.add(back[i]);
        }
        const p = count.P || 0;
        say(p === 1 ? 'ok' : 'bad', p === 1 ? 'One player start (P)' : p + ' player starts (P): there must be one');
        if ((count.T || 0) > 1)
            say('warn', (count.T) + ' walkers (T): one a level');
        say(nSpawns <= LIMITS.spawns ? 'ok' : 'bad',
            nSpawns + ' enemies and pickups (at most ' + LIMITS.spawns + ': the rest are left out)');
        const enemies = (count.g || 0) + (count.b || 0) + (count.t || 0) + (count.T || 0);
        say('info', enemies + ' enemies: ' + (count.g || 0) + ' grunts, ' + (count.b || 0) + ' brutes, '
            + (count.t || 0) + ' troopers' + (count.T ? ', the walker' : ''));
        if (strangeMap.size)
            say('warn', 'Map characters the game reads as air: ' + [...strangeMap].map(c => JSON.stringify(c)).join(' '));
        if (strangeBack.size)
            say('warn', 'Background characters that draw nothing: ' + [...strangeBack].map(c => JSON.stringify(c)).join(' '));
        const limit = (n, max, what) => {
            if (n > max)
                say('bad', n + ' ' + what + ' (at most ' + max + ': the rest are left out)');
        };
        limit(header.captions.length, LIMITS.captions, 'labels and datums');
        limit(header.notes.length, LIMITS.notes, 'notes');
        limit(header.machines.length, LIMITS.machines, 'machines');
        limit(header.controls.length, LIMITS.controls, 'controls');
        if (!header.title)
            say('warn', 'No @TITLE');
        for (const u of header.unknown)
            say('warn', 'Header line ' + u.line + ': the game doesn\'t know @' + u.key);
        for (const n of header.loose)
            say('warn', 'Header line ' + n + ' is neither a comment nor an @ line: it\'s saved as a comment');
        for (const what of ['reach', 'item']) {
            const r = header[what];
            if (!r)
                continue;
            if (r.x <= 0 || r.y <= 0 || r.x >= w || r.y >= h)
                say('bad', '@' + what.toUpperCase() + ' (line ' + r.line + ') is off the map');
            else if (solid(r.x, r.y))
                say('warn', '@' + what.toUpperCase() + ' (line ' + r.line + ') is inside something solid');
        }
        const off = [];
        for (const list of [header.captions, header.notes, header.controls, header.machines])
            for (const it of list)
                if (it.x < 0 || it.y < 0 || it.x >= w || it.y >= h)
                    off.push(it.line);
        if (off.length)
            say('warn', 'Off the map: header line' + (off.length > 1 ? 's ' : ' ') + off.join(', '));
        let border = true;
        for (let x = 0; x < w; x++)
            border = border && solid(x, 0) && solid(x, h - 1);
        for (let y = 0; y < h; y++)
            border = border && solid(0, y) && solid(w - 1, y);
        if (header.openEdges)
            say('info', '@EDGES OPEN: the game clears the outermost tiles, and what falls past them is lost');
        else if (!border)
            say('info', 'The edges aren\'t all solid here: the game makes them bedrock');
        const list = $('checks');
        list.textContent = '';
        for (const [cls, s] of out) {
            const li = document.createElement('li');
            li.className = cls;
            li.textContent = s;
            list.appendChild(li);
        }
        $('size-w').value = w;
        $('size-h').value = h;
        $('file-name').textContent = (fileName || 'untitled') + (dirty ? ' *' : '');
        $('btn-undo').disabled = undoStack.length === 0;
        $('btn-redo').disabled = redoStack.length === 0;
        showStatus();
    }

    function showStatus() {
        if (!hover) {
            $('status-pos').textContent = level ? level.w + ' × ' + level.h : '';
            $('status-under').textContent = '';
            return;
        }
        const i = hover.y * level.w + hover.x;
        const m = level.map[i], b = level.back[i];
        $('status-pos').textContent = 'x ' + hover.x + '  y ' + hover.y;
        $('status-under').textContent = 'map ' + JSON.stringify(m) + ' ' + describe(m, 'map').name
            + '   ·   back ' + JSON.stringify(b) + ' ' + describe(b, 'back').name;
    }

    /* -- Files: the game's levels, your own, saving, and a copy kept in the browser -- */

    function loadText(text, name, undoable) {
        const l = parseLevel(text);
        if (l.w === 0 || l.h === 0) {
            alert('That file has no map rows: is it a level?');
            return;
        }
        replaceLevel(l, l.header, name, undoable);
        dirty = false;
        check();
        autosave();
    }

    function blankLevel(w, h) {
        const l = { w, h, eol: '\r\n', hasBack: false, map: new Array(w * h).fill(AIR), back: new Array(w * h).fill(AIR) };
        for (let x = 0; x < w; x++)
            l.map[x] = l.map[(h - 1) * w + x] = '#';
        for (let y = 0; y < h; y++)
            l.map[y * w] = l.map[y * w + w - 1] = '#';
        l.map[(h - 3) * w + 3] = 'P';
        return l;
    }

    const NEW_HEADER = [
        '; A level for Blueprint: see docs/levels.md for what each character and @ line does.',
        '@TITLE UNTITLED',
        '@NUMBER 1',
        '@SHEET 1 OF 1',
        '@SCALE 1:50',
        '@REV A',
        '@DATE ' + new Date().toISOString().slice(0, 10),
        '@RULER 12 M',
    ].join('\n');

    function confirmDiscard() {
        return !dirty || confirm('Your changes to ' + (fileName || 'this level') + ' aren\'t saved. Go on?');
    }

    async function openFromSite(path) {
        try {
            const r = await fetch('levels/' + path, { cache: 'no-cache' });
            if (!r.ok)
                throw new Error(r.status + ' ' + r.statusText);
            loadText(await r.text(), path.split('/').pop(), true);
        } catch (e) {
            alert('Couldn\'t load levels/' + path + ': ' + e.message
                + (location.protocol === 'file:' ? '\n\nThe page has to be served: python tools/editor.py --serve' : ''));
        }
    }

    function openFile(file) {
        if (!confirmDiscard())
            return;
        const reader = new FileReader();
        reader.onload = () => loadText(reader.result, file.name, true);
        reader.readAsText(file, 'windows-1252');
    }

    function levelText() {
        return serializeLevel(level, headerBox.value);
    }

    function save() {
        const blob = new Blob([levelText()], { type: 'text/plain' });
        const a = document.createElement('a');
        a.href = URL.createObjectURL(blob);
        a.download = fileName || 'LEVEL.TXT';
        document.body.appendChild(a);
        a.click();
        a.remove();
        setTimeout(() => URL.revokeObjectURL(a.href), 1000);
        dirty = false;
        check();
        autosave();
    }

    let saveTimer = 0;
    function autosave() {
        clearTimeout(saveTimer);
        saveTimer = setTimeout(() => {
            try {
                localStorage.setItem(STORE, JSON.stringify({ text: levelText(), fileName, dirty }));
            } catch (e) { /* private browsing, or full: no copy kept */ }
        }, 300);
    }

    const list = $('level-list');
    (function fillLevelList() {
        const first = document.createElement('option');
        first.value = '';
        first.textContent = '— a level of the game —';
        list.appendChild(first);
        for (const p of B.packs) {
            const g = document.createElement('optgroup');
            g.label = p.name;
            for (const l of p.levels) {
                const o = document.createElement('option');
                o.value = p.folder + '/' + l.file;
                o.textContent = l.number + '  ' + (l.title || l.file);
                g.appendChild(o);
            }
            list.appendChild(g);
        }
    })();

    list.addEventListener('change', () => {
        const path = list.value;
        list.value = '';
        if (path && confirmDiscard())
            openFromSite(path);
    });
    $('btn-new').addEventListener('click', () => {
        if (confirmDiscard()) {
            replaceLevel(blankLevel(60, 30), NEW_HEADER, 'LEVEL.TXT', true);
            dirty = false;
            changed();
        }
    });
    $('btn-open').addEventListener('click', () => $('file-input').click());
    $('file-input').addEventListener('change', ev => {
        if (ev.target.files[0])
            openFile(ev.target.files[0]);
        ev.target.value = '';
    });
    $('btn-save').addEventListener('click', save);
    $('btn-copy').addEventListener('click', async () => {
        try {
            await navigator.clipboard.writeText(levelText());
            $('btn-copy').textContent = 'Copied';
        } catch (e) {
            $('btn-copy').textContent = 'Couldn\'t copy';
        }
        setTimeout(() => { $('btn-copy').textContent = 'Copy text'; }, 1500);
    });
    $('btn-resize').addEventListener('click', () => {
        const w = Math.max(MIN_W, Math.min(MAX_W, parseInt($('size-w').value, 10) || level.w));
        const h = Math.max(MIN_H, Math.min(MAX_H, parseInt($('size-h').value, 10) || level.h));
        if (w === level.w && h === level.h)
            return;
        const l = { w, h, eol: level.eol, hasBack: level.hasBack,
            map: new Array(w * h).fill(AIR), back: new Array(w * h).fill(AIR) };
        for (let y = 0; y < Math.min(h, level.h); y++)
            for (let x = 0; x < Math.min(w, level.w); x++) {
                l.map[y * w + x] = level.map[y * level.w + x];
                l.back[y * w + x] = level.back[y * level.w + x];
            }
        replaceLevel(l, headerBox.value, fileName, true);
        changed();
    });

    const sheet = $('sheet');
    sheet.addEventListener('dragover', ev => {
        ev.preventDefault();
        sheet.classList.add('dragging');
    });
    sheet.addEventListener('dragleave', ev => {
        if (ev.target === sheet || ev.target.id === 'drop-hint')
            sheet.classList.remove('dragging');
    });
    sheet.addEventListener('drop', ev => {
        ev.preventDefault();
        sheet.classList.remove('dragging');
        if (ev.dataTransfer.files[0])
            openFile(ev.dataTransfer.files[0]);
    });

    $('status-version').textContent = 'for Blueprint ' + B.version;

    /* Start with the level the link names (?level=PACK2/LEVEL5.TXT), or what was being
     * edited last time, or the game's first level. */
    buildPalette();
    let kept = null;
    try {
        kept = JSON.parse(localStorage.getItem(STORE) || 'null');
    } catch (e) { /* nothing kept */ }
    const asked = new URLSearchParams(location.search).get('level');
    if (asked && /^[A-Za-z0-9_]+\/[A-Za-z0-9_]+\.TXT$/i.test(asked)) {
        replaceLevel(blankLevel(60, 30), NEW_HEADER, 'LEVEL.TXT', false);
        if (!kept || !kept.dirty || confirm('Open ' + asked + ' in place of your unsaved ' + (kept.fileName || 'level') + '?'))
            openFromSite(asked).then(() => { undoStack = []; check(); });
        else
            loadText(kept.text, kept.fileName, false);
    } else if (kept && kept.text) {
        loadText(kept.text, kept.fileName, false);
        dirty = !!kept.dirty;
        check();
    } else {
        replaceLevel(blankLevel(60, 30), NEW_HEADER, 'LEVEL.TXT', false);
        dirty = false;
        check();
        const p = B.packs[0];
        if (p && p.levels.length)
            openFromSite(p.folder + '/' + p.levels[0].file).then(() => { undoStack = []; check(); });
    }
    $('btn-undo').disabled = undoStack.length === 0;
    $('btn-redo').disabled = true;
    showStatus();
}
