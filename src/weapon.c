/* weapon.c: the weapon profiles, firing, and projectiles in flight. */
#include <stdio.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "fx.h"
#include "body.h"
#include "weapon.h"
#include "prop.h"
#include "boss.h"
#include "mission.h"
#include "sound.h"

/*  name           cool pel spread speed           var  dmg recoil proj         life knock shells len thick */
const Weapon weapons[WEAPON_COUNT] = {
    {"pistol",       16, 1,   8, FIX(7),            0,  12, 160, PROJ_BULLET,  60, 40, 1,  4, 2,   0},
    {"shotgun",      48, 8,  70, FIX(6),          300,   7, 650, PROJ_BULLET,  28, 50, 1,  6, 2,  10},
    {"machine gun",   5, 1,  28, FIX(7) + 128,      0,   6,  95, PROJ_BULLET,  50, 30, 1,  7, 2, 100},
    {"rockets",      55, 1,   0, FIX(3),            0, 160, 520, PROJ_ROCKET, 180,  0, 0,  7, 3,   5},
    {"flamer",        2, 1,  60, FIX(3) + 128,    128,   2,  22, PROJ_FLAME,   26,  0, 0,    6, 2, 140},
    {"grenades",     40, 1,   4, FIX(5),            0, 130, 300, PROJ_GRENADE,105,  0, 0,    6, 3,   5},
    /* The laser: a beam each tick, its damage each tick (to a body; a tile's is its
     * material's cut), its life the beam's reach in pixels, its pickup ticks of beam. */
    {"laser",         1, 1,   0, 0,                 0,   2,   0, PROJ_LASER,  400,  0, 0,    8, 2, 210},
    /* TNT: thrown, not fired; its life the fuse, three seconds; its damage at the centre of
     * a blast of TNT_RADIUS, enough for brick and wood across it, steel and stone beside it. */
    {"tnt",          35, 1,   0, FIX(4),            0, 600,   0, PROJ_TNT,    210,  0, 0,    4, 3,   5},
};

int player_ammo[WEAPON_COUNT];

/* A beam, kept from the tick it's fired to be drawn, and to know the tile it's cutting. */
typedef struct {
    const Body *owner;
    int life;                   /* 2 when fired, down 1 a tick: drawn while not 0 */
    int tx, ty, heat;           /* the tile it's on, and the ticks it has had */
    const Body *last_body;      /* the body it was last on: a hit is counted once */
    BeamPath path;
} Beam;
#define MAX_BEAMS 4
static Beam beams[MAX_BEAMS];
static int beam_count;

typedef struct {
    int x, y, vx, vy;           /* fixed point */
    int life;
    int kind, team, damage, knock;
} Proj;

static Proj projs[MAX_PROJS];
static int count;

/* A charge of TNT, thrown or stuck. */
typedef struct {
    int x, y, vx, vy;           /* fixed point */
    int fuse;                   /* ticks left */
    int stuck;                  /* 1: on a surface, which is the pixel (sx, sy) from it */
    int sx, sy;
    int team, damage;
} Charge;
static Charge charges[MAX_CHARGES];
static int charge_count;

void projs_clear(void)
{
    count = 0;
    beam_count = 0;
    charge_count = 0;
}

void proj_spawn(int kind, int team, int x, int y, int vx, int vy, int life, int damage, int knock)
{
    Proj *p;

    if (count >= MAX_PROJS)
        return;
    p = &projs[count++];
    p->x = x; p->y = y; p->vx = vx; p->vy = vy;
    p->life = life;
    p->kind = kind;
    p->team = team;
    p->damage = damage;
    p->knock = knock;
}

/* ---- The laser ---- */

#define BEAM_NEAR 16

/* How many more steps of dv (fixed point) v can take and stay in tile t (UNFIX(v) >> 3 == t):
 * none in the way when dv is 0. */
static int steps_in_tile(int v, int dv, int t, int none)
{
    if (dv > 0)
        return (FIX(t * TILE + TILE) - 1 - v) / dv;
    if (dv < 0)
        return (v - FIX(t * TILE)) / -dv;
    return none;
}

