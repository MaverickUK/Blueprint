/* menu.c: the level register. See menu.h. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "menu.h"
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

/* The register's layout: a row a drawing, under the column heads. */
#define TABLE_X   20
#define TABLE_W   (SCREEN_W - 2 * TABLE_X)
#define TABLE_Y   62            /* the top of the first row */
#define ROW_H     12
#define COL_SHEET (TABLE_X + 6)
#define COL_DRG   (TABLE_X + 34)
#define COL_TITLE (TABLE_X + 82)
#define COL_SCALE (TABLE_X + 222)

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

int menu_tick(const Input *in)
{
    int row, click = in->fire && !was_firing;

    was_firing = in->fire;
    if (in->quit)
        return MENU_QUIT;
    if (level_count == 0)
        return MENU_NONE;
    if (in->up)
        chosen = (chosen + level_count - 1) % level_count;
    if (in->down)
        chosen = (chosen + 1) % level_count;
    if (in->have_mouse) {
        row = row_at(in->mouse_y);
        if (in->mouse_y != last_mouse_y && row >= 0)
            chosen = row;                       /* the mouse moved over a row */
        last_mouse_y = in->mouse_y;
        if (click && row >= 0)
            return row;
    }
    if (in->enter)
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

    /* How to use it, and the version, as notes at the foot of the sheet. */
    y = SCREEN_H - 30;
    gfx_rect(TABLE_X, y - 2, TABLE_W, 19, C_BLUE);
    centred(y, "UP DOWN OR MOUSE: CHOOSE    ENTER OR CLICK: OPEN", C_LCYAN);
    centred(y + 8, "ESC: BACK HERE FROM A LEVEL, OR QUIT FROM HERE", C_LCYAN);
    sprintf(buf, "REV %s", BLUEPRINT_VERSION);
    gfx_text(SCREEN_W - 12 - gfx_text_width(buf), SCREEN_H - 13, buf, C_LBLUE);
}
