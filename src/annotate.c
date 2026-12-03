/* annotate.c: aim lines, tags, dimension lines and exploded views. See annotate.h. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "game.h"
#include "gfx.h"
#include "world.h"
#include "gib.h"
#include "body.h"
#include "weapon.h"
#include "settings.h"
#include "annotate.h"
#include "prop.h"
#include "boss.h"

static int exploded_view = 0;   /* 1 to show exploded views; off until it's reworked */
#define VIEW_TICKS (3 * TICK_HZ)   /* how long an exploded view shows */
#define MAX_VIEWS  4
#define MAX_BALLOONS 8
#define BALLOON_GAP  11             /* centre to centre: a balloon is 9 wide */

typedef struct { int serial, ticks; char name[12]; } View;

static View views[MAX_VIEWS];
static int view_count;

void annotate_clear(void)
{
    view_count = 0;
}

void annotate_death(int serial, const char *name)
{
    View *v;
    int i;

    if (view_count < MAX_VIEWS) {
        v = &views[view_count++];
    } else {                                    /* full: the oldest goes */
        for (i = 1; i < MAX_VIEWS; i++)
            views[i - 1] = views[i];
        v = &views[MAX_VIEWS - 1];
    }
    v->serial = serial;
    v->ticks = VIEW_TICKS;
    strncpy(v->name, name, sizeof v->name - 1);
    v->name[sizeof v->name - 1] = 0;
}

void annotate_update(void)
{
    int i = 0, j;

    while (i < view_count) {
        if (--views[i].ticks > 0) {
            i++;
            continue;
        }
        for (j = i + 1; j < view_count; j++)    /* keep them in order: newest last */
            views[j - 1] = views[j];
        view_count--;
    }
}

/* What's been placed so far this frame (labels, balloons, the parts list), so that a new
 * label can move up out of the way. */
#define MAX_PLACED 40
static struct { int x, y, w, h; } placed[MAX_PLACED];
static int placed_count;

void annotate_claim(int x, int y, int w, int h)
{
    if (placed_count < MAX_PLACED) {
        placed[placed_count].x = x;
        placed[placed_count].y = y;
        placed[placed_count].w = w;
        placed[placed_count].h = h;
        placed_count++;
    }
}

static int overlaps(int x, int y, int w)
{
    int i;

    for (i = 0; i < placed_count; i++)
        if (x < placed[i].x + placed[i].w + 2 && placed[i].x < x + w + 2
                && y < placed[i].y + placed[i].h && placed[i].y < y + 7)
            return 1;
    return 0;
}

/* Text on a patch of paper, kept on the screen and off the other labels. */
static void label(int x, int y, const char *s, int c)
{
    int w = gfx_text_width(s), tries;

    x = CLAMP(x, 1, SCREEN_W - w - 1);
    y = CLAMP(y, gfx_view_top + 1, gfx_view_bottom - 7);
    for (tries = 0; tries < 4 && overlaps(x, y, w) && y > gfx_view_top + 8; tries++)
        y -= 8;
    annotate_claim(x, y, w, 7);
    gfx_label(x, y, s, c);
}

static void arrowhead(int x, int y, int dir, int c)   /* dir: -1 points up, 1 down */
{
    gfx_pixel(x - 1, y - dir, c);
    gfx_pixel(x + 1, y - dir, c);
    gfx_pixel(x - 2, y - 2 * dir, c);
    gfx_pixel(x + 2, y - 2 * dir, c);
}

/* ---- The aim line ---- */

#define AIM_REACH 320               /* pixels */
#define MAX_NEARBY  16

