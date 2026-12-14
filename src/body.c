/* body.c: movement, the enemies' AI, damage, dismemberment, and drawing bodies. */
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "gib.h"
#include "fx.h"
#include "weapon.h"
#include "body.h"
#include "mission.h"
#include "sound.h"
#include "annotate.h"

/*  name       hp  weapon        speed jump skid  jet rise fuel shield ink
 *      sight react error  crouch cover down, up  burst, gap  grenade, every */
const Kind kinds[KIND_COUNT] = {
    {"player",  100, W_PISTOL,     410, 922,  36, 100, 448, 630, 100, C_WHITE,
          0,   0,  0,      160,   0,  0,              0,  0,       0,   0},
    {"grunt",    30, W_PISTOL,     180, 800,   0,   0,   0,   0,   0, C_LCYAN,
        150,  35, 30,      100,  80, 50,              0,  0,       0,   0},
    {"brute",    80, W_SHOTGUN,    140, 700,   0,   0,   0,   0,   0, C_LMAGENTA,
        120,  50, 20,        0,   0,  0,              0,  0,       0,   0},
    {"trooper",  40, W_MACHINEGUN, 150, 800,   0,   0,   0,   0,  40, C_LCYAN,
        180,  50, 44,       90,  70, 35,              4, 60,      40, 350},
};

int player_fuel = FUEL_INFINITE;

static int next_serial;         /* every body spawned gets its own number */

/* Movement, all fixed point per tick at 70 ticks a second. */
#define GRAVITY      46         /* about 0.18 px/tick/tick */
#define MAX_FALL     FIX(6)
#define MAX_SPEED    FIX(7)     /* nothing moves faster, however it's thrown */
#define GROUND_ACCEL 64
#define AIR_ACCEL    28
#define LAND_TICKS   10         /* the longest squat, from the hardest landing */
/* In water (world.h): a body whose middle is under it sinks at a quarter of gravity, slowed
 * by the water's drag, walks at half speed, and swims up while jump is held; with its head
 * out, jump takes it out as from the ground. What flows past it pushes it along. */
#define SWIM_SINK    (GRAVITY / 4)
#define BREACH_SWEEP 48         /* a breach's pull that takes a body off its feet (world.h) */
#define SWIM_DRAG    232        /* of its speed, out of 256, kept each tick */
#define SWIM_UP      40         /* fixed px/tick/tick, jump held */
#define SWIM_RISE    FIX(2)     /* the fastest it swims up */
#define FLOW_PUSH    1          /* fixed px/tick a tick, for each unit of flow */

Body bodies[MAX_BODIES];
Body *const player = &bodies[0];

enum { AI_PATROL, AI_ATTACK };

/* One past the highest slot a body has been spawned in since the level began: the hit
 * tests (body_at, body_shield_at), asked many times a tick by every projectile and gib,
 * look no further. It isn't lowered when a body goes (an empty slot is passed over), and a
 * new body takes the lowest empty slot, so it stays near the most bodies there have been
 * at once: often a handful, of MAX_BODIES. */
static int bodies_top;

void bodies_clear(void)
{
    int i;

    for (i = 0; i < MAX_BODIES; i++)
        bodies[i].active = 0;
    bodies_top = 0;
}

Body *body_spawn(int kind, int x, int y)
{
    Body *b = 0;
    int i;
    const Kind *k = &kinds[kind];

    if (kind == KIND_PLAYER) {
        b = player;
    } else {
        for (i = 1; i < MAX_BODIES; i++)
            if (!bodies[i].active) {
                b = &bodies[i];
                break;
            }
        if (b == 0)
            return 0;
    }
    b->active = 1;
    bodies_top = MAX(bodies_top, (int)(b - bodies) + 1);
    b->kind = kind;
    b->team = kind == KIND_PLAYER ? TEAM_PLAYER : TEAM_ENEMY;
    b->x = x;
    b->y = y;
    b->vx = b->vy = 0;
    b->hp = b->maxhp = k->hp;
    b->parts = PART_ALL;
    b->on_ground = b->coyote = b->jumping = 0;
    b->jet = b->land = b->skid = 0;
    b->shield = k->shield;
    b->shielding = b->shield_hit = 0;
    b->facing = 1;
    b->aim_x = 256;
    b->aim_y = 0;
    b->weapon = k->weapon;
    if (kind == KIND_PLAYER && level_info.sole_weapon)
        b->weapon = level_info.sole_weapon - 1; /* a level for one weapon */
    b->cooldown = 0;
    b->burn = b->bleed = b->walk = b->hurt = 0;
    b->under = b->swimming = b->burnt = 0;
    b->ai_state = AI_PATROL;
    b->ai_timer = rnd(8);
    b->ai_seen = b->ai_wait = 0;
    b->ai_sees = b->ai_lx = b->ai_ly = b->ai_burst = 0;
    /* Not all at once: the first grenade comes some way into a fight. (Only those with
     * grenades take a random number: the others' games stay as they were.) */
    b->ai_grenade = k->grenade > 0 ? k->grenade_every / 2 + rnd(k->grenade_every / 2) : 0;
    b->want_move = b->want_jump = b->want_fire = b->want_jump_hit = b->want_shield = 0;
    b->serial = ++next_serial;
    b->lost = 0;
    return b;
}

Body *body_at(int x, int y, int not_team)
{
    int i, px = UNFIX(x), py = UNFIX(y), bx, by;
    Body *b;

    for (i = 0; i < bodies_top; i++) {
        b = &bodies[i];
        if (!b->active || b->team == not_team)
            continue;
        bx = UNFIX(b->x);
        by = UNFIX(b->y);
        if (px >= bx - BODY_HW && px < bx + BODY_HW && py >= UNFIX(BODY_TOP(b)) && py < by + BODY_HH)
            return b;
    }
    return 0;
}

