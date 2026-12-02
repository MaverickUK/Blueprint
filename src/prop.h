/* prop.h: things drawn into the level from its background layer (after "@BACK" in the
 * level file).
 *
 * Background props are part of the drawing behind: trees and lampposts outside, ceiling
 * lights, pictures, bookcases and plants inside. Nothing touches them.
 *
 * Furniture stands in front of the back wall: tables, chairs, desks and filing cabinets.
 * Bodies walk past it, but shots and blasts hit it, so it's cover; the wooden pieces burn.
 * Broken, the lines of its drawing fly apart as pieces. If the floor under it goes, it
 * falls apart.
 */
#ifndef PROP_H
#define PROP_H

void props_reset(void);                 /* everything from the background layer, as loaded */
void props_update(void);                /* a tick: fire, and what's lost its floor */
/* What to draw:
 *   PROPS_STATIC     the background that never changes, with the rooms' labels;
 *   PROPS_FURNITURE  the furniture, as it looks now: drawn over the tiles. Both of these
 *                    are kept in the sheet (sheet.c): when a piece's look changes (it
 *                    breaks, or gets badly damaged and fainter), its tiles are marked, and
 *                    the sheet is drawn again there;
 *   PROPS_MOVING     the background that moves (clouds, birds, the flare's flame);
 *   PROPS_FRONT      what changes every frame on the furniture: its fire. */
enum { PROPS_STATIC, PROPS_FURNITURE, PROPS_MOVING, PROPS_FRONT };
void props_draw(int camx, int camy, int which, int frame);

/* Furniture at pixel (px, py): its number + 1, or 0. */
int  prop_at(int px, int py);
int  prop_cell(int tx, int ty);     /* 0 if no prop is in tile (tx, ty): prop_at is 0 there */
void prop_damage(int n, int dmg, int ivx, int ivy);     /* n from prop_at, minus 1 */
void prop_ignite(int n);
void prop_label(int n, char *buf);      /* "desk 30/40" */
int  prop_weak(int n);                  /* a third left or less */
/* A blast at (x, y), fixed point, reaching radius pixels. */
void props_blast(int x, int y, int radius, int damage);

#endif
