/* particle.c: the particle pool. Kept packed (a removed particle's slot gets the last one)
 * so updating and drawing are a plain loop over the live ones. */
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "settings.h"
#include "particle.h"
#include "screen.h"

typedef struct {
    int x, y, vx, vy;           /* fixed point */
    short life;
    unsigned char type, colour;
    unsigned char resting;      /* stuck or settled: no physics until it dies */
    unsigned char odd;          /* every other one spawned: not drawn with half particles */
} Particle;

/* How each type moves. gravity in fixed px/tick/tick (negative rises); drag multiplies the
 * velocity by drag/256 each tick; bounce is the speed kept off a wall, out of 256, or
 * -1 to stop dead; smoke the percent chance a wall hit turns it to smoke. */
typedef struct { int gravity, drag, bounce, smoke; unsigned char colour; } PType;
static const PType ptypes[P_TYPES] = {
    /* P_SPARK  */ { 20, 252, 150, 35, C_YELLOW},
    /* P_BLOOD  */ { 30, 254,  60,  0, C_LRED},
    /* P_DEBRIS */ { 34, 254,  90,  0, C_WHITE},
    /* P_SMOKE  */ { -3, 240,  -1,  0, C_LCYAN},
    /* P_FIRE   */ { -7, 236,  -1,  0, C_YELLOW},
    /* P_SHELL  */ { 30, 254, 120,  0, C_YELLOW},
    /* P_CHUNK  */ { 34, 254, 100,  0, C_WHITE},
};

static Particle parts[MAX_PARTICLES];
static int count;

void particles_clear(void)
{
    count = 0;
}

int particle_count(void)
{
    return count;
}

static unsigned spawned;         /* drawing only: see odd */

void particle_spawn(int type, int x, int y, int vx, int vy, int life, int colour)
{
    Particle *p;

    if (count < MAX_PARTICLES)
        p = &parts[count++];
    else
        p = &parts[rnd(MAX_PARTICLES)];     /* full: something old makes way */
    p->x = x;
    p->y = y;
    p->vx = CLAMP(vx, -FIX(7), FIX(7));     /* slower than a tile a tick: none go through walls */
    p->vy = CLAMP(vy, -FIX(7), FIX(7));
    p->life = (short)life;
    p->type = (unsigned char)type;
    p->colour = (unsigned char)(colour ? colour : ptypes[type].colour);
    p->resting = 0;
    p->odd = (unsigned char)(spawned++ & 1);
}

static void become_smoke(Particle *p)
{
    p->type = P_SMOKE;
    p->vx /= 4;
    p->vy = -rnd(64);
    p->life = (short)(20 + rnd(30));
    p->resting = 0;
}

/* Tile (tx, ty) is in the way along one axis: v is that axis's velocity, w the other's. */
static void hit_wall(Particle *p, int *v, int *w, int tx, int ty)
{
    const PType *t = &ptypes[p->type];

    if (p->type == P_FIRE && rnd(4) == 0)
        world_ignite(tx, ty);
    if (t->bounce < 0) {
        *v = 0;
        return;
    }
    if (t->smoke > 0 && rnd(100) < t->smoke) {
        become_smoke(p);
        return;
    }
    if (p->type == P_BLOOD && rnd(2) == 0) {    /* blood mostly sticks where it lands */
        p->resting = 1;
        return;
    }
    *v = -*v * t->bounce / 256;
    *w = *w * 200 / 256;                        /* friction along the wall */
    if (ABS(*v) < 40 && ABS(*w) < 24)
        p->resting = 1;                         /* settled */
}