/* ---- The shield ----
 *
 * Held up, it's a plate held the way the body aims, square to the aim: ahead of it, over
 * its head, or under its feet. It's 17 pixels long, and 5 deep so a projectile, stepping 3
 * pixels at a time, can't slip through it. It stops what hits it and loses that much
 * strength; at none, it's broken, and can't be raised again.
 *
 * Its centre swings round the shoulder on an oval: 6 pixels out ahead, 8 up (just over the
 * head) and 12 down (by the shins, so it can be held under you). */

#define SHIELD_AHEAD 6          /* pixels from the shoulder to the plate's centre */
#define SHIELD_UP    8
#define SHIELD_DOWN  12
#define SHIELD_HALF  8          /* half its length */
#define SHIELD_DEEP  2          /* half its depth */
#define SHIELD_CATCH 384        /* a blast's push on it, /256: the plate catches it like a sail */

void body_shield_centre(const Body *b, int *x, int *y)
{
    *x = UNFIX(b->x) + b->aim_x * SHIELD_AHEAD / 256;
    *y = UNFIX(SHOULDER_Y(b)) + b->aim_y * (b->aim_y > 0 ? SHIELD_DOWN : SHIELD_UP) / 256;
}

Body *body_shield_at(int x, int y, int not_team)
{
    int i, cx, cy, dx, dy, deep, side;
    Body *b;

    for (i = 0; i < bodies_top; i++) {
        b = &bodies[i];
        if (!b->active || !b->shielding || b->team == not_team)
            continue;
        body_shield_centre(b, &cx, &cy);
        dx = UNFIX(x) - cx;
        dy = UNFIX(y) - cy;
        if (ABS(dx) > SHIELD_HALF + 1 || ABS(dy) > SHIELD_HALF + 1)
            continue;
        deep = (dx * b->aim_x + dy * b->aim_y) / 256;   /* along the aim */
        side = (dy * b->aim_x - dx * b->aim_y) / 256;   /* along the plate */
        if (ABS(deep) <= SHIELD_DEEP && ABS(side) <= SHIELD_HALF)
            return b;
    }
    return 0;
}

int body_shield_faces(const Body *b, int x, int y)
{
    int cx, cy;

    if (!b->shielding)
        return 0;
    body_shield_centre(b, &cx, &cy);            /* beyond the plate's line: in front of it */
    return (UNFIX(x) - cx) * b->aim_x + (UNFIX(y) - cy) * b->aim_y > 0;
}

void body_shield_hit(Body *b, int dmg, int ivx, int ivy)
{
    int i, cx, cy;

    body_shield_centre(b, &cx, &cy);
    b->shield = MAX(b->shield - dmg, 0);
    b->vx += ivx;
    b->vy += ivy;
    b->shield_hit = 4;
    fx_sparks(FIX(cx), FIX(cy), -ivx / 3, -ivy / 3 - 64, 3, C_WHITE);
    if (b->shield == 0) {                       /* it breaks */
        b->shielding = 0;
        for (i = 0; i < 10; i++) {
            int ry = FIX(cy) + FIX(rnd_pm(8)), rvx = ivx / 4 + rnd_pm(256), rvy = -rnd(320),
                rlife = 80 + rnd(40);
            particle_spawn(P_DEBRIS, FIX(cx), ry, rvx, rvy, rlife, C_WHITE);
        }
    }
}

/* ---- Parts and dismemberment ---- */

/* Where a part is, as a gib would be: centre (pixels from the body's centre), byte angle,
 * length and thickness. The drawing below uses the same numbers. */
typedef struct { int dx, dy, angle, len, thick; } PartShape;

static PartShape part_shape(const Body *b, int part)
{
    PartShape s;

    s.angle = 64;               /* upright */
    s.thick = 2;
    switch (part) {
    case PART_HEAD:
        s.dx = 0; s.dy = -8; s.len = 0; s.thick = 5;
        break;
    case PART_ARM_BACK:
        s.dx = -b->facing; s.dy = -2; s.len = 5;
        break;
    case PART_ARM_FRONT:
        s.dx = b->aim_x * 3 / 256; s.dy = -4 + b->aim_y * 3 / 256; s.len = 5;
        s.angle = angle_of(b->aim_x, b->aim_y);
        break;
    case PART_LEG_BACK:
    case PART_LEG_FRONT:
        s.dx = part == PART_LEG_BACK ? -1 : 1; s.dy = 6; s.len = 7;
        break;
    default:                    /* the torso */
        s.dx = 0; s.dy = -1; s.len = 3; s.thick = 5;
        break;
    }
    return s;
}

/* Labels a gib as a numbered part of b, for the exploded view. */
static void label(Gib *g, Body *b, int part)
{
    g->owner = b->serial;
    g->num = ++b->lost;
    g->part = part;
}

/* Throws a part off as a gib, moving (vx, vy) plus some. Part 0 is the torso. */
static void throw_part(Body *b, int part, int vx, int vy, int bleed)
{
    PartShape s = part_shape(b, part);
    int x = b->x + FIX(s.dx), y = b->y + FIX(s.dy);
    Gib *g;

    {
        int rvx = vx + rnd_pm(200), rvy = vy - rnd(300), rspin = rnd_pm(160),
            rlife = 5 * TICK_HZ + rnd(TICK_HZ);
        g = gib_spawn(x, y, rvx, rvy, s.angle, rspin, s.len, s.thick, kinds[b->kind].ink,
                      rlife, bleed);
    }
    label(g, b, part ? part : GIB_TORSO);
    if (part == PART_ARM_FRONT) {               /* the gun goes with the hand */
        const Weapon *w = &weapons[b->weapon];
        {
            int rvx = vx + rnd_pm(250), rvy = vy - rnd(350), rspin = rnd_pm(200);
            g = gib_spawn(x + b->aim_x * 4, y + b->aim_y * 4, rvx, rvy, s.angle, rspin,
                          w->gun_len, 2, C_YELLOW, 5 * TICK_HZ, 0);
        }
        label(g, b, GIB_GUN);
    }
}

