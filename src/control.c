/* control.c: levers, buttons, pressure plates, gates and hatches, and the channels between
 * them. See control.h. */
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "body.h"
#include "gib.h"
#include "weapon.h"
#include "sound.h"
#include "control.h"

typedef struct {
    char kind;              /* 'L' lever, 'B' button, 'P' plate, 'G' gate, 'H' hatch, 'T' belt */
    int tx, ty, n;          /* where; n: a button's seconds, a plate's, gate's, hatch's or
                             * belt's tiles */
    int channel, invert;    /* 1 to 26, A to Z (0: none); a device the other way round */
    int rev, rev_invert;    /* a belt: the channel that reverses it (0: none) */
    int dir;                /* a belt: its way in the map, -1 left or 1 right */
    int on;                 /* a lever: thrown; a plate: pressed; a belt: its way now (0 still) */
    int timer;              /* a lever: ticks till it can flip again; a button: ticks still on */
    int open;               /* a gate or hatch: how many of its tiles are open */
    char label[12];         /* written under it on the drawing; empty: none */
} Control;

static Control controls[MAX_CONTROLS];
static int count;
static unsigned long channels;  /* bit c: channel c is on */
static unsigned long clock_;

void controls_forget(void)
{
    count = 0;
}

void control_add(int kind, int tx, int ty, int n, int channel, int invert, const char *label)
{
    Control *c;
    int k;

    if (count >= MAX_CONTROLS || tx <= 0 || ty <= 0 || tx >= MAX_MAP_W - 1 || ty >= MAX_MAP_H - 1)
        return;
    c = &controls[count++];
    c->kind = (char)kind;
    c->tx = tx;
    c->ty = ty;
    c->n = MAX(1, n);
    c->channel = channel;
    c->invert = invert;
    for (k = 0; k < (int)sizeof c->label - 1 && label[k] >= ' '; k++)
        c->label[k] = label[k];
    c->label[k] = 0;
}

void control_reverse(int channel, int invert)
{
    if (count > 0) {
        controls[count - 1].rev = channel;
        controls[count - 1].rev_invert = invert;
    }
}

/* Is a device a gate, a hatch or a belt: worked by a channel, rather than working one? */
static int is_device(int kind)
{
    return kind == 'G' || kind == 'H' || kind == 'T';
}

/* A belt's way, as its channels have it: -1 or 1, or 0 stopped. */
static int belt_way(const Control *c)
{
    if (!control_on(c->channel, c->invert))
        return 0;
    return c->rev != 0 && control_on(c->rev, c->rev_invert) ? -c->dir : c->dir;
}

/* A belt, all its tiles, going way. */
static void set_belt(Control *c, int way)
{
    int k;

    c->on = way;
    for (k = 0; k < c->n; k++)
        world_set_belt(c->tx + k, c->ty, way);
}

int control_on(int channel, int invert)
{
    if (channel == 0)
        return 1;
    return (int)((channels >> channel) & 1) ^ invert;
}

/* A gate's or hatch's tile i (0: the one at (tx, ty)). */
static void gate_tile(const Control *c, int i, int *tx, int *ty)
{
    *tx = c->kind == 'H' ? c->tx + i : c->tx;
    *ty = c->kind == 'H' ? c->ty : c->ty + i;
}

/* Is anything in the way of tile (tx, ty) shutting: a body, or a charge of TNT? */
static int in_the_way(int tx, int ty)
{
    int i, x0 = tx * TILE, y0 = ty * TILE;
    const Body *b;

    for (i = 0; i < MAX_BODIES; i++) {
        b = &bodies[i];
        if (b->active && UNFIX(b->x) + BODY_HW > x0 && UNFIX(b->x) - BODY_HW < x0 + TILE
                && UNFIX(b->y) + BODY_HH > y0 && UNFIX(BODY_TOP(b)) < y0 + TILE)
            return 1;
    }
    return charges_in(x0, y0, x0 + TILE, y0 + TILE);
}

/* Is anything with weight on the plate: a body standing on it, a gib or a charge lying on
 * it? */
static int pressed(const Control *c)
{
    int i, x0 = c->tx * TILE, x1 = (c->tx + c->n) * TILE, top = c->ty * TILE, gx, gy;
    const Body *b;
    const Gib *g;

    for (i = 0; i < MAX_BODIES; i++) {
        b = &bodies[i];
        if (b->active && b->on_ground && UNFIX(b->x) + BODY_HW > x0 && UNFIX(b->x) - BODY_HW < x1
                && ABS(UNFIX(b->y) + BODY_HH - top) <= 2)
            return 1;
    }
    for (i = 0; i < gib_count(); i++) {
        g = gib_at(i);
        gx = UNFIX(g->x);
        gy = UNFIX(g->y);
        if (g->resting && gx >= x0 && gx < x1 && gy >= top - TILE && gy < top)
            return 1;
    }
    return charges_in(x0, top - 4, x1, top);
}

