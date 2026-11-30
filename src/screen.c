/* screen.c: the frames, and the cells each changed. See screen.h. */
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "screen.h"

unsigned char screen_buffers[SCREEN_FRAMES][SCREEN_PAD + SCREEN_W * SCREEN_H + SCREEN_PAD];
ScreenFrame screen_frames[SCREEN_FRAMES];
int screen_current;
unsigned char screen_restore[CELLS];
unsigned char *screen_marks = screen_frames[0].drawn;
int screen_check;
long screen_check_failures;

static unsigned char changed[CELLS];        /* the sheet changed under them, this frame */
static int any_changed;
static unsigned char nowhere[CELLS];

/* Marks the cells under the rectangle in cells[], clipped to the screen. */
static void mark_rect(unsigned char *cells, int x, int y, int w, int h)
{
    int cx0, cy0, cx1, cy1, cy;

    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0)
        return;
    cx0 = x >> 3;
    cx1 = (x + w - 1) >> 3;
    cy0 = y >> 3;
    cy1 = (y + h - 1) >> 3;
    for (cy = cy0; cy <= cy1; cy++)
        memset(cells + cy * CELLS_X + cx0, 1, cx1 - cx0 + 1);
}

void screen_mark(int x, int y, int w, int h)
{
    mark_rect(screen_marks, x, y, w, h);
}

void screen_change(int x, int y, int w, int h)
{
    mark_rect(changed, x, y, w, h);
    any_changed = 1;
}

void screen_marking(int on)
{
    screen_marks = on ? screen_frames[screen_current].drawn : nowhere;
}

int screen_begin(int camx, int camy)
{
    ScreenFrame *f;
    int i, same;

    screen_current = (screen_current + 1) % SCREEN_FRAMES;
    f = &screen_frames[screen_current];
    f->fb = screen_buffers[screen_current] + SCREEN_PAD;
    gfx_fb = f->fb;
    same = f->valid && f->camx == camx && f->camy == camy;
    if (same) {                                 /* what it showed over the sheet, and where */
        const unsigned int *d = (const unsigned int *)f->drawn;     /* the sheet has changed */
        const unsigned int *o = (const unsigned int *)f->owed;      /* since: four cells at */
        const unsigned int *c = (const unsigned int *)changed;      /* a time */
        unsigned int *r = (unsigned int *)screen_restore;
        for (i = 0; i < CELLS / 4; i++)
            r[i] = d[i] | o[i] | c[i];
    }
    memset(f->drawn, 0, CELLS);
    memset(f->owed, 0, CELLS);
    f->camx = camx;
    f->camy = camy;
    f->valid = 0;                               /* until it's drawn */
    screen_marks = f->drawn;
    return same;
}

void screen_end(int valid)
{
    ScreenFrame *f = &screen_frames[screen_current], *g;
    int i, j;

    f->valid = valid;
    if (!any_changed)
        return;
    for (j = 0; j < SCREEN_FRAMES; j++) {       /* the others haven't had this frame's changes */
        g = &screen_frames[j];
        if (j == screen_current || !g->valid)
            continue;
        if (g->camx != f->camx || g->camy != f->camy)
            g->valid = 0;                       /* changes from another camera: can't say where */
        else
            for (i = 0; i < CELLS / 4; i++)
                ((unsigned int *)g->owed)[i] |= ((const unsigned int *)changed)[i];
    }
    memset(changed, 0, CELLS);
    any_changed = 0;
}

void screen_invalidate(void)
{
    int j;

    for (j = 0; j < SCREEN_FRAMES; j++)
        screen_frames[j].valid = 0;
}

int screen_frame_of(const unsigned char *fb)
{
    int j;

    for (j = 0; j < SCREEN_FRAMES; j++)
        if (fb == screen_buffers[j] + SCREEN_PAD)
            return j;
    return -1;
}
