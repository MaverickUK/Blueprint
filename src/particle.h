/* particle.h: thousands of pixels with physics: sparks, blood, debris, smoke and fire.
 *
 * Particles are only for show, but fire particles light gas and wood they touch.
 */
#ifndef PARTICLE_H
#define PARTICLE_H

enum {
    P_SPARK,    /* bounces off walls, sometimes turning to smoke */
    P_BLOOD,    /* bounces once or twice, then sticks where it lands */
    P_DEBRIS,   /* a chip of a broken tile: bounces, settles, fades */
    P_SMOKE,    /* rises and drifts */
    P_FIRE,     /* rises, lights gas and wood, burns out to smoke */
    P_SHELL,    /* a spent cartridge thrown from a gun */
    P_CHUNK,    /* a 4x4 piece of a broken door: bounces, settles, fades */
    P_TYPES
};

#define MAX_PARTICLES 800

void particles_clear(void);
/* x, y, vx, vy fixed point; life in ticks; colour 0 to use the type's own */
void particle_spawn(int type, int x, int y, int vx, int vy, int life, int colour);
void particles_update(void);
void particles_draw(int camx, int camy, int frame);
int  particle_count(void);

#endif