void beam_trace(int x0, int y0, int dx, int dy, int team, int reach, int ignite, BeamPath *out)
{
    const Body *near_by[BEAM_NEAR], *here[BEAM_NEAR], *b;
    int near_tx0[BEAM_NEAR], near_tx1[BEAM_NEAR], near_ty0[BEAM_NEAR], near_ty1[BEAM_NEAR];
    int left, right, top, bottom;
    int near_count = 0, here_count = 0, shields_here = 0, solid = 0, busy = 0;
    int x = FIX(x0) + 128, y = FIX(y0) + 128;   /* the middle of the pixel */
    int lastx, lasty, ox, oy, px, py, tx, ty, ctx = -1, cty = -1, d, i, m, flags, t, s, r;
    int bounces = 0, has_boss, bx0 = 0, by0 = 0, bx1 = 0, by1 = 0, bx, tile_prop = 0, n, k;
    int mirror_tx = -1, mirror_ty = -1, side = 0, turned = 0;

    out->n = 1;
    out->x[0] = x0;
    out->y[0] = y0;
    out->hit = BEAM_NOTHING;
    out->body = 0;
    /* The bodies it could reach, found once, with the tiles their boxes (or shields) reach
     * into; then, for each tile it enters, those that reach into it. Whether the tile is solid, and whether anything at all is
     * in it (a body, furniture, the boss), is worked out then too, once a tile: most tiles
     * are empty air, and a pixel in one costs only the step. */
    for (i = 0; i < MAX_BODIES && near_count < BEAM_NEAR; i++) {
        b = &bodies[i];
        if (b->active && b->team != team && ABS(UNFIX(b->x) - x0) <= reach + 16
                && ABS(UNFIX(b->y) - y0) <= reach + 24) {
            /* Its box, pixels: [left, right) across, [top, bottom) down; a tile reaches it
             * if any of its 8 pixels does. (>> 3 rounds down, negatives too.) */
            r = b->shielding ? 16 : 0;
            left = UNFIX(b->x) - BODY_HW - r;
            right = UNFIX(b->x) + BODY_HW + r;
            top = UNFIX(BODY_TOP(b)) - r;
            bottom = UNFIX(b->y) + BODY_HH + r;
            near_tx0[near_count] = ((left - TILE) >> 3) + 1;
            near_tx1[near_count] = (right - 1) >> 3;
            near_ty0[near_count] = ((top - TILE) >> 3) + 1;
            near_ty1[near_count] = (bottom - 1) >> 3;
            near_by[near_count++] = b;
        }
    }
    has_boss = team == TEAM_PLAYER && boss_box(&bx0, &by0, &bx1, &by1);
    px = x0;
    py = y0;
    for (d = 0; d < reach; d++) {
        lastx = x;
        lasty = y;
        ox = px;
        oy = py;
        x += dx;
        y += dy;
        px = UNFIX(x);
        py = UNFIX(y);
        tx = px >> 3;
        ty = py >> 3;
        if (tx != ctx || ty != cty) {
            ctx = tx;
            cty = ty;
            here_count = shields_here = 0;
            for (i = 0; i < near_count; i++)
                if (tx >= near_tx0[i] && tx <= near_tx1[i] && ty >= near_ty0[i] && ty <= near_ty1[i]) {
                    here[here_count++] = near_by[i];
                    shields_here |= near_by[i]->shielding;
                }
            tile_prop = prop_cell(tx, ty);
            solid = world_solid(tx, ty);
            busy = here_count || tile_prop || (has_boss && tx * TILE + TILE > bx0 && tx * TILE <= bx1
                                               && ty * TILE + TILE > by0 && ty * TILE <= by1);
            if (ignite && world_gas_px(px, py) >= GAS_IGNITE && world_fire_px(px, py) == 0)
                world_ignite(tx, ty);
        }
        if (solid) {
            if ((unsigned)tx >= (unsigned)world_w || (unsigned)ty >= (unsigned)world_h) {
                px = ox;                        /* off the map: it ends at the edge */
                py = oy;
                break;
            }
            m = world[ty][tx].mat;
            flags = materials[m].flags;
            if (flags & MF_PANE)
                continue;                       /* glass: on through it */
            if (!(flags & MF_MIRROR)) {
                out->hit = BEAM_TILE;
                out->tx = tx;
                out->ty = ty;
                break;
            }
            if (bounces == BEAM_BOUNCES) {      /* turned enough: it ends at this one */
                px = ox;
                py = oy;
                break;
            }
            if (m == M_MIRROR) {
                /* Flat: back off the face it met, from the pixel before. */
                if ((ox >> 3) != tx && (oy >> 3) == ty)
                    dx = -dx;
                else if ((oy >> 3) != ty && (ox >> 3) == tx)
                    dy = -dy;
                else {                          /* a corner: straight back */
                    dx = -dx;
                    dy = -dy;
                }
                x = lastx;
                y = lasty;
                px = ox;
                py = oy;
                out->x[out->n] = px;
                out->y[out->n] = py;
                out->n++;
                bounces++;
                continue;
            }
            /* Diagonal: on into the tile, turning where it crosses the line from corner to
             * corner, which side of it is (px & 7) + (py & 7) - 7 for /, and
             * (px & 7) - (py & 7) for \. */
            s = m == M_MIRROR_UP ? (px & 7) + (py & 7) - 7 : (px & 7) - (py & 7);
            if (tx != mirror_tx || ty != mirror_ty) {
                mirror_tx = tx;
                mirror_ty = ty;
                side = s;
                turned = 0;
            }
            if (!turned && (s == 0 || (s > 0) != (side > 0))) {
                if (m == M_MIRROR_UP) {
                    t = dx; dx = -dy; dy = -t;
                } else {
                    t = dx; dx = dy; dy = t;
                }
                turned = 1;                     /* back the way it came, on this side */
                out->x[out->n] = px;
                out->y[out->n] = py;
                out->n++;
                bounces++;
            }
            continue;
        }
        if (!busy) {
            /* Nothing in this tile to stop it: on to its last pixel in the tile at once, as
             * stepping there would (nothing it passes does anything), so the next step is
             * into the next tile. */
            k = MIN(steps_in_tile(x, dx, tx, reach), steps_in_tile(y, dy, ty, reach));
            k = MIN(k, reach - 1 - d);
            if (k > 0) {
                x += k * dx;
                y += k * dy;
                d += k;
                px = UNFIX(x);
                py = UNFIX(y);
            }
            continue;
        }
        if (shields_here && (b = body_shield_at(x, y, team)) != 0) {
            out->hit = BEAM_SHIELD;
            out->body = (Body *)b;
            break;
        }
        for (i = 0; i < here_count; i++) {
            b = here[i];
            bx = UNFIX(b->x);
            if (px >= bx - BODY_HW && px < bx + BODY_HW && py >= UNFIX(BODY_TOP(b))
                    && py < UNFIX(b->y) + BODY_HH)
                break;
        }
        if (i < here_count) {
            out->hit = BEAM_BODY;
            out->body = (Body *)here[i];
            break;
        }
        if (has_boss && px >= bx0 && px <= bx1 && py >= by0 && py <= by1
                && (n = boss_part_in_box(px, py)) >= 0) {
            out->hit = BEAM_BOSS;
            out->part = n;
            break;
        }
        if (tile_prop && (n = prop_at(px, py)) != 0) {
            out->hit = BEAM_PROP;
            out->prop = n - 1;
            break;
        }
    }
    out->x[out->n] = px;
    out->y[out->n] = py;
    out->n++;
    out->dx = dx;
    out->dy = dy;
}

