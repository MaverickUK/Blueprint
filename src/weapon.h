/* weapon.h: the guns, and what they fire.
 *
 * A weapon is a profile, a row of numbers: how often it fires, how many pellets and how
 * spread, how fast, how hard they hit, and how much recoil pushes the shooter back.
 * Recoil is real velocity: a shotgun fired at the floor lifts you, a rocket can fly you.
 */
#ifndef WEAPON_H
#define WEAPON_H

enum { W_PISTOL, W_SHOTGUN, W_MACHINEGUN, W_ROCKET, W_FLAMER, W_GRENADE, W_LASER, W_TNT, WEAPON_COUNT };
enum { PROJ_BULLET, PROJ_ROCKET, PROJ_FLAME, PROJ_GRENADE, PROJ_LASER, PROJ_TNT };

/* A grenade flies in an arc: gravity pulls it down by this much each tick (fixed point),
 * a little less than a body's, so it carries. It bounces off what it hits, keeping
 * GRENADE_BOUNCE/256 of its speed, and goes off when its fuse (the weapon's life) runs out,
 * or at once if it hits an enemy. annotate.c draws the same arc ahead of it. */
#define GRENADE_GRAVITY 36
#define GRENADE_BOUNCE  110
#define GRENADE_RADIUS  26

/* TNT: a charge, thrown in a short arc (falling as a grenade does), that sticks to the first
 * solid thing it touches, floor, wall or ceiling, and goes off when its fuse (the weapon's
 * life, in ticks) runs out: a blast of TNT_RADIUS. If what it's stuck to goes, it falls
 * again. A blast that reaches a charge sets it off a moment later, sooner the nearer it
 * was, so charges in a row go one after another; a bullet sets it off at once. They're not
 * projectiles but a pool of their own, MAX_CHARGES: one more can't be thrown while it's full. */
#define TNT_RADIUS  40
#define TNT_FORCE   FIX(6)
#define MAX_CHARGES 6
#define TNT_RING    (TNT_RADIUS + 8)    /* drawn round it: how far its blast reaches a body's
                                         * middle (bodies_blast), so outside it, you're safe */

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
    int life;           /* ticks a projectile lasts: the range (the laser's: pixels) */
    int knock;          /* of a bullet's velocity, out of 256, given to what it hits */
    int shells;         /* throws out a cartridge */
    unsigned char gun_len, gun_thick;   /* how it's drawn */
    int pickup;         /* shots a pickup of it gives you (pickup.h); the pistol's never run out.
                         * The laser's are ticks of beam: it takes one each tick it's on; TNT's, charges */
} Weapon;

extern const Weapon weapons[WEAPON_COUNT];

#define MAX_PROJS 160

/* The player's shots left of each weapon: AMMO_INFINITE for the pistol (and everything in
 * free play), 0 for a weapon not picked up. weapon_fire takes one a shot, and puts the
 * pistol back in your hands when a weapon runs dry. */
#define AMMO_INFINITE -1
extern int player_ammo[WEAPON_COUNT];

/* The laser is a beam, not a projectile: there at once, from the muzzle to what stops it,
 * each tick the trigger's held. It's traced a pixel at a time, turned by mirrors (MF_MIRROR),
 * through glass and frames, to the first solid tile, body, raised shield, part of the boss
 * or furniture; it goes no further than the weapon's life in pixels, and turns at most
 * BEAM_BOUNCES times. */
#define BEAM_BOUNCES 8
enum { BEAM_NOTHING, BEAM_TILE, BEAM_BODY, BEAM_SHIELD, BEAM_BOSS, BEAM_PROP };

struct Body;
typedef struct {
    int n;                          /* points: the muzzle, each turn, the end */
    int x[BEAM_BOUNCES + 2], y[BEAM_BOUNCES + 2];      /* world pixels */
    int hit;                        /* BEAM_: what stopped it */
    int tx, ty;                     /* the tile, for BEAM_TILE */
    struct Body *body;              /* BEAM_BODY, BEAM_SHIELD */
    int part;                       /* BEAM_BOSS: which */
    int prop;                       /* BEAM_PROP: which, from 0 */
    int dx, dy;                     /* its way at the end, a unit vector (256) */
} BeamPath;

/* The beam from (x, y), world pixels, along the unit vector (dx, dy) (256 long), fired by
 * team, as far as reach pixels. Only looks: what it does is weapon_fire's. ignite: light
 * the gas it passes through (the game's; the aim line's look mustn't). */
void beam_trace(int x, int y, int dx, int dy, int team, int reach, int ignite, BeamPath *out);
/* Where a body's shots start, world pixels: short of anything solid in the way. */
void weapon_muzzle(const struct Body *b, int *x, int *y);
/* b's beam, if it's on (fired this tick or the last): the path the game traced, which the
 * aim line uses then rather than tracing it again. 0 if it's off. */
const BeamPath *weapon_beam_path(const struct Body *b);

void weapon_fire(struct Body *b);
/* A projectile of a team (body.h) at (x, y), moving (vx, vy), all fixed point: what
 * weapon_fire makes, for things that aren't bodies (the boss) to fire too. */
void proj_spawn(int kind, int team, int x, int y, int vx, int vy, int life, int damage, int knock);
/* Are there charges of TNT in the box (x0, y0) to (x1, y1), world pixels (control.h: one
 * weighs down a plate, or keeps a gate from shutting)? */
int charges_in(int x0, int y0, int x1, int y1);
/* A blast at (x, y), fixed, of radius pixels: the charges inside it go off soon after. */
void charges_blast(int x, int y, int radius);
void projs_clear(void);
void projs_update(void);
void projs_draw(int camx, int camy, int frame);

#endif
