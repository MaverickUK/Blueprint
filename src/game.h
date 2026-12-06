/* game.h: one level being played: ticks, the camera, the HUD. */
#ifndef GAME_H
#define GAME_H

#include "plat.h"

extern int cam_x, cam_y;            /* the screen's top left in the world, pixels */
extern unsigned long game_ticks;

int  game_init(const char *level);  /* 0 if the level won't load */
void game_restart(void);            /* the level as loaded, everyone back */
void game_tick(const Input *in);
void game_render(void);             /* into gfx_frame */
void game_render_view(int cx, int cy);  /* just the drawing, as a frame at (cx, cy) sees it */
void game_put_player(int tx, int ty, int weapon);   /* feet on tile (tx, ty) */
void game_show_title(int on);       /* the title block: on when a level starts */

/* Shots of weapon w picked up (at most three pickups' worth), and it in your hands.
 * What you have is player_ammo (weapon.h): all of it in free play; else the pistol, and
 * what you pick up. */
void game_give_ammo(int w, int shots);
void game_start_tile(int *tx, int *ty);     /* where you start: the way out, for Retrieve */
/* 1, once, when Enter is pressed on the approved sheet: play the next level. */
int  game_next(void);

/* Ticks the game runs on after a mission ends, before it stops and shows the sheet. */
#define GAME_END_SETTLE 105

#endif
