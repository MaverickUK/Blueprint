/* demo.h: scripted scenes, for screenshots (/DEMO=n /DUMP=file) and timing (/BENCH).
 * Each puts the player somewhere in LEVEL1.TXT and plays a few seconds of input. */
#ifndef DEMO_H
#define DEMO_H

#include "plat.h"

#define DEMO_COUNT 25

const char *demo_name(int n);
int  demo_start(int n);             /* sets the scene up; returns how many ticks it runs */
void demo_input(int n, Input *in);  /* this tick's input */

#endif
