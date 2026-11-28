/* prop.c: the background drawings and the furniture. See prop.h. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "gib.h"
#include "prop.h"

/* A prop is drawn from a little list of strokes, in pixels from its anchor: the middle of
 * the floor it stands on (y up is negative), or of the ceiling it hangs from (y down is
 * positive). Each stroke is an op and four numbers. */
enum { S_END, S_LINE, S_BOX, S_CIRCLE, S_LAMP };
/*  S_LINE   x0 y0 x1 y1
 *  S_BOX    x  y  w  h      an outline
 *  S_CIRCLE x  y  r  -
 *  S_LAMP   x  y  r  -      a circle with a cross in it: a light, as on an electrical plan */

static const signed char tree[] = {
    S_LINE, -1, 0, -1, -14,  S_LINE, 1, 0, 1, -14,
    S_CIRCLE, 0, -24, 9, 0,  S_CIRCLE, -7, -17, 6, 0,  S_CIRCLE, 7, -17, 6, 0,  S_END
};
static const signed char lamppost[] = {
    S_LINE, -2, 0, 2, 0,  S_LINE, 0, 0, 0, -32,  S_LINE, 0, -32, 5, -32,
    S_BOX, 3, -31, 5, 3,  S_LAMP, 5, -25, 2, 0,  S_END
};
static const signed char ceiling_light[] = {
    S_LINE, 0, 0, 0, 4,  S_LAMP, 0, 8, 3, 0,  S_END
};
static const signed char picture[] = {
    S_BOX, -6, -20, 12, 9,  S_LINE, -5, -12, -1, -16,  S_LINE, -1, -16, 2, -13,
    S_LINE, 2, -13, 5, -15,  S_END
};
static const signed char bookcase[] = {
    S_BOX, -7, -22, 14, 22,  S_LINE, -6, -15, 6, -15,  S_LINE, -6, -8, 6, -8,
    S_LINE, -5, -16, -5, -21,  S_LINE, -3, -16, -3, -20,  S_LINE, -1, -16, -1, -21,
    S_LINE, 2, -9, 2, -14,  S_LINE, 4, -9, 4, -13,  S_END
};
static const signed char plant[] = {
    S_LINE, -3, -5, 3, -5,  S_LINE, -3, -5, -2, 0,  S_LINE, 3, -5, 2, 0,  S_LINE, -2, 0, 2, 0,
    S_LINE, 0, -5, -4, -12,  S_LINE, 0, -5, 0, -14,  S_LINE, 0, -5, 4, -11,  S_END
};
static const signed char table[] = {
    S_LINE, -9, -9, 9, -9,  S_LINE, -9, -8, 9, -8,  S_LINE, -7, -7, -7, 0,  S_LINE, 7, -7, 7, 0,
    S_END
};
static const signed char chair[] = {
    S_LINE, -3, -6, 3, -6,  S_LINE, 3, -7, 3, -14,  S_LINE, -3, -5, -3, 0,  S_LINE, 3, -5, 3, 0,
    S_END
};
static const signed char desk[] = {
    S_LINE, -11, -10, 11, -10,  S_BOX, 3, -9, 7, 9,  S_LINE, 4, -5, 8, -5,
    S_LINE, -10, -9, -10, 0,  S_BOX, -7, -18, 9, 6,  S_LINE, -3, -12, -3, -11,  S_END
};
static const signed char cabinet[] = {
    S_BOX, -5, -19, 10, 19,  S_LINE, -4, -13, 4, -13,  S_LINE, -4, -7, 4, -7,
    S_LINE, -1, -16, 1, -16,  S_LINE, -1, -10, 1, -10,  S_LINE, -1, -4, 1, -4,  S_END
};

typedef struct {
    const char *name;
    char symbol;            /* in the level's background layer */
    int front;              /* 1: furniture, in front, that can be shot; 0: background */
    int hang;               /* 1: hangs from the ceiling above its tile */
    int hp;
    int burns;
    unsigned char ink;
    const signed char *shape;
} PropKind;

