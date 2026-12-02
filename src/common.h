/* common.h: fixed-point maths, random numbers and the screen size, used everywhere.
 *
 * Blueprint does no floating point: a 386 has no FPU unless a 387 was fitted, and emulating
 * one is slow. Positions and velocities are "fixed point" ints with 8 bits of fraction,
 * so FIX(1) is one pixel and 128 is half a pixel. int is 32 bits on wcc386 and on the host.
 */
#ifndef COMMON_H
#define COMMON_H

#define SCREEN_W 320
#define SCREEN_H 200

#define TICK_HZ 70              /* the game runs this many logic steps a second */

#define FIX_SHIFT 8
#define FIX(n)    ((n) * (1 << FIX_SHIFT))      /* a multiply: shifting a negative left is undefined */
#define UNFIX(f)  ((f) >> FIX_SHIFT)        /* arithmetic shift: rounds towards -infinity */
#define FMUL(a, b) (((a) * (b)) >> FIX_SHIFT)

#define ABS(a)    ((a) < 0 ? -(a) : (a))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define CLAMP(v, lo, hi) ((v) < (lo) ? (lo) : (v) > (hi) ? (hi) : (v))
#define SIGN(a)   ((a) < 0 ? -1 : (a) > 0 ? 1 : 0)

/* Angles are bytes: 256 to the circle, 0 is right, 64 is down (screen y grows down). */
extern const int sin_tab[256];
#define SIN(a) (sin_tab[(a) & 255])
#define COS(a) (sin_tab[((a) + 64) & 255])

int isqrt(int n);
/* n in decimal into buf, exactly as sprintf(buf, "%d", n) writes it (12 characters at
 * most), without its cost: a sprintf is thousands of clocks on a 386, and labels are
 * written every frame. */
char *int_text(char *buf, int n);

/* A small fast generator (an LCG): deterministic, so a scripted demo plays the same each time. */
void rnd_seed(unsigned int seed);
int  rnd(int n);                 /* 0 .. n-1 */
int  rnd_pm(int n);              /* -n .. n */

/* A second generator, for drawing only (flicker, shake): so how many frames get drawn
 * never changes what happens in the game. */
int  vrnd(int n);
int  vrnd_pm(int n);
/* The same generator inline, for drawing that takes dozens of numbers a tile (flames):
 * VRND_WORD() is one step, the 16 bits vrnd takes its remainder of. A remainder by a
 * constant power of two is a mask; by 3 or 6, a multiply and a shift (exact for 16 bits:
 * 43691 is 2^17 / 3 rounded up), where the divide vrnd does costs a 486 some 40 clocks. */
extern unsigned int vrnd_state;
#define VRND_WORD() ((vrnd_state = vrnd_state * 1103515245u + 12345u) >> 16)
#define MOD3_16(x) ((x) - 3u * (((x) * 43691u) >> 17))
#define MOD6_16(x) ((x) - 6u * (((x) * 43691u) >> 18))

/* Unit vector (scaled by 256) from (dx, dy); returns the length in the same units as dx, dy. */
int  normalise(int dx, int dy, int *ux, int *uy);

/* The byte angle of (dx, dy), to within a few degrees: good enough to draw by. */
int  angle_of(int dx, int dy);

#endif
