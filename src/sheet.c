/* sheet.c: the level's unchanging drawing, kept. See sheet.h. */
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "prop.h"
#include "sheet.h"
#include "live.h"
#include "screen.h"

#define CHUNK_TX (SCREEN_W / TILE)      /* the sheet is redrawn a screenful at a time */
#define CHUNK_TY (SCREEN_H / TILE)
#define CHUNKS_X (MAX_MAP_W / CHUNK_TX + 1)
#define CHUNKS_Y (MAX_MAP_H / CHUNK_TY + 1)

static unsigned char *sheet;            /* the level's width by its height, a byte a pixel */
static int sheet_w, sheet_h;
static unsigned char marked[MAX_MAP_H][MAX_MAP_W];
static unsigned char chunk_marked[CHUNKS_Y][CHUNKS_X];
static int any_marked;

/* Where the sheet is drawn a screenful at a time, before it's copied in: not gfx_fb,
 * because the frame there is kept from one frame to the next (screen.h). */
static unsigned char scratch[SCREEN_W * SCREEN_H];

/* Everything that doesn't change, as the camera at (camx, camy) sees it, into gfx_fb.
 * It isn't something drawn over the background (it is the background), so it isn't marked. */
static void draw_static(int camx, int camy)
{
    screen_marking(0);
    world_draw_paper(camx, camy);
    props_draw(camx, camy, PROPS_STATIC, 0);
    world_draw_tiles(camx, camy);
    props_draw(camx, camy, PROPS_FURNITURE, 0);
    screen_marking(1);
}

/* The same, into scratch. */
static void draw_scratch(int camx, int camy)
{
    unsigned char *frame = gfx_fb;

    gfx_fb = scratch;
    draw_static(camx, camy);
    gfx_fb = frame;
}

