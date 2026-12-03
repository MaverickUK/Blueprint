/* machine.c: presses, broken gas pipes and furnaces. See machine.h. */
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "fx.h"
#include "body.h"
#include "sound.h"
#include "machine.h"
#include "control.h"

typedef struct {
    int wait;               /* a press: ticks at the top */
    int warn;               /* of those, the last this many it flashes red */
    int fall;               /* how fast it comes down, fixed px/tick */
    int hold;               /* ticks resting on the floor */
    int rise;               /* how fast it goes back up, fixed px/tick */
    int stagger;            /* ticks each press starts behind the one before */
    int crush;              /* damage to whatever it comes down on */
    int leak_every, leak;   /* a leak: gas let out, every so many ticks */
    int hiss_every;         /* ticks between its hisses */
    int flameout;           /* ticks a leak stops after its gas catches fire at the pipe, so
                             * that the flame goes out rather than burning there for good */
    int tap_every, tap;     /* a tap: water poured in, every so many ticks (hard: poured
                             * slower, the edges of the puddle it makes dry as it spreads) */
} MachineNumbers;

static const MachineNumbers machine_spec = {
    120, 35, FIX(6), 30, FIX(1) / 2, 50, 200,
    6, 45,
    210,
    105,
    2, 120,
};
#define SPEC machine_spec

#define PRESS_W 24          /* the housing and ram: 3 tiles wide, a tile tall */
enum { P_WAIT, P_FALL, P_HOLD, P_RISE };

typedef struct {
    char kind;              /* 'P', 'L', 'F', 'T' or 'D', from its @ line */
    int tx, ty, a;
    int state, timer;
    int pos;                /* a press: how far the ram has come down, fixed point */
    int channel, invert;    /* its channel (control.h): it works only while that's on */
} Machine;

static Machine machines[MAX_MACHINES];
static int count;
static int clock_;

void machines_reset(void)
{
    int i, presses = 0;
    Machine *m;

    count = 0;
    clock_ = 0;
    for (i = 0; i < machine_count; i++) {
        m = &machines[count++];
        memset(m, 0, sizeof *m);
        m->kind = machine_specs[i].kind;
        m->tx = machine_specs[i].tx;
        m->ty = machine_specs[i].ty;
        m->a = machine_specs[i].a;
        m->channel = machine_specs[i].channel;
        m->invert = machine_specs[i].invert;
        if (m->kind == 'P') {               /* out of step with the ones before */
            m->state = P_WAIT;
            m->timer = SPEC.wait + (presses++ * SPEC.stagger) % (SPEC.wait + 60);
        }
    }
}

/* A press's ram, world pixels: its left, top, and how far it can come down. */
static int ram_x(const Machine *m) { return m->tx * TILE; }
static int ram_y(const Machine *m) { return (m->ty + 1) * TILE + UNFIX(m->pos); }
static int ram_travel(const Machine *m) { return FIX((m->a - 1) * TILE); }

static int under_ram(const Body *b, const Machine *m)
{
    int bx = UNFIX(b->x), x = ram_x(m), y = ram_y(m);

    return bx + BODY_HW > x && bx - BODY_HW < x + PRESS_W
        && UNFIX(BODY_TOP(b)) < y + TILE && UNFIX(b->y) + BODY_HH > y;
}

static void press_update(Machine *m)
{
    int i, x = ram_x(m), y;
    Body *b;

    switch (m->state) {
    case P_WAIT:
        if (--m->timer <= 0)
            m->state = P_FALL;
        break;
    case P_FALL:
        m->pos = MIN(m->pos + SPEC.fall, ram_travel(m));
        for (i = 0; i < MAX_BODIES; i++) {  /* whatever it comes down on */
            b = &bodies[i];
            if (b->active && under_ram(b, m))
                body_hit(b, SPEC.crush, b->x, b->y, 0, FIX(2), DMG_BLAST);
        }
        if (m->pos >= ram_travel(m)) {      /* the floor */
            y = ram_y(m) + TILE;
            sound_play(SND_WALKER_STEP, x + PRESS_W / 2, y);
            fx_shake = MAX(fx_shake, 3);
            for (i = 0; i < 10; i++) {
                int rvx = (i & 1 ? -1 : 1) * (96 + rnd(160)), rvy = -rnd(96),
                    rlife = 25 + rnd(20);
                particle_spawn(P_SMOKE, FIX(x + (i & 1 ? -2 : PRESS_W + 2)), FIX(y - 2), rvx,
                               rvy, rlife, 0);
            }
            m->state = P_HOLD;
            m->timer = SPEC.hold;
        }
        break;
    case P_HOLD:
        if (--m->timer <= 0)
            m->state = P_RISE;
        break;
    case P_RISE:
        m->pos = MAX(0, m->pos - SPEC.rise);
        if (m->pos == 0) {
            m->state = P_WAIT;
            m->timer = SPEC.wait;
        }
        break;
    }
    /* Down, it's in the way: whoever walks into it is pushed back out the nearer side. */
    if (m->state != P_WAIT)
        for (i = 0; i < MAX_BODIES; i++) {
            b = &bodies[i];
            if (b->active && under_ram(b, m) && m->state != P_FALL) {
                b->x = FIX(UNFIX(b->x) < x + PRESS_W / 2 ? x - BODY_HW - 1 : x + PRESS_W + BODY_HW + 1);
                b->vx = 0;
            }
        }
}

