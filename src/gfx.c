/* gfx.c: drawing primitives on the frame buffer. Pure C: no hardware here. */
#include <string.h>
#include "gfx.h"

unsigned char gfx_fb[SCREEN_W * SCREEN_H];

void gfx_clear(int c)
{
    memset(gfx_fb, c, sizeof gfx_fb);
}

void gfx_pixel(int x, int y, int c)
{
    if ((unsigned)x < SCREEN_W && (unsigned)y < SCREEN_H)
        gfx_fb[y * SCREEN_W + x] = (unsigned char)c;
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
    p = gfx_fb + y * SCREEN_W + x;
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

    for (;;) {
        if (thick <= 1)
            gfx_pixel(x0, y0, c);
        else
            gfx_rect(x0 - half, y0 - half, thick, thick, c);
        if (x0 == x1 && y0 == y1)
            break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void gfx_line(int x0, int y0, int x1, int y1, int c)
{
    walk_line(x0, y0, x1, y1, 1, c);
}

void gfx_thick_line(int x0, int y0, int x1, int y1, int thick, int c)
{
    walk_line(x0, y0, x1, y1, thick, c);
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
        p = gfx_fb + y * SCREEN_W + x;          /* all on screen: whole rows */
        for (row = 0; row < 8; row++) {
            memcpy(p, src, 8);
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
    {0, 0}
};

static const char *glyph_rows(char ch)
{
    int i;

    if (ch >= 'a' && ch <= 'z')
        ch = (char)(ch - 'a' + 'A');
    for (i = 0; font[i].ch != 0; i++)
        if (font[i].ch == ch)
            return font[i].rows;
    return 0;                                   /* a space, or something we can't draw */
}

int gfx_text(int x, int y, const char *s, int c)
{
    int x0 = x, i;
    const char *rows;

    for (; *s != 0; s++, x += 4) {
        rows = glyph_rows(*s);
        if (rows == 0)
            continue;
        for (i = 0; i < 15; i++)
            if (rows[i] == '#')
                gfx_pixel(x + i % 3, y + i / 3, c);
    }
    return x - x0;
}

int gfx_text_width(const char *s)
{
    return (int)strlen(s) * 4;
}
