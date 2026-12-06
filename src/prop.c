/* prop.c: the background drawings and the furniture. See prop.h. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "gib.h"
#include "body.h"
#include "prop.h"
#include "sheet.h"

/* A prop is drawn from a little list of strokes, in pixels from its anchor: the middle of
 * the floor it stands on (y up is negative), or of the ceiling it hangs from (y down is
 * positive). Each stroke is an op and four numbers. */
enum { S_END, S_LINE, S_BOX, S_CIRCLE, S_LAMP, S_ARC };
/*  S_LINE   x0 y0 x1 y1
 *  S_BOX    x  y  w  h      an outline
 *  S_CIRCLE x  y  r  -
 *  S_LAMP   x  y  r  -      a circle with a cross in it: a light, as on an electrical plan
 *  S_ARC    x  y  r  -      the top half of a circle */

static const signed char tree[] = {
    S_LINE, -1, 0, -1, -14,  S_LINE, 1, 0, 1, -14,
    S_CIRCLE, 0, -24, 9, 0,  S_CIRCLE, -7, -17, 6, 0,  S_CIRCLE, 7, -17, 6, 0,  S_END
};
static const signed char lamppost[] = {
    S_LINE, -2, 0, 2, 0,  S_LINE, 0, 0, 0, -32,  S_LINE, 0, -32, 5, -32,
    S_BOX, 3, -31, 5, 3,  S_LAMP, 5, -25, 2, 0,  S_END
};
static const signed char ceiling_light[] = {
    S_LINE, 0, 0, 0, 4,  S_LAMP, 0, 8, 3, 0,  S_END
};
static const signed char picture[] = {
    S_BOX, -6, -20, 12, 9,  S_LINE, -5, -12, -1, -16,  S_LINE, -1, -16, 2, -13,
    S_LINE, 2, -13, 5, -15,  S_END
};
static const signed char bookcase[] = {
    S_BOX, -7, -22, 14, 22,  S_LINE, -6, -15, 6, -15,  S_LINE, -6, -8, 6, -8,
    S_LINE, -5, -16, -5, -21,  S_LINE, -3, -16, -3, -20,  S_LINE, -1, -16, -1, -21,
    S_LINE, 2, -9, 2, -14,  S_LINE, 4, -9, 4, -13,  S_END
};
static const signed char plant[] = {
    S_LINE, -3, -5, 3, -5,  S_LINE, -3, -5, -2, 0,  S_LINE, 3, -5, 2, 0,  S_LINE, -2, 0, 2, 0,
    S_LINE, 0, -5, -4, -12,  S_LINE, 0, -5, 0, -14,  S_LINE, 0, -5, 4, -11,  S_END
};
/* A cloud, drawn as a drawing's revision cloud: a row of scallops on a flat base. */
static const signed char cloud[] = {
    S_LINE, -20, 0, 20, 0,  S_ARC, -16, 0, 4, 0,  S_ARC, -8, 0, 5, 0,  S_ARC, 1, -1, 7, 0,
    S_ARC, 10, 0, 5, 0,  S_ARC, 17, 0, 3, 0,  S_END
};
static const signed char perched_bird[] = {
    S_LINE, -2, -2, 1, -2,  S_LINE, 2, -3, 2, -3,  S_LINE, -3, -3, -2, -2,
    S_LINE, -1, -1, -1, 0,  S_END
};

