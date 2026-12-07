/* gfx.h: drawing into a frame, in the EGA's own format: four bit planes.
 *
 * The EGA keeps a pixel's colour (0..15) as four bits, one in each of four planes, and a
 * byte of a plane is 8 pixels side by side (bit 7 the leftmost). A frame here is laid out
 * the same way, so it goes to the card as it is, with nothing to convert: a 32-bit word
 * (Planes) is 8 pixels, its byte p their bits in plane p. A frame is SCREEN_H lines of
 * FRAME_WORDS words, of which 41 are used (320 pixels, panned up to 7): word b of a line is
 * byte b of that line in each plane of video memory. 64, not 41, so that a line's start is
 * y << 6: y * 41 is a multiply, a dozen or more clocks on a 386, for every pixel drawn.
 *
 * A frame is fixed to the world, not to the screen: its word 0 starts at the camera's x
 * rounded down to 8, and the screen starts gfx_pan pixels into it (the camera's x & 7; the
 * EGA's pel panning shows it from there). So the level's sheet copies into it in whole
 * words, and two frames from cameras a few pixels apart line up word for word. Drawing
 * calls still take screen pixels, and clip to the screen; they add the panning themselves.
 *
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

typedef unsigned int Planes;    /* 8 pixels: byte p is plane p, bit 7 of each the leftmost */
#define FRAME_WORDS 64          /* a line, in memory: 41 words cover 320 pixels panned */
#define FRAME_SHOWN 41          /* ... the words of it that can be on the screen */
#define FRAME_SIZE  (FRAME_WORDS * SCREEN_H)

/* The frame being drawn, and where the screen starts in it (0..7 pixels in). It's kept from
 * one frame to the next: a frame begins as the last one, with what was drawn over the sheet
 * put back (screen.h). Every drawing call here marks the cells it draws on. */
extern Planes *gfx_frame;
extern int gfx_pan;
/* Which pattern of the four plane bits each colour is (and back). The EGA shows a pattern
 * through its palette register of that number, which plat_dos.c sets to the colour; so the
 * choice is free, and it's made so that what's drawn on the paper changes as few planes as
 * possible, since each plane is a separate write to the card: the paper (blue) is 0000,
 * light blue, light cyan, white and light red one bit each, yellow and light green two. In
 * the BIOS's order (a colour's pattern is its number), a yellow spark on blue paper
 * changed all four planes. */
extern const unsigned char gfx_pattern[16], gfx_colour_of[16];
/* Colour c in all 8 pixels of a word: 0xFF in each plane's byte where its pattern has
 * that bit. */
extern const Planes gfx_ink[16];
/* The 8 pixels' masks: bit 7 - i of every byte, for the pixel i in from a word's left. */
#define GFX_PIXEL_MASK(i) (0x80808080u >> (i))
/* Where screen pixel (x, y) is: its word, and its mask in that word. */
#define GFX_WORD(x, y) (gfx_frame + (y) * FRAME_WORDS + (((x) + gfx_pan) >> 3))
#define GFX_MASK(x)    GFX_PIXEL_MASK(((x) + gfx_pan) & 7)
/* Colour the pixels of *p that mask m has, with ink, leaving the others. */
#define GFX_PUT(p, m, ink) (*(p) ^= (*(p) ^ (ink)) & (m))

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
/* The same, its pattern begun phase pixels in (0 to on + off - 1): to draw part of a
 * dashed line exactly as the whole would have it. */
void gfx_dashed_line_from(int x0, int y0, int x1, int y1, int c, int on, int off, int phase);
void gfx_box(int x, int y, int w, int h, int c);                     /* an outline */
void gfx_circle(int cx, int cy, int r, int c);                       /* an outline */
void gfx_dotted_circle(int cx, int cy, int r, int c);  /* one point in three */
void gfx_thick_line(int x0, int y0, int x1, int y1, int thick, int c);
void gfx_disc(int cx, int cy, int r, int c);
void gfx_tile(int x, int y, const unsigned char *src);  /* an 8x8 block of colours */
int  gfx_text(int x, int y, const char *s, int c);      /* 3x5 font, 4 px a char; returns width */
int  gfx_text_width(const char *s);
/* Text on a patch of plain paper (blue): the same as gfx_rect(x - 1, y - 1, w + 1, 7,
 * C_BLUE) then gfx_text(x, y, s, c), w its width, but each word written once. */
void gfx_label(int x, int y, const char *s, int c);
int  gfx_text_big(int x, int y, const char *s, int c);  /* twice the size: 8 px a char */

/* An 8x8 pattern in colour c: rows[r] bit 7 - i set for each pixel i of row r drawn
 * (the others left as they are). On a tile's place it's a word a row. */
void gfx_ink_tile(int x, int y, const unsigned char rows[8], int c);

/* An 8x8 block of colours (gfx_tile's) as plane words, a row a word, as if at a word's start. */
void gfx_pack_tile(const unsigned char *src, Planes rows[8]);
/* One drawn from them: the same as gfx_tile with the colours it was packed from. */
void gfx_tile_packed(int x, int y, const Planes rows[8]);

/* A rectangle of the frame kept, and put back: for drawings that are dear to make and
 * often the same (the HUD's bar). buf needs GFX_SAVE_WORDS(w, h) words. What's put back is
 * the rectangle's pixels as they were; it's only the same picture with the same panning,
 * so keep gfx_pan with it. gfx_load marks the cells, as drawing would. */
#define GFX_SAVE_WORDS(w, h) (((w) / 8 + 2) * (h))
void gfx_save(int x, int y, int w, int h, Planes *buf);
void gfx_load(int x, int y, int w, int h, const Planes *buf);

/* A frame as the screen shows it, a byte a pixel (a colour 0..15), into out (320 x 200):
 * for screenshots and recordings. */
void gfx_unpack(const Planes *frame, int pan, unsigned char *out);

#endif