static void draw_aim(int camx, int camy)
{
    const Weapon *w = &weapons[player->weapon];
    int reach = 5 + w->gun_len, mx, my, d, px = 0, py = 0, hit = 0, tx, ty, ex, ey, sp, len;
    int weak, i, nearby_count = 0, prop = 0, boss = -1, has_boss, bx0, by0, bx1, by1, ax, ay;
    int tile_x = -1, tile_y = -1, tile_solid = 0, tile_prop = 0;
    const Body *b, *nearby[MAX_NEARBY];
    const Material *m;
    char buf[32];

    mx = UNFIX(player->x) + player->aim_x * reach / 256;    /* the muzzle, world pixels */
    my = UNFIX(SHOULDER_Y(player)) + player->aim_y * reach / 256;

    /* The cone of a spreading weapon, as far as it does harm. */
    if (w->spread >= 50) {
        len = w->proj == PROJ_FLAME ? 48 : 72;
        for (sp = -w->spread; sp <= w->spread; sp += 2 * w->spread) {
            ex = player->aim_x - player->aim_y * sp / 256;
            ey = player->aim_y + player->aim_x * sp / 256;
            normalise(ex, ey, &ex, &ey);
            gfx_dashed_line(mx - camx, my - camy, mx + ex * len / 256 - camx,
                            my + ey * len / 256 - camy, C_LBLUE, 1, 2);
        }
    }

    /* The enemies the line could reach, found once: testing every body at every step
     * was a third of the frame. */
    for (i = 1; i < MAX_BODIES && nearby_count < MAX_NEARBY; i++) {
        b = &bodies[i];
        if (b->active && b->team != TEAM_PLAYER && ABS(UNFIX(b->x) - mx) < AIM_REACH + 8
                && ABS(UNFIX(b->y) - my) < AIM_REACH + 16)
            nearby[nearby_count++] = b;
    }
    if (w->proj == PROJ_LASER) {
        /* The laser's path, as beam_trace will find it, turns and all, dashed. With the beam
         * on, it's drawn already: its path, as the game traced it, is used, not traced again.
         * What it ends on is labelled as for the others. */
        BeamPath traced;
        const BeamPath *path = weapon_beam_path(player);
        int k;

        if (path == 0) {
            weapon_muzzle(player, &ex, &ey);
            beam_trace(UNFIX(ex), UNFIX(ey), player->aim_x, player->aim_y, TEAM_PLAYER, w->life,
                       0, &traced);
            path = &traced;
            for (k = 1; k < path->n; k++)
                gfx_dashed_line(path->x[k - 1] - camx, path->y[k - 1] - camy, path->x[k] - camx,
                                path->y[k] - camy, C_YELLOW, 2, 2);
        }
        px = path->x[path->n - 1];
        py = path->y[path->n - 1];
        switch (path->hit) {
        case BEAM_TILE: hit = 1; break;
        case BEAM_BODY: case BEAM_SHIELD: hit = 2; break;
        case BEAM_PROP: hit = 3; prop = path->prop + 1; break;
        case BEAM_BOSS: hit = 4; boss = path->part; break;
        default: return;
        }
    } else if (w->proj == PROJ_TNT) {
        /* A charge's arc, as update_charge will move it, to where it will stick (it goes
         * through bodies): a dot every other tick, and there, the reach of its blast. */
        int x = FIX(mx), y = FIX(my), t;
        int vx = player->aim_x * w->speed / 256, vy = player->aim_y * w->speed / 256;

        px = mx;
        py = my;
        for (t = 0; t < w->life; t++) {
            vy = MIN(vy + GRENADE_GRAVITY, FIX(6));
            if (world_solid_px(UNFIX(x + vx), UNFIX(y)) || world_solid_px(UNFIX(x + vx), UNFIX(y + vy)))
                break;
            x += vx;
            y += vy;
            px = UNFIX(x);
            py = UNFIX(y);
            if (t % 2 == 0)
                gfx_pixel(px - camx, py - camy, C_YELLOW);
        }
        gfx_dotted_circle(px - camx, py - camy, TNT_RING, C_LBLUE);
        return;
    } else if (w->proj == PROJ_GRENADE) {
        /* A grenade's arc, ticked through as update_grenade will move it, to the first
         * thing it hits: a dot every other tick. If the fuse runs out first, the circle
         * its blast will cover, where it goes off. */
        int x = FIX(mx), y = FIX(my), t;
        int vx = player->aim_x * w->speed / 256, vy = player->aim_y * w->speed / 256;

        for (t = 0; t < w->life && !hit; t++) {
            vy = MIN(vy + GRENADE_GRAVITY, FIX(6));
            x += vx;
            y += vy;
            px = UNFIX(x);
            py = UNFIX(y);
            if (world_solid_px(px, py)) {
                hit = 1;
                break;
            }
            for (i = 0; i < nearby_count; i++) {
                b = nearby[i];
                if (ABS(px - UNFIX(b->x)) <= BODY_HW && py >= UNFIX(BODY_TOP(b)) && py <= UNFIX(b->y) + BODY_HH) {
                    hit = 2;
                    break;
                }
            }
            if (t % 2 == 0)
                gfx_pixel(px - camx, py - camy, C_YELLOW);
        }
        if (!hit) {
            gfx_circle(px - camx, py - camy, GRENADE_RADIUS, C_LBLUE);
            return;
        }
    } else {
        /* Walk along the aim 2 pixels at a time to the first wall or enemy: ax, ay are
         * the aim times the distance, kept by adding, and the boss is only asked about
         * the points inside its box. */
        has_boss = boss_box(&bx0, &by0, &bx1, &by1);
        for (d = 0, ax = ay = 0; d < AIM_REACH && !hit; d += 2, ax += 2 * player->aim_x, ay += 2 * player->aim_y) {
            px = mx + ax / 256;
            py = my + ay / 256;
            if ((px >> 3) != tile_x || (py >> 3) != tile_y) {
                /* A new tile (one in four steps or so): is it solid, has it furniture? */
                tile_x = px >> 3;
                tile_y = py >> 3;
                tile_solid = WORLD_SOLID_PX(px, py);
                tile_prop = prop_cell(tile_x, tile_y);
            }
            if (tile_solid) {
                hit = 1;
                break;
            }
            for (i = 0; i < nearby_count; i++) {
                b = nearby[i];
                if (ABS(px - UNFIX(b->x)) <= BODY_HW && py >= UNFIX(BODY_TOP(b)) && py <= UNFIX(b->y) + BODY_HH) {
                    hit = 2;
                    break;
                }
            }
            if (!hit && tile_prop && (prop = prop_at(px, py)) != 0)
                hit = 3;                        /* furniture */
            if (!hit && has_boss && px >= bx0 && px <= bx1 && py >= by0 && py <= by1
                    && (boss = boss_part_in_box(px, py)) >= 0)
                hit = 4;                        /* the boss */
        }
        gfx_dashed_line(mx - camx, my - camy, px - camx, py - camy, C_YELLOW, 2, 2);
        if (!hit)
            return;
    }
    ex = px - camx;
    ey = py - camy;
    gfx_line(ex - 2, ey - 2, ex + 2, ey + 2, C_YELLOW);
    gfx_line(ex - 2, ey + 2, ex + 2, ey - 2, C_YELLOW);
    if (settings.detail == DETAIL_OFF)
        return;                                 /* the line, but not what it's on */
    tx = px >> 3;
    ty = py >> 3;
    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return;                                 /* off the map (solid, but nothing to say) */
    if (hit == 4) {                             /* a part of the boss, or why it can't be hurt */
        weak = boss_label(boss, buf);
        label(ex + 4, ey - 9, buf, weak ? C_LRED : C_WHITE);
        return;
    }
    if (hit == 3) {                             /* furniture, and how much is left of it */
        prop_label(prop - 1, buf);
        label(ex + 4, ey - 9, buf, prop_weak(prop - 1) ? C_LRED : C_WHITE);
        return;
    }
    if (hit == 1) {                             /* what's there, and how much is left */
        m = &materials[world[ty][tx].mat];
        if (m->armour == 0)
            sprintf(buf, "%s", m->name);
        else
            sprintf(buf, "%s %d/%d", m->name, world[ty][tx].hp, m->hp);
        weak = m->armour != 0 && world[ty][tx].hp * 3 <= m->hp;     /* a third left: red */
        label(ex + 4, ey - 9, buf, weak ? C_LRED : C_WHITE);
    }
}