static const signed char locker[] = {         /* an overhead locker, hung from the ceiling */
    S_BOX, -7, 0, 14, 6,  S_LINE, -6, 4, 6, 4,  S_END
};
static const signed char jet_engine[] = {     /* a wing, end on, and an engine hung under it */
    S_LINE, -34, 0, 34, 0,  S_LINE, -34, 3, 34, 1,  S_LINE, 0, 3, 0, 6,
    S_BOX, -14, 6, 28, 11,  S_LINE, -14, 8, -17, 8,  S_LINE, -14, 15, -17, 15,
    S_LINE, -17, 8, -17, 15,  S_LINE, 14, 8, 19, 11,  S_LINE, 14, 15, 19, 12,  S_END
};
static const signed char gear[] = {           /* a landing gear's wheels */
    S_CIRCLE, -5, -4, 4, 0,  S_CIRCLE, 5, -4, 4, 0,  S_LINE, -5, -4, 5, -4,  S_END
};
static const signed char tower[] = {          /* an airport's control tower */
    S_LINE, -4, 0, -4, -60,  S_LINE, 4, 0, 4, -60,  S_LINE, -8, 0, 8, 0,
    S_BOX, -11, -72, 22, 12,  S_LINE, -11, -66, 11, -66,  S_LINE, -12, -73, 12, -73,
    S_LINE, 0, -73, 0, -84,  S_LAMP, 0, -86, 2, 0,  S_END
};
static const signed char helm[] = {           /* a ship's wheel */
    S_CIRCLE, 0, -13, 6, 0,  S_LINE, -8, -13, 8, -13,  S_LINE, 0, -21, 0, -5,  S_LINE, 0, -5, 0, 0,
    S_LINE, -3, 0, 3, 0,  S_END
};
static const signed char lifebuoy[] = {
    S_CIRCLE, 0, -13, 5, 0,  S_CIRCLE, 0, -13, 2, 0,  S_END
};
static const signed char mast[] = {           /* a radar mast */
    S_LINE, 0, 0, 0, -32,  S_LINE, -6, -24, 6, -24,  S_BOX, -9, -31, 18, 3,
    S_LAMP, 0, -36, 2, 0,  S_END
};
static const signed char crane[] = {          /* a lattice crane: tower, jib, hook */
    S_LINE, -3, 0, -3, -56,  S_LINE, 3, 0, 3, -56,  S_LINE, -3, -14, 3, -28,
    S_LINE, 3, -28, -3, -42,  S_LINE, -3, -42, 3, -56,  S_LINE, -24, -56, 64, -56,
    S_LINE, 3, -62, 64, -56,  S_LINE, -3, -62, -24, -56,  S_LINE, -3, -62, 3, -62,
    S_BOX, -26, -55, 7, 6,  S_LINE, 56, -56, 56, -30,  S_BOX, 54, -30, 5, 4,  S_END
};
static const signed char flare[] = {          /* a flare stack: its flame drawn as it burns */
    S_LINE, -2, 0, -2, -64,  S_LINE, 2, 0, 2, -64,  S_LINE, -2, -16, 2, -32,
    S_LINE, 2, -32, -2, -48,  S_LINE, -2, -48, 2, -64,  S_LINE, -4, -64, 4, -64,  S_END
};
static const signed char cabin_window[] = {  /* seen on the far wall of a cutaway cabin */
    S_LINE, -2, -12, 2, -12,  S_LINE, -2, -5, 2, -5,  S_LINE, -3, -11, -3, -6,
    S_LINE, 3, -11, 3, -6,  S_END
};
static const signed char pipework[] = {      /* a pipe run on the wall: flanges, a valve */
    S_LINE, -28, -12, 28, -12,  S_LINE, -28, -9, 28, -9,  S_LINE, -14, -14, -14, -7,
    S_LINE, 14, -14, 14, -7,  S_LAMP, 0, -10, 3, 0,  S_LINE, 0, -13, 0, -18,
    S_LINE, -3, -18, 3, -18,  S_END
};
static const signed char brace[] = {         /* cross-bracing between a rig's legs */
    S_LINE, -56, 0, 56, -64,  S_LINE, -56, -64, 56, 0,  S_END
};
static const signed char cog[] = {           /* a big cog on the wall: teeth, a hub */
    S_CIRCLE, 0, -14, 9, 0,  S_LAMP, 0, -14, 3, 0,
    S_LINE, 9, -14, 12, -14,  S_LINE, 6, -8, 8, -6,  S_LINE, 0, -5, 0, -2,  S_LINE, -6, -8, -8, -6,
    S_LINE, -9, -14, -12, -14,  S_LINE, -6, -20, -8, -22,  S_LINE, 0, -23, 0, -26,  S_LINE, 6, -20, 8, -22,  S_END
};
static const signed char hook[] = {          /* a chain hung from the roof, and its hook */
    S_LINE, 0, 0, 0, 30,  S_LINE, -1, 6, 1, 8,  S_LINE, -1, 14, 1, 16,  S_LINE, -1, 22, 1, 24,
    S_LINE, 0, 30, 0, 37,  S_LINE, 0, 37, 2, 39,  S_LINE, 2, 39, 5, 39,  S_LINE, 5, 39, 6, 37,
    S_LINE, 6, 37, 6, 35,  S_END
};
/* For the levels at other scales: inside a PC, a model railway, space. */
static const signed char chip[] = {          /* a chip on a circuit board: its legs, a notch */
    S_BOX, -12, -15, 24, 9,  S_ARC, -12, -10, 2, 0,
    S_LINE, -9, -18, -9, -16,  S_LINE, -5, -18, -5, -16,  S_LINE, -1, -18, -1, -16,
    S_LINE, 3, -18, 3, -16,  S_LINE, 7, -18, 7, -16,  S_LINE, -9, -5, -9, -3,
    S_LINE, -5, -5, -5, -3,  S_LINE, -1, -5, -1, -3,  S_LINE, 3, -5, 3, -3,
    S_LINE, 7, -5, 7, -3,  S_END
};
static const signed char traces[] = {        /* a circuit board's tracks, and their vias */
    S_LINE, -28, -4, -8, -4,  S_LINE, -8, -4, -2, -10,  S_LINE, -2, -10, 24, -10,
    S_CIRCLE, 26, -10, 2, 0,  S_LINE, -28, -14, -14, -14,  S_LINE, -14, -14, -8, -20,
    S_LINE, -8, -20, 16, -20,  S_CIRCLE, 18, -20, 2, 0,  S_CIRCLE, -30, -14, 2, 0,
    S_LINE, 4, -4, 28, -4,  S_CIRCLE, 2, -4, 2, 0,  S_END
};
static const signed char fan[] = {           /* a case fan, face on */
    S_BOX, -12, -25, 24, 24,  S_CIRCLE, 0, -13, 10, 0,  S_LAMP, 0, -13, 2, 0,
    S_LINE, 2, -15, 7, -20,  S_LINE, 2, -11, 8, -9,  S_LINE, -2, -11, -6, -5,
    S_LINE, -2, -15, -8, -17,  S_END
};
static const signed char loco[] = {          /* a model locomotive on its rails */
    S_BOX, -22, -15, 28, 10,  S_BOX, 6, -21, 12, 16,  S_BOX, -18, -22, 4, 7,
    S_LINE, 8, -18, 16, -18,  S_CIRCLE, -15, -3, 3, 0,  S_CIRCLE, -5, -3, 3, 0,
    S_CIRCLE, 12, -3, 3, 0,  S_LINE, -15, -3, 12, -3,  S_LINE, -26, -9, -22, -9,
    S_END
};
static const signed char cat[] = {           /* a cat, asleep: it'll wake one day */
    S_ARC, 0, 0, 10, 0,  S_LINE, -10, 0, 14, 0,  S_CIRCLE, 11, -5, 4, 0,
    S_LINE, 8, -8, 9, -11,  S_LINE, 9, -11, 11, -9,  S_LINE, 12, -9, 14, -11,
    S_LINE, 14, -11, 14, -8,  S_LINE, -10, 0, -16, -2,  S_LINE, -16, -2, -18, -6,  S_END
};
static const signed char stars[] = {         /* stars: points, and one that shines */
    S_LINE, -30, -40, -30, -40,  S_LINE, -12, -22, -12, -22,  S_LINE, 6, -50, 6, -50,
    S_LINE, 22, -14, 22, -14,  S_LINE, 34, -36, 34, -36,  S_LINE, -24, -8, -24, -8,
    S_LINE, 0, -31, 0, -27,  S_LINE, -2, -29, 2, -29,  S_END
};
static const signed char earth[] = {         /* the earth far below: its curve, its air */
    S_LINE, -120, 0, -90, -13,  S_LINE, -90, -13, -60, -21,  S_LINE, -60, -21, -30, -27,
    S_LINE, -30, -27, 0, -28,  S_LINE, 0, -28, 30, -27,  S_LINE, 30, -27, 60, -21,
    S_LINE, 60, -21, 90, -13,  S_LINE, 90, -13, 120, 0,  S_LINE, -90, -17, -60, -25,
    S_LINE, -60, -25, -30, -31,  S_LINE, -30, -31, 0, -32,  S_LINE, 0, -32, 30, -31,
    S_LINE, 30, -31, 60, -25,  S_LINE, 60, -25, 90, -17,  S_LINE, -50, -12, -30, -18,
    S_LINE, -30, -18, -10, -14,  S_LINE, 20, -20, 46, -14,
    S_END
};
static const signed char rocket[] = {        /* a firework rocket on its stick */
    S_LINE, 0, 0, 0, -18,  S_BOX, -2, -28, 5, 10,  S_LINE, -2, -28, 0, -32,
    S_LINE, 0, -32, 2, -28,  S_END
};

