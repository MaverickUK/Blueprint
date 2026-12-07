/* control.h: levers, buttons and pressure plates, and the gates, hatches and machines they
 * work, linked by channels.
 *
 * A channel is a letter, A to Z. A control sets one: a lever, shot, flips it (and can't be
 * flipped again for CONTROL_REARM ticks, so a shotgun's pellets or the laser's beam are one
 * flip); a button, shot, holds it on for its seconds; a pressure plate holds it on while
 * anything with weight is on it (a body, a gib, a charge of TNT). A channel is on while any
 * of its controls is. A device follows one: a gate (a powered door, standing) or a hatch
 * (lying flat) slides open a tile at a time while its channel is on, and shut while it's off,
 * waiting while anyone's in the way; a machine (machine.h) works only while its channel is on.
 * "!A" after a device's line works it the other way round. Levers and buttons are tiles that
 * nothing breaks; gates are tiles that bear no load, so opening one never moves the structure.
 *
 * From the level file:
 *   @LEVER  x y A        a lever on tile (x, y)
 *   @BUTTON x y s A      a button on tile (x, y): A on for s seconds
 *   @PLATE  x y n A      a pressure plate on the floor tiles x to x+n-1 of row y
 *   @GATE   x y n A      a gate, tile (x, y) and n-1 below it: open while A is on
 *   @HATCH  x y n A      a hatch, tile (x, y) and n-1 to its right: open while A is on
 *   @BELT   x y n A B    belt tiles (x, y) to x+n-1 (the map's < or >): running while A is
 *                        on, still while it's off; and, if B is given, the other way round
 *                        while B is on (a model railway's trains, worked from the signal box)
 * Any may end with a word or two after its channel, "@LEVER 72 31 F GAS": written under it
 * on the drawing, to say what each of several controls side by side is for.
 *
 * The wiring is drawn on the drawing, a dashed line from each control to each device on its
 * channel: up from the control to a height of the channel's own, so that wires from controls
 * side by side never run along one line, across, then down or up to the device. It's in the
 * sheet (sheet.h), so it costs nothing a frame; a plate, a gate's housing and a valve's
 * symbol are drawn over it each frame.
 */
#ifndef CONTROL_H
#define CONTROL_H

#define MAX_CONTROLS 32
#define CONTROL_REARM 30    /* ticks after a lever flips before it can flip again */
#define GATE_STEP     5     /* ticks a gate takes to move a tile */

void controls_forget(void);         /* a new level: no controls yet */
/* From world.c: a control or device, and the label written under it, if any ("GAS"). */
void control_add(int kind, int tx, int ty, int n, int channel, int invert, const char *label);
void control_reverse(int channel, int invert);  /* the belt just added: reversed by channel */
void controls_reset(void);          /* the level starting: levers off, gates where they belong */
void controls_update(void);         /* once a tick */
void control_hit(int tx, int ty);   /* a shot, a blast or a beam on a lever or a button */
/* Is a device on channel (1 to 26; 0: none) to work, the other way round if invert? One
 * with no channel always works. */
int  control_on(int channel, int invert);
void controls_draw_static(int camx, int camy);      /* the wiring: into the sheet */
void controls_draw(int camx, int camy, int frame);  /* plates and gates' housings: each frame */

#endif
