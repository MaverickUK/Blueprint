/* fx.h: explosions, flashes, screen shake, and bursts of particles. */
#ifndef FX_H
#define FX_H

extern int fx_shake;    /* pixels the screen shakes by, dying away */

void fx_clear(void);
/* A blast at (x, y) fixed: damages tiles and bodies within radius pixels (less further out),
 * throws bodies and gibs with force (fixed px/tick at the centre), lights fires. sparks is
 * roughly how many particles it makes. */
void fx_explode(int x, int y, int radius, int damage, int force, int sparks);
void fx_gas_explode(int tx, int ty);        /* gas ignition at a tile centre */
void fx_flash(int x, int y, int radius, int life);
void fx_blood(int x, int y, int vx, int vy, int count);
void fx_sparks(int x, int y, int vx, int vy, int count, int colour);
void fx_update(void);
void fx_draw(int camx, int camy, int frame);

#endif
