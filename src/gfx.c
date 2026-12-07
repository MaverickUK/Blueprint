/* gfx.c: drawing primitives on a frame of plane words (gfx.h). Pure C: no hardware here. */
#include <string.h>
#include "gfx.h"
#include "screen.h"

Planes *gfx_frame = screen_buffers[0];     /* screen_begin moves it on, a frame at a time */
int gfx_pan;
int gfx_camx, gfx_camy;
int gfx_view_top, gfx_view_bottom = SCREEN_H;
int gfx_need_x0, gfx_need_y0, gfx_need_x1 = SCREEN_W, gfx_need_y1 = SCREEN_H;

#define EVERY_BYTE(b) ((Planes)(b) * 0x01010101u)  /* byte b in all four planes' bytes */
/* Each colour's pattern (gfx.h), in the order of the colours, C_BLACK first, written so
 * that INK below can use it as it compiles; and the colour of each pattern. */
#define PATTERN(c) ((c) == C_BLUE ? 0 : (c) == C_LBLUE ? 1 : (c) == C_LCYAN ? 2 : \
                    (c) == C_LGREEN ? 3 : (c) == C_WHITE ? 4 : (c) == C_BLACK ? 5 : \
                    (c) == C_GREEN ? 6 : (c) == C_CYAN ? 7 : (c) == C_LRED ? 8 : \
                    (c) == C_RED ? 9 : (c) == C_YELLOW ? 10 : (c) == C_MAGENTA ? 11 : \
                    (c) == C_BROWN ? 12 : (c) == C_LGREY ? 13 : (c) == C_DGREY ? 14 : 15)
const unsigned char gfx_pattern[16] = {
    PATTERN(0), PATTERN(1), PATTERN(2), PATTERN(3), PATTERN(4), PATTERN(5), PATTERN(6),
    PATTERN(7), PATTERN(8), PATTERN(9), PATTERN(10), PATTERN(11), PATTERN(12), PATTERN(13),
    PATTERN(14), PATTERN(15)
};
const unsigned char gfx_colour_of[16] = {
    C_BLUE, C_LBLUE, C_LCYAN, C_LGREEN, C_WHITE, C_BLACK, C_GREEN, C_CYAN,
    C_LRED, C_RED, C_YELLOW, C_MAGENTA, C_BROWN, C_LGREY, C_DGREY, C_LMAGENTA
};
#define INK(c) ((PATTERN(c) & 1 ? 0xFFu : 0) | (PATTERN(c) & 2 ? 0xFF00u : 0) \
              | (PATTERN(c) & 4 ? 0xFF0000u : 0) | (PATTERN(c) & 8 ? 0xFF000000u : 0))
const Planes gfx_ink[16] = {
    INK(0), INK(1), INK(2), INK(3), INK(4), INK(5), INK(6), INK(7),
    INK(8), INK(9), INK(10), INK(11), INK(12), INK(13), INK(14), INK(15)
};

/* Every byte b spread to all four planes' bytes, as a table (see below). */
#define B4(n) EVERY_BYTE(n), EVERY_BYTE(n + 1), EVERY_BYTE(n + 2), EVERY_BYTE(n + 3)
#define B16(n) B4(n), B4(n + 4), B4(n + 8), B4(n + 12)
#define B64(n) B16(n), B16(n + 16), B16(n + 32), B16(n + 48)
static const Planes every_byte[256] = {B64(0), B64(64), B64(128), B64(192)};
#undef B4
#undef B16
#undef B64

/* Masks of a word's pixels i to 7, and 0 to i: tables, as a multiply (EVERY_BYTE of a
 * number not known until it runs) costs a 386 up to 38 clocks. */
#define FROM(i) EVERY_BYTE(0xFFu >> (i))
#define TO(i)   EVERY_BYTE((0xFF00u >> ((i) + 1)) & 0xFF)
static const Planes from_pixel[8] = {FROM(0), FROM(1), FROM(2), FROM(3), FROM(4), FROM(5), FROM(6), FROM(7)};
static const Planes to_pixel[8] = {TO(0), TO(1), TO(2), TO(3), TO(4), TO(5), TO(6), TO(7)};

/* Pixels a to b of a line (counted from its word 0, so with the panning added), inclusive,
 * in ink: the words between the ends whole, the ends masked. */