void weapon_muzzle(const Body *b, int *x, int *y)
{
    int i, len = 5 + weapons[b->weapon].gun_len;

    /* The muzzle reaches further from the shoulder than a tile is wide, so with a door or
     * a pane right beside you it would be past it, and the shot would start on the far side.
     * So if anything solid is on the way out to it, the shot starts just short of that, and
     * its first step hits it. */
    for (i = 1; i <= len; i++)
        if (world_solid_px(UNFIX(b->x + b->aim_x * i), UNFIX(SHOULDER_Y(b) + b->aim_y * i)))
            break;
    *x = b->x + b->aim_x * (i - 1);
    *y = SHOULDER_Y(b) + b->aim_y * (i - 1);
}

static Beam *beam_of(const Body *b)
{
    int i;

    for (i = 0; i < beam_count; i++)
        if (beams[i].owner == b)
            return &beams[i];
    if (beam_count == MAX_BEAMS)
        beams[0] = beams[--beam_count];         /* full: the oldest makes way */
    beams[beam_count].owner = b;
    beams[beam_count].life = 0;
    return &beams[beam_count++];
}

const BeamPath *weapon_beam_path(const Body *b)
{
    int i;

    for (i = 0; i < beam_count; i++)
        if (beams[i].owner == b && beams[i].life > 0)
            return &beams[i].path;
    return 0;
}

/* A tick of b's beam: traced from the muzzle (mx, my), fixed point, and what it ends on
 * hurt. */
static void fire_beam(Body *b, const Weapon *w, int mx, int my)
{
    Beam *bm = beam_of(b);
    BeamPath *path = &bm->path;
    int first = bm->life == 0, ex, ey, dx, dy;

    beam_trace(UNFIX(mx), UNFIX(my), b->aim_x, b->aim_y, b->team, w->life, 1, path);
    bm->life = 2;
    ex = FIX(path->x[path->n - 1]) + 128;
    ey = FIX(path->y[path->n - 1]) + 128;
    dx = path->dx;
    dy = path->dy;
    if (b == player && first)
        stats.shots++;
    if (path->hit != BEAM_BODY)
        bm->last_body = 0;
    switch (path->hit) {
    case BEAM_TILE:
        if (first || path->tx != bm->tx || path->ty != bm->ty) {
            bm->tx = path->tx;                  /* a new tile: from what it has had already */
            bm->ty = path->ty;
            bm->heat = world_heat_done(path->tx, path->ty);
        }
        if (world_heat(path->tx, path->ty, ++bm->heat, dx * 2, dy * 2)) {
            if (rnd(2) == 0)
                fx_sparks(ex - dx * 2, ey - dy * 2, -dx * 2, -dy * 2, 1, C_LRED);
        } else if (rnd(4) == 0) {               /* bedrock: it only glows */
            fx_sparks(ex - dx * 2, ey - dy * 2, -dx, -dy, 1, C_YELLOW);
        }
        break;
    case BEAM_BODY:
        if (b == player && path->body != bm->last_body)
            stats.hits++;
        bm->last_body = path->body;
        body_hit(path->body, w->damage, ex, ey, 0, 0, DMG_BULLET);
        if (rnd(3) == 0)
            fx_blood(ex, ey, -dx, -dy, 2);
        break;
    case BEAM_SHIELD:
        body_shield_hit(path->body, w->damage, 0, 0);
        if (rnd(2) == 0)
            fx_sparks(ex - dx * 2, ey - dy * 2, -dx * 2, -dy * 2, 1, C_YELLOW);
        break;
    case BEAM_BOSS:
        if (b == player && first)
            stats.hits++;
        boss_hit(path->part, PROJ_LASER, w->damage, ex, ey, dx, dy);
        break;
    case BEAM_PROP:
        prop_damage(path->prop, w->damage, 0, 0);
        if (rnd(16) == 0)
            prop_ignite(path->prop);
        break;
    }
}

