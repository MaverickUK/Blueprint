/* mission.c: objectives as the drawing's notes, and the approved sheet. See mission.h. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "body.h"
#include "boss.h"
#include "game.h"
#include "pickup.h"
#include "mission.h"
#include "sound.h"

const char *const mission_names[MISSION_COUNT] = {
    "FREE PLAY", "CLEAR THE SHEET", "AGAINST THE CLOCK", "REACH", "RETRIEVE", "DEMOLITION"
};
const char *const mission_blurbs[MISSION_COUNT] = {
    "EVERY WEAPON, ENDLESS JET FUEL, NO OBJECTIVE: PLAY ABOUT",
    "DESTROY EVERY ENEMY. WEAPONS AND FUEL ARE IN THE LEVEL",
    "DESTROY EVERY ENEMY BEFORE THE TIME RUNS OUT",
    "GET TO THE PLACE MARKED ON THE DRAWING",
    "FIND THE ITEM, AND BRING IT BACK TO THE START",
    "BREAK THE QUOTA OF THE DRAWING BEFORE THE TIME RUNS OUT"
};

Stats stats;

#define DEFAULT_CLOCK 240       /* seconds, if the level has no @CLOCK */
#define REACH_RANGE   12        /* pixels from the mark that count as there */

static int chosen = MISSION_FREE;
static int state, end_ticks;
static long ticks;              /* playing time, to the end */
/* Demolition: how many tiles could be broken as the level started, and how many still
 * stand, counted again only when the structure changes (world_version). */
static int breakable_at_start, breakable_now;
static unsigned counted_version;

static int count_breakable(void)
{
    int x, y, n = 0, m;

    for (y = 0; y < world_h; y++)
        for (x = 0; x < world_w; x++) {
            m = world[y][x].mat;
            n += materials[m].armour > 0 && m != M_CANISTER;
        }
    return n;
}

int mission_demolished(void)
{
    if (breakable_at_start == 0 || counted_version != world_version) {
        breakable_now = count_breakable();
        if (breakable_at_start == 0)
            breakable_at_start = MAX(breakable_now, 1);
        counted_version = world_version;
    }
    return (breakable_at_start - breakable_now) * 100 / breakable_at_start;
}

void mission_set(int mode)
{
    chosen = CLAMP(mode, 0, MISSION_COUNT - 1);
}

int mission_mode(void)
{
    if (chosen == MISSION_REACH && level_info.reach_x == 0)
        return MISSION_CLEAR;
    if (chosen == MISSION_RETRIEVE && level_info.item_x == 0)
        return MISSION_CLEAR;
    if (chosen == MISSION_DEMOLISH && level_info.quota == 0)
        return MISSION_CLEAR;
    return chosen;
}

void mission_start(void)
{
    memset(&stats, 0, sizeof stats);
    state = MISSION_PLAYING;
    end_ticks = 0;
    ticks = 0;
    breakable_at_start = 0;         /* counted at the first tick: the level's reset after this */
}

int mission_state(void)
{
    return state;
}

int mission_end_ticks(void)
{
    return end_ticks;
}

static int clock_limit(void)
{
    return (level_info.clock > 0 ? level_info.clock : DEFAULT_CLOCK) * TICK_HZ;
}

static int enemies_left(void)
{
    int i, n = boss_alive();

    for (i = 1; i < MAX_BODIES; i++)
        n += bodies[i].active && bodies[i].team != TEAM_PLAYER;
    return n;
}

/* Where a note's mark is, world pixels: the place to reach, the item, or the way out. */
static int target(int *x, int *y)
{
    int tx, ty;

    switch (mission_mode()) {
    case MISSION_REACH:
        *x = level_info.reach_x * TILE + TILE / 2;
        *y = (level_info.reach_y + 1) * TILE;
        return 1;
    case MISSION_RETRIEVE:
        if (!pickup_carrying()) {
            *x = level_info.item_x * TILE + TILE / 2;
            *y = (level_info.item_y + 1) * TILE;
        } else {
            game_start_tile(&tx, &ty);
            *x = tx * TILE + TILE / 2;
            *y = (ty + 1) * TILE;
        }
        return 1;
    }
    return 0;
}

static int at(int x, int y)
{
    return player->active && ABS(UNFIX(player->x) - x) <= REACH_RANGE
        && ABS(UNFIX(player->y) + BODY_HH - y) <= REACH_RANGE;
}