static const signed char cart[] = {          /* a mine cart: a tub on two wheels */
    S_LINE, -10, -14, 10, -14,  S_LINE, -10, -14, -7, -5,  S_LINE, 10, -14, 7, -5,
    S_LINE, -7, -5, 7, -5,  S_CIRCLE, -5, -3, 2, 0,  S_CIRCLE, 5, -3, 2, 0,
    S_LINE, -9, -11, 9, -11,  S_END
};

static const signed char seat[] = {           /* an airliner's seat, facing right */
    S_LINE, -3, -6, 4, -6,  S_LINE, -3, -6, -5, -16,  S_LINE, -6, -17, -4, -17,
    S_LINE, 0, -6, 0, -1,  S_LINE, -3, 0, 3, 0,  S_LINE, 2, -9, 4, -9,  S_END
};
static const signed char sofa[] = {
    S_BOX, -11, -8, 22, 8,  S_LINE, -11, -14, 11, -14,  S_LINE, -11, -14, -11, -8,
    S_LINE, 11, -14, 11, -8,  S_LINE, 0, -8, 0, -4,  S_END
};
static const signed char bed[] = {
    S_BOX, -14, -6, 28, 6,  S_LINE, -14, -14, -14, -6,  S_BOX, -12, -9, 7, 3,
    S_LINE, -4, -7, 13, -7,  S_END
};

static const signed char table[] = {
    S_LINE, -9, -9, 9, -9,  S_LINE, -9, -8, 9, -8,  S_LINE, -7, -7, -7, 0,  S_LINE, 7, -7, 7, 0,
    S_END
};
static const signed char chair[] = {
    S_LINE, -3, -6, 3, -6,  S_LINE, 3, -7, 3, -14,  S_LINE, -3, -5, -3, 0,  S_LINE, 3, -5, 3, 0,
    S_END
};
static const signed char desk[] = {
    S_LINE, -11, -10, 11, -10,  S_BOX, 3, -9, 7, 9,  S_LINE, 4, -5, 8, -5,
    S_LINE, -10, -9, -10, 0,  S_BOX, -7, -18, 9, 6,  S_LINE, -3, -12, -3, -11,  S_END
};
static const signed char cabinet[] = {
    S_BOX, -5, -19, 10, 19,  S_LINE, -4, -13, 4, -13,  S_LINE, -4, -7, 4, -7,
    S_LINE, -1, -16, 1, -16,  S_LINE, -1, -10, 1, -10,  S_LINE, -1, -4, 1, -4,  S_END
};

typedef struct {
    const char *name;
    char symbol;            /* in the level's background layer */
    int front;              /* 1: furniture, in front, that can be shot; 0: background */
    int hang;               /* 1: hangs from the ceiling above its tile */
    int hp;
    int burns;
    int moves;              /* MOVE_: how it moves, if it does */
    unsigned char ink;
    const signed char *shape;
} PropKind;

