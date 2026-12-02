/* boss.h: the boss: a machine drawn as an assembly of numbered parts.
 *
 * The first is the walker, TW-1: a hull on two reverse-jointed legs, with a chin gun, a
 * mortar pod and a cooling vent. Each part has its own hit points; the parts list in the
 * corner is the walker's health, and each part has a balloon with its number. Losing a part
 * takes away what it did: without a leg it falls (and its weight breaks what it lands on),
 * without the gun or the pod it stops firing them. The hull is its core, and it's armoured
 * until the vent is shot out; the vent can only be hit while it's open, for two seconds
 * after each salvo. Its numbers are in walker_spec and walker_parts[], in boss.c.
 *
 * There is at most one boss in a level: "T" (for TW-1) in the level file, feet on that tile.
 * (Not "W": that's wood.)
 */
#ifndef BOSS_H
#define BOSS_H

void boss_clear(void);
void boss_spawn(int tx, int ty);
void boss_update(void);
void boss_draw(int camx, int camy, int frame);
void boss_annotate(int camx, int camy);     /* the balloons, tag, parts list and notes */

/* The part at world pixel (px, py), or -1. */
int  boss_part_at(int px, int py);
int  boss_part_in_box(int px, int py);  /* the same, for a point known to be in boss_box's */
/* A box round all of it, world pixels: 0 if there's no boss. boss_part_at is -1 outside it. */
int  boss_box(int *x0, int *y0, int *x1, int *y1);
/* One of the player's projectiles (a PROJ_, with its damage) has hit part n at (x, y),
 * travelling (vx, vy): all fixed point. Rockets go off there. */
void boss_hit(int n, int kind, int damage, int x, int y, int vx, int vy);
/* A blast at (x, y) fixed: damages the parts within radius pixels. */
void boss_blast(int x, int y, int radius, int damage);
/* What the aim line says about part n, into buf; returns 1 if it's a warning (red). */
int  boss_label(int n, char *buf);
/* 1 while there's a boss still standing. */
int  boss_alive(void);
/* A line about the boss for the tours' progress, into buf; 0 if there's none. */
int  boss_status(char *buf);

#endif