static void detach(Body *b, int part, int ivx, int ivy)
{
    PartShape s = part_shape(b, part);

    if (!(b->parts & part))
        return;
    throw_part(b, part, b->vx + ivx * 3 / 2, b->vy + ivy * 3 / 2, TICK_HZ);
    fx_blood(b->x + FIX(s.dx), b->y + FIX(s.dy), ivx / 2, ivy / 2, 10);
    b->parts &= ~part;
    b->bleed = 3 * TICK_HZ;
}

/* Dies: everything left of it bursts apart, every part its own gib, thrown up and out the
 * way it was hit (a blast throws them harder), so the exploded view has parts to number
 * and room to number them in. */
#define DEATH_BURST       FIX(3)
#define DEATH_BURST_BLAST FIX(4)

static void kill(Body *b, int ivx, int ivy, int violent)
{
    int part, burst = violent ? DEATH_BURST_BLAST : DEATH_BURST;
    const Kind *k = &kinds[b->kind];

    fx_blood(b->x, b->y, ivx / 2, ivy / 2, 14);
    for (part = 1; part <= PART_LEG_FRONT; part <<= 1)
        if (b->parts & part) {
            int rvx = b->vx + ivx / 2 + rnd_pm(burst),
                rvy = b->vy + ivy / 2 - burst / 2 - rnd(burst);
            throw_part(b, part, rvx, rvy, TICK_HZ);
        }
    throw_part(b, 0, b->vx + ivx / 2 + rnd_pm(burst / 2), b->vy + ivy / 2 - burst / 2, TICK_HZ);
    b->active = 0;
    b->hp = 0;
    if (b->team != TEAM_PLAYER)
        stats.kills++;
    else
        sound_play(SND_DEATH, -1, -1);
    annotate_death(b->serial, b == player ? "you" : k->name);
}

/* Off the sheet (@EDGES OPEN): lost in space, whole. No burst and no exploded view,
 * as there's nothing left here to draw them from. */
static void lose(Body *b)
{
    b->active = 0;
    b->hp = 0;
    if (b->team != TEAM_PLAYER)
        stats.kills++;
    else
        sound_play(SND_DEATH, -1, -1);
}

void body_hit(Body *b, int dmg, int hx, int hy, int ivx, int ivy, int kind)
{
    int ly, part = 0, chance, can_lose;

    if (!b->active)
        return;
    b->hp -= dmg;
    b->vx += ivx;
    b->vy += ivy;
    b->hurt = 4;
    if (b == player && dmg > 0 && b->hp > 0)
        sound_play(SND_HURT, UNFIX(b->x), UNFIX(b->y));

    /* Enemies come apart easily; you only at critical health. */
    can_lose = b->team != TEAM_PLAYER || b->hp <= b->maxhp / 4;
    if (can_lose && kind == DMG_BULLET) {
        /* 0 at the top of the head, 21 at the feet (ducking, squeezed into 14) */
        ly = UNFIX(hy - BODY_TOP(b)) * (BODY_HH * 2) / (BODY_HH * 2 - (b->crouch ? CROUCH_DROP : 0));
        if (ly < 6)
            part = PART_HEAD;
        else if (ly < 13)
            part = rnd(2) ? 0 : (hx - b->x) * b->facing >= 0 ? PART_ARM_FRONT : PART_ARM_BACK;
        else
            part = rnd(2) ? PART_LEG_FRONT : PART_LEG_BACK;
        chance = part == PART_HEAD ? dmg * 2 : dmg * 3;     /* percent */
        if (part != 0 && rnd(100) < chance)
            detach(b, part, ivx, ivy);
    }
    if (can_lose && kind == DMG_BLAST) {
        for (part = 1; part <= PART_LEG_FRONT; part <<= 1)
            if (rnd(100) < dmg * 2) {
                int rivx = ivx + rnd_pm(300), rivy = ivy - rnd(300);
                detach(b, part, rivx, rivy);
            }
    }
    if (!(b->parts & PART_HEAD) || !(b->parts & PART_LEGS))
        b->hp = 0;
    if (b->hp <= 0)
        kill(b, ivx, ivy, kind == DMG_BLAST);
}

void bodies_in_blast(int x, int y, int size, int damage)
{
    int i, bx, by;
    Body *b;

    for (i = 0; i < MAX_BODIES; i++) {
        b = &bodies[i];
        if (!b->active)
            continue;
        bx = UNFIX(b->x);
        by = UNFIX(b->y);
        if (bx + BODY_HW > x && bx - BODY_HW < x + size
                && by + BODY_HH > y && UNFIX(BODY_TOP(b)) < y + size)
            body_hit(b, damage, b->x, b->y, 0, -FIX(2), DMG_BLAST);
    }
}

void bodies_blast(int x, int y, int radius, int damage, int force)
{
    int i, dx, dy, d, ux, uy, reach = radius + 8, dmg, f;
    Body *b;

    for (i = 0; i < MAX_BODIES; i++) {
        b = &bodies[i];
        if (!b->active)
            continue;
        dx = UNFIX(b->x - x);
        dy = UNFIX(b->y - y);
        if (ABS(dx) >= reach || ABS(dy) >= reach)
            continue;
        d = normalise(dx, dy, &ux, &uy);
        if (d >= reach)
            continue;
        dmg = damage * (reach - d) / reach;
        if (b == player)
            dmg /= 4;                           /* so you can rocket-jump, a bit */
        f = force * (reach - d) / reach;
        if (body_shield_faces(b, x, y)) {
            /* The blast is in front: the shield takes it, and the plate catches more of
             * its push than a body would. Held under you over a grenade, that's a jump. */
            body_shield_hit(b, dmg, ux * f * SHIELD_CATCH / 65536,
                            (uy * f / 256 - FIX(1)) * SHIELD_CATCH / 256);
            continue;
        }
        body_hit(b, dmg, b->x, b->y, ux * f / 256, uy * f / 256 - FIX(1), DMG_BLAST);
    }
}