enum {
    MOVE_NONE,
    MOVE_DRIFT,             /* a cloud: drifts with the wind, round and round the level */
    MOVE_PERCH,             /* a bird on the ground or a roof: flies off when disturbed */
    MOVE_CIRCLE,            /* a flock of three birds circling */
    MOVE_FLARE              /* a flare stack: a flame flickers at its top */
};

/*  name             sym front hang  hp burns moves        ink        shape */
static const PropKind prop_kinds[] = {
    {"tree",          'T', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  tree},
    {"lamppost",      'L', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  lamppost},
    {"light",         'l', 0, 1,    0, 0, MOVE_NONE,   C_LBLUE,  ceiling_light},
    {"picture",       'p', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  picture},
    {"bookcase",      'k', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  bookcase},
    {"plant",         'f', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  plant},
    {"cloud",         'O', 0, 0,    0, 0, MOVE_DRIFT,  C_LBLUE,  cloud},
    {"bird",          'v', 0, 0,    0, 0, MOVE_PERCH,  C_LCYAN,  perched_bird},
    {"flock",         'w', 0, 0,    0, 0, MOVE_CIRCLE, C_LBLUE,  0},
    {"locker",        'o', 0, 1,    0, 0, MOVE_NONE,   C_LBLUE,  locker},
    {"engine",        'J', 0, 1,    0, 0, MOVE_NONE,   C_LBLUE,  jet_engine},
    {"gear",          'u', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  gear},
    {"tower",         'R', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  tower},
    {"helm",          'q', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  helm},
    {"lifebuoy",      'r', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  lifebuoy},
    {"mast",          'M', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  mast},
    {"crane",         'K', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  crane},
    {"flare",         'X', 0, 0,    0, 0, MOVE_FLARE,  C_LBLUE,  flare},
    {"window",        'n', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  cabin_window},
    {"pipework",      'i', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  pipework},
    {"bracing",       'z', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  brace},
    {"cog",           'Q', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  cog},
    {"hook",          'Y', 0, 1,    0, 0, MOVE_NONE,   C_LBLUE,  hook},
    {"chip",          'U', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  chip},
    {"tracks",        'x', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  traces},
    {"fan",           'F', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  fan},
    {"locomotive",    'N', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  loco},
    {"cat",           'Z', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  cat},
    {"stars",         'y', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  stars},
    {"earth",         'E', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  earth},
    {"rocket",        'm', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  rocket},
    {"mine cart",     'V', 0, 0,    0, 0, MOVE_NONE,   C_LBLUE,  cart},
    {"table",         't', 1, 0,   20, 1, MOVE_NONE,   C_WHITE,  table},
    {"chair",         'h', 1, 0,   10, 1, MOVE_NONE,   C_WHITE,  chair},
    {"desk",          'd', 1, 0,   30, 1, MOVE_NONE,   C_WHITE,  desk},
    {"cabinet",       'c', 1, 0,   40, 0, MOVE_NONE,   C_WHITE,  cabinet},
    {"seat",          'e', 1, 0,   12, 1, MOVE_NONE,   C_WHITE,  seat},
    {"sofa",          'a', 1, 0,   25, 1, MOVE_NONE,   C_WHITE,  sofa},
    {"bed",           'b', 1, 0,   25, 1, MOVE_NONE,   C_WHITE,  bed},
};

#define DRIFT_TICKS  8      /* a cloud moves a pixel every 8 ticks */
#define DRIFT_MARGIN 40     /* how far off the level's edges it goes before coming round */
#define FLOCK_RX     36     /* the flock's circle: half its width and height */
#define FLOCK_RY     10
#define SCARE_RANGE  40     /* pixels: a perched bird flies off if you come this close */
#define PROP_KINDS ((int)(sizeof prop_kinds / sizeof prop_kinds[0]))

typedef struct Prop {
    int kind;
    int alive;
    int x, y;               /* the anchor, world pixels */
    int x0, y0, x1, y1;     /* what it covers, world pixels */
    int hp, burn;
    int flying, fx, fy, vx, vy;     /* a bird that's flown off: where it is, fixed point */
} Prop;

static void fly_off(Prop *p, int x);
static void make_captions(void);

#define MAX_PROPS 160
static Prop props[MAX_PROPS];
static int prop_count;

/* Which furniture covers each tile (its number + 1), so a bullet only looks at what's in
 * its own tile. If two pieces share a tile, the later one is found. */
static unsigned char cell[MAX_MAP_H][MAX_MAP_W];