/* ---- Dimensions on the level ----
 *
 * As on a drawing, the level's own geometry is measured: the undersides of ledges, roofs
 * and platforms (solid tiles with air below), and the faces of walls. Up to three are shown,
 * the longest first, in the level's units (its ruler: see the title block). Only edges
 * wholly on the screen count, and only structure is measured: not bedrock (the map's
 * frame), doors, glass or canisters. A span in danger (see world_stressed) is drawn in
 * yellow, measured however short, and shown first: stand on it and it falls. */

#define MAX_DIMS       3
#define MIN_DIM        4            /* tiles: anything shorter isn't worth measuring */
#define MAX_CANDIDATES 48

typedef struct {
    int tx, ty, len;                /* the first tile, and how many */
    int edge;                       /* EDGE_DOWN: an underside; EDGE_LEFT or EDGE_RIGHT: a face */
    int danger;                     /* a stressed tile in it: weight on it brings it down */
    int x0, y0, x1, y1;             /* the screen area it takes, with its label */
    char text[16];                  /* its length, written when it's chosen: sprintf is dear */
} Dim;

static Dim dims[MAX_CANDIDATES];
static int dim_count;

/* Is tile (tx, ty) part of an edge of this kind: structure (steel, stone, brick, wood,
 * concrete or aluminium: not bedrock, doors, glass or canisters), with air that side? */
