/* weapon.c: the weapon profiles, firing, and projectiles in flight. */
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
};

int player_ammo[WEAPON_COUNT];

typedef struct {
    int x, y, vx, vy;           /* fixed point */
    int life;
    int kind, team, damage, knock;
} Proj;

static Proj projs[MAX_PROJS];
static int count;

void projs_clear(void)
{
    count = 0;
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

void weapon_fire(Body *b)
{
    const Weapon *w;
    int i, mx, my, s, speed, dx, dy, spread;
    int px = -b->aim_y, py = b->aim_x;          /* at right angles to the aim */
    int one_arm = !(b->parts & PART_ARM_FRONT);

    if (b == player && player_ammo[b->weapon] == 0)
        b->weapon = W_PISTOL;                   /* dry: the pistol never is */
    w = &weapons[b->weapon];
    spread = w->spread;

    if (one_arm)
        spread = spread * 3 + 24;               /* fired from the hip by the other hand */
    /* The muzzle: it reaches further from the shoulder than a tile is wide, so with a door or
     * a pane right beside you it would be past it, and the shot would start on the far side.
     * So if anything solid is on the way out to it, the shot starts just short of that, and
     * its first step hits it. */
    for (i = 1; i <= 5 + w->gun_len; i++)
        if (world_solid_px(UNFIX(b->x + b->aim_x * i), UNFIX(SHOULDER_Y(b) + b->aim_y * i)))
            break;
    mx = b->x + b->aim_x * (i - 1);
    my = SHOULDER_Y(b) + b->aim_y * (i - 1);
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

    p->vy = MIN(p->vy + GRENADE_GRAVITY, FIX(6));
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

    while (i < count) {
        if (update_one(&projs[i]))
            i++;
        else
            projs[i] = projs[--count];
    }
}

void projs_draw(int camx, int camy, int frame)
{
    int i, sx, sy;
    const Proj *p;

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
