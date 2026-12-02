/* gfx.c: drawing primitives on the frame buffer. Pure C: no hardware here. */
#include <string.h>
#include "gfx.h"
#include "screen.h"

unsigned char *gfx_fb = screen_buffers[0] + SCREEN_PAD;     /* screen_begin moves it on, a frame at a time */
int gfx_camx, gfx_camy;
int gfx_view_top, gfx_view_bottom = SCREEN_H;
int gfx_need_x0, gfx_need_y0, gfx_need_x1 = SCREEN_W, gfx_need_y1 = SCREEN_H;

void gfx_clear(int c)
{
    memset(gfx_fb, c, SCREEN_W * SCREEN_H);
    memset(screen_marks, 1, CELLS);
}

void gfx_pixel(int x, int y, int c)
{
    if ((unsigned)x < SCREEN_W && (unsigned)y < SCREEN_H) {
        gfx_fb[y * SCREEN_W + x] = (unsigned char)c;
        SCREEN_MARK(x, y);
    }
}

void gfx_rect(int x, int y, int w, int h, int c)
{
    unsigned char *p;

    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0)
        return;
    if (w <= 8 && h <= 8) {         /* at most 2 x 2 cells: its corners mark them all */
        SCREEN_MARK(x, y);
        SCREEN_MARK(x + w - 1, y);
        SCREEN_MARK(x, y + h - 1);
        SCREEN_MARK(x + w - 1, y + h - 1);
    } else {
        screen_mark(x, y, w, h);
    }
    p = gfx_fb + y * SCREEN_W + x;
    if (w <= 8) {                   /* small (most of them: line points, particles): */
        int i;                      /* a call to memset per row costs more than the row */
        while (h-- > 0) {
            for (i = 0; i < w; i++)
                p[i] = (unsigned char)c;
            p += SCREEN_W;
        }
        return;
    }
    while (h-- > 0) {
        memset(p, c, w);
        p += SCREEN_W;
    }
}

void gfx_dither_rect(int x, int y, int w, int h, int c, int phase)
{
    int i, j;

    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (((x + i + y + j + phase) & 1) == 0)
                gfx_pixel(x + i, y + j, c);
}