/* A length in pixels, in the level's units: "4.0 M". Pixels if the level has no ruler. */
static void measure(char *buf, int px)
{
    int tenths;

    if (level_info.ruler <= 0) {
        int_text(buf, px);
        return;
    }
    tenths = px * 10 / level_info.ruler;
    sprintf(buf, "%d.%d %s", tenths / 10, tenths % 10, level_info.unit);
}

/* Adds an edge found from (tx, ty), len tiles long, if there's room. A span in danger is
 * measured however short it is (two tiles or more), so its warning always shows. */
static void add_dim(int tx, int ty, int len, int edge)
{
    int i, danger = 0;

    for (i = 0; i < len && !danger; i++)
        danger = edge == EDGE_DOWN ? world_stressed(tx + i, ty) : world_stressed(tx, ty + i);
    if (len < (danger ? 2 : MIN_DIM) || dim_count >= MAX_CANDIDATES)
        return;
    dims[dim_count].tx = tx;
    dims[dim_count].ty = ty;
    dims[dim_count].len = len;
    dims[dim_count].edge = edge;
    dims[dim_count].danger = danger;
    dim_count++;
}

/* The first bit set in bits from i on, before end; or end. Skips 32 at a time where a
 * word has none, as most do. */
static int next_bit(const unsigned *bits, int i, int end)
{
    unsigned w;

    while (i < end) {
        w = bits[i >> 5] >> (i & 31);
        if (w == 0) {
            i = (i | 31) + 1;                   /* none left in this word */
            continue;
        }
        while (!(w & 1)) {
            w >>= 1;
            i++;
        }
        return MIN(i, end);
    }
    return end;
}

/* Every edge wholly inside tiles tx0..tx1, ty0..ty1: runs along rows (undersides) and down
 * columns (faces). A run that carries on past the window isn't wholly seen: left out. The
 * tiles with such edges are kept as bits by world.c (world.h's world_dims_down and the
 * rest), so a row or a column with none is passed 32 tiles at a time: this is done again
 * every time the structure changes, which in a fire or a collapse is every tick. */
