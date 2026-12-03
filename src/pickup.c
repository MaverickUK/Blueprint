/* pickup.c: weapons, health and the item, to walk into. See pickup.h. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "body.h"
#include "weapon.h"
#include "game.h"
#include "mission.h"
#include "pickup.h"
#include "sound.h"

enum { PK_WEAPON, PK_HEALTH, PK_SHIELD, PK_FUEL, PK_ITEM };

typedef struct {
    int kind, weapon;
    int x, y;                   /* world pixels: the middle of its tile's floor */
    int taken;
} Pickup;

#define MAX_PICKUPS 24
static Pickup pickups[MAX_PICKUPS];
static int count;
static int carrying;            /* the item is on your back */

static void add(int kind, int weapon, int tx, int ty)
{
    Pickup *p;

    if (count >= MAX_PICKUPS)
        return;
    p = &pickups[count++];
    p->kind = kind;
    p->weapon = weapon;
    p->x = tx * TILE + TILE / 2;
    p->y = (ty + 1) * TILE;
    p->taken = 0;
}

/* Which weapons this game has: WEAPON_KINDS of the five (RANDOM_WEAPONS, from the shotgun),
 * at random, at least one of them explosive (for steel, and the walker). */
static void choose_weapons(int *chosen)
{
    int i, j, t, all[RANDOM_WEAPONS];

    for (i = 0; i < RANDOM_WEAPONS; i++)
        all[i] = W_SHOTGUN + i;
    for (i = RANDOM_WEAPONS - 1; i > 0; i--) {    /* shuffle */
        j = rnd(i + 1);
        t = all[i]; all[i] = all[j]; all[j] = t;
    }
    for (i = 0; i < WEAPON_KINDS; i++)
        if (all[i] == W_ROCKET || all[i] == W_GRENADE)
            break;
    if (i == WEAPON_KINDS)                      /* none explosive: swap the first one in */
        for (j = WEAPON_KINDS; j < RANDOM_WEAPONS; j++)
            if (all[j] == W_ROCKET || all[j] == W_GRENADE) {
                t = all[WEAPON_KINDS - 1]; all[WEAPON_KINDS - 1] = all[j]; all[j] = t;
                break;
            }
    for (i = 0; i < WEAPON_KINDS; i++)
        chosen[i] = all[i];
}

void pickups_reset(void)
{
    int i, j, t, mode = mission_mode(), chosen[WEAPON_KINDS], spots[MAX_SPAWNS], n = 0;
    const Spawn *s;

    count = 0;
    carrying = 0;
    for (i = 0; i < spawn_count; i++) {
        s = &spawns[i];
        if (s->kind >= '2' && s->kind <= '6')
            spots[n++] = i;                     /* weapons: below */
        else if (s->kind == '7' && mode != MISSION_FREE)
            add(PK_WEAPON, W_LASER, s->tx, s->ty);      /* always the laser */
        else if (s->kind == '8' && mode != MISSION_FREE && !level_info.sole_weapon)
            add(PK_WEAPON, W_TNT, s->tx, s->ty);        /* always TNT */
        else if (s->kind == '+')
            add(PK_HEALTH, 0, s->tx, s->ty);
        else if (s->kind == '=')
            add(PK_SHIELD, 0, s->tx, s->ty);
        else if (s->kind == 'j' && mode != MISSION_FREE)   /* free play's fuel never runs out */
            add(PK_FUEL, 0, s->tx, s->ty);
    }
    if (mode != MISSION_FREE && level_info.fixed_weapons) {
        for (i = 0; i < n; i++) {               /* each holds the weapon its digit names */
            s = &spawns[spots[i]];
            add(PK_WEAPON, W_SHOTGUN + (s->kind - '2'), s->tx, s->ty);
        }
    } else if (mode != MISSION_FREE && n > 0) {
        /* The level's weapon spots hold this game's weapons: each of them once, in spots
         * chosen at random, and in the spots left, another of them or nothing. */
        choose_weapons(chosen);
        for (i = n - 1; i > 0; i--) {
            j = rnd(i + 1);
            t = spots[i]; spots[i] = spots[j]; spots[j] = t;
        }
        for (i = 0; i < n; i++) {
            s = &spawns[spots[i]];
            if (i < WEAPON_KINDS)
                add(PK_WEAPON, chosen[i], s->tx, s->ty);
            else if (rnd(2) == 0)
                add(PK_WEAPON, chosen[rnd(WEAPON_KINDS)], s->tx, s->ty);
        }
    }
    if (mode == MISSION_RETRIEVE && level_info.item_x > 0)
        add(PK_ITEM, 0, level_info.item_x, level_info.item_y);
}

int pickup_carrying(void)
{
    return carrying;
}

static void sparkle(int x, int y, int colour)
{
    int i;

    for (i = 0; i < 10; i++) {
        int rvx = rnd_pm(256), rvy = -rnd(384), rlife = 15 + rnd(10);
        particle_spawn(P_SPARK, FIX(x), FIX(y - 4), rvx, rvy, rlife, colour);
    }
}

