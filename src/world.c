/* world.c: the tile grid: loading, collision, damage, doors, structural collapse, fire and
 * gas, and drawing it all as a blueprint. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "mission.h"
#include "sound.h"
#include "body.h"
#include "sheet.h"
#include "weapon.h"
#include "control.h"

static int stage_of(const Cell *c);
#include "particle.h"
#include "gib.h"
#include "fx.h"

/* The look is a blueprint: blue paper, materials told apart by their hatching (the pattern,
 * in colour), outlined (detail) on the sides that face air. cut is the laser's ticks to cut
 * through a whole tile (70 is a second), armour or not; 0: never.
 *
 *  name        sym  colour     detail    hp  armour span cut acid flags                hatching */
const Material materials[M_COUNT] = {
    {"empty",    '.', C_BLUE,    C_BLUE,     0,  0,  0, 0, 0, 0,                              {0}},
    {"bedrock",  '#', C_LBLUE,   C_WHITE,    0,  0,  0, 0, 0, MF_SOLID,
        {0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55}},      /* dense: solid rock */
    {"steel",    'S', C_LBLUE,   C_WHITE,   30, 16, 12, 70, 280, MF_SOLID,
        {0x88, 0x55, 0x22, 0x55, 0x88, 0x55, 0x22, 0x55}},      /* cross-hatched */
    {"stone",    's', C_LBLUE,   C_WHITE,  120,  4,  6, 42, 420, MF_SOLID,
        {0x00, 0x20, 0x00, 0x02, 0x00, 0x40, 0x00, 0x04}},      /* stippled */
    {"brick",    'B', C_LBLUE,   C_WHITE,   40,  2,  4, 28, 140, MF_SOLID,
        {0x88, 0x11, 0x22, 0x44, 0x88, 0x11, 0x22, 0x44}},      /* diagonal */
    {"wood",     'W', C_LBLUE,   C_WHITE,   24,  1,  3, 10, 56, MF_SOLID | MF_BURNS,
        {0xFF, 0x00, 0x08, 0x00, 0xFF, 0x00, 0x40, 0x00}},      /* planks */
    {"glass",    'G', C_LCYAN,   C_LCYAN,    4,  1,  1, 0, 0, MF_SOLID | MF_PANE | MF_NOEDGE,
        {0x24}},                                                /* double glazed: two panes */
    {"door",     'D', C_YELLOW,  C_YELLOW,  90,  2,  2, 35, 140, MF_SOLID | MF_DOOR,
        {0x00, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x00}},      /* yellow: shoot it */
    {"canister", 'C', C_LGREEN,  C_LGREEN,   6,  1,  1, 6, 28, MF_SOLID | MF_GAS | MF_NOEDGE,
        {0x3C, 0x42, 0x81, 0x99, 0x99, 0x81, 0x42, 0x3C}},      /* a round tank */
    {"pane",     '|', C_LCYAN,   C_LCYAN,    1,  1,  1, 0, 0, MF_SOLID | MF_PANE | MF_NOEDGE,
        {0x10}},                                                /* one thin pane */
    {"thick glass", 'H', C_LCYAN, C_WHITE,  30,  2,  1, 0, 0, MF_SOLID | MF_PANE | MF_NOEDGE,
        {0x38}},                                                /* laminated: three thick */
    {"aluminium", 'A', C_LBLUE,   C_WHITE,   30,  2,  8, 35, 105, MF_SOLID,
        {0xFF, 0x00, 0x00, 0x22, 0x00, 0x00, 0x00, 0x00}},      /* riveted plate: a seam, rivets */
    {"frame",    'F', C_BLUE,    C_LBLUE,   30,  4,  8, 0, 280, MF_FRAME | MF_NOEDGE,
        {0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24}},      /* a pillar: two lines */
    {"conveyor", '<', C_LBLUE,   C_WHITE,   30,  8, 12, 70, 280, MF_SOLID,
        {0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF}},      /* a belt: its chevrons move */
    {"conveyor", '>', C_LBLUE,   C_WHITE,   30,  8, 12, 70, 280, MF_SOLID,
        {0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF}},
    /* Reinforced concrete: nothing breaks it (no armour, like bedrock), and it spans as far
     * as anything can, so it stands while anything joins it to the ground. Its hatching,
     * as on a drawing: dots, and the little triangles of the stones in it. */
    {"concrete", 'R', C_LBLUE,   C_WHITE,    0,  0, 200, 140, 0, MF_SOLID,
        {0x08, 0x14, 0x00, 0x81, 0x00, 0x20, 0x50, 0x02}},
    /* Mirrors (weapon.c turns the laser off them): / and \ diagonal, a line across the
     * tile, and M flat, a silvered plate. A bullet or a blast breaks one; the laser never. */
    {"mirror",   '/', C_LCYAN,   C_WHITE,    3,  1,  2, 0, 0, MF_SOLID | MF_NOEDGE | MF_MIRROR,
        {0x01, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0}},
    {"mirror",   '\\', C_LCYAN,  C_WHITE,    3,  1,  2, 0, 0, MF_SOLID | MF_NOEDGE | MF_MIRROR,
        {0x80, 0xC0, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x03}},
    {"mirror",   'M', C_LCYAN,   C_WHITE,    3,  1,  2, 0, 0, MF_SOLID | MF_NOEDGE | MF_MIRROR,
        {0xFF, 0x81, 0x89, 0x91, 0xA1, 0x81, 0x81, 0xFF}},
    /* Controls and gates (control.h), placed by @ lines, so their symbols are never in a
     * map. A lever, mounted on a wall: its plate, and the handle through its slot, down off
     * and up on; a button, out, and pushed in; yellow, as a door is: shoot it. A gate is a
     * shutter, rails and slats. */
    {"lever",    '\1', C_YELLOW, C_BLUE,   0,  0,  0, 0, 0, MF_SOLID | MF_NOEDGE | MF_CONTROL,
        {0x7E, 0x42, 0x42, 0x5A, 0x5A, 0x7E, 0x18, 0x18}},
    {"lever",    '\2', C_WHITE,  C_BLUE,     0,  0,  0, 0, 0, MF_SOLID | MF_NOEDGE | MF_CONTROL,
        {0x18, 0x18, 0x7E, 0x5A, 0x5A, 0x42, 0x42, 0x7E}},
    {"button",   '\3', C_YELLOW, C_BLUE,   0,  0,  0, 0, 0, MF_SOLID | MF_NOEDGE | MF_CONTROL,
        {0x7E, 0x42, 0x5A, 0x7E, 0x7E, 0x5A, 0x42, 0x7E}},
    {"button",   '\4', C_WHITE,  C_BLUE,     0,  0,  0, 0, 0, MF_SOLID | MF_NOEDGE | MF_CONTROL,
        {0x7E, 0x42, 0x42, 0x42, 0x5A, 0x7E, 0x42, 0x7E}},
    {"gate",     '\5', C_LBLUE,  C_WHITE,    0,  0,  0, 0, 0, MF_SOLID | MF_GATE,
        {0xFF, 0x81, 0x81, 0xFF, 0x81, 0x81, 0xFF, 0x81}},
    /* A belt stopped by its control: a conveyor in every way, but still (no chevrons). */
    {"conveyor", '\6', C_LBLUE,   C_WHITE,   30,  8, 12, 70, 280, MF_SOLID,
        {0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF}},
    /* A timber prop, in a mine: a frame (it holds the roof up, and you pass through it) of
     * wood, so fire takes it, as a blast does; bullets pass it. Drawn as a pillar, in the
     * wood's white, with its wedges. */
    {"timber prop", 'I', C_BLUE,  C_WHITE,   24,  1,  3, 10, 56, MF_FRAME | MF_NOEDGE | MF_BURNS,
        {0x24, 0x24, 0x3C, 0x24, 0x24, 0x24, 0x3C, 0x24}},
};

/* Drawn as a pillar, with what's behind it showing: a frame, or a timber prop. */
#define IS_FRAME(m) ((m) == M_FRAME || (m) == M_PROP)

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
static int any_inside;                                  /* the level has back walls at all */
static unsigned char inside[MAX_MAP_H][MAX_MAP_W];     /* 1: inside a building (its back wall
                                                         * shows); WATER: in water */
#define WATER 2
WorldView world_view;

static Cell original[MAX_MAP_H][MAX_MAP_W];         /* the level as loaded */
static unsigned char original_water[MAX_MAP_H][MAX_MAP_W], original_acid[MAX_MAP_H][MAX_MAP_W];
unsigned char world_water[MAX_MAP_H][MAX_MAP_W];
unsigned char world_acid[MAX_MAP_H][MAX_MAP_W];

/* Each material at each damage stage with each combination of outlined sides (EDGE_ bits),
 * made once: a tile is then one copy. 9 x 3 x 16 x 64 bytes, 27 KB. */
static unsigned char tile_gfx[M_COUNT][3][16][64];
/* The same, packed into plane words (gfx.h) once: a tile is drawn as 8 words. */
static Planes tile_planes[M_COUNT][3][16][8];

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

static void water_wake(int tx, int ty);      /* water: below, with fire and gas */
static void wet_round(int tx, int ty);
static void reset_water(void);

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
unsigned world_dims_down[MAX_MAP_H][DIM_ROW_WORDS];
unsigned world_dims_left[MAX_MAP_W][DIM_COLUMN_WORDS];
unsigned world_dims_right[MAX_MAP_W][DIM_COLUMN_WORDS];
static unsigned char measured[M_COUNT];    /* 1 for the materials an edge is measured on */

/* Bit i of bits, set or cleared. */
static void set_bit(unsigned *bits, int i, int on)
{
    if (on)
        bits[i >> 5] |= 1u << (i & 31);
    else
        bits[i >> 5] &= ~(1u << (i & 31));
}

