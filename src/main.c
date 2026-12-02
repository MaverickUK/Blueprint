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
 *   ... /NOSCROLL                 no hardware scrolling, even on a 256 KB EGA or a VGA
 *   ... /CHECKCELLS               check every frame marked all it drew (screen.h), for the
 *                                 scenes and tours: says how many cells weren't
 *   ... /CHECKSCREEN              read each frame back from the EGA after sending it, and
 *                                 say how many didn't match what was drawn (DOS only)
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
#include "screen.h"
#include "live.h"
#include "particle.h"
#include "gib.h"

#define MAX_TICKS_A_FRAME 4
#define BENCH_SCENES 10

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
            if(out && direct_mode)live_unpack(gfx_fb);
            if (out != 0)
                fwrite(gfx_fb, SCREEN_W * SCREEN_H, 1, out);
        }
    }
    if (out != 0)
        fclose(out);
    return 1;
}

/* Timing: every tick is drawn, so this is how fast frames can go, and where the time
 * goes, by the sections in plat.h, timed with the PIT (plat_clock). */
typedef struct {
    const char *name;
    long frames;
    unsigned long total, part[PROF_COUNT];     /* plat_clock counts, over all the frames */
    long whole, moved;                          /* frames sent whole; pages moved (plat.h) */
    unsigned long worst;                        /* the longest frame, after the first three */
    unsigned long worst_part[PROF_COUNT];       /* ... where its time went */
    int worst_tick, worst_particles, worst_gibs;    /* ... when, and what was about */
} Bench;

/* Hardware benchmark instrumentation. Dump the interval between consecutive
     * frame starts after timing has stopped, including the final frame's tail. */

    static unsigned long frame_start[1025];
    static const char *pitfile;
