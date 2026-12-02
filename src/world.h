/* world.h: the level, a grid of 8x8 tiles, each made of a material.
 *
 * Materials have a strength: hit points, and armour that divides any bullet or blast
 * damage, so weak weapons do nothing to strong walls. Tiles need support: anything cut
 * off from the bedrock creaks, then falls. Each cell also holds fire and gas: wood burns
 * and spreads it, gas drifts and explodes when fire reaches it.
 */
#ifndef WORLD_H
#define WORLD_H

#define TILE 8
#define MAX_MAP_W 160
#define MAX_MAP_H 64

enum {
    M_EMPTY, M_BEDROCK, M_STEEL, M_STONE, M_BRICK, M_WOOD, M_GLASS, M_DOOR, M_CANISTER,
    M_PANE, M_THICK_GLASS, M_ALUMINIUM, M_FRAME, M_BELT_LEFT, M_BELT_RIGHT, M_CONCRETE, M_COUNT
};

#define MF_SOLID  1
#define MF_BURNS  2     /* catches fire */
#define MF_DOOR   4     /* all the door tiles that touch share damage, and break as one */
#define MF_GAS    8     /* lets out gas when broken */
#define MF_NOEDGE 16    /* drawn without an outline (a canister is round) */
#define MF_PANE   32    /* glass: drawn as panes, and the whole pane shatters at once */
#define MF_FRAME  64    /* structure you pass through: it bears load (as a ring frame in a
                         * fuselage holds the roof up), but bodies, bullets and gas go
                         * through it, and only a blast breaks it. Drawn as a pillar */

typedef struct {
    const char *name;
    char symbol;                    /* in the level file */
    unsigned char colour, detail;   /* the tile's two colours */
    unsigned char hp;               /* hit points of a whole tile */
    unsigned char armour;           /* 0: indestructible; else bullet and blast damage / armour */
    unsigned char span;             /* how many tiles it reaches out (or hangs down) from support */
    unsigned char flags;
    unsigned char pattern[8];       /* 8x8 bits: 1 is the detail colour; for glass, pattern[0]
                                     * is which of the 8 columns (or rows) are its panes */
} Material;

extern const Material materials[M_COUNT];

typedef struct {
    unsigned char mat;
    unsigned char hp;
    unsigned char fire;     /* solid: burning if not 0; air: flames, counting down */
    unsigned char gas;      /* air only: how dense */
    unsigned char edges;    /* EDGE_ bits: the sides that face air, and are outlined */
    unsigned char anchor;   /* floating when the level loaded: it stays up regardless */
    unsigned char creaking; /* lost its support: about to fall */
} Cell;

#define EDGE_UP    1
#define EDGE_DOWN  2
#define EDGE_LEFT  4
#define EDGE_RIGHT 8

/* Exposed structural edges used by dimension labels. Undersides run along rows,
 * faces down columns, with one bit per tile in each direction. */
/* The dimension renderer consumes these flags when it rebuilds an edge line. */
extern unsigned char dim_down_dirty[MAX_MAP_H], dim_left_dirty[MAX_MAP_W], dim_right_dirty[MAX_MAP_W];
extern unsigned world_undersides[MAX_MAP_H][(MAX_MAP_W + 31) / 32];
extern unsigned world_left_faces[MAX_MAP_W][(MAX_MAP_H + 31) / 32];
extern unsigned world_right_faces[MAX_MAP_W][(MAX_MAP_H + 31) / 32];

extern Cell world[MAX_MAP_H][MAX_MAP_W];
extern int world_w, world_h;        /* the level's size in tiles */

/* What kind of damage: armour counts against bullets and blasts; fire hurts only what burns. */
enum { DMG_BULLET, DMG_BLAST, DMG_FIRE };

#define GAS_IGNITE 6        /* gas at least this dense catches fire */
#define GAS_BLAST  40       /* and at least this dense explodes when it does */
/* Gas chokes: a body with its head in gas at least GAS_CHOKE dense loses
 * 1 + density / GAS_CHOKE_PER hit points every GAS_CHOKE_EVERY ticks. Going up, it kills
 * whoever is in it: GAS_KILL damage to a body in a cell that explodes. */