void pickups_update(void)
{
    int i, px, py;
    Pickup *p;

    if (!player->active) {
        if (carrying)                           /* dead: the item goes back */
            for (i = 0; i < count; i++)
                if (pickups[i].kind == PK_ITEM)
                    pickups[i].taken = 0;
        carrying = 0;
        return;
    }
    px = UNFIX(player->x);
    py = UNFIX(player->y) + BODY_HH;            /* feet */
    for (i = 0; i < count; i++) {
        p = &pickups[i];
        if (p->taken || ABS(px - p->x) > 6 || ABS(py - p->y) > 12)
            continue;
        if (p->kind == PK_HEALTH && player->hp >= player->maxhp)
            continue;                           /* leave it for later */
        if (p->kind == PK_SHIELD && player->shield >= kinds[player->kind].shield)
            continue;
        if (p->kind == PK_FUEL && (player_fuel == FUEL_INFINITE
                                   || player_fuel >= kinds[player->kind].fuel))
            continue;
        p->taken = 1;
        switch (p->kind) {
        case PK_WEAPON:
            game_give_ammo(p->weapon, weapons[p->weapon].pickup);
            sound_play(SND_PICKUP_WEAPON, -1, -1);
            sparkle(p->x, p->y, C_YELLOW);
            break;
        case PK_SHIELD:                         /* mended, even if it was broken */
            player->shield = MIN(kinds[player->kind].shield, player->shield + SHIELD_PICKUP);
            sound_play(SND_PICKUP_SHIELD, -1, -1);
            sparkle(p->x, p->y, C_LCYAN);
            break;
        case PK_FUEL:
            player_fuel = MIN(kinds[player->kind].fuel, player_fuel + FUEL_PICKUP);
            sound_play(SND_PICKUP_SHIELD, -1, -1);
            sparkle(p->x, p->y, C_YELLOW);
            break;
        case PK_HEALTH:
            player->hp = MIN(player->maxhp, player->hp + HEALTH_PICKUP);
            sound_play(SND_PICKUP_HEALTH, -1, -1);
            sparkle(p->x, p->y, C_WHITE);
            break;
        case PK_ITEM:
            carrying = 1;
            sound_play(SND_PICKUP_WEAPON, -1, -1);
            sparkle(p->x, p->y, C_LCYAN);
            break;
        }
    }
}

/* Its name on a leader line, up and to the right, as a part is called out on a drawing. */
static void callout(int x, int y, const char *s, int c)
{
    int w = gfx_text_width(s);

    gfx_dashed_line(x + 2, y - 2, x + 7, y - 9, C_LCYAN, 1, 1);
    gfx_line(x + 7, y - 9, x + 9 + w, y - 9, C_LCYAN);
    gfx_rect(x + 8, y - 16, w + 1, 6, C_BLUE);
    gfx_text(x + 9, y - 16, s, c);
}

static void draw_item(int x, int y, int c)     /* a roll of drawings, tied */
{
    gfx_box(x - 4, y - 4, 9, 4, c);
    gfx_line(x - 1, y - 4, x - 1, y - 1, C_LCYAN);
    gfx_line(x + 2, y - 4, x + 2, y - 1, C_LCYAN);
}

void pickups_draw(int camx, int camy, int frame)
{
    int i, x, y, bob = (frame >> 4) & 1;
    const Pickup *p;
    char buf[24];

    for (i = 0; i < count; i++) {
        p = &pickups[i];
        if (p->taken)
            continue;
        x = p->x - camx;
        y = p->y - camy - bob;
        if (x < -40 || x > SCREEN_W + 4 || y < 0 || y > SCREEN_H + 20)
            continue;
        switch (p->kind) {
        case PK_WEAPON:                         /* a case, with the gun on it */
            gfx_box(x - 4, y - 5, 9, 5, C_WHITE);
            gfx_line(x - 3, y - 7, x + 3, y - 7, C_YELLOW);
            gfx_line(x - 3, y - 6, x - 2, y - 6, C_YELLOW);
            sprintf(buf, "%s X%d", weapons[p->weapon].name, weapons[p->weapon].pickup);
            callout(x, y - 4, buf, C_YELLOW);
            break;
        case PK_SHIELD:                         /* a plate, edge on, with its grip */
            gfx_box(x - 1, y - 10, 3, 10, C_WHITE);
            gfx_line(x + 2, y - 6, x + 3, y - 6, C_LCYAN);
            gfx_line(x + 3, y - 6, x + 3, y - 4, C_LCYAN);
            callout(x, y - 9, "+50 SHIELD", C_WHITE);
            break;
        case PK_FUEL:                           /* a jerrycan, with its spout */
            gfx_box(x - 3, y - 9, 7, 9, C_WHITE);
            gfx_line(x - 2, y - 7, x + 2, y - 3, C_LCYAN);
            gfx_line(x + 2, y - 7, x - 2, y - 3, C_LCYAN);
            gfx_line(x + 2, y - 11, x + 3, y - 10, C_WHITE);
            callout(x, y - 8, "JET FUEL", C_WHITE);
            break;
        case PK_HEALTH:                         /* a first-aid box */
            gfx_box(x - 4, y - 7, 9, 7, C_WHITE);
            gfx_rect(x - 1, y - 6, 3, 5, C_LRED);
            gfx_rect(x - 3, y - 4, 7, 1, C_LRED);
            callout(x, y - 6, "+35 HP", C_WHITE);
            break;
        case PK_ITEM:
            draw_item(x, y, C_YELLOW);
            callout(x, y - 4, level_info.item, C_YELLOW);
            break;
        }
    }
    if (carrying && player->active)             /* on your back */
        draw_item(UNFIX(player->x) - camx - player->facing * 4, UNFIX(player->y) - camy - 2,
                  C_YELLOW);
}
