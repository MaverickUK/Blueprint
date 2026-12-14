/* demo.c: the scripted scenes. Tile positions are in LEVELS/SCENES.TXT (the first level as
 * it was, kept for them), or in the level each of the others loads, by its path
 * (LEVELS/PACK1/LEVEL1.TXT). */
#include <string.h>
#include "common.h"
#include "world.h"
#include "body.h"
#include "weapon.h"
#include "game.h"
#include "demo.h"

#define LANDING_TICKS 71
#define TROOPER_TICKS 80              /* its shield up, weakened by your fire */
#define CLIMB_TICKS 200           /* to the top; the benchmark's 140 more fall back down */
#define SHIELD_JUMP_TICKS 140     /* the grenade goes off at 115: rising */         /* the tick after the jetpack's landing: mid-squat */

typedef struct {
    const char *name;
    int tx, ty;             /* where the player stands: feet on this tile */
    int weapon;
    int aim_x, aim_y;       /* world pixels */
    int fire_from, fire_to; /* holds fire for these ticks */
    int ticks;              /* the length of the scene */
    int then_weapon, then_from, then_to, then_x, then_y;    /* a second weapon, if any */
    int title;              /* 1: show the title block (the other scenes hide it) */
    int move, turn_at;      /* walk this way (-1, 1) from the start; from turn_at, the other */
    int jump_from, jump_to, jump2_from, jump2_to;           /* hold jump: twice is a jetpack */
    const char *level;      /* a level to load first; 0: the one already loaded */
    int shield;             /* 1: hold the shield up, from shield_from on */
    int shield_from;
} Demo;

