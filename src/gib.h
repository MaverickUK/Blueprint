/* gib.h: pieces that tumble: severed limbs and heads, dropped guns, falling blocks.
 *
 * A gib is a thick line segment (a length, a thickness and an angle) with a velocity and
 * a spin. It collides as the box around it, and only turns if the turned box is free,
 * so a long piece tips over rather than sinking into the floor. Gibs vanish after a few
 * seconds so that the level doesn't fill up with them.
 *
 * A falling block is a gib too: a tile that lost its support. It crushes any body it
 * falls on, and shatters when it lands.
 */
#ifndef GIB_H
#define GIB_H

#define MAX_GIBS 96

/* What a gib is, for the exploded view: a body's PART_ bits (body.h), or these. */
#define GIB_GUN   32
#define GIB_TORSO 64

typedef struct {
    int x, y, vx, vy;           /* fixed point */
    int angle;                  /* byte angle * 16, so slow spins still turn */
    int spin;                   /* in 1/16ths of a byte angle a tick */
    int len, thick;             /* pixels */
    int colour;
    int life, bleed;            /* ticks */
    int resting;
    int owner;                  /* the serial number of the body it came off, or 0 */
    int num;                    /* its number in that body's exploded view */
    int part;                   /* PART_ bits, GIB_GUN or GIB_TORSO */
    int block;                  /* a falling block: its material (world.h), else 0 */
} Gib;

/* Returns the new gib, so the caller can fill in owner, num, part or block. When the pool
 * is full, the gib closest to vanishing makes way. */
Gib *gib_spawn(int x, int y, int vx, int vy, int angle, int spin, int len, int thick,
               int colour, int life, int bleed);
void gibs_clear(void);
void gibs_update(void);
void gibs_draw(int camx, int camy, int frame);
void gibs_push(int x, int y, int radius, int force);   /* a blast: x, y fixed, radius pixels */
int  gib_count(void);
const Gib *gib_at(int i);

#endif
