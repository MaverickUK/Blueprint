/* screen.h: the frames being drawn, and which parts of the screen each one changed, so
 * only those are drawn again and sent to the EGA.
 *
 * What changed is kept by the word (8 pixels across) and the line: each of a frame's 200
 * lines has a mask of 41 bits, one for each of its words that can be on the screen
 * (gfx.h): bit w of marks[y][w >> 5]. So a dimension line drawn across the screen marks
 * its one line, not 8, and a label the 5 lines of its letters. Every drawing call in gfx.c
 * marks what it draws on (screen_marks), so nothing that draws has to remember to: the
 * marking can't be forgotten. /CHECKCELLS checks it (below).
 *
 * Frames are drawn into four buffers in turn. The DOS build shows a frame on one of three
 * pages, so the buffer a page last showed is never the one being drawn: it's still there
 * to compare with, for free. Each buffer keeps its own books:
 *   drawn   the words drawn on, over the sheet, when it was last drawn;
 *   owed    the words whose sheet changed since (a tile broke, and was drawn again);
 *   camx, camy, pan, valid   the camera it was drawn from (and its x & 7), and whether
 *           those books can be trusted (a frame from another screen can't be).
 *
 * A frame begins in the next buffer as the frame it last held: with the camera where it
 * was then, only the words drawn on then, or owed, are copied back from the sheet, instead
 * of all of it (game_render). plat_present then knows that only words drawn on in this
 * frame or in the page's last one, or owed by it, can differ from what the page shows, and
 * compares only those (plat_dos.c).
 */
#ifndef SCREEN_MARKS_H
#define SCREEN_MARKS_H

#include "common.h"
#include "gfx.h"

#define SCREEN_FRAMES 4

/* A line's marks: words 0 to 31 in [0], 32 to 40 in [1]. */
typedef unsigned LineMarks[2];
#define MARKS_LOW  0xFFFFFFFFu              /* every word: [0] */
#define MARKS_HIGH ((1u << (FRAME_SHOWN - 32)) - 1)     /* [1]: words 32 to 40 */

typedef struct {
    Planes *frame;
    int camx, camy, pan, valid;
    LineMarks drawn[SCREEN_H];
    LineMarks owed[SCREEN_H];
    /* Its band (screen_band): its first band_lines lines hold picture band, drawn with
     * panning band_pan; and whether they were kept, not put back, as it began. */
    unsigned band;
    int band_lines, band_pan, band_kept, band_said;
} ScreenFrame;

extern Planes screen_buffers[SCREEN_FRAMES][FRAME_SIZE];
extern ScreenFrame screen_frames[SCREEN_FRAMES];
extern int screen_current;                  /* the frame being drawn: gfx_frame is its frame */

/* Where gfx marks what it draws: the frame being drawn's drawn[], or nowhere (a scratch
 * array) while the sheet is being drawn, which isn't part of the frame. */
extern LineMarks *screen_marks;
/* Screen pixel (x, y), known to be on the screen, drawn on. */
#define SCREEN_MARK(x, y) \
    (screen_marks[y][((x) + gfx_pan) >> 8] |= 1u << ((((x) + gfx_pan) >> 3) & 31))

void screen_mark(int x, int y, int w, int h);     /* a rectangle drawn on (clipped) */
/* Words a to b of a line (0 <= a <= b <= 63) as a line's two marks: from[a] & to[b] in
 * each half. Tables: shifts by a number not known till it runs cost, and this is for every
 * rectangle drawn. */
extern const unsigned screen_from[2][64], screen_to[2][64];
void screen_change(int x, int y, int w, int h);   /* its sheet changed, this frame (clipped) */
void screen_marking(int on);                      /* 0: marks go nowhere */

/* A band across the top of the frame: its first lines covered wholly by a picture that's
 * the same whenever serial is (and the panning): the HUD's bar, drawn last. Returns 1 if
 * this buffer holds that picture there already, and nothing has been drawn over it this
 * frame: then it needn't be drawn again. Either way the band isn't marked: the sheet isn't
 * put back under it as a frame begins (the band will cover it), and it isn't compared with
 * a page whose frame has the same band, from the same camera (plat_dos.c). Every frame
 * begun with screen_begin must say its band, before it's drawn. */
int  screen_band(int lines, unsigned serial);

/* A frame from the camera at (camx, camy) begins in the next buffer: gfx_frame points at
 * it, and gfx_pan is the camera's x & 7. Returns 1 if it holds a frame from the same
 * camera whose books can be trusted, so it can be begun by putting back only some words
 * (screen_restore says which); 0 if it must be begun whole. Call it after the sheet has
 * been brought up to date (screen_change). */
int  screen_begin(int camx, int camy);
/* The words to put back from the sheet, after screen_begin returned 1. */
extern LineMarks screen_restore[SCREEN_H];
/* The frame is drawn. valid: 1 if it was begun from the sheet (its books hold), 0 if not. */
void screen_end(int valid);
/* Another screen (the register) is to be drawn into gfx_frame, unpanned: no frame's books
 * hold, and gfx_pan is 0. */
void screen_invalidate(void);
int  screen_frame_of(const Planes *frame);        /* which of the frames, or -1 */

/* /CHECKCELLS: after each frame, check that every pixel differing from the sheet is in a
 * word marked drawn on. Something drawn without marking would leave a ghost on the
 * screen; this finds it the frame it happens. Counts the lines that fail. It also draws
 * each screenful of the sheet that tiles changed in again whole, and counts the tiles that
 * don't match it (sheet.c). */
extern int screen_check;
extern long screen_check_failures;

#endif