void mission_tick(void)
{
    int mode = mission_mode(), x, y;

    if (state != MISSION_PLAYING) {
        end_ticks++;
        if (end_ticks == GAME_END_SETTLE + 35)  /* as the stamp comes down */
            sound_play(state == MISSION_APPROVED ? SND_APPROVED : SND_REJECTED, -1, -1);
        return;
    }
    if (mode == MISSION_FREE)
        return;
    ticks++;
    switch (mode) {
    case MISSION_CLEAR:
    case MISSION_CLOCK:
        if (enemies_left() == 0)
            state = MISSION_APPROVED;
        else if (mode == MISSION_CLOCK && ticks >= clock_limit())
            state = MISSION_REJECTED;
        break;
    case MISSION_REACH:
    case MISSION_RETRIEVE:
        target(&x, &y);
        if (at(x, y) && (mode == MISSION_REACH || pickup_carrying()))
            state = MISSION_APPROVED;
        break;
    case MISSION_DEMOLISH:
        if (mission_demolished() >= level_info.quota)
            state = MISSION_APPROVED;
        else if (ticks >= clock_limit())
            state = MISSION_REJECTED;
        break;
    }
}

/* ---- The notes ---- */

#define MAX_NOTES 2
typedef struct { char text[32], value[12]; int done; } Note;

static int notes(Note *n)
{
    int mode = mission_mode(), x, y, d, left, count = 0;

    memset(n, 0, sizeof(Note) * MAX_NOTES);
    switch (mode) {
    case MISSION_CLEAR:
    case MISSION_CLOCK:
        left = enemies_left();
        strcpy(n[0].text, "DESTROY ALL ENEMIES");
        sprintf(n[0].value, "%d LEFT", left);
        n[0].done = left == 0;
        count = 1;
        if (mode == MISSION_CLOCK) {
            d = MAX(0, clock_limit() - (int)ticks) / TICK_HZ;
            sprintf(n[1].text, "WITHIN %d:%02d", clock_limit() / TICK_HZ / 60,
                    clock_limit() / TICK_HZ % 60);
            sprintf(n[1].value, "%d:%02d", d / 60, d % 60);
            n[1].done = state == MISSION_APPROVED;
            count = 2;
        }
        break;
    case MISSION_REACH:
    case MISSION_RETRIEVE:
        target(&x, &y);
        d = level_info.ruler > 0 ? isqrt((UNFIX(player->x) - x) * (UNFIX(player->x) - x)
                + (UNFIX(player->y) - y) * (UNFIX(player->y) - y)) * level_info.ruler_units
                / level_info.ruler : 0;
        if (mode == MISSION_REACH) {
            sprintf(n[0].text, "REACH %s", level_info.reach);
            sprintf(n[0].value, "%d %s", d, level_info.unit);
            n[0].done = state == MISSION_APPROVED;
            return 1;
        }
        sprintf(n[0].text, "FIND THE %s", level_info.item);
        strcpy(n[1].text, "BRING IT BACK");
        n[0].done = pickup_carrying() || state == MISSION_APPROVED;
        n[1].done = state == MISSION_APPROVED;
        sprintf(n[n[0].done ? 1 : 0].value, "%d %s", d, level_info.unit);
        count = 2;
        break;
    case MISSION_DEMOLISH:
        sprintf(n[0].text, "DEMOLISH %d%% OF IT", level_info.quota);
        sprintf(n[0].value, "%d%%", MIN(mission_demolished(), 100));
        n[0].done = state == MISSION_APPROVED;
        d = MAX(0, clock_limit() - (int)ticks) / TICK_HZ;
        sprintf(n[1].text, "WITHIN %d:%02d", clock_limit() / TICK_HZ / 60,
                clock_limit() / TICK_HZ % 60);
        sprintf(n[1].value, "%d:%02d", d / 60, d % 60);
        n[1].done = state == MISSION_APPROVED;
        count = 2;
        break;
    }
    return count;
}