#define GAS_CHOKE        4
#define GAS_CHOKE_EVERY 10
#define GAS_CHOKE_PER   12
#define GAS_KILL        200

typedef struct { char kind; int tx, ty; } Spawn;    /* 'P' player, 'g' grunt, 'b' brute, 'T' the walker, TW-1,
                                                     * '2'-'6' a weapon, '+' health, '=' shield, 'j' fuel (pickup.h) */
#define MAX_SPAWNS 64
extern Spawn spawns[MAX_SPAWNS];
extern int spawn_count;

/* The level's title block, as on a drawing sheet: from the level file's @ lines, such as
 * "@TITLE TEST RANGE" or "@RULER 12 M". Empty strings are left out of the block. */
typedef struct {
    char title[20], number[16], sheet[16], scale[16], rev[8], date[16];
    int ruler;                      /* pixels in one unit of the scale bar; 0: no bar */
    char unit[8];                   /* that unit, such as M */
    /* For the missions (mission.h): "@REACH x y THE ROOF" is a place to get to, "@ITEM x y
     * HARD DRIVE" a thing to fetch and bring back to the start, "@CLOCK 240" the seconds
     * allowed against the clock. x 0 means there's none (the edges are always bedrock). */
    int reach_x, reach_y, item_x, item_y, clock;
    char reach[16], item[16];
    /* "@WEAPONS FIXED": each weapon spot holds the weapon its digit names (2 the shotgun ...
     * 6 grenades), for a level that teaches them in order. Otherwise they're chosen. */
    int fixed_weapons;
} LevelInfo;
extern LevelInfo level_info;

/* Words drawn on the level, as on a drawing: "@LABEL x y TEXT" names a room, centred on
 * tile (x, y); "@DATUM x y NAME" is a level marker on the top of floor tile row y, from
 * tile x, giving that floor's height above the lowest datum ("SECOND +10.6 M"). */
typedef struct {
    int tx, ty;
    int datum;                      /* 1: a level marker; 0: a label */
    char text[24];
} Caption;
#define MAX_CAPTIONS 32
extern Caption captions[MAX_CAPTIONS];
extern int caption_count;

/* A note on the drawing: "@NOTE x y ax ay FIRST LINE|SECOND LINE ...", its text from the
 * top left of tile (x, y), the first line in white, and a leader line from it to tile
 * (ax, ay), or none if ax is 0. */
typedef struct {
    int tx, ty, ax, ay;
    char text[160];
} LevelNote;
#define MAX_LEVEL_NOTES 24
extern LevelNote level_notes[MAX_LEVEL_NOTES];
extern int level_note_count;

int  world_load(const char *path);
/* Just the title block of the level in path, for the level register. 0 if there's no file. */
int  world_peek(const char *path, LevelInfo *li);  /* 0 if it can't; keeps a copy for world_reset */
void world_reset(void);             /* back to the level as loaded */

int  world_solid(int tx, int ty);                   /* outside the map counts as solid */
#define world_solid_px(px, py) world_solid((px) >> 3, (py) >> 3)
/* The same as world_solid_px, inline, for loops that ask it hundreds of times a tick (the
 * particles): 1 for each material that's solid, made by world_reset. Its arguments are
 * used more than once, so they must have no side effects. */
extern unsigned char world_solid_mat[M_COUNT];
/* Padded rows let the particle loop address solidity with a single shift.
 * The unused portion of each row is solid, including space beyond the map. */
#define PARTICLE_ROW 256
#if MAX_MAP_W > PARTICLE_ROW
#error Particle solidity rows are smaller than the map
#endif
extern unsigned char particle_solid[MAX_MAP_H][PARTICLE_ROW];
/* world_solid, inline, for everything outside world.c: the same answer from that grid (it's
 * kept in step with the tiles, and its padding is solid, as outside the map is). The call
 * and its four compares cost a 486 without a cache some 60 clocks, hundreds of times a
 * frame. Its arguments are used twice, so they must have no side effects. */
