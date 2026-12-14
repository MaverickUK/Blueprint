/* collapse.c: how much of a level can come down at once. A host-only check, built by
 * tools/collapse.sh from the game's own sources (all but main.c and plat_dos.c).
 *
 * It loads a level, lights or blasts every timber prop at once (or those in a box of
 * tiles), runs the level for a while with nobody touching the keys, and says each second
 * how many tiles have fallen, and how many particles and gibs there are: a level that can
 * lose much of itself at once, or keeps the particles at their limit for long, is one a 386
 * can't draw. At the end, the level as it's left, a character a tile, if asked.
 *
 *   collapse LEVEL.TXT lit|blast [x0 y0 x1 y1] [seconds] [map.txt]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "world.h"
#include "game.h"
#include "particle.h"
#include "gib.h"

/* Tiles that can fall: anything but air and bedrock. */
static int standing(void)
{
    int x, y, n = 0;

    for (y = 0; y < world_h; y++)
        for (x = 0; x < world_w; x++)
            if (world[y][x].mat != M_EMPTY && world[y][x].mat != M_BEDROCK)
                n++;
    return n;
}

static void write_map(const char *path)
{
    FILE *f = fopen(path, "w");
    int x, y, ch;

    if (f == 0) {
        printf("Can't write %s\n", path);
        return;
    }
    for (y = 0; y < world_h; y++) {
        for (x = 0; x < world_w; x++) {
            ch = materials[world[y][x].mat].symbol;
            fputc(ch >= ' ' ? ch : '?', f);         /* controls' tiles have no symbol */
        }
        fputc('\n', f);
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    int blast, x, y, t, before, props = 0, worst = 0, x0 = 0, y0 = 0, x1 = 9999, y1 = 9999;
    int secs = 30, at_limit = 0, a = 3;
    const char *map = 0;
    Input in;

    if (argc < 3 || (strcmp(argv[2], "lit") != 0 && strcmp(argv[2], "blast") != 0)) {
        printf("collapse LEVEL.TXT lit|blast [x0 y0 x1 y1] [seconds] [map.txt]\n");
        return 2;
    }
    blast = strcmp(argv[2], "blast") == 0;
    if (argc >= 7) {
        x0 = atoi(argv[3]);
        y0 = atoi(argv[4]);
        x1 = atoi(argv[5]);
        y1 = atoi(argv[6]);
        a = 7;
    }
    if (argc > a)
        secs = atoi(argv[a]);
    if (argc > a + 1)
        map = argv[a + 1];
    if (!game_init(argv[1])) {
        printf("Can't load %s\n", argv[1]);
        return 1;
    }
    rnd_seed(1234);
    game_restart();
    before = standing();
    for (y = 0; y < world_h; y++)
        for (x = 0; x < world_w; x++)
            if (world[y][x].mat == M_PROP && x >= x0 && x <= x1 && y >= y0 && y <= y1) {
                props++;
                if (blast)
                    world_damage(x, y, 10000, DMG_BLAST, 0, 0);
                else
                    world_ignite(x, y);
            }
    printf("%s: %d tiles that can fall; %d prop tiles %s\n", argv[1], before, props,
           blast ? "blasted" : "lit");
    memset(&in, 0, sizeof in);
    for (t = 1; t <= secs * TICK_HZ; t++) {
        game_tick(&in);
        if (particle_count() >= MAX_PARTICLES)
            at_limit++;
        if (t % TICK_HZ == 0) {
            int fallen = before - standing();

            printf("  %3d s: %5d fallen, %3d particles, %2d gibs\n", t / TICK_HZ, fallen,
                   particle_count(), gib_count());
            worst = fallen;
        }
    }
    printf("Fallen: %d of %d (%d%%); the particles at their limit for %d.%d s\n", worst,
           before, worst * 100 / (before > 0 ? before : 1), at_limit / TICK_HZ,
           at_limit % TICK_HZ * 10 / TICK_HZ);
    if (map != 0)
        write_map(map);
    return 0;
}
