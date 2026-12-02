/* particle.c: the particle pool. Kept packed (a removed particle's slot gets the last one)
 * so updating and drawing are a plain loop over the live ones. */
#include <stddef.h>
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

/* For particles.asm, which steps most particles on DOS: what it needs of ptypes[], as tables
 * (filled from it, so ptypes[] is still the one place to change how particles behave). */
int particle_gravity[P_TYPES], particle_drag[P_TYPES];
/* And each kind's drag as a table: [v] is v * drag / 256 (as C divides: towards 0), for v
 * from -DRAG_LIMIT to DRAG_LIMIT - 1; particle_drag_at points at v = 0. A multiply is up
 * to 38 clocks on a 386, and it's two a particle a tick; faster ones are multiplied. */
#define DRAG_LIMIT 2048
static short drag_table[P_TYPES][2 * DRAG_LIMIT];
const short *particle_drag_at[P_TYPES];
unsigned char particle_lights[P_TYPES];     /* lights gas it passes through (and walls) */
unsigned char particle_stops[P_TYPES];      /* stops dead at a wall (bounce < 0) */
int particle_ignite = GAS_IGNITE;

/* What particles.asm has as equs: if one of these stops the build, change it there too. */
STATIC_CHECK(particle_x, offsetof(Particle, x) == 0);
STATIC_CHECK(particle_y, offsetof(Particle, y) == 4);
STATIC_CHECK(particle_vx, offsetof(Particle, vx) == 8);
STATIC_CHECK(particle_vy, offsetof(Particle, vy) == 12);
STATIC_CHECK(particle_life, offsetof(Particle, life) == 16 && sizeof(short) == 2);
STATIC_CHECK(particle_type, offsetof(Particle, type) == 18);
STATIC_CHECK(particle_resting, offsetof(Particle, resting) == 20);
STATIC_CHECK(particle_size, sizeof(Particle) == 24);
STATIC_CHECK(cell_layout, sizeof(Cell) == 7 && offsetof(Cell, mat) == 0
                          && offsetof(Cell, gas) == 3);
STATIC_CHECK(map_width, MAX_MAP_W == 160);
STATIC_CHECK(solid_grid, SOLID_ROW == 256 && MAX_MAP_H == 64);
STATIC_CHECK(drag_limit, DRAG_LIMIT == 2048);
STATIC_CHECK(fixed_point, FIX_SHIFT == 8);

