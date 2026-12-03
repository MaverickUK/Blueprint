/* boss.c: the walker, TW-1. See boss.h.
 *
 * The walker is drawn, and hit, in its own frame: pixels from the middle of the hull's
 * underside, facing left (so the nose is at negative x), the way it was designed in
 * docs/roadmap.md's boss sheets. to_world() turns that frame round when it faces right,
 * tilts it when it falls, and puts it in the level.
 */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "gib.h"
#include "fx.h"
#include "body.h"
#include "weapon.h"
#include "settings.h"
#include "annotate.h"
#include "boss.h"
#include "mission.h"
#include "sound.h"
#include "screen.h"

enum { WP_HULL, WP_FRONT_LEG, WP_REAR_LEG, WP_GUN, WP_POD, WP_VENT, WP_COUNT };
#define LOST(n) (w.lost & (1 << (n)))

typedef struct {
    const char *name;
    int hp;
    int armour;             /* bullets do damage / armour; blasts do it all */
    int lab_x, lab_y;       /* its balloon, from its middle, in the walker's frame */
} WalkerPart;

static const WalkerPart walker_parts[WP_COUNT] = {
    {"HULL",       400, 3,  -6, -26},
    {"FRONT LEG",  240, 3, -20,   4},
    {"REAR LEG",   240, 3,  22,   8},
    {"CHIN GUN",   120, 2, -10,  14},
    {"ROCKET POD", 160, 2, -12, -12},
    {"VENT",        60, 1,  14, -14},
};

typedef struct {
    int speed;              /* walking, fixed px/tick */
    int stride;             /* how far a foot swings either side of its hip, pixels */
    int bone;               /* thigh and shin, each, pixels */
    int stand;              /* the hull's underside above the ground, pixels */
    int step_up;            /* the highest it steps onto; higher is a wall, pixels */
    int sight;              /* pixels it sees you from */
    int keep_near, keep_far;    /* the distance it keeps from you, pixels */
    int burst_every, burst_len, shot_every;     /* the chin gun, ticks */
    int bullet_damage, aim_error;               /* aim_error out of 256 */
    int salvo_every, salvo_gap, salvo_size;     /* the mortar pod, ticks */
    int mortar_damage;
    int vent_open;          /* ticks the vent stays open after a salvo */
    int stomp;              /* damage to whoever a foot comes down on */
    int smash;              /* blast damage a tick to the tiles it walks into */
    int land;               /* blast damage to the tiles it falls on */
} WalkerSpec;

static const WalkerSpec walker_spec = {
    120, 12, 32, 58, 26, 260, 100, 170,
    110, 24, 4, 6, 24,
    300, 16, 3, 80,
    150, 30, 40, 640,
};
#define SPEC walker_spec

typedef struct { int x, y; } Pt;

#define MAX_NOTES 6
static struct { int x, y, ticks, colour; char text[28]; } notes[MAX_NOTES];

static struct {
    int active;
    int x, hy, vy;          /* fixed: the middle of the hull's underside; falling speed */
    int face;               /* -1 left, 1 right */
    int phase;              /* the walk cycle, in 1/256ths of a byte angle */
    int hp[WP_COUNT], hurt[WP_COUNT];
    int lost;               /* 1 << part, for each part shot off */
    int fall;               /* 0 standing .. 256 fallen over, once a leg is gone */
    int fall_tilt;          /* the byte angle it ends up tilted to */
    int landed;             /* it has hit the ground, fallen */
    int aware;              /* ticks it keeps hunting you after it last saw you */
    int clock;
    int salvo, salvo_timer;
    int vent;               /* ticks the vent stays open */
    int skip;               /* a part a direct hit just damaged: the blast after spares it */
    int lift[2];            /* each foot's height off the ground last tick */
    int aim_x, aim_y;       /* the chin gun's, unit vector * 256 */
    int tilt;               /* byte angle */
} w;

/* ---- Where things are ---- */

/* A point in the walker's frame (pixels, facing left) in the world, pixels. */
static Pt to_world(int lx, int ly)
{
    Pt p;
    int mx = lx * -w.face, c = COS(w.tilt), s = SIN(w.tilt);

    p.x = UNFIX(w.x) + (mx * c - ly * s) / 256;
    p.y = UNFIX(w.hy) + (mx * s + ly * c) / 256;
    return p;
}

/* The top of the first solid tile at or below pixel (px, py), in pixels. */
static int ground_below(int px, int py)
{
    int ty;

    for (ty = py >> 3; ty < (py >> 3) + 24; ty++)
        if (world_solid(px >> 3, ty))
            return ty * TILE;
    return py + 24 * TILE;
}

/* The walk cycle's angle for leg i (0 front, 1 rear). */
#define LEG_ANGLE(i) ((w.phase >> 8) + (i) * 128)

/* Where leg i's foot is, and how high it's lifted. */
static Pt foot_calc(int i, Pt hip, int *lift)
{
    Pt f;
    int a = LEG_ANGLE(i), splay;

    *lift = 0;
    if (w.fall > 0) {                           /* fallen: the leg left splays out */
        splay = (i == 0 ? 1 : -1) * w.face * (2 * SPEC.bone - 10) * w.fall / 256;
        f.x = hip.x + splay;
        f.y = ground_below(f.x, hip.y);
        return f;
    }
    f.x = hip.x + w.face * SPEC.stride * SIN(a) / 256;
    *lift = MAX(0, 6 * COS(a) / 256);
    f.y = ground_below(f.x, hip.y) - *lift;
    return f;
}

