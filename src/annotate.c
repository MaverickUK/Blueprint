/* annotate.c: aim lines, tags, dimension lines and exploded views. See annotate.h. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "gib.h"
#include "body.h"
#include "weapon.h"
#include "annotate.h"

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

static void claim(int x, int y, int w, int h)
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
    y = CLAMP(y, 10, SCREEN_H - 7);
    for (tries = 0; tries < 4 && overlaps(x, y, w) && y > 17; tries++)
        y -= 8;
    claim(x, y, w, 7);
    gfx_rect(x - 1, y - 1, w + 1, 7, C_BLUE);
    gfx_text(x, y, s, c);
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
    int weak, i, nearby_count = 0;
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
    if (w->proj == PROJ_GRENADE) {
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
                if (ABS(px - UNFIX(b->x)) <= BODY_HW && ABS(py - UNFIX(b->y)) <= BODY_HH) {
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
        /* Walk along the aim 2 pixels at a time to the first wall or enemy. */
        for (d = 0; d < AIM_REACH && !hit; d += 2) {
            px = mx + player->aim_x * d / 256;
            py = my + player->aim_y * d / 256;
            if (world_solid_px(px, py)) {
                hit = 1;
                break;
            }
            for (i = 0; i < nearby_count; i++) {
                b = nearby[i];
                if (ABS(px - UNFIX(b->x)) <= BODY_HW && ABS(py - UNFIX(b->y)) <= BODY_HH) {
                    hit = 2;
                    break;
                }
            }
        }
        gfx_dashed_line(mx - camx, my - camy, px - camx, py - camy, C_YELLOW, 2, 2);
        if (!hit)
            return;
    }
    ex = px - camx;
    ey = py - camy;
    gfx_line(ex - 2, ey - 2, ex + 2, ey + 2, C_YELLOW);
    gfx_line(ex - 2, ey + 2, ex + 2, ey - 2, C_YELLOW);
    tx = px >> 3;
    ty = py >> 3;
    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return;                                 /* off the map (solid, but nothing to say) */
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

/* ---- How high a jump goes ---- */

static void draw_jump(int camx, int camy)
{
    char buf[8];
    int x = UNFIX(player->x) - camx - 9, feet = UNFIX(player->y) + BODY_HH - camy - 1;
    int h = body_jump_height(player), top = feet - h;

    if (!player->on_ground)
        return;
    gfx_line(x, feet, x, top, C_LCYAN);
    gfx_rect(x - 2, feet, 5, 1, C_LCYAN);
    gfx_rect(x - 2, top, 5, 1, C_LCYAN);
    arrowhead(x, top + 1, -1, C_LCYAN);
    arrowhead(x, feet - 1, 1, C_LCYAN);
    sprintf(buf, "%d", h);
    label(x - 2 - gfx_text_width(buf), feet - h / 2 - 3, buf, C_LCYAN);
}

/* ---- Enemies' tags ---- */

static void draw_tags(int camx, int camy)
{
    int i, sx, sy;
    const Body *b;
    char buf[24];

    for (i = 1; i < MAX_BODIES; i++) {
        b = &bodies[i];
        if (!b->active)
            continue;
        sx = UNFIX(b->x) - camx;
        sy = UNFIX(b->y) - camy;
        if (sx < -10 || sy < -10 || sx > SCREEN_W + 10 || sy > SCREEN_H + 10)
            continue;
        sprintf(buf, "%s %d", kinds[b->kind].name, b->hp);
        gfx_dashed_line(sx + 2, sy - 12, sx + 9, sy - 19, C_LCYAN, 1, 1);
        label(sx + 10, sy - 24, buf, b->hurt ? C_LRED : C_WHITE);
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

    sprintf(buf, "%d", num);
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
        claim(bx[i] - 5, row - 4, 11, 9);       /* so labels drawn after keep off it */
    }
    if (!with_list)
        return;
    h = 10 + n * 7;
    claim(x, y, 68, h);
    gfx_rect(x, y, 68, h, C_BLUE);
    gfx_box(x, y, 68, h, C_WHITE);
    gfx_rect(x, y + 8, 68, 1, C_WHITE);
    sprintf(buf, "parts: %s", v->name);
    gfx_text(x + 3, y + 2, buf, C_WHITE);
    for (i = 0; i < n; i++) {
        sprintf(buf, "%d", list[i]->num);
        gfx_text(x + 3, y + 11 + i * 7, buf, C_YELLOW);
        gfx_text(x + 15, y + 11 + i * 7, part_name(list[i]->part), C_LCYAN);
    }
}

void annotate_draw(int camx, int camy)
{
    placed_count = 0;
    /* The exploded view first, so the labels after it move out of its way. Only the latest
     * death gets one: several at once is a mess. Switched off for now: in play it was more
     * distracting than fun (see docs/roadmap.md). */
    if (exploded_view && view_count > 0)
        draw_view(&views[view_count - 1], camx, camy, 1);
    draw_world_notes(camx, camy);
    draw_tags(camx, camy);
    if (player->active) {
        draw_jump(camx, camy);
        draw_aim(camx, camy);
    }
}
