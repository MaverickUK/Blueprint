/* common.c: the sine table, integer square root and random numbers. */
#include "common.h"
#include "plat.h"

/* sin(i * 2pi / 256) * 256, made by a few lines of Python. */
const int sin_tab[256] = {
       0,    6,   13,   19,   25,   31,   38,   44,   50,   56,   62,   68,   74,   80,   86,   92,
      98,  104,  109,  115,  121,  126,  132,  137,  142,  147,  152,  157,  162,  167,  172,  177,
     181,  185,  190,  194,  198,  202,  206,  209,  213,  216,  220,  223,  226,  229,  231,  234,
     237,  239,  241,  243,  245,  247,  248,  250,  251,  252,  253,  254,  255,  255,  256,  256,
     256,  256,  256,  255,  255,  254,  253,  252,  251,  250,  248,  247,  245,  243,  241,  239,
     237,  234,  231,  229,  226,  223,  220,  216,  213,  209,  206,  202,  198,  194,  190,  185,
     181,  177,  172,  167,  162,  157,  152,  147,  142,  137,  132,  126,  121,  115,  109,  104,
      98,   92,   86,   80,   74,   68,   62,   56,   50,   44,   38,   31,   25,   19,   13,    6,
       0,   -6,  -13,  -19,  -25,  -31,  -38,  -44,  -50,  -56,  -62,  -68,  -74,  -80,  -86,  -92,
     -98, -104, -109, -115, -121, -126, -132, -137, -142, -147, -152, -157, -162, -167, -172, -177,
    -181, -185, -190, -194, -198, -202, -206, -209, -213, -216, -220, -223, -226, -229, -231, -234,
    -237, -239, -241, -243, -245, -247, -248, -250, -251, -252, -253, -254, -255, -255, -256, -256,
    -256, -256, -256, -255, -255, -254, -253, -252, -251, -250, -248, -247, -245, -243, -241, -239,
    -237, -234, -231, -229, -226, -223, -220, -216, -213, -209, -206, -202, -198, -194, -190, -185,
    -181, -177, -172, -167, -162, -157, -152, -147, -142, -137, -132, -126, -121, -115, -109, -104,
     -98,  -92,  -86,  -80,  -74,  -68,  -62,  -56,  -50,  -44,  -38,  -31,  -25,  -19,  -13,   -6,
};

char *int_text(char *buf, int n)
{
    char tmp[12];
    int i = 0, j = 0;
    unsigned u = n < 0 ? 0u - (unsigned)n : (unsigned)n;

    do {
        tmp[i++] = (char)('0' + u % 10);
        u /= 10;
    } while (u != 0);
    if (n < 0)
        buf[j++] = '-';
    while (i > 0)
        buf[j++] = tmp[--i];
    buf[j] = 0;
    return buf;
}

int isqrt(int n)
{
    int root = 0, bit = 1 << 30;

    if (n <= 0)
        return 0;
    while (bit > n)
        bit >>= 2;
    while (bit != 0) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

unsigned int rnd_state = 12345u;

void rnd_seed(unsigned int seed)
{
    rnd_state = seed;
}

int rnd(int n)
{
    rnd_state = rnd_state * 1103515245u + 12345u;
    if (n <= 0)
        return 0;
    return (int)((rnd_state >> 16) % (unsigned int)n);
}

int rnd_pm(int n)
{
    return rnd(2 * n + 1) - n;
}

unsigned int vrnd_state = 54321u;

int vrnd(int n)
{
    vrnd_state = vrnd_state * 1103515245u + 12345u;
    if (n <= 0)
        return 0;
    return (int)((vrnd_state >> 16) % (unsigned int)n);
}

int vrnd_pm(int n)
{
    return vrnd(2 * n + 1) - n;
}

int normalise(int dx, int dy, int *ux, int *uy)
{
    int len;

    /* Scale down big vectors first so dx * dx can't overflow 32 bits. */
    while (ABS(dx) > 20000 || ABS(dy) > 20000) {
        dx >>= 1;
        dy >>= 1;
    }
    len = isqrt(dx * dx + dy * dy);
    if (len == 0) {
        *ux = 256;
        *uy = 0;
        return 0;
    }
    *ux = dx * 256 / len;
    *uy = dy * 256 / len;
    return len;
}

int angle_of(int dx, int dy)
{
    int ax = ABS(dx), ay = ABS(dy), a;

    if (ax == 0 && ay == 0)
        return 0;
    if (ax >= ay)
        a = 32 * ay / ax;           /* 0..32: within 45 degrees of the x axis */
    else
        a = 64 - 32 * ax / ay;      /* 32..64 */
    if (dx < 0)
        a = 128 - a;
    if (dy < 0)
        a = 256 - a;
    return a & 255;
}

/* ---- Timing for /BENCH (plat.h) ---- */

unsigned long prof[PROF_COUNT];
int prof_on;
static unsigned long prof_last;

void prof_start(void)
{
    if (prof_on)
        prof_last = plat_clock();
}

void prof_mark(int section)
{
    unsigned long now;

    if (!prof_on)
        return;
    now = plat_clock();
    prof[section] += now - prof_last;
    prof_last = now;
}

void logic_rng_snapshot(unsigned *out)
{
    out[0]=rnd_state;
    out[1]=vrnd_state;
}