/* A knee between hip and foot, bent backwards (away from the way it faces). */
static Pt knee_calc(Pt hip, Pt foot)
{
    Pt k;
    int dx = foot.x - hip.x, dy = foot.y - hip.y, d = isqrt(dx * dx + dy * dy), a, h;
    int L = SPEC.bone;

    if (d == 0) {
        k.x = hip.x - w.face * L;
        k.y = hip.y;
        return k;
    }
    if (d > 2 * L - 1) {                        /* out of reach: straight */
        dx = dx * (2 * L - 1) / d;
        dy = dy * (2 * L - 1) / d;
        d = 2 * L - 1;
    }
    a = d / 2;
    h = isqrt(L * L - a * a);
    k.x = hip.x + dx / 2 - dy * h / d * w.face;
    k.y = hip.y + dy / 2 + dx * h / d * w.face;
    return k;
}

/* The pose: the legs and each part's centre, worked out once for each pose and kept. The
 * aim line asks where the walker is every 2 pixels along it, and working out a leg takes a
 * scan for the ground and a square root. The pose changes when the walker moves, turns,
 * tilts or falls, or the ground does. */
static struct {
    int valid, x, hy, phase, fall, tilt, face;
    unsigned version;
    Pt hip[2], knee[2], foot[2];
    int lift[2];
    Pt centre[WP_COUNT];
} pose;

#define LIST_X 4
#define LIST_W 92
#define LIST_H (12 + WP_COUNT * 7)

/* The parts list as last drawn, and what it showed: it only changes when a part is hit,
 * so most frames it's copied back, not written out again. */
static struct {
    int valid, y, pan, lost, hp[WP_COUNT];
    Planes img[GFX_SAVE_WORDS(LIST_W, LIST_H)];
} list_cache;

static void pose_update(void)
{
    int i;

    if (pose.valid && pose.x == w.x && pose.hy == w.hy && pose.phase == w.phase
            && pose.fall == w.fall && pose.tilt == w.tilt && pose.face == w.face
            && pose.version == world_version)
        return;
    for (i = 0; i < 2; i++) {
        pose.hip[i] = to_world(i == 0 ? -6 : 6, 0);
        pose.foot[i] = foot_calc(i, pose.hip[i], &pose.lift[i]);
        pose.knee[i] = knee_calc(pose.hip[i], pose.foot[i]);
    }
    pose.centre[WP_FRONT_LEG] = pose.knee[0];   /* the knee is the middle of a leg */
    pose.centre[WP_REAR_LEG] = pose.knee[1];
    pose.centre[WP_GUN] = to_world(-34, -6);
    pose.centre[WP_POD] = to_world(4, -36);
    pose.centre[WP_VENT] = to_world(31, -17);
    pose.centre[WP_HULL] = to_world(0, -15);
    pose.valid = 1;
    pose.x = w.x; pose.hy = w.hy; pose.phase = w.phase; pose.fall = w.fall;
    pose.tilt = w.tilt; pose.face = w.face; pose.version = world_version;
}

/* Leg i (0 front, 1 rear) as the walker stands now: its foot, and how high it's lifted. */
static Pt foot_of(int i, Pt hip, int *lift)
{
    (void)hip;
    pose_update();
    *lift = pose.lift[i];
    return pose.foot[i];
}

static Pt knee_of(Pt hip, Pt foot)
{
    int i = hip.x == pose.hip[1].x && hip.y == pose.hip[1].y;

    pose_update();
    if (pose.foot[i].x == foot.x && pose.foot[i].y == foot.y && pose.hip[i].x == hip.x && pose.hip[i].y == hip.y)
        return pose.knee[i];
    return knee_calc(hip, foot);                /* not one of its legs: work it out */
}

static Pt part_centre(int n)
{
    pose_update();
    return pose.centre[n];
}

/* The squared distance from (px, py) to the segment a-b. */
static int seg_dist2(int px, int py, Pt a, Pt b)
{
    int dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy, t, ex, ey;

    t = len2 == 0 ? 0 : CLAMP(((px - a.x) * dx + (py - a.y) * dy) * 256 / len2, 0, 256);
    ex = a.x + dx * t / 256 - px;
    ey = a.y + dy * t / 256 - py;
    return ex * ex + ey * ey;
}

/* How far (px, py) is outside part n: 0 inside or on it. */
static int part_dist(int n, int px, int py)
{
    Pt hip, k, f, c;
    int lift, dx, dy, r;

    if (n == WP_FRONT_LEG || n == WP_REAR_LEG) {
        hip = to_world(n == WP_FRONT_LEG ? -6 : 6, 0);
        f = foot_of(n == WP_FRONT_LEG ? 0 : 1, hip, &lift);
        k = knee_of(hip, f);
        r = MIN(seg_dist2(px, py, hip, k), seg_dist2(px, py, k, f));
        return MAX(0, isqrt(r) - 2);
    }
    c = part_centre(n);
    dx = ABS(px - c.x);
    dy = ABS(py - c.y);
    switch (n) {                                /* half sizes, a box round the middle */
    case WP_HULL: dx -= 28; dy -= 15; break;
    case WP_GUN:  dx -= 7;  dy -= 4;  break;
    case WP_POD:  dx -= 12; dy -= 6;  break;
    case WP_VENT: dx -= 3;  dy -= 8;  break;
    }
    dx = MAX(dx, 0);
    dy = MAX(dy, 0);
    return isqrt(dx * dx + dy * dy);
}

/* Within 2 pixels of the bone from a to b: a box round it first, which most points along
 * the aim line are nowhere near, then the distance (squared: no square root). */
