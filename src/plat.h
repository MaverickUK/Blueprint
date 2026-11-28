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
extern int plat_vsync;
extern void (*plat_trace)(const char *step);    /* /TRACE: called at each step, if set */      /* 1: plat_present waits for the frame to be on the screen */
int  plat_dump(const char *path, const unsigned char *fb);  /* the shown frame to a file */

#endif
