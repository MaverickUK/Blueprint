/* world.c: the tile grid: loading, collision, damage, doors, structural collapse, fire and
 * gas, and drawing it all as a blueprint. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "mission.h"
#include "sound.h"
#include "body.h"
#include "sheet.h"

static int stage_of(const Cell *c);
/* Drawn as a pillar, with what's behind it showing: a frame, or a timber prop. */
#define IS_FRAME(m) ((m) == M_FRAME || (m) == M_PROP)
#include "particle.h"
#include "gib.h"
#include "fx.h"

/* The look is a blueprint: blue paper, materials told apart by their hatching (the pattern,
 * in colour), outlined (detail) on the sides that face air.
 *
 *  name        sym  colour     detail    hp  armour span flags                         hatching */
const Material materials[M_COUNT] = {
    {"empty",    '.', C_BLUE,    C_BLUE,     0,  0,  0, 0,                              {0}},
    {"bedrock",  '#', C_LBLUE,   C_WHITE,    0,  0,  0, MF_SOLID,
        {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55}},      /* dense: solid rock */
    {"steel",    'S', C_LBLUE,   C_WHITE,   30, 16, 12, MF_SOLID,
        {0x88, 0x55, 0x22, 0x55, 0x88, 0x55, 0x22, 0x55}},      /* cross-hatched */
    {"stone",    's', C_LBLUE,   C_WHITE,  120,  4,  6, MF_SOLID,
        {0x00, 0x20, 0x00, 0x02, 0x00, 0x40, 0x00, 0x04}},      /* stippled */
    {"brick",    'B', C_LBLUE,   C_WHITE,   40,  2,  4, MF_SOLID,
        {0x88, 0x11, 0x22, 0x44, 0x88, 0x11, 0x22, 0x44}},      /* diagonal */
    {"wood",     'W', C_LBLUE,   C_WHITE,   24,  1,  3, MF_SOLID | MF_BURNS,
        {0xFF, 0x00, 0x08, 0x00, 0xFF, 0x00, 0x40, 0x00}},      /* planks */
    {"glass",    'G', C_LCYAN,   C_LCYAN,    4,  1,  1, MF_SOLID | MF_PANE | MF_NOEDGE,
        {0x24}},                                                /* double glazed: two panes */
    {"door",     'D', C_YELLOW,  C_YELLOW,  90,  2,  2, MF_SOLID | MF_DOOR,
        {0x00, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x00}},      /* yellow: shoot it */
    {"canister", 'C', C_LGREEN,  C_LGREEN,   6,  1,  1, MF_SOLID | MF_GAS | MF_NOEDGE,
        {0x3C, 0x42, 0x81, 0x99, 0x99, 0x81, 0x42, 0x3C}},      /* a round tank */
    {"pane",     '|', C_LCYAN,   C_LCYAN,    1,  1,  1, MF_SOLID | MF_PANE | MF_NOEDGE,
        {0x10}},                                                /* one thin pane */
    {"thick glass", 'H', C_LCYAN, C_WHITE,  30,  2,  1, MF_SOLID | MF_PANE | MF_NOEDGE,
        {0x38}},                                                /* laminated: three thick */
    {"aluminium", 'A', C_LBLUE,   C_WHITE,   30,  2,  8, MF_SOLID,
        {0xFF, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00}},      /* riveted plate: a seam, rivets */
    {"frame",    'F', C_BLUE,    C_LBLUE,   30,  4,  8, MF_FRAME | MF_NOEDGE,
        {0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24}},      /* a pillar: two lines */
    {"conveyor", '<', C_LBLUE,   C_WHITE,   30,  8, 12, MF_SOLID,
        {0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF}},      /* a belt: its chevrons move */
    {"conveyor", '>', C_LBLUE,   C_WHITE,   30,  8, 12, MF_SOLID,
        {0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF}},
    /* Reinforced concrete: nothing breaks it (no armour, like bedrock), and it spans as far
     * as anything can, so it stands while anything joins it to the ground. Its hatching,
     * as on a drawing: dots, and the little triangles of the stones in it. */
    {"concrete", 'R', C_LBLUE,   C_WHITE,    0,  0, 200, MF_SOLID,
        {0x08, 0x14, 0x00, 0x81, 0x00, 0x20, 0x50, 0x02}},
    /* Powder: fireworks, in their store or laid as a trail. It burns, and when it's broken
     * or burnt out it goes off (MF_BLOWS), setting off what's beside it: a chain. A hazard,
     * so in a colour of its own, as the canisters are; hatched with little stars. */
    {"powder",   '*', C_LMAGENTA, C_LRED,    6,  1,  1, MF_SOLID | MF_BURNS | MF_BLOWS,
        {0x00, 0x22, 0x77, 0x22, 0x00, 0x88, 0xDD, 0x88}},
    /* A timber prop, in a mine: a frame (it holds the roof up, and you pass through it) of
     * wood, so fire takes it, as a blast does. Drawn as a pillar, in the wood's white. */
    {"timber prop", 'I', C_BLUE,  C_WHITE,   24,  1,  3, MF_FRAME | MF_NOEDGE | MF_BURNS,
        {0x24, 0x24, 0x3C, 0x24, 0x24, 0x24, 0x3C, 0x24}},
};

/* Cracks over a damaged tile: past a third gone, then past two thirds. */
static const unsigned char cracks[2][8] = {
    {0x00, 0x04, 0x08, 0x10, 0x18, 0x04, 0x00, 0x00},
    {0x20, 0x24, 0x48, 0x52, 0x29, 0x44, 0x82, 0x01},
};

Cell world[MAX_MAP_H][MAX_MAP_W];
int world_w, world_h;
Spawn spawns[MAX_SPAWNS];
MachineSpec machine_specs[MAX_MACHINES];
int machine_count;
int spawn_count;
LevelInfo level_info;
Caption captions[MAX_CAPTIONS];
int caption_count;
LevelNote level_notes[MAX_LEVEL_NOTES];
int level_note_count;
unsigned char backdrop[MAX_MAP_H][MAX_MAP_W];
unsigned world_version;
int world_gravity = 256;
int world_breaches;
/* Powder that's gone, about to go off (see "Powder", below). */
#define MAX_BLASTS     48
#define POWDER_RADIUS  20
#define POWDER_DAMAGE  40
typedef struct { int tx, ty, ticks; } Blast;
static Blast blasts_due[MAX_BLASTS];
static int blasts_due_count;
static int any_inside;                                  /* the level has back walls at all */
static unsigned char inside[MAX_MAP_H][MAX_MAP_W];     /* 1: inside a building (its back wall
                                                         * shows); WATER: in water */
#define WATER 2
WorldView world_view;

static Cell original[MAX_MAP_H][MAX_MAP_W];         /* the level as loaded */

/* Each material at each damage stage with each combination of outlined sides (EDGE_ bits),
 * made once: a tile is then one copy. 9 x 3 x 16 x 64 bytes, 27 KB. */
static unsigned char tile_gfx[M_COUNT][3][16][64];

/* The part of the map where something is burning or there is gas, in tiles; empty when
 * x1 < x0. world_update only looks in here, so a quiet level costs nothing. */
static int act_x0, act_y0, act_x1, act_y1;

/* The part of the map with conveyor belts on it (empty when x1 < x0), found when the level
 * is reset: belts are drawn every frame (world_draw_overlay), and don't move. */
static int belt_x0, belt_y0, belt_x1, belt_y1;

/* Structural collapse: a tile's been removed since support was last checked; and the tiles
 * creaking, with the ticks left before each falls. */
static int structure_changed;
#define MAX_FALLING 512
static struct { short tx, ty, ticks; } falling[MAX_FALLING];
static int falling_count;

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

/* Glass, as on a section drawing: its panes as fine lines across the opening, with the
 * paper showing either side. Upright in a window (a wall above and below it); flat in a
 * skylight (air above and below, walls either side). Damaged, the lines break up. */