static void find_dims(int tx0, int ty0, int tx1, int ty1)
{
    int tx, ty, start, f;
    const unsigned *bits;

#define DOWN_AT(x, y) ((unsigned)(x) < (unsigned)world_w && WORLD_BIT(world_dims_down[y], x))
#define FACE_AT(b, y) ((unsigned)(y) < (unsigned)world_h && WORLD_BIT(b, y))
    dim_count = 0;
    for (ty = ty0; ty <= ty1; ty++) {
        bits = world_dims_down[ty];
        for (tx = next_bit(bits, tx0, tx1 + 1); tx <= tx1; tx = next_bit(bits, tx + 1, tx1 + 1)) {
            if (DOWN_AT(tx - 1, ty))
                continue;                       /* not the start of an underside */
            start = tx;
            while (tx + 1 <= tx1 && DOWN_AT(tx + 1, ty))
                tx++;
            if (!DOWN_AT(tx + 1, ty))
                add_dim(start, ty, tx - start + 1, EDGE_DOWN);
        }
    }
    for (f = 0; f < 2; f++)
        for (tx = tx0; tx <= tx1; tx++) {
            bits = f == 0 ? world_dims_left[tx] : world_dims_right[tx];
            for (ty = next_bit(bits, ty0, ty1 + 1); ty <= ty1; ty = next_bit(bits, ty + 1, ty1 + 1)) {
                if (FACE_AT(bits, ty - 1))
                    continue;
                start = ty;
                while (ty + 1 <= ty1 && FACE_AT(bits, ty + 1))
                    ty++;
                if (!FACE_AT(bits, ty + 1))
                    add_dim(tx, start, ty - start + 1, f == 0 ? EDGE_LEFT : EDGE_RIGHT);
            }
        }
#undef DOWN_AT
#undef FACE_AT
}

static void arrow_side(int x, int y, int dir, int c)   /* dir: -1 points left, 1 right */
{
    gfx_pixel(x - dir, y - 1, c);
    gfx_pixel(x - dir, y + 1, c);
    gfx_pixel(x - 2 * dir, y - 2, c);
    gfx_pixel(x - 2 * dir, y + 2, c);
}

/* Draws dimension d, worked out with camera (camx, camy): extension lines out from the
 * edge, the dimension line between them with arrowheads, and its length on it. */
static void draw_dim(const Dim *d, int camx, int camy, const char *text)
{
    int a, b, at, w = gfx_text_width(text), c = d->danger ? C_YELLOW : C_LCYAN;

    if (d->edge == EDGE_DOWN) {
        a = d->tx * TILE - camx;
        b = (d->tx + d->len) * TILE - camx - 1;
        at = (d->ty + 1) * TILE - camy + 4;     /* below the underside */
        gfx_rect(a, at - 3, 1, 6, c);
        gfx_rect(b, at - 3, 1, 6, c);
        gfx_rect(a + 1, at, b - a - 1, 1, c);
        arrow_side(a + 1, at, -1, c);
        arrow_side(b - 1, at, 1, c);
        label((a + b - w) / 2 + 1, at - 3, text, c);
    } else {
        a = d->ty * TILE - camy;
        b = (d->ty + d->len) * TILE - camy - 1;
        at = d->edge == EDGE_LEFT ? d->tx * TILE - camx - 5 : (d->tx + 1) * TILE - camx + 4;
        gfx_rect(at - 3, a, 6, 1, c);
        gfx_rect(at - 3, b, 6, 1, c);
        gfx_rect(at, a + 1, 1, b - a - 1, c);
        arrowhead(at, a + 1, -1, c);
        arrowhead(at, b - 1, 1, c);
        label(at - w / 2, (a + b) / 2 - 3, text, c);
    }
}

/* The dimensions chosen for the tiles on screen, kept until the screen moves onto other
 * tiles or the structure changes (world_version): finding them is a scan of every tile on
 * the screen, too dear to do every frame on a 386. Boxes are in world pixels. */
