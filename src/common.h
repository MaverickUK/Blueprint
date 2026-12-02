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

/* A check made as it compiles: the build stops at it, unless cond is true. For what code
 * outside C (the .asm files) assumes: a struct's layout, a constant. */
#define STATIC_CHECK(name, cond) typedef char static_check_##name[(cond) ? 1 : -1]

/* A small fast generator (an LCG): deterministic, so a scripted demo plays the same each time.
 *
 * Never call it (or vrnd) twice in one expression, such as two arguments of one call: C
 * leaves the order they're evaluated in to the compiler, and Watcom goes right to left
 * where gcc and clang go left to right, so the two builds would hand the same numbers to
 * different arguments and drift apart. Draw them into locals first, in the order written:
 *     int rvx = rnd_pm(64), rvy = -rnd(64);
 *     particle_spawn(P_SMOKE, x, y, rvx, rvy, 30, 0);
 * (Each initialiser is complete before the next begins.) */
void rnd_seed(unsigned int seed);
/* rnd(n): 0 .. n-1; rnd_pm(n): -n .. n. Defined here, inline: they're called hundreds of
 * times a tick (fire, gas, particles), and a call costs more than they do. */
extern unsigned int rnd_state, vrnd_state;
static __inline int rnd(int n)
{
    rnd_state = rnd_state * 1103515245u + 12345u;
    if (n <= 0)
        return 0;
    return (int)((rnd_state >> 16) % (unsigned int)n);
}
static __inline int rnd_pm(int n)
{
    return rnd(2 * n + 1) - n;
}

/* A second generator, for drawing only (flicker, shake): so how many frames get drawn
 * never changes what happens in the game. */
static __inline int vrnd(int n)
{
    vrnd_state = vrnd_state * 1103515245u + 12345u;
    if (n <= 0)
        return 0;
    return (int)((vrnd_state >> 16) % (unsigned int)n);
}
static __inline int vrnd_pm(int n)
{
    return vrnd(2 * n + 1) - n;
}

/* Unit vector (scaled by 256) from (dx, dy); returns the length in the same units as dx, dy. */
int  normalise(int dx, int dy, int *ux, int *uy);

/* The byte angle of (dx, dy), to within a few degrees: good enough to draw by. */
int  angle_of(int dx, int dy);

#endif