/*  name             sym front hang  hp burns ink        shape */
static const PropKind kinds[] = {
    {"tree",          'T', 0, 0,    0, 0, C_LBLUE,  tree},
    {"lamppost",      'L', 0, 0,    0, 0, C_LBLUE,  lamppost},
    {"light",         'l', 0, 1,    0, 0, C_LBLUE,  ceiling_light},
    {"picture",       'p', 0, 0,    0, 0, C_LBLUE,  picture},
    {"bookcase",      'k', 0, 0,    0, 0, C_LBLUE,  bookcase},
    {"plant",         'f', 0, 0,    0, 0, C_LBLUE,  plant},
    {"table",         't', 1, 0,   20, 1, C_WHITE,  table},
    {"chair",         'h', 1, 0,   10, 1, C_WHITE,  chair},
    {"desk",          'd', 1, 0,   30, 1, C_WHITE,  desk},
    {"cabinet",       'c', 1, 0,   40, 0, C_WHITE,  cabinet},
};
#define KIND_COUNT ((int)(sizeof kinds / sizeof kinds[0]))

typedef struct {
    int kind;
    int alive;
    int x, y;               /* the anchor, world pixels */
    int x0, y0, x1, y1;     /* what it covers, world pixels */
    int hp, burn;
} Prop;

#define MAX_PROPS 160
static Prop props[MAX_PROPS];
static int prop_count;

/* Which furniture covers each tile (its number + 1), so a bullet only looks at what's in
 * its own tile. If two pieces share a tile, the later one is found. */
static unsigned char cell[MAX_MAP_H][MAX_MAP_W];

/* The box a shape covers, from its anchor. */
static void bounds(const signed char *s, int *x0, int *y0, int *x1, int *y1)
{
    int a, b, c, d;

    *x0 = *y0 = 127;
    *x1 = *y1 = -127;
    for (; s[0] != S_END; s += 5) {
        a = s[1]; b = s[2]; c = s[3]; d = s[4];
        if (s[0] == S_LINE) {
            *x0 = MIN(*x0, MIN(a, c)); *x1 = MAX(*x1, MAX(a, c));
            *y0 = MIN(*y0, MIN(b, d)); *y1 = MAX(*y1, MAX(b, d));
        } else if (s[0] == S_BOX) {
            *x0 = MIN(*x0, a); *x1 = MAX(*x1, a + c - 1);
            *y0 = MIN(*y0, b); *y1 = MAX(*y1, b + d - 1);
        } else {
            *x0 = MIN(*x0, a - c); *x1 = MAX(*x1, a + c);
            *y0 = MIN(*y0, b - c); *y1 = MAX(*y1, b + c);
        }
    }
}

static void mark_cells(int n, int value)
{
    const Prop *p = &props[n];
    int tx, ty;

    for (ty = MAX(p->y0 >> 3, 0); ty <= (p->y1 >> 3) && ty < world_h; ty++)
        for (tx = MAX(p->x0 >> 3, 0); tx <= (p->x1 >> 3) && tx < world_w; tx++)
            if (value || cell[ty][tx] == n + 1)
                cell[ty][tx] = (unsigned char)value;
}

void props_reset(void)
{
    int tx, ty, k, x0, y0, x1, y1;
    Prop *p;

    prop_count = 0;
    memset(cell, 0, sizeof cell);
    for (ty = 0; ty < world_h; ty++)
        for (tx = 0; tx < world_w; tx++) {
            if (backdrop[ty][tx] == 0)
                continue;
            for (k = 0; k < KIND_COUNT && kinds[k].symbol != (char)backdrop[ty][tx]; k++)
                ;
            if (k == KIND_COUNT || prop_count >= MAX_PROPS)
                continue;
            p = &props[prop_count];
            p->kind = k;
            p->alive = 1;
            p->x = tx * TILE + TILE / 2;
            p->y = kinds[k].hang ? ty * TILE : (ty + 1) * TILE;
            bounds(kinds[k].shape, &x0, &y0, &x1, &y1);
            p->x0 = p->x + x0;
            p->y0 = p->y + y0;
            p->x1 = p->x + x1;
            p->y1 = p->y + y1;
            p->hp = kinds[k].hp;
            p->burn = 0;
            if (kinds[k].front && prop_count < 255)
                mark_cells(prop_count, prop_count + 1);
            prop_count++;
        }
}