static void set_edges(int tx, int ty)
{
    int e = 0, m;

    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return;
    if (!world_solid(tx, ty - 1)) e |= EDGE_UP;
    if (!world_solid(tx, ty + 1)) e |= EDGE_DOWN;
    if (!world_solid(tx - 1, ty)) e |= EDGE_LEFT;
    if (!world_solid(tx + 1, ty)) e |= EDGE_RIGHT;
    world[ty][tx].edges = (unsigned char)e;
    m = measured[world[ty][tx].mat];            /* and the dimensions' edges (world.h) */
    set_bit(world_dims_down[ty], tx, m && (e & EDGE_DOWN));
    set_bit(world_dims_left[tx], ty, m && (e & EDGE_LEFT));
    set_bit(world_dims_right[tx], ty, m && (e & EDGE_RIGHT));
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
 * When a tile is removed, the reaches that depended on it are worked out again (below,
 * "Keeping the reaches up to date"); tiles too far from support creak for a moment, then
 * fall as blocks that crush what they land on and shatter.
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
static unsigned char span_of[M_COUNT];  /* each material's span: find_reach asks it often */
/* Damage d to material m after its armour, d / armour, for each d below 256: a table, as a
 * divide is 43 clocks on a 386, and a blast does it for every tile it reaches. */
static unsigned char armoured[M_COUNT][256];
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
 * DETOUR tiles further outside the weak zone (away from any break, the load goes round).
 * unlimited: as far as it likes anywhere (to find the level's reach as built). A macro:
 * find_reach asks it of every tile it reaches. */
#define ALLOWED(x, y, unlimited) \
    ((unlimited) ? NO_REACH - 1 \
     : MAX(span_of[world[y][x].mat], built[y][x]) + (weak[y][x] ? 0 : DETOUR))

/* Works out every solid tile's reach, level by level: first everything at reach 0 (the
 * bedrock and anchors, and whatever rests on them), then 1, and so on. A step up costs
 * nothing, so it joins the level it's on; a step sideways or down goes into the next. */
static void find_reach(int unlimited)
{
    int x, y, i, d, nd, n = 0, n_next, head;
    unsigned char *r, *nr;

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
    /* Distances by layers: d, then d + 1. A step up onto a tile is free (it rests on the
     * one below), so it joins this layer; a step sideways or down costs 1, and is only
     * taken if the tile can reach that far (allowed). The four neighbours are written out,
     * up first, and the arrays (world, reach, weak, built: all MAX_MAP_W wide) reached
     * from the same index: this is the dearest search in the game, run after every break. */
#define VISIT(nx, ny, nd) do { \
        nr = &reach[ny][nx]; \
        if (BEARS(world[ny][nx].mat) && (nd) < *nr) { \
            if ((nd) != d && (nd) > ALLOWED(nx, ny, unlimited))   /* not a free step up */ \
                break; \
            if (*nr == NO_REACH) \
                reached_count++; \
            *nr = (unsigned char)(nd); \
            if ((nd) == d) { \
                queue_x[n] = (short)(nx); \
                queue_y[n] = (short)(ny); \
                n++; \
            } else { \
                next_x[n_next] = (short)(nx); \
                next_y[n_next] = (short)(ny); \
                n_next++; \
            } \
        } \
    } while (0)
    for (d = 0; n > 0 && d < NO_REACH - 1; d++) {
        n_next = 0;
        for (head = 0; head < n; head++) {      /* n grows as free steps up are added */
            x = queue_x[head];
            y = queue_y[head];
            r = &reach[y][x];
            if (*r != d)
                continue;                       /* reached more cheaply since */
            nd = d + 1;
            if (y > 0)
                VISIT(x, y - 1, d);             /* resting on top is free, and needs no span */
            if (x + 1 < world_w)
                VISIT(x + 1, y, nd);
            if (x > 0)
                VISIT(x - 1, y, nd);
            if (y + 1 < world_h)
                VISIT(x, y + 1, nd);
        }
        memcpy(queue_x, next_x, n_next * sizeof next_x[0]);
        memcpy(queue_y, next_y, n_next * sizeof next_y[0]);
        n = n_next;
    }
#undef VISIT
}

/* ---- Keeping the reaches up to date ----
 *
 * Between checks the structure only ever loses: tiles go (remove_tile), allowances shrink
 * (lose_allowance), the weak zone grows (weaken). So reaches only lengthen, and only those
 * whose shortest way to support went through something that changed. Each change is noted
 * as it happens (note_change); then, rather than search the whole level again (find_reach,
 * a few thousand tiles: the dearest thing a break did, 70-130 ms on a real 386), the
 * search is done again only for the tiles that may have changed:
 *   1. The set: each changed tile, and every tile whose reach came from one in the set
 *      (the one below it at the same reach, a free step up; one beside or above it at one
 *      less), and so on. A tile outside it still has its way to support untouched, and its
 *      reach can't have shortened, so it's as it was.
 *   2. The set's reaches are forgotten, then found again as find_reach finds them, layer by
 *      layer, starting from the tiles round the set at their reaches. Shortest distances
 *      don't depend on the order they're found in, so they come out as the whole search's.
 * Too big a set (a great collapse), and it's the whole search after all. /CHECKREACH does
 * the whole search after every repair, and counts the tiles where they differ. */
#define MAX_NOTED   2048
#define REPAIR_MOST 4000
static short noted_x[MAX_NOTED], noted_y[MAX_NOTED];
static int noted_count, noted_all;      /* noted_all: too many to say: the whole search */
static unsigned char in_set[MAX_MAP_H][MAX_MAP_W];
static short set_x[REPAIR_MOST], set_y[REPAIR_MOST];
static int set_count;
int world_check_reach;
long world_reach_failures;
/* Tiles out of reach that couldn't start to creak (the falling list was full): a check
 * tries them again (check_support). pending_all: too many to list. */
#define MAX_PENDING 1024
static int pending[MAX_PENDING], pending_count, pending_all;

static void note_change(int x, int y)
{
    if (noted_count < MAX_NOTED) {
        noted_x[noted_count] = (short)x;
        noted_y[noted_count] = (short)y;
        noted_count++;
    } else
        noted_all = 1;
}

/* Adds (x, y) to the set, unless it's a seed (its reach is 0, whatever else changes): 0 if
 * the set is full. */
static int add_to_set(int x, int y)
{
    const Cell *c = &world[y][x];

    if (in_set[y][x] || (BEARS(c->mat) && (c->mat == M_BEDROCK || c->anchor)))
        return 1;
    if (set_count >= REPAIR_MOST)
        return 0;
    in_set[y][x] = 1;
    set_x[set_count] = (short)x;
    set_y[set_count] = (short)y;
    set_count++;
    return 1;
}

/* Every tile whose reach may have changed since the last check, into the set (with the
 * reaches as they were): 0 if it's too big. */
static int find_set(void)
{
    int i, x, y, r, ok = 1;

    for (i = 0; i < noted_count && ok; i++) {
        x = noted_x[i];
        y = noted_y[i];
        if (reach[y][x] != NO_REACH)
            ok = add_to_set(x, y);
    }
    for (i = 0; i < set_count && ok; i++) {    /* and what hung on each */
        x = set_x[i];
        y = set_y[i];
        r = reach[y][x];
        if (y > 0 && BEARS(world[y - 1][x].mat) && reach[y - 1][x] == r)
            ok = add_to_set(x, y - 1);          /* resting on it */
        if (ok && x > 0 && BEARS(world[y][x - 1].mat) && reach[y][x - 1] == r + 1)
            ok = add_to_set(x - 1, y);          /* reaching out from it */
        if (ok && x + 1 < world_w && BEARS(world[y][x + 1].mat) && reach[y][x + 1] == r + 1)
            ok = add_to_set(x + 1, y);
        if (ok && y + 1 < world_h && BEARS(world[y + 1][x].mat) && reach[y + 1][x] == r + 1)
            ok = add_to_set(x, y + 1);          /* hanging from it */
    }
    return ok;
}

/* The set's reaches found again, from the tiles round it: as find_reach does, layer by
 * layer, but stepping only into the set. */
static void repair_set(int unlimited)
{
    static short src_next[REPAIR_MOST * 4];
    static short src_head[NO_REACH];
    static short src_x[REPAIR_MOST * 4], src_y[REPAIR_MOST * 4];
    int i, k, x, y, d, nd, n, n_next, head, srcs = 0, lowest = NO_REACH;
    unsigned char *nr;
    static const int dx[4] = {0, 1, -1, 0}, dy[4] = {-1, 0, 0, 1};

    for (i = 0; i < set_count; i++) {           /* forgotten */
        x = set_x[i];
        y = set_y[i];
        if (reach[y][x] != NO_REACH)
            reached_count--;
        reach[y][x] = NO_REACH;
    }
    /* The tiles round the set, at their reaches, by reach (a list for each). */
    for (d = 0; d < NO_REACH; d++)
        src_head[d] = -1;
    for (i = 0; i < set_count; i++)
        for (k = 0; k < 4; k++) {
            x = set_x[i] + dx[k];
            y = set_y[i] + dy[k];
            if (x < 0 || y < 0 || x >= world_w || y >= world_h || in_set[y][x]
                    || reach[y][x] == NO_REACH || !BEARS(world[y][x].mat))
                continue;
            d = reach[y][x];
            src_x[srcs] = (short)x;
            src_y[srcs] = (short)y;
            src_next[srcs] = src_head[d];
            src_head[d] = (short)srcs;
            srcs++;
            lowest = MIN(lowest, d);
        }
#define VISIT(nx, ny, nd) do { \
        nr = &reach[ny][nx]; \
        if (in_set[ny][nx] && BEARS(world[ny][nx].mat) && (nd) < *nr) { \
            if ((nd) != d && (nd) > ALLOWED(nx, ny, unlimited)) \
                break; \
            if (*nr == NO_REACH) \
                reached_count++; \
            *nr = (unsigned char)(nd); \
            if ((nd) == d) { \
                queue_x[n] = (short)(nx); \
                queue_y[n] = (short)(ny); \
                n++; \
            } else { \
                next_x[n_next] = (short)(nx); \
                next_y[n_next] = (short)(ny); \
                n_next++; \
            } \
        } \
    } while (0)
    n = 0;
    for (d = lowest; d < NO_REACH - 1; d++) {
        for (k = src_head[d]; k >= 0; k = src_next[k]) {    /* this layer's from round it */
            queue_x[n] = src_x[k];
            queue_y[n] = src_y[k];
            n++;
        }
        if (n == 0) {
            for (k = d + 1; k < NO_REACH - 1 && src_head[k] < 0; k++)
                ;
            if (k >= NO_REACH - 1)
                break;                          /* nothing more to start from */
            continue;
        }
        n_next = 0;
        for (head = 0; head < n; head++) {      /* n grows as free steps up are added */
            x = queue_x[head];
            y = queue_y[head];
            if (reach[y][x] != d)
                continue;
            nd = d + 1;
            if (y > 0)
                VISIT(x, y - 1, d);
            if (x + 1 < world_w)
                VISIT(x + 1, y, nd);
            if (x > 0)
                VISIT(x - 1, y, nd);
            if (y + 1 < world_h)
                VISIT(x, y + 1, nd);
        }
        memcpy(queue_x, next_x, n_next * sizeof next_x[0]);
        memcpy(queue_y, next_y, n_next * sizeof next_y[0]);
        n = n_next;
    }
#undef VISIT
}