static void update_one(Particle *p)
{
    const PType *t = &ptypes[p->type];
    int nx, ny, px, py;

    p->vy += GRAV(t->gravity);
    if (world_breaches > 0 && world_suction(UNFIX(p->x), UNFIX(p->y), &p->vx, &p->vy)) {
        p->vx = CLAMP(p->vx, -FIX(7), FIX(7));  /* still slower than a tile a tick */
        p->vy = CLAMP(p->vy, -FIX(7), FIX(7));
    }
    p->vx = p->vx * t->drag / 256;
    p->vy = p->vy * t->drag / 256;

    nx = p->x + p->vx;
    px = UNFIX(nx);
    py = UNFIX(p->y);
    if (WORLD_SOLID_PX(px, py))
        hit_wall(p, &p->vx, &p->vy, px >> 3, py >> 3);
    else
        p->x = nx;
    ny = p->y + p->vy;
    px = UNFIX(p->x);
    py = UNFIX(ny);
    if (WORLD_SOLID_PX(px, py))
        hit_wall(p, &p->vy, &p->vx, UNFIX(p->x) >> 3, UNFIX(ny) >> 3);
    else
        p->y = ny;

    if (p->type == P_FIRE) {                    /* fire lights the gas it passes through */
        px = UNFIX(p->x) >> 3;
        py = UNFIX(p->y) >> 3;
        if (px > 0 && py > 0 && px < world_w && py < world_h
                && world[py][px].gas >= GAS_IGNITE)
            world_ignite(px, py);
    }
}

void particles_update(void)
{
    int i = 0;
    Particle *p;

    while (i < count) {
        p = &parts[i];
        if (--p->life <= 0) {
            if (p->type == P_FIRE && rnd(2) == 0) {
                become_smoke(p);
            } else {
                *p = parts[--count];            /* this slot gets the last; look at it again */
                continue;
            }
        }
        if (!p->resting)
            update_one(p);
        else if ((p->life & 7) == 0 && !WORLD_SOLID_PX(UNFIX(p->x), UNFIX(p->y) + 1)
                 && p->type != P_BLOOD)
            p->resting = 0;                     /* the floor went: fall again */
        i++;
    }
}

/* A pixel at (x, y), known to be on the screen: written, and its cell marked, as gfx_pixel
 * would, without its call and its clipping. There are hundreds of particles a frame. */
#define PUT(x, y, c) (gfx_fb[(y) * SCREEN_W + (x)] = (unsigned char)(c), SCREEN_MARK(x, y))

void particles_draw(int camx, int camy, int frame)
{
    int i, sx, sy, c, inside, half = settings.half_particles;
    const Particle *p;

    for (i = 0; i < count; i++) {
        p = &parts[i];
        if (p->odd && half)
            continue;
        sx = UNFIX(p->x) - camx;
        sy = UNFIX(p->y) - camy;
        if ((unsigned)sx >= SCREEN_W || (unsigned)sy >= SCREEN_H)
            continue;
        inside = sx >= 1 && sy >= 1 && sx < SCREEN_W - 1 && sy < SCREEN_H - 1;  /* and round it */
        switch (p->type) {
        case P_SMOKE:                           /* a little cross, like a plotted point */
            c = p->life > 25 ? C_LCYAN : C_LBLUE;
            if (inside) {
                PUT(sx - 1, sy, c);
                PUT(sx + 1, sy, c);
                PUT(sx, sy - 1, c);
                PUT(sx, sy + 1, c);
                break;
            }
            gfx_pixel(sx - 1, sy, c);
            gfx_pixel(sx + 1, sy, c);
            gfx_pixel(sx, sy - 1, c);
            gfx_pixel(sx, sy + 1, c);
            break;
        case P_FIRE:
            c = p->life > 14 ? C_YELLOW : C_LRED;
            PUT(sx, sy, c);
            if (p->life > 10 && sy >= 1)        /* gfx_pixel would draw nothing above the top */
                PUT(sx, sy - 1, c);
            break;
        case P_DEBRIS:
            if (p->life < 30 && (frame & 2))
                break;                          /* flickers out */
            gfx_rect(sx, sy, 2, 2, p->colour);
            break;
        case P_CHUNK:                           /* drawn sitting on its point */
            if (p->life < 30 && (frame & 2))
                break;
            gfx_box(sx - 1, sy - 3, 4, 4, p->colour);
            break;
        case P_SHELL:
            gfx_rect(sx, sy, 2, 1, p->colour);
            break;
        case P_SPARK:
            PUT(sx, sy, p->life > 8 ? p->colour : C_LRED);
            break;
        default:
            PUT(sx, sy, p->colour);
            break;
        }
    }
}
