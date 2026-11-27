/* gib.h: pieces that tumble: severed limbs and heads, dropped guns, fallen doors.
 *
 * A gib is a thick line segment (a length, a thickness and an angle) with a velocity and
 * a spin. It collides as the box around it, and only turns if the turned box is free,
 * so a door tips over rather than sinking into the floor. Gibs vanish after a few seconds
 * so that the level doesn't fill up with them.
 */
#ifndef GIB_H
#define GIB_H

#define MAX_GIBS 80

/* x, y, vx, vy fixed point; angle a byte angle; spin in 1/16ths of one a tick;
 * len and thick in pixels; colour2, if not 0, a stripe down the middle; bleed in ticks. */
void gib_spawn(int x, int y, int vx, int vy, int angle, int spin, int len, int thick,
               int colour, int colour2, int life, int bleed);
void gibs_clear(void);
void gibs_update(void);
void gibs_draw(int camx, int camy, int frame);
void gibs_push(int x, int y, int radius, int force);   /* a blast: x, y fixed, radius pixels */
int  gib_count(void);

#endif