/* Brings the reaches up to date with what's been noted: the set worked out again, or the
 * whole search. Returns 1 if it was the whole search (and the set says nothing). */
static int update_reach(void)
{
    static unsigned char was[MAX_MAP_H][MAX_MAP_W];
    int i, x, y, whole, was_reached;

    for (i = 0; i < set_count; i++)
        in_set[set_y[i]][set_x[i]] = 0;
    set_count = 0;
    whole = noted_all || !find_set();
    if (whole) {
        for (i = 0; i < set_count; i++)
            in_set[set_y[i]][set_x[i]] = 0;
        set_count = 0;
        find_reach(0);
    } else
        repair_set(0);
    noted_count = 0;
    noted_all = 0;
    if (world_check_reach && !whole) {          /* /CHECKREACH: as the whole search has it? */
        memcpy(was, reach, sizeof was);
        was_reached = reached_count;
        find_reach(0);
        for (y = 0; y < world_h; y++)
            for (x = 0; x < world_w; x++)
                if (was[y][x] != reach[y][x])
                    world_reach_failures++;
        if (was_reached != reached_count)
            world_reach_failures++;
    }
    return whole;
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
    noted_count = 0;
    noted_all = 0;
    memset(in_set, 0, sizeof in_set);
    set_count = 0;
    pending_count = 0;
    pending_all = 0;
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
    note_change(x, y);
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
            note_change(nx, ny);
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

/* What creaks and what's damaged, for tile (x, y), after a check (check_support). */
static void creak_or_damage(int x, int y)
{
    if (!BEARS(world[y][x].mat))
        return;
    if (reach[y][x] == NO_REACH)
        start_creak(x, y);
    else if (reach[y][x] != before[y][x] && weak[y][x]) {  /* the long way round now */
        damaged[y][x] = 1;
        any_damaged = 1;
    }
}

/* The tiles a check need look at (check_support): every one in a set worked out again,
 * and those out of reach that couldn't start to creak (the falling list was full), as
 * indexes y * MAX_MAP_W + x, put in map order. */
static int looked[REPAIR_MOST * 8 + MAX_PENDING], looked_count;
static unsigned char looked_at[MAX_MAP_H][MAX_MAP_W];

static void look_at(int x, int y)
{
    if (!looked_at[y][x] && looked_count < (int)(sizeof looked / sizeof looked[0])) {
        looked_at[y][x] = 1;
        looked[looked_count++] = y * MAX_MAP_W + x;
    }
}

static int by_map_order(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

/* After tiles go: whatever is now out of reach of support starts to creak. */
static void check_support(void)
{
    int x, y, i, changed, whole = 0, x0, y0, x1, y1;

    memcpy(before, reach, sizeof before);
    world_version++;
    looked_count = 0;
    do {                        /* losing an allowance can lengthen other reaches: repeat */
        whole |= update_reach();
        for (i = 0; i < set_count && !whole; i++)
            look_at(set_x[i], set_y[i]);
        changed = 0;
        for (y = weak_y0; y <= weak_y1; y++)    /* only weak tiles: only in its box */
            for (x = weak_x0; x <= weak_x1; x++)
                if (weak[y][x] && over_span(x, y) && reach[y][x] != built[y][x]) {
                    lose_allowance(x, y);
                    changed = 1;
                }
    } while (changed);
    if (looked_count >= (int)(sizeof looked / sizeof looked[0]) - 1)
        whole = 1;
    if (whole || pending_all) {
        /* As it always was: what's out of reach creaks, wherever it is; what's reached
         * the long way round is damaged, if it's weak. With everything reached, only the
         * weak zone need be looked at. */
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
            for (x = x0; x <= x1; x++)
                creak_or_damage(x, y);
        pending_count = 0;
        pending_all = 0;
        if (reached_count < bearing_count)      /* what couldn't start to creak, for next time */
            for (y = 0; y < world_h; y++)
                for (x = 0; x < world_w; x++)
                    if (BEARS(world[y][x].mat) && reach[y][x] == NO_REACH
                            && !world[y][x].creaking) {
                        if (pending_count < MAX_PENDING)
                            pending[pending_count++] = y * MAX_MAP_W + x;
                        else
                            pending_all = 1;
                    }
    } else {
        /* Only the tiles whose reach may have changed can do either (any other is as it
         * was: out of reach and creaking already, or waiting in pending), in the same map
         * order as the whole loop above took them, so the creaks draw the same numbers. */
        for (i = 0; i < pending_count; i++)
            look_at(pending[i] % MAX_MAP_W, pending[i] / MAX_MAP_W);
        qsort(looked, looked_count, sizeof looked[0], by_map_order);
        pending_count = 0;
        for (i = 0; i < looked_count; i++) {
            x = looked[i] % MAX_MAP_W;
            y = looked[i] / MAX_MAP_W;
            creak_or_damage(x, y);
            if (BEARS(world[y][x].mat) && reach[y][x] == NO_REACH && !world[y][x].creaking) {
                if (pending_count < MAX_PENDING)
                    pending[pending_count++] = looked[i];
                else
                    pending_all = 1;
            }
        }
    }
    for (i = 0; i < looked_count; i++)
        looked_at[looked[i] / MAX_MAP_W][looked[i] % MAX_MAP_W] = 0;
    looked_count = 0;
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
            if (!weak[y][x]) {
                weak[y][x] = 1;
                if (BEARS(world[y][x].mat))
                    note_change(x, y);          /* its allowance shrinks */
            }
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
 * A level in space: outside the back walls there's no air. When a tile goes (or a gate
 * opens) that had air inside (back wall) on one side and vacuum (none) on another, it's a
 * breach: for a few seconds the air rushes out through it, pulling bodies, pieces,
 * grenades and particles towards it (and out, as they keep going), and taking the gas with
 * it. Inside, everything's pulled towards the hole; through it, on the vacuum side, it's
 * blown on outwards, the way the air goes, so what's pulled through the hole doesn't stop
 * there. Nothing is asked of a level without @VACUUM, nor of one with no breach open. */
#define MAX_BREACHES   8
#define BREACH_TICKS   (3 * TICK_HZ)
#define BREACH_RANGE   224          /* pixels (along and up, added): how far it pulls from */
#define BREACH_JET     96           /* and how far past the hole it blows things on, */
#define BREACH_WIDE    24           /* within this of the line out through it */
#define BREACH_PULL    160          /* fixed px/tick/tick, close by, as it opens */
typedef struct {
    int x, y, ticks, out_x, out_y;  /* out: outwards, * 256 */
    int pull;                       /* its pull close by now, weakening as it closes: worked
                                     * out as ticks change, not for everything it pulls */
} Breach;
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
            breaches[i].pull = BREACH_PULL;
            return;
        }
    b = &breaches[world_breaches < MAX_BREACHES ? world_breaches++ : rnd(MAX_BREACHES)];
    b->x = tx * TILE + 4;
    b->y = ty * TILE + 4;
    b->ticks = BREACH_TICKS;
    b->pull = BREACH_PULL;
    b->out_x = b->out_y = 0;                       /* outwards: from the air to the vacuum */
    for (i = 0; i < 4; i++) {
        k = air_kind(tx + dx[i], ty + dy[i]);
        b->out_x += k == 0 ? dx[i] : k == 1 ? -dx[i] : 0;
        b->out_y += k == 0 ? dy[i] : k == 1 ? -dy[i] : 0;
    }
    k = b->out_x != 0 && b->out_y != 0 ? 181 : 256;   /* a unit step: along, or aslant */
    b->out_x = b->out_x > 0 ? k : b->out_x < 0 ? -k : 0;
    b->out_y = b->out_y > 0 ? k : b->out_y < 0 ? -k : 0;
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
        if (-(dx * b->out_x + dy * b->out_y) > 0) {
            /* Through the hole, on the vacuum side: blown on outwards, in the stream of
             * air out of it. */
            if (d >= BREACH_JET || ABS(dx * b->out_y - dy * b->out_x) > BREACH_WIDE * 256)
                continue;
            f = b->pull * (BREACH_JET - d) / BREACH_JET;
            *vx += b->out_x * f / 256;
            *vy += b->out_y * f / 256;
            pulled += f;
            continue;
        }
        /* Only what's in the air going out: inside, or at the hole itself. */
        if (d > 2 * TILE && ((unsigned)(px >> 3) >= (unsigned)world_w
                || (unsigned)(py >> 3) >= (unsigned)world_h || inside[py >> 3][px >> 3] != 1))
            continue;
        f = b->pull * (BREACH_RANGE - d) / BREACH_RANGE;
        *vx += dx * f / (d + 1);
        *vy += dy * f / (d + 1);
        pulled += f;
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
        b->pull = BREACH_PULL * b->ticks / BREACH_TICKS;
        if (rnd(BREACH_TICKS) < b->ticks) {
            int rx = rnd_pm(BREACH_RANGE / 2), ry = rnd_pm(BREACH_RANGE / 3), life;
            x = b->x + rx;
            y = b->y + ry;
            if (!WORLD_SOLID_PX(x, y) && (unsigned)(x >> 3) < (unsigned)world_w
                    && (unsigned)(y >> 3) < (unsigned)world_h && inside[y >> 3][x >> 3] == 1) {
                life = 40 + rnd(30);
                particle_spawn(P_SMOKE, FIX(x), FIX(y), 0, 0, life, 0);
            }
        }
        for (ty = MAX(1, (b->y >> 3) - 4); ty <= MIN(world_h - 2, (b->y >> 3) + 4); ty++)
            for (tx = MAX(1, (b->x >> 3) - 6); tx <= MIN(world_w - 2, (b->x >> 3) + 6); tx++)
                if (world[ty][tx].gas > 0)
                    world[ty][tx].gas = (unsigned char)(world[ty][tx].gas / 2);
    }
}