static int near_bone(int px, int py, Pt a, Pt b)
{
    if (px < MIN(a.x, b.x) - 3 || px > MAX(a.x, b.x) + 3
            || py < MIN(a.y, b.y) - 3 || py > MAX(a.y, b.y) + 3)
        return 0;
    return seg_dist2(px, py, a, b) < 9;
}

/* Is (px, py) on part n? The same answer as part_dist() == 0, without its square roots:
 * the aim line asks this every 2 pixels. The pose must be up to date (boss_part_at sees
 * to it). */
static int part_inside(int n, int px, int py)
{
    Pt c;
    int i, dx, dy;

    if (n == WP_FRONT_LEG || n == WP_REAR_LEG) {   /* within 2 pixels of a bone */
        i = n == WP_FRONT_LEG ? 0 : 1;
        return near_bone(px, py, pose.hip[i], pose.knee[i])
            || near_bone(px, py, pose.knee[i], pose.foot[i]);
    }
    c = pose.centre[n];
    dx = ABS(px - c.x);
    dy = ABS(py - c.y);
    switch (n) {
    case WP_HULL: return dx <= 28 && dy <= 15;
    case WP_GUN:  return dx <= 7 && dy <= 4;
    case WP_POD:  return dx <= 12 && dy <= 6;
    case WP_VENT: return dx <= 3 && dy <= 8;
    }
    return 0;
}

/* ---- Notes: what the drawing says happened ---- */

static void note(Pt at, const char *s, int colour)
{
    int i, oldest = 0;

    for (i = 0; i < MAX_NOTES; i++) {
        if (notes[i].ticks > 0 && strcmp(notes[i].text, s) == 0) {
            oldest = i;                         /* the same again: just renew it */
            break;
        }
        if (notes[i].ticks < notes[oldest].ticks)
            oldest = i;
    }
    notes[oldest].x = at.x;
    notes[oldest].y = at.y;
    notes[oldest].ticks = 2 * TICK_HZ;
    notes[oldest].colour = colour;
    strncpy(notes[oldest].text, s, sizeof notes[oldest].text - 1);
    notes[oldest].text[sizeof notes[oldest].text - 1] = 0;
}

/* ---- Spawning ---- */

void boss_clear(void)
{
    memset(&w, 0, sizeof w);
    memset(notes, 0, sizeof notes);
}

void boss_spawn(int tx, int ty)
{
    int i;

    boss_clear();
    pose.valid = 0;
    list_cache.valid = 0;
    w.active = 1;
    w.x = FIX(tx * TILE + TILE / 2);
    w.hy = FIX((ty + 1) * TILE - SPEC.stand);
    w.face = -1;
    w.skip = -1;
    w.aim_x = -256;
    for (i = 0; i < WP_COUNT; i++)
        w.hp[i] = walker_parts[i].hp;
}

/* ---- Damage ---- */

static const char *locked(int n)
{
    if (n == WP_HULL && !LOST(WP_VENT))
        return "ARMOURED: VENT FIRST";
    if (n == WP_VENT && w.vent == 0)
        return "VENT SHUT";
    return 0;
}

static void throw_gib(Pt a, Pt b, int thick, int colour, int vx, int vy, int num)
{
    int rvx = vx + rnd_pm(160), rvy = vy - rnd(256), rspin = rnd_pm(40);
    Gib *g = gib_spawn(FIX(a.x + b.x) / 2, FIX(a.y + b.y) / 2, rvx, rvy,
                       angle_of(b.x - a.x, b.y - a.y) * 16, rspin,
                       MAX(4, isqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y))),
                       thick, colour, 6 * TICK_HZ, 0);

    if (g != 0)
        g->num = num;
}

static void die(int vx, int vy);

static void lose(int n, int vx, int vy)
{
    Pt c = part_centre(n), hip, k, f;
    char buf[28];
    int lift, i;

    w.lost |= 1 << n;
    w.hp[n] = 0;
    fx_flash(FIX(c.x), FIX(c.y), 10, 6);
    fx_sparks(FIX(c.x), FIX(c.y), vx / 2, vy / 2, 12, C_YELLOW);
    for (i = 0; i < 8; i++) {
        int rx = FIX(c.x + rnd_pm(6)), ry = FIX(c.y + rnd_pm(6)), rvx = rnd_pm(96),
            rvy = -rnd(128), rlife = 40 + rnd(40);
        particle_spawn(P_SMOKE, rx, ry, rvx, rvy, rlife, 0);
    }
    sprintf(buf, "%s OFF", walker_parts[n].name);
    note(c, buf, C_LRED);
    vx = vx / 3;
    vy = vy / 3 - FIX(2);
    switch (n) {
    case WP_FRONT_LEG:
    case WP_REAR_LEG:
        hip = to_world(n == WP_FRONT_LEG ? -6 : 6, 0);
        f = foot_of(n == WP_FRONT_LEG ? 0 : 1, hip, &lift);
        k = knee_of(hip, f);
        throw_gib(hip, k, 2, C_WHITE, vx, vy, n + 1);
        throw_gib(k, f, 2, C_WHITE, vx, vy, n + 1);
        if (w.fall == 0)                        /* it goes over towards the missing leg */
            w.fall_tilt = (n == WP_FRONT_LEG ? 14 : -14) * w.face;
        break;
    case WP_GUN:
        throw_gib(to_world(-34, -7), to_world(-46, -5), 3, C_YELLOW, vx, vy, n + 1);
        break;
    case WP_POD:
        throw_gib(to_world(-8, -36), to_world(16, -36), 8, C_WHITE, vx, vy, n + 1);
        break;
    case WP_VENT:
        throw_gib(to_world(30, -25), to_world(30, -10), 4, C_WHITE, vx, vy, n + 1);
        note(to_world(0, -40), "HULL OPEN", C_YELLOW);
        break;
    case WP_HULL:
        die(vx, vy);
        break;
    }
}

