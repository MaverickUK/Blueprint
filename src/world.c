/* world.c: the tile grid: loading, collision, damage, doors, fire and gas. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "fx.h"

/*  name        sym  colour    detail    hp  armour flags                   pattern */
const Material materials[M_COUNT] = {
    {"empty",    '.', C_BLACK,  C_BLACK,   0,  0, 0,                       {0}},
    {"bedrock",  '#', C_BLUE,   C_BLACK,   0,  0, MF_SOLID,
        {0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xFF}},
    {"steel",    'S', C_LGREY,  C_DGREY,  30, 16, MF_SOLID,
        {0xFF, 0x81, 0xA5, 0x81, 0x81, 0xA5, 0x81, 0xFF}},
    {"stone",    's', C_DGREY,  C_LGREY, 120,  4, MF_SOLID,
        {0x00, 0x24, 0x00, 0x81, 0x10, 0x00, 0x42, 0x00}},
    {"brick",    'B', C_RED,    C_DGREY,  40,  2, MF_SOLID,
        {0xFF, 0x08, 0x08, 0x08, 0xFF, 0x80, 0x80, 0x80}},
    {"wood",     'W', C_BROWN,  C_BLACK,  24,  1, MF_SOLID | MF_BURNS,
        {0x00, 0x30, 0x00, 0xFF, 0x00, 0x06, 0x00, 0xFF}},
    {"glass",    'G', C_CYAN,   C_WHITE,   4,  1, MF_SOLID,
        {0x80, 0x40, 0x20, 0x00, 0x00, 0x04, 0x02, 0x00}},
    {"door",     'D', C_BROWN,  C_YELLOW, 90,  2, MF_SOLID | MF_DOOR,
        {0x00, 0x7E, 0x42, 0x42, 0x42, 0x42, 0x7E, 0x00}},
    {"canister", 'C', C_LGREEN, C_BLACK,   6,  1, MF_SOLID | MF_GAS,
        {0xC3, 0x81, 0x00, 0x24, 0x24, 0x00, 0x81, 0xC3}},
};

/* Cracks drawn in black over a damaged tile: a little past a third gone, then two thirds. */
static const unsigned char cracks[2][8] = {
    {0x00, 0x04, 0x08, 0x10, 0x18, 0x04, 0x00, 0x00},
    {0x20, 0x24, 0x48, 0x52, 0x29, 0x44, 0x82, 0x01},
};

Cell world[MAX_MAP_H][MAX_MAP_W];
int world_w, world_h;
Spawn spawns[MAX_SPAWNS];
int spawn_count;

static Cell original[MAX_MAP_H][MAX_MAP_W];         /* the level as loaded */
static unsigned char tile_gfx[M_COUNT][3][64];      /* each material at each damage stage */

/* The part of the map where something is burning or there is gas, in tiles; empty when
 * x1 < x0. world_update only looks in here, so a quiet level costs nothing. */
static int act_x0, act_y0, act_x1, act_y1;

static void activate(int tx, int ty)
{
    if (act_x1 < act_x0) {
        act_x0 = act_x1 = tx;
        act_y0 = act_y1 = ty;
        return;
    }
    if (tx < act_x0) act_x0 = tx;
    if (tx > act_x1) act_x1 = tx;
    if (ty < act_y0) act_y0 = ty;
    if (ty > act_y1) act_y1 = ty;
}

static void make_tile_gfx(void)
{
    int m, stage, row, bit;
    const Material *mat;
    unsigned char *p;

    for (m = 0; m < M_COUNT; m++) {
        mat = &materials[m];
        for (stage = 0; stage < 3; stage++) {
            p = tile_gfx[m][stage];
            for (row = 0; row < 8; row++) {
                for (bit = 0; bit < 8; bit++) {
                    unsigned char mask = (unsigned char)(0x80 >> bit);
                    if (stage > 0 && (cracks[stage - 1][row] & mask))
                        *p++ = C_BLACK;
                    else
                        *p++ = (mat->pattern[row] & mask) ? mat->detail : mat->colour;
                }
            }
        }
    }
}

