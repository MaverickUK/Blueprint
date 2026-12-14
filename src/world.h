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
    M_PANE, M_THICK_GLASS, M_ALUMINIUM, M_FRAME, M_BELT_LEFT, M_BELT_RIGHT, M_CONCRETE,
    M_MIRROR_UP, M_MIRROR_DOWN, M_MIRROR,
    M_LEVER, M_LEVER_ON, M_BUTTON, M_BUTTON_ON, M_GATE,    /* control.h: placed by @ lines */
    M_BELT_STOP,                    /* a belt a control has stopped (control.h) */
    M_PROP,                         /* a timber prop: a frame of wood, in a mine */
    M_COUNT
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
#define MF_MIRROR 128   /* turns the laser (weapon.c): never cut by it, but a bullet breaks it */
#define MF_CONTROL 256  /* a lever or a button (control.h): a hit works it, and nothing breaks it */
#define MF_GATE   512   /* a powered door or hatch (control.h): it opens and shuts, nothing breaks
                         * it, and it bears no load, so opening it never moves the structure */

typedef struct {
    const char *name;
    char symbol;                    /* in the level file */
    unsigned char colour, detail;   /* the tile's two colours */
    unsigned char hp;               /* hit points of a whole tile */
    unsigned char armour;           /* 0: indestructible; else bullet and blast damage / armour */
    unsigned char span;             /* how many tiles it reaches out (or hangs down) from support */
    unsigned char cut;              /* ticks of laser a whole tile takes to cut through; 0: never */
    unsigned short acid;            /* ticks a cell of acid touching it takes to eat a whole
                                     * tile away; 0: it resists acid (world.h, Acid) */
    unsigned short flags;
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

extern Cell world[MAX_MAP_H][MAX_MAP_W];
extern int world_w, world_h;        /* the level's size in tiles */
/* /CHECKREACH: after each repair of the structure's reaches, the whole search too, and the
 * tiles where they differ counted (world.c). */
extern int world_check_reach;
extern long world_reach_failures;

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
                                                     * '2'-'6' a weapon, '7' the laser, '8' TNT, '+' health, '=' shield, 'j' fuel (pickup.h) */
#define MAX_SPAWNS 64
extern Spawn spawns[MAX_SPAWNS];
extern int spawn_count;

/* The level's title block, as on a drawing sheet: from the level file's @ lines, such as
 * "@TITLE TEST RANGE" or "@RULER 12 M". Empty strings are left out of the block. */
typedef struct {
    char title[20], number[16], sheet[16], scale[16], rev[8], date[16];
    int ruler;                      /* pixels in one step of the scale bar; 0: no bar */
    int ruler_units;                /* how many units a step is: "@RULER 12 5 CM" is 12 pixels
                                     * to 5 cm (1 if it's left out, as in "12 M") */
    char unit[8];                   /* that unit, such as M */
    /* For the missions (mission.h): "@REACH x y THE ROOF" is a place to get to, "@ITEM x y
     * HARD DRIVE" a thing to fetch and bring back to the start, "@CLOCK 240" the seconds
     * allowed against the clock. x 0 means there's none (no level's reach is on its edge). */
    int reach_x, reach_y, item_x, item_y, clock;
    char reach[16], item[16];
    /* "@WEAPONS FIXED": each weapon spot holds the weapon its digit names (2 the shotgun ...
     * 6 grenades), for a level that teaches them in order. Otherwise they're chosen. */
    int fixed_weapons;
    /* "@WEAPONS ONLY TNT": that weapon, by name, and no other, not even the pistol, and it
     * never runs out: for a level that teaches it. The weapon + 1; 0 if there's none. */
    int sole_weapon;
    /* "@GRAVITY 25": gravity at 25 percent of what it is everywhere else (100 if there's
     * none): in orbit, recoil is how you get about. */
    int gravity;
    /* "@VACUUM": outside the back walls (':') there's no air. Break a hole from inside to
     * out, or open a gate there, and the air rushes through it for a few seconds, pulling
     * everything loose with it: a breach (world_suction). */
    int vacuum;
    /* "@EDGES OPEN": the map's edges aren't bedrock but open space, and what goes off them
     * (within EDGE_LOST of the edge) is lost: a body dies, a piece or a shot is gone. For
     * the space station, where you can fall off into orbit. */
    int open_edges;
} LevelInfo;
extern LevelInfo level_info;

/* On a level with open edges, is world pixel (px, py) off the sheet: within EDGE_LOST of
 * its edge, where it's lost? Beyond the map counts as solid (world_solid), so what's lost
 * is taken out before it can stand on that. A level without them asks nothing. */
#define EDGE_LOST (2 * TILE)
int world_off_edge(int px, int py);
#define WORLD_OFF_EDGE(px, py) (level_info.open_edges && world_off_edge(px, py))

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
    int w, lines;                   /* its size, measured as it's read: the longest line, in
                                     * pixels, and how many lines */
} LevelNote;
#define MAX_LEVEL_NOTES 24
extern LevelNote level_notes[MAX_LEVEL_NOTES];
extern int level_note_count;

