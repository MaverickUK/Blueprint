/* sound.c: the sounds, which device plays them, and the Blaster's mixer. See sound.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "plat.h"
#include "game.h"
#include "sound.h"

const char *const sound_device_names[SOUND_DEVICES] = { "OFF", "PC SPEAKER", "SOUND BLASTER" };

/* The names in SOUNDS.DAT, in the order of the SND_ enum: a check the two agree. Sized by
 * its names, so one left out stops the build (below) rather than loading nothing. */
static const char *const names[] = {
    "pistol", "shotgun", "machine gun", "rockets", "flamer", "grenades",
    "hit steel", "hit stone", "hit wood", "glass", "hit body",
    "explosion", "gas", "canister",
    "creak", "collapse", "door",
    "jetpack", "hurt", "death", "pickup weapon", "pickup health", "pickup shield",
    "walker step", "walker mortar", "walker vent",
    "approved", "rejected", "laser", "tnt"
};
STATIC_CHECK(sound_names, sizeof names / sizeof names[0] == SND_COUNT);

typedef struct {
    int prio, gap, ticks;
    unsigned short *divisors;   /* the speaker's script: a timer divisor a tick, 0 silent */
    long len;
    const unsigned char *samples;   /* the Blaster's: unsigned 8-bit, 128 is silence */
} Sound;

/* A voice on the Blaster. active is written last when a voice starts, and the mixer (in
 * the card's interrupt) clears it when the sound ends, so the two never fight over one. */
typedef struct {
    volatile int active;
    const unsigned char *data;
    long len, pos;
    int shift;                  /* quieter by this many halvings: further away */
    int prio;
    long started;
} Voice;

static Sound sounds[SND_COUNT];
static unsigned char *blob;     /* SOUNDS.DAT, as read: the samples point into it */
static int loaded;
static int device = SOUND_OFF;
static long clock_;             /* game ticks, for the gaps */
static long last[SND_COUNT];    /* when each last started */
static long speaker_until;      /* the speaker's sound plays until this tick */
static int speaker_prio;
static Voice voices[SOUND_VOICES];

static unsigned rd16(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static unsigned long rd32(const unsigned char *p)
{
    return p[0] | (unsigned long)p[1] << 8 | (unsigned long)p[2] << 16 | (unsigned long)p[3] << 24;
}

int sound_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    long size, at;
    int i, k;
    Sound *s;

    if (f == 0)
        return 0;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    blob = (unsigned char *)malloc(size);
    if (blob == 0 || fread(blob, 1, size, f) != (size_t)size) {
        fclose(f);
        return 0;
    }
    fclose(f);
    if (size < 8 || memcmp(blob, "BPSND1", 6) != 0 || rd16(blob + 6) != SND_COUNT)
        return 0;
    at = 8;
    for (i = 0; i < SND_COUNT; i++) {
        s = &sounds[i];
        if (at + 20 > size || strncmp((const char *)blob + at, names[i], 16) != 0)
            return 0;                           /* not the sounds this game expects */
        s->prio = blob[at + 16];
        s->gap = blob[at + 17];
        s->ticks = rd16(blob + at + 18);
        at += 20;
        s->divisors = (unsigned short *)malloc((s->ticks + 1) * sizeof(unsigned short));
        if (s->divisors == 0 || at + s->ticks * 2 + 4 > size)
            return 0;
        for (k = 0; k < s->ticks; k++)          /* copied: the file's may be misaligned */
            s->divisors[k] = (unsigned short)rd16(blob + at + k * 2);
        at += s->ticks * 2;
        s->len = (long)rd32(blob + at);
        at += 4;
        if (at + s->len > size)
            return 0;
        s->samples = blob + at;
        at += s->len;
    }
    for (i = 0; i < SND_COUNT; i++)
        last[i] = -1000;
    loaded = 1;
    return 1;
}

void sound_silence(void)
{
    int i;

    for (i = 0; i < SOUND_VOICES; i++)
        voices[i].active = 0;
    if (device == SOUND_SPEAKER)
        plat_speaker(0, 0);
    speaker_until = 0;
}

void sound_set_device(int d)
{
    if (d == SOUND_BLASTER && !plat_blaster())
        d = SOUND_SPEAKER;
    if (!loaded)
        d = SOUND_OFF;
    sound_silence();
    device = d;
    plat_mixer = sound_mix;
    plat_sound_start(d);
}

int sound_device(void)
{
    return device;
}

void sound_tick(void)
{
    clock_++;
}

void sound_play(int id, int x, int y)
{
    const Sound *s;
    Voice *v;
    int shift = 0, d, i, best = -1;

    if (device == SOUND_OFF || id < 0 || id >= SND_COUNT)
        return;
    s = &sounds[id];
    if (clock_ - last[id] < s->gap)
        return;                                 /* it's still going: let it */
    if (x >= 0) {                               /* how far from the middle of the screen */
        d = ABS(x - (cam_x + SCREEN_W / 2)) + ABS(y - (cam_y + SCREEN_H / 2)) / 2;
        if (d > SCREEN_W * 3 / 2)
            return;
        shift = d < SCREEN_W * 2 / 3 ? 0 : d < SCREEN_W ? 1 : 2;
    }
    if (device == SOUND_SPEAKER) {
        /* One sound at a time, and only one on the screen: it cuts in if it matters at
         * least as much as the one playing. */
        if (shift > 1 || (clock_ < speaker_until && s->prio < speaker_prio))
            return;
        last[id] = clock_;
        speaker_until = clock_ + s->ticks;
        speaker_prio = s->prio;
        plat_speaker(s->divisors, s->ticks);
        return;
    }
    /* The Blaster: a free voice, or the least important one playing (the oldest, of
     * equals), if this matters at least as much. */
    for (i = 0; i < SOUND_VOICES; i++)
        if (!voices[i].active) {
            best = i;
            break;
        }
    if (best < 0) {
        for (i = 0; i < SOUND_VOICES; i++)
            if (best < 0 || voices[i].prio < voices[best].prio
                    || (voices[i].prio == voices[best].prio && voices[i].started < voices[best].started))
                best = i;
        if (voices[best].prio > s->prio)
            return;
    }
    last[id] = clock_;
    v = &voices[best];
    v->active = 0;                              /* the mixer leaves it alone while it changes */
    v->data = s->samples;
    v->len = s->len;
    v->pos = 0;
    v->shift = shift;
    v->prio = s->prio;
    v->started = clock_;
    v->active = 1;
}

void sound_mix(unsigned char *buf, int n)
{
    static int acc[1024];
    int i, k, m;
    Voice *v;
    const unsigned char *p;

    if (n > 1024)
        n = 1024;
    memset(acc, 0, n * sizeof acc[0]);
    for (k = 0; k < SOUND_VOICES; k++) {        /* each voice added in, a run at a time */
        v = &voices[k];
        if (!v->active)
            continue;
        m = (int)MIN((long)n, v->len - v->pos);
        p = v->data + v->pos;
        for (i = 0; i < m; i++)
            acc[i] += ((int)p[i] - 128) >> v->shift;
        v->pos += m;
        if (v->pos >= v->len)
            v->active = 0;
    }
    for (i = 0; i < n; i++)                     /* clipped back to 8 bits */
        buf[i] = (unsigned char)(CLAMP(acc[i], -128, 127) + 128);
}