/* A charge thrown from (mx, my), fixed, along b's aim; 0 if there are too many out. */
static int throw_charge(const Body *b, const Weapon *w, int mx, int my)
{
    Charge *c;

    if (charge_count >= MAX_CHARGES)
        return 0;
    c = &charges[charge_count++];
    c->x = mx;
    c->y = my;
    c->vx = b->aim_x * w->speed / 256;
    c->vy = b->aim_y * w->speed / 256;
    c->fuse = w->life;
    c->stuck = 0;
    c->sx = c->sy = 0;
    c->team = b->team;
    c->damage = w->damage;
    return 1;
}

void weapon_fire(Body *b)
{
    const Weapon *w;
    int i, mx, my, s, speed, dx, dy, spread;
    int px = -b->aim_y, py = b->aim_x;          /* at right angles to the aim */
    int one_arm = !(b->parts & PART_ARM_FRONT);

    if (b == player && player_ammo[b->weapon] == 0)
        b->weapon = W_PISTOL;                   /* dry: the pistol never is (and on a level
                                                 * for one weapon, that one never is) */
    w = &weapons[b->weapon];
    spread = w->spread;

    if (one_arm)
        spread = spread * 3 + 24;               /* fired from the hip by the other hand */
    weapon_muzzle(b, &mx, &my);
    if (w->proj == PROJ_LASER) {
        fire_beam(b, w, mx, my);
        b->cooldown = w->cooldown;              /* every tick: one arm or two */
        sound_play(SND_LASER, UNFIX(b->x), UNFIX(b->y));
        if (b == player && player_ammo[b->weapon] > 0 && --player_ammo[b->weapon] == 0)
            b->weapon = W_PISTOL;
        return;
    }
    if (w->proj == PROJ_TNT) {
        if (!throw_charge(b, w, mx, my)) {
            b->cooldown = 8;                    /* too many out: try again in a moment */
            return;
        }
        b->cooldown = w->cooldown;
        sound_play(SND_TNT, UNFIX(b->x), UNFIX(b->y));
        if (b == player) {
            stats.shots++;
            if (player_ammo[b->weapon] > 0 && --player_ammo[b->weapon] == 0)
                b->weapon = W_PISTOL;
        }
        return;
    }
    for (i = 0; i < w->pellets; i++) {
        s = rnd_pm(spread);
        speed = w->speed + rnd_pm(w->speed_var);
        dx = b->aim_x + px * s / 256;
        dy = b->aim_y + py * s / 256;
        proj_spawn(w->proj, b->team, mx, my, dx * speed / 256, dy * speed / 256, w->life,
              w->damage, w->knock);
    }
    /* Recoil: the shooter is pushed back along the line of fire. */
    b->vx -= b->aim_x * w->recoil / 256;
    b->vy -= b->aim_y * w->recoil / 256;
    b->cooldown = one_arm ? w->cooldown * 2 : w->cooldown;
    sound_play(SND_PISTOL + b->weapon, UNFIX(b->x), UNFIX(b->y));   /* in weapon order */
    if (b == player) {
        stats.shots++;
        if (player_ammo[b->weapon] > 0 && --player_ammo[b->weapon] == 0)
            b->weapon = W_PISTOL;
    }

    if (w->proj == PROJ_BULLET) {
        fx_flash(mx, my, 2 + w->pellets / 3, 2);
        fx_sparks(mx, my, b->aim_x * 3, b->aim_y * 3, 2, C_YELLOW);
    }
    if (w->proj == PROJ_ROCKET) {               /* back blast */
        for (i = 0; i < 6; i++) {
            int rvx = -b->aim_x * 3 + rnd_pm(128), rvy = -b->aim_y * 3 + rnd_pm(128),
                rlife = 30 + rnd(30);
            particle_spawn(P_SMOKE, b->x - b->aim_x * 6, SHOULDER_Y(b) - b->aim_y * 6, rvx,
                           rvy, rlife, 0);
        }
    }
    if (w->shells) {
        int rvx = -b->facing * (128 + rnd(128)), rvy = -FIX(1) - rnd(256), rlife = 70 + rnd(40);
        particle_spawn(P_SHELL, b->x, SHOULDER_Y(b), rvx, rvy, rlife, 0);
    }
}