void sheet_free(void)
{
    live_forget();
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
    sheet_w = world_w * TILE;
    sheet_h = world_h * TILE;
    sheet = (unsigned char *)malloc((size_t)sheet_w * sheet_h);
    if (sheet == 0)
        return;                         /* no room: everything is drawn every frame */
    for (cy = 0; cy < sheet_h; cy += SCREEN_H)
        for (cx = 0; cx < sheet_w; cx += SCREEN_W) {
            draw_scratch(cx, cy);
            w = MIN(SCREEN_W, sheet_w - cx);
            h = MIN(SCREEN_H, sheet_h - cy);
            for (y = 0; y < h; y++)
                memcpy(sheet + (size_t)(cy + y) * sheet_w + cx, scratch + y * SCREEN_W, w);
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
                if (memcmp(sheet + (size_t)(ty * TILE + y) * sheet_w + tx * TILE,
                           scratch + (ty * TILE + y - camy) * SCREEN_W + tx * TILE - camx,
                           TILE) != 0) {
                    screen_check_failures++;
                    break;
                }
}

void sheet_refresh(int viewx, int viewy)
{
    int chx, chy, tx, ty, camx, camy, y, tx0, tx1, ty0, ty1;
    unsigned char *src, *dst;

    if (!any_marked)
        return;
    any_marked = 0;
    for (chy = 0; chy * CHUNK_TY < world_h; chy++)
        for (chx = 0; chx * CHUNK_TX < world_w; chx++) {
            if (!chunk_marked[chy][chx])
                continue;
            chunk_marked[chy][chx] = 0;
            /* This screenful drawn again, the marked tiles kept: only around them, since
             * a few tiles changing is the usual case, and a whole screenful of background
             * costs a 386 tens of milliseconds. */
            camx = chx * SCREEN_W;
            camy = chy * SCREEN_H;
            tx0 = ty0 = 1000;
            tx1 = ty1 = -1;
            for (ty = chy * CHUNK_TY; ty < MIN((chy + 1) * CHUNK_TY, world_h); ty++)
                for (tx = chx * CHUNK_TX; tx < MIN((chx + 1) * CHUNK_TX, world_w); tx++)
                    if (marked[ty][tx]) {
                        tx0 = MIN(tx0, tx);
                        tx1 = MAX(tx1, tx);
                        ty0 = MIN(ty0, ty);
                        ty1 = MAX(ty1, ty);
                    }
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
                    if (!direct_mode) screen_change(tx * TILE - viewx, ty * TILE - viewy, TILE, TILE);
                    src = scratch + (ty * TILE - camy) * SCREEN_W + (tx * TILE - camx);
                    dst = sheet + (size_t)ty * TILE * sheet_w + tx * TILE;
                    if(direct_mode){
                        unsigned char tile[TILE*TILE];
                        for(y=0;y<TILE;y++)memcpy(tile+y*TILE,src+y*SCREEN_W,TILE);
                        live_tile_update(tx,ty,tile);
                    }
                    for (y = 0; y < TILE; y++)
                        memcpy(dst + (size_t)y * sheet_w, src + y * SCREEN_W, TILE);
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

void sheet_draw(int camx, int camy)
{
    int y;
    const unsigned char *src;

    if (!sheet_covers(camx, camy)) {
        draw_static(camx, camy);        /* no sheet, or shaken off its edge */
        return;
    }
    src = sheet + (size_t)camy * sheet_w + camx;
    for (y = 0; y < SCREEN_H; y++, src += sheet_w)
        memcpy(gfx_fb + y * SCREEN_W, src, SCREEN_W);
}

void sheet_draw_cells(int camx, int camy, const unsigned char *cells)
{
    int cy, c0, c1, y, w;
    const unsigned char *src;
    unsigned char *dst;

    for (cy = 0; cy < CELLS_Y; cy++)
        for (c0 = 0; c0 < CELLS_X; c0 = c1) {
            if (!cells[cy * CELLS_X + c0]) {
                c1 = c0 + 1;
                continue;
            }
            for (c1 = c0 + 1; c1 < CELLS_X && cells[cy * CELLS_X + c1]; c1++)
                ;
            w = (c1 - c0) * CELL;               /* a run of cells along the row: a copy a line */
            src = sheet + (size_t)(camy + cy * CELL) * sheet_w + camx + c0 * CELL;
            dst = gfx_fb + cy * CELL * SCREEN_W + c0 * CELL;
            for (y = 0; y < CELL; y++, src += sheet_w, dst += SCREEN_W)
                memcpy(dst, src, w);
        }
}

int sheet_check_cells(int camx, int camy, const unsigned char *drawn)
{
    int cy, cx, y, bad = 0;
    const unsigned char *src, *dst;

    if (!sheet_covers(camx, camy))
        return 0;
    for (cy = 0; cy < CELLS_Y; cy++)
        for (cx = 0; cx < CELLS_X; cx++) {
            if (drawn[cy * CELLS_X + cx])
                continue;
            src = sheet + (size_t)(camy + cy * CELL) * sheet_w + camx + cx * CELL;
            dst = gfx_fb + cy * CELL * SCREEN_W + cx * CELL;
            for (y = 0; y < CELL; y++, src += sheet_w, dst += SCREEN_W)
                if (memcmp(src, dst, CELL) != 0) {
                    bad++;
                    break;
                }
        }
    return bad;
}

void sheet_restore(int x0, int y0, int x1, int y1, int camx, int camy)
{
    int tx, ty, sx, sy, y, x, w;
    const unsigned char *src;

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
            x = MAX(sx, 0);
            w = MIN(sx + TILE, SCREEN_W) - x;
            if(direct_drawing){live_restore(x,MAX(sy,0),w,MIN(sy+TILE,SCREEN_H)-MAX(sy,0));continue;}
            screen_mark(x, MAX(sy, 0), w, MIN(sy + TILE, SCREEN_H) - MAX(sy, 0));
            for (y = MAX(sy, 0); y < MIN(sy + TILE, SCREEN_H); y++) {
                src = sheet + (size_t)(y + camy) * sheet_w + (x + camx);
                memcpy(gfx_fb + y * SCREEN_W + x, src, w);
            }
        }
}

const unsigned char *live_sheet(void){return sheet;}
