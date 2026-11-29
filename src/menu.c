/* menu.c: the level register. See menu.h. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "menu.h"
#include "mission.h"
#include "sound.h"
#include "plat.h"
#include "version.h"

#define MAX_LEVELS 9

typedef struct {
    char file[16];
    LevelInfo info;
} Entry;

static Entry levels[MAX_LEVELS];
static int level_count;
static int chosen;
static int was_firing = 1;      /* the button was down: a click is it going down */
static int last_mouse_y = -1;
static int mode = MISSION_CLEAR;    /* the mission: changed with left and right */
static int was_left = 1, was_right = 1;

/* The register's layout: a row a drawing, under the column heads. */
#define TABLE_X   20
#define TABLE_W   (SCREEN_W - 2 * TABLE_X)
#define TABLE_Y   62            /* the top of the first row */
#define ROW_H     12
#define COL_SHEET (TABLE_X + 6)
#define COL_DRG   (TABLE_X + 34)
#define COL_TITLE (TABLE_X + 82)
#define COL_SCALE (TABLE_X + 222)
#define MODE_Y    (TABLE_Y + level_count * ROW_H + 8)      /* the mission, below the table */
#define SOUND_Y   (MODE_Y + 18)                            /* and the sound, below that */
#define SOUND_ROW level_count                              /* chosen: the sound, not a sheet */

void menu_start(void)
{
    int i;

    level_count = 0;
    for (i = 1; i <= MAX_LEVELS; i++) {
        sprintf(levels[level_count].file, "LEVEL%d.TXT", i);
        if (world_peek(levels[level_count].file, &levels[level_count].info)) {
            if (levels[level_count].info.title[0] == 0)
                strcpy(levels[level_count].info.title, levels[level_count].file);
            level_count++;
        }
    }
    if (chosen >= level_count)
        chosen = 0;
    was_firing = 1;
    was_left = was_right = 1;
}

int menu_mode(void)
{
    return mode;
}

int menu_next(int n)
{
    return n + 1 < level_count ? n + 1 : -1;
}

const char *menu_file(int n)
{
    return levels[n].file;
}

/* The row under screen line y, or -1. */
static int row_at(int y)
{
    if (y < TABLE_Y || y >= TABLE_Y + level_count * ROW_H)
        return -1;
    return (y - TABLE_Y) / ROW_H;
}

/* The next sound device that can play (dir: -1 back, 1 on), and a sound to hear it by. */
static void next_sound(int dir)
{
    int d = sound_device();

    do
        d = (d + dir + SOUND_DEVICES) % SOUND_DEVICES;
    while (d == SOUND_BLASTER && !plat_blaster());
    sound_set_device(d);
    sound_play(SND_PICKUP_WEAPON, -1, -1);
}

int menu_tick(const Input *in)
{
    int row, click = in->fire && !was_firing, left = in->left && !was_left;
    int right = in->right && !was_right;

    was_firing = in->fire;
    was_left = in->left;
    was_right = in->right;
    if (in->have_mouse && click && in->mouse_y >= SOUND_Y - 2 && in->mouse_y < SOUND_Y + 7) {
        chosen = SOUND_ROW;                     /* a click on the sound's arrows */
        if (in->mouse_x < SCREEN_W / 2)
            left = 1;
        else
            right = 1;
        click = 0;
    } else if (in->have_mouse && click && in->mouse_y >= MODE_Y - 2 && in->mouse_y < MODE_Y + 7) {
        if (chosen == SOUND_ROW)                /* a click on the mission's arrows */
            chosen = 0;
        if (in->mouse_x < SCREEN_W / 2)
            left = 1;
        else
            right = 1;
        click = 0;
    }
    if (chosen == SOUND_ROW && (left || right || in->enter)) {
        next_sound(left ? -1 : 1);
        return MENU_NONE;
    }
    if (left)
        mode = (mode + MISSION_COUNT - 1) % MISSION_COUNT;
    if (right)
        mode = (mode + 1) % MISSION_COUNT;
    if (in->quit)
        return MENU_QUIT;
    if (level_count == 0)
        return MENU_NONE;
    if (in->up)                                 /* the sheets, then the sound */
        chosen = (chosen + level_count) % (level_count + 1);
    if (in->down)
        chosen = (chosen + 1) % (level_count + 1);
    if (in->have_mouse) {
        row = row_at(in->mouse_y);
        if (in->mouse_y != last_mouse_y && row >= 0)
            chosen = row;                       /* the mouse moved over a row */
        last_mouse_y = in->mouse_y;
        if (click && row >= 0)
            return row;
    }
    if (in->enter && chosen < level_count)
        return chosen;
    return MENU_NONE;
}

/* ---- Drawing ---- */

static void centred(int y, const char *s, int c)
{
    gfx_text((SCREEN_W - gfx_text_width(s)) / 2, y, s, c);
}

