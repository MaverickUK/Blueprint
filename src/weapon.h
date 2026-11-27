/* weapon.h: the guns, and what they fire.
 *
 * A weapon is a profile, a row of numbers: how often it fires, how many pellets and how
 * spread, how fast, how hard they hit, and how much recoil pushes the shooter back.
 * Recoil is real velocity: a shotgun fired at the floor lifts you, a rocket can fly you.
 */
#ifndef WEAPON_H
#define WEAPON_H

enum { W_PISTOL, W_SHOTGUN, W_MACHINEGUN, W_ROCKET, W_FLAMER, WEAPON_COUNT };
enum { PROJ_BULLET, PROJ_ROCKET, PROJ_FLAME };

typedef struct {
    const char *name;
    int cooldown;       /* ticks between shots */
    int pellets;        /* projectiles a shot */
    int spread;         /* how far each may stray: sideways per forward, out of 256 */
    int speed;          /* fixed px/tick */
    int speed_var;      /* +/- this, at random */
    int damage;         /* a bullet's, or a rocket's at the centre of its blast */
    int recoil;         /* fixed px/tick pushed back a shot */
    int proj;           /* PROJ_ */
    int life;           /* ticks a projectile lasts: the range */
    int knock;          /* of a bullet's velocity, out of 256, given to what it hits */
    int shells;         /* throws out a cartridge */
    unsigned char colour;
    unsigned char gun_len, gun_thick;
} Weapon;

extern const Weapon weapons[WEAPON_COUNT];

#define MAX_PROJS 160

struct Body;
void weapon_fire(struct Body *b);
void projs_clear(void);
void projs_update(void);
void projs_draw(int camx, int camy, int frame);

#endif
