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
    int restart, debug, quit;      /* pressed this tick */
    int up, down, enter;           /* pressed this tick: for the level register */
} Input;

int  plat_init(void);                          /* 0 on failure, having printed why */
void plat_shutdown(void);
unsigned long plat_ticks(void);                /* counts TICK_HZ a second */
void plat_input(Input *in);
void plat_present(const unsigned char *fb);    /* show a finished frame */
extern int plat_vsync;                         /* 1: plat_present waits for the frame to be on the screen */
extern int plat_full;                          /* 1: send the whole frame to the screen, every time */
extern void (*plat_trace)(const char *step);    /* /TRACE: called at each step, if set */
int  plat_cpu(void);                           /* 3: a 386; 4: a 486 or better */
int  plat_dump(const char *path, const unsigned char *fb);  /* the shown frame to a file */

/* Sound (sound.h decides what plays; this is the hardware).
 *  - The PC speaker plays a script, a timer divisor a tick (0: silent), stepped by the
 *    70 Hz timer interrupt. A new script replaces the one playing; n 0 is quiet.
 *  - The Sound Blaster plays what plat_mixer mixes, from the card's own interrupt.
 * plat_sound_tick is called once a game tick: the host build records the mix there. */
int  plat_blaster(void);                         /* 1 if a Sound Blaster was found */
void plat_sound_start(int device);               /* sound.h's SOUND_OFF, _SPEAKER, _BLASTER */
void plat_speaker(const unsigned short *divisors, int n);
extern void (*plat_mixer)(unsigned char *buf, int n);
void plat_sound_tick(void);

#endif