static const char *phasefile, *statefile, *displayfile;
int pair_pages, record_display;
unsigned long display_sample[7];
static unsigned long display_rows[1024][7];
extern int trace_logic;
extern unsigned long particle_clocks,world_clocks;
extern void logic_rng_snapshot(unsigned *);
extern unsigned long logic_particle_snapshot(void);
static unsigned long samples[1024][4], snapshots[1024][6];
unsigned long logic_crc(const void *data,unsigned n)
{
    static unsigned long table[256];
    static int ready;
    const unsigned char *p=data;
    unsigned long v=~0UL;
    unsigned i,j;
    if(!ready){
        for(i=0;i<256;i++){
            unsigned long k=i;
            for(j=0;j<8;j++)k=(k>>1)^((0UL-(k&1))&0xedb88320UL);
            table[i]=k;
        }
        ready=1;
    }
    while(n--)v=(v>>8)^table[(v^*p++)&255];
    return ~v;
}
static int save_rows(const char *name,const void *data,unsigned size,unsigned count)
{
    FILE *f=fopen(name,"ab");
    int ok;
    if(!f)return 0;
    ok=fwrite(data,size,count,f)==count;
    return !fclose(f) && ok;
}

    static int trace_failed;

    static void run_bench(int n, Bench *b)
{
    Input in;
    int t, i, length = demo_start(n);
    unsigned long start, before, took, was[PROF_COUNT];

    FILE *check=0;
    if(direct_requested)live_prepare();
    if(direct_requested && plat_check_screen){check=fopen("DIRECT.RAW","wb");if(!check){trace_failed=1;return;}}
    if (length + 140 > 1024) { trace_failed = 1; return; }
        memset(b, 0, sizeof *b);
    b->name = demo_name(n);
    memset(prof, 0, sizeof prof);
    plat_sent_whole = plat_pages_moved = 0;
    trace_logic=phasefile!=0;
    record_display=displayfile!=0;
    prof_on = 1;
    start = plat_clock();
    for (t = 0; t < length + 140; t++) {
        memcpy(was, prof, sizeof was);
        before = plat_clock();
        frame_start[t] = before;
        prof_start();
        demo_input(n, &in);
        game_tick(&in);
        prof_mark(PROF_LOGIC);
        game_render();                          /* marks SHEET, WORLD, ACTORS, NOTES */
        plat_present(gfx_fb);
        if(check && fwrite(gfx_fb,64000,1,check)!=1){trace_failed=1;break;}
        if(trace_logic){
            samples[t][0]=prof[PROF_LOGIC]-was[PROF_LOGIC];
            samples[t][1]=particle_clocks;
            samples[t][2]=world_clocks;
            samples[t][3]=particle_count();
        }
        if(record_display){
            display_sample[4]=prof[PROF_CELLS]-was[PROF_CELLS];
            display_sample[5]=prof[PROF_WAIT]-was[PROF_WAIT];
            display_sample[6]=particle_count();
            memcpy(display_rows[t],display_sample,sizeof display_sample);
        }
        if(statefile){
            unsigned rng[2];
            logic_rng_snapshot(rng);
            snapshots[t][0]=rng[0];snapshots[t][1]=rng[1];
            snapshots[t][2]=particle_count();
            snapshots[t][3]=logic_particle_snapshot();
            snapshots[t][4]=logic_crc(world,sizeof world);
            snapshots[t][5]=logic_crc(gfx_fb,SCREEN_W*SCREEN_H);
        }
        b->frames++;
        took = plat_clock() - before;
        if (t >= 3 && took > b->worst) {        /* the first three fill the three pages */
            b->worst = took;
            for (i = 0; i < PROF_COUNT; i++)
                b->worst_part[i] = prof[i] - was[i];
            b->worst_tick = t;
            b->worst_particles = particle_count();
            b->worst_gibs = gib_count();
        }
    }
    b->total = plat_clock() - start;
    record_display=0;
    if(displayfile && !save_rows(displayfile,display_rows,sizeof display_rows[0],b->frames))trace_failed=1;
    trace_logic=0;
    prof_on = 0;
    if(phasefile && !save_rows(phasefile,samples,sizeof samples[0],b->frames))trace_failed=1;
    if(statefile && !save_rows(statefile,snapshots,sizeof snapshots[0],b->frames))trace_failed=1;
    if(check && fclose(check))trace_failed=1;
        if (pitfile) {
            unsigned long hdr[2];
            FILE *out;
            hdr[0] = n;
            hdr[1] = b->frames;
            frame_start[b->frames] = start + b->total;
            for (i = 0; i < b->frames; i++)
                frame_start[i] = frame_start[i + 1] - frame_start[i];
            out = fopen(pitfile, "ab");
            if (!out) trace_failed = 1;
            else {
                if (fwrite(hdr, sizeof hdr, 1, out) != 1 ||
                    fwrite(frame_start, sizeof frame_start[0], b->frames, out) != b->frames)
                    trace_failed = 1;
                if (fclose(out)) trace_failed = 1;
            }
        }
        for (i = 0; i < PROF_COUNT; i++)
        b->part[i] = prof[i];
    b->whole = plat_sent_whole;
    b->moved = plat_pages_moved;
}

/* Tenths of a millisecond a frame. A tenth of a millisecond is 119.3 PIT clocks; the
 * clocks a frame are under 1.2 million, so times 100 stays inside 32 bits. */
static long tenths(const Bench *b, unsigned long clocks)
{
    unsigned long a_frame = clocks / (unsigned long)(b->frames > 0 ? b->frames : 1);

    return (long)(a_frame * 100 / (PLAT_CLOCK_HZ / 100));
}