static Dim chosen[MAX_DIMS];
static int chosen_count;
static int chosen_at[4] = {-1, -1, -1, -1};
static unsigned chosen_version;

static void choose_dims(int tx0, int ty0, int tx1, int ty1)
{
    int i, j, best, w, clash;
    Dim *d, tmp;

    find_dims(tx0, ty0, tx1, ty1);
    chosen_count = 0;
    while (chosen_count < MAX_DIMS && dim_count > 0) {
        best = 0;           /* spans in danger first, then the longest: ties to the first found */
        for (i = 1; i < dim_count; i++)
            if (dims[i].danger > dims[best].danger
                    || (dims[i].danger == dims[best].danger && dims[i].len > dims[best].len))
                best = i;
        tmp = dims[best];
        dims[best] = dims[--dim_count];
        d = &tmp;
        measure(d->text, d->len * TILE);
        w = gfx_text_width(d->text);
        if (d->edge == EDGE_DOWN) {
            d->x0 = d->tx * TILE;
            d->x1 = (d->tx + d->len) * TILE;
            d->y0 = (d->ty + 1) * TILE;
            d->y1 = d->y0 + 8;
        } else {
            d->x0 = (d->edge == EDGE_LEFT ? d->tx * TILE - 5 : (d->tx + 1) * TILE + 4) - w / 2 - 1;
            d->x1 = d->x0 + w + 2;
            d->y0 = d->ty * TILE;
            d->y1 = (d->ty + d->len) * TILE;
        }
        clash = 0;
        for (j = 0; j < chosen_count; j++)
            if (d->x0 < chosen[j].x1 && chosen[j].x0 < d->x1
                    && d->y0 < chosen[j].y1 && chosen[j].y0 < d->y1)
                clash = 1;
        if (!clash)
            chosen[chosen_count++] = *d;
    }
}

static void draw_dims(int camx, int camy)
{
    int i, at[4];

    /* The tiles wholly in view, below the HUD (and inside the letterbox). */
    at[0] = (camx + TILE - 1) / TILE;
    at[1] = (camy + gfx_view_top + TILE - 1) / TILE;
    at[2] = (camx + SCREEN_W) / TILE - 1;
    at[3] = (camy + gfx_view_bottom) / TILE - 1;
    if (memcmp(at, chosen_at, sizeof at) != 0 || chosen_version != world_version) {
        choose_dims(at[0], at[1], at[2], at[3]);
        memcpy(chosen_at, at, sizeof at);
        chosen_version = world_version;
    }
    for (i = 0; i < chosen_count; i++)
        draw_dim(&chosen[i], camx, camy, chosen[i].text);
}

/* ---- Enemies' tags ---- */

/* Each body's tag as last written: it only changes with the body's health. */
static struct { int kind, hp; char text[24]; } tag_text[MAX_BODIES];

static void draw_tags(int camx, int camy)
{
    int i, sx, sy;
    const Body *b;

    for (i = 1; i < MAX_BODIES; i++) {
        b = &bodies[i];
        if (!b->active)
            continue;
        sx = UNFIX(b->x) - camx;
        sy = UNFIX(b->y) - camy;
        if (sx < -10 || sy < -10 || sx > SCREEN_W + 10 || sy > SCREEN_H + 10)
            continue;
        if (tag_text[i].text[0] == 0 || tag_text[i].kind != b->kind || tag_text[i].hp != b->hp) {
            sprintf(tag_text[i].text, "%s %d", kinds[b->kind].name, b->hp);
            tag_text[i].kind = b->kind;
            tag_text[i].hp = b->hp;
        }
        gfx_dashed_line(sx + 2, sy - 12, sx + 9, sy - 19, C_LCYAN, 1, 1);
        label(sx + 10, sy - 24, tag_text[i].text, b->hurt ? C_LRED : C_WHITE);
    }
}

