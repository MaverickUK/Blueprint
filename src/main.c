/* main.c: the command line and the main loop.
 *
 *   BLUEPRT                       the level register: choose a level, Esc to come back
 *   BLUEPRT /LEVEL=FILE.TXT       play that level (Esc quits), in free play
 *   BLUEPRT /LEVEL=F /MISSION=n   ... with mission n (mission.h): 1 clear the sheet, 2 against
 *                                 the clock, 3 reach, 4 retrieve
 *   BLUEPRT /MENU /DUMP=F.BIN     draw the register, and write the screen to F.BIN
 *   BLUEPRT /DEMO=n /DUMP=F.BIN   play scripted scene n, then write the screen to F.BIN
 *   BLUEPRT /LEVEL=F /TOUR=T.TXT /RECORD=R.BIN   play a scripted tour (tour.h) of level F,
 *                                 writing every other frame to R.BIN: 35 a second, for a video
 *   BLUEPRT /BENCH                time the logic and the drawing on the busiest scenes
 *   BLUEPRT /BENCH /NOVSYNC       the same without waiting for the screen: the raw speed
 *   BLUEPRT /BENCH=n              time scripted scene n alone
 *   BLUEPRT /MENU=SETTINGS /DUMP=F.BIN   the settings sheet, written to F.BIN
 *   ... /DETAIL=FULL|ESSENTIAL|OFF /LETTERBOX /HALF   settings (settings.h) for the scenes,
 *                                 tours and timing, which don't read BLUEPRT.CFG
 *
 * The game runs a fixed 70 ticks a second, whatever the frame rate: on a slow machine it
 * draws fewer frames but plays at the same speed (up to 4 ticks a frame, past which it
 * slows down rather than jump about).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "common.h"
#include "gfx.h"
#include "plat.h"
#include "game.h"
#include "menu.h"
#include "demo.h"
#include "tour.h"
#include "world.h"
#include "body.h"
#include "boss.h"
#include "mission.h"
#include "sound.h"
#include "settings.h"
#include "version.h"

#define MAX_TICKS_A_FRAME 4
#define BENCH_SCENES 8

static int arg_is(const char *arg, const char *name, const char **value)
{
    size_t n = strlen(name);
    size_t i;

    if (arg[0] != '/' && arg[0] != '-')
        return 0;
    for (i = 0; i < n; i++)
        if (toupper((unsigned char)arg[1 + i]) != name[i])
            return 0;
    if (value != 0) {
        if (arg[1 + n] != '=')
            return 0;
        *value = arg + 2 + n;
    } else if (arg[1 + n] != 0) {
        return 0;
    }
    return 1;
}

/* Returns how many ticks it ran for. */
/* /TRACE: a line in TRACE.TXT at each step of each frame, flushed, so that if the game
 * stops, the last line says where. For hunting hangs; slow. */
static FILE *trace;
#define TRACE(step) do { if (trace) { fprintf(trace, "%lu %s\n", frames, step); fflush(trace); } } while (0)

static unsigned long frames;

static void trace_step(const char *step)
{
    TRACE(step);
}

/* Plays until Esc. With the register (from_menu), Esc in a level goes back to it, and Esc
 * there quits; without it, the level's already loaded and Esc quits. */
static unsigned long play(int from_menu)
{
    Input in;
    unsigned long first = plat_ticks(), last = first, now, n, i;
    int in_menu = from_menu, choice, current = -1;

    if (trace)
        plat_trace = trace_step;
    if (from_menu)
        menu_start();

    for (;;) {
        now = plat_ticks();
        n = now - last;
        if (n == 0)
            continue;
        last = now;
        if (n > MAX_TICKS_A_FRAME)
            n = MAX_TICKS_A_FRAME;
        frames++;
        for (i = 0; i < n; i++) {
            TRACE("input");
            plat_input(&in);
            if (in_menu) {
                choice = menu_tick(&in);
                if (choice == MENU_QUIT)
                    return now - first;
                if (choice >= 0) {
                    mission_set(menu_mode());
                    rnd_seed((unsigned)plat_ticks());   /* a different game each time */
                    if (game_init(menu_file(choice))) {
                        in_menu = 0;
                        current = choice;
                    }
                }
                continue;
            }
            if (in.quit) {
                if (!from_menu)
                    return now - first;
                in_menu = 1;                    /* back to the register */
                menu_start();
                continue;
            }
            TRACE("tick");
            game_tick(&in);
            plat_sound_tick();
            if (game_next()) {                  /* approved: on to the next sheet */
                choice = from_menu ? menu_next(current) : -1;
                rnd_seed((unsigned)plat_ticks());
                if (choice >= 0 && game_init(menu_file(choice))) {
                    current = choice;
                } else if (from_menu) {
                    in_menu = 1;                /* that was the last: the register */
                    menu_start();
                } else {
                    return now - first;
                }
            }
        }
        TRACE("render");
        if (in_menu)
            menu_render((int)frames);
        else
            game_render();
        TRACE("present");
        plat_present(gfx_fb);
    }
}