/* A projectile reaching a solid tile; (sx, sy) is the step it was taking. */
/* What a bullet sounds like on material m: glass makes its own when it breaks. */
static int hit_sound(int m)
{
    switch (m) {
    case M_STEEL: case M_ALUMINIUM: return SND_HIT_STEEL;
    case M_WOOD: case M_DOOR: return SND_HIT_WOOD;
    case M_GLASS: case M_PANE: case M_THICK_GLASS: case M_CANISTER: return -1;
    case M_MIRROR_UP: case M_MIRROR_DOWN: case M_MIRROR: return SND_GLASS;
    }
    return SND_HIT_STONE;
}

static void hit_tile(Proj *p, int tx, int ty, int sx, int sy)
{
    switch (p->kind) {
    case PROJ_BULLET:
        if (tx >= 0 && ty >= 0 && tx < world_w && ty < world_h)
            sound_play(hit_sound(world[ty][tx].mat), UNFIX(p->x), UNFIX(p->y));
        world_damage(tx, ty, p->damage, DMG_BULLET, p->vx, p->vy);
        fx_sparks(p->x - sx, p->y - sy, -sx / 2, -sy / 2, 3 + rnd(3), C_YELLOW);
        break;
    case PROJ_ROCKET:
        fx_explode(p->x - sx, p->y - sy, 30, p->damage, FIX(5), 40);
        break;
    case PROJ_FLAME:
        if (rnd(2) == 0)
            world_ignite(tx, ty);
        {
            int rvx = rnd_pm(64), rvy = -rnd(96), rlife = 12 + rnd(10);
            particle_spawn(P_FIRE, p->x - sx, p->y - sy, rvx, rvy, rlife, 0);
        }
        break;
    }
}

static void hit_body(Proj *p, Body *b)
{
    switch (p->kind) {
    case PROJ_BULLET:
        sound_play(SND_HIT_BODY, UNFIX(p->x), UNFIX(p->y));
        fx_blood(p->x, p->y, p->vx / 3, p->vy / 3, 4 + p->damage / 2);
        fx_sparks(p->x, p->y, p->vx / 3, p->vy / 3, 2, C_LRED);
        body_hit(b, p->damage, p->x, p->y, p->vx * p->knock / 256, p->vy * p->knock / 256,
                 DMG_BULLET);
        break;
    case PROJ_ROCKET:
        fx_explode(p->x, p->y, 30, p->damage, FIX(5), 40);
        break;
    case PROJ_GRENADE:
        fx_explode(p->x, p->y, GRENADE_RADIUS, p->damage, FIX(4), 32);
        break;
    case PROJ_FLAME:
        b->burn = MAX(b->burn, 2 * TICK_HZ);
        body_hit(b, p->damage, p->x, p->y, p->vx / 16, p->vy / 16, DMG_FIRE);
        break;
    }
}

/* A projectile meeting a shield that's up. A rocket goes off there, in front of it, so
 * the shield takes the blast too. */
static void hit_shield(Proj *p, Body *b)
{
    switch (p->kind) {
    case PROJ_BULLET:
        sound_play(SND_HIT_STEEL, UNFIX(p->x), UNFIX(p->y));
        /* braced: half the push across, a quarter up and down */
        body_shield_hit(b, p->damage, p->vx * p->knock / 512, p->vy * p->knock / 1024);
        break;
    case PROJ_ROCKET:
        fx_explode(p->x, p->y, 30, p->damage, FIX(5), 40);
        break;
    case PROJ_GRENADE:
        fx_explode(p->x, p->y, GRENADE_RADIUS, p->damage, FIX(4), 32);
        break;
    case PROJ_FLAME:
        body_shield_hit(b, p->damage, p->vx / 32, p->vy / 64);
        break;
    }
}

/* A projectile reaching furniture n; (sx, sy) is the step it was taking. */
static void hit_prop(Proj *p, int n, int sx, int sy)
{
    switch (p->kind) {
    case PROJ_BULLET:
        sound_play(SND_HIT_WOOD, UNFIX(p->x), UNFIX(p->y));
        prop_damage(n, p->damage, p->vx, p->vy);
        fx_sparks(p->x - sx, p->y - sy, -sx / 2, -sy / 2, 2, C_YELLOW);
        break;
    case PROJ_ROCKET:
        fx_explode(p->x - sx, p->y - sy, 30, p->damage, FIX(5), 40);
        break;
    case PROJ_FLAME:
        prop_ignite(n);
        break;
    }
}

