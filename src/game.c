/* game.c: runs a level: the player's controls, everything's tick, the camera and the HUD. */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "gfx.h"
#include "world.h"
#include "particle.h"
#include "gib.h"
#include "fx.h"
#include "body.h"
#include "weapon.h"
#include "settings.h"
#include "annotate.h"
#include "prop.h"
#include "boss.h"
#include "mission.h"
#include "pickup.h"
#include "sound.h"
#include "machine.h"
#include "control.h"
#include "sheet.h"
#include "screen.h"
#include "game.h"

int cam_x, cam_y;
unsigned long game_ticks;

static int start_tx, start_ty;
static int dead_ticks;
static int debug;
static int mouse_x = SCREEN_W / 2, mouse_y = SCREEN_H / 2;
/* F1's counter, by the real clock (plat_ticks), not the game's: a machine too slow for
 * the game slows it down (main.c runs at most 4 ticks a frame), so frames per game second
 * would never show below 17. SPEED is game time against real time. Only drawn: the game
 * never reads it. */
static int fps_frames, fps_shown, speed_shown = 100;
static unsigned long fps_from, fps_game_from;
static int title_on;                /* show the title block as the level starts */
/* The title block's picture, kept (draw_title_block): 0 in level when nothing is. */
static struct {
    const LevelInfo *level;
    int x, y, pan;
    Planes img[GFX_SAVE_WORDS(140, 45)];    /* TB_W, TB_H: checked at draw_title_block */
} title_cache;

static int next_wanted;             /* Enter on the approved sheet */
static int was_firing = 1;          /* a click on the sheet is the button going down */

/* A body's centre when its feet are on the bottom of tile (tx, ty). */
#define FEET_X(tx) FIX((tx) * TILE + TILE / 2)
#define FEET_Y(ty) FIX(((ty) + 1) * TILE - BODY_HH)

static void spawn_everyone(void)
{
    int i;
    const Spawn *s;

    bodies_clear();
    particles_clear();
    gibs_clear();
    projs_clear();
    fx_clear();
    annotate_clear();
    props_reset();
    boss_clear();
    start_tx = 2;
    start_ty = 2;
    for (i = 0; i < spawn_count; i++) {
        s = &spawns[i];
        if (s->kind == 'P') {
            start_tx = s->tx;
            start_ty = s->ty;
        } else if (s->kind == 'T') {
            boss_spawn(s->tx, s->ty);
        } else if (s->kind == 'g' || s->kind == 'b' || s->kind == 't') {
            body_spawn(s->kind == 'b' ? KIND_BRUTE : s->kind == 't' ? KIND_TROOPER : KIND_GRUNT,
                       FEET_X(s->tx), FEET_Y(s->ty));
        }
    }
    body_spawn(KIND_PLAYER, FEET_X(start_tx), FEET_Y(start_ty));
    dead_ticks = 0;
    pickups_reset();
    machines_reset();
}

static void centre_camera(void)
{
    cam_x = CLAMP(UNFIX(player->x) - SCREEN_W / 2, 0, world_w * TILE - SCREEN_W);
    cam_y = CLAMP(UNFIX(player->y) - SCREEN_H / 2 - 10, 0, world_h * TILE - SCREEN_H);
}

int game_init(const char *level)
{
    if (!world_load(level))
        return 0;
    game_restart();
    return 1;
}

void game_restart(void)
{
    sound_silence();
    mission_start();
    {
        int i;

        for (i = 0; i < WEAPON_COUNT; i++)   /* free play: everything, for ever */
            player_ammo[i] = i == W_PISTOL || mission_mode() == MISSION_FREE ? AMMO_INFINITE : 0;
        if (level_info.sole_weapon)         /* a level for one weapon: only it, for ever */
            for (i = 0; i < WEAPON_COUNT; i++)
                player_ammo[i] = i == level_info.sole_weapon - 1 ? AMMO_INFINITE : 0;
        player_fuel = mission_mode() == MISSION_FREE ? FUEL_INFINITE : 0;   /* else: find it */
    }
    next_wanted = 0;
    world_reset();
    controls_reset();                           /* levers and gates: before the sheet */
    world_as_built();                           /* and the structure, with them in */
    spawn_everyone();
    sheet_build();                              /* after the props: they're drawn into it */
    centre_camera();
    game_ticks = 0;
    title_on = 1;
    title_cache.level = 0;                      /* a new level: a new title */
}