void machines_update(void)
{
    int i, k;
    Machine *m;

    clock_++;
    for (i = 0; i < count; i++) {
        m = &machines[i];
        if (!control_on(m->channel, m->invert))
            continue;                       /* its valve's shut, or its switch off */
        switch (m->kind) {
        case 'P':
            press_update(m);
            break;
        case 'L':                           /* gas, all the time */
            if (world_fire_px(m->tx * TILE + 4, m->ty * TILE + 4))
                m->timer = SPEC.flameout;   /* lit at the pipe: it flames out */
            if (m->timer > 0) {
                m->timer--;
                break;
            }
            if (clock_ % SPEC.leak_every == 0)
                world_add_gas(m->tx, m->ty, SPEC.leak);
            if (rnd(4) == 0) {
                int rvx = 96 + rnd(96), rvy = rnd_pm(48), rlife = 20 + rnd(20);
                particle_spawn(P_SMOKE, FIX(m->tx * TILE + 6), FIX(m->ty * TILE + 4), rvx, rvy,
                               rlife, C_LGREEN);
            }
            if (clock_ % SPEC.hiss_every == i * 17 % SPEC.hiss_every)
                sound_play(SND_CANISTER, m->tx * TILE + 4, m->ty * TILE + 4);
            break;
        case 'T':                           /* water, all the time */
            if (clock_ % SPEC.tap_every == 0)
                world_add_water(m->tx, m->ty, SPEC.tap);
            break;
        case 'D':                           /* and away */
            world_drain(m->tx, m->ty);
            break;
        case 'F':                           /* fire, all the time */
            for (k = 0; k < 4; k++)
                world_flame(m->tx + (k & 1), m->ty + (k >> 1));
            if (rnd(3) == 0) {
                int rx = FIX(m->tx * TILE + rnd(16)), rvx = rnd_pm(48), rvy = -rnd(160),
                    rlife = 10 + rnd(10);
                particle_spawn(P_FIRE, rx, FIX(m->ty * TILE + 12), rvx, rvy, rlife, 0);
            }
            break;
        }
    }
}

/* ---- Drawing ---- */

static void draw_press(const Machine *m, int cx, int cy, int frame)
{
    int x = ram_x(m) - cx, top = m->ty * TILE - cy, y = ram_y(m) - cy, i, c;
    int warn = m->state == P_WAIT && m->timer < SPEC.warn && (frame & 4);

    /* The housing, hatched as steel, and its label. */
    gfx_box(x, top, PRESS_W, TILE, C_WHITE);
    for (i = 2; i < PRESS_W - 1; i += 4)
        gfx_line(x + i, top + TILE - 2, x + i + 4, top + 1, C_LBLUE);
    gfx_text(x + 2, top - 7, "PRESS", C_LBLUE);
    /* The rods, from the housing to the ram. */
    gfx_line(x + 7, top + TILE, x + 7, y, C_LBLUE);
    gfx_line(x + PRESS_W - 8, top + TILE, x + PRESS_W - 8, y, C_LBLUE);
    /* The ram: hazard stripes along its face; red, about to come down. */
    c = warn ? C_LRED : C_WHITE;
    gfx_rect(x, y, PRESS_W, TILE, C_BLUE);
    gfx_box(x, y, PRESS_W, TILE, c);
    for (i = 0; i < PRESS_W - 2; i += 4)
        gfx_line(x + 1 + i, y + TILE - 2, x + 3 + i, y + TILE - 4, warn ? C_LRED : C_YELLOW);
}