/* A grenade: falls, bounces off walls and floors (each axis on its own, like a particle;
 * it's never faster than 6 px/tick, less than a tile, so it can't pass through one), and
 * goes off when its fuse runs out or it meets an enemy. Returns 0 when it has gone off. */
static int update_grenade(Proj *p)
{
    int nx, ny;
    Body *b;

    p->vy = MIN(p->vy + GRAV(GRENADE_GRAVITY), FIX(6));
    if (world_breaches > 0 && world_suction(UNFIX(p->x), UNFIX(p->y), &p->vx, &p->vy)) {
        p->vx = CLAMP(p->vx, -FIX(6), FIX(6));
        p->vy = CLAMP(p->vy, -FIX(6), FIX(6));
    }
    nx = p->x + p->vx;
    if (world_solid_px(UNFIX(nx), UNFIX(p->y))) {
        p->vx = -p->vx * GRENADE_BOUNCE / 256;
        p->vy = p->vy * 200 / 256;
    } else {
        p->x = nx;
    }
    ny = p->y + p->vy;
    if (world_solid_px(UNFIX(p->x), UNFIX(ny))) {
        p->vy = -p->vy * GRENADE_BOUNCE / 256;
        p->vx = p->vx * 200 / 256;             /* rolls to a stop on the floor */
    } else {
        p->y = ny;
    }
    if (rnd(3) == 0) {
        int rvx = rnd_pm(32), rvy = -rnd(48), rlife = 12 + rnd(12);
        particle_spawn(P_SMOKE, p->x, p->y, rvx, rvy, rlife, 0);
    }
    b = body_at(p->x, p->y, p->team);
    if (b == 0)
        b = body_shield_at(p->x, p->y, p->team);    /* goes off against a shield too */
    if (b != 0 || --p->life <= 0
            || (p->team == TEAM_PLAYER && boss_part_at(UNFIX(p->x), UNFIX(p->y)) >= 0)) {
        fx_explode(p->x, p->y, GRENADE_RADIUS, p->damage, FIX(4), 32);
        return 0;
    }
    return 1;
}

/* A bullet at (px, py), world pixels: if it's on a charge, the charge goes off next tick. */
static int shoot_charge(int px, int py)
{
    int i;
    Charge *c;

    for (i = 0; i < charge_count; i++) {
        c = &charges[i];
        if (ABS(px - UNFIX(c->x)) <= 2 && ABS(py - UNFIX(c->y)) <= 2) {
            c->fuse = MIN(c->fuse, 1);
            fx_sparks(c->x, c->y, 0, -FIX(1), 3, C_YELLOW);
            return 1;
        }
    }
    return 0;
}

int charges_in(int x0, int y0, int x1, int y1)
{
    int i, x, y;

    for (i = 0; i < charge_count; i++) {
        x = UNFIX(charges[i].x);
        y = UNFIX(charges[i].y);
        if (x >= x0 && x < x1 && y >= y0 && y < y1)
            return 1;
    }
    return 0;
}

void charges_blast(int x, int y, int radius)
{
    int i, dx, dy, d;
    Charge *c;

    for (i = 0; i < charge_count; i++) {
        c = &charges[i];
        dx = UNFIX(c->x - x);
        dy = UNFIX(c->y - y);
        if (ABS(dx) >= radius || ABS(dy) >= radius)
            continue;
        d = isqrt(dx * dx + dy * dy);
        if (d < radius)                         /* the nearer, the sooner: a ripple */
            c->fuse = MIN(c->fuse, 4 + d / 3);
    }
}

/* Moves a charge to the first solid pixel along one axis, a pixel at a time, from (px, py)
 * by (sx, sy); it stops on the last free one and sticks to the solid one beyond. */
static void stick(Charge *c, int px, int py, int sx, int sy)
{
    int i;

    for (i = 0; i < 8 && !world_solid_px(px + sx, py + sy); i++) {
        px += sx;
        py += sy;
    }
    c->x = FIX(px) + 128;
    c->y = FIX(py) + 128;
    c->vx = c->vy = 0;
    c->stuck = 1;
    c->sx = sx;
    c->sy = sy;
    sound_play(SND_HIT_WOOD, px, py);
}

/* A charge: falls until it touches something solid (each axis on its own, as a grenade:
 * never faster than 6 px/tick), sticks there while it's there, and goes off when its fuse
 * runs out. Returns 0 when it has gone off. */