/* ---- The AI ---- */

static int line_clear(int x0, int y0, int x1, int y1)
{
    int dx = x1 - x0, dy = y1 - y0, n = MAX(ABS(dx), ABS(dy)) / 4, i;

    for (i = 1; i < n; i++)
        if (world_solid_px(x0 + dx * i / n, y0 + dy * i / n))
            return 0;
    return 1;
}

/* Low cover just ahead, the way it faces (within 3 tiles: a shot can knock it back from
 * the wall): a wall one tile high, with air above it. */
static int cover_ahead(const Body *b)
{
    int bx = UNFIX(b->x), feet = UNFIX(b->y) + BODY_HH - 1, d, tx, ty = feet >> 3;

    for (d = BODY_HW + 2; d <= BODY_HW + 22; d += 4) {   /* knocked back a little, still */
        tx = (bx + b->facing * d) >> 3;
        if (world_solid(tx, ty))
            return !world_solid(tx, ty - 1);
    }
    return 0;
}

/* A grenade lobbed from b's shoulder to land at (tx, ty), world pixels, as update_grenade
 * will fly it: t ticks in the air, gravity pulling it down by GRENADE_GRAVITY a tick. It's
 * flown through first, and only thrown if it gets within a tile and a half of there before
 * it hits anything (a ceiling, the wall it's behind); else a flatter throw is tried. */
#define GRENADE_NEAR 12

static int throw_grenade(Body *b, int tx, int ty, int damage)
{
    int sx = UNFIX(b->x), sy = UNFIX(SHOULDER_Y(b)), t, try_, vx, vy, x, y, gvy, i;

    t = CLAMP(ABS(tx - sx) / 3, 30, 70);
    for (try_ = 0; try_ < 2; try_++, t = t * 2 / 3) {
        vx = CLAMP(FIX(tx - sx) / t, -FIX(5), FIX(5));
        vy = MAX((FIX(ty - sy) - GRAV(GRENADE_GRAVITY) * t * t / 2) / t, -FIX(6));
        x = FIX(sx);
        y = FIX(sy);
        for (gvy = vy, i = 0; i < t + 10; i++) {
            gvy = MIN(gvy + GRAV(GRENADE_GRAVITY), FIX(6));
            if (world_solid_px(UNFIX(x + vx), UNFIX(y + gvy)))
                break;
            x += vx;
            y += gvy;
        }
        if (ABS(UNFIX(x) - tx) > GRENADE_NEAR || ABS(UNFIX(y) - ty) > GRENADE_NEAR + 8)
            continue;                           /* it wouldn't get there */
        proj_spawn(PROJ_GRENADE, b->team, FIX(sx), FIX(sy), vx, vy, t + 40, damage, 0);
        sound_play(SND_PISTOL + W_GRENADE, sx, sy);
        b->cooldown = 30;                       /* its hand's busy */
        return 1;
    }
    return 0;
}

/* A trooper in the open with its shield: behind it, towards you, while it closes in (if it's
 * far) and waits; then down, for a burst; then up again. It can't fire with it up. */
static void fight_with_shield(Body *b, const Kind *k, int wall, int floor, int dx)
{
    if (b->ai_burst > 0) {
        if (b->cooldown == 0 && b->ai_wait == 0) {
            b->want_fire = 1;
            b->ai_burst--;
        }
        return;
    }
    b->want_shield = 1;
    if (ABS(dx) > k->sight / 2 && !wall && floor)
        b->want_move = b->facing;               /* slowly: shielding, it walks at half speed */
    if (b->ai_wait > 0)
        b->ai_wait--;
    else if (--b->ai_cover <= 0 && b->ai_sees) {
        b->ai_burst = k->burst;
        b->ai_cover = k->burst_gap + rnd(k->burst_gap / 2);
    }
}

