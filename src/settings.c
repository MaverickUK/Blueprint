/* settings.c: the settings, and BLUEPRT.CFG. See settings.h. */
#include <stdio.h>
#include <string.h>
#include "settings.h"

Settings settings = {DETAIL_FULL, 0, 0, -1};

const char *const detail_names[DETAIL_COUNT] = {"FULL", "ESSENTIAL", "OFF"};

void settings_for_cpu(int cpu)
{
    int slow = cpu <= 3;

    settings.detail = slow ? DETAIL_ESSENTIAL : DETAIL_FULL;
    settings.letterbox = slow;
    settings.half_particles = slow;
    settings.sound = -1;
}

/* The file is a line a setting, NAME=number, so it's easy to read and edit:
 *   DETAIL=1
 *   LETTERBOX=0
 *   HALF=0
 *   SOUND=2
 * Anything it doesn't know is skipped; anything missing stays as it was. */
int settings_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[40];
    int v;

    if (f == 0)
        return 0;
    while (fgets(line, sizeof line, f) != 0) {
        if (sscanf(line, "DETAIL=%d", &v) == 1 && v >= 0 && v < DETAIL_COUNT)
            settings.detail = v;
        else if (sscanf(line, "LETTERBOX=%d", &v) == 1)
            settings.letterbox = v != 0;
        else if (sscanf(line, "HALF=%d", &v) == 1)
            settings.half_particles = v != 0;
        else if (sscanf(line, "SOUND=%d", &v) == 1)
            settings.sound = v;
    }
    fclose(f);
    return 1;
}

void settings_save(const char *path)
{
    FILE *f = fopen(path, "w");

    if (f == 0)
        return;                             /* a read-only disk: the settings last until you quit */
    fprintf(f, "DETAIL=%d\nLETTERBOX=%d\nHALF=%d\nSOUND=%d\n", settings.detail,
            settings.letterbox, settings.half_particles, settings.sound);
    fclose(f);
}
