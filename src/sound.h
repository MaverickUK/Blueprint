/* sound.h: sound effects, on the PC speaker or a Sound Blaster.
 *
 * The game raises a sound where something happens (a shot, a hit, a tile breaking, the
 * sheet approved); sound never feeds back into the game, so the game plays the same with
 * it on or off. The sounds are made by tools/soundgen.py into SOUNDS.DAT: for each, a
 * speaker script (a timer divisor a tick) and 8-bit samples for the Blaster, at 11,025 a
 * second, with a priority and a gap.
 *
 *  - On the speaker, one sound plays at a time: a new one cuts in only if its priority is
 *    at least that of the one playing.
 *  - On the Blaster, up to SOUND_VOICES play at once, mixed here (sound_mix, called from
 *    the card's interrupt by plat_dos.c). When they're all busy, the least important makes
 *    way.
 *  - Further from the middle of the screen, a sound is quieter; well off it, it's not heard.
 *  - A sound's gap is the ticks before it can start again, so held weapons and the jetpack
 *    play on instead of restarting every tick, and a burst of hits isn't a wall of noise.
 */
#ifndef SOUND_H
#define SOUND_H

/* In the order tools/soundgen.py makes them. */
enum {
    SND_PISTOL, SND_SHOTGUN, SND_MACHINE_GUN, SND_ROCKETS, SND_FLAMER, SND_GRENADES,
    SND_HIT_STEEL, SND_HIT_STONE, SND_HIT_WOOD, SND_GLASS, SND_HIT_BODY,
    SND_EXPLOSION, SND_GAS, SND_CANISTER,
    SND_CREAK, SND_COLLAPSE, SND_DOOR,
    SND_JETPACK, SND_HURT, SND_DEATH, SND_PICKUP_WEAPON, SND_PICKUP_HEALTH, SND_PICKUP_SHIELD,
    SND_WALKER_STEP, SND_WALKER_MORTAR, SND_WALKER_VENT,
    SND_APPROVED, SND_REJECTED, SND_LASER, SND_TNT,
    SND_COUNT
};

enum { SOUND_OFF, SOUND_SPEAKER, SOUND_BLASTER, SOUND_DEVICES };
extern const char *const sound_device_names[SOUND_DEVICES];

#define SOUND_VOICES 6

int  sound_load(const char *path);      /* 0 if it can't: the game is silent */
void sound_set_device(int device);      /* SOUND_BLASTER only if plat_blaster() found one */
int  sound_device(void);
/* Sound id happened at world pixel (x, y); x < 0: everywhere (the sheet approved). */
void sound_play(int id, int x, int y);
void sound_tick(void);                  /* once a game tick: the gaps count down */
void sound_silence(void);               /* a level starts or ends: everything stops */
/* Mixes n samples into buf (unsigned 8-bit): what plays on the Blaster next. Called from
 * the card's interrupt, so it touches nothing but the voices. */
void sound_mix(unsigned char *buf, int n);

#endif
