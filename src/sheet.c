/* sheet.c: the level's unchanging drawing, kept. See sheet.h. */
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "prop.h"
#include "sheet.h"
#include "screen.h"
#include "control.h"

#define CHUNK_TX (SCREEN_W / TILE)      /* the sheet is redrawn a screenful at a time */
#define CHUNK_TY (SCREEN_H / TILE)
#define CHUNKS_X (MAX_MAP_W / CHUNK_TX + 1)
#define CHUNKS_Y (MAX_MAP_H / CHUNK_TY + 1)

static Planes *sheet;                   /* the level, a word (8 pixels) a tile column a line */
static int sheet_w, sheet_h;            /* in pixels */
static int sheet_words;                 /* a line's words: the level's width in tiles */
static unsigned char marked[MAX_MAP_H][MAX_MAP_W];
static unsigned char chunk_marked[CHUNKS_Y][CHUNKS_X];
static int any_marked;

/* Where the sheet is drawn a screenful at a time, before it's copied in: not the frame,
 * because the frame there is kept from one frame to the next (screen.h). A screenful starts
 * at a multiple of 320 pixels, so it isn't panned. */
static Planes scratch[FRAME_SIZE];

/* The sheet's word for tile column tx on the level's line y. */
#define SHEET_AT(tx, y) (sheet + (size_t)(y) * sheet_words + (tx))

/* Everything that doesn't change, as the camera at (camx, camy) sees it, into the frame.
 * It isn't something drawn over the background (it is the background), so it isn't marked. */
static void draw_static(int camx, int camy)
{
    screen_marking(0);
    world_draw_paper(camx, camy);
    controls_draw_static(camx, camy);   /* the wiring, under the tiles: services in the walls */
    props_draw(camx, camy, PROPS_STATIC, 0);
    world_draw_tiles(camx, camy);
    props_draw(camx, camy, PROPS_FURNITURE, 0);
    screen_marking(1);
}

/* The same, into scratch. */
static void draw_scratch(int camx, int camy)
{
    Planes *frame = gfx_frame;
    int pan = gfx_pan;

    gfx_frame = scratch;
    gfx_pan = 0;
    draw_static(camx, camy);
    gfx_frame = frame;
    gfx_pan = pan;
}

void sheet_free(void)
{
    free(sheet);
    sheet = 0;
}

void sheet_build(void)
{
    int cx, cy, y, w, h;

    sheet_free();
    screen_invalidate();                /* a new level: the next frame starts from nothing */
    memset(marked, 0, sizeof marked);
    memset(chunk_marked, 0, sizeof chunk_marked);
    any_marked = 0;
    sheet_words = world_w;
    sheet_w = world_w * TILE;
    sheet_h = world_h * TILE;
    sheet = (Planes *)malloc((size_t)sheet_words * sheet_h * sizeof *sheet);
    if (sheet == 0)
        return;                         /* no room: everything is drawn every frame */
    for (cy = 0; cy < sheet_h; cy += SCREEN_H)
        for (cx = 0; cx < sheet_w; cx += SCREEN_W) {
            draw_scratch(cx, cy);
            w = MIN(SCREEN_W, sheet_w - cx) / TILE;
            h = MIN(SCREEN_H, sheet_h - cy);
            for (y = 0; y < h; y++)
                memcpy(SHEET_AT(cx / TILE, cy + y), scratch + y * FRAME_WORDS, w * sizeof *sheet);
        }
}

static void mark(int tx, int ty)
{
    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h || marked[ty][tx])
        return;
    marked[ty][tx] = 1;
    chunk_marked[ty / CHUNK_TY][tx / CHUNK_TX] = 1;
    any_marked = 1;
}

void sheet_mark(int tx, int ty)
{
    if (sheet == 0)
        return;
    mark(tx, ty);                       /* and its neighbours: their outlines change */
    mark(tx - 1, ty);
    mark(tx + 1, ty);
    mark(tx, ty - 1);
    mark(tx, ty + 1);
}

void sheet_mark_tile(int tx, int ty)
{
    if (sheet != 0)
        mark(tx, ty);                   /* alone: its neighbours' outlines are the same */
}

/* For /CHECKCELLS: the screenful at (camx, camy) drawn again whole, against the sheet.
 * Every tile should match: a mismatch is a tile changed without sheet_mark, or one that
 * the needed region (gfx.h) left out. Each is counted as a failure. */
