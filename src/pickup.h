/* pickup.h: things to pick up by walking into them: weapons, health, shield, jetpack fuel,
 * and the item a Retrieve mission sends you for.
 *
 * Outside free play you start with the pistol, and find other weapons in the level, each
 * with a pickup's worth of shots (weapons[].pickup). '2' to '6' in a level file is a spot
 * for a weapon; each game, WEAPON_KINDS of the five are chosen at random (one at least
 * explosive), and the spots hold those. '7' is always the laser, and '8' TNT: they're not
 * among the five, so a level has them only where it says so. '+' is health, '=' is the shield mended, 'j' is
 * fuel for the jetpack (not in free play, where it never runs out). Each is drawn as a
 * part on the drawing, with a leader line and its name. The item comes from the level's
 * @ITEM line; carried, it rides on your back, and if you die it goes back where it was.
 */
#ifndef PICKUP_H
#define PICKUP_H

#define HEALTH_PICKUP 35        /* hit points a '+' gives back */
#define SHIELD_PICKUP 50        /* strength a '=' gives the shield back (mending it, if broken) */
#define FUEL_PICKUP   210       /* ticks of jetpack thrust a 'j' gives: 3 seconds */
#define WEAPON_KINDS  3         /* how many of the five weapons a game has */
#define RANDOM_WEAPONS 5        /* the five: shotgun to grenades (not the laser) */

void pickups_reset(void);       /* from the level's spawns, for the mission being played */
void pickups_update(void);
void pickups_draw(int camx, int camy, int frame);
int  pickup_carrying(void);     /* 1 while the item is on your back */

#endif
