/* tour.h: a scripted walk through a level, for recording videos (/TOUR=file /RECORD=file).
 *
 * A tour is a text file, a step a line:   ticks  keys  aim-x  aim-y
 *   ticks   how long the step lasts (70 a second)
 *   keys    held through it: L R (walk), J (jump: pressed at the step's start), F (fire),
 *           S (shield), D (duck), 1-8 (pick that weapon at the step's start), A (aim at the nearest
 *           enemy on screen instead, and with F, fire only when there is one); - for none
 *   aim     where the crosshair is, in pixels from the player's shoulder
 * Blank lines and lines starting ; are ignored.
 */
#ifndef TOUR_H
#define TOUR_H

#include "plat.h"

int tour_load(const char *path);    /* 0 if it won't read */
int tour_input(Input *in);          /* this tick's input; 0 once the tour is over */

#endif
