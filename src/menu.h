/* menu.h: the level register, the first thing you see: every level as a drawing in a set,
 * with its sheet, drawing number, title and scale (from its title block), the sets each
 * under a heading (a level's "@SET TRAINING"). Choose one with
 * up and down or the mouse, and open it with Enter, Space or a click.
 */
#ifndef MENU_H
#define MENU_H

#include "plat.h"

#define MENU_QUIT -2
#define MENU_NONE -1

void menu_start(void);                  /* finds the levels: LEVEL1.TXT to LEVEL99.TXT */
int  menu_tick(const Input *in);        /* a level's number to open, MENU_NONE or MENU_QUIT */
const char *menu_file(int n);           /* level n's file */
int  menu_mode(void);                   /* the mission chosen (mission.h) */
int  menu_next(int n);                  /* the level after n in its set, or -1 if it was the last */
void menu_render(int frame);            /* into gfx_frame */
void menu_open_settings(void);          /* the settings sheet, as if chosen */

#endif
