/* annotate.h: the drawing's annotations: what makes the blueprint useful to play with.
 *
 *  - The aim line: dashed from the gun to whatever it will hit, labelled with what that is
 *    and its hit points, so you can see a wall's weak point before you shoot it.
 *  - The cone a shotgun or flamer covers.
 *  - Dimensions on the level: ledges' undersides and walls' faces, in the level's units.
 *  - Tags on enemies: what they are and their hit points.
 *  - The gas's density, at its densest; a warning on tiles about to fall.
 *  - The exploded view: for a few seconds after a body dies, its parts are numbered with
 *    balloons on leader lines, and a parts list shows in the corner.
 *
 * All of it is drawn from what the game already knows; none of it changes the game.
 */
#ifndef ANNOTATE_H
#define ANNOTATE_H

void annotate_clear(void);
void annotate_death(int serial, const char *name);     /* starts an exploded view */
void annotate_update(void);                             /* a tick: views time out */
void annotate_draw(int camx, int camy);
/* Something drawn at screen (x, y), w by h, that labels drawn after it should keep off. */
void annotate_claim(int x, int y, int w, int h);

#endif