static void damage(int n, int dmg, int kind, int vx, int vy, int direct)
{
    const char *why = locked(n);
    Pt c = part_centre(n);

    if (w.lost & (1 << n) || !w.active)
        return;
    if (why != 0) {                             /* it glances off */
        if (direct)
            note(c, why, C_LRED);
        fx_sparks(FIX(c.x), FIX(c.y), -vx / 4, -vy / 4, 3, C_WHITE);
        return;
    }
    if (kind == DMG_BULLET)
        dmg = MAX(1, dmg / walker_parts[n].armour);
    w.hp[n] -= dmg;
    w.hurt[n] = 6;
    if (w.hp[n] <= 0)
        lose(n, vx, vy);
}

int boss_box(int *x0, int *y0, int *x1, int *y1)
{
    Pt c;

    if (!w.active)
        return 0;
    c = part_centre(WP_HULL);
    *x0 = c.x - 80;
    *x1 = c.x + 80;
    *y0 = c.y - 40;
    *y1 = c.y + SPEC.stand + 30;
    return 1;
}

int boss_part_at(int px, int py)
{
    int x0, y0, x1, y1;

    if (!boss_box(&x0, &y0, &x1, &y1) || px < x0 || px > x1 || py < y0 || py > y1)
        return -1;                              /* nowhere near: the cheap test first */
    return boss_part_in_box(px, py);
}

int boss_part_in_box(int px, int py)
{
    static const int order[WP_COUNT] = {WP_VENT, WP_GUN, WP_POD, WP_FRONT_LEG, WP_REAR_LEG, WP_HULL};
    int i, n;

    pose_update();
    for (i = 0; i < WP_COUNT; i++) {
        n = order[i];
        if (!LOST(n) && part_inside(n, px, py))
            return n;
    }
    return -1;
}

void boss_hit(int n, int kind, int dmg, int x, int y, int vx, int vy)
{
    switch (kind) {
    case PROJ_BULLET:
        damage(n, dmg, DMG_BULLET, vx, vy, 1);
        fx_sparks(x, y, -vx / 3, -vy / 3, 2, C_YELLOW);
        break;
    case PROJ_LASER:                            /* each tick it's on: (vx, vy) its way */
        damage(n, dmg, DMG_BULLET, 0, 0, 1);
        if (rnd(2) == 0)
            fx_sparks(x - vx * 2, y - vy * 2, -vx * 2, -vy * 2, 1, C_LRED);
        break;
    case PROJ_ROCKET:
    case PROJ_GRENADE:
        damage(n, dmg, DMG_BLAST, vx, vy, 1);
        w.skip = n;                             /* it took the hit in full: not the blast too */
        if (kind == PROJ_ROCKET)
            fx_explode(x - vx, y - vy, 30, dmg, FIX(5), 40);
        else
            fx_explode(x, y, GRENADE_RADIUS, dmg, FIX(4), 32);
        w.skip = -1;
        break;
    default:                                    /* flame: steel doesn't burn */
        {
            int rvx = rnd_pm(64), rvy = -rnd(64);
            particle_spawn(P_SMOKE, x, y, rvx, rvy, 20, 0);
        }
        break;
    }
}

void boss_blast(int x, int y, int radius, int dmg)
{
    int n, d, px = UNFIX(x), py = UNFIX(y);

    if (!w.active)
        return;
    for (n = 0; n < WP_COUNT && w.active; n++) {
        if (LOST(n) || n == w.skip)
            continue;
        d = part_dist(n, px, py);
        if (d < radius)                         /* a near miss does half */
            damage(n, dmg * (radius - d) / radius / 2, DMG_BLAST,
                   FIX(part_centre(n).x) - x, FIX(part_centre(n).y) - y, 0);
    }
}

int boss_alive(void)
{
    return w.active;
}

int boss_status(char *buf)
{
    int i, total = 0;

    if (!w.active)
        return 0;
    for (i = 0; i < WP_COUNT; i++)
        total += w.hp[i];
    sprintf(buf, "walker tile %d,%d hp %d%s%s", UNFIX(w.x) >> 3, (UNFIX(w.hy) + SPEC.stand) >> 3,
            total, w.fall ? " fallen" : "", w.vent ? " VENT OPEN" : "");
    return 1;
}

int boss_label(int n, char *buf)
{
    const char *why = locked(n);

    if (why != 0) {
        sprintf(buf, "%s: %s", walker_parts[n].name, n == WP_HULL ? "ARMOURED" : "SHUT");
        return 1;
    }
    sprintf(buf, "%s %d/%d", walker_parts[n].name, w.hp[n], walker_parts[n].hp);
    return w.hp[n] * 3 <= walker_parts[n].hp;
}

static void die(int vx, int vy)
{
    Pt c = to_world(0, -15);
    int n;

    for (n = 0; n < WP_COUNT; n++)              /* everything still on comes off */
        if (n != WP_HULL && !LOST(n))
            lose(n, vx, vy);
    throw_gib(to_world(-28, -20), to_world(-10, -30), 3, C_WHITE, vx, vy, 1);
    throw_gib(to_world(-10, -30), to_world(24, -30), 3, C_WHITE, vx, vy, 1);
    throw_gib(to_world(28, -22), to_world(28, 0), 3, C_WHITE, vx, vy, 1);
    throw_gib(to_world(-24, 0), to_world(20, 0), 3, C_WHITE, vx, vy, 1);
    w.active = 0;                               /* before the blast, so it can't hit itself */
    stats.kills++;
    fx_explode(FIX(c.x), FIX(c.y), 40, 160, FIX(6), 80);
    fx_shake = MAX(fx_shake, 14);
    note(c, "WALKER TW-1 DOWN", C_LRED);          /* notes outlive the walker */
}