/* The box a shape covers, from its anchor. */
static void bounds(const signed char *s, int *x0, int *y0, int *x1, int *y1)
{
    int a, b, c, d;

    *x0 = *y0 = 127;
    *x1 = *y1 = -127;
    if (s == 0) {                               /* a flock: its circle */
        *x0 = -FLOCK_RX - 4; *x1 = FLOCK_RX + 4;
        *y0 = -FLOCK_RY - 4; *y1 = FLOCK_RY + 4;
        return;
    }
    for (; s[0] != S_END; s += 5) {
        a = s[1]; b = s[2]; c = s[3]; d = s[4];
        if (s[0] == S_LINE) {
            *x0 = MIN(*x0, MIN(a, c)); *x1 = MAX(*x1, MAX(a, c));
            *y0 = MIN(*y0, MIN(b, d)); *y1 = MAX(*y1, MAX(b, d));
        } else if (s[0] == S_BOX) {
            *x0 = MIN(*x0, a); *x1 = MAX(*x1, a + c - 1);
            *y0 = MIN(*y0, b); *y1 = MAX(*y1, b + d - 1);
        } else {
            *x0 = MIN(*x0, a - c); *x1 = MAX(*x1, a + c);
            *y0 = MIN(*y0, b - c); *y1 = MAX(*y1, b + c);
        }
    }
}

static void mark_cells(int n, int value)
{
    const Prop *p = &props[n];
    int tx, ty;

    for (ty = MAX(p->y0 >> 3, 0); ty <= (p->y1 >> 3) && ty < world_h; ty++)
        for (tx = MAX(p->x0 >> 3, 0); tx <= (p->x1 >> 3) && tx < world_w; tx++)
            if (value || cell[ty][tx] == n + 1)
                cell[ty][tx] = (unsigned char)value;
}

void props_reset(void)
{
    int tx, ty, k, x0, y0, x1, y1;
    Prop *p;

    prop_count = 0;
    memset(cell, 0, sizeof cell);
    make_captions();
    for (ty = 0; ty < world_h; ty++)
        for (tx = 0; tx < world_w; tx++) {
            if (backdrop[ty][tx] == 0)
                continue;
            for (k = 0; k < PROP_KINDS && prop_kinds[k].symbol != (char)backdrop[ty][tx]; k++)
                ;
            if (k == PROP_KINDS || prop_count >= MAX_PROPS)
                continue;
            p = &props[prop_count];
            p->kind = k;
            p->alive = 1;
            p->x = tx * TILE + TILE / 2;
            p->y = prop_kinds[k].hang ? ty * TILE : (ty + 1) * TILE;
            bounds(prop_kinds[k].shape, &x0, &y0, &x1, &y1);
            p->x0 = p->x + x0;
            p->y0 = p->y + y0;
            p->x1 = p->x + x1;
            p->y1 = p->y + y1;
            p->hp = prop_kinds[k].hp;
            p->burn = 0;
            p->flying = 0;
            if (prop_kinds[k].front && prop_count < 255)
                mark_cells(prop_count, prop_count + 1);
            prop_count++;
        }
}

/* ---- Breaking ---- */

/* Its look has changed: the sheet is drawn again where it stands (prop.h). */
static void look_changed(const Prop *p)
{
    int tx, ty;

    for (ty = p->y0 >> 3; ty <= p->y1 >> 3; ty++)
        for (tx = p->x0 >> 3; tx <= p->x1 >> 3; tx++)
            sheet_mark(tx, ty);
}

/* Takes dmg off it; if that leaves a third or less, it's drawn fainter from now on. */
static void lose_hp(Prop *p, int dmg)
{
    int faint = p->hp * 3 <= prop_kinds[p->kind].hp;

    p->hp -= dmg;
    if ((p->hp * 3 <= prop_kinds[p->kind].hp) != faint)
        look_changed(p);
}

/* It falls to pieces: each stroke of its drawing (a box's four sides) flies off as a gib,
 * the way the hit was going (ivx, ivy), with chips and dust. */
static void break_prop(int n, int ivx, int ivy)
{
    Prop *p = &props[n];
    const PropKind *k = &prop_kinds[p->kind];
    const signed char *s;
    int gibs = 0, i, side, ax, ay, bx, by, a, b, c, d;

    for (s = k->shape; s[0] != S_END && gibs < 8; s += 5) {
        a = s[1]; b = s[2]; c = s[3]; d = s[4];
        for (side = 0; side < (s[0] == S_BOX ? 4 : 1) && gibs < 8; side++) {
            if (s[0] == S_LINE) {
                ax = a; ay = b; bx = c; by = d;
            } else if (s[0] == S_BOX) {         /* top, right, bottom, left */
                ax = side == 1 ? a + c - 1 : a;
                bx = side == 3 ? a : a + c - 1;
                ay = side == 2 ? b + d - 1 : b;
                by = side == 0 ? b : b + d - 1;
            } else {
                continue;                       /* circles go as chips */
            }
            {
                int rvx = ivx / 3 + rnd_pm(300), rvy = ivy / 3 - rnd(400), rspin = rnd_pm(200),
                    rlife = 3 * TICK_HZ + rnd(TICK_HZ);
                gib_spawn(FIX(p->x + (ax + bx) / 2), FIX(p->y + (ay + by) / 2), rvx, rvy,
                          angle_of(bx - ax, by - ay), rspin, MAX(ABS(bx - ax), ABS(by - ay)) + 1, 1, k->ink, rlife, 0);
            }
            gibs++;
        }
    }
    for (i = 0; i < 6; i++) {
        int rx = FIX(p->x0 + rnd(p->x1 - p->x0 + 1)), ry = FIX(p->y0 + rnd(p->y1 - p->y0 + 1)),
            rvx = ivx / 6 + rnd_pm(256), rvy = -rnd(320), rlife = 90 + rnd(60);
        particle_spawn(P_DEBRIS, rx, ry, rvx, rvy, rlife, k->ink);
    }
    {
        int rvx = rnd_pm(64), rvy = -rnd(64);
        particle_spawn(P_SMOKE, FIX(p->x), FIX((p->y0 + p->y1) / 2), rvx, rvy, 40, 0);
    }
    p->alive = 0;
    mark_cells(n, 0);
    look_changed(p);
}