static int material_of(char ch)
{
    int m;

    for (m = 1; m < M_COUNT; m++)
        if (materials[m].symbol == ch)
            return m;
    return M_EMPTY;
}

int world_load(const char *path)
{
    FILE *f;
    char line[512];
    int x, y = 0, len, m;

    f = fopen(path, "r");
    if (f == 0) {
        printf("Can't open the level %s\n", path);
        return 0;
    }
    memset(original, 0, sizeof original);
    world_w = 0;
    spawn_count = 0;
    while (fgets(line, sizeof line, f) != 0 && y < MAX_MAP_H) {
        if (line[0] == ';')                 /* a comment */
            continue;
        len = (int)strcspn(line, "\r\n");
        if (len > MAX_MAP_W)
            len = MAX_MAP_W;
        if (len > world_w)
            world_w = len;
        for (x = 0; x < len; x++) {
            char ch = line[x];
            if ((ch == 'P' || ch == 'g' || ch == 'b') && spawn_count < MAX_SPAWNS) {
                spawns[spawn_count].kind = ch;
                spawns[spawn_count].tx = x;
                spawns[spawn_count].ty = y;
                spawn_count++;
                continue;
            }
            m = material_of(ch);
            original[y][x].mat = (unsigned char)m;
            original[y][x].hp = materials[m].hp;
        }
        y++;
    }
    fclose(f);
    world_h = y;
    if (world_w < SCREEN_W / TILE || world_h < SCREEN_H / TILE) {
        printf("The level %s is smaller than the screen (%d by %d tiles)\n", path,
               SCREEN_W / TILE, SCREEN_H / TILE);
        return 0;
    }
    /* Whatever the file says, the edges are bedrock: nothing falls out of the world. */
    for (x = 0; x < world_w; x++) {
        original[0][x].mat = original[world_h - 1][x].mat = M_BEDROCK;
    }
    for (y = 0; y < world_h; y++) {
        original[y][0].mat = original[y][world_w - 1].mat = M_BEDROCK;
    }
    make_tile_gfx();
    world_reset();
    return 1;
}

void world_reset(void)
{
    memcpy(world, original, sizeof world);
    act_x0 = 1;
    act_x1 = 0;
}

int world_solid(int tx, int ty)
{
    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return 1;
    return materials[world[ty][tx].mat].flags & MF_SOLID;
}

int world_box_free(int cx, int cy, int hw, int hh)
{
    int tx, ty, tx0 = (cx - hw) >> 3, tx1 = (cx + hw - 1) >> 3;
    int ty0 = (cy - hh) >> 3, ty1 = (cy + hh - 1) >> 3;

    for (ty = ty0; ty <= ty1; ty++)
        for (tx = tx0; tx <= tx1; tx++)
            if (world_solid(tx, ty))
                return 0;
    return 1;
}

int world_move_box(int *x, int *y, int *vx, int *vy, int hw, int hh)
{
    int hit = 0, px, py, tx, ty, t0, t1;

    if (*vx != 0) {                             /* across first ... */
        *x += *vx;
        px = UNFIX(*x);
        py = UNFIX(*y);
        t0 = (py - hh) >> 3;
        t1 = (py + hh - 1) >> 3;
        tx = (*vx > 0 ? px + hw - 1 : px - hw) >> 3;   /* the column the leading edge is in */
        for (ty = t0; ty <= t1; ty++) {
            if (world_solid(tx, ty)) {
                if (*vx > 0) { *x = FIX(tx * TILE - hw);       hit |= HIT_RIGHT; }
                else         { *x = FIX((tx + 1) * TILE + hw); hit |= HIT_LEFT; }
                *vx = 0;
                break;
            }
        }
    }
    if (*vy != 0) {                             /* ... then up and down */
        *y += *vy;
        px = UNFIX(*x);
        py = UNFIX(*y);
        t0 = (px - hw) >> 3;
        t1 = (px + hw - 1) >> 3;
        ty = (*vy > 0 ? py + hh - 1 : py - hh) >> 3;
        for (tx = t0; tx <= t1; tx++) {
            if (world_solid(tx, ty)) {
                if (*vy > 0) { *y = FIX(ty * TILE - hh);       hit |= HIT_DOWN; }
                else         { *y = FIX((ty + 1) * TILE + hh); hit |= HIT_UP; }
                *vy = 0;
                break;
            }
        }
    }
    return hit;
}