/* ---- Thinking and moving ---- */

static int line_clear(int x0, int y0, int x1, int y1)
{
    int dx = x1 - x0, dy = y1 - y0, n = MAX(ABS(dx), ABS(dy)) / 4, i;

    for (i = 1; i < n; i++)
        if (world_solid_px(x0 + dx * i / n, y0 + dy * i / n))
            return 0;
    return 1;
}

/* Would the hull, at x (fixed), be in anything solid? Smashes what's in the way, and
 * returns 1 if it's still blocked; 2 if what's in the way can't be broken. */
static int blocked(int x, int dir)
{
    int px = UNFIX(x), top = UNFIX(w.hy) - 34, bottom = UNFIX(w.hy) + SPEC.stand - SPEC.step_up;
    int tx, ty, edge = px + dir * 30, hit = 0;

    tx = edge >> 3;
    for (ty = top >> 3; ty <= bottom >> 3; ty++) {
        if (!world_solid(tx, ty))
            continue;
        if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h
                || materials[world[ty][tx].mat].armour == 0)
            return 2;
        world_damage(tx, ty, SPEC.smash, DMG_BLAST, dir * FIX(3), 0);
        hit = 1;
    }
    if (hit && rnd(4) == 0)
        fx_shake = MAX(fx_shake, 2);
    return hit;
}

/* A step forward would walk off an edge it can't step down from. */
static int edge_ahead(int dir)
{
    int px = UNFIX(w.x) + dir * 26, here = UNFIX(w.hy) + SPEC.stand;

    return ground_below(px, UNFIX(w.hy)) > here + SPEC.step_up;
}

static void walk(void)
{
    int dx, want = 0, moved, b;

    if (w.aware > 0 && player->active) {
        dx = UNFIX(player->x - w.x);
        if (ABS(dx) > 16)
            w.face = dx < 0 ? -1 : 1;
        if (ABS(dx) > SPEC.keep_far)
            want = w.face;
        else if (ABS(dx) < SPEC.keep_near)
            want = -w.face;                     /* backs off, still facing you */
    } else {
        want = w.face;                          /* patrols, turning at what stops it */
    }
    if (want == 0)
        return;
    if (edge_ahead(want)) {
        if (w.aware == 0)
            w.face = -w.face;
        return;
    }
    b = blocked(w.x + want * SPEC.speed, want);
    if (b != 0) {
        if (b == 2 && w.aware == 0)
            w.face = -w.face;
        return;
    }
    moved = want * SPEC.speed;
    w.x += moved;
    w.phase += ABS(moved) * 5;                  /* 5 byte angles a pixel */
}

/* The hull's height: standing on the higher of its feet, or falling, or fallen. */
static void settle(void)
{
    Pt hip0 = to_world(-6, 0), hip1 = to_world(6, 0), f0, f1;
    int lift, target, ground, i, tx0, tx1, tx, ty;

    if (w.fall > 0) {
        ground = ground_below(UNFIX(w.x), UNFIX(w.hy) - 4);
        target = FIX(ground - 6);
    } else {
        f0 = foot_of(0, hip0, &lift);
        f1 = foot_of(1, hip1, &lift);
        ground = MIN(ground_below(f0.x, hip0.y - 8), ground_below(f1.x, hip1.y - 8));
        target = FIX(ground - SPEC.stand) - ABS(SIN(w.phase >> 7)) * 2;
    }
    if (w.hy < target - FIX(3)) {               /* falling */
        w.vy = MIN(w.vy + 64, FIX(7));
        w.hy = MIN(w.hy + w.vy, target);
        if (w.hy == target && w.fall > 0 && !w.landed) {
            /* It lands: its weight comes down on what's under it. */
            w.landed = 1;
            ty = ground >> 3;
            tx0 = (UNFIX(w.x) - 28) >> 3;
            tx1 = (UNFIX(w.x) + 28) >> 3;
            for (tx = tx0; tx <= tx1; tx++)
                world_damage(tx, ty, SPEC.land, DMG_BLAST, 0, FIX(4));
            bodies_blast(w.x, FIX(ground), 40, 90, FIX(5));
            fx_shake = MAX(fx_shake, 10);
            for (i = 0; i < 30; i++) {
                int rx = w.x + FIX(rnd_pm(30)), rvx = rnd_pm(400), rvy = -rnd(400),
                    rlife = 40 + rnd(40);
                particle_spawn(P_DEBRIS, rx, FIX(ground - 1), rvx, rvy, rlife, 0);
            }
            note(to_world(0, -36), "LANDED: 9 T ON THE SLAB", C_LRED);
        }
        if (w.hy == target)
            w.vy = 0;
    } else {
        w.vy = 0;
        w.hy += (target - w.hy) / 4;            /* stepping up, or the bob */
    }
}

/* Footsteps: a foot coming down shakes the ground, and whoever is under it. */
static void footsteps(void)
{
    Pt hip, f;
    int i, lift, feet;

    for (i = 0; i < 2; i++) {
        if (LOST(i == 0 ? WP_FRONT_LEG : WP_REAR_LEG))
            continue;
        hip = to_world(i == 0 ? -6 : 6, 0);
        f = foot_of(i, hip, &lift);
        if (w.lift[i] > 0 && lift == 0 && w.fall == 0) {
            fx_shake = MAX(fx_shake, 1);
            sound_play(SND_WALKER_STEP, f.x, f.y);
            particle_spawn(P_SMOKE, FIX(f.x - 4), FIX(f.y - 1), -96, -rnd(64), 25, 0);
            particle_spawn(P_SMOKE, FIX(f.x + 4), FIX(f.y - 1), 96, -rnd(64), 25, 0);
            feet = UNFIX(player->y) + BODY_HH;
            if (player->active && ABS(UNFIX(player->x) - f.x) < 8 && ABS(feet - f.y) < 10)
                body_hit(player, SPEC.stomp, player->x, player->y,
                         w.face * FIX(3), -FIX(2), DMG_BLAST);
        }
        w.lift[i] = lift;
    }
}