int world_off_edge(int px, int py)
{
    return px < EDGE_LOST || py < EDGE_LOST
        || px >= world_w * TILE - EDGE_LOST || py >= world_h * TILE - EDGE_LOST;
}

/* Empties a tile, keeping everything that depends on it up to date. */
static void remove_tile(int tx, int ty)
{
    Cell *c = &world[ty][tx];
    int bore = BEARS(c->mat), door = (materials[c->mat].flags & MF_DOOR) != 0;

    c->mat = M_EMPTY;
    world_solid_at[ty][tx] = world_solid_mat[M_EMPTY];   /* kept in step (world.h) */
    c->hp = 0;
    c->creaking = 0;
    c->anchor = 0;
    set_edges_around(tx, ty);
    world_version++;
    water_wake(tx, ty);                         /* water beside it can come in now */
    if (level_info.vacuum)
        check_breach(tx, ty);
    if (!bore)
        return;                                 /* glass: the structure doesn't notice */
    bearing_count--;
    note_change(tx, ty);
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
    {
        int rvx = rnd_pm(48), rspin = rnd_pm(24);
        g = gib_spawn(FIX(tx * TILE + 4), FIX(ty * TILE + 4), rvx, 0, 0, rspin, 0, 8,
                      materials[m].detail, 5 * TICK_HZ, 0);
    }
    if (g != 0)
        g->block = m;
}

void world_set_tile(int tx, int ty, int m)
{
    Cell *c = &world[ty][tx];

    if (c->mat == m)
        return;
    c->mat = (unsigned char)m;
    c->hp = materials[m].hp;
    c->fire = c->creaking = c->anchor = 0;
    world_solid_at[ty][tx] = world_solid_mat[m];
    if (world_solid_mat[m]) {
        c->gas = 0;
        if (world_water[ty][tx]) {              /* a gate shutting on water: it's put out */
            world_water[ty][tx] = 0;
            wet_round(tx, ty);
        }
    }
    set_edges_around(tx, ty);
    water_wake(tx, ty);
    world_version++;
    if (level_info.vacuum && !world_solid_mat[m])
        check_breach(tx, ty);                   /* a gate opening onto space */
}

void world_set_belt(int tx, int ty, int dir)
{
    Cell *c = &world[ty][tx];

    if (c->mat != M_BELT_LEFT && c->mat != M_BELT_RIGHT && c->mat != M_BELT_STOP)
        return;
    c->mat = (unsigned char)(dir < 0 ? M_BELT_LEFT : dir > 0 ? M_BELT_RIGHT : M_BELT_STOP);
    world_version++;                    /* the same look, load and outline: only its chevrons */
}

void world_shatter(int x, int y, int m, int vx)
{
    int q, tx = UNFIX(x) >> 3, ty = UNFIX(y) >> 3;
    const Material *mat = &materials[m];

    sound_play(SND_COLLAPSE, UNFIX(x), UNFIX(y));

    for (q = 0; q < 4; q++) {
        int rvx = vx / 3 + rnd_pm(320), rvy = -128 - rnd(384),
            rlife = 2 * TICK_HZ + rnd(TICK_HZ);
        particle_spawn(P_CHUNK, x + FIX((q & 1) * 4 - 2), y + FIX((q >> 1) * 4 - 2), rvx, rvy,
                       rlife, (q & 1) ? mat->colour : mat->detail);
    }
    for (q = 0; q < 2; q++) {
        int rx = x + FIX(rnd_pm(4)), ry = y + FIX(rnd_pm(4)), rvx = rnd_pm(64), rvy = -rnd(64),
            rlife = 30 + rnd(30);
        particle_spawn(P_SMOKE, rx, ry, rvx, rvy, rlife, 0);
    }
    if (mat->flags & MF_GAS)
        world_add_gas(tx, ty, 255);
}

/* ---- Loading ---- */

/* The channel at the end of an @ line, if there is one (control.h): a letter, A to Z,
 * after a '!' if it's to work the other way round. 0 if there's none. */