void game_show_title(int on)
{
    title_on = on;
}

void game_give_ammo(int w, int shots)
{
    if (player_ammo[w] != AMMO_INFINITE)
        player_ammo[w] = MIN(player_ammo[w] + shots, 3 * weapons[w].pickup);
    if (player->active)
        player->weapon = w;                     /* a new one: in your hands */
}

void game_start_tile(int *tx, int *ty)
{
    *tx = start_tx;
    *ty = start_ty;
}

int game_next(void)
{
    int n = next_wanted;

    next_wanted = 0;
    return n;
}

void game_put_player(int tx, int ty, int weapon)
{
    body_spawn(KIND_PLAYER, FEET_X(tx), FEET_Y(ty));
    player->weapon = weapon;
    centre_camera();
}

static void control_player(const Input *in)
{
    int wx, wy, i, w;

    if (in->have_mouse) {
        mouse_x = in->mouse_x;
        mouse_y = in->mouse_y;
    } else {                                    /* no mouse: aim straight ahead */
        mouse_x = UNFIX(player->x) - cam_x + player->facing * 60;
        mouse_y = UNFIX(SHOULDER_Y(player)) - cam_y;
    }
    if (!player->active) {
        if (dead_ticks == 0)
            stats.deaths++;
        if (++dead_ticks > 2 * TICK_HZ && (in->fire || in->jump)) {
            body_spawn(KIND_PLAYER, FEET_X(start_tx), FEET_Y(start_ty));
            dead_ticks = 0;
        }
        return;
    }
    player->want_move = in->right - in->left;
    player->want_jump = in->jump;
    player->want_jump_hit = in->jump_hit;
    player->want_shield = in->shield;
    player->want_crouch = in->crouch;
    player->want_fire = in->fire;
    if (in->weapon >= 1 && in->weapon <= WEAPON_COUNT && player_ammo[in->weapon - 1] != 0)
        player->weapon = in->weapon - 1;
    /* The mouse wheel: towards you, the next weapon you have shots for; away, the one
     * before. The pistol always has some (or, on a level for one weapon, that one), so the
     * search always ends. */
    for (i = 0; i < ABS(in->wheel); i++) {
        w = player->weapon;
        do
            w = (w + (in->wheel > 0 ? 1 : WEAPON_COUNT - 1)) % WEAPON_COUNT;
        while (player_ammo[w] == 0);
        player->weapon = w;
    }

    /* Aim from the shoulder at the crosshair. */
    wx = cam_x + mouse_x - UNFIX(player->x);
    wy = cam_y + mouse_y - UNFIX(SHOULDER_Y(player));
    if (wx != 0 || wy != 0)
        normalise(wx, wy, &player->aim_x, &player->aim_y);
    if (wx != 0)
        player->facing = wx < 0 ? -1 : 1;
}

/* The camera follows the player, looking a little the way you aim. */
static void move_camera(void)
{
    int tx, ty;

    tx = UNFIX(player->x) - SCREEN_W / 2 + (mouse_x - SCREEN_W / 2) / 3;
    ty = UNFIX(player->y) - SCREEN_H / 2 - 10 + (mouse_y - SCREEN_H / 2) / 4;
    cam_x += (tx - cam_x) / 6;
    cam_y += (ty - cam_y) / 6;
    cam_x = CLAMP(cam_x, 0, world_w * TILE - SCREEN_W);
    cam_y = CLAMP(cam_y, 0, world_h * TILE - SCREEN_H);
}

void game_tick(const Input *in)
{
    if (in->restart) {
        game_restart();
        return;
    }
    if (in->debug) {
        debug = !debug;
        fps_from = 0;                           /* the counter starts again */
    }
    if (mission_state() != MISSION_PLAYING && mission_end_ticks() >= GAME_END_SETTLE) {
        /* It's over, and the sheet is up: everything stops, and waits for a choice. */
        if (mission_end_ticks() > GAME_END_SETTLE + 35 && (in->enter || (in->fire && !was_firing))) {
            if (mission_state() == MISSION_APPROVED)
                next_wanted = 1;
            else
                game_restart();
        }
        was_firing = in->fire;
        mission_tick();
        return;
    }
    was_firing = 1;
    sound_tick();
    control_player(in);
    bodies_update();
    boss_update();
    controls_update();                          /* before the machines that follow them */
    machines_update();
    projs_update();
    particles_update();
    gibs_update();
    props_update();
    world_update();
    fx_update();
    annotate_update();
    pickups_update();
    mission_tick();
    move_camera();
    game_ticks++;
}