/* Chips and dust thrown off a tile at (tx, ty), going roughly (dvx, dvy). */
static void debris(int tx, int ty, int count, int dvx, int dvy)
{
    const Material *m = &materials[world[ty][tx].mat];
    int i, x, y;

    for (i = 0; i < count; i++) {
        x = FIX(tx * TILE + rnd(TILE));
        y = FIX(ty * TILE + rnd(TILE));
        particle_spawn(P_DEBRIS, x, y, dvx / 6 + rnd_pm(320), dvy / 6 - rnd(400),
                       120 + rnd(100), rnd(3) ? m->colour : m->detail);
    }
}

static void release_gas(int tx, int ty)
{
    world_add_gas(tx, ty, 255);
    world_add_gas(tx - 1, ty, 160);
    world_add_gas(tx + 1, ty, 160);
    world_add_gas(tx, ty - 1, 200);
    world_add_gas(tx, ty + 1, 120);
}

/* The door tiles touching (tx, ty), found by a flood fill; returns how many. */
#define MAX_DOOR 64
static int door_tiles(int tx, int ty, int *xs, int *ys)
{
    static unsigned char seen[MAX_MAP_H][MAX_MAP_W];
    int n = 0, head = 0, i, x, y, nx, ny;
    static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};

    xs[n] = tx; ys[n] = ty; n++;
    seen[ty][tx] = 1;
    while (head < n) {
        x = xs[head]; y = ys[head]; head++;
        for (i = 0; i < 4 && n < MAX_DOOR; i++) {
            nx = x + dx[i]; ny = y + dy[i];
            if (nx < 0 || ny < 0 || nx >= world_w || ny >= world_h || seen[ny][nx])
                continue;
            if (materials[world[ny][nx].mat].flags & MF_DOOR) {
                seen[ny][nx] = 1;
                xs[n] = nx; ys[n] = ny; n++;
            }
        }
    }
    for (i = 0; i < n; i++)
        seen[ys[i]][xs[i]] = 0;
    return n;
}

/* A broken door bursts into chunks, each tile into its four quarters, thrown the way the
 * hit was going (ivx, ivy); they bounce, settle, and are gone in about 3 seconds. */
static void break_door(int n, const int *xs, const int *ys, int ivx, int ivy)
{
    int i, q, x, y;
    const Material *m = &materials[M_DOOR];

    for (i = 0; i < n; i++) {
        for (q = 0; q < 4; q++) {
            x = FIX(xs[i] * TILE + (q & 1) * 4 + 2);
            y = FIX(ys[i] * TILE + (q >> 1) * 4 + 2);
            particle_spawn(P_CHUNK, x, y, ivx / 5 + rnd_pm(320), ivy / 5 - 128 - rnd(512),
                           3 * TICK_HZ + rnd(TICK_HZ), (i + q) & 1 ? m->colour : m->detail);
        }
        particle_spawn(P_SMOKE, FIX(xs[i] * TILE + rnd(TILE)), FIX(ys[i] * TILE + rnd(TILE)),
                       rnd_pm(64), -rnd(64), 30 + rnd(30), 0);
        world[ys[i]][xs[i]].mat = M_EMPTY;
        world[ys[i]][xs[i]].hp = 0;
    }
}