static int run_demo(int n, int ticks, const char *dump)
{
    Input in;
    int t, length = demo_start(n);

    if (ticks > 0)
        length = ticks;
    /* Every tick drawn and shown, as in play: on DOS, the last frame read back from the EGA
     * then depends on every frame before it having got there right (plat_present only
     * sends what's changed). */
    for (t = 0; t < length; t++) {
        demo_input(n, &in);
        game_tick(&in);
        game_render();
        plat_present(gfx_fb);
    }
    game_render();
    plat_present(gfx_fb);
    if (dump != 0 && !plat_dump(dump, gfx_fb))
        return 0;
    return 1;
}

/* A tour, with every other frame appended to record (320x200 bytes each, a colour a byte).
 * Once a second it prints where the player is and how many are left, to help write one. */
static int run_tour(const char *path, const char *record)
{
    Input in;
    FILE *out = 0;
    int t, i, left;
    char status[48];

    if (!tour_load(path)) {
        printf("Can't read the tour %s\n", path);
        return 0;
    }
    if (record != 0 && (out = fopen(record, "wb")) == 0)
        return 0;
    for (t = 0; tour_input(&in); t++) {
        game_tick(&in);
        plat_sound_tick();
        if (t % TICK_HZ == 0) {
            for (i = 1, left = 0; i < MAX_BODIES; i++)
                left += bodies[i].active && bodies[i].team != player->team;
            printf("%3ds  tile %3d,%2d  hp %3d  %s  enemies %d", t / TICK_HZ,
                   UNFIX(player->x) / TILE, UNFIX(player->y) / TILE, player->hp,
                   player->active ? "     " : "DEAD ", left);
            if (boss_status(status))
                printf("  %s", status);
            printf("\n");
        }
        if (t % 2 == 0) {
            game_render();
            plat_present(gfx_fb);
            if (out != 0)
                fwrite(gfx_fb, SCREEN_W * SCREEN_H, 1, out);
        }
    }
    if (out != 0)
        fclose(out);
    return 1;
}

/* Timing: every tick is drawn, so this is how fast frames can go, split into thirds. */
typedef struct { const char *name; long frames, logic, draw, show, total; } Bench;

static void run_bench(int n, Bench *b)
{
    Input in;
    int t, length = demo_start(n);
    unsigned long t0, t1, t2, t3, start = plat_ticks();

    memset(b, 0, sizeof *b);
    b->name = demo_name(n);
    for (t = 0; t < length + 140; t++) {
        t0 = plat_ticks();
        demo_input(n, &in);
        game_tick(&in);
        t1 = plat_ticks();
        game_render();
        t2 = plat_ticks();
        plat_present(gfx_fb);
        t3 = plat_ticks();
        b->logic += (long)(t1 - t0);
        b->draw += (long)(t2 - t1);
        b->show += (long)(t3 - t2);
        b->frames++;
    }
    b->total = (long)(plat_ticks() - start);
}

static void print_bench(const Bench *b)
{
    long total = b->total > 0 ? b->total : 1;

    printf("%-12s %4ld frames in %5ld ms: %3ld fps.  logic %3ld%%  drawing %3ld%%  to the screen %3ld%%\n",
           b->name, b->frames, total * 1000 / TICK_HZ, b->frames * TICK_HZ / total,
           b->logic * 100 / total, b->draw * 100 / total, b->show * 100 / total);
}