/* The channels, from what the controls are doing now. */
static void work_out_channels(void)
{
    int i;
    const Control *c;

    channels = 0;
    for (i = 0; i < count; i++) {
        c = &controls[i];
        if (c->channel == 0)
            continue;
        if ((c->kind == 'L' && c->on) || (c->kind == 'B' && c->timer > 0) || (c->kind == 'P' && c->on))
            channels |= 1UL << c->channel;
    }
}

void controls_reset(void)
{
    int i, k, tx, ty;
    Control *c;

    clock_ = 0;
    for (i = 0; i < count; i++) {
        c = &controls[i];
        c->on = c->timer = c->open = 0;
        if (c->kind == 'L')
            world_set_tile(c->tx, c->ty, M_LEVER);
        else if (c->kind == 'B')
            world_set_tile(c->tx, c->ty, M_BUTTON);
        else if (c->kind == 'T')                /* its way as the map has it */
            c->dir = world[c->ty][c->tx].mat == M_BELT_LEFT ? -1 : 1;
    }
    work_out_channels();
    for (i = 0; i < count; i++)
        if (controls[i].kind == 'T')
            set_belt(&controls[i], belt_way(&controls[i]));
    for (i = 0; i < count; i++) {               /* gates as their channels have them */
        c = &controls[i];
        if (c->kind != 'G' && c->kind != 'H')
            continue;
        c->open = control_on(c->channel, c->invert) ? c->n : 0;
        for (k = 0; k < c->n; k++) {
            gate_tile(c, k, &tx, &ty);
            world_set_tile(tx, ty, k < c->n - c->open ? M_GATE : M_EMPTY);
        }
    }
}

void control_hit(int tx, int ty)
{
    int i;
    Control *c;

    for (i = 0; i < count; i++) {
        c = &controls[i];
        if (c->tx != tx || c->ty != ty)
            continue;
        if (c->kind == 'L' && c->timer == 0) {
            c->on = !c->on;
            c->timer = CONTROL_REARM;
            world_set_tile(tx, ty, c->on ? M_LEVER_ON : M_LEVER);
            sound_play(SND_HIT_STEEL, tx * TILE + 4, ty * TILE + 4);
        } else if (c->kind == 'B') {
            if (c->timer == 0)
                sound_play(SND_HIT_STEEL, tx * TILE + 4, ty * TILE + 4);
            c->timer = c->n * TICK_HZ;
            world_set_tile(tx, ty, M_BUTTON_ON);
        }
        return;
    }
}

/* A gate or hatch a tile nearer where its channel wants it, every GATE_STEP ticks; shutting,
 * it waits for anything in the way. */
static void move_gate(Control *c)
{
    int want = control_on(c->channel, c->invert), tx, ty;

    if (clock_ % GATE_STEP != 0)
        return;
    if (want && c->open < c->n) {
        c->open++;
        gate_tile(c, c->n - c->open, &tx, &ty);
        world_set_tile(tx, ty, M_EMPTY);
    } else if (!want && c->open > 0) {
        gate_tile(c, c->n - c->open, &tx, &ty);
        if (in_the_way(tx, ty))
            return;
        world_set_tile(tx, ty, M_GATE);
        c->open--;
    } else {
        return;
    }
    if (c->open == 0 || c->open == c->n)
        sound_play(SND_DOOR, tx * TILE + 4, ty * TILE + 4);    /* home */
}

void controls_update(void)
{
    int i;
    Control *c;

    if (count == 0)
        return;
    clock_++;
    for (i = 0; i < count; i++) {
        c = &controls[i];
        switch (c->kind) {
        case 'L':
            if (c->timer > 0)
                c->timer--;
            break;
        case 'B':
            if (c->timer > 0 && --c->timer == 0)
                world_set_tile(c->tx, c->ty, M_BUTTON);
            break;
        case 'P':
            c->on = pressed(c);
            break;
        }
    }
    work_out_channels();
    for (i = 0; i < count; i++) {
        c = &controls[i];
        if (c->kind == 'G' || c->kind == 'H')
            move_gate(c);
        else if (c->kind == 'T' && belt_way(c) != c->on)
            set_belt(c, belt_way(c));           /* only when it changes */
    }
}

/* ---- Drawing ---- */

/* Where a control or device is wired to: the middle of its tile (a plate's middle tile;
 * a gate's top, a hatch's left end), world pixels. */
static void terminal(int kind, int tx, int ty, int n, int *x, int *y)
{
    *x = tx * TILE + TILE / 2 + (kind == 'P' || kind == 'H' || kind == 'T' ? (n / 2) * TILE : 0);
    *y = ty * TILE + (kind == 'P' ? 0 : TILE / 2);
}

/* One straight run of a wire, (x0, y0) to (x1, y1), screen pixels, across or down: only
 * the part of it the drawing needs (gfx.h), its dashes where the whole run would have them.
 * The sheet is drawn again a few lines at a time as water moves (sheet.h), and a wire can
 * run the width of a level: drawn whole, pixel by pixel off the screen, it was a fifth of a
 * frame. */
