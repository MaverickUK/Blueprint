/* gib.c: tumbling pieces and falling blocks. See gib.h. */
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "body.h"
#include "gib.h"

static Gib gibs[MAX_GIBS];
static int count;

void gibs_clear(void)
{
    count = 0;
}

int gib_count(void)
{
    return count;
}

const Gib *gib_at(int i)
{
    return &gibs[i];
}

/* Half the size of the box around a gib at a (byte) angle, in pixels. */
static void extents(const Gib *g, int angle, int *hw, int *hh)
{
    *hw = ABS(COS(angle)) * g->len / 512 + (g->thick + 1) / 2;
    *hh = ABS(SIN(angle)) * g->len / 512 + (g->thick + 1) / 2;
}

Gib *gib_spawn(int x, int y, int vx, int vy, int angle, int spin, int len, int thick,
               int colour, int life, int bleed)
{
    Gib *g;
    int i, oldest = 0;

    if (count < MAX_GIBS) {
        g = &gibs[count++];
    } else {                                    /* full: the one closest to vanishing goes */
        for (i = 1; i < MAX_GIBS; i++)
            if (gibs[i].life < gibs[oldest].life)
                oldest = i;
        g = &gibs[oldest];
    }
    g->x = x;
    g->y = y;
    g->vx = vx;
    g->vy = vy;
    g->angle = (angle & 255) << 4;
    g->spin = spin;
    g->len = len;
    g->thick = thick;
    g->colour = colour;
    g->life = life;
    g->bleed = bleed;
    g->resting = 0;
    g->owner = g->num = g->part = g->block = 0;
    return g;
}

/* Turns towards lying flat (angle 0 or 128) once it's on the ground. */
static void settle(Gib *g)
{
    int a = (g->angle >> 4) & 127;              /* 0..127: 0 flat, 64 on end */

    if (a < 3 || a > 124) {
        g->angle = ((g->angle >> 4) + 4) / 128 * 128 << 4;     /* snap to the flat one */
        g->spin = 0;
    } else {
        g->spin = a < 64 ? -40 : 40;            /* tip over the nearer way */
    }
}

/* A falling block: does it land on anyone, or on a shield held up? Returns 1 if it hit
 * (and shattered). */
static int crush(Gib *g, int hh)
{
    Body *b;
    int d, x;

    if (g->vy < FIX(1))
        return 0;                               /* not falling hard enough to hurt */
    /* A shield overhead takes it, and its weight: it falls up to 7 pixels a tick, so look
     * back up the way it came for the 5-pixel-deep plate. */
    for (d = 0; d <= 6; d += 3)
        for (x = -4; x <= 3; x += 7) {
            b = body_shield_at(g->x + FIX(x), g->y + FIX(hh - d), -1);
            if (b != 0) {
                body_shield_hit(b, 10 + UNFIX(g->vy) * 4, g->vx / 4, g->vy / 4);
                world_shatter(g->x, g->y, g->block, g->vx);
                return 1;
            }
        }
    b = body_at(g->x, g->y + FIX(hh), -1);     /* under its middle, or either corner */
    if (b == 0)
        b = body_at(g->x - FIX(4), g->y + FIX(hh), -1);
    if (b == 0)
        b = body_at(g->x + FIX(3), g->y + FIX(hh), -1);
    if (b == 0)
        return 0;
    body_hit(b, 20 + UNFIX(g->vy) * 8, g->x, g->y, g->vx, g->vy / 2, DMG_BLAST);
    world_shatter(g->x, g->y, g->block, g->vx);
    return 1;
}