static void print_bench(const Bench *b)
{
    static const char *const names[PROF_COUNT] = {
        "logic", "sheet", "world", "actors", "notes", "cells", "convert", "wait", "send"
    };
    long frame = tenths(b, b->total), t, worst = (long)(b->worst * 100 / (PLAT_CLOCK_HZ / 100));
    int i;

    printf("%-13s %4ld frames, %4ld.%ld ms a frame, %2ld fps, worst %ld.%ld ms\n", b->name,
           b->frames, frame / 10, frame % 10, frame > 0 ? 10000 / frame : 0, worst / 10,
           worst % 10);
    /* Two lines under 80 columns: drawing, then sending it to the EGA. */
    for (i = 0; i < PROF_COUNT; i++) {
        if (i == PROF_CELLS)
            printf("\n");
        t = tenths(b, b->part[i]);
        printf("  %-7s%4ld.%ld", names[i], t / 10, t % 10);
    }
    printf("  whole %ld moved %ld\n", b->whole, b->moved);
    /* And the worst frame, the same way: where a hitch comes from. */
    printf("  worst, tick %d, %d particles, %d gibs:\n", b->worst_tick, b->worst_particles,
           b->worst_gibs);
    for (i = 0; i < PROF_COUNT; i++) {
        if (i == PROF_CELLS)
            printf("\n");
        t = (long)(b->worst_part[i] * 100 / (PLAT_CLOCK_HZ / 100));
        printf("  %-7s%4ld.%ld", names[i], t / 10, t % 10);
    }
    printf("\n");
}

int main(int argc, char **argv)
{
    const char *level = 0, *dump = 0, *tour = 0, *record = 0, *v;
    int i, demo = -1, ticks = 0, bench = 0, ok = 1, menu = 0, chosen = 0;
    unsigned long played = 0;
    Bench results[BENCH_SCENES];
    /* SCENES.TXT (the start, gas burning, the door), the office block, the jumbo, the rig, the
     * walker and the factory; and moving: the jetpack, and the climb up the office block. */
    static int bench_demos[BENCH_SCENES] = {0, 6, 7, 20, 27, 31, 32, 33, 15, 36};

    for (i = 1; i < argc; i++) {
        if(arg_is(argv[i],"DIRECT",0))direct_requested=1;
        else if(arg_is(argv[i],"DISPLAY",&v))displayfile=v;
        else if(arg_is(argv[i],"PAGEPAIR",0))pair_pages=1;
        else if(arg_is(argv[i],"PHASE",&v))phasefile=v;
        else if(arg_is(argv[i],"STATE",&v))statefile=v;
        else if (arg_is(argv[i], "LEVEL", &v))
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
        else if (arg_is(argv[i], "PITFILE", &v))
            pitfile = v;
        else if (arg_is(argv[i], "NOVSYNC", 0))
            plat_vsync = 0;
        else if (arg_is(argv[i], "CHECKCELLS", 0))
            screen_check = 1;
        else if (arg_is(argv[i], "CHECKSCREEN", 0))
            plat_check_screen = 1;              /* each page sent, read back and compared */
        else if (arg_is(argv[i], "FULL", 0))
            plat_full = 1;                      /* the whole frame to the EGA, every frame */
        else if (arg_is(argv[i], "NOSCROLL", 0))
            plat_noscroll = 1;                  /* no hardware scrolling, to compare */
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
                   "  BLUEPRT /DIRECT              play with the experimental planar renderer\n"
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
    /* The scripted scenes and the timing start in SCENES.TXT (the first level as it was),
     * unless told otherwise; play starts at the register, unless given a level. */
    if ((level != 0 || demo >= 0 || bench || tour != 0) && !game_init(level != 0 ? level : "SCENES.TXT"))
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
        printf("Blueprint: played for %lu seconds; sound: %s; mouse wheel: %s.\n",
               played / TICK_HZ, sound_device_names[sound_device()], plat_wheel() ? "yes" : "no");
    if (bench)
        printf("Blueprint %s; video: %s\n", BLUEPRINT_VERSION, plat_video());
    for (i = 0; i < bench; i++)
        print_bench(&results[i]);
    if (screen_check) {
        printf("cells drawn on but not marked, or the sheet wrong: %ld\n", screen_check_failures);
        if (screen_check_failures > 0)
            ok = 0;
    }
    if (plat_check_screen) {
        printf("frames the screen didn't match: %ld; sent whole: %ld; pages moved: %ld\n",
               plat_screen_failures, plat_sent_whole, plat_pages_moved);
        if (plat_screen_failures > 0)
            ok = 0;
    }
    return ok && !trace_failed ? 0 : 1;
}