/* (dvx, dvy): which way the pieces go. */
static void destroy_tile(int tx, int ty, int dvx, int dvy)
{
    Cell *c = &world[ty][tx];
    int m = c->mat, burning = c->fire, i;

    debris(tx, ty, m == M_GLASS ? 3 : 6, dvx, dvy);
    if (m == M_GLASS) {                         /* shards */
        for (i = 0; i < 8; i++)
            particle_spawn(P_SPARK, FIX(tx * TILE + rnd(TILE)), FIX(ty * TILE + rnd(TILE)),
                           dvx / 3 + rnd_pm(256), dvy / 3 + rnd_pm(256), 20 + rnd(20),
                           rnd(2) ? C_WHITE : C_LCYAN);
    }
    for (i = 0; i < 2; i++)
        particle_spawn(P_SMOKE, FIX(tx * TILE + rnd(TILE)), FIX(ty * TILE + rnd(TILE)),
                       rnd_pm(64), -rnd(64), 30 + rnd(30), 0);
    c->mat = M_EMPTY;
    c->hp = 0;
    c->fire = burning ? 12 : 0;                 /* a burning tile leaves flames behind */
    if (burning)
        activate(tx, ty);
    if (materials[m].flags & MF_GAS)
        release_gas(tx, ty);
}

int world_damage(int tx, int ty, int dmg, int kind, int ivx, int ivy)
{
    Cell *c;
    const Material *m;
    int eff, n, i, dvx, dvy;
    int xs[MAX_DOOR], ys[MAX_DOOR];

    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1)
        return 0;                               /* the edge of the world never breaks */
    c = &world[ty][tx];
    m = &materials[c->mat];
    if (!(m->flags & MF_SOLID) || m->armour == 0)
        return 0;
    if (kind == DMG_FIRE)
        eff = (m->flags & MF_BURNS) ? dmg : 0;  /* fire ignores armour, but only burns wood */
    else
        eff = dmg / m->armour;
    if (eff <= 0)
        return 0;
    /* A bullet chips bits back towards the shooter; a blast throws them on outwards. */
    dvx = kind == DMG_BULLET ? -ivx : ivx;
    dvy = kind == DMG_BULLET ? -ivy : ivy;

    if (m->flags & MF_DOOR) {                   /* the whole door takes the damage */
        n = door_tiles(tx, ty, xs, ys);
        if (eff >= c->hp) {
            break_door(n, xs, ys, ivx, ivy);
        } else {
            for (i = 0; i < n; i++)
                world[ys[i]][xs[i]].hp = (unsigned char)(world[ys[i]][xs[i]].hp - eff);
            debris(tx, ty, 1, dvx, dvy);
        }
        return 1;
    }
    if (eff >= c->hp) {
        destroy_tile(tx, ty, dvx, dvy);
    } else {
        c->hp = (unsigned char)(c->hp - eff);
        if (kind != DMG_FIRE)
            debris(tx, ty, 1 + (eff > 8), dvx, dvy);
    }
    return 1;
}

void world_ignite(int tx, int ty)
{
    Cell *c;

    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1)
        return;
    c = &world[ty][tx];
    if (materials[c->mat].flags & MF_SOLID) {
        if ((materials[c->mat].flags & MF_BURNS) && c->fire == 0) {
            c->fire = 1;
            activate(tx, ty);
        }
    } else if (c->gas >= GAS_IGNITE && c->fire == 0) {
        c->fire = 4;
        activate(tx, ty);
    }
}

void world_add_gas(int tx, int ty, int amount)
{
    Cell *c;

    if (world_solid(tx, ty))
        return;
    c = &world[ty][tx];
    c->gas = (unsigned char)MIN(255, c->gas + amount);
    activate(tx, ty);
}

int world_fire_px(int px, int py)
{
    int tx = px >> 3, ty = py >> 3;

    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return 0;
    return world[ty][tx].fire;
}

