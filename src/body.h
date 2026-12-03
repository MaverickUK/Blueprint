/* body.h: the player and the enemies, who share everything but who's steering.
 *
 * A body is a box for physics and a set of parts for drawing: a head, two arms, two legs
 * on a torso. A hard enough hit to a part can take it off (enemies always; the player
 * only at critical health), and it flies away as a gib. Without a head, or both legs,
 * a body dies, and whatever is left falls apart.
 */
#ifndef BODY_H
#define BODY_H

enum {
    PART_HEAD = 1, PART_ARM_BACK = 2, PART_ARM_FRONT = 4, PART_LEG_BACK = 8,
    PART_LEG_FRONT = 16, PART_ALL = 31
};
#define PART_LEGS (PART_LEG_BACK | PART_LEG_FRONT)

enum { TEAM_PLAYER, TEAM_ENEMY };
enum { KIND_PLAYER, KIND_GRUNT, KIND_BRUTE, KIND_TROOPER, KIND_COUNT };

typedef struct {
    const char *name;
    int hp;
    int weapon;
    int speed;                  /* fastest walk, fixed px/tick */
    int jump;                   /* take-off speed, fixed px/tick */
    int skid;                   /* slowing a tick when turning round at a run; 0: no skid */
    int jet;                    /* jetpack thrust, fixed px/tick/tick; 0: no jetpack */
    int jet_rise;               /* the fastest the jetpack climbs, fixed px/tick */
    int fuel;                   /* the jetpack's tank, full: ticks of thrust */
    int shield;                 /* the shield's strength, new; 0: no shield */
    unsigned char ink;          /* the colour it's drawn in */
    int sight;                  /* pixels it can see */
    int reaction;               /* ticks from seeing you to shooting */
    int aim_error;              /* out of 256 */
    int crouch;                 /* fastest walk ducking, fixed px/tick; 0: it can't duck */
    int cover_down, cover_up;   /* behind low cover, fighting: ticks ducked, then up to shoot */
    /* In the open with its shield (a trooper): shots in a burst, with the shield down, then
     * ticks behind the shield before the next; 0: it doesn't fight that way. */
    int burst, burst_gap;
    /* Grenades it throws: their damage (0: none), and ticks between throws at least. */
    int grenade, grenade_every;
} Kind;

extern const Kind kinds[KIND_COUNT];

/* The player's jetpack fuel: ticks of thrust left. FUEL_INFINITE in free play; else none
 * to start with, and what you pick up (pickup.h), up to the tank (kinds[].fuel). Like the
 * ammo, it stays yours when you die. */
#define FUEL_INFINITE -1
extern int player_fuel;

#define BODY_HW 3               /* the box: 6 by 22 pixels */
#define BODY_HH 11
/* Ducking lowers the top of what can be hit (and the shoulder, where it aims from and is
 * aimed at) by this many pixels: 14 tall, under the top of two tiles of cover. The box it
 * moves with, and its feet, stay where they are. */
#define CROUCH_DROP 8
#define BODY_TOP(b) ((b)->y - FIX(BODY_HH) + ((b)->crouch ? FIX(CROUCH_DROP) : 0))

typedef struct Body {
    int active;
    int kind, team;
    int x, y, vx, vy;           /* the box's centre, fixed point */
    int hp, maxhp;
    int parts;                  /* PART_ bits still on */
    int on_ground, coyote;      /* coyote: ticks left to jump just after walking off a ledge */
    int jumping;                /* rising from a jump (not a blast): letting go cuts it short */
    int jet;                    /* the jetpack is lit */
    int land;                   /* ticks left squatting from a landing: harder lands, longer */
    int skid;                   /* ticks left of a skid's lean (and dust) */
    int shield;                 /* what's left of its shield's strength */
    int shielding;              /* the shield is up: held the way it aims */
    int shield_hit;             /* ticks to flash, hit */
    int crouch;                 /* ducking, on the ground */
    int facing;                 /* -1 left, 1 right */
    int aim_x, aim_y;           /* unit vector * 256 */
    int weapon, cooldown;
    int burn;                   /* ticks left on fire */
    int bleed;                  /* ticks left bleeding from a lost part */
    int walk;                   /* walk cycle, a byte angle */
    int hurt;                   /* ticks to flash white */
    int ai_state, ai_timer, ai_seen, ai_wait;
    int ai_ducked, ai_cover;    /* behind cover: ducked now, and ticks until it changes */
    int ai_sees;                /* it saw you when it last looked, and where: ai_lx, ai_ly */
    int ai_lx, ai_ly;           /* world pixels, your feet */
    int ai_burst;               /* shots left in this burst */
    int ai_grenade;             /* ticks until it may throw another grenade */
    int choke;                  /* ticks with its head in gas: every GAS_CHOKE_EVERY, it hurts */
    int under;                  /* ticks its head's been under water: past WATER_BREATH, drowning */
    int swimming;               /* its middle is under water (world.h) */
    int burnt;                  /* ticks in acid: every ACID_BURN_EVERY, it hurts */
    int serial;                 /* unique to this spawning: its gibs carry it */
    int lost;                   /* parts lost so far: their numbers in the exploded view */
    /* What it wants to do this tick: set by the player's input or the AI. */
    int want_move, want_jump, want_fire;
    int want_jump_hit;          /* jump newly pressed: in the air, it lights the jetpack */
    int want_shield;
    int want_crouch;
} Body;

#define MAX_BODIES 48
extern Body bodies[MAX_BODIES];
extern Body *const player;      /* bodies[0] */

void  bodies_clear(void);
Body *body_spawn(int kind, int x, int y);       /* x, y the centre, fixed point */
/* A hit at (hx, hy), fixed point, pushing (ivx, ivy) fixed px/tick. */
void  body_hit(Body *b, int dmg, int hx, int hy, int ivx, int ivy, int kind);
void  bodies_blast(int x, int y, int radius, int damage, int force);
/* Every body touching the square (x, y) to (x + size, y + size), pixels, takes damage
 * there and then: in exploding gas. */
void  bodies_in_blast(int x, int y, int size, int damage);
Body *body_at(int x, int y, int not_team);      /* who's at (x, y) fixed; not_team -1: anyone */
void  bodies_update(void);
void  bodies_draw(int camx, int camy, int frame);
/* A shield up at (x, y), fixed point, facing a projectile of team not_team: its body. */
Body *body_shield_at(int x, int y, int not_team);
/* The shield takes a hit of dmg, pushing it (ivx, ivy), fixed point: all of it, so the
 * caller says how braced it is. */
void  body_shield_hit(Body *b, int dmg, int ivx, int ivy);
/* Where the plate's centre is, world pixels. */
void  body_shield_centre(const Body *b, int *x, int *y);
/* Is the shield up, with the point (x, y), fixed point, beyond the plate's line? Then a
 * blast there is the shield's. */
int   body_shield_faces(const Body *b, int x, int y);

/* Where its gun is held from (the shoulder), fixed point: lower, ducking. */
#define SHOULDER_Y(b) ((b)->y - FIX(4) + ((b)->crouch ? FIX(CROUCH_DROP) : 0))

#endif
