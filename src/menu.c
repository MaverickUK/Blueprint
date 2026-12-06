/* menu.c: the level register. See menu.h. */
#include <stdio.h>
#include <stdlib.h>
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

/* The levels are in map packs, a folder each in LEVELS (LEVELS/PACK1), each with its
 * SET.TXT ("@SET MAP PACK 1", "@ORDER 2") and its levels, LEVEL1.TXT to LEVEL99.TXT, any of
 * them. The register lists each pack under its heading, in their order (then by folder),
 * and in a pack its levels in order. A folder with no SET.TXT is listed by its own name,
 * after the rest. */
#define LEVEL_DIR  "LEVELS"
#define MAX_LEVELS 99
#define MAX_SETS   16

typedef struct {
    char file[32];              /* LEVELS/PACK1/LEVEL1.TXT */
    LevelInfo info;
    int set;                    /* which of sets[] */
    int in_set;                 /* its number in that set: LEVEL1.TXT is 1 */
} Entry;

typedef struct {
    char folder[13];
    char name[20];              /* @SET */
    int order;                  /* @ORDER */
} Set;

static Entry levels[MAX_LEVELS];
static int level_count;
static Set sets[MAX_SETS];
static int set_count;

/* The table's rows, top to bottom: a set's heading (level -1), then its levels. */
typedef struct {
    int level;                  /* which of levels[]; -1: a heading */
    int set;
} Row;
static Row rows[MAX_LEVELS + MAX_SETS];
static int row_count;

static int chosen;              /* a row with a level on it, or SET_ROW */
static int first;               /* the row at the table's top: it scrolls */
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
#define SHOWN     MIN(row_count, VISIBLE)
#define COL_SHEET (TABLE_X + 6)
#define COL_DRG   (TABLE_X + 34)
#define COL_TITLE (TABLE_X + 82)
#define COL_SCALE (TABLE_X + 222)
#define MODE_Y    (TABLE_Y + SHOWN * ROW_H + 6)            /* the mission, below the table */
#define SET_Y     (MODE_Y + 18)                            /* and the settings, below that */
#define SET_ROW   row_count                                /* chosen: the settings, not a sheet */

/* The settings sheet: a row a setting, then the way back. */
enum { S_SOUND, S_DETAIL, S_SCREEN, S_PARTICLES, S_BACK, S_ROWS };
#define S_TABLE_Y 56
#define S_ROW_H   20
static int on_settings;         /* 1: the settings sheet is showing */
static int s_chosen;

/* Scrolls the table so the chosen sheet is in it, and its set's heading if it's the set's
 * first (the settings row leaves it where it is). */
static void keep_in_view(void)
{
    int top;

    if (chosen >= row_count)
        return;
    top = chosen > 0 && rows[chosen - 1].level < 0 ? chosen - 1 : chosen;
    if (top < first)
        first = top;
    if (chosen >= first + VISIBLE)
        first = chosen - VISIBLE + 1;
}

/* The row with a level on it from row r on, a step dir (1 down, -1 up) at a time, past the
 * headings; wrapping round through the settings row (SET_ROW) if wrap, else stopping at the
 * first or last. */
static int step_row(int r, int dir, int wrap)
{
    int n = row_count + 1, k;

    for (k = 0; k < n; k++) {
        r += dir;
        if (!wrap && (r < 0 || r >= row_count))
            return r < 0 ? step_row(-1, 1, 1) : step_row(row_count, -1, 1);
        r = (r + n) % n;
        if (r == SET_ROW || rows[r].level >= 0)
            return r;
    }
    return SET_ROW;
}

/* A pack's SET.TXT: its name and order, if it has one. */
static void read_set(Set *t)
{
    char path[48], line[80], *v;
    FILE *f;

    strcpy(t->name, t->folder);
    t->order = 1000;
    sprintf(path, "%s/%s/SET.TXT", LEVEL_DIR, t->folder);
    f = fopen(path, "r");
    if (f == 0)
        return;
    while (fgets(line, sizeof line, f) != 0) {
        line[strcspn(line, "\r\n")] = 0;
        v = line + strcspn(line, " \t");
        v += strspn(v, " \t");
        if (strncmp(line, "@SET ", 5) == 0) {
            strncpy(t->name, v, sizeof t->name - 1);
            t->name[sizeof t->name - 1] = 0;
        } else if (strncmp(line, "@ORDER ", 7) == 0) {
            t->order = atoi(v);
        }
    }
    fclose(f);
}

/* Is set a before set b in the register? */
static int set_before(const Set *a, const Set *b)
{
    return a->order != b->order ? a->order < b->order : strcmp(a->folder, b->folder) < 0;
}

/* The packs, in their order; then each one's levels, under its heading. */
static void find_levels(void)
{
    static char folders[MAX_SETS][13];
    int i, j, n, k;
    Set t;
    Entry *e;

    level_count = set_count = row_count = 0;
    n = plat_folders(LEVEL_DIR, folders, MAX_SETS);
    for (i = 0; i < n; i++) {                   /* in order, as they come: an insertion sort */
        strcpy(t.folder, folders[i]);
        read_set(&t);
        for (j = set_count; j > 0 && set_before(&t, &sets[j - 1]); j--)
            sets[j] = sets[j - 1];
        sets[j] = t;
        set_count++;
    }
    for (j = 0; j < set_count; j++) {
        k = row_count;
        rows[row_count].level = -1;             /* its heading */
        rows[row_count++].set = j;
        for (i = 1; i <= MAX_LEVELS && level_count < MAX_LEVELS; i++) {
            e = &levels[level_count];
            sprintf(e->file, "%s/%s/LEVEL%d.TXT", LEVEL_DIR, sets[j].folder, i);
            if (!world_peek(e->file, &e->info))
                continue;
            if (e->info.title[0] == 0)
                sprintf(e->info.title, "LEVEL%d.TXT", i);
            e->set = j;
            e->in_set = i;
            rows[row_count].level = level_count++;
            rows[row_count++].set = j;
        }
        if (row_count == k + 1)                 /* no levels: no heading either */
            row_count = k;
    }
}