/* You can't walk through the hull: it pushes you out to the nearer side. */
static void shove(void)
{
    Pt c = to_world(0, -15);
    int px, py;

    if (!player->active)
        return;
    px = UNFIX(player->x);
    py = UNFIX(player->y);
    if (ABS(px - c.x) < 28 + BODY_HW && ABS(py - c.y) < 15 + BODY_HH) {
        player->x = FIX(c.x + (px < c.x ? -1 : 1) * (29 + BODY_HW));
        player->vx = (px < c.x ? -1 : 1) * FIX(2);
    }
}

static void look(void)
{
    Pt eye = to_world(-20, -18);
    int dx, dy;

    if (w.aware > 0)
        w.aware--;
    if ((w.clock & 7) != 0 || !player->active)
        return;
    dx = UNFIX(player->x) - eye.x;
    dy = UNFIX(SHOULDER_Y(player)) - eye.y;
    if (ABS(dx) < SPEC.sight && ABS(dy) < 140
            && line_clear(eye.x, eye.y, UNFIX(player->x), UNFIX(SHOULDER_Y(player))))
        w.aware = 5 * TICK_HZ;
}

static void shoot(void)
{
    const Weapon *mg = &weapons[W_MACHINEGUN];
    Pt m, pod;
    int dx, dy, ax, ay, t, cycle, vx, vy, tx;

    if (!player->active || w.aware == 0)
        return;
    m = to_world(-34, -6);
    dx = UNFIX(player->x) - m.x;
    dy = UNFIX(SHOULDER_Y(player)) - m.y;
    normalise(dx, dy, &w.aim_x, &w.aim_y);
    if (w.aim_x * -w.face < 0)                  /* it can't aim behind itself */
        w.aim_x = 0;

    /* The chin gun: bursts. */
    cycle = w.clock % SPEC.burst_every;
    if (!LOST(WP_GUN) && cycle < SPEC.burst_len && cycle % SPEC.shot_every == 0
            && line_clear(m.x, m.y, UNFIX(player->x), UNFIX(SHOULDER_Y(player)))) {
        ax = w.aim_x + rnd_pm(SPEC.aim_error);
        ay = w.aim_y + rnd_pm(SPEC.aim_error);
        m = to_world(-46, -5);
        proj_spawn(PROJ_BULLET, TEAM_ENEMY, FIX(m.x), FIX(m.y), ax * mg->speed / 256,
                   ay * mg->speed / 256, mg->life, SPEC.bullet_damage, mg->knock);
        fx_flash(FIX(m.x), FIX(m.y), 3, 2);
    }

    /* The pod: a salvo of mortars, lobbed so they come down on you, and then the vent
     * opens to let the heat out. Without the pod, it still overheats. */
    if (w.clock % SPEC.salvo_every == SPEC.salvo_every / 2) {
        if (!LOST(WP_POD)) {
            w.salvo = SPEC.salvo_size;
            w.salvo_timer = 0;
        } else {
            w.vent = SPEC.vent_open;
            sound_play(SND_WALKER_VENT, to_world(31, -17).x, to_world(31, -17).y);
        }
    }
    if (w.salvo > 0 && --w.salvo_timer <= 0) {
        pod = to_world(4 - 6 * (w.salvo - 1), -41);
        tx = UNFIX(player->x) + rnd_pm(20);
        t = CLAMP(ABS(tx - pod.x) / 3, 35, 70);
        vx = CLAMP(FIX(tx - pod.x) / t, -FIX(5), FIX(5));
        vy = (FIX(UNFIX(player->y) - pod.y) - GRENADE_GRAVITY * t * t / 2) / t;
        vy = MAX(vy, -FIX(6));
        proj_spawn(PROJ_GRENADE, TEAM_ENEMY, FIX(pod.x), FIX(pod.y), vx, vy, t + 40,
                   SPEC.mortar_damage, 0);
        particle_spawn(P_SMOKE, FIX(pod.x), FIX(pod.y), rnd_pm(64), -128, 30, 0);
        sound_play(SND_WALKER_MORTAR, pod.x, pod.y);
        fx_flash(FIX(pod.x), FIX(pod.y), 3, 2);
        w.salvo_timer = SPEC.salvo_gap;
        if (--w.salvo == 0) {
            w.vent = SPEC.vent_open;
            sound_play(SND_WALKER_VENT, to_world(31, -17).x, to_world(31, -17).y);
        }
    }
}