/* Bresenham's line, calling plot for each point. */
static void walk_line(int x0, int y0, int x1, int y1, int thick, int c)
{
    int dx = ABS(x1 - x0), dy = -ABS(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2, half = thick / 2;

    unsigned char *p;

    for (;;) {
        if (thick == 2 && (unsigned)(x0 - 1) < SCREEN_W - 1 && (unsigned)(y0 - 1) < SCREEN_H - 1) {
            p = gfx_fb + (y0 - 1) * SCREEN_W + x0 - 1;      /* the common case: 2x2, on screen */
            p[0] = p[1] = p[SCREEN_W] = p[SCREEN_W + 1] = (unsigned char)c;
            SCREEN_MARK(x0 - 1, y0 - 1);                    /* its corners mark every cell */
            SCREEN_MARK(x0, y0 - 1);                        /* it touches */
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
    unsigned char *p;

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
    /* Wholly on screen: walk it with a pointer, no tests. The same pixels walk_line sets. */
    if ((unsigned)x0 < SCREEN_W && (unsigned)x1 < SCREEN_W
            && (unsigned)y0 < SCREEN_H && (unsigned)y1 < SCREEN_H) {
        dx = ABS(x1 - x0);
        dy = -ABS(y1 - y0);
        sx = x0 < x1 ? 1 : -1;
        step = y0 < y1 ? SCREEN_W : -SCREEN_W;
        err = dx + dy;
        p = gfx_fb + y0 * SCREEN_W + x0;
        for (;;) {
            *p = (unsigned char)c;
            SCREEN_MARK(x0, y0);
            if (x0 == x1 && y0 == y1)
                break;
            e2 = 2 * err;
            if (e2 >= dy) { err += dy; x0 += sx; p += sx; }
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
    int dx = ABS(x1 - x0), dy = -ABS(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2, phase = 0;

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

    while (x >= y) {
        gfx_pixel(cx + x, cy + y, c); gfx_pixel(cx - x, cy + y, c);
        gfx_pixel(cx + x, cy - y, c); gfx_pixel(cx - x, cy - y, c);
        gfx_pixel(cx + y, cy + x, c); gfx_pixel(cx - y, cy + x, c);
        gfx_pixel(cx + y, cy - x, c); gfx_pixel(cx - y, cy - x, c);
        y++;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
}

void gfx_disc(int cx, int cy, int r, int c)
{
    int y, w;

    for (y = -r; y <= r; y++) {
        w = isqrt(r * r - y * y);
        gfx_rect(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}

void gfx_tile(int x, int y, const unsigned char *src)
{
    int row, i;
    unsigned char *p;

    if (x >= 0 && y >= 0 && x <= SCREEN_W - 8 && y <= SCREEN_H - 8) {
        /* All on screen: each row is two 32-bit copies. This is the commonest drawing in
         * the game (about a thousand tiles a frame), so it avoids memcpy's call. The x86
         * doesn't mind that p isn't on a 4-byte boundary when the camera isn't. unsigned
         * int, not long: int is 32 bits on both builds, but a long is 64 on a 64-bit host,
         * which copied 16 bytes a row and smeared each tile into the next. */
        SCREEN_MARK(x, y);
        SCREEN_MARK(x + 7, y);
        SCREEN_MARK(x, y + 7);
        SCREEN_MARK(x + 7, y + 7);
        p = gfx_fb + y * SCREEN_W + x;
        for (row = 0; row < 8; row++) {
            ((unsigned int *)p)[0] = ((const unsigned int *)src)[0];
            ((unsigned int *)p)[1] = ((const unsigned int *)src)[1];
            p += SCREEN_W;
            src += 8;
        }
        return;
    }
    for (row = 0; row < 8; row++)               /* at an edge: pixel by pixel */
        for (i = 0; i < 8; i++)
            gfx_pixel(x + i, y + row, src[row * 8 + i]);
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

int gfx_text(int x, int y, const char *s, int c)
{
    int x0 = x, row, col;
    unsigned bits;
    unsigned char *p;

    screen_mark(x, y, gfx_text_width(s), 5);   /* once for the string: cheaper than a glyph at a time */
    for (; *s != 0; s++, x += 4) {
        bits = glyph(*s);
        if (bits == 0)
            continue;
        if (x >= 0 && y >= 0 && x <= SCREEN_W - 3 && y <= SCREEN_H - 5) {
            p = gfx_fb + y * SCREEN_W + x;      /* all on screen: no checks a pixel */
            for (row = 0; row < 5; row++, p += SCREEN_W, bits >>= 3) {
                if (bits & 1) p[0] = (unsigned char)c;
                if (bits & 2) p[1] = (unsigned char)c;
                if (bits & 4) p[2] = (unsigned char)c;
            }
            continue;
        }
        for (row = 0; row < 5; row++)
            for (col = 0; col < 3; col++, bits >>= 1)
                if (bits & 1)
                    gfx_pixel(x + col, y + row, c);
    }
    return x - x0;
}

/* A label has an opaque blue backing. Each 3-bit glyph row and its spacer
 * make four known pixels, so one fixed-size copy draws the ink and paper. */
void gfx_paper_label(int x, int y, const char *s, int w, int c)
{
    static unsigned char pixels[16][8][4], ready[16];
    unsigned char *p;
    unsigned bits;
    int mask, i, row;

    if (x < 1 || y < 1 || x + w > SCREEN_W || y + 5 >= SCREEN_H) {
        gfx_rect(x - 1, y - 1, w + 1, 7, C_BLUE);
        gfx_text(x, y, s, c);
        return;
    }
    if (!ready[c]) {
        for (mask = 0; mask < 8; mask++)
            for (i = 0; i < 4; i++)
                pixels[c][mask][i] = (unsigned char)((mask & (1 << i)) ? c : C_BLUE);
        ready[c] = 1;
    }
    screen_mark(x - 1, y - 1, w + 1, 7);
    p = gfx_fb + y * SCREEN_W + x;
    memset(p - SCREEN_W - 1, C_BLUE, w + 1);
    memset(p + 5 * SCREEN_W - 1, C_BLUE, w + 1);
    for (row = 0; row < 5; row++)
        p[row * SCREEN_W - 1] = C_BLUE;
    for (; *s; s++, p += 4) {
        bits = glyph(*s);
        for (row = 0; row < 5; row++, bits >>= 3)
            memcpy(p + row * SCREEN_W, pixels[c][bits & 7], 4);
    }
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

unsigned live_glyph(char ch){return glyph(ch);}