/* The mark for a note: a survey target, and its number on a flag. */
static void draw_mark(int x, int y, int num, const char *label)
{
    char buf[32];

    gfx_line(x, y - 2, x, y - 22, C_LCYAN);
    gfx_circle(x, y - 5, 4, C_LCYAN);
    gfx_rect(x - 3, y - 8, 3, 3, C_LCYAN);      /* two quarters filled, as a datum's */
    gfx_rect(x + 1, y - 4, 3, 3, C_LCYAN);
    sprintf(buf, "NOTE %d: %s", num, label);
    gfx_rect(x + 2, y - 23, gfx_text_width(buf) + 2, 7, C_BLUE);
    gfx_text(x + 3, y - 22, buf, C_LCYAN);
}

/* Off the screen: an arrow at its edge, pointing the way. */
static void draw_pointer(int sx, int sy, int num)
{
    int cx = CLAMP(sx, 10, SCREEN_W - 11), cy = CLAMP(sy, gfx_view_top + 9, gfx_view_bottom - 40), ux, uy;
    char buf[4];

    if (cx == sx && cy == sy)
        return;
    normalise(sx - cx, sy - cy, &ux, &uy);
    gfx_line(cx - ux * 6 / 256, cy - uy * 6 / 256, cx + ux * 6 / 256, cy + uy * 6 / 256, C_LCYAN);
    gfx_line(cx + ux * 6 / 256, cy + uy * 6 / 256, cx + (ux * 2 - uy * 3) / 256,
             cy + (uy * 2 + ux * 3) / 256, C_LCYAN);
    gfx_line(cx + ux * 6 / 256, cy + uy * 6 / 256, cx + (ux * 2 + uy * 3) / 256,
             cy + (uy * 2 - ux * 3) / 256, C_LCYAN);
    int_text(buf, num);
    gfx_text(cx - ux * 12 / 256 - 1, cy - uy * 12 / 256 - 2, buf, C_LCYAN);
}

void mission_draw(int camx, int camy)
{
    Note n[MAX_NOTES];
    int count = notes(n), i, x, y, w = 0, h, num;

    if (count == 0)
        return;
    if (target(&x, &y)) {
        num = mission_mode() == MISSION_RETRIEVE && pickup_carrying() ? 2 : 1;
        if (mission_mode() == MISSION_REACH)
            draw_mark(x - camx, y - camy, 1, level_info.reach);
        else if (num == 2)
            draw_mark(x - camx, y - camy, 2, "EXIT");
        draw_pointer(x - camx, y - camy - 6, num);
    }

    /* The notes, in the bottom left, as on a drawing. */
    for (i = 0; i < count; i++)
        w = MAX(w, gfx_text_width(n[i].text) + gfx_text_width(n[i].value) + 24);
    h = 11 + count * 7;
    x = 4;
    y = gfx_view_bottom - 4 - h;
    gfx_rect(x, y, w, h, C_BLUE);
    gfx_box(x, y, w, h, C_WHITE);
    gfx_text(x + 3, y + 2, "NOTES", C_LBLUE);
    gfx_rect(x + 1, y + 8, w - 2, 1, C_LBLUE);
    for (i = 0; i < count; i++) {
        char buf[4];
        int ry = y + 10 + i * 7, c = n[i].done ? C_LBLUE : C_WHITE;

        int_text(buf, i + 1);
        gfx_text(x + 3, ry, buf, c);
        gfx_text(x + 10, ry, n[i].text, c);
        gfx_text(x + w - 3 - gfx_text_width(n[i].value), ry, n[i].value,
                 n[i].done ? C_LBLUE : C_YELLOW);
        if (n[i].done)
            gfx_rect(x + 2, ry + 2, w - 4, 1, C_LRED);
    }
}

/* ---- The sheet at the end ---- */

#define SHEET_X 34
#define SHEET_Y 22
#define SHEET_W (SCREEN_W - 2 * SHEET_X)
#define SHEET_H 150

static void row(int y, const char *label, const char *value)
{
    gfx_text(SHEET_X + 14, y, label, C_LBLUE);
    gfx_text(SHEET_X + SHEET_W / 2 - 8 - gfx_text_width(value), y, value, C_WHITE);
}

static void row2(int y, const char *label, const char *value)
{
    gfx_text(SHEET_X + SHEET_W / 2 + 8, y, label, C_LBLUE);
    gfx_text(SHEET_X + SHEET_W - 14 - gfx_text_width(value), y, value, C_WHITE);
}

/* A rubber stamp: a double box, the word big, a little crooked (each row of the box a
 * pixel further along than the last few). */