static void draw_leak(const Machine *m, int cx, int cy)
{
    int x = m->tx * TILE - cx, y = m->ty * TILE - cy;

    gfx_line(x - 8, y + 2, x + 4, y + 2, C_WHITE);       /* a pipe, broken off */
    gfx_line(x - 8, y + 6, x + 3, y + 6, C_WHITE);
    gfx_line(x + 4, y + 2, x + 2, y + 4, C_WHITE);
    gfx_line(x + 2, y + 4, x + 3, y + 6, C_WHITE);
    gfx_line(x - 4, y + 1, x - 4, y + 7, C_LBLUE);         /* a flange */
}

static void draw_tap(const Machine *m, int cx, int cy, int frame)
{
    int x = m->tx * TILE - cx, y = m->ty * TILE - cy;

    gfx_line(x + 2, y - 8, x + 2, y + 1, C_WHITE);         /* a pipe down, and its mouth */
    gfx_line(x + 6, y - 8, x + 6, y + 1, C_WHITE);
    gfx_line(x, y - 5, x + 8, y - 5, C_LBLUE);             /* a flange */
    gfx_line(x + 4, y + 2 + (frame & 3), x + 4, y + 7, C_LCYAN);    /* what pours */
}

static void draw_drain(const Machine *m, int cx, int cy)
{
    int x = m->tx * TILE - cx, y = m->ty * TILE - cy + TILE;  /* the floor under it */

    gfx_line(x, y, x + 7, y, C_WHITE);                     /* a grate */
    gfx_line(x + 1, y + 1, x + 1, y + 3, C_WHITE);
    gfx_line(x + 4, y + 1, x + 4, y + 3, C_WHITE);
    gfx_line(x + 7, y + 1, x + 7, y + 3, C_WHITE);
}

static void draw_furnace(const Machine *m, int cx, int cy)
{
    int x = m->tx * TILE - cx, y = m->ty * TILE - cy;

    gfx_box(x - 3, y - 3, 2 * TILE + 6, 2 * TILE + 4, C_WHITE);     /* its mouth */
    gfx_line(x - 1, y + 2 * TILE - 1, x + 2 * TILE, y + 2 * TILE - 1, C_LBLUE);  /* the grate */
    gfx_line(x + 4, y + 2 * TILE - 3, x + 4, y + 2 * TILE - 1, C_LBLUE);
    gfx_line(x + 11, y + 2 * TILE - 3, x + 11, y + 2 * TILE - 1, C_LBLUE);
    gfx_text(x - 2, y - 10, "FURNACE", C_LBLUE);
}

/* A valve, as a piping diagram draws one: two triangles point to point, across the line
 * at (x, y), screen pixels; white open, light red shut. */
static void draw_valve(const Machine *m, int x, int y)
{
    int c = control_on(m->channel, m->invert) ? C_WHITE : C_LRED;

    gfx_line(x - 3, y - 2, x - 3, y + 2, c);
    gfx_line(x + 3, y - 2, x + 3, y + 2, c);
    gfx_line(x - 3, y - 2, x + 3, y + 2, c);
    gfx_line(x - 3, y + 2, x + 3, y - 2, c);
}

void machines_draw(int camx, int camy, int frame)
{
    int i, x, y;
    const Machine *m;

    for (i = 0; i < count; i++) {
        m = &machines[i];
        if (m->channel == 0)
            continue;
        x = m->tx * TILE - camx;
        y = m->ty * TILE - camy;
        switch (m->kind) {                  /* on its pipe, or by it */
        case 'T': draw_valve(m, x + 4, y - 11); break;
        case 'D': draw_valve(m, x + 4, y + TILE + 6); break;
        case 'L': draw_valve(m, x - 10, y + 4); break;
        default:  draw_valve(m, x - 6, y - 6); break;
        }
    }
    for (i = 0; i < count; i++) {
        switch (machines[i].kind) {
        case 'P': draw_press(&machines[i], camx, camy, frame); break;
        case 'L': draw_leak(&machines[i], camx, camy); break;
        case 'F': draw_furnace(&machines[i], camx, camy); break;
        case 'T': draw_tap(&machines[i], camx, camy, frame); break;
        case 'D': draw_drain(&machines[i], camx, camy); break;
        }
    }
}