static int update_charge(Charge *c)
{
    int px = UNFIX(c->x), py = UNFIX(c->y), nx, ny;

    if (c->stuck && !world_solid_px(px + c->sx, py + c->sy))
        c->stuck = 0;                           /* what it was on has gone: it falls */
    if (!c->stuck) {
        c->vy = MIN(c->vy + GRAV(GRENADE_GRAVITY), FIX(6));
        if (world_breaches > 0 && world_suction(px, py, &c->vx, &c->vy)) {
            c->vx = CLAMP(c->vx, -FIX(6), FIX(6));
            c->vy = CLAMP(c->vy, -FIX(6), FIX(6));
        }
        if (world_any_water && world_water_px(px, py) >= WATER_DOUSE) {    /* in water: it slows, and sinks */
            c->vx = c->vx * 200 / 256;
            c->vy = MIN(c->vy, FIX(1));
        }
        nx = c->x + c->vx;
        if (world_solid_px(UNFIX(nx), py)) {
            stick(c, px, py, c->vx > 0 ? 1 : -1, 0);
        } else {
            c->x = nx;
            ny = c->y + c->vy;
            if (world_solid_px(UNFIX(c->x), UNFIX(ny)))
                stick(c, UNFIX(c->x), py, 0, c->vy > 0 ? 1 : -1);
            else
                c->y = ny;
        }
    }
    if ((c->fuse & 7) == 0) {                   /* the fuse fizzes */
        int rvx = rnd_pm(48), rvy = -rnd(64), rlife = 6 + rnd(6);
        particle_spawn(P_SPARK, c->x, c->y - FIX(2), rvx, rvy, rlife, C_YELLOW);
    }
    if (--c->fuse <= 0) {
        fx_explode(c->x, c->y, TNT_RADIUS, c->damage, TNT_FORCE, 60);
        return 0;
    }
    return 1;
}

/* Moves one projectile; returns 0 when it's done with. */
static int update_one(Proj *p)
{
    int steps, sx, sy, i, px, py, n;
    Body *b;

    if (p->kind == PROJ_GRENADE)
        return update_grenade(p);
    if (p->kind == PROJ_ROCKET) {
        if (ABS(p->vx) + ABS(p->vy) < FIX(6)) { /* speeds up as it goes */
            p->vx += p->vx / 20;
            p->vy += p->vy / 20;
        }
        {
            int rvx = rnd_pm(48), rvy = rnd_pm(48), rlife = 20 + rnd(25);
            particle_spawn(P_SMOKE, p->x, p->y, rvx, rvy, rlife, 0);
        }
        if (rnd(2) == 0) {
            int rvx = rnd_pm(64), rvy = rnd_pm(64);
            particle_spawn(P_FIRE, p->x - p->vx, p->y - p->vy, rvx, rvy, 6, 0);
        }
    } else if (p->kind == PROJ_FLAME) {
        p->vx = p->vx * 242 / 256;
        p->vy = p->vy * 242 / 256 - 5;          /* slows, and rises: it's hot */
        if (rnd(3) == 0)
            particle_spawn(P_FIRE, p->x, p->y, p->vx / 2, p->vy / 2, 8 + rnd(8), 0);
    }

    /* Step at most 3 pixels at a time, so nothing is missed between steps. */
    steps = MAX(ABS(p->vx), ABS(p->vy)) / FIX(3) + 1;
    sx = p->vx / steps;
    sy = p->vy / steps;
    for (i = 0; i < steps; i++) {
        p->x += sx;
        p->y += sy;
        px = UNFIX(p->x);
        py = UNFIX(p->y);
        if (world_solid_px(px, py)) {
            hit_tile(p, px >> 3, py >> 3, sx, sy);
            return 0;
        }
        if (charge_count > 0 && p->kind == PROJ_BULLET && shoot_charge(px, py))
            return 0;
        if (p->kind == PROJ_FLAME && world_any_water && world_water_px(px, py) >= WATER_DOUSE) {
            if (rnd(3) == 0) {                  /* out, in a puff of steam */
                int rvx = rnd_pm(48), rvy = -rnd(96), rlife = 15 + rnd(15);
                particle_spawn(P_SMOKE, p->x, p->y, rvx, rvy, rlife, C_WHITE);
            }
            return 0;
        }
        b = body_shield_at(p->x, p->y, p->team);
        if (b != 0) {                           /* a shield: it stops there */
            hit_shield(p, b);
            return 0;
        }
        b = body_at(p->x, p->y, p->team);
        if (b != 0) {
            if (p->team == TEAM_PLAYER)
                stats.hits++;
            hit_body(p, b);
            return 0;
        }
        if (p->team == TEAM_PLAYER && (n = boss_part_at(px, py)) >= 0) {
            stats.hits++;
            boss_hit(n, p->kind, p->damage, p->x, p->y, sx, sy);
            return 0;
        }
        n = prop_at(px, py);
        if (n != 0) {                           /* furniture: it takes the hit */
            hit_prop(p, n - 1, sx, sy);
            return 0;
        }
        if (p->kind == PROJ_FLAME && world_fire_px(px, py) == 0)
            world_ignite(px >> 3, py >> 3);     /* lights any gas it's in */
    }
    if (--p->life <= 0) {
        if (p->kind == PROJ_ROCKET)
            fx_explode(p->x, p->y, 30, p->damage, FIX(5), 40);
        return 0;
    }
    return 1;
}