void menu_render(int frame)
{
    char buf[24];
    int i, x, y, c;
    const LevelInfo *li;

    gfx_clear(C_BLUE);                          /* the paper, and its grid */
    for (y = 0; y < SCREEN_H; y += 8)
        for (x = 0; x < SCREEN_W; x += 8)
            gfx_fb[y * SCREEN_W + x] = C_LBLUE;
    gfx_box(4, 4, SCREEN_W - 8, SCREEN_H - 8, C_WHITE);       /* the sheet's border */
    gfx_box(6, 6, SCREEN_W - 12, SCREEN_H - 12, C_LBLUE);

    gfx_rect((SCREEN_W - 80) / 2, 14, 80, 14, C_BLUE);
    gfx_text_big((SCREEN_W - 72) / 2, 16, "BLUEPRINT", C_WHITE);
    gfx_rect(90, 36, 140, 7, C_BLUE);
    centred(37, "DRAWING REGISTER", C_LCYAN);

    /* The table: column heads, then a row a drawing. */
    y = TABLE_Y - 12;
    gfx_rect(TABLE_X, y - 2, TABLE_W, level_count * ROW_H + 15, C_BLUE);
    gfx_box(TABLE_X, y - 2, TABLE_W, level_count * ROW_H + 15, C_WHITE);
    gfx_text(COL_SHEET, y, "SHEET", C_LBLUE);
    gfx_text(COL_DRG, y, "DRG NO", C_LBLUE);
    gfx_text(COL_TITLE, y, "TITLE", C_LBLUE);
    gfx_text(COL_SCALE, y, "SCALE", C_LBLUE);
    gfx_rect(TABLE_X + 1, TABLE_Y - 2, TABLE_W - 2, 1, C_LBLUE);
    for (i = 0; i < level_count; i++) {
        li = &levels[i].info;
        y = TABLE_Y + i * ROW_H;
        c = i == chosen ? C_YELLOW : C_WHITE;
        if (i == chosen) {
            gfx_box(TABLE_X + 2, y, TABLE_W - 4, ROW_H - 1, C_YELLOW);
            if (frame & 16)
                gfx_text(TABLE_X - 8, y + 3, ">", C_YELLOW);
        }
        sprintf(buf, "%d", i + 1);
        gfx_text(COL_SHEET + 6, y + 3, buf, c);
        gfx_text(COL_DRG, y + 3, li->number, c);
        gfx_text(COL_TITLE, y + 3, li->title, c);
        gfx_text(COL_SCALE, y + 3, li->scale, c);
        if (i + 1 < level_count)
            gfx_dashed_line(TABLE_X + 4, y + ROW_H - 1, TABLE_X + TABLE_W - 5, y + ROW_H - 1,
                            C_LBLUE, 1, 2);
    }
    if (level_count == 0)
        centred(TABLE_Y + 3, "NO LEVELS FOUND: LEVEL1.TXT ...", C_LRED);

    /* The mission, with arrows either side, and what it means. */
    y = MODE_Y;
    gfx_rect(TABLE_X, y - 3, TABLE_W, 31, C_BLUE);
    gfx_box(TABLE_X, y - 3, TABLE_W, 31, C_WHITE);
    gfx_text(COL_SHEET, y, "MISSION", C_LBLUE);
    sprintf(buf, "< %s >", mission_names[mode]);
    gfx_text(COL_TITLE, y, buf, C_YELLOW);
    gfx_text(COL_SHEET, y + 9, mission_blurbs[mode], C_LCYAN);
    y = SOUND_Y;
    gfx_text(COL_SHEET, y, "SOUND", C_LBLUE);
    sprintf(buf, "< %s >", sound_device_names[sound_device()]);
    gfx_text(COL_TITLE, y, buf, chosen == SOUND_ROW ? C_YELLOW : C_WHITE);
    if (chosen == SOUND_ROW) {
        gfx_box(TABLE_X + 2, y - 2, TABLE_W - 4, 9, C_YELLOW);
        if (frame & 16)
            gfx_text(TABLE_X - 8, y, ">", C_YELLOW);
    }

    /* How to use it, and the version, as notes at the foot of the sheet. */
    y = SCREEN_H - 26;
    gfx_rect(TABLE_X, y - 2, TABLE_W, 19, C_BLUE);
    centred(y, "UP DOWN: SHEET OR SOUND   LEFT RIGHT: CHANGE   ENTER: OPEN", C_LCYAN);
    centred(y + 8, "ESC: BACK HERE FROM A LEVEL, OR QUIT FROM HERE", C_LCYAN);
    sprintf(buf, "REV %s", BLUEPRINT_VERSION);
    gfx_text(SCREEN_W - 12 - gfx_text_width(buf), SCREEN_H - 13, buf, C_LBLUE);
}