static void think(Body *b)
{
    const Kind *k = &kinds[b->kind];
    int bx = UNFIX(b->x), by = UNFIX(b->y), px, py, dx, dy, ahead;
    int wall, floor, looked = 0;

    b->want_jump = 0;
    b->want_fire = 0;
    b->want_crouch = 0;
    b->want_shield = 0;
    if (b->ai_grenade > 0)
        b->ai_grenade--;
    ahead = bx + b->facing * (BODY_HW + 2);
    wall = world_solid_px(ahead, by);
    floor = world_solid_px(ahead, by + BODY_HH + 2);

    if (b->burn > 0) {                          /* on fire: run about */
        b->want_move = b->facing;
        if (wall || !floor || rnd(40) == 0)
            b->facing = -b->facing;
        return;
    }

    px = UNFIX(player->x);
    py = UNFIX(SHOULDER_Y(player));
    dx = px - bx;
    dy = py - by;
    if (--b->ai_timer <= 0) {                   /* look every 8 ticks: it's the dear part */
        b->ai_timer = 8;
        looked = 1;
        b->ai_sees = player->active && ABS(dx) < k->sight && ABS(dy) < 60
                  && line_clear(bx, UNFIX(SHOULDER_Y(b)), px, py);
        if (b->ai_sees) {
            if (b->ai_state != AI_ATTACK)
                b->ai_wait = k->reaction;
            b->ai_state = AI_ATTACK;
            b->ai_seen = 2 * TICK_HZ;
            b->ai_lx = px;
            b->ai_ly = UNFIX(player->y) + BODY_HH - 2;
        }
    }

    if (b->ai_state == AI_ATTACK) {
        if (--b->ai_seen <= 0 || !player->active) {
            b->ai_state = AI_PATROL;
            return;
        }
        b->facing = dx < 0 ? -1 : 1;
        normalise(dx, dy, &b->aim_x, &b->aim_y);
        if (b->kind == KIND_BRUTE && ABS(dx) > 40 && !wall && floor)
            b->want_move = b->facing;           /* brutes close in */
        else
            b->want_move = 0;
        /* A grenade: where it last saw you, mostly once you've gone out of sight behind
         * cover, sometimes anyway; not too near, nor further than it throws. */
        if (k->grenade > 0 && looked && b->ai_grenade == 0 && b->ai_wait == 0
                && (b->parts & PART_ARM_FRONT) && b->cooldown == 0
                && ABS(b->ai_lx - bx) >= 40 && ABS(b->ai_lx - bx) <= 200
                && (!b->ai_sees || rnd(5) == 0)) {
            if (throw_grenade(b, b->ai_lx + rnd_pm(10), b->ai_ly, k->grenade)) {
                b->ai_grenade = k->grenade_every + rnd(k->grenade_every / 2);
                b->ai_burst = 0;
                return;
            }
            b->ai_grenade = 2 * TICK_HZ;        /* no way to get one there: later */
        }
        /* With its shield, in the open: behind it, then bursts (above). */
        if (k->burst > 0 && b->shield > 0 && !(k->cover_down > 0 && cover_ahead(b))
                && (b->parts & PART_ARM_FRONT)) {
            fight_with_shield(b, k, wall, floor, dx);
            if (b->want_fire) {
                b->aim_x += rnd_pm(k->aim_error);
                b->aim_y += rnd_pm(k->aim_error);
            }
            return;
        }
        if (b->ai_wait > 0)
            b->ai_wait--;
        else if ((b->parts & PART_ARM_FRONT) && (k->burst == 0 || b->ai_sees))
            b->want_fire = b->cooldown == 0 && rnd(4) == 0;     /* not a trooper at a wall */
        /* Behind low cover it ducks, then comes up to shoot, then ducks again; hit, it
         * ducks at once. Ducked, it doesn't shoot: it would only hit the wall. */
        if (k->cover_down > 0 && cover_ahead(b)) {
            if (b->hurt == 3 && !b->ai_ducked)
                b->ai_cover = 0;
            if (--b->ai_cover <= 0) {
                b->ai_ducked = !b->ai_ducked;
                b->ai_cover = b->ai_ducked ? k->cover_down + rnd(k->cover_down / 2)
                                           : k->cover_up + rnd(k->cover_up / 2);
            }
            b->want_crouch = b->ai_ducked;
            if (b->ai_ducked)
                b->want_fire = 0;
        } else {
            b->ai_ducked = 0;
        }
        if (b->want_fire) {                     /* nobody's a perfect shot */
            b->aim_x += rnd_pm(k->aim_error);
            b->aim_y += rnd_pm(k->aim_error);
        }
        return;
    }

    if (k->burst > 0) {                         /* a trooper holds its post */
        b->want_move = 0;
        return;
    }
    if (wall || !floor)                         /* patrol: turn at walls and edges */
        b->facing = -b->facing;
    b->want_move = b->facing;
    b->aim_x = b->facing * 256;
    b->aim_y = 0;
}

/* ---- Movement ---- */

/* The jetpack's flame: fire, so it lights gas it's flown through, but short-lived, so it
 * doesn't reach the floor and set fire to the wood you stand on. */
static void exhaust(Body *b)
{
    int x = b->x - b->facing * FIX(4), y = b->y + FIX(1);

    sound_play(SND_JETPACK, UNFIX(x), UNFIX(y));
    {
        int rvx = rnd_pm(48), rvy = FIX(1) + rnd(160), rlife = 4 + rnd(5);
        particle_spawn(P_FIRE, x, y, rvx, rvy, rlife, 0);
    }
    if (rnd(3) == 0) {
        int rvx = rnd_pm(64), rvy = 64 + rnd(64), rlife = 20 + rnd(20);
        particle_spawn(P_SMOKE, x, y + FIX(2), rvx, rvy, rlife, 0);
    }
}

/* Is there room to stand up: the whole box free where it is? */
static int room_to_stand(const Body *b)
{
    return world_box_free(UNFIX(b->x), UNFIX(b->y), BODY_HW, BODY_HH);
}

