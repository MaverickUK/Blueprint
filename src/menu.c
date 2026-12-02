/* menu.c: the level register. See menu.h. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "menu.h"
#include "mission.h"
#include "sound.h"
#include "settings.h"
#include "plat.h"
#include "version.h"
#include "screen.h"

/* LEVEL1.TXT to LEVEL99.TXT, any of them: the register lists those it finds, in order. */
#define MAX_LEVELS 99

typedef struct {
    char file[16];
    LevelInfo info;
} Entry;

static Entry levels[MAX_LEVELS];
static int level_count;
static int chosen;
static int first;               /* the sheet in the table's top row: it scrolls */
static int was_firing = 1;      /* the button was down: a click is it going down */
static int last_mouse_y = -1;
static int mode = MISSION_CLEAR;    /* the mission: changed with left and right */
static int was_left = 1, was_right = 1;

/* The register's layout: a row a drawing, under the column heads. */
#define TABLE_X   20
#define TABLE_W   (SCREEN_W - 2 * TABLE_X)
#define TABLE_Y   54            /* the top of the first row */
#define ROW_H     10
#define VISIBLE   8             /* rows on the sheet, with the mission and the settings above the
                                 * notes: with more levels than that, the table scrolls */
#define SHOWN     MIN(level_count, VISIBLE)
#define COL_SHEET (TABLE_X + 6)
#define COL_DRG   (TABLE_X + 34)
#define COL_TITLE (TABLE_X + 82)
#define COL_SCALE (TABLE_X + 222)
#define MODE_Y    (TABLE_Y + SHOWN * ROW_H + 6)            /* the mission, below the table */
#define SET_Y     (MODE_Y + 18)                            /* and the settings, below that */
#define SET_ROW   level_count                              /* chosen: the settings, not a sheet */

/* The settings sheet: a row a setting, then the way back. */
enum { S_SOUND, S_DETAIL, S_SCREEN, S_PARTICLES, S_BACK, S_ROWS };
#define S_TABLE_Y 56
#define S_ROW_H   20
static int on_settings;         /* 1: the settings sheet is showing */
static int s_chosen;

/* Scrolls the table so the chosen sheet is in it (the settings row leaves it where it is). */
static void keep_in_view(void)
{
    if (chosen >= level_count)
        return;
    if (chosen < first)
        first = chosen;
    if (chosen >= first + VISIBLE)
        first = chosen - VISIBLE + 1;
}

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
    first = 0;
    keep_in_view();
    was_firing = 1;
    was_left = was_right = 1;
    on_settings = 0;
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

/* The sheet in the row under screen line y, or -1. */
static int row_at(int y)
{
    if (y < TABLE_Y || y >= TABLE_Y + SHOWN * ROW_H)
        return -1;
    return first + (y - TABLE_Y) / ROW_H;
}

/* The next sound device that can play (dir: -1 back, 1 on), and a sound to hear it by. */
static void next_sound(int dir)
{
    int d = sound_device();

    do
        d = (d + dir + SOUND_DEVICES) % SOUND_DEVICES;
    while (d == SOUND_BLASTER && !plat_blaster());
    sound_set_device(d);
    settings.sound = d;
    sound_play(SND_PICKUP_WEAPON, -1, -1);
}

/* Setting row changed one step (dir -1 or 1), and the file written. */
static void change_setting(int row, int dir)
{
    switch (row) {
    case S_SOUND:     next_sound(dir); break;
    case S_DETAIL:    settings.detail = (settings.detail + dir + DETAIL_COUNT) % DETAIL_COUNT; break;
    case S_SCREEN:    settings.letterbox = !settings.letterbox; break;
    case S_PARTICLES: settings.half_particles = !settings.half_particles; break;
    default:          return;
    }
    settings_save(SETTINGS_FILE);
}

/* The settings sheet: up and down to choose, left and right (or a click on either half of
 * the row) to change, Esc or the last row to go back to the register. */
static void settings_tick(const Input *in, int click, int left, int right)
{
    int row;

    if (in->have_mouse) {
        row = in->mouse_y >= S_TABLE_Y ? (in->mouse_y - S_TABLE_Y) / S_ROW_H : -1;
        if (row >= 0 && row < S_ROWS && in->mouse_y != last_mouse_y)
            s_chosen = row;
        last_mouse_y = in->mouse_y;
        if (click && row >= 0 && row < S_ROWS) {
            s_chosen = row;
            if (in->mouse_x < SCREEN_W / 2)
                left = 1;
            else
                right = 1;
        }
    }
    if (in->quit || (s_chosen == S_BACK && (in->enter || left || right))) {
        on_settings = 0;
        return;
    }
    if (in->up)
        s_chosen = (s_chosen + S_ROWS - 1) % S_ROWS;
    if (in->down)
        s_chosen = (s_chosen + 1) % S_ROWS;
    if (left || right || in->enter)
        change_setting(s_chosen, left ? -1 : 1);
}