int main(int argc, char **argv)
{
    const char *level = 0, *dump = 0, *tour = 0, *record = 0, *v;
    int i, demo = -1, ticks = 0, bench = 0, ok = 1, menu = 0, chosen = 0;
    unsigned long played = 0;
    Bench results[BENCH_SCENES];
    /* Level 1 (the start, gas burning, the door), the office block, the jumbo, the rig, the
     * walker and the factory. */
    static int bench_demos[BENCH_SCENES] = {0, 6, 7, 20, 27, 31, 32, 33};

    for (i = 1; i < argc; i++) {
        if (arg_is(argv[i], "LEVEL", &v))
            level = v;
        else if (arg_is(argv[i], "DEMO", &v))
            demo = atoi(v);
        else if (arg_is(argv[i], "TICKS", &v))
            ticks = atoi(v);
        else if (arg_is(argv[i], "DUMP", &v))
            dump = v;
        else if (arg_is(argv[i], "TOUR", &v))
            tour = v;
        else if (arg_is(argv[i], "RECORD", &v))
            record = v;
        else if (arg_is(argv[i], "BENCH", 0))
            bench = BENCH_SCENES;
        else if (arg_is(argv[i], "BENCH", &v)) {
            bench = 1;                          /* just the one scene */
            bench_demos[0] = atoi(v);
        }
        else if (arg_is(argv[i], "NOVSYNC", 0))
            plat_vsync = 0;
        else if (arg_is(argv[i], "FULL", 0))
            plat_full = 1;                      /* the whole frame to the EGA, every frame */
        else if (arg_is(argv[i], "MISSION", &v))
            mission_set(atoi(v));
        else if (arg_is(argv[i], "MENU", 0))
            menu = 1;
        else if (arg_is(argv[i], "MENU", &v))
            menu = toupper((unsigned char)v[0]) == 'S' ? 2 : 1;    /* 2: the settings sheet */
        else if (arg_is(argv[i], "DETAIL", &v)) {
            settings.detail = toupper((unsigned char)v[0]) == 'E' ? DETAIL_ESSENTIAL
                            : toupper((unsigned char)v[0]) == 'O' ? DETAIL_OFF : DETAIL_FULL;
            chosen = 1;
        } else if (arg_is(argv[i], "LETTERBOX", 0)) {
            settings.letterbox = 1;
            chosen = 1;
        } else if (arg_is(argv[i], "HALF", 0)) {
            settings.half_particles = 1;
            chosen = 1;
        }
        else if (arg_is(argv[i], "TRACE", 0))
            trace = fopen("TRACE.TXT", "w");
        else {
            printf("Blueprint " BLUEPRINT_VERSION "\n\n"
                   "  BLUEPRT                      choose a level, and play\n"
                   "  BLUEPRT /LEVEL=FILE.TXT      play that level\n"
                   "  BLUEPRT ... /MISSION=n       as mission n: 1 clear, 2 clock, 3 reach, 4 retrieve\n"
                   "  BLUEPRT /DEMO=n /DUMP=F.BIN  play scripted scene n (0-%d), write the screen\n"
                   "  BLUEPRT /BENCH [/NOVSYNC]    time the busiest scenes\n"
                   "  ... /DETAIL=FULL|ESSENTIAL|OFF /LETTERBOX /HALF   settings, for any of these\n",
                   DEMO_COUNT - 1);
            return 1;
        }
    }
    if (demo >= DEMO_COUNT || (bench == 1 && (bench_demos[0] < 0 || bench_demos[0] >= DEMO_COUNT))) {
        printf("There are demos 0 to %d\n", DEMO_COUNT - 1);
        return 1;
    }
    /* The scripted scenes and the timing start in level 1, unless told otherwise; play
     * starts at the register, unless given a level. */
    if ((level != 0 || demo >= 0 || bench || tour != 0) && !game_init(level != 0 ? level : "LEVEL1.TXT"))
        return 1;
    if (!plat_init())
        return 1;
    /* Sound: the Blaster if there is one, else the speaker; none for the scripted scenes,
     * or for a tour unless it's recording (when the host build records the Blaster). */
    sound_load("SOUNDS.DAT");
    /* Played, not scripted: the settings saved, or the machine's, unless the command line
     * gave some. */
    if (demo < 0 && !bench && tour == 0 && !menu && !chosen && !settings_load(SETTINGS_FILE))
        settings_for_cpu(plat_cpu());
    if (demo < 0 && !bench && (tour == 0 || record != 0)) {
        if (settings.sound == SOUND_OFF || settings.sound == SOUND_SPEAKER
                || (settings.sound == SOUND_BLASTER && plat_blaster()))
            sound_set_device(settings.sound);
        else                                    /* none chosen, or no Blaster to play it */
            sound_set_device(plat_blaster() ? SOUND_BLASTER : SOUND_SPEAKER);
    }
    if (menu) {
        menu_start();
        if (menu == 2)
            menu_open_settings();
        menu_render(0);
        plat_present(gfx_fb);
        if (dump != 0 && !plat_dump(dump, gfx_fb))
            ok = 0;
    } else if (tour != 0)
        ok = run_tour(tour, record);
    else if (demo >= 0)
        ok = run_demo(demo, ticks, dump);
    else if (bench)
        for (i = 0; i < bench; i++)
            run_bench(bench_demos[i], &results[i]);
    else
        played = play(level == 0);
    plat_shutdown();
    if (played > 0)
        printf("Blueprint: played for %lu seconds; sound: %s.\n", played / TICK_HZ,
               sound_device_names[sound_device()]);
    for (i = 0; i < bench; i++)
        print_bench(&results[i]);
    return ok ? 0 : 1;
}