void projs_update(void)
{
    int i = 0;

    while (i < beam_count) {                    /* a beam not fired again this tick goes */
        if (--beams[i].life > 0 && beams[i].owner->active)
            i++;
        else
            beams[i] = beams[--beam_count];
    }
    i = 0;

    while (i < count) {                         /* off the sheet (@EDGES OPEN): gone */
        if (!WORLD_OFF_EDGE(UNFIX(projs[i].x), UNFIX(projs[i].y)) && update_one(&projs[i]))
            i++;
        else
            projs[i] = projs[--count];
    }
    i = 0;
    while (i < charge_count) {
        if (!WORLD_OFF_EDGE(UNFIX(charges[i].x), UNFIX(charges[i].y))
                && update_charge(&charges[i]))
            i++;
        else
            charges[i] = charges[--charge_count];
    }
}

/* A beam: a yellow line, a white point at each turn, and where it ends a flare that
 * flickers (drawing's own random numbers), ringed light red on what it's cutting. */
static void draw_beam(const Beam *bm, int camx, int camy)
{
    const BeamPath *path = &bm->path;
    int k, x, y, r;

    for (k = 1; k < path->n; k++)
        gfx_line(path->x[k - 1] - camx, path->y[k - 1] - camy, path->x[k] - camx,
                 path->y[k] - camy, C_YELLOW);
    for (k = 1; k < path->n - 1; k++) {
        x = path->x[k] - camx;
        y = path->y[k] - camy;
        gfx_rect(x - 1, y, 3, 1, C_WHITE);
        gfx_rect(x, y - 1, 1, 3, C_WHITE);
    }
    if (path->hit == BEAM_NOTHING)
        return;
    x = path->x[path->n - 1] - camx;
    y = path->y[path->n - 1] - camy;
    r = 1 + vrnd(2);
    gfx_disc(x, y, r, C_WHITE);
    if (path->hit == BEAM_TILE)
        gfx_circle(x, y, r + 2, C_LRED);
}

/* A charge: three sticks, taped, a spark on its fuse; beside it, the seconds left, and
 * round it the reach of its blast, which flashes light red in its last second. */
static void draw_charge(const Charge *c, int camx, int camy, int frame)
{
    int x = UNFIX(c->x) - camx, y = UNFIX(c->y) - camy, last = c->fuse < TICK_HZ;
    char buf[8];

    if (x < -TNT_RING || x > SCREEN_W + TNT_RING || y < -TNT_RING || y > SCREEN_H + TNT_RING)
        return;
    if (!last || (frame & 4))
        gfx_dotted_circle(x, y, TNT_RING, last ? C_LRED : C_LCYAN);
    gfx_rect(x - 2, y - 1, 5, 3, C_LRED);
    gfx_line(x, y - 1, x, y + 1, C_WHITE);
    if (frame & 2)
        gfx_pixel(x + 1, y - 3, C_YELLOW);
    sprintf(buf, "%d.%d", c->fuse / TICK_HZ, c->fuse % TICK_HZ * 10 / TICK_HZ);
    gfx_text(x + 4, y - 8, buf, last ? C_LRED : C_WHITE);
}

void projs_draw(int camx, int camy, int frame)
{
    int i, sx, sy;
    const Proj *p;

    for (i = 0; i < beam_count; i++)
        draw_beam(&beams[i], camx, camy);
    for (i = 0; i < charge_count; i++)
        draw_charge(&charges[i], camx, camy, frame);

    for (i = 0; i < count; i++) {
        p = &projs[i];
        sx = UNFIX(p->x) - camx;
        sy = UNFIX(p->y) - camy;
        switch (p->kind) {
        case PROJ_BULLET:                       /* a dashed tracer, a tick long */
            gfx_dashed_line(sx, sy, sx - UNFIX(p->vx), sy - UNFIX(p->vy), C_WHITE, 2, 1);
            break;
        case PROJ_ROCKET:
            gfx_box(sx - 1, sy - 1, 3, 3, C_WHITE);
            gfx_pixel(sx - UNFIX(p->vx), sy - UNFIX(p->vy), (frame & 1) ? C_YELLOW : C_WHITE);
            break;
        case PROJ_FLAME:
            gfx_rect(sx, sy, 2, 2, p->life > 16 ? C_YELLOW : p->life > 8 ? C_LRED : C_RED);
            break;
        case PROJ_GRENADE:                      /* a shell, its fuse blinking faster as */
            gfx_box(sx - 1, sy - 1, 3, 3, C_WHITE);     /* it runs down */
            if ((frame >> (p->life > 35 ? 3 : 1)) & 1)
                gfx_pixel(sx, sy - 2, C_LRED);
            break;
        }
    }
}