static void check_chunk(int camx, int camy)
{
    int tx, ty, y;

    draw_scratch(camx, camy);
    for (ty = camy / TILE; ty < MIN((camy + SCREEN_H) / TILE, world_h); ty++)
        for (tx = camx / TILE; tx < MIN((camx + SCREEN_W) / TILE, world_w); tx++)
            for (y = 0; y < TILE; y++)
                if (*SHEET_AT(tx, ty * TILE + y)
                        != scratch[(ty * TILE + y - camy) * FRAME_WORDS + tx - camx / TILE]) {
                    screen_check_failures++;
                    break;
                }
}

/* The marked tiles of a screenful are drawn again in runs of rows, split where two or more
 * rows in a row have nothing marked, each run only round its own marked tiles: one box round
 * them all, when water was rising in one place and falling in another, took in all the still
 * water between; and fixed bands of rows drew the paper and the notes again for each band
 * when a blast changed the whole screen. */
#define RUN_GAP 2

/* Rows ty_a to ty_b - 1 of the screenful at (camx, camy), column chx of them, drawn again
 * round their marked tiles only (a screenful of background costs a 386 tens of
 * milliseconds), and those tiles kept in the sheet. */
static void refresh_band(int chx, int ty_a, int ty_b, int camx, int camy, int viewx, int viewy)
{
    int tx, ty, y, tx0 = 1000, ty0 = 1000, tx1 = -1, ty1 = -1;

    for (ty = ty_a; ty < ty_b; ty++)
        for (tx = chx * CHUNK_TX; tx < MIN((chx + 1) * CHUNK_TX, world_w); tx++)
            if (marked[ty][tx]) {
                tx0 = MIN(tx0, tx);
                tx1 = MAX(tx1, tx);
                ty0 = MIN(ty0, ty);
                ty1 = MAX(ty1, ty);
            }
    if (tx1 < 0)
        return;                                 /* nothing marked here */
    gfx_need_x0 = tx0 * TILE - camx;
    gfx_need_x1 = (tx1 + 1) * TILE - camx;
    gfx_need_y0 = ty0 * TILE - camy;
    gfx_need_y1 = (ty1 + 1) * TILE - camy;
    draw_scratch(camx, camy);
    gfx_need_x0 = gfx_need_y0 = 0;
    gfx_need_x1 = SCREEN_W;
    gfx_need_y1 = SCREEN_H;
    for (ty = ty0; ty <= ty1; ty++)
        for (tx = tx0; tx <= tx1; tx++) {
            if (!marked[ty][tx])
                continue;
            marked[ty][tx] = 0;
            screen_change(tx * TILE - viewx, ty * TILE - viewy, TILE, TILE);
            for (y = 0; y < TILE; y++)          /* a tile is a word on each of its lines */
                *SHEET_AT(tx, ty * TILE + y)
                    = scratch[(ty * TILE + y - camy) * FRAME_WORDS + tx - camx / TILE];
        }
}


void sheet_refresh(int viewx, int viewy)
{
    int chx, chy, camx, camy, ty, tx, ty_end, start, gap, row;

    if (!any_marked)
        return;
    any_marked = 0;
    for (chy = 0; chy * CHUNK_TY < world_h; chy++)
        for (chx = 0; chx * CHUNK_TX < world_w; chx++) {
            if (!chunk_marked[chy][chx])
                continue;
            chunk_marked[chy][chx] = 0;
            camx = chx * SCREEN_W;
            camy = chy * SCREEN_H;
            ty_end = MIN((chy + 1) * CHUNK_TY, world_h);
            start = -1;
            gap = 0;
            for (ty = chy * CHUNK_TY; ty <= ty_end; ty++) {
                row = 0;
                if (ty < ty_end)
                    for (tx = chx * CHUNK_TX; tx < MIN((chx + 1) * CHUNK_TX, world_w) && !row; tx++)
                        row = marked[ty][tx];
                if (row) {
                    if (start < 0)
                        start = ty;
                    gap = 0;
                } else if (start >= 0 && (++gap >= RUN_GAP || ty == ty_end)) {
                    refresh_band(chx, start, ty, camx, camy, viewx, viewy);
                    start = -1;
                    gap = 0;
                }
            }
            if (screen_check)
                check_chunk(camx, camy);
        }
}

int sheet_covers(int camx, int camy)
{
    return sheet != 0 && camx >= 0 && camy >= 0
        && camx + SCREEN_W <= sheet_w && camy + SCREEN_H <= sheet_h;
}

/* How many of the frame's words a line copies from the sheet at camera x camx: the 41 that
 * can be on the screen, or as many as the level has (unpanned, at its right edge, the 41st
 * isn't there, and isn't shown). */
static int words_shown(int camx)
{
    return MIN(FRAME_SHOWN, sheet_words - (camx >> 3));
}