/* ---- Breaking ---- */

/* It falls to pieces: each stroke of its drawing (a box's four sides) flies off as a gib,
 * the way the hit was going (ivx, ivy), with chips and dust. */
static void break_prop(int n, int ivx, int ivy)
{
    Prop *p = &props[n];
    const PropKind *k = &kinds[p->kind];
    const signed char *s;
    int gibs = 0, i, side, ax, ay, bx, by, a, b, c, d;

    for (s = k->shape; s[0] != S_END && gibs < 8; s += 5) {
        a = s[1]; b = s[2]; c = s[3]; d = s[4];
        for (side = 0; side < (s[0] == S_BOX ? 4 : 1) && gibs < 8; side++) {
            if (s[0] == S_LINE) {
                ax = a; ay = b; bx = c; by = d;
            } else if (s[0] == S_BOX) {         /* top, right, bottom, left */
                ax = side == 1 ? a + c - 1 : a;
                bx = side == 3 ? a : a + c - 1;
                ay = side == 2 ? b + d - 1 : b;
                by = side == 0 ? b : b + d - 1;
            } else {
                continue;                       /* circles go as chips */
            }
            gib_spawn(FIX(p->x + (ax + bx) / 2), FIX(p->y + (ay + by) / 2),
                      ivx / 3 + rnd_pm(300), ivy / 3 - rnd(400), angle_of(bx - ax, by - ay),
                      rnd_pm(200), MAX(ABS(bx - ax), ABS(by - ay)) + 1, 1, k->ink,
                      3 * TICK_HZ + rnd(TICK_HZ), 0);
            gibs++;
        }
    }
    for (i = 0; i < 6; i++)
        particle_spawn(P_DEBRIS, FIX(p->x0 + rnd(p->x1 - p->x0 + 1)), FIX(p->y0 + rnd(p->y1 - p->y0 + 1)),
                       ivx / 6 + rnd_pm(256), -rnd(320), 90 + rnd(60), k->ink);
    particle_spawn(P_SMOKE, FIX(p->x), FIX((p->y0 + p->y1) / 2), rnd_pm(64), -rnd(64), 40, 0);
    p->alive = 0;
    mark_cells(n, 0);
}

int prop_at(int px, int py)
{
    int n;
    const Prop *p;

    if (px < 0 || py < 0 || (px >> 3) >= world_w || (py >> 3) >= world_h)
        return 0;
    n = cell[py >> 3][px >> 3];
    if (n == 0)
        return 0;
    p = &props[n - 1];
    return p->alive && px >= p->x0 && px <= p->x1 && py >= p->y0 && py <= p->y1 ? n : 0;
}

void prop_damage(int n, int dmg, int ivx, int ivy)
{
    Prop *p = &props[n];

    if (!p->alive)
        return;
    p->hp -= dmg;
    particle_spawn(P_DEBRIS, FIX(p->x), FIX((p->y0 + p->y1) / 2), -ivx / 6 + rnd_pm(200),
                   -rnd(300), 60 + rnd(40), kinds[p->kind].ink);
    if (p->hp <= 0)
        break_prop(n, ivx, ivy);
}

void prop_ignite(int n)
{
    if (props[n].alive && kinds[props[n].kind].burns)
        props[n].burn = MAX(props[n].burn, 4 * TICK_HZ);
}

void prop_label(int n, char *buf)
{
    sprintf(buf, "%s %d/%d", kinds[props[n].kind].name, props[n].hp, kinds[props[n].kind].hp);
}

int prop_weak(int n)
{
    return props[n].hp * 3 <= kinds[props[n].kind].hp;
}

