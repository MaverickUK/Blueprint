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

/* The frame being drawn. A pointer, because the DOS build keeps a few frames and draws each
 * new one into whichever isn't still needed (see plat_present); every frame is drawn whole. */
extern unsigned char *gfx_fb;
/* Where the camera was for this frame, world pixels (0, 0 for screens that don't scroll).
 * Only a hint for plat_present: when it has moved, nearly everything has, so comparing
 * the frame with the last one is no use. It never changes what's shown. */
extern int gfx_camx, gfx_camy;
/* The rows that show the level, top to bottom - 1: the rest is the HUD, or the letterbox's
 * bands, which don't move with the camera (all of it, for screens that don't scroll). Labels
 * keep inside them, and plat_present still compares the rest when the camera moves. */
extern int gfx_view_top, gfx_view_bottom;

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
int  gfx_text_width(const char *s);
int  gfx_text_big(int x, int y, const char *s, int c);  /* twice the size: 8 px a char */

#endif
