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
#include <dirent.h>
#include <sys/stat.h>
#include "common.h"
#include "plat.h"

int plat_vsync = 1;
int plat_full;
int plat_check_screen;          /* the host has no screen to read back */
long plat_screen_failures;
long plat_sent_whole;
long plat_pages_moved;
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

/* The frame last presented, as the screen would show it. */
static const Planes *shown;
static int shown_pan;

void plat_present(const Planes *frame, int pan)
{
    shown = frame;
    shown_pan = pan;
    prof_mark(PROF_SEND);
}

int plat_dump(const char *path)
{
    static unsigned char out[SCREEN_W * SCREEN_H];
    FILE *f = fopen(path, "wb");

    if (f == 0) {
        printf("Can't write %s\n", path);
        return 0;
    }
    if (shown != 0)
        gfx_unpack(shown, shown_pan, out);
    fwrite(out, 1, sizeof out, f);
    fclose(f);
    return 1;
}

int plat_profile_start(void)
{
    printf("/PROFILE samples the DOS build: on the host, use a profiler of its own\n");
    return 0;
}

int plat_profile_write(const char *path)
{
    (void)path;
    return 0;
}

int plat_folders(const char *path, char names[][13], int max)
{
    DIR *d = opendir(path);
    struct dirent *e;
    struct stat st;
    char full[512];
    int n = 0;

    if (d == 0)
        return 0;
    while ((e = readdir(d)) != 0 && n < max) {
        snprintf(full, sizeof full, "%s/%s", path, e->d_name);
        if (e->d_name[0] != '.' && strlen(e->d_name) <= 12 && stat(full, &st) == 0
                && S_ISDIR(st.st_mode))
            strcpy(names[n++], e->d_name);
    }
    closedir(d);
    return n;
}
