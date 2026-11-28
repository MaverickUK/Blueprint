/* main.c: the command line and the main loop.
 *
 *   BLUEPRT                       play LEVEL1.TXT
 *   BLUEPRT /LEVEL=FILE.TXT       play another level
 *   BLUEPRT /DEMO=n /DUMP=F.BIN   play scripted scene n, then write the screen to F.BIN
 *   BLUEPRT /BENCH                time the logic and the drawing on the busiest scenes
 *   BLUEPRT /BENCH /NOVSYNC       the same without waiting for the screen: the raw speed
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
#include "demo.h"
#include "version.h"

#define MAX_TICKS_A_FRAME 4
#define BENCH_SCENES 4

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

static unsigned long play(void)
{
    Input in;
    unsigned long first = plat_ticks(), last = first, now, n, i;

    if (trace)
        plat_trace = trace_step;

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
            if (in.quit)
                return now - first;
            TRACE("tick");
            game_tick(&in);
        }
        TRACE("render");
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
    for (t = 0; t < length; t++) {
        demo_input(n, &in);
        game_tick(&in);
    }
    game_render();
    plat_present(gfx_fb);
    if (dump != 0 && !plat_dump(dump, gfx_fb))
        return 0;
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
    const char *level = "LEVEL1.TXT", *dump = 0, *v;
    int i, demo = -1, ticks = 0, bench = 0, ok = 1;
    unsigned long played = 0;
    Bench results[BENCH_SCENES];
    static const int bench_demos[BENCH_SCENES] = {0, 6, 7, 20};  /* the last: the office block */

    for (i = 1; i < argc; i++) {
        if (arg_is(argv[i], "LEVEL", &v))
            level = v;
        else if (arg_is(argv[i], "DEMO", &v))
            demo = atoi(v);
        else if (arg_is(argv[i], "TICKS", &v))
            ticks = atoi(v);
        else if (arg_is(argv[i], "DUMP", &v))
            dump = v;
        else if (arg_is(argv[i], "BENCH", 0))
            bench = 1;
        else if (arg_is(argv[i], "NOVSYNC", 0))
            plat_vsync = 0;
        else if (arg_is(argv[i], "TRACE", 0))
            trace = fopen("TRACE.TXT", "w");
        else {
            printf("Blueprint " BLUEPRINT_VERSION "\n\n"
                   "  BLUEPRT                      play\n"
                   "  BLUEPRT /LEVEL=FILE.TXT      play another level\n"
                   "  BLUEPRT /DEMO=n /DUMP=F.BIN  play scripted scene n (0-%d), write the screen\n"
                   "  BLUEPRT /BENCH [/NOVSYNC]    time the busiest scenes\n", DEMO_COUNT - 1);
            return 1;
        }
    }
    if (demo >= DEMO_COUNT) {
        printf("There are demos 0 to %d\n", DEMO_COUNT - 1);
        return 1;
    }
    if (!game_init(level))
        return 1;
    if (!plat_init())
        return 1;
    if (demo >= 0)
        ok = run_demo(demo, ticks, dump);
    else if (bench)
        for (i = 0; i < BENCH_SCENES; i++)
            run_bench(bench_demos[i], &results[i]);
    else
        played = play();
    plat_shutdown();
    if (played > 0)
        printf("Blueprint: played for %lu seconds.\n", played / TICK_HZ);
    if (bench)
        for (i = 0; i < BENCH_SCENES; i++)
            print_bench(&results[i]);
    return ok ? 0 : 1;
}