/* A length of px pixels in the level's units, into buf: "4.0 M", or "120 MM" when the
 * ruler counts in tens or more of them; with plus, signed ("+10.6 M"). Pixels, if the
 * level has no ruler. 16 characters at most. */
void world_length(char *buf, int px, int plus);

int  world_load(const char *path);
/* Just the title block of the level in path, for the level register. 0 if there's no file. */
/* Gravity, out of 256: from @GRAVITY. GRAV(g) is the pull g (fixed px/tick/tick) on this
 * level: everything that falls uses it, so a grenade's arc is still worked out right. */
extern int world_gravity;
#define GRAV(g) (((g) * world_gravity) >> 8)

/* Breaches (@VACUUM levels): the pull on something at pixel (px, py) towards a breach near
 * it (or, through the hole, on outwards), added to (*vx, *vy) (fixed point); how hard it
 * pulled, 0 if not at all. world_breaches is how many are open, so it costs nothing to ask
 * when there are none. */
extern int world_breaches;
int  world_suction(int px, int py, int *vx, int *vy);

int  world_peek(const char *path, LevelInfo *li);  /* 0 if it can't; keeps a copy for world_reset */
void world_reset(void);             /* back to the level as loaded */
void world_as_built(void);          /* then, the controls placed: the structure as built */

/* Which tiles are solid, a byte each, 1 for solid: kept in step with world[] (world_reset
 * makes it, remove_tile clears a tile: the only two places a tile's material changes), so
 * that asking is one look, not the tile, its material and a table. Rows are 256 wide (a
 * shift), and everything off the map is 1: off the map counts as solid. /CHECKCELLS checks
 * it against world[] every frame (world_check_kept). particles.asm reads it too. */
#define SOLID_ROW 256
extern unsigned char world_solid_at[MAX_MAP_H][SOLID_ROW];
extern unsigned char world_solid_mat[M_COUNT];      /* 1 for each material that's solid */
static __inline int world_solid(int tx, int ty)
{
    return (unsigned)tx >= SOLID_ROW || (unsigned)ty >= MAX_MAP_H ? 1 : world_solid_at[ty][tx];
}
#define world_solid_px(px, py) world_solid((px) >> 3, (py) >> 3)
#define WORLD_SOLID_PX(px, py) world_solid_px(px, py)     /* (the same, now) */
long world_check_kept(void);        /* /CHECKCELLS: tiles world_solid_at or the dims bits have wrong */

/* The dimensions' edges (annotate.c): the tiles of a measured material (steel, stone,
 * brick, wood, concrete, aluminium: not bedrock, doors, glass or canisters) with air below
 * them, along each row (bit x of world_dims_down[y]); and with air to their left, or right,
 * down each column (bit y of world_dims_left[x], world_dims_right[x]). Kept by set_edges,
 * the one place a tile's edges change, so finding the dimensions needn't look at every
 * tile on the screen. /CHECKCELLS checks them against world[] (in world_check_kept). */
#define DIM_ROW_WORDS ((MAX_MAP_W + 31) / 32)
#define DIM_COLUMN_WORDS ((MAX_MAP_H + 31) / 32)
extern unsigned world_dims_down[MAX_MAP_H][DIM_ROW_WORDS];
extern unsigned world_dims_left[MAX_MAP_W][DIM_COLUMN_WORDS];
extern unsigned world_dims_right[MAX_MAP_W][DIM_COLUMN_WORDS];
#define WORLD_BIT(bits, i) (((bits)[(i) >> 5] >> ((i) & 31)) & 1)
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
/* The laser on tile (tx, ty), for the ticks'th tick (counting from 1): armour or not, the
 * tile loses hit points in step, and goes when ticks reaches its material's cut. Wood
 * catches fire halfway. (ivx, ivy) is the beam's way, for the debris. Returns 0 if it's
 * nothing the laser cuts. world_heat_done says how many ticks a tile has had, from what
 * it has left, so a beam coming back to a tile carries on where it left off. */
int  world_heat(int tx, int ty, int ticks, int ivx, int ivy);
int  world_heat_done(int tx, int ty);
void world_add_gas(int tx, int ty, int amount);

