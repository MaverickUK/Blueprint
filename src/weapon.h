/* weapon.h: the guns, and what they fire.
 *
 * A weapon is a profile, a row of numbers: how often it fires, how many pellets and how
 * spread, how fast, how hard they hit, and how much recoil pushes the shooter back.
 * Recoil is real velocity: a shotgun fired at the floor lifts you, a rocket can fly you.
 */
#ifndef WEAPON_H
#define WEAPON_H

enum { W_PISTOL, W_SHOTGUN, W_MACHINEGUN, W_ROCKET, W_FLAMER, W_GRENADE, WEAPON_COUNT };
enum { PROJ_BULLET, PROJ_ROCKET, PROJ_FLAME, PROJ_GRENADE };

/* A grenade flies in an arc: gravity pulls it down by this much each tick (fixed point),
 * a little less than a body's, so it carries. It bounces off what it hits, keeping
 * GRENADE_BOUNCE/256 of its speed, and goes off when its fuse (the weapon's life) runs out,
 * or at once if it hits an enemy. annotate.c draws the same arc ahead of it. */
#define GRENADE_GRAVITY 36
#define GRENADE_BOUNCE  110
#define GRENADE_RADIUS  26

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
    unsigned char gun_len, gun_thick;   /* how it's drawn */
    int pickup;         /* shots a pickup of it gives you (pickup.h); the pistol's never run out */
} Weapon;

extern const Weapon weapons[WEAPON_COUNT];

#define MAX_PROJS 160

/* The player's shots left of each weapon: AMMO_INFINITE for the pistol (and everything in
 * free play), 0 for a weapon not picked up. weapon_fire takes one a shot, and puts the
 * pistol back in your hands when a weapon runs dry. */
#define AMMO_INFINITE -1
extern int player_ammo[WEAPON_COUNT];

struct Body;
void weapon_fire(struct Body *b);
/* A projectile of a team (body.h) at (x, y), moving (vx, vy), all fixed point: what
 * weapon_fire makes, for things that aren't bodies (the boss) to fire too. */
void proj_spawn(int kind, int team, int x, int y, int vx, int vy, int life, int damage, int knock);
void projs_clear(void);
void projs_update(void);
void projs_draw(int camx, int camy, int frame);

#endif