static void stamp(int cx, int cy, const char *word)
{
    int w = gfx_text_width(word) * 2 + 14, h = 22, x = cx - w / 2, y = cy - h / 2, i;

    for (i = 0; i < 2; i++) {
        gfx_line(x + i * 2, y + i * 2 + 2, x + w - i * 2, y + i * 2, C_LRED);
        gfx_line(x + i * 2, y + h - i * 2, x + w - i * 2, y + h - i * 2 - 2, C_LRED);
        gfx_line(x + i * 2, y + i * 2 + 2, x + i * 2, y + h - i * 2, C_LRED);
        gfx_line(x + w - i * 2, y + i * 2, x + w - i * 2, y + h - i * 2 - 2, C_LRED);
    }
    gfx_text_big(x + 8, y + 6, word, C_LRED);
    gfx_text_big(x + 9, y + 6, word, C_LRED);
}

void mission_draw_end(void)
{
    Note n[MAX_NOTES];
    int count = notes(n), i, y, secs = (int)(ticks / TICK_HZ), approved = state == MISSION_APPROVED;
    char buf[64];

    gfx_rect(SHEET_X, SHEET_Y, SHEET_W, SHEET_H, C_BLUE);
    gfx_box(SHEET_X, SHEET_Y, SHEET_W, SHEET_H, C_WHITE);
    gfx_box(SHEET_X + 2, SHEET_Y + 2, SHEET_W - 4, SHEET_H - 4, C_LBLUE);
    gfx_text_big(SHEET_X + (SHEET_W - gfx_text_width(level_info.title) * 2) / 2, SHEET_Y + 7,
                 level_info.title, C_WHITE);
    sprintf(buf, "DRG NO %s   MISSION: %s", level_info.number, mission_names[mission_mode()]);
    gfx_text(SHEET_X + (SHEET_W - gfx_text_width(buf)) / 2, SHEET_Y + 21, buf, C_LCYAN);
    gfx_rect(SHEET_X + 3, SHEET_Y + 29, SHEET_W - 6, 1, C_LBLUE);

    y = SHEET_Y + 35;                           /* the notes, struck through when done */
    for (i = 0; i < count; i++, y += 8) {
        sprintf(buf, "NOTE %d: %s", i + 1, n[i].text);
        gfx_text(SHEET_X + 14, y, buf, n[i].done ? C_LBLUE : C_WHITE);
        if (n[i].done)
            gfx_rect(SHEET_X + 12, y + 2, gfx_text_width(buf) + 4, 1, C_LRED);
    }
    y = SHEET_Y + 56;
    gfx_rect(SHEET_X + 3, y - 4, SHEET_W - 6, 1, C_LBLUE);
    sprintf(buf, "%d:%02d", secs / 60, secs % 60);
    row(y, "TIME", buf);
    sprintf(buf, "%ld", stats.kills);
    row2(y, "KILLS", buf);
    y += 9;
    sprintf(buf, "%ld", stats.shots);
    row(y, "SHOTS FIRED", buf);
    sprintf(buf, "%ld%%", stats.shots > 0 ? MIN(100, stats.hits * 100 / stats.shots) : 0L);
    row2(y, "ACCURACY", buf);
    y += 9;
    sprintf(buf, "%ld", stats.tiles);
    row(y, "TILES DESTROYED", buf);
    sprintf(buf, "%ld", stats.deaths);
    row2(y, "DEATHS", buf);

    if (end_ticks > GAME_END_SETTLE + 35)       /* the stamp comes down a moment later */
        stamp(SCREEN_W / 2, SHEET_Y + 104, approved ? "APPROVED" : "REJECTED");
    if (!approved)
        gfx_text(SHEET_X + (SHEET_W - gfx_text_width("TIME RAN OUT")) / 2, SHEET_Y + 120,
                 "TIME RAN OUT", C_LRED);
    gfx_rect(SHEET_X + 3, SHEET_Y + SHEET_H - 14, SHEET_W - 6, 1, C_LBLUE);
    strcpy(buf, approved ? "ENTER: NEXT SHEET   R: AGAIN   ESC: REGISTER"
                         : "ENTER OR R: AGAIN   ESC: REGISTER");
    gfx_text(SHEET_X + (SHEET_W - gfx_text_width(buf)) / 2, SHEET_Y + SHEET_H - 10, buf, C_LCYAN);
}
