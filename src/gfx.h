/* gfx.h: drawing into the frame buffer: 320x200, one byte (an EGA colour 0..15) a pixel.
 * Everything clips to the screen, so callers can draw things that are partly off it.
 */
#ifndef GFX_H
#define GFX_H

#include "common.h"

/* The 16 EGA colours (the default palette, the same as CGA's). */
enum {
    C_BLACK, C_BLUE, C_GREEN, C_CYAN, C_RED, C_MAGENTA, C_BROWN, C_LGREY,
    C_DGREY, C_LBLUE, C_LGREEN, C_LCYAN, C_LRED, C_LMAGENTA, C_YELLOW, C_WHITE
};

/* The frame being drawn. It's kept from one frame to the next: a frame begins as the last
 * one, with what was drawn over the sheet put back (screen.h). Every drawing call here
 * marks the cells it draws on. A pointer, so the sheet can be drawn somewhere else. */
extern unsigned char *gfx_fb;
/* Where the camera was for this frame, world pixels (0, 0 for screens that don't scroll). */
extern int gfx_camx, gfx_camy;
/* The rows that show the level, top to bottom - 1: the rest is the HUD, or the letterbox's
 * bands, which don't move with the camera (all of it, for screens that don't scroll). Labels
 * keep inside them. */
extern int gfx_view_top, gfx_view_bottom;
/* The part of the screen a drawing is needed for, x0 to x1 - 1 and y0 to y1 - 1: normally
 * all of it. The background's drawing (sheet.c) skips what lies wholly outside it, so a few
 * changed tiles can be drawn again without drawing a whole screenful. It isn't a clip: some
 * of what's drawn spills outside it, and outside it the drawing is left unfinished. */
extern int gfx_need_x0, gfx_need_y0, gfx_need_x1, gfx_need_y1;
/* Whether something covering x0..x1, y0..y1 (screen pixels, inclusive) is needed. */
#define GFX_NEEDED(x0, y0, x1, y1) \
    ((x1) >= gfx_need_x0 && (x0) < gfx_need_x1 && (y1) >= gfx_need_y0 && (y0) < gfx_need_y1)

void gfx_clear(int c);
void gfx_pixel(int x, int y, int c);
void gfx_rect(int x, int y, int w, int h, int c);
void gfx_dither_rect(int x, int y, int w, int h, int c, int phase);  /* every other pixel */
void gfx_line(int x0, int y0, int x1, int y1, int c);
void gfx_dashed_line(int x0, int y0, int x1, int y1, int c, int on, int off);
void gfx_box(int x, int y, int w, int h, int c);                     /* an outline */
void gfx_circle(int cx, int cy, int r, int c);                       /* an outline */
void gfx_thick_line(int x0, int y0, int x1, int y1, int thick, int c);
void gfx_disc(int cx, int cy, int r, int c);
void gfx_tile(int x, int y, const unsigned char *src);  /* an 8x8 block of colours */
int  gfx_text(int x, int y, const char *s, int c);      /* 3x5 font, 4 px a char; returns width */
void gfx_paper_label(int x, int y, const char *s, int w, int c); /* w = gfx_text_width(s) */
int  gfx_text_width(const char *s);
int  gfx_text_big(int x, int y, const char *s, int c);  /* twice the size: 8 px a char */

#endif
