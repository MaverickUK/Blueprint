/* sheet.h: the level's drawing that doesn't change, drawn once and kept.
 *
 * Most of a frame is the same every time: the paper and its grid, the back walls, the
 * rooms' labels, the background drawings and the tiles. Redrawn every frame, that was most
 * of the drawing. So the whole level's worth of it is drawn once, as the level starts, into
 * a picture the size of the level (the sheet), in plane words as a frame is (gfx.h), and
 * each frame starts as a copy of the part the camera sees: 32,800 bytes copied instead of
 * thousands of small drawings. When the camera hasn't moved, not even that: only the words
 * drawn over last frame are copied back (sheet_draw_marked, screen.h).
 *
 * What changes is drawn over that, each frame: clouds and birds, creaking tiles, fire, gas,
 * the belts' chevrons, furniture, and everything that moves. When a tile's look changes
 * (it breaks, cracks further, or a neighbour goes, changing its outline), world.c marks it,
 * and before the next frame the sheet is drawn again round the tiles marked.
 *
 * If there isn't the memory for it (the biggest level needs 320 KB), everything is drawn
 * every frame.
 */
#ifndef SHEET_H
#define SHEET_H

#include "screen.h"

void sheet_build(void);                 /* the level, as it starts */
void sheet_free(void);
void sheet_mark(int tx, int ty);        /* tile (tx, ty)'s look has changed */
void sheet_mark_tile(int tx, int ty);   /* ... and not its outline: its water */
/* Draws the marked tiles again, before a frame, and marks where they are on the screen as
 * changed (screen.h), for a camera at (viewx, viewy). */
void sheet_refresh(int viewx, int viewy);
void sheet_draw(int camx, int camy);    /* the frame begins: the sheet, as the camera sees it */
int  sheet_covers(int camx, int camy);  /* there's a sheet, and all the screen is on it */
/* Puts the sheet back in the frame's words marked in marks (screen.h), and nowhere else:
 * the frame begins as the one its buffer last held, with what was drawn over the sheet
 * taken away. Only when sheet_covers(camx, camy). */
void sheet_draw_marked(int camx, int camy, const LineMarks *marks);
/* For /CHECKCELLS (screen.h): the lines with words not marked in drawn that differ from
 * the sheet. */
int  sheet_check_marked(int camx, int camy, const LineMarks *drawn);
/* Puts back the opaque tiles in the rectangle (x0, y0) to (x1, y1), world pixels, over
 * whatever moving background was drawn there: a cloud passes behind a building. */
void sheet_restore(int x0, int y0, int x1, int y1, int camx, int camy);

#endif