void sheet_draw(int camx, int camy)
{
    int y, n;
    const Planes *src;

    if (!sheet_covers(camx, camy)) {
        draw_static(camx, camy);        /* no sheet, or shaken off its edge */
        return;
    }
    n = words_shown(camx);
    src = SHEET_AT(camx >> 3, camy);
    for (y = 0; y < SCREEN_H; y++, src += sheet_words)
        memcpy(gfx_frame + y * FRAME_WORDS, src, n * sizeof *src);
}

#if defined(__WATCOMC__) && defined(__386__)
/* planar.asm: the marked words put back, by groups of 8 (as below). It changes the job. */
typedef struct {
    Planes *frame;                          /* the first line */
    const Planes *sheet;                    /* the sheet's word for its word 0 */
    const LineMarks *marks;                 /* its marks */
    int lines, stride, shown;               /* how many; the sheet's line in bytes; words */
} Restore;
void restore_marked(Restore *job);
#pragma aux restore_marked "*" parm [ebx] modify [eax ebx ecx edx esi edi]
#endif

void sheet_draw_marked(int camx, int camy, const LineMarks *marks)
{
#if defined(__WATCOMC__) && defined(__386__)
    Restore job;

    job.frame = gfx_frame;
    job.sheet = SHEET_AT(camx >> 3, camy);
    job.marks = marks;
    job.lines = SCREEN_H;
    job.stride = sheet_words * (int)sizeof(Planes);
    job.shown = words_shown(camx);
    restore_marked(&job);
#else
    int y, i, w, shown = words_shown(camx);
    const unsigned char *run;
    const Planes *src = SHEET_AT(camx >> 3, camy);
    Planes *dst = gfx_frame;

    /* The marked blocks' runs of words (screen.h): words not drawn on are the sheet's
     * already, so copying a whole block does no harm. */
    for (y = 0; y < SCREEN_H; y++, src += sheet_words, dst += FRAME_WORDS)
        for (run = screen_runs[marks[y]]; run[1] != 0; run += 2)
            for (i = run[0], w = MIN(run[1], shown); i < w; i++)
                dst[i] = src[i];
#endif
}

int sheet_check_marked(int camx, int camy, const LineMarks *drawn)
{
    int y, w, bad = 0, pan = camx & 7, last = (pan + SCREEN_W - 1) >> 3;
    const Planes *src, *dst;
    Planes shows;

    if (!sheet_covers(camx, camy))
        return 0;
    /* Only what the screen shows: words 0 to last, less the pixels the panning hides at
     * either end (a word drawn into only there isn't marked, and needn't be). */
    src = SHEET_AT(camx >> 3, camy);
    dst = gfx_frame;
    for (y = 0; y < SCREEN_H; y++, src += sheet_words, dst += FRAME_WORDS)
        for (w = 0; w <= last; w++) {
            shows = ~(Planes)0;
            if (w == 0)
                shows &= (0xFFu >> pan) * 0x01010101u;
            if (w == last)
                shows &= ((0xFF00u >> (((pan + SCREEN_W - 1) & 7) + 1)) & 0xFF) * 0x01010101u;
            if (!(drawn[y] & (1u << (w >> 2))) && ((src[w] ^ dst[w]) & shows) != 0) {
                bad++;
                break;
            }
        }
    return bad;
}

void sheet_restore(int x0, int y0, int x1, int y1, int camx, int camy)
{
    int tx, ty, sx, sy, y, col;

    if (sheet == 0)
        return;
    for (ty = MAX(y0 >> 3, 0); ty <= (y1 >> 3) && ty < world_h; ty++)
        for (tx = MAX(x0 >> 3, 0); tx <= (x1 >> 3) && tx < world_w; tx++) {
            if (!world_tile_opaque(tx, ty))
                continue;
            sx = tx * TILE - camx;
            sy = ty * TILE - camy;
            if (sx <= -TILE || sy <= -TILE || sx >= SCREEN_W || sy >= SCREEN_H)
                continue;
            /* A tile is one word of the frame (which is fixed to the world): the word's
             * pixels off the screen's edge aren't shown, so it goes in whole. */
            col = tx - (camx >> 3);
            screen_mark(MAX(sx, 0), MAX(sy, 0), MIN(sx + TILE, SCREEN_W) - MAX(sx, 0),
                        MIN(sy + TILE, SCREEN_H) - MAX(sy, 0));
            for (y = MAX(sy, 0); y < MIN(sy + TILE, SCREEN_H); y++)
                gfx_frame[y * FRAME_WORDS + col] = *SHEET_AT(tx, y + camy);
        }
}
