/* settings.h: what the player can trade for speed, and the sound, kept in BLUEPRT.CFG.
 *
 * Each setting changes only what's drawn, never the game: the scripted scenes, the tours and
 * the benchmark ignore BLUEPRT.CFG, and take settings only from the command line (/DETAIL=,
 * /LETTERBOX, /HALF), so `make shots` doesn't change with them.
 *
 *  - Detail: FULL is every note on the drawing. ESSENTIAL keeps what you play by (the aim
 *    line and what it's on, enemy tags, the warnings, the walker's numbered parts) and drops
 *    the rest (dimension lines, the walker's parts list and height). OFF keeps only the aim
 *    line.
 *  - Letterbox: a band of 16 rows at the top (the HUD) and at the foot (the sheet's title)
 *    that don't scroll, so there's 16% less of each frame to send to the EGA while you move.
 *  - Half particles: every other particle is drawn. They all still exist, and still light gas.
 *
 * With no BLUEPRT.CFG, a 386 starts with essential detail, a letterbox and half the
 * particles; anything faster, with everything full. Changing a setting writes the file.
 */
#ifndef SETTINGS_H
#define SETTINGS_H

enum { DETAIL_FULL, DETAIL_ESSENTIAL, DETAIL_OFF, DETAIL_COUNT };

typedef struct {
    int detail;             /* DETAIL_ */
    int letterbox;          /* 1: the bands */
    int half_particles;     /* 1: draw every other one */
    int sound;              /* SOUND_ (sound.h), or -1: whatever the machine has */
} Settings;

extern Settings settings;
extern const char *const detail_names[DETAIL_COUNT];

#define SETTINGS_FILE "BLUEPRT.CFG"
#define LETTERBOX_BAND 16   /* rows, top and bottom */

void settings_for_cpu(int cpu);         /* the defaults: cpu 3 is a 386, 4 a 486 or better */
int  settings_load(const char *path);   /* 0 if there's no such file */
void settings_save(const char *path);

#endif