static int read_channel(const char *v, int *invert)
{
    v += strspn(v, " \t");
    *invert = *v == '!';
    if (*invert)
        v++;
    return *v >= 'A' && *v <= 'Z' ? *v - 'A' + 1 : 0;
}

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
        {
            const char *t;
            int k;

            n->w = n->lines = 0;
            for (t = n->text; ; t += k + 1) {   /* its size, once: not every time it's drawn */
                k = (int)strcspn(t, "|");
                n->w = MAX(n->w, k * 4);
                n->lines++;
                if (t[k] == 0)
                    break;
            }
        }
    } else if (strcmp(line, "WEAPONS") == 0) {
        li->fixed_weapons = strcmp(value, "FIXED") == 0;
        if (strncmp(value, "ONLY ", 5) == 0) {  /* "ONLY TNT": the weapon by name */
            int w, k;
            const char *name;
            for (w = 0; w < WEAPON_COUNT; w++) {
                name = weapons[w].name;         /* lower case; the file's, upper */
                for (k = 0; name[k] != 0 && toupper((unsigned char)name[k]) == value[5 + k]; k++)
                    ;
                if (name[k] == 0 && value[5 + k] == 0)
                    li->sole_weapon = w + 1;
            }
        }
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
                || strcmp(line, "FURNACE") == 0 || strcmp(line, "TAP") == 0
                || strcmp(line, "DRAIN") == 0) && with_captions && machine_count < MAX_MACHINES) {
        MachineSpec *m = &machine_specs[machine_count++];       /* "40 12 3": x, y, then a */
        m->kind = line[0];
        m->tx = (int)strtol(value, &value, 10);
        m->ty = (int)strtol(value, &value, 10);
        m->a = (int)strtol(value, &value, 10);
        m->channel = read_channel(value, &m->invert);
    } else if ((strcmp(line, "LEVER") == 0 || strcmp(line, "BUTTON") == 0
                || strcmp(line, "PLATE") == 0 || strcmp(line, "GATE") == 0
                || strcmp(line, "HATCH") == 0 || strcmp(line, "BELT") == 0) && with_captions) {
        int x, y, n, channel, invert, rev = 0, rev_invert = 0;  /* "30 20 4 A": x, y, n, channel */
        x = (int)strtol(value, &value, 10);
        y = (int)strtol(value, &value, 10);
        n = (int)strtol(value, &value, 10);
        channel = read_channel(value, &invert);
        value += strspn(value, " \t!");            /* past the channel, to its label, if any */
        if (*value >= 'A' && *value <= 'Z')
            value++;
        value += strspn(value, " \t");
        if (strcmp(line, "BELT") == 0) {            /* a belt: a second channel reverses it */
            char *v = value + (*value == '!');
            if (*v >= 'A' && *v <= 'Z' && (v[1] == 0 || v[1] == ' ' || v[1] == '\t')) {
                rev = read_channel(value, &rev_invert);
                value = v + 1;
                value += strspn(value, " \t");
            }
        }
        control_add(strcmp(line, "BELT") == 0 ? 'T' : line[0], x, y, n, channel, invert, value);
        if (rev)
            control_reverse(rev, rev_invert);
    } else if (strcmp(line, "CLOCK") == 0) {
        li->clock = atoi(value);
    } else if (strcmp(line, "RULER") == 0) {      /* "12 M": 12 pixels to a metre */
        li->ruler = atoi(value);                        /* "12 5 CM": 12 pixels to 5 cm */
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
    } else if (strcmp(line, "EDGES") == 0) {
        li->open_edges = strcmp(value, "OPEN") == 0;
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

void world_length(char *buf, int px, int plus)
{
    int tenths, units = MAX(1, level_info.ruler_units);
    const char *sign = plus ? "+" : "";

    if (level_info.ruler <= 0) {
        sprintf(buf, "%s%d", sign, px);
        return;
    }
    tenths = px * units * 10 / level_info.ruler;
    if (units >= 10)                                /* in tens: no tenths worth showing */
        sprintf(buf, "%s%d %s", sign, (tenths + 5) / 10, level_info.unit);
    else
        sprintf(buf, "%s%d.%d %s", sign, tenths / 10, tenths % 10, level_info.unit);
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
    memset(original_water, 0, sizeof original_water);
    memset(original_acid, 0, sizeof original_acid);
    memset(backdrop, 0, sizeof backdrop);
    memset(inside, 0, sizeof inside);
    any_inside = 0;
    world_w = 0;
    spawn_count = 0;
    memset(&level_info, 0, sizeof level_info);
    caption_count = 0;
    level_note_count = 0;
    machine_count = 0;
    controls_forget();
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
            if ((strchr("PgbtT2345678+=j", ch) != 0) && spawn_count < MAX_SPAWNS) {
                spawns[spawn_count].kind = ch;
                spawns[spawn_count].tx = x;
                spawns[spawn_count].ty = y;
                spawn_count++;
                continue;
            }
            if (ch == '~' || ch == '%') {       /* air, full of water, or of acid */
                original_water[y][x] = WATER_FULL;
                original_acid[y][x] = (unsigned char)(ch == '%');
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
    /* Whatever the file says, the edges are bedrock: nothing falls out of the world. Or,
     * with @EDGES OPEN, open space, which what falls into is lost (world_off_edge). */
    m = level_info.open_edges ? M_EMPTY : M_BEDROCK;
    for (x = 0; x < world_w; x++) {
        original[0][x].mat = original[world_h - 1][x].mat = (unsigned char)m;
        if (level_info.open_edges)
            original[0][x].hp = original[world_h - 1][x].hp = 0;
    }
    for (y = 0; y < world_h; y++) {
        original[y][0].mat = original[y][world_w - 1].mat = (unsigned char)m;
        if (level_info.open_edges)
            original[y][0].hp = original[y][world_w - 1].hp = 0;
    }
    world_gravity = level_info.gravity > 0 ? level_info.gravity * 256 / 100 : 256;
    make_tile_gfx();
    {
        int m, stage, e;

        for (m = 0; m < M_COUNT; m++)
            for (stage = 0; stage < 3; stage++)
                for (e = 0; e < 16; e++)
                    gfx_pack_tile(tile_gfx[m][stage][e], tile_planes[m][stage][e]);
    }
    world_reset();
    return 1;
}

void world_reset(void)
{
    int x, y;

    for (x = 0; x < M_COUNT; x++) {
        span_of[x] = materials[x].span;
        for (y = 0; y < 256; y++)
            armoured[x][y] = (unsigned char)(materials[x].armour ? y / materials[x].armour : 0);
        bears[x] = (unsigned char)((materials[x].flags & (MF_SOLID | MF_FRAME))
                                   && !(materials[x].flags & (MF_PANE | MF_GATE | MF_CONTROL)));
        world_solid_mat[x] = (unsigned char)((materials[x].flags & MF_SOLID) != 0);
    }
    memcpy(world, original, sizeof world);
    memcpy(world_water, original_water, sizeof world_water);
    memcpy(world_acid, original_acid, sizeof world_acid);
    measured[M_STEEL] = measured[M_STONE] = measured[M_BRICK] = 1;
    measured[M_WOOD] = measured[M_CONCRETE] = measured[M_ALUMINIUM] = 1;
    memset(world_dims_down, 0, sizeof world_dims_down);
    memset(world_dims_left, 0, sizeof world_dims_left);
    memset(world_dims_right, 0, sizeof world_dims_right);
    memset(world_solid_at, 1, sizeof world_solid_at);   /* off the map: solid */
    for (y = 0; y < world_h; y++)
        for (x = 0; x < world_w; x++)
            world_solid_at[y][x] = world_solid_mat[world[y][x].mat];
    belt_x0 = belt_y0 = 1;
    belt_x1 = belt_y1 = 0;
    for (y = 0; y < world_h; y++)
        for (x = 0; x < world_w; x++) {
            set_edges(x, y);
            if (world[y][x].mat == M_BELT_LEFT || world[y][x].mat == M_BELT_RIGHT
                    || world[y][x].mat == M_BELT_STOP) {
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
    reset_water();
}

/* The structure as built, once the controls are in (controls_reset): a lever or a gate
 * stands where the map may have a wall, and bears nothing, so it's counted as it is. */
void world_as_built(void)
{
    int x, y;

    bearing_count = 0;
    for (y = 0; y < world_h; y++)
        for (x = 0; x < world_w; x++)
            if (BEARS(world[y][x].mat))
                bearing_count++;
    as_built();
}

/* ---- Collision ---- */

unsigned char world_solid_at[MAX_MAP_H][SOLID_ROW];
STATIC_CHECK(solid_row, MAX_MAP_W <= SOLID_ROW && SOLID_ROW == 256 && MAX_MAP_H == 64);

long world_check_kept(void)
{
    int x, y, m, e;
    long bad = 0;

    for (y = 0; y < world_h; y++)               /* the dimensions' edges (world.h) */
        for (x = 0; x < world_w; x++) {
            m = measured[world[y][x].mat];
            e = world[y][x].edges;
            if ((int)WORLD_BIT(world_dims_down[y], x) != (m && (e & EDGE_DOWN))
                    || (int)WORLD_BIT(world_dims_left[x], y) != (m && (e & EDGE_LEFT))
                    || (int)WORLD_BIT(world_dims_right[x], y) != (m && (e & EDGE_RIGHT)))
                bad++;
        }

    for (y = 0; y < MAX_MAP_H; y++)
        for (x = 0; x < SOLID_ROW; x++)
            if (world_solid_at[y][x] != (x < world_w && y < world_h
                                         ? world_solid_mat[world[y][x].mat] : 1))
                bad++;
    return bad;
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
        {
            int rvx = dvx / 6 + rnd_pm(320), rvy = dvy / 6 - rnd(400), rlife = 120 + rnd(100),
                rcolour = rnd(3) ? m->colour : m->detail;
            particle_spawn(P_DEBRIS, x, y, rvx, rvy, rlife, rcolour);
        }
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
            {
                int rvx = ivx / 5 + rnd_pm(320), rvy = ivy / 5 - 128 - rnd(512),
                    rlife = 3 * TICK_HZ + rnd(TICK_HZ);
                particle_spawn(P_CHUNK, x, y, rvx, rvy, rlife,
                               (i + q) & 1 ? m->colour : C_WHITE);
            }
        }
        {
            int rx = FIX(xs[i] * TILE + rnd(TILE)), ry = FIX(ys[i] * TILE + rnd(TILE)),
                rvx = rnd_pm(64), rvy = -rnd(64), rlife = 30 + rnd(30);
            particle_spawn(P_SMOKE, rx, ry, rvx, rvy, rlife, 0);
        }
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
        for (k = 0; k < 7; k++) {
            int rx = FIX(xs[i] * TILE + rnd(TILE)), ry = FIX(ys[i] * TILE + rnd(TILE)),
                rvx = dvx / 3 + rnd_pm(320), rvy = dvy / 3 - rnd(200), rlife = 25 + rnd(30),
                rcolour = rnd(2) ? C_WHITE : C_LCYAN;
            particle_spawn(P_SPARK, rx, ry, rvx, rvy, rlife, rcolour);
        }
        for (k = 0; k < 2; k++) {
            int rx = FIX(xs[i] * TILE + rnd(TILE)), ry = FIX(ys[i] * TILE + rnd(TILE)),
                rvx = dvx / 6 + rnd_pm(256), rvy = -rnd(256), rlife = 90 + rnd(60);
            particle_spawn(P_DEBRIS, rx, ry, rvx, rvy, rlife, C_LCYAN);
        }
        remove_tile(xs[i], ys[i]);
    }
}

/* (dvx, dvy): which way the pieces go. */
static void destroy_tile(int tx, int ty, int dvx, int dvy)
{
    Cell *c = &world[ty][tx];
    int m = c->mat, burning = c->fire, i;

    stats.tiles++;
    if (BEARS(m))
        weaken(tx, ty);                         /* broken, not fallen: it weakens round it */
    debris(tx, ty, 6, dvx, dvy);
    for (i = 0; i < 2; i++) {
        int rx = FIX(tx * TILE + rnd(TILE)), ry = FIX(ty * TILE + rnd(TILE)), rvx = rnd_pm(64),
            rvy = -rnd(64), rlife = 30 + rnd(30);
        particle_spawn(P_SMOKE, rx, ry, rvx, rvy, rlife, 0);
    }
    remove_tile(tx, ty);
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
    int eff, n, i, k, dvx, dvy;
    int xs[MAX_DOOR], ys[MAX_DOOR];

    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1)
        return 0;                               /* the edge of the world never breaks */
    c = &world[ty][tx];
    m = &materials[c->mat];
    if (m->flags & MF_CONTROL) {                /* a lever or a button: a hit works it */
        control_hit(tx, ty);
        return 1;
    }
    if (!(m->flags & (MF_SOLID | MF_FRAME)) || m->armour == 0)
        return 0;
    if ((m->flags & MF_FRAME) && kind != DMG_BLAST
            && !(kind == DMG_FIRE && (m->flags & MF_BURNS)))
        return 0;                               /* bullets go through a frame; fire burns a
                                                 * wooden one */
    if (kind == DMG_FIRE)
        eff = (m->flags & MF_BURNS) ? dmg : 0;  /* fire ignores armour, but only burns wood */
    else if ((unsigned)dmg < 256)
        eff = armoured[c->mat][dmg];            /* dmg / m->armour, made once (world_reset) */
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

/* The laser (weapon.c). A door's tiles share the cut, as they do a bullet's damage: they
 * lose their hit points together, and the door goes all at once. */
int world_heat_done(int tx, int ty)
{
    const Cell *c;
    const Material *m;

    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1)
        return 0;
    c = &world[ty][tx];
    m = &materials[c->mat];
    if (m->cut == 0 || m->hp == 0)
        return 0;
    return m->cut * (m->hp - c->hp) / m->hp;
}

int world_heat(int tx, int ty, int ticks, int ivx, int ivy)
{
    Cell *c;
    const Material *m;
    int left, k, n, i;
    int xs[MAX_DOOR], ys[MAX_DOOR];

    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1)
        return 0;                               /* the edge of the world never breaks */
    c = &world[ty][tx];
    m = &materials[c->mat];
    if (m->flags & MF_CONTROL) {                /* a lever or a button: the beam works it */
        control_hit(tx, ty);
        return 1;
    }
    if (!(m->flags & MF_SOLID) || m->cut == 0)
        return 0;
    if ((m->flags & MF_BURNS) && ticks >= m->cut / 2)
        world_ignite(tx, ty);
    if (m->flags & MF_DOOR) {
        n = joined_tiles(tx, ty, xs, ys);
    } else {
        n = 1;
        xs[0] = tx;
        ys[0] = ty;
    }
    if (ticks >= m->cut) {
        if (m->flags & MF_DOOR)
            break_door(n, xs, ys, ivx, ivy);
        else
            destroy_tile(tx, ty, ivx / 4, ivy / 4);
        return 1;
    }
    left = m->hp - m->hp * ticks / m->cut;      /* at least 1: ticks is less than cut */
    if (left < c->hp)
        for (i = 0; i < n; i++) {
            c = &world[ys[i]][xs[i]];
            k = stage_of(c);
            c->hp = (unsigned char)left;
            if (stage_of(c) != k)
                sheet_mark(xs[i], ys[i]);       /* cracked further: it looks it */
        }
    return 1;
}