static const int nbr_x[4] = {0, -1, 1, 0}, nbr_y[4] = {-1, 0, 0, 1};   /* up first */

static void fire_particle(int tx, int ty)
{
    particle_spawn(P_FIRE, FIX(tx * TILE + rnd(TILE)), FIX(ty * TILE + rnd(TILE)),
                   rnd_pm(48), -64 - rnd(192), 12 + rnd(16), 0);
}

/* A solid tile that's burning: it chars away and lights its neighbours. */
static void burn_solid(int tx, int ty, Cell *c)
{
    int i, nx, ny;
    Cell *n;

    if (!(materials[c->mat].flags & MF_BURNS)) {
        c->fire = 0;
        return;
    }
    fire_particle(tx, ty);
    fire_particle(tx, ty);
    if (rnd(3) == 0)
        particle_spawn(P_SMOKE, FIX(tx * TILE + rnd(TILE)), FIX(ty * TILE),
                       rnd_pm(32), -rnd(96), 40 + rnd(40), 0);
    if (rnd(3) == 0) {
        if (c->hp <= 1) {
            destroy_tile(tx, ty, 0, 0);
            return;
        }
        c->hp--;
    }
    for (i = 0; i < 4; i++) {
        nx = tx + nbr_x[i];
        ny = ty + nbr_y[i];
        n = &world[ny][nx];     /* always on the map: (tx, ty) is never on its edge */
        if (materials[n->mat].flags & MF_BURNS) {
            if (n->fire == 0 && rnd(i == 0 ? 4 : i == 3 ? 16 : 8) == 0)  /* fire climbs */
                world_ignite(nx, ny);
        } else if (!(materials[n->mat].flags & MF_SOLID) && n->gas >= GAS_IGNITE) {
            world_ignite(nx, ny);
        }
    }
}

/* Flames in the air (burning gas, or what's left of a burnt tile). Returns 1 if it blew up. */
static int burn_air(int tx, int ty, Cell *c, int blasts_left)
{
    int i, nx, ny, blew = 0;
    Cell *n;

    if (c->gas >= GAS_BLAST && blasts_left > 0) {
        fx_explode(FIX(tx * TILE + 4), FIX(ty * TILE + 4), 14, 30, FIX(3), 6);
        blew = 1;
    }
    if (c->gas > 0) {                           /* the gas burns up all at once */
        c->fire = (unsigned char)MAX(c->fire, 5);
        c->gas = 0;
    }
    fire_particle(tx, ty);
    c->fire--;
    for (i = 0; i < 4; i++) {
        nx = tx + nbr_x[i];
        ny = ty + nbr_y[i];
        if (nx <= 0 || ny <= 0 || nx >= world_w - 1 || ny >= world_h - 1)
            continue;
        n = &world[ny][nx];
        if (!(materials[n->mat].flags & MF_SOLID)) {
            if (n->gas >= GAS_IGNITE)
                world_ignite(nx, ny);
        } else if ((materials[n->mat].flags & MF_BURNS) && rnd(10) == 0) {
            world_ignite(nx, ny);
        }
    }
    return blew;
}

/* Gas spreads into the air around it, a little faster upwards, and slowly thins away. */
static void drift_gas(int tx, int ty, Cell *c)
{
    int i, k, nx, ny, t, start = rnd(4);
    Cell *n;

    for (k = 0; k < 4; k++) {
        i = (start + k) & 3;
        nx = tx + nbr_x[i];
        ny = ty + nbr_y[i];
        if (world_solid(nx, ny))
            continue;
        n = &world[ny][nx];
        if (n->gas < c->gas) {
            t = (c->gas - n->gas) / (i == 0 ? 3 : 5);
            n->gas = (unsigned char)(n->gas + t);
            c->gas = (unsigned char)(c->gas - t);
            if (t > 0)
                activate(nx, ny);
        }
    }
    if (c->gas > 0 && rnd(5) == 0)
        c->gas--;
    if (c->gas < 3)
        c->gas = 0;
}

