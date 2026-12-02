#ifndef LIVE_H
#define LIVE_H
#include "gfx.h"
#include "world.h"
#define STRIDE 42
typedef unsigned int PlaneWord;
/* Which pattern of the four plane bits a colour is, in video memory and in plane words, and
 * which colour a pattern is. The card's palette registers show each pattern as its colour
 * (plat_dos.c sets them), so the choice is free, and it's made to change as few planes as
 * possible when what's drawn on the paper comes and goes: the paper (blue) is 0000; light
 * blue, light cyan, light red and white are one bit each; yellow is light red's bit and
 * light cyan's; light green two more. With the BIOS's own order (a colour's number is its
 * pattern), a yellow pixel on blue paper changed all four planes, and each plane is a
 * separate write to the card: over the gas-fire scene, 2,160 plane bytes a frame; with
 * this order, 1,430. */
extern const unsigned char plane_code[16], plane_colour[16];
extern PlaneWord canvas[200][STRIDE];
/* Each bit covers four planar words (32 pixels) on one scanline. */
typedef unsigned short RowDamage;
typedef struct { unsigned char first, end; } DamageRun;
/* A mask's runs, at most six, then a pair of zeros (planes.asm reads them to that), 16 bytes. */
typedef struct { DamageRun runs[7]; unsigned char count, spare; } DamageRuns;
extern RowDamage live_dirty[200], damage_from[STRIDE], damage_until[STRIDE+1];
extern DamageRuns damage_runs[2048];
#define DAMAGE_RANGE(first,end) (damage_from[first] & damage_until[end])
extern int direct_requested, live_ready;
int live_prepare(void);
void live_forget(void);
void live_invalidate_pages(void);
int live_available(void);
void live_unpack(unsigned char *out);
void live_begin(void);
void live_tile_update(int tx,int ty,const unsigned char *data);
void live_restore(int x,int y,int w,int h);
void live_hud(int save);
/* The HUD's bar on the canvas, for plat_dos.c's pages: how many lines at the top hold it (0
 * when it isn't there), and a number that changes whenever it's a different bar. */
extern int live_hud_lines, live_hud_serial;
void live_ink_tile(int x,int y,const unsigned char *rows);
/* A burning tile's flames at (x, y), as world.c's draw_flames draws them with gfx calls. */
void live_flames(int x,int y);
/* An 8x8 tile already packed into plane words (live_pack_tile), wholly on the screen. */
void live_pack_tile(const unsigned char *pixels,PlaneWord *rows);
void live_tile_rows(int x,int y,const PlaneWord *rows);
int live_present(int verify);
void live_damage_tile(int tx,int ty);
extern int direct_mode,direct_drawing;
void live_clear(int c);
int live_dimension(int a,int b,int at,int horizontal,int c);
void live_pixel(int x, int y, int c);
void live_rect(int x, int y, int w, int h, int c);
void live_dither_rect(int x, int y, int w, int h, int c, int phase);
void live_line(int x0, int y0, int x1, int y1, int c);
void live_dashed_line(int x0, int y0, int x1, int y1, int c, int on, int off);
void live_box(int x, int y, int w, int h, int c);
void live_circle(int cx, int cy, int r, int c);
void live_thick_line(int x0, int y0, int x1, int y1, int thick, int c);
void live_disc(int cx, int cy, int r, int c);
void live_tile(int x, int y, const unsigned char *src);
int live_text_advance(int x, int y, const char *s, int c);
void live_paper_label(int x, int y, const char *s, int w, int c);
int live_text_big_advance(int x, int y, const char *s, int c);
#endif