/* Is tile (tx, ty), or the air beside it, wet enough to put out fire? (Not on the map's
 * edge.) */
static int doused(int tx, int ty)
{
    return world_any_water && (world_water[ty][tx] >= WATER_DOUSE || world_water[ty - 1][tx] >= WATER_DOUSE
        || world_water[ty + 1][tx] >= WATER_DOUSE || world_water[ty][tx - 1] >= WATER_DOUSE
        || world_water[ty][tx + 1] >= WATER_DOUSE);
}

void world_ignite(int tx, int ty)
{
    Cell *c;

    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1 || doused(tx, ty))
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
    int rx = FIX(tx * TILE + rnd(TILE)), ry = FIX(ty * TILE + rnd(TILE)), rvx = rnd_pm(48),
        rvy = -64 - rnd(192), rlife = 12 + rnd(16);

    particle_spawn(P_FIRE, rx, ry, rvx, rvy, rlife, 0);
}

/* A solid tile that's burning: it chars away and lights its neighbours. */
static void burn_solid(int tx, int ty, Cell *c)
{
    int i, k, nx, ny;
    Cell *n;

    if (!(materials[c->mat].flags & MF_BURNS) || doused(tx, ty)) {
        c->fire = 0;                            /* or water's put it out */
        return;
    }
    fire_particle(tx, ty);
    fire_particle(tx, ty);
    if (rnd(3) == 0) {
        int rx = FIX(tx * TILE + rnd(TILE)), rvx = rnd_pm(32), rvy = -rnd(96),
            rlife = 40 + rnd(40);
        particle_spawn(P_SMOKE, rx, FIX(ty * TILE), rvx, rvy, rlife, 0);
    }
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

    if (world_any_water && world_water[ty][tx] >= WATER_DOUSE) {
        c->fire = 0;
        return 0;
    }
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
    /* d / 3 (up) and d / 5 (sideways or down) for each difference d of two cells' gas (a
     * byte): tables, as a divide by a number not known until it runs is a 386's slowest
     * instruction (43 clocks), and this is every gas cell's every neighbour. */
    static unsigned char share[2][256];
    static int made;
    int i, k, nx, ny, t, start = rnd(4);
    Cell *n;

    if (!made) {
        for (i = 0; i < 256; i++) {
            share[0][i] = (unsigned char)(i / 3);
            share[1][i] = (unsigned char)(i / 5);
        }
        made = 1;
    }

    for (k = 0; k < 4; k++) {
        i = (start + k) & 3;
        nx = tx + nbr_x[i];
        ny = ty + nbr_y[i];
        if (world_solid(nx, ny))
            continue;
        n = &world[ny][nx];
        if (world_any_water && world_water[ny][nx] >= WATER_DEEP)
            continue;                           /* gas doesn't go into water */
        if (n->gas < c->gas) {
            t = share[i != 0][c->gas - n->gas];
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

/* ---- Water (world.h) ---- */

/* Where water is moving, in blocks of 8 by 8 tiles: an update looks only in the blocks
 * woken for it (wet_now), and wakes those it changes for the next (wet_next). A rectangle
 * round all of it, as for fire and gas, swept the still water in the middle of a reservoir
 * every update while its surface fell. */
#define WET_SHIFT 3
#define WET_W (MAX_MAP_W >> WET_SHIFT)
#define WET_H (MAX_MAP_H >> WET_SHIFT)
static unsigned char wet_now[WET_H][WET_W], wet_next[WET_H][WET_W];
static unsigned char flowed[WET_H][WET_W];      /* blocks with flow noted in them */
static int any_wet;                             /* any block in wet_next */
/* The cells whose water (or what's over it) changed since the last update: their look is
 * worked out again, and only theirs. */
static short wnote_x[MAX_MAP_W * MAX_MAP_H], wnote_y[MAX_MAP_W * MAX_MAP_H];
static int wnote_count;
static unsigned char wnoted[MAX_MAP_H][MAX_MAP_W];
/* Each cell's water as it's drawn in the sheet: its height in pixels (in steps of two), and
 * 16 if it has a surface (air above it). When it changes, the cell is drawn again. */
static unsigned char water_look[MAX_MAP_H][MAX_MAP_W];
/* The water that went across each cell sideways in the last update, + to the right. */
static signed char water_flow[MAX_MAP_H][MAX_MAP_W];
static unsigned char water_height[WATER_FULL + 1];     /* an amount's height in pixels */
static unsigned char water_half[WATER_FULL + 1];       /* d / 2, rounded up */
int world_any_water;            /* the level has had water (world.h) */
static int any_acid;            /* the level has acid: else water needn't look for it */

static void wet(int tx, int ty)
{
    wet_next[ty >> WET_SHIFT][tx >> WET_SHIFT] = 1;
    any_wet = 1;
}

/* A cell's water changed: its block, and the next block over if it's on its edge, are
 * looked at in the next update (the cells beside it may move now, and the one below it
 * may have lost its surface or gained one). */
static void note_water(int tx, int ty)
{
    if (!wnoted[ty][tx]) {
        wnoted[ty][tx] = 1;
        wnote_x[wnote_count] = (short)tx;
        wnote_y[wnote_count++] = (short)ty;
    }
}

static void wet_round(int tx, int ty)
{
    note_water(tx, ty);
    note_water(tx, ty + 1);                           /* the one below: its surface, or not */
    wet(tx, ty);
    if ((tx & 7) == 0) wet(tx - 1, ty); else if ((tx & 7) == 7) wet(tx + 1, ty);
    if ((ty & 7) == 0) wet(tx, ty - 1); else if ((ty & 7) == 7) wet(tx, ty + 1);
}

static int look_of(int tx, int ty)
{
    int h = water_height[world_water[ty][tx]];

    if (h == 0)
        return 0;
    if (world_water[ty - 1][tx] == 0 && !world_solid_at[ty - 1][tx])
        h |= 16;                                /* open to the air above: a surface */
    if (world_acid[ty][tx])
        h |= 32;                                /* acid */
    return h;
}

void world_add_water(int tx, int ty, int amount)
{
    unsigned char *w;

    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1 || world_solid_at[ty][tx])
        return;
    w = &world_water[ty][tx];
    *w = (unsigned char)MIN(WATER_FULL, *w + amount);
    world_any_water = 1;
    wet_round(tx, ty);
}

void world_drain(int tx, int ty)
{
    if (tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1 || world_water[ty][tx] == 0)
        return;
    world_water[ty][tx] = 0;
    wet_round(tx, ty);
}

int world_acid_px(int px, int py)
{
    int tx = px >> 3, ty = py >> 3;

    if (!world_any_water || px < 0 || py < 0 || tx >= world_w || ty >= world_h || !world_acid[ty][tx])
        return 0;
    return world_water[ty][tx];
}

int world_water_px(int px, int py)
{
    int tx = px >> 3, ty = py >> 3;

    if (px < 0 || py < 0 || tx >= world_w || ty >= world_h)
        return 0;
    return world_water[ty][tx];
}

int world_water_flow_px(int px, int py)
{
    int tx = px >> 3, ty = py >> 3;

    if (px < 0 || py < 0 || tx >= world_w || ty >= world_h || world_water[ty][tx] < WATER_DOUSE)
        return 0;                               /* a film doesn't push */
    return water_flow[ty][tx];
}

/* A tile's gone: the water round it may move now. */
static void water_wake(int tx, int ty)
{
    int x, y;

    for (y = ty - 1; y <= ty + 1; y++)
        for (x = tx - 1; x <= tx + 1; x++)
            if (x > 0 && y > 0 && x < world_w - 1 && y < world_h - 1 && world_water[y][x])
                wet_round(x, y);
}

/* A puff where acid and water meet, or where acid eats: steam, or fumes. */
static void fizz(int tx, int ty, int colour)
{
    if (rnd(4) == 0) {
        int rx = FIX(tx * TILE + rnd(TILE)), rvx = rnd_pm(32), rvy = -rnd(96), rlife = 20 + rnd(20);
        particle_spawn(P_SMOKE, rx, FIX(ty * TILE + 2), rvx, rvy, rlife, colour);
    }
}

/* t of the liquid in cell (cx, cy) into cell (nx, ny), beside or below it. The same kind
 * adds to what's there; acid and water neutralise each other, amount for amount, and
 * what's left over is whichever there was more of. */
static void pour(int cx, int cy, int nx, int ny, int t)
{
    unsigned char *n = &world_water[ny][nx];
    int k;

    world_water[cy][cx] = (unsigned char)(world_water[cy][cx] - t);
    if (*n == 0) {
        world_acid[ny][nx] = world_acid[cy][cx];
    } else if (world_acid[ny][nx] != world_acid[cy][cx]) {
        k = MIN(t, *n);
        *n = (unsigned char)(*n - k);
        t -= k;
        fizz(nx, ny, C_WHITE);
        if (*n == 0 && t > 0)
            world_acid[ny][nx] = world_acid[cy][cx];
    }
    *n = (unsigned char)MIN(WATER_FULL, *n + t);
}

/* Cells (x, y) and (nx, ny), beside or below each other: if one is acid and the other water,
 * they neutralise each other, amount for amount. */
static void react(int x, int y, int nx, int ny)
{
    unsigned char *c = &world_water[y][x], *n = &world_water[ny][nx];
    int k;

    if (*n == 0 || world_solid_at[ny][nx] || world_acid[ny][nx] == world_acid[y][x])
        return;
    k = MIN(*c, *n);
    *c = (unsigned char)(*c - k);
    *n = (unsigned char)(*n - k);
    fizz(nx, ny, C_WHITE);
    wet_round(x, y);
    wet_round(nx, ny);
}

/* Some of cell c's liquid, at (x, y), across to n, at (nx, y) beside it, if that's lower by
 * WATER_SETTLE or more: half the difference, so that they're level. Returns what went. */
static int level_out(unsigned char *c, unsigned char *n, int x, int y, int nx)
{
    int t;

    if (*n + WATER_SETTLE > *c)
        return 0;
    t = water_half[*c - *n];
    if (any_acid) {
        pour(x, y, nx, y, t);
    } else {                                    /* water only: no kinds to mind */
        *n = (unsigned char)(*n + t);
        *c = (unsigned char)(*c - t);
    }
    return t;
}

/* Acid at (ax, ay) touching tile (tx, ty): it eats it, a hit point now and then, so that a
 * whole tile takes its material's acid ticks; each costs it ACID_SPENT. A door goes all at
 * once when one of its tiles is eaten through; a canister lets its gas out. */
static void eat(int tx, int ty, int ax, int ay)
{
    Cell *c = &world[ty][tx];
    const Material *m = &materials[c->mat];
    int k, n, xs[MAX_DOOR], ys[MAX_DOOR];

    if (m->acid == 0 || c->hp == 0 || tx <= 0 || ty <= 0 || tx >= world_w - 1 || ty >= world_h - 1)
        return;                                 /* it resists acid */
    wet_round(ax, ay);                          /* it's at work: looked at again */
    if (rnd(m->acid / 2) >= m->hp)              /* an update is two ticks */
        return;
    world_water[ay][ax] = (unsigned char)MAX(0, world_water[ay][ax] - ACID_SPENT);
    fizz(tx, ty, C_LGREEN);
    if (c->hp > 1) {
        k = stage_of(c);
        c->hp--;
        if (stage_of(c) != k)
            sheet_mark(tx, ty);                 /* eaten further: it looks it */
        return;
    }
    if (m->flags & MF_DOOR) {
        n = joined_tiles(tx, ty, xs, ys);
        break_door(n, xs, ys, 0, 0);
        return;
    }
    destroy_tile(tx, ty, 0, 0);
    if (m->flags & MF_GAS)
        release_gas(tx, ty);
}

/* One update: from the bottom row up, so water that falls into a row isn't moved again in
 * the same update, and along each row one way and then, next time, the other; only in the
 * blocks woken for it. Each cell with water falls as far as there's room, then levels out
 * each side. Most of a pool's cells are full, with full water or solid round them: they're
 * passed over at once. */
static void update_water(void)
{
    static int dir;
    int x, y, bx, by, k, look, xa, xb, ya, yb, any, step, end, t, side, j, moved, below;
    unsigned char *c, *n;
    Cell *cell;

    if (!any_wet)
        return;
    memcpy(wet_now, wet_next, sizeof wet_now);
    memset(wet_next, 0, sizeof wet_next);
    any_wet = 0;
    dir = !dir;
    step = dir ? 1 : -1;
    for (by = 0; by < WET_H; by++)              /* last update's flow is forgotten */
        for (bx = 0; bx < WET_W; bx++)
            if (flowed[by][bx]) {
                flowed[by][bx] = 0;
                for (y = by << WET_SHIFT; y < (by + 1) << WET_SHIFT; y++)
                    memset(&water_flow[y][bx << WET_SHIFT], 0, 1 << WET_SHIFT);
            }
    for (by = WET_H - 1; by >= 0; by--) {
        for (any = 0, bx = 0; bx < WET_W; bx++)
            any |= wet_now[by][bx];
        if (!any)
            continue;
        ya = MAX(1, by << WET_SHIFT);
        yb = MIN(world_h - 2, ((by + 1) << WET_SHIFT) - 1);
        for (y = yb; y >= ya; y--)
            for (k = 0; k < WET_W; k++) {
                bx = dir ? k : WET_W - 1 - k;
                if (!wet_now[by][bx])
                    continue;
                xa = MAX(1, bx << WET_SHIFT);
                xb = MIN(world_w - 2, ((bx + 1) << WET_SHIFT) - 1);
                if (xa > xb)
                    continue;
                x = dir ? xa : xb;
                end = (dir ? xb : xa) + step;
                for (; x != end; x += step) {
                    c = &world_water[y][x];
                    if (*c == 0)
                        continue;
                    if (world_solid_at[y][x]) { /* a tile where it was: it's gone */
                        *c = 0;
                        wet_round(x, y);
                        continue;
                    }
                    if (any_acid) {         /* acid and water touching: they neutralise */
                        react(x, y, x, y + 1);
                        react(x, y, x - 1, y);
                        react(x, y, x + 1, y);
                        if (*c == 0)
                            continue;
                    }
                    if (any_acid && world_acid[y][x] && *c >= WATER_DOUSE) {    /* acid: it eats */
                        if (world_solid_at[y + 1][x]) eat(x, y + 1, x, y);
                        if (world_solid_at[y][x - 1]) eat(x - 1, y, x, y);
                        if (world_solid_at[y][x + 1]) eat(x + 1, y, x, y);
                        if (*c == WATER_FULL && world_solid_at[y - 1][x]) eat(x, y - 1, x, y);
                    }
                    below = world_solid_at[y + 1][x] ? WATER_FULL : world_water[y + 1][x];
                    if (*c == WATER_FULL && below == WATER_FULL
                            && (world_solid_at[y][x - 1] || world_water[y][x - 1] == WATER_FULL)
                            && (world_solid_at[y][x + 1] || world_water[y][x + 1] == WATER_FULL))
                        continue;               /* full, and nowhere to go (react, above,
                                                 * has seen to any of the other kind) */
                    moved = 0;
                    if (below < WATER_FULL) {   /* down, as far as there's room */
                        n = &world_water[y + 1][x];
                        t = MIN(*c, WATER_FULL - *n);
                        if (any_acid) {
                            pour(x, y, x, y + 1, t);
                        } else {
                            *n = (unsigned char)(*n + t);
                            *c = (unsigned char)(*c - t);
                        }
                        moved = 1;
                        wet_round(x, y + 1);
                        below = *n;
                    }
                    /* Resting on something (a floor, or water that's full), it spreads. */
                    if (*c > 0 && below > WATER_FULL - WATER_SETTLE) {
                        for (j = 0; j < 2; j++) {
                            side = (j == 0) == dir ? -1 : 1;
                            if (world_solid_at[y][x + side])
                                continue;
                            t = level_out(c, &world_water[y][x + side], x, y, x + side);
                            if (t > 0) {
                                water_flow[y][x] = (signed char)CLAMP(water_flow[y][x] + side * t, -127, 127);
                                flowed[by][x >> WET_SHIFT] = 1;
                                moved = 1;
                                wet_round(x + side, y);
                            }
                        }
                        if (*c < WATER_FILM && world_solid_at[y + 1][x]) {
                            *c = 0;             /* a film on the floor: it dries */
                            moved = 1;
                        }
                    }
                    cell = &world[y][x];
                    if (*c >= WATER_DEEP && cell->gas > 0) {    /* gas is pushed up out of it */
                        if (!world_solid_at[y - 1][x]) {
                            world[y - 1][x].gas = (unsigned char)MIN(255, world[y - 1][x].gas + cell->gas);
                            activate(x, y - 1);
                        }
                        cell->gas = 0;
                    }
                    if (*c >= WATER_DOUSE)
                        cell->fire = 0;
                    if (moved)
                        wet_round(x, y);
                }
            }
    }
    /* What's changed to look at is drawn again. */
    for (k = 0; k < wnote_count; k++) {
        x = wnote_x[k];
        y = wnote_y[k];
        wnoted[y][x] = 0;
        if (y >= world_h - 1)
            continue;
        look = look_of(x, y);
        if (look != water_look[y][x]) {
            water_look[y][x] = (unsigned char)look;
            sheet_mark_tile(x, y);
        }
    }
    wnote_count = 0;
}

/* The water as the level starts: its tables, and how it looks. All of it is looked at in
 * the first update: what's level doesn't move, and isn't looked at again till it's let. */
static void reset_water(void)
{
    int x, y;

    for (x = 0; x <= WATER_FULL; x++) {
        /* In steps of two pixels: drawn again half as often as it moves. */
        water_height[x] = (unsigned char)((x * TILE / 2 + WATER_FULL - 1) / WATER_FULL * 2);
        water_half[x] = (unsigned char)((x + 1) / 2);
    }
    memset(wet_next, 0, sizeof wet_next);
    memset(flowed, 0, sizeof flowed);
    any_wet = 0;
    memset(wnoted, 0, sizeof wnoted);
    wnote_count = 0;
    memset(water_flow, 0, sizeof water_flow);
    memset(water_look, 0, sizeof water_look);
    world_any_water = 0;
    any_acid = 0;
    for (y = 1; y < world_h - 1; y++)
        for (x = 1; x < world_w - 1; x++) {
            if (world_water[y][x]) {
                water_look[y][x] = (unsigned char)look_of(x, y);
                wet(x, y);                      /* once, to settle what isn't level */
                world_any_water = 1;
                any_acid |= world_acid[y][x];
            }
        }
}

int world_water_view(int camx, int camy, int *wx, int *wy)
{
    int tx, ty, tx0 = MAX(1, camx >> 3), ty0 = MAX(1, camy >> 3), best = 0, depth, y, off;
    int mid = (camx + SCREEN_W / 2) >> 3, best_off = 1000;
    int tx1 = MIN(world_w - 2, (camx + SCREEN_W) >> 3), ty1 = MIN(world_h - 2, (camy + SCREEN_H) >> 3);

    if (!world_any_water)
        return 0;
    /* Down each column on the screen to its first surface, then the water under it. */
    for (tx = tx0; tx <= tx1; tx++)
        for (ty = ty0; ty <= ty1; ty++) {
            if (!(water_look[ty][tx] & 16))
                continue;
            depth = 0;
            for (y = ty; y < world_h - 1 && world_water[y][tx] > 0; y++)
                depth += water_height[world_water[y][tx]];
            off = ABS(tx - mid);
            if (depth > best || (depth == best && off < best_off)) {   /* nearer the middle */
                best = depth;
                best_off = off;
                *wx = tx * TILE + TILE / 2;
                *wy = ty * TILE + TILE - water_height[world_water[ty][tx]];
            }
            break;
        }
    return best;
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
                {
                    int rx = FIX(falling[i].tx * TILE + rnd(TILE)), rvx = rnd_pm(32);
                    particle_spawn(P_DEBRIS, rx, FIX(falling[i].ty * TILE + TILE), rvx, 0, 40,
                                   C_LBLUE);
                }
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
    if ((++phase & 1) == 0)     /* water moves at half the tick rate */
        update_water();
    if (phase & 3)              /* fire and gas at a quarter */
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

    gfx_rect(nx0, ny0, nx1 - nx0, ny1 - ny0, C_BLUE);
    for (y = first_from(ny0, 8 - (camy & 7), 8); y < ny1; y += 8)
        for (x = dot_x; x < nx1; x += 8)
            gfx_pixel(x, y, C_LBLUE);
    for (x = line_x; x < nx1; x += 40)
        for (y = first_from(ny0, camy & 1, 2); y < ny1; y += 2)
            gfx_pixel(x, y, C_LBLUE);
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
/* Gas: dots, plus contour lines where it crosses 24 and 96, as on a weather map. All of it
 * one colour, so made as one 8x8 pattern (gfx_ink_tile): the dots by the dither's phase. */
static unsigned char gas_dots[9][4][4][8];  /* [level][y phase][x phase]: the pattern */

static void make_gas_dots(void)
{
    int level, py, px, i, j;

    for (level = 1; level <= 8; level++)
        for (py = 0; py < 4; py++)
            for (px = 0; px < 4; px++)
                for (j = 0; j < 8; j += 2)
                    for (i = 0; i < 8; i += 2)
                        if (bayer[(py + j) & 3][(px + i) & 3] < level)
                            gas_dots[level][py][px][j] |= (unsigned char)(0x80 >> i);
}

static void draw_gas(int tx, int ty, int sx, int sy, int gas, int frame)
{
    static const int levels[2] = {24, 96};
    static int made;
    unsigned char rows[8];
    int i, k, th, level = MIN(gas / 12 + 1, 8);

    if (!made) {
        make_gas_dots();
        made = 1;
    }
    memcpy(rows, gas_dots[level][(sy + (frame >> 3)) & 3][sx & 3], 8);
    for (k = 0; k < 2; k++) {
        th = levels[k];
        if (gas < th)
            continue;
        if (world[ty - 1][tx].gas < th && !world_solid(tx, ty - 1))
            rows[0] |= 0xAA;                    /* every other pixel along the top */
        if (world[ty + 1][tx].gas < th && !world_solid(tx, ty + 1))
            rows[7] |= 0xAA;
        if (world[ty][tx - 1].gas < th && !world_solid(tx - 1, ty))
            for (i = 0; i < 8; i += 2) rows[i] |= 0x80;     /* down the left */
        if (world[ty][tx + 1].gas < th && !world_solid(tx + 1, ty))
            for (i = 0; i < 8; i += 2) rows[i] |= 0x01;
    }
    gfx_ink_tile(sx, sy, rows, C_LGREEN);
}

static void draw_flames(int sx, int sy)
{
    /* Glowing points in the tile, and tongues of flame up from it: drawn as two 16-row
     * patterns, the 8 rows above the tile and its own, one for each colour (a later pixel
     * taking over from an earlier one, as drawing them in turn would), then a word a row
     * (gfx_ink_tile). The random numbers are drawn in the same order as ever. */
    unsigned char red[16], yellow[16], bit;
    int k, x, h, r;

    memset(red, 0, sizeof red);
    memset(yellow, 0, sizeof yellow);
    for (k = 0; k < 6; k++) {                   /* points in the tile: rows 8 to 15 */
        int rx = vrnd(8), ry = vrnd(8), ryellow = vrnd(2);

        bit = (unsigned char)(0x80 >> rx);
        r = 8 + ry;
        if (ryellow) {
            yellow[r] |= bit;
            red[r] &= (unsigned char)~bit;
        } else {
            red[r] |= bit;
            yellow[r] &= (unsigned char)~bit;
        }
    }
    for (k = 0; k < 3; k++) {                   /* tongues: red h high, yellow its lower half */
        x = vrnd(8);
        h = 2 + vrnd(6);
        bit = (unsigned char)(0x80 >> x);
        for (r = 8 - h; r < 8; r++) {
            red[r] |= bit;
            yellow[r] &= (unsigned char)~bit;
        }
        for (r = 8 - h / 2; r < 8; r++) {
            yellow[r] |= bit;
            red[r] &= (unsigned char)~bit;
        }
    }
    gfx_ink_tile(sx, sy - 8, red, C_LRED);
    gfx_ink_tile(sx, sy - 8, yellow, C_YELLOW);
    gfx_ink_tile(sx, sy, red + 8, C_LRED);
    gfx_ink_tile(sx, sy, yellow + 8, C_YELLOW);
}

/* A creaking tile: shaking, outlined in red dashes. */
static void draw_creak(int sx, int sy)
{
    /* Every other pixel along the top and the right, and between them along the bottom and
     * the left, as a pattern (gfx_ink_tile). */
    static const unsigned char dashes[8] = {0xAB, 0x80, 0x01, 0x80, 0x01, 0x80, 0x01, 0xD5};

    gfx_ink_tile(sx, sy, dashes, C_LRED);
}

void world_draw_paper(int camx, int camy)
{
    int tx, ty, tx0 = camx >> 3, ty0 = camy >> 3, sx, sy, tx_a, tx_b, ty_a, ty_b;
    int ox = -(camx & 7), oy = -(camy & 7);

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
            gfx_pixel(sx + 4, sy, C_LBLUE);
            gfx_pixel(sx, sy + 4, C_LBLUE);
            gfx_pixel(sx + 4, sy + 4, C_LBLUE);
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
 * Only its own pixels: what's behind shows between them. A timber prop is white, and
 * wedged: a bar across. */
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
    int hp3 = c->hp * 3, most = materials[c->mat].hp;

    if (materials[c->mat].armour == 0)
        return 0;
    /* hp * 3 / most: 2 or more is whole, 1 cracked, 0 badly; as comparisons, as a divide
     * is 43 clocks on a 386, and this is every tile drawn into the sheet, and shaking. */
    return hp3 >= 2 * most ? 0 : hp3 >= most ? 1 : 2;
}

int world_tile_opaque(int tx, int ty)
{
    int m;

    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return 0;
    m = world[ty][tx].mat;
    return m != M_EMPTY && !IS_FRAME(m);
}

/* Water in a tile, as a section shows it: a line where its surface is, and short dashes,
 * staggered, below it, fixed to the world; acid has dots, as bubbles, and is light green.
 * Each look (height, surface, acid: 64 of them), for even and odd columns, made once. */
static unsigned char water_rows[64][2][8];
static int water_rows_made;

static void make_water_rows(void)
{
    int look, odd, r, top;
    unsigned char *rows;

    for (look = 0; look < 64; look++)
        for (odd = 0; odd < 2; odd++) {
            rows = water_rows[look][odd];
            top = TILE - (look & 15);
            for (r = 0; r < TILE; r++) {
                if (r < top)
                    rows[r] = 0;
                else if (r == top && (look & 16))
                    rows[r] = 0xFF;
                else if (look & 32)
                    rows[r] = (unsigned char)((r & 3) == 1 ? 0x44 : (r & 3) == 3 ? 0x11 : 0x00);
                else if ((r & 3) == 1)
                    rows[r] = (unsigned char)(odd ? 0x0E : 0x00);
                else if ((r & 3) == 3)
                    rows[r] = (unsigned char)(odd ? 0x00 : 0xE0);
                else
                    rows[r] = 0;
            }
        }
    water_rows_made = 1;
}

static void draw_water(int tx, int sx, int sy, int look)
{
    if (!water_rows_made)
        make_water_rows();
    gfx_ink_tile(sx, sy, water_rows[look][tx & 1], (look & 32) ? C_LGREEN : C_LCYAN);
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
            if (water_look[ty][tx])                 /* water: under a frame, in air */
                draw_water(tx, sx, sy, water_look[ty][tx]);
            if (IS_FRAME(c->mat))                   /* a pillar, over what's behind */
                draw_frame(sx, sy, 0, c->mat == M_PROP);
            else if (c->mat != M_EMPTY)
                gfx_tile_packed(sx, sy, tile_planes[c->mat][stage_of(c)][c->edges]);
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
                if (c->fire)                        /* a timber prop alight */
                    draw_flames(sx, sy);
                continue;
            }
            if (c->mat != M_EMPTY) {
                if (c->creaking) {                  /* shaking, outlined in red */
                    sx += vrnd_pm(1);
                    gfx_tile_packed(sx, sy, tile_planes[c->mat][stage_of(c)][c->edges]);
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
