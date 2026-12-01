/* mission.h: what a level asks of you, and the sheet that says you've done it.
 *
 * The mission is chosen on the level register. Its objectives are the drawing's numbered
 * notes, listed in the bottom left and struck through as they're done:
 *
 *   FREE PLAY          every weapon and endless jetpack fuel, no objective: the level
 *                      to play with (and the mission the scripted scenes and tours use)
 *   CLEAR THE SHEET    destroy every enemy, the boss too
 *   AGAINST THE CLOCK  the same, within the level's @CLOCK seconds
 *   REACH              get to the level's @REACH place
 *   RETRIEVE           find the level's @ITEM and bring it back to where you started
 *   DEMOLITION         break the level's @QUOTA percent of everything that can be broken,
 *                      within its @CLOCK seconds
 *
 * Outside free play you start with only the pistol and no jetpack fuel, and pick up the
 * rest (pickup.h). When every note is done the drawing is APPROVED: a sheet of how it
 * went, stamped. Out of time, it's REJECTED.
 */
#ifndef MISSION_H
#define MISSION_H

enum { MISSION_FREE, MISSION_CLEAR, MISSION_CLOCK, MISSION_REACH, MISSION_RETRIEVE,
       MISSION_DEMOLISH, MISSION_COUNT };

extern const char *const mission_names[MISSION_COUNT];
extern const char *const mission_blurbs[MISSION_COUNT];

/* For Demolition: how much of what could be broken when the level started has been, in
 * percent. */
int  mission_demolished(void);

/* How it went: counted by the game as it happens. */
typedef struct {
    long shots, hits, kills, tiles, deaths;
} Stats;
extern Stats stats;

#define MISSION_PLAYING   0
#define MISSION_APPROVED  1
#define MISSION_REJECTED -1

void mission_set(int mode);     /* for the next level started */
int  mission_mode(void);        /* what's being played: falls back to CLEAR if the level
                                 * has no place to reach or item to fetch */
void mission_start(void);       /* the level (re)starts */
void mission_tick(void);        /* after everything else has moved */
int  mission_state(void);
int  mission_end_ticks(void);   /* ticks since it was approved or rejected */
void mission_draw(int camx, int camy);  /* markers in the level, and the notes */
void mission_draw_end(void);    /* the approved (or rejected) sheet */

#endif