int prop_cell(int tx, int ty)
{
    if (tx < 0 || ty < 0 || tx >= world_w || ty >= world_h)
        return 0;
    return cell[ty][tx];
}

int prop_at(int px, int py)
{
    int n;
    const Prop *p;

    if (px < 0 || py < 0 || (px >> 3) >= world_w || (py >> 3) >= world_h)
        return 0;
    n = cell[py >> 3][px >> 3];
    if (n == 0)
        return 0;
    p = &props[n - 1];
    return p->alive && px >= p->x0 && px <= p->x1 && py >= p->y0 && py <= p->y1 ? n : 0;
}

void prop_damage(int n, int dmg, int ivx, int ivy)
{
    Prop *p = &props[n];

    if (!p->alive)
        return;
    lose_hp(p, dmg);
    {
        int rvx = -ivx / 6 + rnd_pm(200), rvy = -rnd(300), rlife = 60 + rnd(40);
        particle_spawn(P_DEBRIS, FIX(p->x), FIX((p->y0 + p->y1) / 2), rvx, rvy, rlife,
                       prop_kinds[p->kind].ink);
    }
    if (p->hp <= 0)
        break_prop(n, ivx, ivy);
}

void prop_ignite(int n)
{
    if (props[n].alive && prop_kinds[props[n].kind].burns)
        props[n].burn = MAX(props[n].burn, 4 * TICK_HZ);
}

void prop_label(int n, char *buf)
{
    sprintf(buf, "%s %d/%d", prop_kinds[props[n].kind].name, props[n].hp, prop_kinds[props[n].kind].hp);
}

int prop_weak(int n)
{
    return props[n].hp * 3 <= prop_kinds[props[n].kind].hp;
}

void props_blast(int x, int y, int radius, int damage)
{
    int i, dx, dy, d, reach = radius + 8, ux, uy;
    Prop *p;

    for (i = 0; i < prop_count; i++) {
        p = &props[i];
        if (p->alive && prop_kinds[p->kind].moves == MOVE_PERCH && !p->flying
                && ABS(p->x - UNFIX(x)) < 120 && ABS(p->y - UNFIX(y)) < 120)
            fly_off(p, UNFIX(x));               /* a bang scares birds from further off */
        if (!p->alive || !prop_kinds[p->kind].front)
            continue;
        dx = p->x - UNFIX(x);
        dy = (p->y0 + p->y1) / 2 - UNFIX(y);
        if (ABS(dx) >= reach || ABS(dy) >= reach)
            continue;
        d = normalise(dx, dy, &ux, &uy);
        if (d >= reach)
            continue;
        lose_hp(p, damage * (reach - d) / reach);
        if (prop_kinds[p->kind].burns && rnd(2) == 0)
            p->burn = MAX(p->burn, 2 * TICK_HZ);
        if (p->hp <= 0)
            break_prop(i, ux * FIX(4) / 256, uy * FIX(4) / 256 - FIX(1));
    }
}

/* ---- Each tick ---- */

/* A perched bird takes off, away from (x, y) in pixels, up and out of the level. */
static void fly_off(Prop *p, int x)
{
    p->flying = 1;
    p->fx = FIX(p->x);
    p->fy = FIX(p->y - 2);
    p->vx = (p->x >= x ? 1 : -1) * (FIX(1) + rnd(128));
    p->vy = -FIX(1) - rnd(96);
}

static void update_bird(Prop *p)
{
    if (!p->flying) {
        if (player->active && ABS(UNFIX(player->x) - p->x) < SCARE_RANGE
                && ABS(UNFIX(player->y) - p->y) < SCARE_RANGE)
            fly_off(p, UNFIX(player->x));
        return;
    }
    p->fx += p->vx;
    p->fy += p->vy;
    p->vy -= 2;                                 /* climbing away */
    if (p->fy < FIX(-40) || p->fx < FIX(-40) || p->fx > FIX(world_w * TILE + 40))
        p->alive = 0;
}

void props_update(void)
{
    int i;
    Prop *p;

    for (i = 0; i < prop_count; i++) {
        p = &props[i];
        if (p->alive && prop_kinds[p->kind].moves == MOVE_PERCH)
            update_bird(p);
        if (!p->alive || !prop_kinds[p->kind].front)
            continue;
        if (!world_solid_px(p->x, p->y)) {      /* the floor under it has gone */
            break_prop(i, 0, 0);
            continue;
        }
        if (prop_kinds[p->kind].burns && world_fire_px(p->x, p->y - 2))
            p->burn = MAX(p->burn, 2 * TICK_HZ);
        if (p->burn > 0) {
            p->burn--;
            if (rnd(2) == 0) {
                int rx = FIX(p->x0 + rnd(p->x1 - p->x0 + 1)),
                    ry = FIX(p->y0 + rnd(p->y1 - p->y0 + 1)), rvx = rnd_pm(48), rvy = -rnd(128),
                    rlife = 10 + rnd(10);
                particle_spawn(P_FIRE, rx, ry, rvx, rvy, rlife, 0);
            }
            if (p->burn % 10 == 0) {
                lose_hp(p, 1);
                if (p->hp <= 0)
                    break_prop(i, 0, 0);
            }
        }
    }
}

