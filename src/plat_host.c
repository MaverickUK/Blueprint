/* plat_host.c: the platform on a modern machine, with no screen or input: for running the
 * scripted scenes (/DEMO=n /DUMP=file) and timing them, built with the host's own C
 * compiler by tools/host.sh. The game code is the same as on DOS.
 *
 * Sound: with BP_WAV set to a file name, there's a Sound Blaster here, and what it would
 * play goes into that file as a WAV, 11,025 samples a second, a game tick's worth at a
 * time: tools/video.sh puts it under the tour videos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "common.h"
#include "plat.h"
#include "live.h"

int plat_vsync = 1;
int plat_full;
int plat_check_screen;          /* the host has no screen to read back */
long plat_screen_failures;
long plat_sent_whole;
long plat_pages_moved;
int plat_noscroll;
void (*plat_trace)(const char *step);

int plat_init(void)
{
    return 1;
}

static FILE *wav;
static long wav_samples, wav_frac;
void (*plat_mixer)(unsigned char *buf, int n);

static void put32(FILE *f, unsigned long v)
{
    fputc((int)(v & 255), f); fputc((int)(v >> 8 & 255), f);
    fputc((int)(v >> 16 & 255), f); fputc((int)(v >> 24 & 255), f);
}

static void wav_header(void)
{
    fwrite("RIFF", 1, 4, wav); put32(wav, 36 + wav_samples); fwrite("WAVEfmt ", 1, 8, wav);
    put32(wav, 16); put32(wav, 1 | 1UL << 16);              /* PCM, mono */
    put32(wav, 11025); put32(wav, 11025); put32(wav, 1 | 8UL << 16);    /* 1 byte, 8 bits */
    fwrite("data", 1, 4, wav); put32(wav, wav_samples);
}

int plat_cpu(void)
{
    return 4;                               /* anything that runs the host build is fast */
}

int plat_blaster(void)
{
    return getenv("BP_WAV") != 0;
}

void plat_sound_start(int device)
{
    const char *path = getenv("BP_WAV");

    if (device == 2 && path != 0 && wav == 0) {
        wav = fopen(path, "wb");
        if (wav != 0)
            wav_header();
    }
}

void plat_speaker(const unsigned short *divisors, int n)
{
    (void)divisors; (void)n;                    /* no speaker here */
}

void plat_sound_tick(void)
{
    unsigned char buf[200];
    int n;

    if (wav == 0 || plat_mixer == 0)
        return;
    wav_frac += 11025;                          /* 157.5 samples a tick */
    n = (int)(wav_frac / TICK_HZ);
    wav_frac -= (long)n * TICK_HZ;
    plat_mixer(buf, n);
    fwrite(buf, 1, n, wav);
    wav_samples += n;
}

void plat_shutdown(void)
{
    if (wav != 0) {
        fseek(wav, 0, SEEK_SET);
        wav_header();
        fclose(wav);
        wav = 0;
    }
}

unsigned long plat_ticks(void)
{
    return (unsigned long)((double)clock() * TICK_HZ / CLOCKS_PER_SEC);
}

int plat_wheel(void)
{
    return 0;
}

const char *plat_video(void)
{
    return "none (host)";
}

unsigned long plat_clock(void)
{
    return (unsigned long)((double)clock() * PLAT_CLOCK_HZ / CLOCKS_PER_SEC);
}

void plat_input(Input *in)
{
    memset(in, 0, sizeof *in);
    in->quit = 1;               /* nothing to play with here: /DEMO=n */
}

void plat_present(const unsigned char *fb)
{
    (void)fb;
    prof_mark(PROF_SEND);
}

int plat_dump(const char *path, const unsigned char *fb)
{
    FILE *f = fopen(path, "wb");

    if (f == 0) {
        printf("Can't write %s\n", path);
        return 0;
    }
    fwrite(fb, 1, SCREEN_W * SCREEN_H, f);
    fclose(f);
    return 1;
}

/* The headless host renders its screenshots into the chunky framebuffer. */
int live_available(void) { return 0; }
void live_invalidate_pages(void) {}
void live_damage_tile(int tx, int ty) { (void)tx; (void)ty; }