/* Moves one gib; returns 0 when it's gone. */
static int update_one(Gib *g)
{
    int hw, hh, nhw, nhh, na, ovx, ovy, hit;

    if (g->bleed > 0) {
        g->bleed--;
        if (rnd(3) == 0) {
            int rvx = g->vx / 2 + rnd_pm(64), rvy = g->vy / 2 - rnd(96), rlife = 90 + rnd(60);
            particle_spawn(P_BLOOD, g->x, g->y, rvx, rvy, rlife, 0);
        }
    }
    if (g->resting && world_breaches > 0
            && world_suction(UNFIX(g->x), UNFIX(g->y), &g->vx, &g->vy))
        g->resting = 0;                         /* a breach: pulled loose */
    if (g->resting) {                           /* still: wake if the floor goes */
        if ((g->life & 7) == 0) {
            extents(g, g->angle >> 4, &hw, &hh);
            if (world_box_free(UNFIX(g->x), UNFIX(g->y) + 1, hw, hh))
                g->resting = 0;
        }
        return 1;
    }
    g->vy += GRAV(g->block ? 46 : 30);         /* a block falls like a body; pieces float a bit */
    if (world_breaches > 0 && world_suction(UNFIX(g->x), UNFIX(g->y), &g->vx, &g->vy)) {
        g->vx = CLAMP(g->vx, -FIX(6), FIX(6));
        g->vy = CLAMP(g->vy, -FIX(6), FIX(6));
    }
    if (g->vy > FIX(6))
        g->vy = FIX(6);

    if (g->spin != 0) {                         /* turn, but only into free space */
        na = (g->angle + g->spin) & 4095;      /* kept 0..255 * 16 */
        extents(g, na >> 4, &nhw, &nhh);
        if (world_box_free(UNFIX(g->x), UNFIX(g->y), nhw, nhh))
            g->angle = na;
        else
            g->spin = -g->spin / 2;
    }
    extents(g, g->angle >> 4, &hw, &hh);
    if (g->block && crush(g, hh))
        return 0;
    ovx = g->vx;
    ovy = g->vy;
    hit = world_move_box(&g->x, &g->y, &g->vx, &g->vy, hw, hh);
    if (g->block && (hit & HIT_DOWN)) {         /* a block shatters where it lands */
        world_shatter(g->x, g->y, g->block, ovx);
        return 0;
    }
    if (hit & (HIT_LEFT | HIT_RIGHT)) {
        g->vx = -ovx * 100 / 256;
        g->spin = -g->spin;
    }
    if (hit & HIT_UP)
        g->vy = -ovy * 80 / 256;
    if (hit & HIT_DOWN) {
        g->vy = -ovy * 80 / 256;
        g->vx = g->vx * 180 / 256;
        g->spin = g->spin * 3 / 4;
        if (ABS(g->vy) < 80) {
            g->vy = 0;
            settle(g);
            if (g->spin == 0 && ABS(g->vx) < 24) {
                g->vx = 0;
                g->resting = 1;
            }
        }
    }
    return 1;
}

void gibs_update(void)
{
    int i = 0;

    while (i < count) {
        if (--gibs[i].life <= 0 || WORLD_OFF_EDGE(UNFIX(gibs[i].x), UNFIX(gibs[i].y))
                || !update_one(&gibs[i])) {
            gibs[i] = gibs[--count];
            continue;
        }
        i++;
    }
}

void gibs_push(int x, int y, int radius, int force)
{
    int i, dx, dy, d, ux, uy, f;
    Gib *g;

    for (i = 0; i < count; i++) {
        g = &gibs[i];
        dx = UNFIX(g->x - x);
        dy = UNFIX(g->y - y);
        if (ABS(dx) > radius || ABS(dy) > radius)
            continue;
        d = normalise(dx, dy, &ux, &uy);
        if (d >= radius)
            continue;
        f = force * (radius - d) / radius;
        g->vx += ux * f / 256;
        g->vy += uy * f / 256 - FIX(1);
        g->spin += rnd_pm(120);
        g->resting = 0;
    }
}

/* As a blueprint: a thin part is a line; a thick one (a head, a torso, a block) is its
 * outline, turned to its angle. A block also gets a hatch line across. */
void gibs_draw(int camx, int camy, int frame)
{
    int i, sx, sy, a, ax, ay, px, py, hl, hw;
    int x0, y0, x1, y1, x2, y2, x3, y3;
    const Gib *g;

    for (i = 0; i < count; i++) {
        g = &gibs[i];
        if (g->life < 40 && (frame & 2))
            continue;                           /* flickers out */
        sx = UNFIX(g->x) - camx;
        sy = UNFIX(g->y) - camy;
        if (sx < -40 || sy < -40 || sx > SCREEN_W + 40 || sy > SCREEN_H + 40)
            continue;
        a = g->angle >> 4;
        ax = COS(a);                            /* along it, * 256 */
        ay = SIN(a);
        if (g->thick <= 2) {
            gfx_line(sx - ax * g->len / 512, sy - ay * g->len / 512,
                     sx + ax * g->len / 512, sy + ay * g->len / 512, g->colour);
            continue;
        }
        px = -ay;                               /* across it */
        py = ax;
        hl = g->len / 2 + g->thick / 2;
        hw = g->thick / 2;
        x0 = sx + (ax * hl + px * hw) / 256;  y0 = sy + (ay * hl + py * hw) / 256;
        x1 = sx + (ax * hl - px * hw) / 256;  y1 = sy + (ay * hl - py * hw) / 256;
        x2 = sx + (-ax * hl - px * hw) / 256; y2 = sy + (-ay * hl - py * hw) / 256;
        x3 = sx + (-ax * hl + px * hw) / 256; y3 = sy + (-ay * hl + py * hw) / 256;
        gfx_line(x0, y0, x1, y1, g->colour);
        gfx_line(x1, y1, x2, y2, g->colour);
        gfx_line(x2, y2, x3, y3, g->colour);
        gfx_line(x3, y3, x0, y0, g->colour);
        if (g->block)
            gfx_line(x0, y0, x2, y2, C_LBLUE);
    }
}