void menu_start(void)
{
    int i, chosen_level = chosen < row_count ? rows[chosen].level : -1;

    find_levels();
    chosen = row_count > 0 ? 1 : 0;             /* the first set's first level, or the one */
    for (i = 0; i < row_count; i++)             /* chosen before */
        if (chosen_level >= 0 && rows[i].level == chosen_level)
            chosen = i;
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
    int i;

    for (i = 0; i + 1 < row_count; i++)         /* the next in its set, if there's one */
        if (rows[i].level == n)
            return rows[i + 1].level >= 0 ? rows[i + 1].level : -1;
    return -1;
}

const char *menu_file(int n)
{
    return levels[n].file;
}

/* The row with a level on it under screen line y, or -1 (a heading isn't one). */
static int row_at(int y)
{
    int r;

    if (y < TABLE_Y || y >= TABLE_Y + SHOWN * ROW_H)
        return -1;
    r = first + (y - TABLE_Y) / ROW_H;
    return rows[r].level >= 0 ? r : -1;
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
            chosen = step_row(-1, 1, 1);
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
        chosen = step_row(chosen, -1, 1);
    if (in->down)
        chosen = step_row(chosen, 1, 1);
    if (in->wheel != 0) {                       /* the wheel: through the sheets, not past them */
        if (chosen == SET_ROW)
            chosen = step_row(row_count, -1, 1);
        for (row = in->wheel; row != 0; row -= SIGN(row))
            chosen = step_row(chosen, SIGN(row), 0);
    }
    keep_in_view();
    if (in->have_mouse) {
        row = row_at(in->mouse_y);
        if (in->mouse_y != last_mouse_y && row >= 0)
            chosen = row;                       /* the mouse moved over a row */
        last_mouse_y = in->mouse_y;
        if (click && row >= 0)
            return rows[row].level;
    }
    if (in->enter && chosen < row_count)
        return rows[chosen].level;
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

/* A small arrow, 5 wide and 3 tall from (x, y): pointing up (dir -1) or down (1). */
static void arrow(int x, int y, int dir)
{
    int i;

    for (i = 0; i < 3; i++)
        gfx_rect(x + i, dir < 0 ? y + 2 - i : y + i, 5 - 2 * i, 1, C_LCYAN);
}

void menu_render(int frame)
{
    char buf[48];
    int i, y, c, w;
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
        y = TABLE_Y + (i - first) * ROW_H;
        if (rows[i].level < 0) {                /* a set's heading, between dashes */
            w = gfx_text_width(sets[rows[i].set].name);
            gfx_dashed_line(TABLE_X + 4, y + 5, (SCREEN_W - w) / 2 - 6, y + 5, C_LCYAN, 2, 2);
            gfx_dashed_line((SCREEN_W + w) / 2 + 5, y + 5, TABLE_X + TABLE_W - 5, y + 5,
                            C_LCYAN, 2, 2);
            centred(y + 3, sets[rows[i].set].name, C_LCYAN);
            continue;
        }
        li = &levels[rows[i].level].info;
        c = i == chosen ? C_YELLOW : C_WHITE;
        if (i == chosen) {
            gfx_box(TABLE_X + 2, y, TABLE_W - 4, ROW_H - 1, C_YELLOW);
            if (frame & 16)
                gfx_text(TABLE_X - 8, y + 3, ">", C_YELLOW);
        }
        int_text(buf, levels[rows[i].level].in_set);
        gfx_text(COL_SHEET + 6, y + 3, buf, c);
        gfx_text(COL_DRG, y + 3, li->number, c);
        gfx_text(COL_TITLE, y + 3, li->title, c);
        gfx_text(COL_SCALE, y + 3, li->scale, c);
        if (i + 1 < first + SHOWN && rows[i + 1].level >= 0)
            gfx_dashed_line(TABLE_X + 4, y + ROW_H - 1, TABLE_X + TABLE_W - 5, y + ROW_H - 1,
                            C_LBLUE, 1, 2);
    }
    /* More rows than it shows: the set at the top, in the column heads, left of the scale,
     * and arrows at the side for the rows above and below. */
    if (row_count > VISIBLE) {
        sprintf(buf, "( %d SETS - %d SHEETS )", set_count, level_count);
        gfx_text(COL_SCALE - 12 - gfx_text_width(buf), TABLE_Y - 12, buf, C_LCYAN);
        if (first > 0)
            arrow(TABLE_X + TABLE_W + 3, TABLE_Y + 2, -1);
        if (first + VISIBLE < row_count)
            arrow(TABLE_X + TABLE_W + 3, TABLE_Y + VISIBLE * ROW_H - 5, 1);
    }
    if (level_count == 0)
        centred(TABLE_Y + 3, "NO LEVELS FOUND IN " LEVEL_DIR, C_LRED);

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
