/* screen.h: the frames being drawn, and which parts of the screen each one changed, so
 * only those are drawn again and sent to the EGA.
 *
 * The screen is 40 x 25 cells of 8 x 8 pixels: a cell is one byte wide in each of the
 * EGA's planes. Every drawing call in gfx.c marks the cells it draws on (screen_marks), so
 * nothing that draws has to remember to: the marking can't be forgotten. /CHECKCELLS
 * checks it (below).
 *
 * Frames are drawn into four buffers in turn. The DOS build shows a frame on one of three
 * pages (or two), so the buffer a page last showed is never the one being drawn: it's still
 * there to compare with, for free. Each buffer keeps its own books:
 *   drawn   the cells drawn on, over the sheet, when it was last drawn;
 *   owed    the cells whose sheet changed since (a tile broke, and was drawn again);
 *   camx, camy, valid   the camera it was drawn from, and whether those books can be
 *           trusted (a frame drawn from another camera, or another screen, can't be).
 *
 * A frame begins in the next buffer as the frame it last held: with the camera where it
 * was then, only the cells drawn on then, or owed, are copied back from the sheet, instead
 * of all of it (game_render). plat_present then knows that only cells drawn on in this
 * frame or in the page's last one, or owed by it, can differ from what the page shows, and
 * compares only those (plat_dos.c).
 */
#ifndef SCREEN_CELLS_H
#define SCREEN_CELLS_H

#include "common.h"

#define CELL     8
#define CELLS_X  (SCREEN_W / CELL)          /* 40 */
#define CELLS_Y  (SCREEN_H / CELL)          /* 25 */
#define CELLS    (CELLS_X * CELLS_Y)
#define SCREEN_FRAMES 4

typedef struct {
    unsigned char *fb;
    int camx, camy, valid;
    unsigned char drawn[CELLS];
    unsigned char owed[CELLS];
} ScreenFrame;

/* The buffers, with SCREEN_PAD bytes spare before and after: with the camera between two
 * bytes of the EGA's (hardware scrolling, plat_dos.c), a run is converted from up to 7
 * pixels before a line's start, or after its end, into the part pel panning hides. */
#define SCREEN_PAD 8
extern unsigned char screen_buffers[SCREEN_FRAMES][SCREEN_PAD + SCREEN_W * SCREEN_H + SCREEN_PAD];
extern ScreenFrame screen_frames[SCREEN_FRAMES];
extern int screen_current;                  /* the frame being drawn: gfx_fb is its fb */

/* Where gfx marks what it draws: the frame being drawn's drawn[], or nowhere (a scratch
 * array) while the sheet is being drawn, which isn't part of the frame. */
extern unsigned char *screen_marks;
#define SCREEN_MARK(x, y) (screen_marks[((y) >> 3) * CELLS_X + ((x) >> 3)] = 1)

void screen_mark(int x, int y, int w, int h);     /* a rectangle drawn on (clipped) */
void screen_change(int x, int y, int w, int h);   /* its sheet changed, this frame (clipped) */
void screen_marking(int on);                      /* 0: marks go nowhere */

/* A frame from the camera at (camx, camy) begins in the next buffer: gfx_fb points at
 * it. Returns 1 if it holds a frame from the same camera whose books can be trusted, so it
 * can be begun by putting back only some cells (screen_restore says which); 0 if it must
 * be begun whole. Call it after the sheet has been brought up to date (screen_change). */
int  screen_begin(int camx, int camy);
/* The cells to put back from the sheet, after screen_begin returned 1. */
extern unsigned char screen_restore[CELLS];
/* The frame is drawn. valid: 1 if it was begun from the sheet (its books hold), 0 if not. */
void screen_end(int valid);
/* Another screen (the register) has drawn into gfx_fb: no frame's books hold. */
void screen_invalidate(void);
int  screen_frame_of(const unsigned char *fb);    /* which of the frames, or -1 */

/* /CHECKCELLS: after each frame, check that every pixel differing from the sheet is in a
 * cell marked drawn on. Something drawn without marking would leave a ghost on the
 * screen; this finds it the frame it happens. Counts the cells that fail. It also draws
 * each screenful of the sheet that tiles changed in again whole, and counts the tiles that
 * don't match it (sheet.c). */
extern int screen_check;
extern long screen_check_failures;

#endif