void world_update(void)
{
    static int phase;
    int x, y, x0, y0, x1, y1, blasts = 3;
    Cell *c;

    if (++phase & 3)            /* fire and gas move at a quarter of the tick rate */
        return;
    if (act_x1 < act_x0)
        return;
    x0 = MAX(1, act_x0 - 1);
    x1 = MIN(world_w - 2, act_x1 + 1);
    y0 = MAX(1, act_y0 - 1);
    y1 = MIN(world_h - 2, act_y1 + 1);
    act_x0 = 1;                 /* rebuilt below, and by activate() as things spread */
    act_x1 = 0;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            c = &world[y][x];
            if (c->fire == 0 && c->gas == 0)
                continue;
            if (materials[c->mat].flags & MF_SOLID) {
                c->gas = 0;
                if (c->fire)
                    burn_solid(x, y, c);
            } else if (c->fire) {
                blasts -= burn_air(x, y, c, blasts);
            } else {
                drift_gas(x, y, c);
            }
            if (c->fire || c->gas)
                activate(x, y);
        }
    }
}

/* A 4x4 ordered dither: gas is drawn as a scatter of pixels, denser where there's more. */
static const unsigned char bayer[4][4] = {
    {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}
};

static void draw_gas(int sx, int sy, int gas, int frame)
{
    int i, j, level = MIN(gas / 6 + 1, 9), shift = frame >> 3;
    int colour = gas > 90 ? C_LGREEN : C_GREEN;

    for (j = 0; j < 8; j++)
        for (i = 0; i < 8; i++)
            if (bayer[(sy + j + shift) & 3][(sx + i) & 3] < level)
                gfx_pixel(sx + i, sy + j, colour);
}

/* A burning tile: glowing in places, with tongues of flame licking up from it. */
static void draw_flames(int sx, int sy)
{
    int k, x, h;

    for (k = 0; k < 6; k++)
        gfx_pixel(sx + vrnd(8), sy + vrnd(8), vrnd(2) ? C_YELLOW : C_LRED);
    for (k = 0; k < 3; k++) {
        x = sx + vrnd(8);
        h = 2 + vrnd(6);
        gfx_rect(x, sy - h, 1, h, C_LRED);
        gfx_rect(x, sy - h / 2, 1, h / 2, C_YELLOW);
    }
}

void world_draw(int camx, int camy, int frame)
{
    int tx, ty, tx0 = camx >> 3, ty0 = camy >> 3, sx, sy, stage, k;
    int ox = -(camx & 7), oy = -(camy & 7);
    const Cell *c;

    /* Empty tiles aren't drawn: the frame was cleared first. (Drawing them instead was
     * tried, and was slower: one 64 KB clear beats hundreds of little tile copies.) */
    for (ty = ty0; ty <= ty0 + SCREEN_H / TILE; ty++) {
        if (ty < 0 || ty >= world_h)
            continue;
        sy = oy + (ty - ty0) * TILE;
        for (tx = tx0; tx <= tx0 + SCREEN_W / TILE; tx++) {
            if (tx < 0 || tx >= world_w)
                continue;
            sx = ox + (tx - tx0) * TILE;
            c = &world[ty][tx];
            if (c->mat != M_EMPTY) {
                stage = 0;
                if (materials[c->mat].armour != 0) {
                    k = c->hp * 3 / materials[c->mat].hp;
                    stage = k >= 2 ? 0 : k == 1 ? 1 : 2;
                }
                gfx_tile(sx, sy, tile_gfx[c->mat][stage]);
                if (c->fire)
                    draw_flames(sx, sy);
            } else if (c->fire) {
                gfx_dither_rect(sx, sy, 8, 8, (frame & 2) ? C_YELLOW : C_LRED, frame);
            } else if (c->gas >= 4) {
                draw_gas(sx, sy, c->gas, frame);
            }
        }
    }
}