static void make_pane_gfx(int m, int stage, int e, unsigned char *p)
{
    const Material *mat = &materials[m];
    int row, bit, along, across, col;
    int flat = (e & EDGE_UP) && (e & EDGE_DOWN) && !((e & EDGE_LEFT) && (e & EDGE_RIGHT));

    for (row = 0; row < 8; row++)
        for (bit = 0; bit < 8; bit++) {
            across = flat ? row : bit;          /* which line of panes */
            along = flat ? bit : row;           /* how far along it */
            col = (row == 0 && bit == 0) ? C_LBLUE : C_BLUE;
            if ((mat->pattern[0] & (0x80 >> across))
                    && !(stage == 1 && along % 4 == 3) && !(stage == 2 && along % 2 == 1))
                col = (across == 3 || across == 4) && mat->detail != mat->colour
                    ? mat->detail : mat->colour;
            *p++ = (unsigned char)col;
        }
}

static void make_tile_gfx(void)
{
    int m, stage, e, row, bit, edge, col;
    const Material *mat;
    unsigned char *p, mask;


    for (m = 0; m < M_COUNT; m++) {
        mat = &materials[m];
        for (stage = 0; stage < 3; stage++) {
            for (e = 0; e < 16; e++) {
                p = tile_gfx[m][stage][e];
                if (mat->flags & MF_PANE) {
                    make_pane_gfx(m, stage, e, p);
                    continue;
                }
                for (row = 0; row < 8; row++) {
                    for (bit = 0; bit < 8; bit++) {
                        mask = (unsigned char)(0x80 >> bit);
                        col = (row == 0 && bit == 0) ? C_LBLUE : C_BLUE;   /* paper, grid dot */
                        if (mat->pattern[row] & mask)
                            col = mat->colour;
                        if (stage > 0 && (cracks[stage - 1][row] & mask))
                            col = stage == 1 ? C_LCYAN : C_WHITE;
                        edge = ((e & EDGE_UP) && row == 0) || ((e & EDGE_DOWN) && row == 7)
                            || ((e & EDGE_LEFT) && bit == 0) || ((e & EDGE_RIGHT) && bit == 7);
                        if (edge && !(mat->flags & MF_NOEDGE)) {
                            if (stage == 0)
                                col = mat->detail;
                            else if ((row + bit) % 3 != 2)
                                col = C_LCYAN;              /* damaged: a dashed outline */
                        }
                        *p++ = (unsigned char)col;
                    }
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

/* Which sides of tile (tx, ty) face air, and so are outlined. */
static void set_edges(int tx, int ty)
{
    int e = 0;

    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return;
    if (!world_solid(tx, ty - 1)) e |= EDGE_UP;
    if (!world_solid(tx, ty + 1)) e |= EDGE_DOWN;
    if (!world_solid(tx - 1, ty)) e |= EDGE_LEFT;
    if (!world_solid(tx + 1, ty)) e |= EDGE_RIGHT;
    world[ty][tx].edges = (unsigned char)e;
}

static void set_edges_around(int tx, int ty)
{
    sheet_mark(tx, ty);                         /* its look, and its neighbours' outlines */
    set_edges(tx, ty);
    set_edges(tx, ty - 1);
    set_edges(tx, ty + 1);
    set_edges(tx - 1, ty);
    set_edges(tx + 1, ty);
}

/* ---- Structural collapse ----
 *
 * A solid tile needs support, and only reaches so far from it. Bedrock holds everything
 * up, and so does an anchor: anything that wasn't joined to bedrock at all when the level
 * loaded, like a platform in the air, is treated as hung from something.
 *
 * Each solid tile has a reach: how many tiles sideways (or hanging down) it is from
 * something holding it up from below. Resting on a supported tile costs nothing; each step
 * sideways or down costs one. A tile reached sideways or hanging down stands if its reach
 * is within its material's span, so a stone ledge can stick out 6 tiles from its wall,
 * and a wooden one 3; a tile resting on top of a supported one always stands.
 *
 * As built, a level stands: a tile whose reach was already longer than its span when the
 * level loaded (a long bridge, a ceiling on one column) is allowed that much. But such
 * tiles stand together: as soon as one beside them is broken, or one is reached the long way
 * round because something it depended on has gone, all the tiles joined to it that were
 * over their span lose that allowance. Cut a long bridge and the middle falls, not just
 * the cut.
 *
 * When a tile is removed, every reach is worked out again from the bedrock and anchors;
 * tiles too far from support creak for a moment, then fall as blocks that crush what they
 * land on and shatter.
 *
 * Damage is local. A break weakens the structure only within WEAK_RADIUS tiles of it (the
 * *weak zone*): there tiles are held to their span, or their reach as built, and lose the
 * allowance as above. Further away the structure takes up the load: a tile still stands if
 * it's reached no more than DETOUR tiles further round than it was as built. So a hole in
 * a fuselage (a short way round) brings down the panels round it, not the whole aircraft;
 * but a roof that's lost a wall (now reached from the far wall, twice as far) comes down. Tiles that fall don't weaken what's
 * round them; only tiles broken (by a shot, a blast, a falling block landing) do. Breaking
 * glass or a door weakens nothing: glass holds nothing up, and a doorway is made to be
 * open (though what stood only on the door itself still falls).
 *
 * A span in danger: a damaged tile (one beside a break, or reached the long way round
 * since) that's now exactly as far out as it can reach is *stressed*. A body standing on a
 * span with a stressed tile in it is the last straw: the span, between its supports,
 * creaks and falls. As built, nothing is damaged, so nothing is in danger. */

#define NO_REACH 255

/* Does material m bear loads? Solid, or a frame; but not glass: a window holds nothing up,
 * and nothing holds it up but its frame, so it never falls; it can only be broken. */
/* Whether material m bears load: solid or a frame, and not a pane of glass. A table, made
 * by world_reset: the searches for support ask it of every tile they pass. */
static unsigned char bears[M_COUNT];
unsigned char world_solid_mat[M_COUNT];
#define BEARS(m) (bears[m])

/* How far round a break the structure is weakened, in tiles; and how much further than as
 * built the load can go round outside that. */
#define WEAK_RADIUS 6
#define DETOUR      4

static unsigned char reach[MAX_MAP_H][MAX_MAP_W];      /* as worked out last; NO_REACH: none */
static unsigned char built[MAX_MAP_H][MAX_MAP_W];      /* the reach when the level loaded */
static unsigned char damaged[MAX_MAP_H][MAX_MAP_W];    /* something it relied on has broken */
static unsigned char before[MAX_MAP_H][MAX_MAP_W];     /* the reaches before the last check */
static unsigned char weak[MAX_MAP_H][MAX_MAP_W];       /* in the weak zone round a break */
static int any_damaged;
static short queue_x[MAX_MAP_W * MAX_MAP_H], queue_y[MAX_MAP_W * MAX_MAP_H];
static short next_x[MAX_MAP_W * MAX_MAP_H], next_y[MAX_MAP_W * MAX_MAP_H];

/* Where the search for support starts: the bedrock and the anchors, in order along the rows,
 * found by find_seeds when the level is reset. Neither appears later; an anchor can go. */
static short seed_x[MAX_MAP_W * MAX_MAP_H], seed_y[MAX_MAP_W * MAX_MAP_H];
static int seed_count;
/* How many tiles bear load, and how many the last find_reach reached: when they're equal,
 * nothing is out of reach, and check_support need not look for what is. */
static int bearing_count, reached_count;
/* A box round the weak zone (empty when x1 < x0): it only grows, until the level is reset. */
static int weak_x0, weak_y0, weak_x1, weak_y1;

static void find_seeds(void)
{
    int x, y;

    seed_count = 0;
    for (y = 0; y < world_h; y++)
        for (x = 0; x < world_w; x++)
            if (world[y][x].mat == M_BEDROCK || world[y][x].anchor) {
                seed_x[seed_count] = (short)x;
                seed_y[seed_count] = (short)y;
                seed_count++;
            }
}

/* How far tile (x, y) may reach: its span, or its reach as built if that was longer; and
 * DETOUR tiles further outside the weak zone. unlimited: as far as it likes anywhere (to find the
 * level's reach as built). */
static int allowed(int x, int y, int unlimited)
{
    if (unlimited)
        return NO_REACH - 1;
    if (!weak[y][x])                            /* away from any break: the load goes round */
        return MAX(materials[world[y][x].mat].span, built[y][x]) + DETOUR;
    return MAX(materials[world[y][x].mat].span, built[y][x]);
}

/* Works out every solid tile's reach, level by level: first everything at reach 0 (the
 * bedrock and anchors, and whatever rests on them), then 1, and so on. A step up costs
 * nothing, so it joins the level it's on; a step sideways or down goes into the next. */
static void find_reach(int unlimited)
{
    static const int dx[4] = {0, 1, -1, 0}, dy[4] = {-1, 0, 0, 1};    /* up first: free */
    int x, y, i, d, nx, ny, nd, n = 0, n_next, head;

    memset(reach, NO_REACH, sizeof reach);
    reached_count = 0;
    for (i = 0; i < seed_count; i++) {
        x = seed_x[i];
        y = seed_y[i];
        if (world[y][x].mat == M_BEDROCK || world[y][x].anchor) {   /* an anchor can go */
            reach[y][x] = 0;
            reached_count++;
            queue_x[n] = (short)x;
            queue_y[n] = (short)y;
            n++;
        }
    }
    for (d = 0; n > 0 && d < NO_REACH - 1; d++) {
        n_next = 0;
        for (head = 0; head < n; head++) {      /* n grows as free steps up are added */
            x = queue_x[head];
            y = queue_y[head];
            if (reach[y][x] != d)
                continue;                       /* reached more cheaply since */
            for (i = 0; i < 4; i++) {
                nx = x + dx[i];
                ny = y + dy[i];
                if (nx < 0 || ny < 0 || nx >= world_w || ny >= world_h)
                    continue;
                if (!BEARS(world[ny][nx].mat))
                    continue;
                nd = i == 0 ? d : d + 1;        /* resting on top is free, and needs no span */
                if (nd >= reach[ny][nx] || (i != 0 && nd > allowed(nx, ny, unlimited)))
                    continue;
                if (reach[ny][nx] == NO_REACH)
                    reached_count++;
                reach[ny][nx] = (unsigned char)nd;
                if (nd == d) {
                    queue_x[n] = (short)nx;
                    queue_y[n] = (short)ny;
                    n++;
                } else {
                    next_x[n_next] = (short)nx;
                    next_y[n_next] = (short)ny;
                    n_next++;
                }
            }
        }
        memcpy(queue_x, next_x, n_next * sizeof next_x[0]);
        memcpy(queue_y, next_y, n_next * sizeof next_y[0]);
        n = n_next;
    }
}

/* At load: whatever isn't joined to bedrock becomes an anchor, and stays up; then every
 * tile's reach is noted as built. */
static void as_built(void)
{
    int x, y;

    find_seeds();
    find_reach(1);
    for (y = 0; y < world_h; y++)
        for (x = 0; x < world_w; x++)
            if (BEARS(world[y][x].mat) && reach[y][x] == NO_REACH)
                world[y][x].anchor = 1;
    find_seeds();
    find_reach(1);
    memcpy(built, reach, sizeof built);
}

/* Is tile (x, y) standing on its as-built allowance: further from support than its span?
 * Not if it only rests on something that is: a canister on a long bridge is the bridge's
 * problem, not its own. */
static int over_span(int x, int y)
{
    int m = world[y][x].mat;

    if (!BEARS(m) || built[y][x] <= materials[m].span)
        return 0;
    return !(y + 1 < world_h && BEARS(world[y + 1][x].mat)
             && built[y + 1][x] == built[y][x]);
}

/* Takes the as-built allowance away from tile (x, y) and every tile joined to it that's
 * also over its span. */
static void lose_allowance(int x, int y)
{
    static const int dx[4] = {0, 1, -1, 0}, dy[4] = {-1, 0, 0, 1};
    int i, nx, ny, n = 0, head;

    built[y][x] = 0;
    damaged[y][x] = 1;
    any_damaged = 1;
    next_x[n] = (short)x;
    next_y[n] = (short)y;
    n++;
    for (head = 0; head < n; head++)
        for (i = 0; i < 4; i++) {
            nx = next_x[head] + dx[i];
            ny = next_y[head] + dy[i];
            if (nx < 0 || ny < 0 || nx >= world_w || ny >= world_h || !over_span(nx, ny)
                    || !weak[ny][nx])
                continue;                       /* only in the weak zone */
            built[ny][nx] = 0;
            damaged[ny][nx] = 1;
            next_x[n] = (short)nx;
            next_y[n] = (short)ny;
            n++;
        }
}

/* How long a tile creaks before it falls: long enough to get out from under it. */
#define CREAK_TICKS (TICK_HZ * 5 / 2)

/* Tile (x, y) starts to creak: it falls in 2.5 to 3.5 seconds. */
static void start_creak(int x, int y)
{
    Cell *c = &world[y][x];

    if (!BEARS(c->mat) || c->creaking || falling_count >= MAX_FALLING)
        return;
    c->creaking = 1;
    sound_play(SND_CREAK, x * TILE + 4, y * TILE + 4);
    falling[falling_count].tx = (short)x;
    falling[falling_count].ty = (short)y;
    falling[falling_count].ticks = (short)(CREAK_TICKS + rnd(TICK_HZ));
    falling_count++;
}

/* After tiles go: whatever is now out of reach of support starts to creak. */
static void check_support(void)
{
    int x, y, changed, x0, y0, x1, y1;

    memcpy(before, reach, sizeof before);
    world_version++;
    do {                        /* losing an allowance can lengthen other reaches: repeat */
        find_reach(0);
        changed = 0;
        for (y = weak_y0; y <= weak_y1; y++)    /* only weak tiles: only in its box */
            for (x = weak_x0; x <= weak_x1; x++)
                if (weak[y][x] && over_span(x, y) && reach[y][x] != built[y][x]) {
                    lose_allowance(x, y);
                    changed = 1;
                }
    } while (changed);
    /* What's out of reach creaks, wherever it is; what's reached the long way round is
     * damaged, if it's weak. With everything reached, only the weak zone need be looked at. */
    if (reached_count < bearing_count) {
        x0 = y0 = 0;
        x1 = world_w - 1;
        y1 = world_h - 1;
    } else {
        x0 = weak_x0;
        y0 = weak_y0;
        x1 = weak_x1;
        y1 = weak_y1;
    }
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            if (!BEARS(world[y][x].mat))
                continue;
            if (reach[y][x] == NO_REACH)
                start_creak(x, y);
            else if (reach[y][x] != before[y][x] && weak[y][x]) {  /* the long way round now */
                damaged[y][x] = 1;
                any_damaged = 1;
            }
        }
}

/* Does solid tile (x, y) only rest on the one below, at the same reach? */
static int resting(int x, int y)
{
    return y + 1 < world_h && BEARS(world[y + 1][x].mat)
        && reach[y + 1][x] == reach[y][x];
}

int world_stressed(int tx, int ty)
{
    int m;

    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h || !damaged[ty][tx])
        return 0;
    m = world[ty][tx].mat;
    if (!BEARS(m) || reach[ty][tx] == 0 || reach[ty][tx] == NO_REACH
            || resting(tx, ty))
        return 0;
    return reach[ty][tx] >= MAX(materials[m].span, built[ty][tx]);
}

/* Holds something up: solid, and supported, but not where the support comes from. */
static int in_span(int x, int y)
{
    return x >= 0 && x < world_w && BEARS(world[y][x].mat)
        && reach[y][x] != 0 && reach[y][x] != NO_REACH;
}

void world_stand(int px, int py)
{
    int tx = px >> 3, ty = py >> 3, x0, x1, x, danger = 0;

    if (!any_damaged || tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return;
    if (!BEARS(world[ty][tx].mat))
        return;
    while (resting(tx, ty))                     /* down to what bears the weight */
        ty++;
    if (!in_span(tx, ty))
        return;
    for (x0 = tx; in_span(x0 - 1, ty); x0--)    /* the span: as far as its supports */
        ;
    for (x1 = tx; in_span(x1 + 1, ty); x1++)
        ;
    for (x = x0; x <= x1 && !danger; x++)
        danger = world_stressed(x, ty);
    if (danger)
        for (x = x0; x <= x1; x++)
            start_creak(x, ty);
}

/* Marks the weak zone round a break at (tx, ty). */
static void weaken(int tx, int ty)
{
    int x, y;

    int x0 = MAX(0, tx - WEAK_RADIUS), x1 = MIN(world_w - 1, tx + WEAK_RADIUS);
    int y0 = MAX(0, ty - WEAK_RADIUS), y1 = MIN(world_h - 1, ty + WEAK_RADIUS);

    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++)
            weak[y][x] = 1;
    if (weak_x1 < weak_x0) {
        weak_x0 = x0;
        weak_y0 = y0;
        weak_x1 = x1;
        weak_y1 = y1;
    } else {
        weak_x0 = MIN(weak_x0, x0);
        weak_y0 = MIN(weak_y0, y0);
        weak_x1 = MAX(weak_x1, x1);
        weak_y1 = MAX(weak_y1, y1);
    }
}

/* ---- Breaches (@VACUUM) ----
 *
 * A level in space: outside the back walls there's no air. When a tile goes that had air
 * inside (back wall) on one side and vacuum (none) on another, it's a breach: for a few
 * seconds the air rushes out through it, pulling bodies, pieces, grenades and particles
 * towards it (and out, as they keep going), and taking the gas with it. */
#define MAX_BREACHES   8
#define BREACH_TICKS   (3 * TICK_HZ)
#define BREACH_RANGE   224          /* pixels (along and up, added): how far it pulls from */
#define BREACH_PULL    160          /* fixed px/tick/tick, close by, as it opens */
typedef struct { int x, y, ticks; } Breach;
static Breach breaches[MAX_BREACHES];

/* Is tile (x, y) air with air in it (1), vacuum (0), or neither (-1: solid, or the edge)? */
static int air_kind(int x, int y)
{
    if (x < 0 || y < 0 || x >= world_w || y >= world_h || world_solid_mat[world[y][x].mat])
        return -1;
    return inside[y][x] == 1;
}

static void check_breach(int tx, int ty)
{
    static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    int i, k, in = air_kind(tx, ty) == 1, out = air_kind(tx, ty) == 0;
    Breach *b;

    for (i = 0; i < 4; i++) {
        k = air_kind(tx + dx[i], ty + dy[i]);
        in |= k == 1;
        out |= k == 0;
    }
    if (!in || !out)
        return;
    for (i = 0; i < world_breaches; i++)           /* one that's open beside it: kept open */
        if (ABS(breaches[i].x - (tx * TILE + 4)) <= 2 * TILE
                && ABS(breaches[i].y - (ty * TILE + 4)) <= 2 * TILE) {
            breaches[i].ticks = BREACH_TICKS;
            return;
        }
    b = &breaches[world_breaches < MAX_BREACHES ? world_breaches++ : rnd(MAX_BREACHES)];
    b->x = tx * TILE + 4;
    b->y = ty * TILE + 4;
    b->ticks = BREACH_TICKS;
    sound_play(SND_CANISTER, b->x, b->y);           /* the hiss of the air going */
}

int world_suction(int px, int py, int *vx, int *vy)
{
    int i, dx, dy, d, f, pulled = 0;
    const Breach *b;

    for (i = 0; i < world_breaches; i++) {
        b = &breaches[i];
        dx = b->x - px;
        dy = b->y - py;
        d = ABS(dx) + ABS(dy);
        if (d >= BREACH_RANGE)
            continue;
        /* Only what's in the air going out: inside, or at the hole itself. */
        if (d > 2 * TILE && ((unsigned)(px >> 3) >= (unsigned)world_w
                || (unsigned)(py >> 3) >= (unsigned)world_h || inside[py >> 3][px >> 3] != 1))
            continue;
        f = BREACH_PULL * b->ticks / BREACH_TICKS * (BREACH_RANGE - d) / BREACH_RANGE;
        *vx += dx * f / (d + 1);
        *vy += dy * f / (d + 1);
        pulled = 1;
    }
    return pulled;
}

/* Each tick: the breaches weaken, and close; the air going out shows as dust streaming to
 * them, and takes the gas near them. */
static void update_breaches(void)
{
    int i, x, y, tx, ty;
    Breach *b;

    for (i = 0; i < world_breaches; i++) {
        b = &breaches[i];
        if (--b->ticks <= 0) {
            *b = breaches[--world_breaches];
            i--;
            continue;
        }
        if (rnd(BREACH_TICKS) < b->ticks) {
            x = b->x + rnd_pm(BREACH_RANGE / 2);
            y = b->y + rnd_pm(BREACH_RANGE / 3);
            if (!WORLD_SOLID_PX(x, y) && inside[y >> 3][x >> 3] == 1)
                particle_spawn(P_SMOKE, FIX(x), FIX(y), 0, 0, 40 + rnd(30), 0);
        }
        for (ty = MAX(1, (b->y >> 3) - 4); ty <= MIN(world_h - 2, (b->y >> 3) + 4); ty++)
            for (tx = MAX(1, (b->x >> 3) - 6); tx <= MIN(world_w - 2, (b->x >> 3) + 6); tx++)
                if (world[ty][tx].gas > 0)
                    world[ty][tx].gas = (unsigned char)(world[ty][tx].gas / 2);
    }
}

/* Empties a tile, keeping everything that depends on it up to date. */
static void remove_tile(int tx, int ty)
{
    Cell *c = &world[ty][tx];
    int bore = BEARS(c->mat), door = (materials[c->mat].flags & MF_DOOR) != 0;

    c->mat = M_EMPTY;
    c->hp = 0;
    c->creaking = 0;
    c->anchor = 0;
    set_edges_around(tx, ty);
    world_version++;
    if (level_info.vacuum)
        check_breach(tx, ty);
    if (!bore)
        return;                                 /* glass: the structure doesn't notice */
    bearing_count--;
    structure_changed = 1;                      /* what stood on it is worked out again */
    if (door)
        return;                                 /* a doorway is made to be open: nothing's weakened */
    /* Whatever was beside it is damaged now. */
    if (ty > 0) damaged[ty - 1][tx] = 1;
    if (ty < world_h - 1) damaged[ty + 1][tx] = 1;
    if (tx > 0) damaged[ty][tx - 1] = 1;
    if (tx < world_w - 1) damaged[ty][tx + 1] = 1;
    any_damaged = 1;
    /* Breaking into a span (beside tiles standing on their as-built allowance) takes the
     * allowance away. What was resting on top, or hanging below, doesn't count. */
    if (tx > 0 && over_span(tx - 1, ty)) lose_allowance(tx - 1, ty);
    if (tx < world_w - 1 && over_span(tx + 1, ty)) lose_allowance(tx + 1, ty);
}

/* A creaking tile lets go: it becomes a falling block. */
static void let_fall(int tx, int ty)
{
    Cell *c = &world[ty][tx];
    int m = c->mat;
    Gib *g;

    if (!c->creaking || !BEARS(m))
        return;                                 /* already broken some other way */
    remove_tile(tx, ty);
    g = gib_spawn(FIX(tx * TILE + 4), FIX(ty * TILE + 4), rnd_pm(48), 0, 0, rnd_pm(24),
                  0, 8, materials[m].detail, 5 * TICK_HZ, 0);
    if (g != 0)
        g->block = m;
}

void world_shatter(int x, int y, int m, int vx)
{
    int q, tx = UNFIX(x) >> 3, ty = UNFIX(y) >> 3;
    const Material *mat = &materials[m];

    sound_play(SND_COLLAPSE, UNFIX(x), UNFIX(y));

    for (q = 0; q < 4; q++)
        particle_spawn(P_CHUNK, x + FIX((q & 1) * 4 - 2), y + FIX((q >> 1) * 4 - 2),
                       vx / 3 + rnd_pm(320), -128 - rnd(384), 2 * TICK_HZ + rnd(TICK_HZ),
                       (q & 1) ? mat->colour : mat->detail);
    for (q = 0; q < 2; q++)
        particle_spawn(P_SMOKE, x + FIX(rnd_pm(4)), y + FIX(rnd_pm(4)), rnd_pm(64), -rnd(64),
                       30 + rnd(30), 0);
    if (mat->flags & MF_GAS)
        world_add_gas(tx, ty, 255);
}

/* ---- Loading ---- */

/* Copies at most n - 1 characters of src, and ends it. */
static void copy_field(char *dst, const char *src, int n)
{
    strncpy(dst, src, n - 1);
    dst[n - 1] = 0;
}

/* A header line, without its @: a key and a value, such as "SCALE 1:100", into li; and
 * captions, if with_captions. */
static void read_info(char *line, LevelInfo *li, int with_captions)
{
    char *value;

    line[strcspn(line, "\r\n")] = 0;          /* a key alone ("VACUUM") keeps no line end */
    value = line + strcspn(line, " \t");

    if (*value != 0)
        *value++ = 0;
    value += strspn(value, " \t");
    value[strcspn(value, "\r\n")] = 0;
    if (strcmp(line, "TITLE") == 0)
        copy_field(li->title, value, sizeof li->title);
    else if (strcmp(line, "NUMBER") == 0)
        copy_field(li->number, value, sizeof li->number);
    else if (strcmp(line, "SHEET") == 0)
        copy_field(li->sheet, value, sizeof li->sheet);
    else if (strcmp(line, "SCALE") == 0)
        copy_field(li->scale, value, sizeof li->scale);
    else if (strcmp(line, "REV") == 0)
        copy_field(li->rev, value, sizeof li->rev);
    else if (strcmp(line, "DATE") == 0)
        copy_field(li->date, value, sizeof li->date);
    else if ((strcmp(line, "LABEL") == 0 || strcmp(line, "DATUM") == 0)
             && with_captions && caption_count < MAX_CAPTIONS) {         /* "48 42 RECEPTION" */
        Caption *c = &captions[caption_count++];
        c->datum = line[0] == 'D';
        c->tx = atoi(value);
        value += strspn(value, "0123456789");
        value += strspn(value, " \t");
        c->ty = atoi(value);
        value += strspn(value, "0123456789");
        value += strspn(value, " \t");
        copy_field(c->text, value, sizeof c->text);
    } else if (strcmp(line, "NOTE") == 0 && with_captions
               && level_note_count < MAX_LEVEL_NOTES) {
        LevelNote *n = &level_notes[level_note_count++];   /* "4 20 9 31 GLASS|ONE SHOT" */
        n->tx = (int)strtol(value, &value, 10);
        n->ty = (int)strtol(value, &value, 10);
        n->ax = (int)strtol(value, &value, 10);
        n->ay = (int)strtol(value, &value, 10);
        value += strspn(value, " 	");
        copy_field(n->text, value, sizeof n->text);
    } else if (strcmp(line, "WEAPONS") == 0) {
        li->fixed_weapons = strcmp(value, "FIXED") == 0;
    } else if (strcmp(line, "REACH") == 0 || strcmp(line, "ITEM") == 0) {  /* "45 13 THE ROOF" */
        int x = atoi(value), y;
        value += strspn(value, "0123456789");
        value += strspn(value, " \t");
        y = atoi(value);
        value += strspn(value, "0123456789");
        value += strspn(value, " \t");
        if (line[0] == 'R') {
            li->reach_x = x;
            li->reach_y = y;
            copy_field(li->reach, value, sizeof li->reach);
        } else {
            li->item_x = x;
            li->item_y = y;
            copy_field(li->item, value, sizeof li->item);
        }
    } else if ((strcmp(line, "PRESS") == 0 || strcmp(line, "LEAK") == 0
                || strcmp(line, "FURNACE") == 0) && with_captions && machine_count < MAX_MACHINES) {
        MachineSpec *m = &machine_specs[machine_count++];       /* "40 12 3": x, y, then a */
        m->kind = line[0];
        m->tx = (int)strtol(value, &value, 10);
        m->ty = (int)strtol(value, &value, 10);
        m->a = (int)strtol(value, &value, 10);
    } else if (strcmp(line, "CLOCK") == 0) {
        li->clock = atoi(value);
    } else if (strcmp(line, "RULER") == 0) {      /* "12 M": 12 pixels to a metre; */
        li->ruler = atoi(value);                    /* "12 10 CM": 12 pixels to 10 cm */
        value += strspn(value, "0123456789");
        value += strspn(value, " \t");
        li->ruler_units = 1;
        if (*value >= '0' && *value <= '9') {
            li->ruler_units = MAX(1, atoi(value));
            value += strspn(value, "0123456789");
            value += strspn(value, " \t");
        }
        copy_field(li->unit, value, sizeof li->unit);
    } else if (strcmp(line, "GRAVITY") == 0) {
        li->gravity = atoi(value);
    } else if (strcmp(line, "VACUUM") == 0) {
        li->vacuum = 1;
    } else if (strcmp(line, "QUOTA") == 0) {
        li->quota = CLAMP(atoi(value), 1, 100);
    }
}

/* A row of the background layer: ':' is inside a building (its back wall shows), '~' is
 * water (waves), and any other character but '.' is something drawn there (see prop.c),
 * which counts as inside (or in water) if what's to its left is. */
static void read_back(const char *line, int y)
{
    int x, len = (int)strcspn(line, "\r\n");

    if (y >= MAX_MAP_H)
        return;
    for (x = 0; x < len && x < MAX_MAP_W; x++) {
        if (line[x] == ':')
            inside[y][x] = any_inside = 1;
        else if (line[x] == '~')
            inside[y][x] = any_inside = WATER;
        else if (line[x] != '.' && line[x] != ' ') {
            backdrop[y][x] = (unsigned char)line[x];
            inside[y][x] = x > 0 && inside[y][x - 1];
        }
    }
}

int world_peek(const char *path, LevelInfo *li)
{
    FILE *f = fopen(path, "r");
    char line[512];

    if (f == 0)
        return 0;
    memset(li, 0, sizeof *li);
    while (fgets(line, sizeof line, f) != 0) {
        if (line[0] == ';')
            continue;
        if (line[0] != '@' || strncmp(line, "@BACK", 5) == 0)
            break;                              /* the map: the title block's above it */
        read_info(line + 1, li, 0);
    }
    fclose(f);
    return 1;
}

int world_load(const char *path)
{
    FILE *f;
    char line[512];
    int x, y = 0, len, m, back = -1;

    f = fopen(path, "r");
    if (f == 0) {
        printf("Can't open the level %s\n", path);
        return 0;
    }
    memset(original, 0, sizeof original);
    memset(backdrop, 0, sizeof backdrop);
    memset(inside, 0, sizeof inside);
    any_inside = 0;
    world_w = 0;
    spawn_count = 0;
    memset(&level_info, 0, sizeof level_info);
    caption_count = 0;
    level_note_count = 0;
    machine_count = 0;
    while (fgets(line, sizeof line, f) != 0) {
        if (line[0] == ';')                 /* a comment */
            continue;
        if (strncmp(line, "@BACK", 5) == 0) {   /* from here on, the background layer */
            back = 0;
            continue;
        }
        if (line[0] == '@') {               /* the title block */
            read_info(line + 1, &level_info, 1);
            continue;
        }
        if (back >= 0) {
            read_back(line, back++);
            continue;
        }
        if (y >= MAX_MAP_H)                 /* too tall: the rest of the map is ignored */
            continue;
        len = (int)strcspn(line, "\r\n");
        if (len > MAX_MAP_W)
            len = MAX_MAP_W;
        if (len > world_w)
            world_w = len;
        for (x = 0; x < len; x++) {
            char ch = line[x];
            if ((strchr("PgbtT23456+=j", ch) != 0) && spawn_count < MAX_SPAWNS) {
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
    world_gravity = level_info.gravity > 0 ? level_info.gravity * 256 / 100 : 256;
    if (level_info.ruler_units == 0)
        level_info.ruler_units = 1;
    make_tile_gfx();
    world_reset();
    return 1;
}

void world_length(char *buf, int px, int plus)
{
    int tenths;
    const char *sign = plus ? "+" : "";

    if (level_info.ruler <= 0) {
        sprintf(buf, "%s%d", sign, px);
        return;
    }
    tenths = px * level_info.ruler_units * 10 / level_info.ruler;
    if (level_info.ruler_units >= 10)               /* in tens: no tenths worth showing */
        sprintf(buf, "%s%d %s", sign, (tenths + 5) / 10, level_info.unit);
    else
        sprintf(buf, "%s%d.%d %s", sign, tenths / 10, tenths % 10, level_info.unit);
}

void world_reset(void)
{
    int x, y;

    for (x = 0; x < M_COUNT; x++) {
        bears[x] = (unsigned char)((materials[x].flags & (MF_SOLID | MF_FRAME))
                                   && !(materials[x].flags & MF_PANE));
        world_solid_mat[x] = (unsigned char)((materials[x].flags & MF_SOLID) != 0);
    }
    memcpy(world, original, sizeof world);
    bearing_count = 0;
    belt_x0 = belt_y0 = 1;
    belt_x1 = belt_y1 = 0;
    for (y = 0; y < world_h; y++)
        for (x = 0; x < world_w; x++) {
            set_edges(x, y);
            if (BEARS(world[y][x].mat))
                bearing_count++;
            if (world[y][x].mat == M_BELT_LEFT || world[y][x].mat == M_BELT_RIGHT) {
                if (belt_x1 < belt_x0) {
                    belt_x0 = belt_x1 = x;
                    belt_y0 = belt_y1 = y;
                }
                belt_x0 = MIN(belt_x0, x);
                belt_x1 = MAX(belt_x1, x);
                belt_y0 = MIN(belt_y0, y);
                belt_y1 = MAX(belt_y1, y);
            }
        }
    as_built();
    world_version++;
    memset(damaged, 0, sizeof damaged);
    memset(weak, 0, sizeof weak);
    weak_x0 = weak_y0 = 1;
    weak_x1 = weak_y1 = 0;
    any_damaged = 0;
    act_x0 = 1;
    act_x1 = 0;
    structure_changed = 0;
    falling_count = 0;
    world_breaches = 0;
    blasts_due_count = 0;
}

/* ---- Collision ---- */

int world_solid(int tx, int ty)
{
    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return 1;
    return world_solid_mat[world[ty][tx].mat];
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

/* ---- Damage ---- */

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
    sound_play(SND_CANISTER, tx * TILE + 4, ty * TILE + 4);
}

/* The tiles of the same material joined to (tx, ty) (a door, or a pane of glass), found by
 * a flood fill; returns how many. */
#define MAX_DOOR 64
static int joined_tiles(int tx, int ty, int *xs, int *ys)
{
    static unsigned char seen[MAX_MAP_H][MAX_MAP_W];
    int n = 0, head = 0, i, x, y, nx, ny, m = world[ty][tx].mat;
    static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};

    xs[n] = tx; ys[n] = ty; n++;
    seen[ty][tx] = 1;
    while (head < n) {
        x = xs[head]; y = ys[head]; head++;
        for (i = 0; i < 4 && n < MAX_DOOR; i++) {
            nx = x + dx[i]; ny = y + dy[i];
            if (nx < 0 || ny < 0 || nx >= world_w || ny >= world_h || seen[ny][nx])
                continue;
            if (world[ny][nx].mat == m) {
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

    sound_play(SND_DOOR, xs[0] * TILE + 4, ys[0] * TILE + 4);

    for (i = 0; i < n; i++) {
        for (q = 0; q < 4; q++) {
            x = FIX(xs[i] * TILE + (q & 1) * 4 + 2);
            y = FIX(ys[i] * TILE + (q >> 1) * 4 + 2);
            particle_spawn(P_CHUNK, x, y, ivx / 5 + rnd_pm(320), ivy / 5 - 128 - rnd(512),
                           3 * TICK_HZ + rnd(TICK_HZ), (i + q) & 1 ? m->colour : C_WHITE);
        }
        particle_spawn(P_SMOKE, FIX(xs[i] * TILE + rnd(TILE)), FIX(ys[i] * TILE + rnd(TILE)),
                       rnd_pm(64), -rnd(64), 30 + rnd(30), 0);
        remove_tile(xs[i], ys[i]);
    }
}

/* A pane of glass shatters, all of it at once: shards fly the way the hit was going, and
 * fall glittering. */
static void shatter_pane(int n, const int *xs, const int *ys, int dvx, int dvy)
{
    int i, k;

    sound_play(SND_GLASS, xs[0] * TILE + 4, ys[0] * TILE + 4);

    for (i = 0; i < n; i++) {
        for (k = 0; k < 7; k++)
            particle_spawn(P_SPARK, FIX(xs[i] * TILE + rnd(TILE)), FIX(ys[i] * TILE + rnd(TILE)),
                           dvx / 3 + rnd_pm(320), dvy / 3 - rnd(200), 25 + rnd(30),
                           rnd(2) ? C_WHITE : C_LCYAN);
        for (k = 0; k < 2; k++)
            particle_spawn(P_DEBRIS, FIX(xs[i] * TILE + rnd(TILE)), FIX(ys[i] * TILE + rnd(TILE)),
                           dvx / 6 + rnd_pm(256), -rnd(256), 90 + rnd(60), C_LCYAN);
        remove_tile(xs[i], ys[i]);
    }
}

/* (dvx, dvy): which way the pieces go. */
/* ---- Powder (MF_BLOWS) ----
 *
 * A powder tile that's gone goes off a few ticks later: not at once, so a chain runs along
 * a trail at a pace you can see (and run from), and a blast never sets off another inside
 * itself. */
/* (blasts_due, near the top: world_reset empties it) */

static void powder_lit(int tx, int ty)
{
    Blast *b;

    if (blasts_due_count >= MAX_BLASTS)
        return;                                 /* too many at once: this one fizzles */
    b = &blasts_due[blasts_due_count++];
    b->tx = tx;
    b->ty = ty;
    b->ticks = 5 + rnd(10);
}

static void update_blasts(void)
{
    static const unsigned char colours[4] = {C_LRED, C_YELLOW, C_LGREEN, C_LMAGENTA};
    int i, x, y;
    Blast b;

    for (i = 0; i < blasts_due_count; i++) {
        if (--blasts_due[i].ticks > 0)
            continue;
        b = blasts_due[i];
        blasts_due[i--] = blasts_due[--blasts_due_count];
        x = FIX(b.tx * TILE + 4);
        y = FIX(b.ty * TILE + 4);
        fx_explode(x, y, POWDER_RADIUS, POWDER_DAMAGE, FIX(4), 16);
        fx_sparks(x, y, 0, -FIX(2), 6, colours[rnd(4)]);  /* a firework's stars */
        fx_sparks(x, y, 0, -FIX(2), 6, colours[rnd(4)]);
    }
}

static void destroy_tile(int tx, int ty, int dvx, int dvy)
{
    Cell *c = &world[ty][tx];
    int m = c->mat, burning = c->fire, i;

    stats.tiles++;
    if (BEARS(m))
        weaken(tx, ty);                         /* broken, not fallen: it weakens round it */
    debris(tx, ty, 6, dvx, dvy);
    for (i = 0; i < 2; i++)
        particle_spawn(P_SMOKE, FIX(tx * TILE + rnd(TILE)), FIX(ty * TILE + rnd(TILE)),
                       rnd_pm(64), -rnd(64), 30 + rnd(30), 0);
    remove_tile(tx, ty);
    c->fire = burning ? 12 : 0;                 /* a burning tile leaves flames behind */
    if (burning)
        activate(tx, ty);
    if (materials[m].flags & MF_GAS)
        release_gas(tx, ty);
    if (materials[m].flags & MF_BLOWS)
        powder_lit(tx, ty);
}

int world_damage(int tx, int ty, int dmg, int kind, int ivx, int ivy)
{
    Cell *c;
    const Material *m;
    int eff, n, i, k, dvx, dvy;
    int xs[MAX_DOOR], ys[MAX_DOOR];

    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1)
        return 0;                               /* the edge of the world never breaks */
    c = &world[ty][tx];
    m = &materials[c->mat];
    if (!(m->flags & (MF_SOLID | MF_FRAME)) || m->armour == 0)
        return 0;
    if ((m->flags & MF_FRAME) && kind == DMG_BULLET)
        return 0;                               /* bullets go through a frame (fire burns a
                                                 * wooden one, below) */
    if (kind == DMG_FIRE)
        eff = (m->flags & MF_BURNS) ? dmg : 0;  /* fire ignores armour, but only burns wood */
    else
        eff = dmg / m->armour;
    if (eff <= 0)
        return 0;
    /* A bullet chips bits back towards the shooter; a blast throws them on outwards. */
    dvx = kind == DMG_BULLET ? -ivx : ivx;
    dvy = kind == DMG_BULLET ? -ivy : ivy;

    if (m->flags & (MF_DOOR | MF_PANE)) {       /* the whole door, or pane, takes the damage */
        n = joined_tiles(tx, ty, xs, ys);
        if (eff >= c->hp && (m->flags & MF_PANE)) {
            shatter_pane(n, xs, ys, ivx, ivy);   /* shards fly on, the way the hit went */
        } else if (eff >= c->hp) {
            break_door(n, xs, ys, ivx, ivy);
        } else {
            for (i = 0; i < n; i++) {
                k = stage_of(&world[ys[i]][xs[i]]);
                world[ys[i]][xs[i]].hp = (unsigned char)(world[ys[i]][xs[i]].hp - eff);
                if (stage_of(&world[ys[i]][xs[i]]) != k)
                    sheet_mark(xs[i], ys[i]);       /* cracked further: it looks it */
            }
            debris(tx, ty, 1, dvx, dvy);
        }
        return 1;
    }
    if (eff >= c->hp) {
        destroy_tile(tx, ty, dvx, dvy);
    } else {
        k = stage_of(c);
        c->hp = (unsigned char)(c->hp - eff);
        if (stage_of(c) != k)
            sheet_mark(tx, ty);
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
    if (materials[c->mat].flags & (MF_SOLID | MF_BURNS)) {     /* a timber prop burns too */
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

void world_flame(int tx, int ty)
{
    Cell *c;

    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1 || world_solid(tx, ty))
        return;
    c = &world[ty][tx];
    c->fire = (unsigned char)MAX(c->fire, 6);
    activate(tx, ty);
}

int world_belt_px(int px, int py)
{
    int tx = px >> 3, ty = py >> 3;

    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return 0;
    return world[ty][tx].mat == M_BELT_LEFT ? -1 : world[ty][tx].mat == M_BELT_RIGHT ? 1 : 0;
}

int world_gas_px(int px, int py)
{
    int tx = px >> 3, ty = py >> 3;

    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return 0;
    return world[ty][tx].gas;
}

int world_fire_px(int px, int py)
{
    int tx = px >> 3, ty = py >> 3;

    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return 0;
    return world[ty][tx].fire;
}

/* ---- Fire and gas ---- */

static const int nbr_x[4] = {0, -1, 1, 0}, nbr_y[4] = {-1, 0, 0, 1};   /* up first */

static void fire_particle(int tx, int ty)
{
    particle_spawn(P_FIRE, FIX(tx * TILE + rnd(TILE)), FIX(ty * TILE + rnd(TILE)),
                   rnd_pm(48), -64 - rnd(192), 12 + rnd(16), 0);
}

/* A solid tile that's burning: it chars away and lights its neighbours. */
static void burn_solid(int tx, int ty, Cell *c)
{
    int i, k, nx, ny;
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
        k = stage_of(c);
        c->hp--;
        if (stage_of(c) != k)
            sheet_mark(tx, ty);                 /* charred further: it looks it */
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
        sound_play(SND_GAS, tx * TILE + 4, ty * TILE + 4);
        bodies_in_blast(tx * TILE, ty * TILE, TILE, GAS_KILL);     /* in it: no surviving that */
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
        if (!(materials[n->mat].flags & (MF_SOLID | MF_BURNS))) {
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

/* Collapse runs every tick: creaking tiles count down, then fall. */
static void update_collapse(void)
{
    int i = 0;

    if (structure_changed) {
        structure_changed = 0;
        check_support();
    }
    while (i < falling_count) {
        if (--falling[i].ticks > 0) {
            if (rnd(12) == 0)                   /* dust trickles from it */
                particle_spawn(P_DEBRIS, FIX(falling[i].tx * TILE + rnd(TILE)),
                               FIX(falling[i].ty * TILE + TILE), rnd_pm(32), 0, 40, C_LBLUE);
            i++;
            continue;
        }
        let_fall(falling[i].tx, falling[i].ty);
        falling[i] = falling[--falling_count];
    }
}

void world_update(void)
{
    static int phase;
    int x, y, x0, y0, x1, y1, blasts = 3;
    Cell *c;

    update_collapse();
    if (world_breaches > 0)
        update_breaches();
    if (blasts_due_count > 0)
        update_blasts();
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
            if ((materials[c->mat].flags & MF_SOLID)
                    || (c->fire && (materials[c->mat].flags & MF_BURNS))) {
                c->gas = 0;                     /* (a timber prop burning: the gas goes too) */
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

/* ---- Drawing ---- */

/* The paper: blue, a dot every 8 pixels and a dotted line every 40, fixed to the world so
 * they scroll with it. Solid tiles have their grid dot in their own picture. */
/* The first of from, from + 1, ... that is phase more than a multiple of step. */
static int first_from(int from, int phase, int step)
{
    return from + ((phase - from) % step + step) % step;
}

/* The paper: blue, a dot every 8 pixels and a dotted line every 40, where it's needed
 * (gfx.h). Not marked: it's the background (sheet.c draws it with marking off). */
static void draw_paper(int camx, int camy)
{
    int x, y, nx0 = gfx_need_x0, nx1 = gfx_need_x1, ny0 = gfx_need_y0, ny1 = gfx_need_y1;
    int dot_x = first_from(nx0, 8 - (camx & 7), 8), line_x = first_from(nx0, 40 - camx % 40, 40);
    unsigned char *p;

    for (y = ny0; y < ny1; y++)
        memset(gfx_fb + y * SCREEN_W + nx0, C_BLUE, nx1 - nx0);
    for (y = first_from(ny0, 8 - (camy & 7), 8); y < ny1; y += 8) {
        p = gfx_fb + y * SCREEN_W;
        for (x = dot_x; x < nx1; x += 8)
            p[x] = C_LBLUE;
    }
    for (x = line_x; x < nx1; x += 40)
        for (y = first_from(ny0, camy & 1, 2); y < ny1; y += 2)
            gfx_fb[y * SCREEN_W + x] = C_LBLUE;
}

/* The tiles the camera at (camx, camy) sees that are needed (gfx.h), with a tile round
 * them for what spills over its tile: columns *tx_a to *tx_b, rows *ty_a to *ty_b. */
static void needed_tiles(int camx, int camy, int *tx_a, int *tx_b, int *ty_a, int *ty_b)
{
    int tx0 = camx >> 3, ty0 = camy >> 3;

    *tx_a = MAX(MAX(tx0, 0), tx0 + (gfx_need_x0 + (camx & 7)) / TILE - 1);
    *tx_b = MIN(MIN(tx0 + SCREEN_W / TILE, world_w - 1), tx0 + (gfx_need_x1 - 1 + (camx & 7)) / TILE + 1);
    *ty_a = MAX(MAX(ty0, 0), ty0 + (gfx_need_y0 + (camy & 7)) / TILE - 1);
    *ty_b = MIN(MIN(ty0 + SCREEN_H / TILE, world_h - 1), ty0 + (gfx_need_y1 - 1 + (camy & 7)) / TILE + 1);
}

/* A 4x4 ordered dither: gas is drawn as a scatter of dots, denser where there's more. */
static const unsigned char bayer[4][4] = {
    {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}
};

/* Gas: dots, plus contour lines where it crosses 24 and 96, as on a weather map. */
static void draw_gas(int tx, int ty, int sx, int sy, int gas, int frame)
{
    static const int levels[2] = {24, 96};
    int i, j, k, th, level = MIN(gas / 12 + 1, 8), shift = frame >> 3;

    for (j = 0; j < 8; j += 2)
        for (i = 0; i < 8; i += 2)
            if (bayer[(sy + j + shift) & 3][(sx + i) & 3] < level)
                gfx_pixel(sx + i, sy + j, C_LGREEN);
    for (k = 0; k < 2; k++) {
        th = levels[k];
        if (gas < th)
            continue;
        if (world[ty - 1][tx].gas < th && !world_solid(tx, ty - 1))
            for (i = 0; i < 8; i += 2) gfx_pixel(sx + i, sy, C_LGREEN);
        if (world[ty + 1][tx].gas < th && !world_solid(tx, ty + 1))
            for (i = 0; i < 8; i += 2) gfx_pixel(sx + i, sy + 7, C_LGREEN);
        if (world[ty][tx - 1].gas < th && !world_solid(tx - 1, ty))
            for (i = 0; i < 8; i += 2) gfx_pixel(sx, sy + i, C_LGREEN);
        if (world[ty][tx + 1].gas < th && !world_solid(tx + 1, ty))
            for (i = 0; i < 8; i += 2) gfx_pixel(sx + 7, sy + i, C_LGREEN);
    }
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

/* A creaking tile: shaking, outlined in red dashes. */
static void draw_creak(int sx, int sy)
{
    int i;

    for (i = 0; i < 8; i += 2) {
        gfx_pixel(sx + i, sy, C_LRED);
        gfx_pixel(sx + i + 1, sy + 7, C_LRED);
        gfx_pixel(sx, sy + i + 1, C_LRED);
        gfx_pixel(sx + 7, sy + i, C_LRED);
    }
}

void world_draw_paper(int camx, int camy)
{
    int tx, ty, tx0 = camx >> 3, ty0 = camy >> 3, sx, sy, tx_a, tx_b, ty_a, ty_b;
    int ox = -(camx & 7), oy = -(camy & 7);
    unsigned char *p;

    draw_paper(camx, camy);
    if (!any_inside)
        return;
    needed_tiles(camx, camy, &tx_a, &tx_b, &ty_a, &ty_b);
    /* The back wall is the paper with a dot every 4 pixels rather than 8: three more dots
     * a tile, written straight in (a whole tile copied over the paper cost a 386 dearly). */
    for (ty = ty_a; ty <= ty_b; ty++) {
        sy = oy + (ty - ty0) * TILE;
        for (tx = tx_a; tx <= tx_b; tx++) {
            if (!inside[ty][tx] || (world[ty][tx].mat != M_EMPTY && !IS_FRAME(world[ty][tx].mat)))
                continue;
            sx = ox + (tx - tx0) * TILE;
            if (inside[ty][tx] == WATER) {          /* a little wave, every other one along */
                sx += (ty & 1) * 4 - 2;
                gfx_pixel(sx + 1, sy + 4, C_LBLUE);
                gfx_pixel(sx + 2, sy + 3, C_LBLUE);
                gfx_pixel(sx + 3, sy + 3, C_LBLUE);
                gfx_pixel(sx + 4, sy + 4, C_LBLUE);
                gfx_pixel(sx + 5, sy + 5, C_LBLUE);
                continue;
            }
            if (sx >= 0 && sy >= 0 && sx + 4 < SCREEN_W && sy + 4 < SCREEN_H) {
                p = gfx_fb + sy * SCREEN_W + sx;
                p[4] = p[4 * SCREEN_W] = p[4 * SCREEN_W + 4] = C_LBLUE;
            } else {
                gfx_pixel(sx + 4, sy, C_LBLUE);
                gfx_pixel(sx, sy + 4, C_LBLUE);
                gfx_pixel(sx + 4, sy + 4, C_LBLUE);
            }
        }
    }
}

/* A conveyor belt: a chevron moving along it, the way it carries, a pixel every 4 ticks
 * (drawn from the tick count, so it's only for show). */
static void draw_belt(int sx, int sy, int dir, int frame)
{
    int x = (frame / 4 * dir) & 7, y;

    for (y = 2; y <= 5; y++)
        gfx_pixel(sx + ((x + (y < 4 ? y - 2 : 5 - y) * dir) & 7), sy + y, C_LCYAN);
}

/* A frame: a pillar, two lines down its tile; light red and shaking if it's creaking.
 * Only its own pixels: what's behind shows between them. */
/* A frame, or a timber prop (white, wedged), as a pillar over what's behind it. */
static void draw_frame(int sx, int sy, int creaking, int prop)
{
    int c = creaking ? C_LRED : prop ? C_WHITE : C_LBLUE;

    if (creaking)
        sx += vrnd_pm(1);
    gfx_rect(sx + 2, sy, 1, TILE, c);
    gfx_rect(sx + 5, sy, 1, TILE, c);
    if (prop)
        gfx_rect(sx + 2, sy + 3, 4, 1, c);
}

/* A solid tile's damage stage: 0 whole, 1 cracked, 2 badly. Cracks are part of its look. */
static int stage_of(const Cell *c)
{
    int k;

    if (materials[c->mat].armour == 0)
        return 0;
    k = c->hp * 3 / materials[c->mat].hp;
    return k >= 2 ? 0 : k == 1 ? 1 : 2;
}

int world_tile_opaque(int tx, int ty)
{
    int m;

    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return 0;
    m = world[ty][tx].mat;
    return m != M_EMPTY && !IS_FRAME(m);
}

void world_draw_tiles(int camx, int camy)
{
    int tx, ty, tx0 = camx >> 3, ty0 = camy >> 3, sx, sy, tx_a, tx_b, ty_a, ty_b;
    int ox = -(camx & 7), oy = -(camy & 7);
    const Cell *c;

    /* Empty tiles aren't drawn: the paper is already there. */
    needed_tiles(camx, camy, &tx_a, &tx_b, &ty_a, &ty_b);
    for (ty = ty_a; ty <= ty_b; ty++) {
        sy = oy + (ty - ty0) * TILE;
        for (tx = tx_a; tx <= tx_b; tx++) {
            sx = ox + (tx - tx0) * TILE;
            c = &world[ty][tx];
            if (IS_FRAME(c->mat))                   /* a pillar, over what's behind */
                draw_frame(sx, sy, 0, c->mat == M_PROP);
            else if (c->mat != M_EMPTY)
                gfx_tile(sx, sy, tile_gfx[c->mat][stage_of(c)][c->edges]);
        }
    }
}

/* Grows the rectangle *x0..*x1, *y0..*y1 (empty when *x1 < *x0) to take in x0..x1, y0..y1. */
static void take_in(int *rx0, int *ry0, int *rx1, int *ry1, int x0, int y0, int x1, int y1)
{
    if (x1 < x0)
        return;
    if (*rx1 < *rx0) {
        *rx0 = x0;
        *ry0 = y0;
        *rx1 = x1;
        *ry1 = y1;
        return;
    }
    *rx0 = MIN(*rx0, x0);
    *ry0 = MIN(*ry0, y0);
    *rx1 = MAX(*rx1, x1);
    *ry1 = MAX(*ry1, y1);
}

void world_draw_overlay(int camx, int camy, int frame)
{
    int tx, ty, tx0 = camx >> 3, ty0 = camy >> 3, sx, sy, i;
    int ox = -(camx & 7), oy = -(camy & 7), x0 = 1, y0 = 1, x1 = 0, y1 = 0;
    const Cell *c;

    world_view.gas = 0;
    world_view.creaking = 0;
    /* Only where there can be something to draw: fire and gas are all in the active part
     * (world_update), the creaking tiles are listed, and belts don't move. A quiet screen
     * looks at no tiles at all, rather than a thousand. In the same order as before: the
     * first creaking tile found is the one that's labelled. */
    take_in(&x0, &y0, &x1, &y1, act_x0, act_y0, act_x1, act_y1);
    take_in(&x0, &y0, &x1, &y1, belt_x0, belt_y0, belt_x1, belt_y1);
    for (i = 0; i < falling_count; i++)
        take_in(&x0, &y0, &x1, &y1, falling[i].tx, falling[i].ty, falling[i].tx, falling[i].ty);
    if (x1 < x0)
        return;
    for (ty = MAX(MAX(ty0, 0), y0); ty <= MIN(ty0 + SCREEN_H / TILE, y1) && ty < world_h; ty++) {
        sy = oy + (ty - ty0) * TILE;
        for (tx = MAX(MAX(tx0, 0), x0); tx <= MIN(tx0 + SCREEN_W / TILE, x1) && tx < world_w; tx++) {
            sx = ox + (tx - tx0) * TILE;
            c = &world[ty][tx];
            if (IS_FRAME(c->mat)) {
                if (c->creaking)
                    draw_frame(sx, sy, 1, c->mat == M_PROP);
                if (c->fire)
                    draw_flames(sx, sy);
                continue;
            }
            if (c->mat != M_EMPTY) {
                if (c->creaking) {                  /* shaking, outlined in red */
                    sx += vrnd_pm(1);
                    gfx_tile(sx, sy, tile_gfx[c->mat][stage_of(c)][c->edges]);
                    draw_creak(sx, sy);
                    if (!world_view.creaking) {
                        world_view.creaking = 1;
                        world_view.creak_x = tx * TILE + 4;
                        world_view.creak_y = ty * TILE + 4;
                    }
                }
                if (c->mat == M_BELT_LEFT || c->mat == M_BELT_RIGHT)
                    draw_belt(sx, sy, c->mat == M_BELT_LEFT ? -1 : 1, frame);
                if (c->fire)
                    draw_flames(sx, sy);
            } else if (c->fire) {
                gfx_dither_rect(sx, sy, 8, 8, (frame & 2) ? C_YELLOW : C_LRED, frame);
            } else if (c->gas >= 4) {
                draw_gas(tx, ty, sx, sy, c->gas, frame);
                if (c->gas > world_view.gas) {
                    world_view.gas = c->gas;
                    world_view.gas_x = tx * TILE + 4;
                    world_view.gas_y = ty * TILE + 4;
                }
            }
        }
    }
}