/* ---- What the world saw: gas, and what's about to fall ---- */

static void draw_world_notes(int camx, int camy)
{
    char buf[16];
    int x, y;

    if (world_view.gas >= 24) {
        x = world_view.gas_x - camx;
        y = world_view.gas_y - camy;
        sprintf(buf, "gas %d%%", world_view.gas * 100 / 255);
        gfx_dashed_line(x, y, x + 12, y - 14, C_LGREEN, 1, 1);
        label(x + 13, y - 19, buf, C_LGREEN);
    }
    if (world_view.creaking) {
        x = world_view.creak_x - camx;
        y = world_view.creak_y - camy;
        gfx_dashed_line(x, y, x + 10, y - 14, C_LRED, 1, 1);
        label(x + 11, y - 19, "unsupported", C_LRED);
    }
}

/* The water level, as a section marks it: a triangle, point down, on the surface of the
 * deepest water on the screen, and its depth. Looked for every 8th frame (a look down each
 * column on the screen): pools don't change that fast. */
static void draw_water_level(int camx, int camy)
{
    static int every, depth, wx, wy;
    static unsigned long seen_at;
    char buf[16];
    int x, y, c;

    if ((every++ & 7) == 0 || game_ticks < seen_at)     /* or a new game: forget the last */
        depth = world_water_view(camx, camy, &wx, &wy);
    seen_at = game_ticks;
    if (depth < TILE)
        return;                                 /* a puddle: nothing to say */
    x = wx - camx;
    y = wy - camy;
    c = world_acid_px(wx, wy + 1) ? C_LGREEN : C_LCYAN;    /* acid: light green */
    gfx_line(x - 3, y - 5, x + 3, y - 5, c);
    gfx_line(x - 3, y - 5, x, y - 1, c);
    gfx_line(x + 3, y - 5, x, y - 1, c);
    measure(buf, depth);
    label(x + 5, y - 11, buf, c);
}

/* While the player's head is under water: the breath left, over it, light red in its last
 * two seconds. Always shown, as the aim line is: it's what keeps you alive. */
static void draw_breath(int camx, int camy)
{
    int left = WATER_BREATH - player->under, x, y;

    if (!player->active || player->under == 0)
        return;
    x = UNFIX(player->x) - camx - 8;
    y = UNFIX(BODY_TOP(player)) - camy - 7;
    gfx_text(x - 14, y - 1, "AIR", left < 2 * TICK_HZ ? C_LRED : C_LCYAN);
    gfx_box(x, y, 18, 4, C_WHITE);
    if (left > 0)
        gfx_rect(x + 1, y + 1, left * 16 / WATER_BREATH, 2, left < 2 * TICK_HZ ? C_LRED : C_LCYAN);
}

/* ---- Exploded views ---- */

static const char *part_name(int part)
{
    switch (part) {
    case PART_HEAD:                         return "head";
    case PART_ARM_BACK: case PART_ARM_FRONT: return "arm";
    case PART_LEG_BACK: case PART_LEG_FRONT: return "leg";
    case GIB_GUN:                           return "gun";
    default:                                return "torso";
    }
}

/* The gibs that came off one body, in the order they did, up to max. */
static int parts_of(int serial, const Gib **out, int max)
{
    int i, j, n = 0;
    const Gib *g;

    for (i = 0; i < gib_count() && n < max; i++) {
        g = gib_at(i);
        if (g->owner != serial)
            continue;
        for (j = n; j > 0 && out[j - 1]->num > g->num; j--)   /* insertion sort by number */
            out[j] = out[j - 1];
        out[j] = g;
        n++;
    }
    return n;
}

static void balloon(int x, int y, int num, int c)
{
    char buf[4];

    int_text(buf, num);
    gfx_disc(x, y, 4, C_BLUE);
    gfx_circle(x, y, 4, c);
    gfx_text(x - gfx_text_width(buf) / 2 + 1, y - 2, buf, c);
}