/* ---- Drawing ---- */

/* The top half of a circle: the points of a circle at and above its middle. */
static void arc(int cx, int cy, int r, int c)
{
    int a, x, y, px = 9999, py = 9999;

    for (a = 128; a <= 256; a += 16) {          /* eight segments: enough at this size */
        x = cx + COS(a) * r / 256;
        y = cy + SIN(a) * r / 256;
        if (px != 9999)
            gfx_line(px, py, x, y, c);
        px = x;
        py = y;
    }
}

/* A bird in flight: two wings, up or down. */
static void draw_flying_bird(int x, int y, int up, int c)
{
    gfx_line(x - 3, y + (up ? -2 : 1), x, y, c);
    gfx_line(x, y, x + 3, y + (up ? -2 : 1), c);
}

static void draw_shape(const signed char *s, int ax, int ay, int c)
{
    int r;

    for (; s[0] != S_END; s += 5) {
        switch (s[0]) {
        case S_LINE:
            gfx_line(ax + s[1], ay + s[2], ax + s[3], ay + s[4], c);
            break;
        case S_BOX:
            gfx_box(ax + s[1], ay + s[2], s[3], s[4], c);
            break;
        case S_CIRCLE:
            gfx_circle(ax + s[1], ay + s[2], s[3], c);
            break;
        case S_ARC:
            r = s[3];
            arc(ax + s[1], ay + s[2], r, c);
            break;
        case S_LAMP:
            r = s[3];
            gfx_circle(ax + s[1], ay + s[2], r, c);
            gfx_line(ax + s[1] - r + 1, ay + s[2] - r + 1, ax + s[1] + r - 1, ay + s[2] + r - 1, c);
            gfx_line(ax + s[1] - r + 1, ay + s[2] + r - 1, ax + s[1] + r - 1, ay + s[2] - r + 1, c);
            break;
        }
    }
}

/* Each caption's words as drawn, worked out once when the level starts: a level marker's
 * name with its height, from the lowest datum. */
static char caption_text[MAX_CAPTIONS][40];

static void make_captions(void)
{
    int i, base = -1;
    char len[16];
    const Caption *c;

    for (i = 0; i < caption_count; i++)
        if (captions[i].datum && captions[i].ty > base)
            base = captions[i].ty;
    for (i = 0; i < caption_count; i++) {
        c = &captions[i];
        if (!c->datum) {
            strcpy(caption_text[i], c->text);
            continue;
        }
        world_length(len, (base - c->ty) * TILE, 1);
        sprintf(caption_text[i], "%s %s", c->text, len);
    }
}

/* Labels and level markers (see Caption in world.h), in the background. */
static void draw_captions(int camx, int camy)
{
    int i, x, y, w;
    const Caption *c;
    const char *buf;

    for (i = 0; i < caption_count; i++) {
        c = &captions[i];
        if (!c->datum) {
            w = gfx_text_width(caption_text[i]);
            x = c->tx * TILE + TILE / 2 - w / 2 - camx;
            y = c->ty * TILE + 1 - camy;
            if (GFX_NEEDED(x - 2, y - 1, x + w, y + 6)) {
                gfx_rect(x - 2, y - 1, w + 3, 7, C_BLUE);   /* plain paper behind it */
                gfx_text(x, y, caption_text[i], C_LBLUE);
            }
            continue;
        }
        buf = caption_text[i];
        w = gfx_text_width(buf);
        x = c->tx * TILE - camx;
        y = c->ty * TILE - camy;
        if (!GFX_NEEDED(x, y - 8, x + w + 12, y + 2))
            continue;
        gfx_rect(x, y, w + 12, 1, C_LBLUE);     /* the line, and a triangle on it */
        gfx_rect(x + 1, y - 3, 7, 1, C_LBLUE);
        gfx_rect(x + 2, y - 2, 5, 1, C_LBLUE);
        gfx_rect(x + 3, y - 1, 3, 1, C_LBLUE);
        gfx_rect(x + 10, y - 7, w + 1, 7, C_BLUE);
        gfx_text(x + 11, y - 6, buf, C_LBLUE);
    }
}

/* The notes (see LevelNote in world.h): their lines on plain paper, and the leader from the
 * nearest point of that to what the note is about, ending in a dot. In the background:
 * they're kept in the sheet, so they cost nothing a frame. */
#define NOTE_LINE 7                     /* pixels from one line to the next */