static void move(Body *b)
{
    const Kind *k = &kinds[b->kind];
    int max = k->speed, jump = k->jump, legs = 0, hit, accel, fall, was_on_ground, hh, off;
    int belt, bvx, bvy;

    if (b->parts & PART_LEG_BACK) legs++;
    if (b->parts & PART_LEG_FRONT) legs++;
    if (legs < 2) {                             /* hopping */
        max /= 2;
        jump = jump * 2 / 3;
    }
    if (b->shielding)                           /* behind a shield: slowly */
        max /= 2;
    /* In water: its middle under, slowed; its head out too, it can jump out. */
    b->swimming = world_any_water && world_water_px(UNFIX(b->x), UNFIX(b->y)) >= WATER_DEEP;
    if (b->swimming) {
        max /= 2;
        if (world_water_px(UNFIX(b->x), UNFIX(BODY_TOP(b)) + 2) < WATER_DEEP)
            b->coyote = MAX(b->coyote, 1);
    }
    /* Ducking: on the ground, holding it, not jumping. A jump stands you up, if there's
     * room: under something low you stay down until you're out from under it. */
    if (b->crouch && !room_to_stand(b))
        b->want_jump = b->want_jump_hit = 0;
    else
        b->crouch = k->crouch > 0 && b->on_ground && b->want_crouch && !b->want_jump;
    if (b->crouch)
        max = MIN(max, k->crouch);

    /* A breach: the air going out pulls it along, and if it pulls hard, off its feet: no
     * grip on the floor, so it can't walk against it, and it's carried. */
    if (world_breaches > 0
            && world_suction(UNFIX(b->x), UNFIX(b->y), &b->vx, &b->vy) >= BREACH_SWEEP) {
        b->on_ground = 0;
        b->coyote = 0;
    }
    accel = b->on_ground ? GROUND_ACCEL : AIR_ACCEL;
    /* Turning round at a run: a short skid, slowing by k->skid a tick instead, with dust. */
    if (b->on_ground && k->skid > 0 && b->want_move * b->vx < 0 && ABS(b->vx) > max / 2) {
        accel = k->skid;
        b->skid = 4;
        if (rnd(2) == 0) {
            int rvy = -rnd(96), rlife = 10 + rnd(10);
            particle_spawn(P_SMOKE, b->x + FIX(b->want_move * 2), b->y + FIX(BODY_HH - 1),
                           b->vx / 3, rvy, rlife, C_LBLUE);
        }
    } else if (b->skid > 0) {
        b->skid--;
    }
    if (b->want_move > 0 && b->vx < max)
        b->vx = MIN(b->vx + accel, max);
    else if (b->want_move < 0 && b->vx > -max)
        b->vx = MAX(b->vx - accel, -max);
    /* Friction: stopping when you let go, and slowing anything faster than a walk, such as
     * recoil. In the air there's only a little drag, so recoil carries you. */
    if (b->on_ground && (b->want_move == 0 || ABS(b->vx) > max)) {
        b->vx = b->vx * 200 / 256;
        if (ABS(b->vx) < 16)
            b->vx = 0;
    } else if (!b->on_ground) {
        b->vx = b->vx * 254 / 256;
    }

    if (b->want_jump && b->coyote > 0 && b->vy >= 0) {
        b->vy = -jump;
        b->coyote = 0;
        b->jumping = 1;
    }
    if (b->vy >= 0)
        b->jumping = 0;
    /* The jetpack: jump pressed again in the air (double-tap jump) lights it, and it
     * burns while jump is held, and while there's fuel. Only the player has one. */
    if (k->jet > 0 && b->want_jump_hit && !b->on_ground && b->coyote == 0)
        b->jet = 1;
    if (!b->want_jump || (b == player && player_fuel == 0))
        b->jet = 0;
    /* What flows past its feet or its middle pushes it along: a wave knocks you over. */
    if (world_any_water) {
        int flow = world_water_flow_px(UNFIX(b->x), UNFIX(b->y) + BODY_HH - 2)
                 + world_water_flow_px(UNFIX(b->x), UNFIX(b->y));

        b->vx = CLAMP(b->vx + flow * FLOW_PUSH, -MAX_SPEED, MAX_SPEED);
    }
    if (b->swimming) {
        b->vy += GRAV(SWIM_SINK);
        if (b->want_jump && !b->jumping)        /* swimming up */
            b->vy = MAX(b->vy - SWIM_UP, -SWIM_RISE);
        b->vx = b->vx * SWIM_DRAG / 256;
        if (!b->jumping)                        /* a jump out isn't dragged back */
            b->vy = b->vy * SWIM_DRAG / 256;
    } else {
        b->vy += GRAV(GRAVITY);
    }
    if (b->jet) {
        if (b->vy > -k->jet_rise)               /* it doesn't slow a faster rise */
            b->vy = MAX(b->vy - k->jet, -k->jet_rise);
        b->jumping = 0;
        exhaust(b);
        if (b == player && player_fuel > 0)
            player_fuel--;
    } else if (b->jumping && !b->want_jump && b->vy < -FIX(1)) {
        b->vy += GRAV(GRAVITY);                 /* let go of jump early: a lower jump */
    }
    b->vx = CLAMP(b->vx, -MAX_SPEED, MAX_SPEED);
    b->vy = CLAMP(b->vy, -MAX_SPEED, MAX_FALL);

    fall = b->vy;
    was_on_ground = b->on_ground;
    /* Ducking, it moves as the shorter box it is (the same feet, the top lower), so it
     * fits under anything two tiles up or more. */
    hh = b->crouch ? BODY_HH - CROUCH_DROP / 2 : BODY_HH;
    off = b->crouch ? FIX(CROUCH_DROP / 2) : 0;
    b->y += off;
    hit = world_move_box(&b->x, &b->y, &b->vx, &b->vy, BODY_HW, hh);
    /* Standing: it hit the floor, or is right on it (gravity moves it less than a pixel a
     * tick, so on many ticks it doesn't reach the floor's tile). */
    b->on_ground = (hit & HIT_DOWN) != 0
        || (b->vy >= 0 && !world_box_free(UNFIX(b->x), UNFIX(b->y) + 1, BODY_HW, hh));
    /* On a conveyor belt, carried along: a move of its own, so it adds to walking. */
    belt = b->on_ground ? world_belt_px(UNFIX(b->x), UNFIX(b->y) + hh + 1) : 0;
    if (belt != 0) {
        bvx = belt * BELT_SPEED;
        bvy = 0;
        world_move_box(&b->x, &b->y, &bvx, &bvy, BODY_HW, hh);
    }
    b->y -= off;
    /* Landing: a squat, longer the harder it came down. Only drawn: it doesn't slow you. */
    if (b->on_ground && !was_on_ground && fall > FIX(1))
        b->land = MIN(fall * LAND_TICKS / MAX_FALL + 2, LAND_TICKS);
    else if (b->land > 0)
        b->land--;
    if (b->on_ground) {
        b->coyote = 6;
        b->jet = 0;
        /* Its weight: a span in danger gives way under it. */
        world_stand(UNFIX(b->x) - BODY_HW, UNFIX(b->y) + BODY_HH);
        world_stand(UNFIX(b->x) + BODY_HW - 1, UNFIX(b->y) + BODY_HH);
    }
    else if (b->coyote > 0)
        b->coyote--;
    if (b->on_ground && b->vx != 0)
        b->walk += ABS(b->vx) >> 4;
}