static void draw_view(const View *v, int camx, int camy, int with_list)
{
    const Gib *list[MAX_BALLOONS], *by_x[MAX_BALLOONS], *t;
    int n = parts_of(v->serial, list, MAX_BALLOONS), i, j, top, bx[MAX_BALLOONS], row;
    int x = SCREEN_W - 70, y = 12, h;
    char buf[24];

    if (n == 0)
        return;
    /* Balloons in a row above the highest piece, as callouts are on a drawing: each over
     * its own piece, left to right, pushed apart so that none touch. */
    top = SCREEN_H;
    for (i = 0; i < n; i++) {
        by_x[i] = list[i];
        top = MIN(top, UNFIX(list[i]->y) - camy);
    }
    for (i = 1; i < n; i++)                     /* sort by x */
        for (j = i; j > 0 && by_x[j - 1]->x > by_x[j]->x; j--) {
            t = by_x[j]; by_x[j] = by_x[j - 1]; by_x[j - 1] = t;
        }
    for (i = 0; i < n; i++) {
        bx[i] = UNFIX(by_x[i]->x) - camx;
        if (i > 0 && bx[i] < bx[i - 1] + BALLOON_GAP)
            bx[i] = bx[i - 1] + BALLOON_GAP;
    }
    j = MIN(bx[n - 1], SCREEN_W - 6) - bx[n - 1];   /* off the right: shift them all back */
    row = CLAMP(top - 24, 16, SCREEN_H - 6);
    for (i = 0; i < n; i++) {
        bx[i] = MAX(bx[i] + j, 6);
        gfx_dashed_line(UNFIX(by_x[i]->x) - camx, UNFIX(by_x[i]->y) - camy, bx[i], row + 4,
                        C_LCYAN, 1, 1);
        balloon(bx[i], row, by_x[i]->num, C_WHITE);
        annotate_claim(bx[i] - 5, row - 4, 11, 9);       /* so labels drawn after keep off it */
    }
    if (!with_list)
        return;
    h = 10 + n * 7;
    annotate_claim(x, y, 68, h);
    gfx_rect(x, y, 68, h, C_BLUE);
    gfx_box(x, y, 68, h, C_WHITE);
    gfx_rect(x, y + 8, 68, 1, C_WHITE);
    sprintf(buf, "parts: %s", v->name);
    gfx_text(x + 3, y + 2, buf, C_WHITE);
    for (i = 0; i < n; i++) {
        int_text(buf, list[i]->num);
        gfx_text(x + 3, y + 11 + i * 7, buf, C_YELLOW);
        gfx_text(x + 15, y + 11 + i * 7, part_name(list[i]->part), C_LCYAN);
    }
}

/* What's drawn depends on the detail setting (settings.h): everything; what you play by
 * (the aim and what it's on, tags, warnings, the walker's parts); or the aim line alone. */
void annotate_draw(int camx, int camy)
{
    placed_count = 0;
    draw_breath(camx, camy);
    if (settings.detail == DETAIL_OFF) {
        if (player->active && !player->shielding)
            draw_aim(camx, camy);
        return;
    }
    draw_water_level(camx, camy);
    boss_annotate(camx, camy);                  /* first: it claims its places */
    /* The exploded view first, so the labels after it move out of its way. Only the latest
     * death gets one: several at once is a mess. Switched off for now: in play it was more
     * distracting than fun (see docs/roadmap.md). */
    if (exploded_view && view_count > 0)
        draw_view(&views[view_count - 1], camx, camy, 1);
    draw_world_notes(camx, camy);
    if (settings.detail == DETAIL_FULL)
        draw_dims(camx, camy);
    draw_tags(camx, camy);
    if (player->active && !player->shielding)  /* behind a shield, there's no shooting */
        draw_aim(camx, camy);
}