static void draw_crosshair(int x, int y)
{
    gfx_rect(x - 4, y, 3, 1, C_WHITE);
    gfx_rect(x + 2, y, 3, 1, C_WHITE);
    gfx_rect(x, y - 4, 1, 3, C_WHITE);
    gfx_rect(x, y + 2, 1, 3, C_WHITE);
    gfx_pixel(x, y, C_LRED);
}

/* ---- The title block ----
 *
 * As on a drawing sheet: in the bottom right corner, a box of the drawing's title, number,
 * sheet, scale with a scale bar, date and revision. It shows as the level starts, then
 * slides away off the bottom of the screen. */
#define TITLE_TICKS (4 * TICK_HZ)
#define TB_W   140                  /* the block's size */
#define TB_H   45
#define TB_MID (TB_W / 2)           /* where its two columns meet */
STATIC_CHECK(title_cache_size, TB_W == 140 && TB_H == 45);

/* A cell's label (light blue) and value (white), from its top left corner. */
static void tb_field(int x, int y, const char *label, const char *value)
{
    if (value[0] == 0)
        return;
    x += gfx_text(x + 3, y + 2, label, C_LBLUE) + 4;
    gfx_text(x + 3, y + 2, value, C_WHITE);
}

/* A scale bar from (x, y): up to four units, alternately filled and open, numbered below. */
static void tb_ruler(int x, int y)
{
    const LevelInfo *li = &level_info;
    char buf[8];
    int n, i;

    if (li->ruler <= 0)
        return;
    n = CLAMP(48 / li->ruler, 1, 4);
    for (i = 0; i < n; i++) {
        if (i & 1)
            gfx_box(x + i * li->ruler, y, li->ruler + 1, 3, C_WHITE);
        else
            gfx_rect(x + i * li->ruler, y, li->ruler + 1, 3, C_WHITE);
    }
    gfx_text(x - 1, y + 5, "0", C_LBLUE);
    int_text(buf, n * MAX(1, li->ruler_units));
    gfx_text(x + n * li->ruler - 1, y + 5, buf, C_LBLUE);
    gfx_text(x + n * li->ruler + 4, y - 1, li->unit, C_LBLUE);
}

static void draw_title_block(void)
{
    const LevelInfo *li = &level_info;
    char title[TB_W / 8];
    int x = SCREEN_W - TB_W - 4, y = gfx_view_bottom - TB_H - 4, t = (int)game_ticks;
    int r2, r3, r4;                                 /* the rows' tops */

    if (!title_on || li->title[0] == 0 || t >= TITLE_TICKS + TB_H / 2 + 4)
        return;
    if (t > TITLE_TICKS)
        y += (t - TITLE_TICKS) * 2;                 /* sliding away */
    /* Kept: it's the same picture till it slides, and its title, in big letters, is a
     * hundred and more little squares. Only on the screen whole (it is till it slides off). */
    if (title_cache.level == li && title_cache.x == x && title_cache.y == y
            && title_cache.pan == gfx_pan) {
        gfx_load(x, y, TB_W, TB_H, title_cache.img);
        return;
    }
    r2 = y + 14;
    r3 = r2 + 9;
    r4 = r3 + 13;
    gfx_rect(x, y, TB_W, TB_H, C_BLUE);
    gfx_box(x, y, TB_W, TB_H, C_WHITE);
    gfx_rect(x + 1, r2, TB_W - 2, 1, C_LBLUE);
    gfx_rect(x + 1, r3, TB_W - 2, 1, C_LBLUE);
    gfx_rect(x + 1, r4, TB_W - 2, 1, C_LBLUE);
    gfx_rect(x + TB_MID, r2 + 1, 1, TB_H - 15, C_LBLUE);

    strncpy(title, li->title, sizeof title - 1);
    title[sizeof title - 1] = 0;
    gfx_text_big(x + (TB_W - gfx_text_width(title) * 2) / 2 + 1, y + 2, title, C_WHITE);
    tb_field(x, r2, "DRG NO", li->number);
    tb_field(x + TB_MID, r2, "SHEET", li->sheet);
    tb_field(x, r3 + 2, "SCALE", li->scale);
    tb_ruler(x + TB_MID + 5, r3 + 3);
    tb_field(x, r4, "DATE", li->date);
    tb_field(x + TB_MID, r4, "REV", li->rev);
    if (y >= 0 && y + TB_H <= SCREEN_H) {
        gfx_save(x, y, TB_W, TB_H, title_cache.img);
        title_cache.level = li;
        title_cache.x = x;
        title_cache.y = y;
        title_cache.pan = gfx_pan;
    } else
        title_cache.level = 0;
}

