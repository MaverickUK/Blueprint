/* screen.c: the frames, and the words of each line each changed. See screen.h. */
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "screen.h"

Planes screen_buffers[SCREEN_FRAMES][FRAME_SIZE];
ScreenFrame screen_frames[SCREEN_FRAMES];
int screen_current;
LineMarks screen_restore[SCREEN_H];
LineMarks *screen_marks = screen_frames[0].drawn;
int screen_check;
long screen_check_failures;

static LineMarks changed[SCREEN_H];         /* the sheet changed under them, this frame */
static int any_changed;
static LineMarks nowhere[SCREEN_H];

/* This frame's changes as rectangles too, unclipped, in its screen's pixels: the other
 * frames owe them where they were on their own screens, from their own cameras. A change
 * is a tile, or furniture's few, so this many is a big collapse; past it, frames from
 * other cameras are given up, as they all were before 0.19.0. */
#define MAX_CHANGES 512
static struct { short x, y, w, h; } changes[MAX_CHANGES];
static int change_count;

unsigned char screen_runs[1 << MARK_BLOCKS][16];
/* What planar.asm and particles.asm take a line's marks to be. */
STATIC_CHECK(line_marks, sizeof(LineMarks) == 2 && MARK_BLOCKS == 11);

/* screen_runs, made when the first frame begins. */
static void make_runs(void)
{
    int m, k, n, end;

    for (m = 0; m < (1 << MARK_BLOCKS); m++)
        for (n = 0, k = 0; k < MARK_BLOCKS; k++) {
            if (!(m & (1 << k)) || (k > 0 && (m & (1 << (k - 1)))))
                continue;                       /* not the start of a run */
            for (end = k; end < MARK_BLOCKS && (m & (1 << end)); end++)
                ;
            screen_runs[m][n++] = (unsigned char)(k * 4);
            screen_runs[m][n++] = (unsigned char)MIN(end * 4, FRAME_SHOWN);
        }
}

/* Marks the words under the rectangle in marks[], clipped to the screen, of a frame
 * panned pan pixels. */
static void mark_rect(LineMarks *marks, int x, int y, int w, int h, int pan)
{
    LineMarks bits;

    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0)
        return;
    bits = MARK_WORDS((x + pan) >> 3, (x + w - 1 + pan) >> 3);
    for (marks += y; h-- > 0; marks++)
        *marks |= bits;
}

void screen_mark(int x, int y, int w, int h)
{
    mark_rect(screen_marks, x, y, w, h, gfx_pan);
}

void screen_change(int x, int y, int w, int h)
{
    mark_rect(changed, x, y, w, h, gfx_pan);
    any_changed = 1;
    if (change_count <= MAX_CHANGES) {          /* one past: too many */
        if (change_count < MAX_CHANGES) {
            changes[change_count].x = (short)x;
            changes[change_count].y = (short)y;
            changes[change_count].w = (short)w;
            changes[change_count].h = (short)h;
        }
        change_count++;
    }
}

void screen_marking(int on)
{
    screen_marks = on ? screen_frames[screen_current].drawn : nowhere;
}

int screen_begin(int camx, int camy)
{
    ScreenFrame *f;
    int y, same;

    screen_current = (screen_current + 1) % SCREEN_FRAMES;
    f = &screen_frames[screen_current];
    f->frame = screen_buffers[screen_current];
    gfx_frame = f->frame;
    gfx_pan = camx & 7;
    if (screen_runs[1][1] == 0)
        make_runs();
    same = f->valid && f->camx == camx && f->camy == camy;
    if (same)                                   /* what it showed over the sheet, and where */
        for (y = 0; y < SCREEN_H; y++)          /* the sheet has changed since */
            screen_restore[y] = (LineMarks)(f->drawn[y] | f->owed[y] | changed[y]);
    /* Its band, kept: not put back, as the band will cover it. */
    f->band_kept = same && f->band_lines > 0;
    if (f->band_kept)
        for (y = 0; y < f->band_lines; y++)
            screen_restore[y] = 0;
    f->band_said = 0;
    memset(f->drawn, 0, sizeof f->drawn);
    memset(f->owed, 0, sizeof f->owed);
    f->camx = camx;
    f->camy = camy;
    f->pan = gfx_pan;
    f->valid = 0;                               /* until it's drawn */
    screen_marks = f->drawn;
    return same;
}

int screen_band(int lines, unsigned serial)
{
    ScreenFrame *f = &screen_frames[screen_current];
    int y, have = !screen_check && f->band_kept && f->band == serial && f->band_pan == gfx_pan
                  && f->band_lines == lines;

    for (y = 0; y < lines && have; y++)         /* and nothing drawn over it yet */
        have = f->drawn[y] == 0;
    f->band = serial;
    f->band_lines = lines;
    f->band_pan = gfx_pan;
    f->band_said = 1;
    return have;
}

void screen_end(int valid)
{
    ScreenFrame *f = &screen_frames[screen_current], *g;
    int i, j, y, dx, dy;

    f->valid = valid;
    if (!f->band_said)
        f->band_lines = 0;                      /* no band this frame */
    for (y = 0; y < f->band_lines; y++)         /* the band: not marked (screen_band) */
        f->drawn[y] = 0;
    if (!any_changed)
        return;
    for (j = 0; j < SCREEN_FRAMES; j++) {       /* the others haven't had this frame's changes */
        g = &screen_frames[j];
        if (j == screen_current || !g->valid)
            continue;
        if (g->camx == f->camx && g->camy == f->camy) {
            for (y = 0; y < SCREEN_H; y++)
                g->owed[y] |= changed[y];
        } else if (change_count > MAX_CHANGES) {
            g->valid = 0;                       /* too many to say where */
        } else {                                /* where they were on its screen */
            dx = f->camx - g->camx;
            dy = f->camy - g->camy;
            for (i = 0; i < change_count; i++)
                mark_rect(g->owed, changes[i].x + dx, changes[i].y + dy, changes[i].w,
                          changes[i].h, g->pan);
        }
    }
    memset(changed, 0, sizeof changed);
    any_changed = 0;
    change_count = 0;
}

void screen_invalidate(void)
{
    int j;

    for (j = 0; j < SCREEN_FRAMES; j++) {
        screen_frames[j].valid = 0;
        screen_frames[j].band_lines = 0;
    }
    gfx_pan = 0;
}

int screen_frame_of(const Planes *frame)
{
    int j;

    for (j = 0; j < SCREEN_FRAMES; j++)
        if (frame == screen_buffers[j])
            return j;
    return -1;
}