void particles_clear(void)
{
    int t;

    for (t = 0; t < P_TYPES; t++) {
        if (particle_drag_at[t] == 0) {         /* the tables: made once */
            int v;

            for (v = -DRAG_LIMIT; v < DRAG_LIMIT; v++)
                drag_table[t][v + DRAG_LIMIT] = (short)(v * ptypes[t].drag / 256);
            particle_drag_at[t] = drag_table[t] + DRAG_LIMIT;
        }
        particle_gravity[t] = ptypes[t].gravity;
        particle_drag[t] = ptypes[t].drag;
        particle_lights[t] = (unsigned char)(t == P_FIRE);
        particle_stops[t] = (unsigned char)(ptypes[t].bounce < 0);
    }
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

/* A fire particle has hit tile (tx, ty): it may light it. For hit_wall, and particles.asm. */
void particle_hit_fire(int tx, int ty)
{
    if (rnd(4) == 0)
        world_ignite(tx, ty);
}

/* Tile (tx, ty) is in the way along one axis: v is that axis's velocity, w the other's. */
static void hit_wall(Particle *p, int *v, int *w, int tx, int ty)
{
    const PType *t = &ptypes[p->type];

    if (p->type == P_FIRE)
        particle_hit_fire(tx, ty);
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

    p->vy += t->gravity;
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

#if defined(__WATCOMC__) && defined(__386__)
/* particles.asm: steps the particles from first that need nothing but arithmetic, and
 * returns the first that needs this file's update (or end). */
Particle *move_particles(Particle *first, Particle *end);
#pragma aux move_particles "*" parm [esi] [edi] value [eax] modify [ebx ecx edx esi]
#define MOVE_IN_ASSEMBLY
#endif

void particles_update(void)
{
    int i = 0;
    Particle *p;

    while (i < count) {
#ifdef MOVE_IN_ASSEMBLY
        i = (int)(move_particles(parts + i, parts + count) - parts);
        if (i >= count)
            break;
#endif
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

/* Drawing. How each kind looks, in its few pixels round its point: a point, a smoke cross
 * (the four pixels round it, like a plotted point), or a column (the point and, while its
 * life is above tall, the pixel above it); drawn in young_colour while its life is above
 * young, then old_colour (OWN_COLOUR: the particle's own). LOOK_OWN kinds are drawn by
 * draw_own below. particles.asm draws from this table too. */
enum { LOOK_OWN, LOOK_POINT, LOOK_CROSS, LOOK_COLUMN };
#define OWN_COLOUR 255
typedef struct {
    unsigned char shape, young, young_colour, old_colour, tall, spare[3];
} PLook;
static const PLook looks[P_TYPES] = {
    /* P_SPARK  */ {LOOK_POINT, 8, OWN_COLOUR, C_LRED, 0, {0}},
    /* P_BLOOD  */ {LOOK_POINT, 0, OWN_COLOUR, OWN_COLOUR, 0, {0}},
    /* P_DEBRIS */ {LOOK_OWN, 0, 0, 0, 0, {0}},
    /* P_SMOKE  */ {LOOK_CROSS, 25, C_LCYAN, C_LBLUE, 0, {0}},
    /* P_FIRE   */ {LOOK_COLUMN, 14, C_YELLOW, C_LRED, 10, {0}},
    /* P_SHELL  */ {LOOK_OWN, 0, 0, 0, 0, {0}},
    /* P_CHUNK  */ {LOOK_OWN, 0, 0, 0, 0, {0}},
};
STATIC_CHECK(look_layout, sizeof(PLook) == 8 && offsetof(PLook, shape) == 0
                          && offsetof(PLook, young) == 1 && offsetof(PLook, young_colour) == 2
                          && offsetof(PLook, old_colour) == 3 && offsetof(PLook, tall) == 4);
STATIC_CHECK(particle_more, offsetof(Particle, colour) == 19 && offsetof(Particle, odd) == 21);

/* The pixel to the left of (p, m), a word and a mask; and to the right. */
#define LEFT_OF(p, m)  ((m) == GFX_PIXEL_MASK(0) ? (p) - 1 : (p))
#define LEFT_MASK(m)   ((m) == GFX_PIXEL_MASK(0) ? GFX_PIXEL_MASK(7) : (m) << 1)
#define RIGHT_OF(p, m) ((m) == GFX_PIXEL_MASK(7) ? (p) + 1 : (p))
#define RIGHT_MASK(m)  ((m) == GFX_PIXEL_MASK(7) ? GFX_PIXEL_MASK(0) : (m) >> 1)

/* Particle p at screen pixel (sx, sy), on the screen. Inside it (a pixel to spare all
 * round), its pixels' word and mask are worked out once; near the screen's edge, gfx_pixel
 * and friends, which clip. */
static void draw_one(const Particle *p, int sx, int sy, int frame)
{
    const PLook *k = &looks[p->type];
    int c, inside = sx >= 1 && sy >= 1 && sx < SCREEN_W - 1 && sy < SCREEN_H - 1;
    Planes *w = GFX_WORD(sx, sy), m = GFX_MASK(sx), ink;

    c = p->life > k->young ? k->young_colour : k->old_colour;
    if (c == OWN_COLOUR)
        c = p->colour;
    ink = gfx_ink[c];
    switch (k->shape) {
    case LOOK_POINT:
        GFX_PUT(w, m, ink);
        SCREEN_MARK(sx, sy);
        break;
    case LOOK_CROSS:
        if (inside) {
            GFX_PUT(LEFT_OF(w, m), LEFT_MASK(m), ink);
            GFX_PUT(RIGHT_OF(w, m), RIGHT_MASK(m), ink);
            GFX_PUT(w - FRAME_WORDS, m, ink);
            GFX_PUT(w + FRAME_WORDS, m, ink);
            SCREEN_MARK(sx - 1, sy);
            SCREEN_MARK(sx + 1, sy);
            SCREEN_MARK(sx, sy - 1);
            SCREEN_MARK(sx, sy + 1);
            break;
        }
        gfx_pixel(sx - 1, sy, c);
        gfx_pixel(sx + 1, sy, c);
        gfx_pixel(sx, sy - 1, c);
        gfx_pixel(sx, sy + 1, c);
        break;
    case LOOK_COLUMN:
        GFX_PUT(w, m, ink);
        SCREEN_MARK(sx, sy);
        if (p->life > k->tall && sy >= 1) {     /* gfx_pixel would draw nothing above the top */
            GFX_PUT(w - FRAME_WORDS, m, ink);
            SCREEN_MARK(sx, sy - 1);
        }
        break;
    default:                                    /* LOOK_OWN */
        switch (p->type) {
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
        }
        break;
    }
}

#if defined(__WATCOMC__) && defined(__386__)
/* particles.asm: draws the particles from first that it can (their look in the table, and
 * inside the screen), and returns the first it can't (or end), which this file draws. */
typedef struct {
    Planes *frame;                  /* gfx_frame */
    LineMarks *marks;               /* screen_marks */
    const Planes *ink;              /* gfx_ink */
    const PLook *looks;
    int camx, camy, pan, half;      /* half: every other one only (the odd ones not) */
} ParticleView;
const Particle *draw_particles(const Particle *first, const Particle *end, const ParticleView *v);
#pragma aux draw_particles "*" parm [esi] [edi] [ebx] value [eax] modify [ecx edx esi]
#define DRAW_IN_ASSEMBLY
STATIC_CHECK(view_layout, offsetof(ParticleView, looks) == 12 && offsetof(ParticleView, half) == 28);
#endif

void particles_draw(int camx, int camy, int frame)
{
    int i, sx, sy, half = settings.half_particles;
    const Particle *p;
#ifdef DRAW_IN_ASSEMBLY
    ParticleView v;

    v.frame = gfx_frame;
    v.marks = screen_marks;
    v.ink = gfx_ink;
    v.looks = looks;
    v.camx = camx;
    v.camy = camy;
    v.pan = gfx_pan;
    v.half = half;
#endif
    for (i = 0; i < count; i++) {
#ifdef DRAW_IN_ASSEMBLY
        i = (int)(draw_particles(parts + i, parts + count, &v) - parts);
        if (i >= count)
            break;
#endif
        p = &parts[i];
        if (p->odd && half)
            continue;
        sx = UNFIX(p->x) - camx;
        sy = UNFIX(p->y) - camy;
        if ((unsigned)sx >= SCREEN_W || (unsigned)sy >= SCREEN_H)
            continue;
        draw_one(p, sx, sy, frame);
    }
}