void boss_update(void)
{
    int i;
    Pt v;

    for (i = 0; i < MAX_NOTES; i++)
        if (notes[i].ticks > 0)
            notes[i].ticks--;
    if (!w.active)
        return;
    w.clock++;
    for (i = 0; i < WP_COUNT; i++)
        if (w.hurt[i] > 0)
            w.hurt[i]--;
    if (w.fall_tilt != 0 && w.fall < 256) {     /* going over */
        w.fall = MIN(256, w.fall + 12);
        w.tilt = w.fall_tilt * w.fall / 256;
    }
    look();
    if (w.fall == 0)
        walk();
    settle();
    footsteps();
    shove();
    shoot();
    if (w.vent > 0) {                           /* the heat, out of the open vent */
        w.vent--;
        if (!LOST(WP_VENT)) {
            v = to_world(34, -17);
            {
                int rvx = w.face * -(96 + rnd(128)), rvy = -rnd(128), rlife = 10 + rnd(8);
                particle_spawn(P_FIRE, FIX(v.x), FIX(v.y), rvx, rvy, rlife, 0);
            }
            if (rnd(3) == 0)
                particle_spawn(P_SMOKE, FIX(v.x), FIX(v.y), w.face * -128, -rnd(96), 40, 0);
        }
    }
    if (w.fall > 0 && rnd(3) == 0) {           /* crippled, it smokes */
        v = to_world(rnd_pm(20), -20);
        {
            int rvx = rnd_pm(48), rvy = -rnd(96);
            particle_spawn(P_SMOKE, FIX(v.x), FIX(v.y), rvx, rvy, 50, 0);
        }
    }
}

/* ---- Drawing ---- */

static int cx, cy;                              /* the camera, while drawing */

static void wline(int ax, int ay, int bx, int by, int c)    /* in the walker's frame */
{
    Pt a = to_world(ax, ay), b = to_world(bx, by);

    gfx_line(a.x - cx, a.y - cy, b.x - cx, b.y - cy, c);
}

static void wbox(int x0, int y0, int x1, int y1, int c)
{
    wline(x0, y0, x1, y0, c);
    wline(x1, y0, x1, y1, c);
    wline(x1, y1, x0, y1, c);
    wline(x0, y1, x0, y0, c);
}

/* Diagonal hatching across a box in the walker's frame, as a section is drawn. */
static void whatch(int x0, int y0, int w_, int h, int c)
{
    int k, i0, i1;

    for (k = -h; k < w_; k += 4) {
        i0 = MAX(0, -k);
        i1 = MIN(h - 1, w_ - 1 - k);
        if (i0 <= i1)
            wline(x0 + k + i0, y0 + h - 1 - i0, x0 + k + i1, y0 + h - 1 - i1, c);
    }
}

static int ink(int n, int c)
{
    return w.hurt[n] > 0 ? C_LRED : c;
}

static void draw_leg(int i)
{
    Pt hip = to_world(i == 0 ? -6 : 6, 0), f, k;
    int lift, c = ink(i == 0 ? WP_FRONT_LEG : WP_REAR_LEG, C_WHITE);

    f = foot_of(i, hip, &lift);
    k = knee_of(hip, f);
    hip.x -= cx; hip.y -= cy; k.x -= cx; k.y -= cy; f.x -= cx; f.y -= cy;
    gfx_line(hip.x + 2, hip.y - 2, (k.x + f.x) / 2, (k.y + f.y) / 2, C_LBLUE);  /* the ram */
    gfx_thick_line(hip.x, hip.y, k.x, k.y, 2, c);
    gfx_thick_line(k.x, k.y, f.x, f.y, 2, c);
    gfx_line(f.x - 6, f.y, f.x + 5, f.y, c);
    gfx_circle(k.x, k.y, 2, C_LCYAN);
}

void boss_draw(int camx, int camy, int frame)
{
    int i, c, open;
    Pt a, b;

    (void)frame;
    if (!w.active)
        return;
    cx = camx;
    cy = camy;
    for (i = 1; i >= 0; i--)                    /* the rear leg first, behind */
        if (!LOST(i == 0 ? WP_FRONT_LEG : WP_REAR_LEG))
            draw_leg(i);

    /* The hull: an angular body with a nose, hatched as a section, with its windows. */
    c = ink(WP_HULL, C_WHITE);
    whatch(-18, -26, 40, 22, C_LBLUE);
    wline(-28, -20, -20, -30, c);
    wline(-20, -30, 24, -30, c);
    wline(24, -30, 28, -22, c);
    wline(28, -22, 28, 0, c);
    wline(28, 0, -24, 0, c);
    wline(-24, 0, -28, -8, c);
    wline(-28, -8, -28, -20, c);
    wline(-10, -30, -10, 0, c);
    wline(16, -30, 16, 0, c);
    wline(-26, -18, -14, -18, C_LCYAN);
    wline(-25, -15, -15, -15, C_LCYAN);

    if (!LOST(WP_GUN)) {                        /* the chin gun, aimed at you */
        c = ink(WP_GUN, C_WHITE);
        wbox(-34, -9, -26, -4, c);
        a = to_world(-34, -7);
        b.x = a.x + w.aim_x * 12 / 256;
        b.y = a.y + w.aim_y * 12 / 256;
        gfx_thick_line(a.x - cx, a.y - cy, b.x - cx, b.y - cy, 2, C_YELLOW);
        gfx_line(a.x - cx, a.y + 3 - cy, b.x - cx, b.y + 3 - cy, C_YELLOW);
    }
    if (!LOST(WP_POD)) {                        /* the mortar pod, three tubes */
        c = ink(WP_POD, C_WHITE);
        wbox(-8, -41, 16, -31, c);
        wline(-4, -31, -4, -30, c);
        for (i = 0; i < 3; i++) {
            a = to_world(-3 + i * 6, -36);
            gfx_circle(a.x - cx, a.y - cy, 1, i < w.salvo ? C_LRED : C_YELLOW);
        }
    }
    if (!LOST(WP_VENT)) {                       /* the vent: slats, red and open when hot */
        c = ink(WP_VENT, C_WHITE);
        open = w.vent > 0;
        wbox(28, -25, 33, -10, c);
        for (i = 0; i < 4; i++) {
            if (open)
                wline(29, -22 + i * 4, 34, -24 + i * 4, C_LRED);
            else
                wline(29, -22 + i * 4, 32, -22 + i * 4, C_LBLUE);
        }
    }
}