/* The HUD's bar is the same from one frame to the next nearly always, and drawing it (text
 * and dashed lines, a pixel at a time) cost 3.5 ms a frame on a 386. So it's kept as
 * pixels, with everything it shows, and drawn again only when one of those changes. It's
 * opaque (it begins with a filled rectangle), so what's behind it doesn't matter. */
#define HUD_H 9
typedef struct {
    int hp, hp_bar, critical, shield, shield_hit, fuel, lit, weapon;
    int ammo[WEAPON_COUNT];
} HudShows;
static struct {
    int valid;
    HudShows shows;
    int pan;                                /* the panning it was drawn with: its picture */
    unsigned serial;                        /* a new number for each new picture (screen.h) */
    Planes img[GFX_SAVE_WORDS(SCREEN_W, HUD_H)];
} hud_cache;

/* The bar along the top: health, the weapons, the jetpack's fuel, the shield. */
static void draw_hud_bar(void)
{
    char buf[64];
    int i, x, hp = player->active ? player->hp : 0, critical = hp <= player->maxhp / 4;

    gfx_rect(0, 0, SCREEN_W, HUD_H, C_BLUE);
    gfx_dashed_line(0, HUD_H - 1, SCREEN_W - 1, HUD_H - 1, C_LBLUE, 1, 1);
    gfx_text(2, 2, "HP", C_WHITE);
    gfx_box(12, 1, 54, 7, C_WHITE);
    if (hp > 0 && (!critical || (game_ticks & 8)))
        gfx_rect(14, 3, hp / 2, 3, critical ? C_LRED : C_LCYAN);
    /* The shield's strength, on the right, if there's a shield. */
    if (kinds[player->kind].shield > 0) {
        int sh = player->active ? player->shield : 0, max = kinds[player->kind].shield;
        gfx_text(SCREEN_W - 58, 2, "SH", sh > 0 ? C_WHITE : C_LRED);
        gfx_box(SCREEN_W - 48, 1, 46, 7, sh > 0 ? C_WHITE : C_LRED);
        if (sh > 0)
            gfx_rect(SCREEN_W - 46, 3, sh * 42 / max, 3,
                     player->shield_hit > 0 ? C_LRED : sh * 3 <= max ? C_LBLUE : C_WHITE);
    }
    /* The jetpack's fuel, left of the shield, when it can run out (not in free play). */
    if (kinds[player->kind].fuel > 0 && player_fuel != FUEL_INFINITE) {
        int max = kinds[player->kind].fuel, lit = player->active && player->jet;
        gfx_text(SCREEN_W - 104, 2, "JET", player_fuel > 0 ? C_WHITE : C_LRED);
        gfx_box(SCREEN_W - 90, 1, 28, 7, player_fuel > 0 ? C_WHITE : C_LRED);
        if (player_fuel > 0)
            gfx_rect(SCREEN_W - 88, 3, (player_fuel * 24 + max - 1) / max, 3,
                     lit ? C_YELLOW : player_fuel * 4 <= max ? C_LBLUE : C_LCYAN);
    }
    /* The weapons by number, with the name of the one in hand: they don't all fit named.
     * The one in hand is yellow, its shots left white. */
    x = 74;
    for (i = 0; i < WEAPON_COUNT; i++) {
        if (player_ammo[i] == 0)
            continue;                           /* not found yet, or used up */
        if (i == player->weapon)
            sprintf(buf, "%d %s", i + 1, weapons[i].name);
        else
            int_text(buf, i + 1);
        x += gfx_text(x, 2, buf, i == player->weapon ? C_YELLOW : C_LBLUE);
        if (i == player->weapon && player_ammo[i] > 0) {
            sprintf(buf, " %d", player_ammo[i]);
            x += gfx_text(x, 2, buf, C_WHITE);
        }
        x += 6;
    }
}