void props_blast(int x, int y, int radius, int damage)
{
    int i, dx, dy, d, reach = radius + 8, ux, uy;
    Prop *p;

    for (i = 0; i < prop_count; i++) {
        p = &props[i];
        if (!p->alive || !kinds[p->kind].front)
            continue;
        dx = p->x - UNFIX(x);
        dy = (p->y0 + p->y1) / 2 - UNFIX(y);
        if (ABS(dx) >= reach || ABS(dy) >= reach)
            continue;
        d = normalise(dx, dy, &ux, &uy);
        if (d >= reach)
            continue;
        p->hp -= damage * (reach - d) / reach;
        if (kinds[p->kind].burns && rnd(2) == 0)
            p->burn = MAX(p->burn, 2 * TICK_HZ);
        if (p->hp <= 0)
            break_prop(i, ux * FIX(4) / 256, uy * FIX(4) / 256 - FIX(1));
    }
}

/* ---- Each tick ---- */

void props_update(void)
{
    int i;
    Prop *p;

    for (i = 0; i < prop_count; i++) {
        p = &props[i];
        if (!p->alive || !kinds[p->kind].front)
            continue;
        if (!world_solid_px(p->x, p->y)) {      /* the floor under it has gone */
            break_prop(i, 0, 0);
            continue;
        }
        if (kinds[p->kind].burns && world_fire_px(p->x, p->y - 2))
            p->burn = MAX(p->burn, 2 * TICK_HZ);
        if (p->burn > 0) {
            p->burn--;
            if (rnd(2) == 0)
                particle_spawn(P_FIRE, FIX(p->x0 + rnd(p->x1 - p->x0 + 1)),
                               FIX(p->y0 + rnd(p->y1 - p->y0 + 1)), rnd_pm(48), -rnd(128),
                               10 + rnd(10), 0);
            if (p->burn % 10 == 0 && --p->hp <= 0)
                break_prop(i, 0, 0);
        }
    }
}

/* ---- Drawing ---- */

static void draw_shape(const signed char *s, int ax, int ay, int c)
{
    int r;

    for (; s[0] != S_END; s += 5) {
        switch (s[0]) {
        case S_LINE:
            gfx_line(ax + s[1], ay + s[2], ax + s[3], ay + s[4], c);
            break;
        case S_BOX:
            gfx_box(ax + s[1], ay + s[2], s[3], s[4], c);
            break;
        case S_CIRCLE:
            gfx_circle(ax + s[1], ay + s[2], s[3], c);
            break;
        case S_LAMP:
            r = s[3];
            gfx_circle(ax + s[1], ay + s[2], r, c);
            gfx_line(ax + s[1] - r + 1, ay + s[2] - r + 1, ax + s[1] + r - 1, ay + s[2] + r - 1, c);
            gfx_line(ax + s[1] - r + 1, ay + s[2] + r - 1, ax + s[1] + r - 1, ay + s[2] - r + 1, c);
            break;
        }
    }
}

void props_draw(int camx, int camy, int front, int frame)
{
    int i, sx, sy, c;
    const Prop *p;

    for (i = 0; i < prop_count; i++) {
        p = &props[i];
        if (!p->alive || kinds[p->kind].front != front)
            continue;
        if (p->x1 < camx || p->x0 >= camx + SCREEN_W || p->y1 < camy || p->y0 >= camy + SCREEN_H)
            continue;
        sx = p->x - camx;
        sy = p->y - camy;
        c = kinds[p->kind].ink;
        if (front && p->hp * 3 <= kinds[p->kind].hp)
            c = C_LCYAN;                        /* badly damaged: fainter */
        draw_shape(kinds[p->kind].shape, sx, sy, c);
        if (p->burn > 0)
            gfx_pixel(p->x0 - camx + vrnd(p->x1 - p->x0 + 1), p->y0 - camy + vrnd(p->y1 - p->y0 + 1),
                      (frame & 1) ? C_YELLOW : C_LRED);
    }
}