static void run(int x0, int y0, int x1, int y1)
{
    int a0, a1, lo, hi, step, from, to, phase;

    if (y0 == y1) {                             /* across */
        if (y0 < gfx_need_y0 || y0 >= gfx_need_y1)
            return;
        a0 = x0; a1 = x1; lo = gfx_need_x0; hi = gfx_need_x1 - 1;
    } else {                                    /* down or up */
        if (x0 < gfx_need_x0 || x0 >= gfx_need_x1)
            return;
        a0 = y0; a1 = y1; lo = gfx_need_y0; hi = gfx_need_y1 - 1;
    }
    step = a1 >= a0 ? 1 : -1;
    from = step > 0 ? MAX(a0, lo) : MIN(a0, hi);
    to = step > 0 ? MIN(a1, hi) : MAX(a1, lo);
    if ((to - from) * step < 0)
        return;                                 /* none of it is needed */
    phase = ((from - a0) * step) % 4;           /* dashes of 2, gaps of 2 */
    if (y0 == y1)
        gfx_dashed_line_from(from, y0, to, y0, C_LBLUE, 2, 2, phase);
    else
        gfx_dashed_line_from(x0, from, x0, to, C_LBLUE, 2, 2, phase);
}

/* A wire from a control at (x0, y0) to a device at (x1, y1), world pixels, dashed, as
 * services are drawn: up from the control to a height of its channel's own (so that wires
 * from controls side by side never run along one line), across, and down or up to the
 * device; the channel's letter where it turns. */
static void wire(int x0, int y0, int x1, int y1, int channel, int camx, int camy)
{
    char tag[2];
    int bus = y0 - 4 - 3 * ((channel - 1) % 5);

    x0 -= camx; y0 -= camy; x1 -= camx; y1 -= camy; bus -= camy;
    if (!GFX_NEEDED(MIN(x0, x1) - 8, MIN(MIN(y0, y1), bus) - 8, MAX(x0, x1) + 8, MAX(MAX(y0, y1), bus) + 8))
        return;
    run(x0, y0, x0, bus);
    run(x0, bus, x1, bus);
    run(x1, bus, x1, y1);
    tag[0] = (char)('A' + channel - 1);
    tag[1] = 0;
    gfx_text(x0 + 2, bus - 6, tag, C_LBLUE);
}

/* Where a control's wire leaves it: the top of its tile (a plate: its middle). */
static void wire_start(const Control *c, int *x, int *y)
{
    *x = c->tx * TILE + TILE / 2 + (c->kind == 'P' ? (c->n / 2) * TILE : 0);
    *y = c->ty * TILE;
}

void controls_draw_static(int camx, int camy)
{
    int i, j, x0, y0, x1, y1, w;
    const Control *c, *d;
    const MachineSpec *m;

    for (i = 0; i < count; i++) {
        c = &controls[i];
        if (c->label[0]) {                      /* what it's for, under it (over a plate) */
            w = gfx_text_width(c->label);
            terminal(c->kind, c->tx, c->ty, c->n, &x0, &y0);
            gfx_text(x0 - w / 2 - camx, (c->kind == 'P' ? c->ty * TILE - 30 : c->ty * TILE + TILE + 2) - camy,
                     c->label, C_LCYAN);
        }
        if (c->channel == 0 || is_device(c->kind))
            continue;
        wire_start(c, &x0, &y0);
        for (j = 0; j < count; j++) {           /* to each device on its channel */
            d = &controls[j];
            if (!is_device(d->kind) || (d->channel != c->channel && d->rev != c->channel))
                continue;
            terminal(d->kind, d->tx, d->ty, d->n, &x1, &y1);
            wire(x0, y0, x1, y1, c->channel, camx, camy);
        }
        for (j = 0; j < machine_count; j++) {   /* and each machine */
            m = &machine_specs[j];
            if (m->channel != c->channel)
                continue;
            wire(x0, y0, m->tx * TILE + TILE / 2, m->ty * TILE + TILE / 2, c->channel, camx, camy);
        }
    }
}

void controls_draw(int camx, int camy, int frame)
{
    int i, x, y, w;
    const Control *c;
    char buf[4];

    (void)frame;
    for (i = 0; i < count; i++) {
        c = &controls[i];
        x = c->tx * TILE - camx;
        y = c->ty * TILE - camy;
        if (x < -c->n * TILE - 8 || x > SCREEN_W + 8 || y < -c->n * TILE - 8 || y > SCREEN_H + 8)
            continue;
        switch (c->kind) {
        case 'P':                               /* a plate on the floor: down, pressed */
            w = c->n * TILE;
            gfx_rect(x + 1, y - (c->on ? 1 : 2), w - 2, c->on ? 1 : 2, c->on ? C_YELLOW : C_WHITE);
            break;
        case 'G':                               /* a housing over it, that it slides into */
            gfx_box(x - 1, y - 3, TILE + 2, 3, C_WHITE);
            break;
        case 'H':                               /* and beside a hatch */
            gfx_box(x - 3, y - 1, 3, TILE + 2, C_WHITE);
            break;
        case 'B':                               /* a button's seconds left */
            if (c->timer > 0) {
                buf[0] = (char)('0' + MIN(9, (c->timer + TICK_HZ - 1) / TICK_HZ));
                buf[1] = 0;
                gfx_text(x + 2, y - 7, buf, C_YELLOW);
            }
            break;
        }
    }
}