static void draw_hud(void)
{
    char buf[64];
    int i, hp = player->active ? player->hp : 0, critical = hp <= player->maxhp / 4;
    HudShows shows;

    memset(&shows, 0, sizeof shows);                /* so memcmp sees no stray padding */
    shows.hp = hp;
    shows.hp_bar = hp > 0 && (!critical || (game_ticks & 8));
    shows.critical = critical;
    shows.shield = player->active ? player->shield : 0;
    shows.shield_hit = player->shield_hit > 0;
    shows.fuel = player_fuel;
    shows.lit = player->active && player->jet;
    shows.weapon = player->weapon;
    for (i = 0; i < WEAPON_COUNT; i++)
        shows.ammo[i] = player_ammo[i];
    if (hud_cache.valid && hud_cache.pan == gfx_pan
            && memcmp(&shows, &hud_cache.shows, sizeof shows) == 0) {
        if (!screen_band(HUD_H, hud_cache.serial))  /* this buffer has it already: or */
            gfx_load(0, 0, SCREEN_W, HUD_H, hud_cache.img);
    } else {
        hud_cache.serial++;
        screen_band(HUD_H, hud_cache.serial);
        draw_hud_bar();
        gfx_save(0, 0, SCREEN_W, HUD_H, hud_cache.img);
        hud_cache.pan = gfx_pan;
        hud_cache.shows = shows;
        hud_cache.valid = 1;
    }
    if (debug) {
        unsigned long now = plat_ticks();

        fps_frames++;
        if (fps_from == 0 || game_ticks < fps_game_from) {     /* just switched on, or restarted */
            fps_from = now;
            fps_game_from = game_ticks;
            fps_frames = 0;
        } else if (now - fps_from >= TICK_HZ) {
            fps_shown = (int)(fps_frames * TICK_HZ / (now - fps_from));
            speed_shown = (int)((game_ticks - fps_game_from) * 100 / (now - fps_from));
            fps_frames = 0;
            fps_from = now;
            fps_game_from = game_ticks;
        }
        sprintf(buf, "FPS %d  SPEED %d%%  PARTICLES %d  GIBS %d", fps_shown, speed_shown,
                particle_count(), gib_count());
        gfx_text(2, SCREEN_H - 7, buf, C_WHITE);
    }
    if (!player->active && dead_ticks > TICK_HZ && mission_state() == MISSION_PLAYING) {
        const char *s = dead_ticks > 2 * TICK_HZ ? "YOU DIED - FIRE TO TRY AGAIN" : "YOU DIED";
        gfx_text((SCREEN_W - gfx_text_width(s)) / 2, 90, s, C_LRED);
    }
}

/* The letterbox (settings.h): plain paper above and below the level, ruled off as a
 * drawing's frame is, the HUD in the top band and the sheet's title in the bottom one.
 * They don't change while you move, so they needn't be sent to the EGA. */
static void draw_bands(void)
{
    int bottom = SCREEN_H - LETTERBOX_BAND;

    gfx_rect(0, 0, SCREEN_W, LETTERBOX_BAND, C_BLUE);
    gfx_rect(0, bottom, SCREEN_W, LETTERBOX_BAND, C_BLUE);
    gfx_rect(0, LETTERBOX_BAND - 1, SCREEN_W, 1, C_WHITE);
    gfx_rect(0, bottom, SCREEN_W, 1, C_WHITE);
    gfx_text(4, bottom + 6, level_info.title, C_LBLUE);
    gfx_text(SCREEN_W - 4 - gfx_text_width(level_info.scale), bottom + 6, level_info.scale,
             C_LBLUE);
}

/* The drawing as a frame at (cx, cy) shows it, with nothing over it: no HUD, title block,
 * notes, crosshair or annotations. For /MAP, which puts the whole level together from frames
 * like this. */