static void burn_and_bleed(Body *b)
{
    int bx = UNFIX(b->x), by = UNFIX(b->y), g;

    if (world_fire_px(bx, by + BODY_HH - 2) || world_fire_px(bx, by)
            || world_fire_px(bx + BODY_HW + 1, by) || world_fire_px(bx - BODY_HW - 1, by)
            || world_fire_px(bx, by + BODY_HH + 1))
        b->burn = MAX(b->burn, TICK_HZ * 3 / 2);
    if (b->burn > 0) {
        b->burn--;
        if (rnd(2) == 0) {
            int rx = b->x + FIX(rnd_pm(BODY_HW)), ry = b->y + FIX(rnd_pm(BODY_HH)),
                rvx = rnd_pm(64), rvy = -rnd(128), rlife = 8 + rnd(10);
            particle_spawn(P_FIRE, rx, ry, rvx, rvy, rlife, 0);
        }
        if (b->burn % 12 == 0) {
            body_hit(b, 3, b->x, b->y, 0, 0, DMG_FIRE);
            if (!b->active)
                return;
        }
    }
    /* Gas chokes: its head in it, every so often it hurts, more the denser. Ducking can
     * keep your head under a thin layer. */
    g = world_gas_px(bx, UNFIX(BODY_TOP(b)) + 3);
    if (g >= GAS_CHOKE) {
        if (++b->choke % GAS_CHOKE_EVERY == 0) {
            body_hit(b, 1 + g / GAS_CHOKE_PER, b->x, b->y, 0, 0, DMG_FIRE);
            if (!b->active)
                return;
        }
    } else {
        b->choke = 0;
    }
    /* Water: in it, fire's out; its head under, it holds its breath, then drowns. */
    if (b->swimming)
        b->burn = 0;
    if (world_any_water && world_water_px(bx, UNFIX(BODY_TOP(b)) + 3) >= WATER_DEEP) {
        if (++b->under > WATER_BREATH && (b->under - WATER_BREATH) % WATER_DROWN_EVERY == 0) {
            body_hit(b, WATER_DROWN, b->x, b->y, 0, 0, DMG_FIRE);
            if (!b->active)
                return;
        }
    } else {
        b->under = MAX(0, MIN(b->under, WATER_BREATH) - WATER_GASP);
    }
    /* Acid at its feet or round its middle burns it, with fumes. */
    if (world_any_water && (world_acid_px(bx, by + BODY_HH - 2) >= WATER_DOUSE
                            || world_acid_px(bx, by) >= WATER_DOUSE)) {
        if (++b->burnt % ACID_BURN_EVERY == 0) {
            int rx = b->x + FIX(rnd_pm(BODY_HW)), rvx = rnd_pm(48), rvy = -rnd(128),
                rlife = 20 + rnd(20);
            particle_spawn(P_SMOKE, rx, b->y, rvx, rvy, rlife, C_LGREEN);
            body_hit(b, ACID_BURN, b->x, b->y, 0, 0, DMG_FIRE);
            if (!b->active)
                return;
        }
    } else {
        b->burnt = 0;
    }
    if (b->bleed > 0) {
        b->bleed--;
        if (rnd(3) == 0) {
            int rvx = rnd_pm(128), rvy = -rnd(128);
            particle_spawn(P_BLOOD, b->x, b->y - FIX(4), rvx, rvy, 90, 0);
        }
    }
    if (b->hurt > 0)
        b->hurt--;
}

void bodies_update(void)
{
    int i;
    Body *b;

    for (i = 0; i < MAX_BODIES; i++) {
        b = &bodies[i];
        if (!b->active)
            continue;
        if (WORLD_OFF_EDGE(UNFIX(b->x), UNFIX(b->y))) {
            lose(b);
            continue;
        }
        if (b != player)
            think(b);
        move(b);
        if (b->cooldown > 0)
            b->cooldown--;
        b->shielding = b->want_shield && b->shield > 0;
        if (b->shield_hit > 0)
            b->shield_hit--;
        if (b->want_fire && b->cooldown == 0 && !b->shielding)
            weapon_fire(b);
        burn_and_bleed(b);
    }
}

/* ---- Drawing ---- */

/* A unit vector's part, * 256, rounded to -1, 0 or 1: a pixel's step that way. */
static int step_of(int a)
{
    return (a + (a > 0 ? 128 : -128)) / 256;
}

/* The shield, held up the way it aims: a plate seen edge on, square to the aim, outlined
 * 3 pixels thick, and the arm holding it. Hit, it flashes red; weak (a third left), it's
 * dashed. */
static void draw_shield(const Body *b, int sx, int sy, int top)
{
    int c = C_WHITE, cx, cy, px, py, ax = step_of(b->aim_x), ay = step_of(b->aim_y);
    int weak = b->shield * 3 <= kinds[b->kind].shield;

    if (b->shield_hit > 0)
        c = C_LRED;
    else if (weak)
        c = C_LCYAN;
    body_shield_centre(b, &cx, &cy);
    cx += sx - UNFIX(b->x);                     /* to the screen */
    cy += sy - UNFIX(b->y);
    px = -b->aim_y * SHIELD_HALF / 256;         /* along the plate, to one end */
    py = b->aim_x * SHIELD_HALF / 256;
    gfx_line(sx, top - 4, cx, cy, c);           /* the arm holding it */
    if (weak && b->shield_hit == 0) {           /* its two faces, dashed */
        gfx_dashed_line(cx - ax - px, cy - ay - py, cx - ax + px, cy - ay + py, c, 2, 1);
        gfx_dashed_line(cx + ax - px, cy + ay - py, cx + ax + px, cy + ay + py, c, 2, 1);
        return;
    }
    gfx_line(cx - ax - px, cy - ay - py, cx - ax + px, cy - ay + py, c);
    gfx_line(cx + ax - px, cy + ay - py, cx + ax + px, cy + ay + py, c);
    gfx_line(cx - ax - px, cy - ay - py, cx + ax - px, cy + ay - py, c);   /* its ends */
    gfx_line(cx - ax + px, cy - ay + py, cx + ax + px, cy + ay + py, c);
}

/* A leg from the hip to the foot, the knee pushed out by knee pixels (0: straight). */
static void draw_leg(int hx, int hy, int fx, int fy, int knee, int ink)
{
    int kx = (hx + fx) / 2 + knee, ky = (hy + fy) / 2;

    if (knee == 0) {
        gfx_line(hx, hy, fx, fy, ink);
        return;
    }
    gfx_line(hx, hy, kx, ky, ink);
    gfx_line(kx, ky, fx, fy, ink);
}