/* Water: an amount in each cell of air (world_water), WATER_FULL a full tile. Every other tick, where it's
 * moving (a quiet pool costs nothing), it falls into the cell below as far as that has
 * room, and what can't fall levels out with the cells beside it, if they're lower by at
 * least WATER_SETTLE. No pressure: it finds its level in a pool and pours over edges, but
 * doesn't climb a U-bend. It puts out fire, pushes gas up out of it, and pushes what's in
 * it the way it flows. It's drawn into the sheet (sheet.h), like a tile: a cell is drawn
 * again only when its height, to the pixel, or its surface changes. '~' in a level file is
 * a cell full of it (in the main layer; in the background layer, it's the sea). */
#define WATER_FULL      255
/* Each cell's water, in an array of its own beside the map: a byte in each Cell made it 8
 * bytes, not 7, and that alone cost every scene 1-2% at 386 speed, water or none. */
extern unsigned char world_water[MAX_MAP_H][MAX_MAP_W];
#define WATER_SETTLE    3           /* lower than this by less, and it doesn't flow sideways */
#define WATER_FILM      16          /* less than this on a floor dries: half a pixel */
#define WATER_DEEP      128         /* a cell this full counts as under water */
#define WATER_DOUSE     64          /* this much in a cell puts out fire in it and by it */
/* Drowning: a body with its head under water holds its breath WATER_BREATH ticks, then
 * loses WATER_DROWN hit points every WATER_DROWN_EVERY; out of it, it gets its breath back
 * WATER_GASP times as fast. */
#define WATER_BREATH    420
#define WATER_DROWN     8
#define WATER_DROWN_EVERY 20
#define WATER_GASP      4
/* The level has (or has had) water: where it hasn't, nothing need ask about it. */
extern int world_any_water;
/* Acid: the same liquid, flowing the same way (world_water is a cell's liquid, of either
 * kind), and world_acid says it's acid. Where acid and water meet they neutralise each
 * other, amount for amount. It eats the tiles it touches (below, beside, and above if it's
 * full), each material at its own rate (materials[].acid), spending ACID_SPENT of itself
 * for each hit point it eats; glass, concrete and bedrock resist it, which is why it's kept
 * in glass. It burns a body in it, ACID_BURN every ACID_BURN_EVERY ticks. '%' in a level
 * file is a tile full of it. */
extern unsigned char world_acid[MAX_MAP_H][MAX_MAP_W];
#define ACID_SPENT      3
#define ACID_BURN       6
#define ACID_BURN_EVERY 10
int  world_acid_px(int px, int py); /* the acid in the cell at a pixel: 0 if it's water, or none */
void world_add_water(int tx, int ty, int amount);
void world_drain(int tx, int ty);   /* a drain at tile (tx, ty): its water goes */
int  world_water_px(int px, int py); /* the water in the cell at a pixel */
/* How hard the water at a pixel flows sideways, and which way: the water that went across
 * its cell in the last update, + to the right; 0 where there's less than WATER_DOUSE. */
int  world_water_flow_px(int px, int py);
/* The deepest water the camera at (camx, camy) sees: where its surface is, world pixels,
 * and how deep it is there, pixels; 0 if it sees none. Looked for now and then: drawing's. */
int  world_water_view(int camx, int camy, int *x, int *y);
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
 *   @FURNACE x y      a furnace's mouth, tiles (x, y) to (x+1, y+1): fire, all the time
 *   @TAP x y          a pipe at tile (x, y), pouring water into it, all the time
 *   @DRAIN x y        a drain in tile (x, y): water that reaches it goes
 * Each may end with a channel (control.h), "@TAP 45 10 D": then it only works while D is on
 * ("!D": while it's off). */
typedef struct { char kind; int tx, ty, a; int channel, invert; } MachineSpec;
#define MAX_MACHINES 16
extern MachineSpec machine_specs[MAX_MACHINES];
extern int machine_count;

/* A span in danger: tile (tx, ty) has been damaged (something beside it broke, or its
 * support is now further away) and reaches as far as it can. */
int  world_stressed(int tx, int ty);
/* A body's foot is on pixel (px, py): if the span under it is in danger, it gives way. */
void world_stand(int px, int py);

/* Tile (tx, ty) made material m, quietly: not broken or built, so the structure isn't asked
 * (only for materials that bear no load: gates, and controls changing their look). Its
 * outline, the sheet and any water there are kept in step. */
void world_set_tile(int tx, int ty, int m);
/* Belt tile (tx, ty) running left (-1), right (1), or stopped (0), its damage kept: for
 * a control (control.h). Nothing, if it isn't a belt any more (it's been broken). */
void world_set_belt(int tx, int ty, int dir);

/* A falling block of material m landing at (x, y), fixed point: it shatters. */
void world_shatter(int x, int y, int m, int vx);

void world_update(void);            /* collapse, fire, gas and water: call once a tick */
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
