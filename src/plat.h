/* plat.h: the only door to the hardware.
 *
 * Everything else in Blueprint is plain C that draws into a 320x200 byte-per-pixel buffer
 * and reads an Input. plat_dos.c does this for DOS (EGA, keyboard and timer interrupts,
 * the INT 33h mouse); plat_host.c does it on a modern machine for scripted screenshots.
 */
#ifndef PLAT_H
#define PLAT_H

typedef struct {
    int left, right, jump, fire;   /* held: 1 or 0 */
    int jump_hit;                  /* jump pressed this tick (a new press, not a repeat) */
    int shield;                    /* held: 1 or 0 */
    int crouch;                    /* held: duck */
    int weapon;                    /* 1..WEAPON_COUNT pressed this tick, else 0 */
    int mouse_x, mouse_y;          /* screen pixels: 0..319, 0..199 */
    int have_mouse;
    int wheel;                     /* the mouse wheel's notches this tick: + towards you */
    int restart, debug, quit;      /* pressed this tick */
    int up, down, enter;           /* pressed this tick: for the level register */
} Input;

int  plat_init(void);                          /* 0 on failure, having printed why */
void plat_shutdown(void);
unsigned long plat_ticks(void);                /* counts TICK_HZ a second */
unsigned long plat_clock(void);                /* counts PLAT_CLOCK_HZ a second: for timing */
#define PLAT_CLOCK_HZ 1193182L                 /* the PIT's input clock */

/* Where a frame's time goes, for /BENCH: each prof_mark(section) adds the time since the
 * last mark (or prof_start) to that section, in plat_clock counts. Marks do nothing unless
 * prof_on is set, so play never pays for them. */
enum {
    PROF_LOGIC,                 /* game_tick: physics, AI, everything that happens */
    PROF_SHEET,                 /* the frame begun as a copy of the sheet, changed tiles redrawn */
    PROF_WORLD,                 /* fire, gas, creaking, props, machines, the boss */
    PROF_ACTORS,                /* gibs, bodies, projectiles, particles, flashes, pickups */
    PROF_NOTES,                 /* annotations, notes, title block, HUD */
    PROF_CELLS,                 /* plat_present: which cells to send (screen.h) */
    PROF_CONVERT,               /* ... turning them into the EGA's four planes */
    PROF_WAIT,                  /* ... waiting for a retrace, if the page might still show */
    PROF_SEND,                  /* ... copying them to video memory, and the flip */
    PROF_COUNT
};
extern unsigned long prof[PROF_COUNT];
extern int prof_on;
void prof_start(void);
void prof_mark(int section);
void plat_input(Input *in);
void plat_present(const unsigned char *fb);    /* show a finished frame */
extern int plat_vsync;                         /* 1: plat_present waits for the frame to be on the screen */
extern int plat_full;                          /* 1: send the whole frame to the screen, every time */
extern int plat_noscroll;                      /* 1: no hardware scrolling, even with the memory */
extern int plat_check_screen;                  /* /CHECKSCREEN: read each page sent back, and */
extern long plat_screen_failures;              /* count the frames it doesn't match (DOS only) */
extern long plat_sent_whole;                   /* frames sent to the screen whole, and pages */
extern long plat_pages_moved;                  /* moved within video memory (DOS only) */
const char *plat_video(void);                  /* how frames get to the screen, in words */
extern void (*plat_trace)(const char *step);    /* /TRACE: called at each step, if set */
int  plat_cpu(void);                           /* 3: a 386; 4: a 486 or better */
int  plat_dump(const char *path, const unsigned char *fb);  /* the shown frame to a file */

/* Sound (sound.h decides what plays; this is the hardware).
 *  - The PC speaker plays a script, a timer divisor a tick (0: silent), stepped by the
 *    70 Hz timer interrupt. A new script replaces the one playing; n 0 is quiet.
 *  - The Sound Blaster plays what plat_mixer mixes, from the card's own interrupt.
 * plat_sound_tick is called once a game tick: the host build records the mix there. */
int  plat_blaster(void);                         /* 1 if a Sound Blaster was found */
int  plat_wheel(void);                           /* 1 if the mouse driver reports a wheel */
void plat_sound_start(int device);               /* sound.h's SOUND_OFF, _SPEAKER, _BLASTER */
void plat_speaker(const unsigned short *divisors, int n);
extern void (*plat_mixer)(unsigned char *buf, int n);
void plat_sound_tick(void);

#endif
