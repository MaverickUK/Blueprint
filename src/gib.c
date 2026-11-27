/* gib.c: tumbling pieces. See gib.h. */
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "gib.h"

typedef struct {
    int x, y, vx, vy;           /* fixed point */
    int angle;                  /* byte angle * 16, so slow spins still turn */
    int spin;
    int len, thick;
    unsigned char colour, colour2;
    int life, bleed;
    int resting;
} Gib;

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

/* Half the size of the box around a gib at a (byte) angle, in pixels. */
static void extents(const Gib *g, int angle, int *hw, int *hh)
{
    *hw = ABS(COS(angle)) * g->len / 512 + (g->thick + 1) / 2;
    *hh = ABS(SIN(angle)) * g->len / 512 + (g->thick + 1) / 2;
}

void gib_spawn(int x, int y, int vx, int vy, int angle, int spin, int len, int thick,
               int colour, int colour2, int life, int bleed)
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
    g->colour = (unsigned char)colour;
    g->colour2 = (unsigned char)colour2;
    g->life = life;
    g->bleed = bleed;
    g->resting = 0;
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

static void update_one(Gib *g)
{
    int hw, hh, nhw, nhh, na, ovx, ovy, hit;

    if (g->bleed > 0) {
        g->bleed--;
        if (rnd(3) == 0)
            particle_spawn(P_BLOOD, g->x, g->y, g->vx / 2 + rnd_pm(64), g->vy / 2 - rnd(96),
                           90 + rnd(60), 0);
    }
    if (g->resting) {                           /* still: wake if the floor goes */
        if ((g->life & 7) == 0) {
            extents(g, g->angle >> 4, &hw, &hh);
            if (world_box_free(UNFIX(g->x), UNFIX(g->y) + 1, hw, hh))
                g->resting = 0;
        }
        return;
    }
    g->vy += 30;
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
    ovx = g->vx;
    ovy = g->vy;
    hit = world_move_box(&g->x, &g->y, &g->vx, &g->vy, hw, hh);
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
}

void gibs_update(void)
{
    int i = 0;

    while (i < count) {
        if (--gibs[i].life <= 0) {
            gibs[i] = gibs[--count];
            continue;
        }
        update_one(&gibs[i]);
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

void gibs_draw(int camx, int camy, int frame)
{
    int i, sx, sy, dx, dy, a;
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
        dx = COS(a) * g->len / 512;
        dy = SIN(a) * g->len / 512;
        gfx_thick_line(sx - dx, sy - dy, sx + dx, sy + dy, g->thick, g->colour);
        if (g->colour2 != 0 && g->thick >= 6)
            gfx_thick_line(sx - dx, sy - dy, sx + dx, sy + dy, g->thick - 4, g->colour2);
    }
}