static const Demo demos[DEMO_COUNT] = {
    {"start",        4, 30, W_PISTOL,     100, 230,   0,   0,  30},
    {"shotgun",     33, 30, W_SHOTGUN,    308, 233,  12,  13,  24},
    {"rocket",      27, 30, W_ROCKET,     248, 184,   8,   9,  18},
    {"rocket-after",27, 30, W_ROCKET,     248, 184,   8,   9, 280},
    {"flamer",      33, 30, W_FLAMER,     296, 204,   5,  70, 160},
    {"gas",         52, 30, W_PISTOL,     476, 236,   5,   6,  60},
    {"gas-fire",    52, 30, W_PISTOL,     476, 236,   5,   6, 104,
                    W_FLAMER, 70, 100, 470, 230},
    {"door",        27, 30, W_MACHINEGUN, 248, 228,   5, 160, 165},
    {"door-after",  27, 30, W_MACHINEGUN, 248, 228,   5, 160, 230},
    {"rocket-jump",  5, 30, W_ROCKET,      42, 300,  10,  11,  28},
    {"collapse",    17, 30, W_PISTOL,     236, 180,   5,  40, 100},
    {"collapse-after", 17, 30, W_PISTOL,  236, 180,   5,  40, 330},
    {"grenade",      4, 30, W_GRENADE,     60,  90,  20,  21,  42},
    {"grenade-after", 4, 30, W_GRENADE,    60,  90,  20,  21, 100},
    /*                                              then_...       title move turn jumps */
    {"title",        4, 30, W_PISTOL,     100, 230,   0,   0,  60,
                    0, 0, 0, 0, 0,                  1},
    {"jetpack",      2, 30, W_PISTOL,     100, 200,   0,   0,  46,
                    0, 0, 0, 0, 0,                  0,  1,  0,   2,  8,  18,  60},
    {"skid",         3, 30, W_PISTOL,     140, 230,   0,   0,  40,
                    0, 0, 0, 0, 0,                  0,  1, 34},
    {"landing",      7, 30, W_PISTOL,     100, 230,   0,   0,  LANDING_TICKS,
                    0, 0, 0, 0, 0,                  0,  0,  0,   2,  8,  18,  34},
    {"span",        52, 30, W_MACHINEGUN, 452, 245,   5,  40, 260},
    /* In the office block (map pack 1, level 1). */
    {"office",      20, 45, W_PISTOL,     214, 352,   0,   0,  30,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL1.TXT"},
    {"office-inside", 40, 37, W_PISTOL,   600, 280,   0,   0,  20,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL1.TXT"},
    {"window",      88, 29, W_PISTOL,     764, 212,   5,   6,  26,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL1.TXT"},
    {"furniture",   38, 29, W_MACHINEGUN, 372, 228,   5,  75,  80,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL1.TXT"},
    {"partition",   52, 29, W_ROCKET,     484, 220,   5,   6,  30,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL1.TXT"},
    {"facade",      92, 13, W_PISTOL,     860, 200,   0,   0,  60,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL1.TXT"},
    {"shield",      34, 29, W_PISTOL,     324, 226,   0,   0, 110,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL1.TXT", 1},
    /* Levels 3 to 5: the jumbo jet, the yacht, the oil rig. */
    {"jumbo",       20, 43, W_PISTOL,     300, 290,   0,   0,  20,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL2.TXT"},
    {"jumbo-cabin", 56, 32, W_PISTOL,     640, 250,   0,   0,  20,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL2.TXT"},
    {"yacht",       20, 33, W_PISTOL,     400, 240,   0,   0,  20,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL3.TXT"},
    {"yacht-salon", 58, 31, W_PISTOL,     700, 236,   0,   0,  20,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL3.TXT"},
    {"rig",        126, 13, W_PISTOL,     900, 140,   0,   0,  20,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL4.TXT"},
    {"rig-deck",    56, 31, W_PISTOL,     620, 236,   0,   0,  20,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL4.TXT"},
    /* Map pack 1, level 5: the walker, out of its hall and coming for you. */
    {"walker",      40, 26, W_ROCKET,     520, 170,   0,   0, 560,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL5.TXT"},
    /* Map pack 1, level 6: the factory. The press line, from the steps; the boiler room. */
    {"factory",     19, 28, W_PISTOL,     300, 270,   0,   0, 150,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL6.TXT"},
    {"factory-boiler", 68, 37, W_PISTOL,  700, 290,   0,   0,  40,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL6.TXT"},
    /* A grenade dropped at your feet, and the shield held under you: a grenade jump. */
    {"shield-jump",  4, 30, W_GRENADE,     36, 400,  10,  11, SHIELD_JUMP_TICKS,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, 0,           1, 12},
    /* Up the outside of the office block on the jetpack, from the ground to the roof:
     * the camera moving a long way up, for the benchmark (its pages wander, and are moved
     * back in video memory). */
    {"climb",       12, 45, W_PISTOL,     160, 300,   0,   0, CLIMB_TICKS,
                    0, 0, 0, 0, 0,   0,  0,  0,   2,  8,  18, CLIMB_TICKS, "LEVELS/PACK1/LEVEL1.TXT"},
    /* Map pack 1, level 7: the fortress. Its start, with the title block; and a trooper in the
     * courtyard, in the open, behind its shield between bursts: you fire at it. */
    {"fortress",     3, 35, W_PISTOL,     100, 260,   0,   0,  60,
                    0, 0, 0, 0, 0,   1,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL7.TXT"},
    {"trooper",     54, 35, W_MACHINEGUN, 508, 280,  20, 120, TROOPER_TICKS,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK1/LEVEL7.TXT"},
    /* Training, level 2: the optics lab. The laser cutting steel; aimed straight up, turned by two
     * mirrors over the wall into the gas store, and what that does; through thick glass. */
    {"laser-cut",   31, 35, W_LASER,      268, 284,   5,  45,  45,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL2.TXT"},
    {"laser-mirrors", 50, 35, W_LASER,    404, 124,   5,  60,  40,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL2.TXT"},
    {"laser-mirrors-after", 50, 35, W_LASER, 404, 124, 5,  60, 110,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL2.TXT"},
    {"laser-glass", 76, 35, W_LASER,      700, 274,   5,  30,  25,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL2.TXT"},
    /* Its second half: the beam banked off the mirrored ceiling, behind the wall; through
     * the vault's window at its guard; and the watchtower's leg cut, and what falls. */
    {"laser-bank", 102, 35, W_LASER,      900, 214,   5,  71,  70,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL2.TXT"},
    {"laser-vault", 120, 35, W_LASER,    1040, 274,   5,  41,  40,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL2.TXT"},
    {"laser-tower", 143, 35, W_LASER,    1172, 284,   5,  60, 140,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL2.TXT"},
    /* Training, level 3: the blasting range. A charge thrown at the brick wall's foot, stuck there
     * with its seconds and its ring; and what's left of the wall after. Three against the
     * stone wall, going off one after another; and the chimney, its foot gone, coming down
     * (the busiest of them: TNT's scenes for /BENCH). */
    {"tnt-throw",   17, 35, W_TNT,        196, 270,   5,   6,  60,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL3.TXT"},
    {"tnt-wall",    17, 35, W_TNT,        196, 270,   5,   6, 240,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL3.TXT"},
    {"tnt-chain",   37, 35, W_TNT,        350, 270,   5,  80, 225,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL3.TXT"},
    {"tnt-chimney", 137, 35, W_TNT,      1150, 280,   5,  40, 330,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL3.TXT"},
    /* Training, level 4: the waterworks. At the bottom of the pool, holding its breath; the hut set
     * alight and then the tank over it shot; the flush, as the wave comes, and after, the
     * grunts in the pit; and the dam, blown, the valley flooding (the busiest: for /BENCH). */
    {"water-dive",  18, 41, W_PISTOL,     240, 320,   0,   0, 150,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL4.TXT"},
    {"water-hut",   27, 35, W_FLAMER,     290, 250,   5,  60, 160,
                    W_PISTOL, 80, 90, 268, 195,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL4.TXT"},
    {"water-flush", 41, 35, W_PISTOL,     522, 190,   5,  10,  75,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL4.TXT"},
    {"water-flush-after", 41, 35, W_PISTOL, 522, 190, 5, 10, 400,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL4.TXT"},
    {"water-dam",  105, 29, W_TNT,       1001, 181,   5,   6, 360,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL4.TXT"},
    /* Training, level 5: the acid works. The glass at the wall's foot shot, and the acid eating it;
     * the tank of water shot over the moat of acid; the vat over the deck shot, the grunts
     * in it (the busiest: for /BENCH); and the vat on the house's roof eating its way in. */
    {"acid-wall",   16, 35, W_PISTOL,     190, 290,   5,   6, 330,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL5.TXT"},
    {"acid-moat",   31, 35, W_PISTOL,     320, 170,   5,   6, 120,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL5.TXT"},
    {"acid-deck",   48, 35, W_PISTOL,     452, 166,   5,   6, 240,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL5.TXT"},
    {"acid-house",  70, 35, W_PISTOL,     655, 170,   5,   6, 330,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL5.TXT"},
    /* Training, level 6: the control room. The lever shot, and its gate opening; standing on the
     * plate, the hatch open under the grunt; the lift's button shot, the water rising; the gas
     * let into the boiler room, then the furnace lit; and the vat's floor opened on the yard
     * (the busiest: for /BENCH). */
    {"control-lever",  4, 35, W_PISTOL,    84, 252,   5,   6,  40,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL6.TXT"},
    {"control-plate", 37, 35, W_PISTOL,   400, 270,   0,   0,  80,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL6.TXT"},
    {"control-lift",  60, 41, W_PISTOL,   452, 300,   5,   6, 200,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL6.TXT"},
    {"control-boiler", 68, 35, W_PISTOL,  580, 252,   5,   6, 330,
                    W_PISTOL, 260, 261, 604, 252,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL6.TXT"},
    {"control-vat",  123, 35, W_PISTOL,   996, 220,   5,   6, 150,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/TRAIN/LEVEL6.TXT"},
    /* Map pack 2, level 1: inside the 486. The tall can of acid on card 4 shot from the floor:
     * card 4 flooded and eaten through, the acid falling onto card 2 (its busiest, for
     * /BENCH); the laser turned by the mirror onto the POWER switch. */
    {"pc-acid",      47, 56, W_PISTOL,    305, 300,   5,   6, 200,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL1.TXT"},
    {"pc-power",     35, 29, W_LASER,     284,  44,   5,  15,  16,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL1.TXT"},
    /* Map pack 2, level 2: the loft railway. In the signal box, TUNNEL thrown, then REVERSE:
     * the tunnel's gates open, the trains turn round; the header tank's STOPCOCK shot from
     * the collar beam, its water on the hill; the paint tin in the first cottage shot, and
     * the flamer into its gas (the busiest: fire in balsa). */
    {"loft-signal", 122, 25, W_PISTOL,   1028, 180,   5,   6,  60,
                    W_PISTOL, 30, 33, 1012, 172,  0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL2.TXT"},
    {"loft-tank",    74, 12, W_PISTOL,    668,  84,   5,   6, 140,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL2.TXT"},
    {"loft-fire",    36, 29, W_PISTOL,    252, 236,   5,   6, 240,
                    W_FLAMER, 50, 90, 252, 230,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL2.TXT"},
    /* Map pack 2, level 3: the greenhouse. The paraffin can shot, its gas into the heater;
     * the water butt's tap shot from its lid, the vegetable patch flooded; the weedkiller's
     * carboy shot from the shed's floor, the acid on the bench (the busiest); the barbecue's
     * GRILL thrown once its gas has spread. */
    {"gh-heater",    86, 35, W_PISTOL,    756, 284,   5,   6, 120,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL3.TXT"},
    {"gh-butt",     111, 25, W_PISTOL,    916, 236,   5,   6, 200,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL3.TXT"},
    {"gh-weedkiller", 126, 35, W_MACHINEGUN, 1068, 196, 5, 90, 170,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL3.TXT"},
    {"gh-grill",    144, 35, W_PISTOL,   1172, 276, 200, 201, 290,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL3.TXT"},
    /* Map pack 2, level 4: the coal mine. The pit bottom's firedamp lit under its live bay,
     * the props alight and the bay's roof down on its guards (the busiest); the PUMP lever
     * shot, the sump draining; the fall of ground on the top road rocketed. */
    {"mine-firedamp", 112, 37, W_FLAMER,  840, 284,  30,  70, 500,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL4.TXT"},
    {"mine-pump",    81, 37, W_PISTOL,    628, 276,   5,   6, 900,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL4.TXT"},
    {"mine-fall",   117,  9, W_TNT,      1020,  60,   5,   6, 300,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL4.TXT",
                    1, 40},
    /* Map pack 2, level 5: the space station, at a quarter of the gravity, in vacuum.
     * From the porch outside the lab, the habitat's window rocketed across the truss, its
     * air going out through the hole and its brute with it; from the porch, AIRLOCK shot
     * open and the inner door rocketed through it, the lab emptying into space past you;
     * from the reactor's gallery, PURGE shot, the hatch in its floor opening under the
     * core's guards. */
    {"station-window", 88, 16, W_ROCKET,  612, 136,   5,   6,  80,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL5.TXT"},
    {"station-airlock", 90, 16, W_PISTOL, 738, 100,   5,  30, 135,
                    W_ROCKET, 60, 75, 780, 124,
                                     0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL5.TXT"},
    {"station-purge", 118, 34, W_PISTOL,  972, 236,   5,  30,  40,
                    0, 0, 0, 0, 0,   0,  0,  0,   0,  0,   0,   0, "LEVELS/PACK2/LEVEL5.TXT"},
};

const char *demo_name(int n)
{
    return n >= 0 && n < DEMO_COUNT ? demos[n].name : 0;
}

int demo_start(int n)
{
    const Demo *d;

    if (n < 0 || n >= DEMO_COUNT)
        return 0;
    d = &demos[n];
    if (d->level != 0 && !game_init(d->level))
        return 0;
    rnd_seed(1234);
    game_restart();
    game_put_player(d->tx, d->ty, d->weapon);
    game_show_title(d->title);
    return d->ticks;
}

void demo_input(int n, Input *in)
{
    const Demo *d = &demos[n];
    int t = (int)game_ticks, ax = d->aim_x, ay = d->aim_y;

    memset(in, 0, sizeof *in);
    in->have_mouse = 1;
    in->shield = d->shield && t >= d->shield_from;
    if (d->move != 0) {
        int way = d->turn_at > 0 && t >= d->turn_at ? -d->move : d->move;
        in->right = way > 0;
        in->left = way < 0;
    }
    if ((t >= d->jump_from && t < d->jump_to) || (t >= d->jump2_from && t < d->jump2_to))
        in->jump = 1;
    in->jump_hit = (d->jump_to > 0 && t == d->jump_from) || (d->jump2_to > 0 && t == d->jump2_from);
    if (t >= d->fire_from && t < d->fire_to)
        in->fire = 1;
    if (d->then_to > 0 && t >= d->then_from) {
        if (t == d->then_from)
            in->weapon = d->then_weapon + 1;
        ax = d->then_x;
        ay = d->then_y;
        if (t > d->then_from && t < d->then_to)
            in->fire = 1;
    }
    in->mouse_x = CLAMP(ax - cam_x, 0, 319);
    in->mouse_y = CLAMP(ay - cam_y, 0, 199);
}