void game_render_view(int cx, int cy)
{
    gfx_camx = cx;
    gfx_camy = cy;
    gfx_pan = cx & 7;
    gfx_view_top = 0;
    gfx_view_bottom = SCREEN_H;
    sheet_draw(cx, cy);
    props_draw(cx, cy, PROPS_MOVING, 0);
    world_draw_overlay(cx, cy, 0);
    props_draw(cx, cy, PROPS_FRONT, 0);
    boss_draw(cx, cy, 0);
    machines_draw(cx, cy, 0);
    controls_draw(cx, cy, 0);
    gibs_draw(cx, cy, 0);
    bodies_draw(cx, cy, 0);
    pickups_draw(cx, cy, 0);
}

void game_render(void)
{
    int cx = cam_x, cy = cam_y;

    if (fx_shake > 0) {
        /* Shaken, but kept on the level, as the camera is: past its edge there's no sheet,
         * and a frame drawn without it is drawn whole, and sent whole (screen.h). Near a
         * wall, the shake only moves away from it. */
        cx += vrnd_pm(fx_shake);                /* (CLAMP is a macro: not inside it) */
        cy += vrnd_pm(fx_shake);
        cx = CLAMP(cx, MIN(cam_x, 0), MAX(cam_x, world_w * TILE - SCREEN_W));
        cy = CLAMP(cy, MIN(cam_y, 0), MAX(cam_y, world_h * TILE - SCREEN_H));
    }
    gfx_camx = cx;
    gfx_camy = cy;
    gfx_pan = cx & 7;                           /* for sheet_refresh's changes: screen_begin's */
    gfx_view_top = settings.letterbox ? LETTERBOX_BAND : 9;     /* below the HUD */
    gfx_view_bottom = settings.letterbox ? SCREEN_H - LETTERBOX_BAND : SCREEN_H;
    /* The frame begins as the one its buffer last held, with what was drawn over the sheet
     * then taken away: only those cells, and where tiles have changed since, are put back
     * (screen.h). When the camera has moved, everything has: the sheet is copied whole. */
    sheet_refresh(cx, cy);                      /* tiles that have changed, drawn again */
    if (screen_begin(cx, cy) && sheet_covers(cx, cy))
        sheet_draw_marked(cx, cy, screen_restore);
    else
        sheet_draw(cx, cy);                     /* the paper, the background, the tiles */
    prof_mark(PROF_SHEET);
    props_draw(cx, cy, PROPS_MOVING, (int)game_ticks);  /* clouds and birds */
    world_draw_overlay(cx, cy, (int)game_ticks);        /* creaking, fire, gas, belts */
    props_draw(cx, cy, PROPS_FRONT, (int)game_ticks);   /* furniture in front of the walls */
    boss_draw(cx, cy, (int)game_ticks);
    machines_draw(cx, cy, (int)game_ticks);
    controls_draw(cx, cy, (int)game_ticks);
    prof_mark(PROF_WORLD);
    gibs_draw(cx, cy, (int)game_ticks);
    bodies_draw(cx, cy, (int)game_ticks);
    projs_draw(cx, cy, (int)game_ticks);
    particles_draw(cx, cy, (int)game_ticks);
    fx_draw(cx, cy, (int)game_ticks);
    pickups_draw(cx, cy, (int)game_ticks);
    prof_mark(PROF_ACTORS);
    if (mission_state() != MISSION_PLAYING && mission_end_ticks() >= GAME_END_SETTLE) {
        mission_draw_end();                     /* over: the sheet, and nothing else */
        draw_hud();
        prof_mark(PROF_NOTES);
        screen_end(sheet_covers(cx, cy));
        return;
    }
    annotate_draw(cx, cy);
    mission_draw(cx, cy);
    draw_title_block();
    draw_crosshair(mouse_x, mouse_y);
    if (settings.letterbox)
        draw_bands();
    draw_hud();
    prof_mark(PROF_NOTES);
    if (screen_check) {
        screen_check_failures += sheet_check_marked(cx, cy, screen_frames[screen_current].drawn);
        screen_check_failures += world_check_kept();
    }
    screen_end(sheet_covers(cx, cy));
}
