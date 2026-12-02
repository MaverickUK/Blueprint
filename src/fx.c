#include "effect_rng.h"
/* fx.c: explosions and the bits of show that go with them. */
#include "common.h"
#include "gfx.h"
#include "drawroute.h"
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

    for (i = 0; i < count; i++)
        particle_spawn(P_BLOOD, x, y, vx + EFFECT_PM(300), vy + EFFECT_PM(300) - 128,
                       2 * TICK_HZ + EFFECT_RND(2 * TICK_HZ), C_LRED);
}

void fx_sparks(int x, int y, int vx, int vy, int count, int colour)
{
    int i;

    for (i = 0; i < count; i++)
        particle_spawn(P_SPARK, x, y, vx + EFFECT_PM(320), vy + EFFECT_PM(320), 12 + EFFECT_RND(16), colour);
}

static void blast_tile(int tx, int ty, int damage, int dx, int dy)
{
    world_damage(tx, ty, damage, DMG_BLAST, dx * 64, dy * 64);
    if (EFFECT_RND(2) == 0)
        world_ignite(tx, ty);
}

static void blast_tiles(int px, int py, int radius, int damage)
{
    int tx, ty, dx, dy, d, dmg;

    /* Tiles: full damage at the centre, none at the edge. Wood and gas catch fire. */
    for (ty = (py - radius) >> 3; ty <= (py + radius) >> 3; ty++) {
        for (tx = (px - radius) >> 3; tx <= (px + radius) >> 3; tx++) {
            dx = tx * TILE + 4 - px;
            dy = ty * TILE + 4 - py;
            d = isqrt(dx * dx + dy * dy);
            if (d >= radius)
                continue;
            dmg = damage * (radius - d) / radius;
            blast_tile(tx, ty, dmg, dx, dy);
        }
    }
}

static void blast_effects(int x, int y, int radius, int damage, int force, int sparks)
{
    int i, a, sp;

    bodies_blast(x, y, radius, damage, force);
    boss_blast(x, y, radius, damage);
    props_blast(x, y, radius, damage);
    gibs_push(x, y, radius * 2, force);

    for (i = 0; i < sparks; i++) {
        a = EFFECT_RND(256);
        sp = rnd(force);
        particle_spawn(P_FIRE, x, y, COS(a) * sp / 256, SIN(a) * sp / 256, 8 + EFFECT_RND(16), 0);
        if (i & 1) {
            sp = rnd(force * 3 / 2);
            particle_spawn(P_SPARK, x, y, COS(a + 90) * sp / 256, SIN(a + 90) * sp / 256,
                           15 + EFFECT_RND(20), EFFECT_RND(2) ? C_YELLOW : C_WHITE);
        }
        if ((i & 3) == 0)
            particle_spawn(P_SMOKE, x + FIX(rnd_pm(radius / 2)), y + FIX(rnd_pm(radius / 2)),
                           EFFECT_PM(96), -EFFECT_RND(96), 40 + EFFECT_RND(50), 0);
    }
    fx_flash(x, y, radius / 2 + 2, 6);
    fx_shake = MAX(fx_shake, radius / 4);
}

void fx_explode(int x, int y, int radius, int damage, int force, int sparks)
{
    int px = UNFIX(x), py = UNFIX(y);

    sound_play(SND_EXPLOSION, px, py);
    blast_tiles(px, py, radius, damage);
    blast_effects(x, y, radius, damage, force, sparks);
}

void fx_gas_explode(int tx, int ty)
{
    /* At radius 14 the nine tile centres in range are 0, 8, or floor(sqrt(128))
     * pixels away. Apply 30 * (14 - distance) / 14 in the usual row order. */
    static const unsigned char damage[3][3] = {
        { 6, 12,  6},
        {12, 30, 12},
        { 6, 12,  6}
    };
    int px = tx * TILE + TILE / 2, py = ty * TILE + TILE / 2;
    int dx, dy;

    sound_play(SND_EXPLOSION, px, py);
    for (dy = -1; dy <= 1; dy++)
        for (dx = -1; dx <= 1; dx++)
            blast_tile(tx + dx, ty + dy, damage[dy + 1][dx + 1], dx * TILE, dy * TILE);
    blast_effects(FIX(px), FIX(py), 14, 30, FIX(3), 6);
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
