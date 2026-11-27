/* game.h: one level being played: ticks, the camera, the HUD. */
#ifndef GAME_H
#define GAME_H

#include "plat.h"

extern int cam_x, cam_y;            /* the screen's top left in the world, pixels */
extern unsigned long game_ticks;

int  game_init(const char *level);  /* 0 if the level won't load */
void game_restart(void);            /* the level as loaded, everyone back */
void game_tick(const Input *in);
void game_render(void);             /* into gfx_fb */
void game_put_player(int tx, int ty, int weapon);   /* feet on tile (tx, ty) */
void game_show_title(int on);       /* the title block: on when a level starts */

#endif