/* As a blueprint: outlines for the head and torso, single lines for the limbs, the gun
 * in yellow. Hurt, it flashes light red.
 *
 * A little weight, drawn from the body's state: it squats on landing (dip, the upper body
 * lowered and the knees bent), stretches its legs together rising from a jump, leans into
 * a run, and leans back in a skid. */
static void draw_one(const Body *b, int sx, int sy, int frame)
{
    const Kind *k = &kinds[b->kind];
    const Weapon *w = &weapons[b->weapon];
    int f = b->facing, swing, hx, hy, ex, ey, dip, lean, knee, top, back_foot, front_foot;
    int foot_y, trail;
    int ink = b->hurt > 0 ? C_LRED : k->ink;

    dip = b->land > 0 ? (b->land + 3) / 4 : 0;          /* 0..3 pixels */
    lean = 0;
    if (b->skid > 0)
        lean = b->vx > 0 ? -1 : 1;                      /* back, against the slide */
    else if (b->on_ground && ABS(b->vx) > k->speed * 3 / 4)
        lean = b->vx > 0 ? 1 : -1;                      /* into the run */
    if (b->on_ground)
        swing = SIN(b->walk) * 3 / 256;
    else
        swing = b->vy < -FIX(2) ? 0 : 2;                /* rising fast: legs together */
    back_foot = sx - swing;
    front_foot = sx + swing;
    foot_y = sy + 10;
    if (b->skid > 0) {                                  /* both feet braced, ahead of the slide */
        back_foot = sx - lean;
        front_foot = sx - lean * 4;
    } else if (b->jet) {
        /* Flying: the legs trail behind, swept back against the way it's going, more the
         * faster; rising straight up, they hang together. The feet come up as they swing
         * out, so the legs keep their length. */
        trail = -b->vx / 64;
        trail = CLAMP(trail, -5, 5);
        back_foot = sx + trail - (trail > 0 ? 1 : trail < 0 ? -1 : 0);
        front_foot = sx + trail;
        foot_y = sy + 10 - ABS(trail) / 2;
    }
    knee = dip;                                         /* bent knees stick out forwards */
    top = sy + dip;                                     /* the body's centre, as drawn */
    if (b->crouch)
        top = sy + CROUCH_DROP;                         /* ducking: all of it lower */

    if (k->jet > 0) {                                   /* the jetpack, on the back */
        gfx_rect(sx - f * 4 - (f < 0 ? 1 : 0) + lean, top - 5, 2, 6, ink);
        if (b->jet) {
            int rx1 = sx - f * 4 + lean + vrnd_pm(1), ry1 = top + 3 + vrnd(4);
            gfx_line(sx - f * 4 + lean, top + 1, rx1, ry1, (frame & 2) ? C_YELLOW : C_LRED);
        }
    }
    if (b->parts & PART_ARM_BACK)
        gfx_line(sx + lean, top - 4, sx + lean - f * 2, top + 1, ink);
    if (b->crouch) {
        /* Ducking: a deep squat, the knees up by the hips and forward, the feet under, and
         * the body shortened. */
        if (b->parts & PART_LEG_BACK) {
            gfx_line(sx, top - 1, sx - f, top - 2, ink);
            gfx_line(sx - f, top - 2, sx - f * 2 - swing, sy + 10, ink);
        }
        if (b->parts & PART_LEG_FRONT) {
            gfx_line(sx, top - 1, sx + f * 3, top - 2, ink);
            gfx_line(sx + f * 3, top - 2, sx + f * 2 + swing, sy + 10, ink);
        }
        gfx_box(sx - 2 + lean, top - 5, 5, 5, ink);
    } else {
        if (b->parts & PART_LEG_BACK)
            draw_leg(sx, top + 3, back_foot, foot_y, f * knee, ink);
        if (b->parts & PART_LEG_FRONT)
            draw_leg(sx, top + 3, front_foot, foot_y, f * knee, ink);
        gfx_box(sx - 2 + lean, top - 5, 5, 8, ink);
    }
    if (b->parts & PART_HEAD) {
        gfx_box(sx - 2 + lean, top - 10, 5, 5, ink);
        gfx_pixel(sx + lean + f, top - 8, ink);         /* an eye */
    } else {
        gfx_pixel(sx + lean - 1, top - 6, C_LRED);      /* the neck */
        gfx_pixel(sx + lean + 1, top - 6, C_LRED);
    }
    if ((b->parts & PART_ARM_FRONT) && !b->shielding) {    /* shielding, it holds the shield */
        hx = sx + lean + b->aim_x * 5 / 256;            /* the hand */
        hy = top - 4 + b->aim_y * 5 / 256;
        ex = hx + b->aim_x * w->gun_len / 256;
        ey = hy + b->aim_y * w->gun_len / 256;
        gfx_line(sx + lean, top - 4, hx, hy, ink);
        gfx_thick_line(hx, hy, ex, ey, w->gun_thick > 2 ? 2 : 1, C_YELLOW);
    }
    if (b->shielding)
        draw_shield(b, sx, sy, top);
    if (b->burn > 0) {
        int rx = sx + vrnd_pm(3), ry = sy + vrnd_pm(10);
        gfx_pixel(rx, ry, (frame & 1) ? C_YELLOW : C_LRED);
    }
}

void bodies_draw(int camx, int camy, int frame)
{
    int i, sx, sy;
    const Body *b;

    for (i = MAX_BODIES - 1; i >= 0; i--) {     /* the player last, on top */
        b = &bodies[i];
        if (!b->active)
            continue;
        sx = UNFIX(b->x) - camx;
        sy = UNFIX(b->y) - camy;
        if (sx < -20 || sy < -20 || sx > SCREEN_W + 20 || sy > SCREEN_H + 20)
            continue;
        draw_one(b, sx, sy, frame);
    }
}
