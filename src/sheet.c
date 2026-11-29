/* sheet.c: the level's unchanging drawing, kept. See sheet.h. */
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "prop.h"
#include "sheet.h"

#define CHUNK_TX (SCREEN_W / TILE)      /* the sheet is redrawn a screenful at a time */
#define CHUNK_TY (SCREEN_H / TILE)
#define CHUNKS_X (MAX_MAP_W / CHUNK_TX + 1)
#define CHUNKS_Y (MAX_MAP_H / CHUNK_TY + 1)

static unsigned char *sheet;            /* the level's width by its height, a byte a pixel */
static int sheet_w, sheet_h;
static unsigned char marked[MAX_MAP_H][MAX_MAP_W];
static unsigned char chunk_marked[CHUNKS_Y][CHUNKS_X];
static int any_marked;

/* Everything that doesn't change, as the camera at (camx, camy) sees it, into gfx_fb. */
static void draw_static(int camx, int camy)
{
    world_draw_paper(camx, camy);
    props_draw(camx, camy, PROPS_STATIC, 0);
    world_draw_tiles(camx, camy);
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
            draw_static(cx, cy);
            w = MIN(SCREEN_W, sheet_w - cx);
            h = MIN(SCREEN_H, sheet_h - cy);
            for (y = 0; y < h; y++)
                memcpy(sheet + (size_t)(cy + y) * sheet_w + cx, gfx_fb + y * SCREEN_W, w);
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

void sheet_refresh(void)
{
    int chx, chy, tx, ty, camx, camy, y;
    unsigned char *src, *dst;

    if (!any_marked)
        return;
    any_marked = 0;
    for (chy = 0; chy * CHUNK_TY < world_h; chy++)
        for (chx = 0; chx * CHUNK_TX < world_w; chx++) {
            if (!chunk_marked[chy][chx])
                continue;
            chunk_marked[chy][chx] = 0;
            camx = chx * SCREEN_W;      /* this screenful drawn again, the marked tiles kept */
            camy = chy * SCREEN_H;
            draw_static(camx, camy);
            for (ty = chy * CHUNK_TY; ty < MIN((chy + 1) * CHUNK_TY, world_h); ty++)
                for (tx = chx * CHUNK_TX; tx < MIN((chx + 1) * CHUNK_TX, world_w); tx++) {
                    if (!marked[ty][tx])
                        continue;
                    marked[ty][tx] = 0;
                    src = gfx_fb + (ty * TILE - camy) * SCREEN_W + (tx * TILE - camx);
                    dst = sheet + (size_t)ty * TILE * sheet_w + tx * TILE;
                    for (y = 0; y < TILE; y++)
                        memcpy(dst + (size_t)y * sheet_w, src + y * SCREEN_W, TILE);
                }
        }
}

void sheet_draw(int camx, int camy)
{
    int y;
    const unsigned char *src;

    if (sheet == 0 || camx < 0 || camy < 0 || camx + SCREEN_W > sheet_w || camy + SCREEN_H > sheet_h) {
        draw_static(camx, camy);        /* no sheet, or shaken off its edge */
        return;
    }
    src = sheet + (size_t)camy * sheet_w + camx;
    for (y = 0; y < SCREEN_H; y++, src += sheet_w)
        memcpy(gfx_fb + y * SCREEN_W, src, SCREEN_W);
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
            for (y = MAX(sy, 0); y < MIN(sy + TILE, SCREEN_H); y++) {
                src = sheet + (size_t)(y + camy) * sheet_w + (x + camx);
                memcpy(gfx_fb + y * SCREEN_W + x, src, w);
            }
        }
}