static void draw_notes(int camx, int camy)
{
    int i, j, k, x, y, w, h, lines, ex, ey, sx, sy;
    const LevelNote *n;
    const char *t;
    char line[64];

    for (i = 0; i < level_note_count; i++) {
        n = &level_notes[i];
        w = n->w;                               /* its size, measured as it was read */
        lines = n->lines;
        h = lines * NOTE_LINE;
        x = n->tx * TILE - camx;
        y = n->ty * TILE - camy;
        ex = n->ax * TILE + TILE / 2 - camx;    /* the leader's end */
        ey = n->ay * TILE + TILE / 2 - camy;
        if (!GFX_NEEDED(MIN(x, n->ax ? ex : x) - 2, MIN(y, n->ax ? ey : y) - 2,
                        MAX(x + w, n->ax ? ex : x) + 2, MAX(y + h, n->ax ? ey : y) + 2))
            continue;
        if (n->ax != 0) {
            sx = CLAMP(ex, x - 2, x + w);
            sy = CLAMP(ey, y - 2, y + h - 1);
            if (sx != ex || sy != ey) {
                gfx_line(sx, sy, ex, ey, C_LBLUE);
                gfx_rect(ex - 1, ey - 1, 3, 3, C_LBLUE);
            }
        }
        gfx_rect(x - 2, y - 2, w + 3, h + 1, C_BLUE);   /* plain paper behind it */
        for (t = n->text, j = 0; j < lines; j++, t += k + 1) {
            k = (int)strcspn(t, "|");
            if (k > (int)sizeof line - 1)
                k = (int)sizeof line - 1;
            memcpy(line, t, k);
            line[k] = 0;
            gfx_text(x, y + j * NOTE_LINE, line, j == 0 ? C_WHITE : C_LCYAN);
            if (t[k] == 0)
                break;
        }
    }
}

void props_draw(int camx, int camy, int which, int frame)
{
    int i, sx, sy, c, k, a, wrap, moving;
    int front = which == PROPS_FRONT || which == PROPS_FURNITURE;
    const Prop *p;
    const PropKind *kd;

    if (which == PROPS_STATIC) {
        draw_captions(camx, camy);
        draw_notes(camx, camy);
    }
    for (i = 0; i < prop_count; i++) {
        p = &props[i];
        kd = &prop_kinds[p->kind];
        if (!p->alive || kd->front != front)
            continue;
        /* A flare stack is still, its flame moves; a perched bird may fly. */
        moving = kd->moves != MOVE_NONE && kd->moves != MOVE_FLARE;
        if (which == PROPS_STATIC && moving)
            continue;
        if (which == PROPS_MOVING && !moving && kd->moves != MOVE_FLARE)
            continue;
        if (which == PROPS_STATIC && kd->moves == MOVE_FLARE) {
            draw_shape(kd->shape, p->x - camx, p->y - camy, kd->ink);
            continue;
        }
        sx = p->x - camx;
        sy = p->y - camy;
        c = kd->ink;
        switch (kd->moves) {
        case MOVE_DRIFT:                        /* round and round, with the wind */
            wrap = world_w * TILE + 2 * DRIFT_MARGIN;
            sx = (p->x + DRIFT_MARGIN + frame / DRIFT_TICKS) % wrap - DRIFT_MARGIN - camx;
            if (sx > -24 && sx < SCREEN_W + 24 && sy > -12 && sy < SCREEN_H + 4) {
                draw_shape(kd->shape, sx, sy, c);
                sheet_restore(sx - 26 + camx, sy - 14 + camy, sx + 26 + camx, sy + 4 + camy, camx, camy);
            }
            continue;
        case MOVE_CIRCLE:                       /* three birds, a third of a circle apart */
            for (k = 0; k < 3; k++) {
                a = frame + k * 85;
                draw_flying_bird(sx + COS(a) * FLOCK_RX / 256, sy + SIN(a) * FLOCK_RY / 256,
                                 ((frame >> 3) + k) & 1, c);
            }
            sheet_restore(p->x - FLOCK_RX - 8, p->y - FLOCK_RY - 8, p->x + FLOCK_RX + 8,
                          p->y + FLOCK_RY + 8, camx, camy);
            continue;
        case MOVE_FLARE:                        /* its flame, flickering, over the stack */
            for (k = 0; k < 5; k++) {
                a = 3 + vrnd(8);
                {
                    int rx0 = sx + vrnd_pm(3), rx1 = sx + vrnd_pm(4),
                        rc = vrnd(2) ? C_YELLOW : C_LRED;
                    gfx_line(rx0, sy - 65, rx1, sy - 65 - a, rc);
                }
            }
            continue;
        case MOVE_PERCH:
            if (p->flying) {
                draw_flying_bird(UNFIX(p->fx) - camx, UNFIX(p->fy) - camy, (frame >> 2) & 1, c);
                sheet_restore(UNFIX(p->fx) - 8, UNFIX(p->fy) - 8, UNFIX(p->fx) + 8,
                              UNFIX(p->fy) + 8, camx, camy);
                continue;
            }
            break;
        }
        if (!GFX_NEEDED(p->x0 - camx, p->y0 - camy, p->x1 - camx, p->y1 - camy))
            continue;
        if (front && p->hp * 3 <= kd->hp)
            c = C_LCYAN;                        /* badly damaged: fainter */
        if (which != PROPS_FRONT)               /* the furniture itself is in the sheet */
            draw_shape(kd->shape, sx, sy, c);
        if (which == PROPS_MOVING)              /* a perched bird: behind the roof's edge */
            sheet_restore(p->x0, p->y0, p->x1, p->y1, camx, camy);
        if (which == PROPS_FRONT && p->burn > 0) {
            int rx = p->x0 - camx + vrnd(p->x1 - p->x0 + 1),
                ry = p->y0 - camy + vrnd(p->y1 - p->y0 + 1);
            gfx_pixel(rx, ry, (frame & 1) ? C_YELLOW : C_LRED);
        }
    }
}
