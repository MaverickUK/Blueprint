/* machine.h: machinery that works on its own: presses, broken gas pipes, furnaces.
 *
 * They come from the level's @PRESS, @LEAK and @FURNACE lines (world.h), and run on the
 * game's ticks, so a level plays the same every time.
 *
 *  - A press's ram waits at the top, slams down (warning first: it flashes red), rests on
 *    the floor, and rises slowly, round and round. Whatever is under it as it comes down is
 *    crushed: you, a grunt, the walker's mortars. Resting, it's in the way: walk round it,
 *    or wait. Presses in a row start out of step, so there's a rhythm to running through.
 *  - A tap pours water into its tile, all the time; a drain takes away what reaches it.
 *  - A leak lets gas out into its tile, all the time: an open room thins it, a closed one
 *    fills, and chokes, and a spark sets it off.
 *  - A furnace's mouth is fire, all the time: it burns whoever goes in, and lights gas
 *    that drifts into it.
 * Their numbers are in machine.c's machine_spec.
 */
#ifndef MACHINE_H
#define MACHINE_H

void machines_reset(void);          /* from the level's machine lines */
void machines_update(void);
void machines_draw(int camx, int camy, int frame);

#endif
