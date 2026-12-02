/* fx.c: explosions and the bits of show that go with them. */
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "gib.h"
#include "body.h"
#include "fx.h"
#include "prop.h"
#include "boss.h"
#include "sound.h"

#define MAX_FLASHES 12
typedef struct { int x, y, r, life, max; } Flash;

static Flash flashes[MAX_FLASHES];
static int flash_count;
int fx_shake;

void fx_clear(void)
{
    flash_count = 0;
    fx_shake = 0;
}

void fx_flash(int x, int y, int radius, int life)
{
    Flash *f;

    if (flash_count >= MAX_FLASHES)
        return;
    f = &flashes[flash_count++];
    f->x = x; f->y = y; f->r = radius; f->life = f->max = life;
}

void fx_blood(int x, int y, int vx, int vy, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        int rvx = vx + rnd_pm(300), rvy = vy + rnd_pm(300) - 128,
            rlife = 2 * TICK_HZ + rnd(2 * TICK_HZ);
        particle_spawn(P_BLOOD, x, y, rvx, rvy, rlife, C_LRED);
    }
}

void fx_sparks(int x, int y, int vx, int vy, int count, int colour)
{
    int i;

    for (i = 0; i < count; i++) {
        int rvx = vx + rnd_pm(320), rvy = vy + rnd_pm(320), rlife = 12 + rnd(16);
        particle_spawn(P_SPARK, x, y, rvx, rvy, rlife, colour);
    }
}

/* The damage a blast of this radius and damage does to each tile round it, when it's
 * centred on a tile (as gas going up always is): then that depends on nothing else, so
 * it's worked out once (an isqrt, a loop, and a divide, for each of the tiles) and kept,
 * for the last few blasts' sizes. -1: out of reach. */
#define BLAST_REACH 6                   /* tiles each way: a radius up to 52 pixels */
#define BLASTS_KEPT 4
typedef struct {
    int radius, damage, used;
    short dmg[2 * BLAST_REACH + 1][2 * BLAST_REACH + 1];
} BlastTiles;

static const BlastTiles *blast_tiles(int radius, int damage)
{
    static BlastTiles kept[BLASTS_KEPT];
    static int uses;
    BlastTiles *b = 0;
    int i, a, c, dx, dy, d;

    for (i = 0; i < BLASTS_KEPT; i++)
        if (kept[i].used && kept[i].radius == radius && kept[i].damage == damage) {
            kept[i].used = ++uses;
            return &kept[i];
        }
    for (i = 0; i < BLASTS_KEPT; i++)           /* the least lately used makes way */
        if (b == 0 || kept[i].used < b->used)
            b = &kept[i];
    b->radius = radius;
    b->damage = damage;
    b->used = ++uses;
    for (a = -BLAST_REACH; a <= BLAST_REACH; a++)
        for (c = -BLAST_REACH; c <= BLAST_REACH; c++) {
            dx = c * TILE;                      /* tile centre to tile centre */
            dy = a * TILE;
            d = isqrt(dx * dx + dy * dy);
            b->dmg[a + BLAST_REACH][c + BLAST_REACH] =
                (short)(d >= radius ? -1 : damage * (radius - d) / radius);
        }
    return b;
}

void fx_explode(int x, int y, int radius, int damage, int force, int sparks)
{
    int px = UNFIX(x), py = UNFIX(y), tx, ty, dx, dy, d, dmg, i, a, sp;
    const BlastTiles *kept = 0;

    sound_play(SND_EXPLOSION, px, py);
    if ((px & 7) == 4 && (py & 7) == 4 && radius < (BLAST_REACH + 1) * TILE - 4)
        kept = blast_tiles(radius, damage);     /* on a tile's centre: worked out already */

    /* Tiles: full damage at the centre, none at the edge. Wood and gas catch fire. */
    for (ty = (py - radius) >> 3; ty <= (py + radius) >> 3; ty++) {
        for (tx = (px - radius) >> 3; tx <= (px + radius) >> 3; tx++) {
            dx = tx * TILE + 4 - px;
            dy = ty * TILE + 4 - py;
            if (kept != 0)
                dmg = kept->dmg[dy / TILE + BLAST_REACH][dx / TILE + BLAST_REACH];
            else {
                d = isqrt(dx * dx + dy * dy);
                dmg = d >= radius ? -1 : damage * (radius - d) / radius;
            }
            if (dmg < 0)
                continue;
            world_damage(tx, ty, dmg, DMG_BLAST, dx * 64, dy * 64);
            if (rnd(2) == 0)
                world_ignite(tx, ty);
        }
    }
    bodies_blast(x, y, radius, damage, force);
    boss_blast(x, y, radius, damage);
    props_blast(x, y, radius, damage);
    gibs_push(x, y, radius * 2, force);

    for (i = 0; i < sparks; i++) {
        a = rnd(256);
        sp = rnd(force);
        particle_spawn(P_FIRE, x, y, COS(a) * sp / 256, SIN(a) * sp / 256, 8 + rnd(16), 0);
        if (i & 1) {
            sp = rnd(force * 3 / 2);
            {
                int rlife = 15 + rnd(20), rcolour = rnd(2) ? C_YELLOW : C_WHITE;
                particle_spawn(P_SPARK, x, y, COS(a + 90) * sp / 256, SIN(a + 90) * sp / 256,
                               rlife, rcolour);
            }
        }
        if ((i & 3) == 0) {
            int rx = x + FIX(rnd_pm(radius / 2)), ry = y + FIX(rnd_pm(radius / 2)),
                rvx = rnd_pm(96), rvy = -rnd(96), rlife = 40 + rnd(50);
            particle_spawn(P_SMOKE, rx, ry, rvx, rvy, rlife, 0);
        }
    }
    fx_flash(x, y, radius / 2 + 2, 6);
    fx_shake = MAX(fx_shake, radius / 4);
}

void fx_update(void)
{
    int i = 0;

    while (i < flash_count) {
        if (--flashes[i].life <= 0)
            flashes[i] = flashes[--flash_count];
        else
            i++;
    }
    if (fx_shake > 0)
        fx_shake--;
}

void fx_draw(int camx, int camy, int frame)
{
    int i, r;
    const Flash *f;

    (void)frame;
    for (i = 0; i < flash_count; i++) {        /* rings, growing as they fade */
        f = &flashes[i];
        if (f->r <= 4) {                        /* a muzzle flash */
            gfx_disc(UNFIX(f->x) - camx, UNFIX(f->y) - camy, f->r * f->life / f->max, C_YELLOW);
            continue;
        }
        r = f->r * (14 * f->max - 10 * f->life) / (10 * f->max);
        gfx_circle(UNFIX(f->x) - camx, UNFIX(f->y) - camy, r, C_WHITE);
        gfx_circle(UNFIX(f->x) - camx, UNFIX(f->y) - camy, r * 3 / 5, C_YELLOW);
    }
}