int menu_tick(const Input *in)
{
    int row, click = in->fire && !was_firing, left = in->left && !was_left;
    int right = in->right && !was_right;

    was_firing = in->fire;
    was_left = in->left;
    was_right = in->right;
    if (on_settings) {
        settings_tick(in, click, left, right);
        return MENU_NONE;
    }
    if (in->have_mouse && click && in->mouse_y >= SET_Y - 2 && in->mouse_y < SET_Y + 7) {
        on_settings = 1;                        /* a click on the settings */
        s_chosen = 0;
        return MENU_NONE;
    } else if (in->have_mouse && click && in->mouse_y >= MODE_Y - 2 && in->mouse_y < MODE_Y + 7) {
        if (chosen == SET_ROW)                  /* a click on the mission's arrows */
            chosen = 0;
        if (in->mouse_x < SCREEN_W / 2)
            left = 1;
        else
            right = 1;
        click = 0;
    }
    if (chosen == SET_ROW && in->enter) {
        on_settings = 1;
        s_chosen = 0;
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
    if (in->up)                                 /* the sheets, then the settings */
        chosen = (chosen + level_count) % (level_count + 1);
    if (in->down)
        chosen = (chosen + 1) % (level_count + 1);
    if (in->wheel != 0) {                       /* the wheel: through the sheets, not past them */
        row = (chosen == SET_ROW ? level_count - 1 : chosen) + in->wheel;
        chosen = CLAMP(row, 0, level_count - 1);
    }
    keep_in_view();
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

void menu_open_settings(void)
{
    on_settings = 1;
    s_chosen = 0;
}

/* ---- Drawing ---- */

static void centred(int y, const char *s, int c)
{
    gfx_text((SCREEN_W - gfx_text_width(s)) / 2, y, s, c);
}

/* The paper, its border and the title, under both sheets. */
static void draw_sheet(const char *heading)
{
    int x, y;

    gfx_pan = 0;                                /* a sheet that doesn't scroll */
    gfx_clear(C_BLUE);                          /* the paper, and its grid */
    gfx_camx = gfx_camy = 0;
    gfx_view_top = 0;
    gfx_view_bottom = SCREEN_H;
    for (y = 0; y < SCREEN_H; y += 8)
        for (x = 0; x < SCREEN_W; x += 8)
            gfx_pixel(x, y, C_LBLUE);
    gfx_box(4, 4, SCREEN_W - 8, SCREEN_H - 8, C_WHITE);       /* the sheet's border */
    gfx_box(6, 6, SCREEN_W - 12, SCREEN_H - 12, C_LBLUE);

    gfx_rect((SCREEN_W - 80) / 2, 14, 80, 14, C_BLUE);
    gfx_text_big((SCREEN_W - 72) / 2, 16, "BLUEPRINT", C_WHITE);
    gfx_rect(90, 29, 140, 7, C_BLUE);
    centred(30, heading, C_LCYAN);
}

static const char *const sound_blurbs[SOUND_DEVICES] = {
    "SILENCE", "THE PC SPEAKER: BEEPS AND BUZZES", "A SOUND BLASTER: SAMPLED SOUND"
};
static const char *const detail_blurbs[DETAIL_COUNT] = {
    "EVERY NOTE ON THE DRAWING",
    "THE AIM - TAGS - WARNINGS - PARTS: NO DIMENSIONS",
    "THE AIM LINE ONLY: THE FASTEST"
};

static void settings_render(int frame)
{
    static const char *const names[S_ROWS] = {"SOUND", "DETAIL", "SCREEN", "PARTICLES", ""};
    char buf[32];
    const char *value = 0, *blurb = 0;
    int i, y, c;

    draw_sheet("SETTINGS");
    gfx_rect(TABLE_X, S_TABLE_Y - 4, TABLE_W, S_ROWS * S_ROW_H + 4, C_BLUE);
    gfx_box(TABLE_X, S_TABLE_Y - 4, TABLE_W, S_ROWS * S_ROW_H + 4, C_WHITE);
    for (i = 0; i < S_ROWS; i++) {
        y = S_TABLE_Y + i * S_ROW_H;
        c = i == s_chosen ? C_YELLOW : C_WHITE;
        switch (i) {
        case S_SOUND:
            value = sound_device_names[sound_device()];
            blurb = sound_blurbs[sound_device()];
            break;
        case S_DETAIL:
            value = detail_names[settings.detail];
            blurb = detail_blurbs[settings.detail];
            break;
        case S_SCREEN:
            value = settings.letterbox ? "LETTERBOX" : "FULL";
            blurb = settings.letterbox ? "BANDS ABOVE AND BELOW: LESS TO SEND - FASTER ON A 386"
                                       : "THE WHOLE SCREEN";
            break;
        case S_PARTICLES:
            value = settings.half_particles ? "HALF" : "ALL";
            blurb = settings.half_particles ? "HALF OF THEM DRAWN: THEY STILL ALL BURN"
                                            : "EVERY SPARK AND PUFF OF SMOKE";
            break;
        }
        if (i == s_chosen) {
            gfx_box(TABLE_X + 2, y - 2, TABLE_W - 4, i == S_BACK ? 10 : S_ROW_H - 2, C_YELLOW);
            if (frame & 16)
                gfx_text(TABLE_X - 8, y, ">", C_YELLOW);
        }
        if (i == S_BACK) {
            gfx_text(COL_SHEET, y, "BACK TO THE REGISTER", c);
            continue;
        }
        gfx_text(COL_SHEET, y, names[i], C_LBLUE);
        sprintf(buf, "< %s >", value);
        gfx_text(COL_TITLE, y, buf, c);
        gfx_text(COL_SHEET, y + 8, blurb, C_LCYAN);
        if (i + 1 < S_ROWS)
            gfx_dashed_line(TABLE_X + 4, y + S_ROW_H - 4, TABLE_X + TABLE_W - 5, y + S_ROW_H - 4,
                            C_LBLUE, 1, 2);
    }
    y = SCREEN_H - 26;
    gfx_rect(TABLE_X, y - 2, TABLE_W, 19, C_BLUE);
    centred(y, "UP DOWN: CHOOSE   LEFT RIGHT: CHANGE   ESC: BACK", C_LCYAN);
    centred(y + 8, "SAVED IN " SETTINGS_FILE, C_LCYAN);
}

void menu_render(int frame)
{
    char buf[48];
    int i, y, c;
    const LevelInfo *li;

    screen_invalidate();                        /* drawn whole, and the level after it too */
    if (on_settings) {
        settings_render(frame);
        return;
    }
    draw_sheet("DRAWING REGISTER");

    /* The table: column heads, then a row a drawing. */
    y = TABLE_Y - 12;
    gfx_rect(TABLE_X, y - 2, TABLE_W, SHOWN * ROW_H + 15, C_BLUE);
    gfx_box(TABLE_X, y - 2, TABLE_W, SHOWN * ROW_H + 15, C_WHITE);
    gfx_text(COL_SHEET, y, "SHEET", C_LBLUE);
    gfx_text(COL_DRG, y, "DRG NO", C_LBLUE);
    gfx_text(COL_TITLE, y, "TITLE", C_LBLUE);
    gfx_text(COL_SCALE, y, "SCALE", C_LBLUE);
    gfx_rect(TABLE_X + 1, TABLE_Y - 2, TABLE_W - 2, 1, C_LBLUE);
    for (i = first; i < first + SHOWN; i++) {
        li = &levels[i].info;
        y = TABLE_Y + (i - first) * ROW_H;
        c = i == chosen ? C_YELLOW : C_WHITE;
        if (i == chosen) {
            gfx_box(TABLE_X + 2, y, TABLE_W - 4, ROW_H - 1, C_YELLOW);
            if (frame & 16)
                gfx_text(TABLE_X - 8, y + 3, ">", C_YELLOW);
        }
        int_text(buf, i + 1);
        gfx_text(COL_SHEET + 6, y + 3, buf, c);
        gfx_text(COL_DRG, y + 3, li->number, c);
        gfx_text(COL_TITLE, y + 3, li->title, c);
        gfx_text(COL_SCALE, y + 3, li->scale, c);
        if (i + 1 < first + SHOWN)
            gfx_dashed_line(TABLE_X + 4, y + ROW_H - 1, TABLE_X + TABLE_W - 5, y + ROW_H - 1,
                            C_LBLUE, 1, 2);
    }
    /* More sheets than it shows: which these are, in the column heads, left of the scale. */
    if (level_count > VISIBLE) {
        sprintf(buf, "( %d TO %d OF %d )", first + 1, first + SHOWN, level_count);
        gfx_text(COL_SCALE - 12 - gfx_text_width(buf), TABLE_Y - 12, buf, C_LCYAN);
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
    y = SET_Y;
    gfx_text(COL_SHEET, y, "SETTINGS", C_LBLUE);
    sprintf(buf, "%s / %s / %s", sound_device_names[sound_device()],
            settings.detail == DETAIL_FULL ? "FULL DETAIL" : detail_names[settings.detail],
            settings.letterbox ? "LETTERBOX" : "FULL SCREEN");
    gfx_text(COL_TITLE, y, buf, chosen == SET_ROW ? C_YELLOW : C_WHITE);
    if (chosen == SET_ROW) {
        gfx_box(TABLE_X + 2, y - 2, TABLE_W - 4, 9, C_YELLOW);
        if (frame & 16)
            gfx_text(TABLE_X - 8, y, ">", C_YELLOW);
    }

    /* How to use it, and the version, as notes at the foot of the sheet. */
    y = SCREEN_H - 26;
    gfx_rect(TABLE_X, y - 2, TABLE_W, 19, C_BLUE);
    centred(y, "UP DOWN: SHEET OR SETTINGS   LEFT RIGHT: MISSION   ENTER: OPEN", C_LCYAN);
    centred(y + 8, "ESC: BACK HERE FROM A LEVEL, OR QUIT FROM HERE", C_LCYAN);
    sprintf(buf, "REV %s", BLUEPRINT_VERSION);
    gfx_text(SCREEN_W - 12 - gfx_text_width(buf), SCREEN_H - 13, buf, C_LBLUE);
}