#ifndef WORLD_SOLID_IS_A_CALL
#define world_solid(tx, ty)     ((unsigned)(tx) >= PARTICLE_ROW || (unsigned)(ty) >= MAX_MAP_H ? 1 : particle_solid[ty][tx])
#endif
#define WORLD_SOLID_PX(px, py) \
    ((unsigned)((px) >> 3) >= (unsigned)world_w || (unsigned)((py) >> 3) >= (unsigned)world_h \
     ? 1 : world_solid_mat[world[(py) >> 3][(px) >> 3].mat])
int  world_box_free(int cx, int cy, int hw, int hh);   /* pixels: centre and half sizes */

/* Moves a box (centre in fixed point, half sizes in pixels) by its velocity, stopping
 * at solid tiles: the velocity along a blocked axis becomes 0. Returns HIT_ flags. */
#define HIT_LEFT  1
#define HIT_RIGHT 2
#define HIT_UP    4
#define HIT_DOWN  8
int  world_move_box(int *x, int *y, int *vx, int *vy, int hw, int hh);

/* Damages tile (tx, ty); (ivx, ivy) is which way the hit was going, for the debris.
 * Returns 1 if it did any damage. */
int  world_damage(int tx, int ty, int dmg, int kind, int ivx, int ivy);
void world_ignite(int tx, int ty);
void world_add_gas(int tx, int ty, int amount);
int  world_fire_px(int px, int py);  /* the fire in the cell at a pixel */
int  world_gas_px(int px, int py);   /* the gas in the cell at a pixel: how dense */
void world_flame(int tx, int ty);    /* flames in the air of tile (tx, ty), kept alight */
/* A conveyor belt under pixel (px, py): -1 or 1, the way it carries; 0 if none. */
int  world_belt_px(int px, int py);
#define BELT_SPEED 140              /* how fast a belt carries what's on it, fixed px/tick */

/* Machines, from the level's @ lines (machine.h works them):
 *   @PRESS x y drop   a press: its housing on tiles x to x+2 of row y, its ram dropping
 *                     drop tiles below that, and back
 *   @LEAK x y         a broken pipe at tile (x, y), letting out gas, all the time
 *   @FURNACE x y      a furnace's mouth, tiles (x, y) to (x+1, y+1): fire, all the time */
typedef struct { char kind; int tx, ty, a; } MachineSpec;
#define MAX_MACHINES 16
extern MachineSpec machine_specs[MAX_MACHINES];
extern int machine_count;

/* A span in danger: tile (tx, ty) has been damaged (something beside it broke, or its
 * support is now further away) and reaches as far as it can. */
int  world_stressed(int tx, int ty);
/* A body's foot is on pixel (px, py): if the span under it is in danger, it gives way. */
void world_stand(int px, int py);

/* A falling block of material m landing at (x, y), fixed point: it shatters. */
void world_shatter(int x, int y, int m, int vx);

void world_update(void);            /* collapse, fire and gas: call once a tick */
void world_draw_paper(int camx, int camy);          /* the paper, and back walls indoors */
/* The tiles as they stand: what sheet.c keeps, drawn once (and again where they change). */
void world_draw_tiles(int camx, int camy);
/* What moves over them, each frame: creaking tiles shaking, the belts' chevrons, fire, gas. */
void world_draw_overlay(int camx, int camy, int frame);
/* Is tile (tx, ty) drawn solid in the sheet, covering what's behind it? */
int  world_tile_opaque(int tx, int ty);

/* The level's background layer (after "@BACK" in the level file): a character a tile, 0
 * where there's nothing. What the characters mean is in prop.c. */
extern unsigned char backdrop[MAX_MAP_H][MAX_MAP_W];

/* Goes up whenever the structure changes (a tile goes, or support is worked out again), so
 * what's worked out from it can be kept until then. */
extern unsigned world_version;

/* What world_draw saw on the screen, for the annotations: the densest gas, and a tile
 * that's creaking. World pixels. */
typedef struct {
    int gas, gas_x, gas_y;
    int creaking, creak_x, creak_y;
} WorldView;
extern WorldView world_view;

#endif