/* ---- The annotations ---- */

static void balloon(int x, int y, int num, int c)
{
    char buf[4];

    int_text(buf, num);
    gfx_disc(x, y, 4, C_BLUE);
    gfx_circle(x, y, 4, c);
    gfx_text(x - gfx_text_width(buf) / 2 + 1, y - 2, buf, c);
    annotate_claim(x - 5, y - 4, 11, 9);
}

static void parts_list(void)
{
    char buf[12];
    int x = LIST_X, y = gfx_view_top + 3, wd = LIST_W, h = LIST_H, i, ry, c;

    if (list_cache.valid && list_cache.y == y && list_cache.pan == gfx_pan
            && list_cache.lost == w.lost && memcmp(list_cache.hp, w.hp, sizeof w.hp) == 0) {
        gfx_load(x, y, wd, h, list_cache.img);
        annotate_claim(x, y, wd, h);
        return;
    }
    gfx_rect(x, y, wd, h, C_BLUE);
    gfx_box(x, y, wd, h, C_WHITE);
    gfx_text(x + 3, y + 3, "PARTS LIST", C_LBLUE);
    gfx_rect(x + 1, y + 9, wd - 2, 1, C_LBLUE);
    for (i = 0; i < WP_COUNT; i++) {
        ry = y + 11 + i * 7;
        c = LOST(i) ? C_LBLUE : w.hp[i] < walker_parts[i].hp ? C_YELLOW : C_WHITE;
        int_text(buf, i + 1);
        gfx_text(x + 3, ry, buf, c);
        gfx_text(x + 9, ry, walker_parts[i].name, c);
        if (LOST(i))
            strcpy(buf, "--");
        else
            int_text(buf, w.hp[i]);
        gfx_text(x + wd - 3 - gfx_text_width(buf), ry, buf, c);
        if (LOST(i))
            gfx_rect(x + 2, ry + 2, wd - 4, 1, C_LRED);
    }
    annotate_claim(x, y, wd, h);
    gfx_save(x, y, wd, h, list_cache.img);     /* kept, with what it shows */
    list_cache.y = y;
    list_cache.pan = gfx_pan;
    list_cache.lost = w.lost;
    memcpy(list_cache.hp, w.hp, sizeof w.hp);
    list_cache.valid = 1;
}

void boss_annotate(int camx, int camy)
{
    char buf[32];
    int i, total = 0, x, y, top, ground, hgt;
    Pt c, b;

    for (i = 0; i < MAX_NOTES; i++) {
        if (notes[i].ticks <= 0)
            continue;
        x = notes[i].x - camx - gfx_text_width(notes[i].text) / 2;
        y = notes[i].y - camy - 12 - (2 * TICK_HZ - notes[i].ticks) / 8;
        if (x < -60 || x > SCREEN_W || y < gfx_view_top + 1 || y > gfx_view_bottom - 6)
            continue;
        x = CLAMP(x, 1, SCREEN_W - gfx_text_width(notes[i].text) - 1);
        gfx_label(x, y, notes[i].text, notes[i].colour);
    }
    if (!w.active)
        return;
    c = to_world(0, -15);
    if (ABS(c.x - camx - SCREEN_W / 2) > SCREEN_W && w.aware == 0)
        return;                                 /* far off, and quiet */
    if (settings.detail == DETAIL_FULL)
        parts_list();

    /* Each part still on gets a balloon: light blue while it can't be hurt. */
    for (i = 0; i < WP_COUNT; i++) {
        if (LOST(i))
            continue;
        total += w.hp[i];
        c = part_centre(i);
        b.x = c.x + walker_parts[i].lab_x * -w.face - camx;
        b.y = c.y + walker_parts[i].lab_y - camy;
        gfx_dashed_line(c.x - camx, c.y - camy, b.x, b.y, C_LCYAN, 1, 1);
        balloon(b.x, b.y, i + 1, locked(i) ? C_LBLUE : C_LCYAN);
    }

    /* The tag, over the pod. */
    strcpy(buf, "WALKER TW-1 ");
    int_text(buf + 12, total);
    c = to_world(4, -42);
    x = CLAMP(c.x - camx - 10, 1, SCREEN_W - gfx_text_width(buf) - 1);
    y = MAX(c.y - camy - 22, gfx_view_top + 2);
    gfx_dashed_line(x + 10, y + 6, c.x - camx, c.y - camy, C_LCYAN, 1, 1);
    gfx_label(x, y, buf, C_LCYAN);
    annotate_claim(x, y, gfx_text_width(buf), 7);

    /* Standing, its height as a dimension behind it, in the level's units. */
    if (w.fall == 0 && level_info.ruler > 0 && settings.detail == DETAIL_FULL) {
        x = UNFIX(w.x) - w.face * 44 - camx;
        top = to_world(4, -41).y - camy;
        ground = UNFIX(w.hy) + SPEC.stand - camy;
        hgt = (ground - top) * 10 / level_info.ruler;
        gfx_line(x, top, x, ground, C_LCYAN);
        gfx_rect(x - 2, top, 5, 1, C_LCYAN);
        gfx_rect(x - 2, ground, 5, 1, C_LCYAN);
        sprintf(buf, "%d.%d %s", hgt / 10, hgt % 10, level_info.unit);
        y = (top + ground) / 2 - 3;
        gfx_label(x - gfx_text_width(buf) / 2, y, buf, C_LCYAN);
    }
}