static void span(Planes *line, int a, int b, Planes ink)
{
    Planes *p = line + (a >> 3), *e = line + (b >> 3);
    Planes left = from_pixel[a & 7], right = to_pixel[b & 7];

    if (p == e) {
        GFX_PUT(p, left & right, ink);
        return;
    }
    GFX_PUT(p, left, ink);
    for (p++; p < e; p++)
        *p = ink;
    GFX_PUT(e, right, ink);
}

void gfx_clear(int c)
{
    int i;
    Planes ink = gfx_ink[c];

    for (i = 0; i < FRAME_SIZE; i++)
        gfx_frame[i] = ink;
    for (i = 0; i < SCREEN_H; i++)
        screen_marks[i] = MARKS_ALL;
}

void gfx_pixel(int x, int y, int c)
{
    if ((unsigned)x < SCREEN_W && (unsigned)y < SCREEN_H) {
        GFX_PUT(GFX_WORD(x, y), GFX_MASK(x), gfx_ink[c]);
        SCREEN_MARK(x, y);
    }
}

void gfx_rect(int x, int y, int w, int h, int c)
{
    Planes *line, *p, m, ink = gfx_ink[c];
    LineMarks *marks, bits;
    int a, b;

    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0)
        return;
    a = x + gfx_pan;
    b = a + w - 1;
    marks = screen_marks + y;
    line = gfx_frame + y * FRAME_WORDS;
    if ((a >> 3) == (b >> 3)) {         /* in one word (most of them: points, short lines) */
        p = line + (a >> 3);
        m = from_pixel[a & 7] & to_pixel[b & 7];
        bits = (LineMarks)(1u << (a >> 5));
        for (; h-- > 0; p += FRAME_WORDS, marks++) {
            GFX_PUT(p, m, ink);
            *marks |= bits;
        }
        return;
    }
    bits = MARK_WORDS(a >> 3, b >> 3);
    for (; h-- > 0; line += FRAME_WORDS, marks++) {
        span(line, a, b, ink);
        *marks |= bits;
    }
}

void gfx_dither_rect(int x, int y, int w, int h, int c, int phase)
{
    Planes *line, *p, *e, ink = gfx_ink[c], left, right, every;
    int a, b, j;

    /* Clipped to the screen as gfx_pixel would, then each line a span through a mask of
     * every other pixel: screen pixel (sx, sy) is drawn when sx + sy + phase is even, so
     * on a line it's the pixels of one parity, 0xAA or 0x55 in every plane. */
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0)
        return;
    screen_mark(x, y, w, h);
    a = x + gfx_pan;
    b = a + w - 1;
    left = from_pixel[a & 7];
    right = to_pixel[b & 7];
    line = gfx_frame + y * FRAME_WORDS;
    for (j = 0; j < h; j++, line += FRAME_WORDS) {
        /* frame bit k is screen pixel k - pan: drawn when k - pan + y + j + phase is even */
        every = every_byte[((y + j + phase - gfx_pan) & 1) ? 0x55 : 0xAA];
        p = line + (a >> 3);
        e = line + (b >> 3);
        if (p == e) {
            GFX_PUT(p, left & right & every, ink);
            continue;
        }
        GFX_PUT(p, left & every, ink);
        for (p++; p < e; p++)
            GFX_PUT(p, every, ink);
        GFX_PUT(e, right & every, ink);
    }
}

/* Moving a pixel's mask one to the right, or the left, and its word with it when it
 * crosses into the next. */
#define STEP_RIGHT(p, m) ((m) == GFX_PIXEL_MASK(7) ? ((m) = GFX_PIXEL_MASK(0), (p)++) \
                                                    : ((m) >>= 1, (p)))
#define STEP_LEFT(p, m)  ((m) == GFX_PIXEL_MASK(0) ? ((m) = GFX_PIXEL_MASK(7), (p)--) \
                                                    : ((m) <<= 1, (p)))

