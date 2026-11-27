/* plat_host.c: the platform on a modern machine, with no screen or input: for running the
 * scripted scenes (/DEMO=n /DUMP=file) and timing them, built with the host's own C
 * compiler by tools/host.sh. The game code is the same as on DOS. */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "common.h"
#include "plat.h"

int plat_vsync = 1;
void (*plat_trace)(const char *step);

int plat_init(void)
{
    return 1;
}

void plat_shutdown(void)
{
}

unsigned long plat_ticks(void)
{
    return (unsigned long)((double)clock() * TICK_HZ / CLOCKS_PER_SEC);
}

void plat_input(Input *in)
{
    memset(in, 0, sizeof *in);
    in->quit = 1;               /* nothing to play with here: /DEMO=n */
}

void plat_present(const unsigned char *fb)
{
    (void)fb;
}

int plat_dump(const char *path, const unsigned char *fb)
{
    FILE *f = fopen(path, "wb");

    if (f == 0) {
        printf("Can't write %s\n", path);
        return 0;
    }
    fwrite(fb, 1, SCREEN_W * SCREEN_H, f);
    fclose(f);
    return 1;
}
