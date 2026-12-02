/* screen.h: the frames being drawn, and which parts of the screen each one changed, so
 * only those are drawn again and sent to the EGA.
 *
 * What changed is kept by the line, in blocks of 32 pixels: each of a frame's 200 lines has
 * a mask of 11 bits, one for each 4 of its words (gfx.h), of which 41 can be on the screen.
 * So a dimension line drawn across the screen marks its one line, and a label the 7 lines
 * of its patch. Every drawing call in gfx.c marks what it draws on (screen_marks), so
 * nothing that draws has to remember to: the marking can't be forgotten. /CHECKCELLS
 * checks it (below). A word not drawn on but in a marked block is the sheet's, as every
 * word not drawn on is: so putting back or comparing a whole block is always right.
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

/* A line's marks: bit k for words 4k to 4k + 3. */
typedef unsigned short LineMarks;
#define MARK_BLOCKS 11
#define MARKS_ALL ((LineMarks)((1u << MARK_BLOCKS) - 1))
/* The bits for words a to b (0 <= a <= b <= 43). */
#define MARK_WORDS(a, b) ((LineMarks)((2u << ((b) >> 2)) - (1u << ((a) >> 2))))
/* For each mask, its runs of words, as (first, end) pairs of bytes, clipped to the 41 that
 * can be on the screen, ended by a pair of zeros: 16 bytes a mask (planar.asm reads it). */
extern unsigned char screen_runs[1 << MARK_BLOCKS][16];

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
#define SCREEN_MARK(x, y) (screen_marks[y] |= (LineMarks)(1u << (((x) + gfx_pan) >> 5)))

void screen_mark(int x, int y, int w, int h);     /* a rectangle drawn on (clipped) */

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