/* Bresenham's line, calling plot for each point. */
static void walk_line(int x0, int y0, int x1, int y1, int thick, int c)
{
    int dx = ABS(x1 - x0), dy = -ABS(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2, half = thick / 2, a, k;
    Planes *line, ink = gfx_ink[c];
    LineMarks *marks, bits;

    if (thick > 2 && MIN(x0, x1) - half >= 0 && MIN(y0, y1) - half >= 0
            && MAX(x0, x1) - half + thick <= SCREEN_W && MAX(y0, y1) - half + thick <= SCREEN_H) {
        /* Wholly on screen, thick: each point a square of thick spans, written and marked
         * here, not by a clipped gfx_rect for each. The same pixels. */
        for (;;) {
            a = x0 - half + gfx_pan;
            line = gfx_frame + (y0 - half) * FRAME_WORDS;
            marks = screen_marks + (y0 - half);
            bits = MARK_WORDS(a >> 3, (a + thick - 1) >> 3);
            for (k = 0; k < thick; k++, line += FRAME_WORDS, marks++) {
                span(line, a, a + thick - 1, ink);
                *marks |= bits;
            }
            if (x0 == x1 && y0 == y1)
                break;
            e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; }
            if (e2 <= dx) { err += dx; y0 += sy; }
        }
        return;
    }

    for (;;) {
        if (thick == 2 && (unsigned)(x0 - 1) < SCREEN_W - 1 && (unsigned)(y0 - 1) < SCREEN_H - 1) {
            a = x0 - 1 + gfx_pan;                           /* the common case: 2x2, on screen */
            line = gfx_frame + (y0 - 1) * FRAME_WORDS;
            span(line, a, a + 1, ink);
            span(line + FRAME_WORDS, a, a + 1, ink);
            SCREEN_MARK(x0 - 1, y0 - 1);                    /* its corners mark every word */
            SCREEN_MARK(x0, y0 - 1);                        /* of both its lines */
            SCREEN_MARK(x0 - 1, y0);
            SCREEN_MARK(x0, y0);
        } else if (thick <= 1) {
            gfx_pixel(x0, y0, c);
        } else {
            gfx_rect(x0 - half, y0 - half, thick, thick, c);
        }
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_line(int x0, int y0, int x1, int y1, int c)
{
    int dx, dy, sx, step, err, e2;
    Planes *p, m, ink;

    /* Most lines in the drawing are level or upright: those are rectangles a pixel wide,
     * which fill without testing every pixel. */
    if (y0 == y1) {
        gfx_rect(MIN(x0, x1), y0, ABS(x1 - x0) + 1, 1, c);
        return;
    }
    if (x0 == x1) {
        gfx_rect(x0, MIN(y0, y1), 1, ABS(y1 - y0) + 1, c);
        return;
    }
    /* Wholly on screen: walk it with a pointer and a mask, no tests. The same pixels
     * walk_line sets. */
    if ((unsigned)x0 < SCREEN_W && (unsigned)x1 < SCREEN_W
            && (unsigned)y0 < SCREEN_H && (unsigned)y1 < SCREEN_H) {
        dx = ABS(x1 - x0);
        dy = -ABS(y1 - y0);
        sx = x0 < x1 ? 1 : -1;
        step = y0 < y1 ? FRAME_WORDS : -FRAME_WORDS;
        err = dx + dy;
        p = GFX_WORD(x0, y0);
        m = GFX_MASK(x0);
        ink = gfx_ink[c];
        for (;;) {
            GFX_PUT(p, m, ink);
            SCREEN_MARK(x0, y0);
            if (x0 == x1 && y0 == y1)
                break;
            e2 = 2 * err;
            if (e2 >= dy) {
                err += dy;
                x0 += sx;
                if (sx > 0)
                    STEP_RIGHT(p, m);
                else
                    STEP_LEFT(p, m);
            }
            if (e2 <= dx) { err += dx; y0 += step > 0 ? 1 : -1; p += step; }
        }
        return;
    }
    walk_line(x0, y0, x1, y1, 1, c);
}

void gfx_thick_line(int x0, int y0, int x1, int y1, int thick, int c)
{
    walk_line(x0, y0, x1, y1, thick, c);
}

/* A line drawn on pixels, off pixels, on ... (a dimension line, an aim line). */
void gfx_dashed_line(int x0, int y0, int x1, int y1, int c, int on, int off)
{
    gfx_dashed_line_from(x0, y0, x1, y1, c, on, off, 0);
}

void gfx_dashed_line_from(int x0, int y0, int x1, int y1, int c, int on, int off, int phase)
{
    int dx = ABS(x1 - x0), dy = -ABS(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;
    Planes *p, m, ink;

    if ((unsigned)x0 < SCREEN_W && (unsigned)x1 < SCREEN_W
            && (unsigned)y0 < SCREEN_H && (unsigned)y1 < SCREEN_H) {
        /* Wholly on screen: walked with a pointer and a mask, as gfx_line does. */
        p = GFX_WORD(x0, y0);
        m = GFX_MASK(x0);
        ink = gfx_ink[c];
        for (;;) {
            if (phase < on) {
                GFX_PUT(p, m, ink);
                SCREEN_MARK(x0, y0);
            }
            if (++phase == on + off)
                phase = 0;
            if (x0 == x1 && y0 == y1)
                break;
            e2 = 2 * err;
            if (e2 >= dy) {
                err += dy;
                x0 += sx;
                if (sx > 0)
                    STEP_RIGHT(p, m);
                else
                    STEP_LEFT(p, m);
            }
            if (e2 <= dx) {
                err += dx;
                y0 += sy;
                p += sy * FRAME_WORDS;
            }
        }
        return;
    }
    for (;;) {
        if (phase < on)                 /* a counter, not n % (on + off): a divide a pixel is */
            gfx_pixel(x0, y0, c);       /* 43 clocks on a 386 */
        if (++phase == on + off)
            phase = 0;
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_box(int x, int y, int w, int h, int c)
{
    gfx_rect(x, y, w, 1, c);
    gfx_rect(x, y + h - 1, w, 1, c);
    gfx_rect(x, y + 1, 1, h - 2, c);
    gfx_rect(x + w - 1, y + 1, 1, h - 2, c);
}

/* The midpoint circle: eight points at a time. */
void gfx_circle(int cx, int cy, int r, int c)
{
    int x = r, y = 0, err = 1 - r;
    Planes ink = gfx_ink[c];

    if (cx - r >= 0 && cy - r >= 0 && cx + r < SCREEN_W && cy + r < SCREEN_H) {
        /* Wholly on screen: no clipping a point. */
        #define CIRCLE_POINT(px, py) \
            (GFX_PUT(GFX_WORD(px, py), GFX_MASK(px), ink), SCREEN_MARK(px, py))
        while (x >= y) {
            CIRCLE_POINT(cx + x, cy + y); CIRCLE_POINT(cx - x, cy + y);
            CIRCLE_POINT(cx + x, cy - y); CIRCLE_POINT(cx - x, cy - y);
            CIRCLE_POINT(cx + y, cy + x); CIRCLE_POINT(cx - y, cy + x);
            CIRCLE_POINT(cx + y, cy - x); CIRCLE_POINT(cx - y, cy - x);
            y++;
            if (err < 0) {
                err += 2 * y + 1;
            } else {
                x--;
                err += 2 * (y - x) + 1;
            }
        }
        #undef CIRCLE_POINT
        return;
    }
    /* Partly off screen (a blast's ring, round a charge on the floor): each point tested
     * where it's drawn, not by a call to gfx_pixel, which was most of such a ring's cost. */
    #define CLIPPED_POINT(px, py) \
        if ((unsigned)(px) < SCREEN_W && (unsigned)(py) < SCREEN_H) { \
            GFX_PUT(GFX_WORD(px, py), GFX_MASK(px), ink); SCREEN_MARK(px, py); }
    while (x >= y) {
        CLIPPED_POINT(cx + x, cy + y); CLIPPED_POINT(cx - x, cy + y);
        CLIPPED_POINT(cx + x, cy - y); CLIPPED_POINT(cx - x, cy - y);
        CLIPPED_POINT(cx + y, cy + x); CLIPPED_POINT(cx - y, cy + x);
        CLIPPED_POINT(cx + y, cy - x); CLIPPED_POINT(cx - y, cy - x);
        y++;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
    #undef CLIPPED_POINT
}

/* A circle of dots, one point in three of gfx_circle's: a construction line, as round a
 * charge of TNT, for a third of the pixels. */
void gfx_dotted_circle(int cx, int cy, int r, int c)
{
    int x = r, y = 0, err = 1 - r, k = 0;
    Planes ink = gfx_ink[c];

    #define DOT(px, py) \
        if ((unsigned)(px) < SCREEN_W && (unsigned)(py) < SCREEN_H) { \
            GFX_PUT(GFX_WORD(px, py), GFX_MASK(px), ink); SCREEN_MARK(px, py); }
    while (x >= y) {
        if (k == 0) {
            DOT(cx + x, cy + y); DOT(cx - x, cy + y);
            DOT(cx + x, cy - y); DOT(cx - x, cy - y);
            DOT(cx + y, cy + x); DOT(cx - y, cy + x);
            DOT(cx + y, cy - x); DOT(cx - y, cy - x);
        }
        if (++k == 3)
            k = 0;
        y++;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
    #undef DOT
}

void gfx_disc(int cx, int cy, int r, int c)
{
    /* Each row's half width, kept for the small radii (balloons, blasts): isqrt is a loop,
     * and the same discs are drawn every frame. */
    #define DISC_KEPT 32
    static unsigned char widths[DISC_KEPT + 1][DISC_KEPT + 1];
    static unsigned char made[DISC_KEPT + 1];
    int y, w;

    if (r <= DISC_KEPT && r >= 0 && !made[r]) {
        for (y = 0; y <= r; y++)
            widths[r][y] = (unsigned char)isqrt(r * r - y * y);
        made[r] = 1;
    }
    for (y = -r; y <= r; y++) {
        w = r <= DISC_KEPT && r >= 0 ? widths[r][ABS(y)] : isqrt(r * r - y * y);
        gfx_rect(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}

void gfx_ink_tile(int x, int y, const unsigned char rows[8], int c)
{
    int row, i, s;
    unsigned r;
    Planes *p, ink = gfx_ink[c];

    if (x >= 0 && y >= 0 && x <= SCREEN_W - 8 && y <= SCREEN_H - 8) {
        p = GFX_WORD(x, y);
        s = (x + gfx_pan) & 7;
        for (row = 0; row < 8; row++, p += FRAME_WORDS) {
            if ((r = rows[row]) == 0)
                continue;
            SCREEN_MARK(x, y + row);
            if (s == 0) {
                GFX_PUT(p, every_byte[r], ink);
                continue;
            }
            GFX_PUT(p, every_byte[r >> s], ink);
            if ((r << (8 - s)) & 0xFF) {
                GFX_PUT(p + 1, every_byte[(r << (8 - s)) & 0xFF], ink);
                SCREEN_MARK(x + 7, y + row);
            }
        }
        return;
    }
    for (row = 0; row < 8; row++)               /* at an edge: pixel by pixel */
        for (i = 0; i < 8; i++)
            if (rows[row] & (0x80 >> i))
                gfx_pixel(x + i, y + row, c);
}

void gfx_pack_tile(const unsigned char *src, Planes rows[8])
{
    int row, i;
    Planes w;

    for (row = 0; row < 8; row++, src += 8) {
        for (w = 0, i = 0; i < 8; i++)
            w |= gfx_ink[src[i]] & GFX_PIXEL_MASK(i);
        rows[row] = w;
    }
}

/* The colour of pixel i of word w. */
static int colour_of(Planes w, int i)
{
    w = (w << i) & 0x80808080u;         /* its bit in each plane, at bit 7 of each byte */
    return gfx_colour_of[(w >> 7 & 1) | (w >> 14 & 2) | (w >> 21 & 4) | (w >> 28 & 8)];
}

void gfx_tile_packed(int x, int y, const Planes rows[8])
{
    int row, i, s;
    Planes *p, mask_a, mask_b, r;

    if (x >= 0 && y >= 0 && x <= SCREEN_W - 8 && y <= SCREEN_H - 8) {
        /* All on screen: this is the commonest drawing in the game (the sheet is made of
         * them), so it's a word a row where the tile starts a word (as tiles do in the
         * sheet), and two masked ones where it doesn't. */
        screen_mark(x, y, 8, 8);
        p = GFX_WORD(x, y);
        s = (x + gfx_pan) & 7;
        if (s == 0) {
            for (row = 0; row < 8; row++, p += FRAME_WORDS)
                *p = rows[row];
            return;
        }
        mask_a = from_pixel[s];                             /* its pixels in the first word */
        mask_b = ~mask_a;                                   /* and in the second */
        for (row = 0; row < 8; row++, p += FRAME_WORDS) {
            r = rows[row];
            GFX_PUT(p, mask_a, r >> s);
            GFX_PUT(p + 1, mask_b, r << (8 - s));
        }
        return;
    }
    for (row = 0; row < 8; row++)               /* at an edge: pixel by pixel */
        for (i = 0; i < 8; i++)
            gfx_pixel(x + i, y + row, colour_of(rows[row], i));
}

void gfx_tile(int x, int y, const unsigned char *src)
{
    Planes rows[8];

    gfx_pack_tile(src, rows);
    gfx_tile_packed(x, y, rows);
}

/* A 3x5 font, drawn here so it's easy to change: '#' is ink. Lower case draws as upper. */
typedef struct { char ch; const char *rows; } Glyph;
static const Glyph font[] = {
    {'A', ".#." "#.#" "###" "#.#" "#.#"}, {'B', "##." "#.#" "##." "#.#" "##."},
    {'C', ".##" "#.." "#.." "#.." ".##"}, {'D', "##." "#.#" "#.#" "#.#" "##."},
    {'E', "###" "#.." "##." "#.." "###"}, {'F', "###" "#.." "##." "#.." "#.."},
    {'G', ".##" "#.." "#.#" "#.#" ".##"}, {'H', "#.#" "#.#" "###" "#.#" "#.#"},
    {'I', "###" ".#." ".#." ".#." "###"}, {'J', "..#" "..#" "..#" "#.#" ".#."},
    {'K', "#.#" "#.#" "##." "#.#" "#.#"}, {'L', "#.." "#.." "#.." "#.." "###"},
    {'M', "#.#" "###" "###" "#.#" "#.#"}, {'N', "##." "#.#" "#.#" "#.#" "#.#"},
    {'O', ".#." "#.#" "#.#" "#.#" ".#."}, {'P', "##." "#.#" "##." "#.." "#.."},
    {'Q', ".#." "#.#" "#.#" "##." ".##"}, {'R', "##." "#.#" "##." "#.#" "#.#"},
    {'S', ".##" "#.." ".#." "..#" "##."}, {'T', "###" ".#." ".#." ".#." ".#."},
    {'U', "#.#" "#.#" "#.#" "#.#" "###"}, {'V', "#.#" "#.#" "#.#" "#.#" ".#."},
    {'W', "#.#" "#.#" "###" "###" "#.#"}, {'X', "#.#" "#.#" ".#." "#.#" "#.#"},
    {'Y', "#.#" "#.#" ".#." ".#." ".#."}, {'Z', "###" "..#" ".#." "#.." "###"},
    {'0', "###" "#.#" "#.#" "#.#" "###"}, {'1', ".#." "##." ".#." ".#." "###"},
    {'2', "##." "..#" ".#." "#.." "###"}, {'3', "##." "..#" ".#." "..#" "##."},
    {'4', "#.#" "#.#" "###" "..#" "..#"}, {'5', "###" "#.." "##." "..#" "##."},
    {'6', ".##" "#.." "###" "#.#" "###"}, {'7', "###" "..#" ".#." ".#." ".#."},
    {'8', "###" "#.#" "###" "#.#" "###"}, {'9', "###" "#.#" "###" "..#" "##."},
    {'-', "..." "..." "###" "..." "..."}, {':', "..." ".#." "..." ".#." "..."},
    {'.', "..." "..." "..." "..." ".#."}, {'/', "..#" "..#" ".#." "#.." "#.."},
    {'!', ".#." ".#." ".#." "..." ".#."}, {'?', "##." "..#" ".#." "..." ".#."},
    {'%', "#.#" "..#" ".#." "#.." "#.#"}, {'+', "..." ".#." "###" ".#." "..."},
    {'(', "..#" ".#." ".#." ".#." "..#"}, {')', "#.." ".#." ".#." ".#." "#.."},
    {'<', "..#" ".#." "#.." ".#." "..#"}, {'>', "#.." ".#." "..#" ".#." "#.."},
    {0, 0}
};

/* Each glyph as 15 bits, made from font[] on first use: bit 0 is the top left, then along
 * the row, three a row. Drawn a row at a time with shifts: walking the 15 cells with i / 3
 * and i % 3 cost two divides a pixel, 86 clocks on a 386, and text is on every frame. */
static unsigned short glyph_bits[128];

static unsigned glyph(char ch)
{
    static int made;
    int i, j;
    unsigned bits;

    if (!made) {
        for (i = 0; font[i].ch != 0; i++) {
            bits = 0;
            for (j = 0; j < 15; j++)
                if (font[i].rows[j] == '#')
                    bits |= 1u << j;
            glyph_bits[(unsigned char)font[i].ch] = (unsigned short)bits;
            if (font[i].ch >= 'A' && font[i].ch <= 'Z')
                glyph_bits[font[i].ch - 'A' + 'a'] = (unsigned short)bits;
        }
        made = 1;
    }
    return (unsigned char)ch < 128 ? glyph_bits[(unsigned char)ch] : 0;  /* 0: a space, or unknown */
}

/* A glyph's row of 3 bits (bit 0 the left) as the top 3 bits of a byte (bit 7 the left). */
static const unsigned char row_bits[8] = {0x00, 0x80, 0x40, 0xC0, 0x20, 0xA0, 0x60, 0xE0};
/* Each row of 3 bits, shifted s pixels into a word: its masks in that word and the next. */
static Planes row_masks[8][8][2];

static void make_row_masks(void)
{
    int s, r;
    unsigned at;

    for (s = 0; s < 8; s++)
        for (r = 0; r < 8; r++) {
            at = ((unsigned)row_bits[r] << 8) >> s;
            row_masks[s][r][0] = EVERY_BYTE(at >> 8);
            row_masks[s][r][1] = EVERY_BYTE(at & 0xFF);
        }
}

int gfx_text(int x, int y, const char *s, int c)
{
    int x0 = x, row, col;
    unsigned bits;
    const Planes *m;
    Planes *p, ink = gfx_ink[c];

    screen_mark(x, y, gfx_text_width(s), 5);   /* once for the string: cheaper than a glyph at a time */
    for (; *s != 0; s++, x += 4) {
        bits = glyph(*s);
        if (bits == 0)
            continue;
        if (x >= 0 && y >= 0 && x <= SCREEN_W - 3 && y <= SCREEN_H - 5) {
            /* All on screen: a row is 3 pixels, in one word or across two. */
            if (row_masks[0][1][0] == 0)
                make_row_masks();
            p = GFX_WORD(x, y);
            m = row_masks[(x + gfx_pan) & 7][0];
            for (row = 0; row < 5; row++, p += FRAME_WORDS, bits >>= 3) {
                GFX_PUT(p, m[(bits & 7) * 2], ink);
                GFX_PUT(p + 1, m[(bits & 7) * 2 + 1], ink);
            }
            continue;
        }
        if (!GFX_NEEDED(x, y, x + 3, y + 5))
            continue;                           /* none of it shows, or none is wanted */
        for (row = 0; row < 5; row++)
            for (col = 0; col < 3; col++, bits >>= 1)
                if (bits & 1)
                    gfx_pixel(x + col, y + row, c);
    }
    return x - x0;
}

/* Each character's 5 rows, at each of the 8 places in a word it can start: its masks in
 * that word and the next (row_masks of its rows), made once: 40 KB, so that a label's
 * letters are two ORs a row each. */
static Planes glyph_masks[128][8][5][2];

static void make_glyph_masks(void)
{
    int ch, s, row;
    unsigned bits;

    if (row_masks[0][1][0] == 0)
        make_row_masks();
    for (ch = 0; ch < 128; ch++)
        for (s = 0; s < 8; s++)
            for (bits = glyph((char)ch), row = 0; row < 5; row++, bits >>= 3) {
                glyph_masks[ch][s][row][0] = row_masks[s][bits & 7][0];
                glyph_masks[ch][s][row][1] = row_masks[s][bits & 7][1];
            }
}

void gfx_label(int x, int y, const char *s, int c)
{
    static int made;
    Planes ink_mask[5][FRAME_WORDS], *p, paper = gfx_ink[C_BLUE], ink = gfx_ink[c];
    const Planes (*g)[2];
    int w = gfx_text_width(s), a, b, first, n, row, k, at, i;

    if (x - 1 < 0 || y - 1 < 0 || x + w > SCREEN_W || y + 6 > SCREEN_H || w == 0) {
        gfx_rect(x - 1, y - 1, w + 1, 7, C_BLUE);   /* at the screen's edge: as two */
        gfx_text(x, y, s, c);
        return;
    }
    if (!made) {
        make_glyph_masks();
        made = 1;
    }
    a = x - 1 + gfx_pan;                        /* the patch: pixels a to b of a line */
    b = a + w;
    first = a >> 3;
    n = (b >> 3) - first + 1;
    /* Each text row's ink, across the patch's words. */
    for (row = 0; row < 5; row++)
        for (k = 0; k <= n; k++)
            ink_mask[row][k] = 0;
    for (i = 0; s[i] != 0; i++) {
        at = x + 4 * i + gfx_pan;
        k = (at >> 3) - first;
        g = glyph_masks[(unsigned char)s[i] & 127][at & 7];
        ink_mask[0][k] |= g[0][0]; ink_mask[0][k + 1] |= g[0][1];
        ink_mask[1][k] |= g[1][0]; ink_mask[1][k + 1] |= g[1][1];
        ink_mask[2][k] |= g[2][0]; ink_mask[2][k + 1] |= g[2][1];
        ink_mask[3][k] |= g[3][0]; ink_mask[3][k + 1] |= g[3][1];
        ink_mask[4][k] |= g[4][0]; ink_mask[4][k + 1] |= g[4][1];
    }
    screen_mark(x - 1, y - 1, w + 1, 7);
    p = gfx_frame + (y - 1) * FRAME_WORDS + first;
    span(p - first, a, b, paper);               /* the line above the text: paper */
    for (row = 0; row < 5; row++) {
        p += FRAME_WORDS;
        /* The words between the ends whole: paper, with the ink where the mask has it. */
        for (k = 1; k < n - 1; k++)
            p[k] = paper ^ ((paper ^ ink) & ink_mask[row][k]);
        if (n == 1)
            GFX_PUT(p, from_pixel[a & 7] & to_pixel[b & 7],
                    paper ^ ((paper ^ ink) & ink_mask[row][0]));
        else {
            GFX_PUT(p, from_pixel[a & 7], paper ^ ((paper ^ ink) & ink_mask[row][0]));
            GFX_PUT(p + n - 1, to_pixel[b & 7], paper ^ ((paper ^ ink) & ink_mask[row][n - 1]));
        }
    }
    span(p - first + FRAME_WORDS, a, b, paper); /* and below it */
}

int gfx_text_big(int x, int y, const char *s, int c)
{
    int x0 = x, row, col;
    unsigned bits;

    for (; *s != 0; s++, x += 8) {
        bits = glyph(*s);
        for (row = 0; row < 5; row++)
            for (col = 0; col < 3; col++, bits >>= 1)
                if (bits & 1)
                    gfx_rect(x + col * 2, y + row * 2, 2, 2, c);
    }
    return x - x0;
}

int gfx_text_width(const char *s)
{
    return (int)strlen(s) * 4;
}

/* The words a rectangle on the screen covers, on each line: first to last. */
static int save_words(int x, int w, int *first)
{
    *first = (x + gfx_pan) >> 3;
    return ((x + w - 1 + gfx_pan) >> 3) - *first + 1;
}

void gfx_save(int x, int y, int w, int h, Planes *buf)
{
    int first, n = save_words(x, w, &first), row;

    for (row = 0; row < h; row++, buf += n)
        memcpy(buf, gfx_frame + (y + row) * FRAME_WORDS + first, n * sizeof *buf);
}

void gfx_load(int x, int y, int w, int h, const Planes *buf)
{
    int first, n = save_words(x, w, &first), row, a = x + gfx_pan, b = a + w - 1;
    Planes left = from_pixel[a & 7], right = to_pixel[b & 7];
    Planes *p;

    if (n == 1)
        left &= right;
    for (row = 0; row < h; row++, buf += n) {
        p = gfx_frame + (y + row) * FRAME_WORDS + first;
        GFX_PUT(p, left, buf[0]);
        if (n > 1) {
            memcpy(p + 1, buf + 1, (n - 2) * sizeof *buf);
            GFX_PUT(p + n - 1, right, buf[n - 1]);
        }
    }
    screen_mark(x, y, w, h);
}

void gfx_unpack(const Planes *frame, int pan, unsigned char *out)
{
    int x, y, at;
    Planes w;

    for (y = 0; y < SCREEN_H; y++, frame += FRAME_WORDS)
        for (x = 0; x < SCREEN_W; x++) {
            at = x + pan;
            w = frame[at >> 3];
            *out++ = (unsigned char)colour_of(w, at & 7);
        }
}
