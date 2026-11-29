/* plat_dos.c: the platform on DOS: EGA, the keyboard, the timer and the mouse.
 *
 * Blueprint is a 32-bit protected-mode program (Open Watcom's flat model, run by the DOS/32A
 * extender): memory is one flat space, and the first megabyte, video memory included, is
 * at its real address, so the EGA's memory is simply a pointer to 0xA0000.
 *
 * Video: EGA mode 0Dh, 320x200 in 16 colours. Its memory is in four "planes", one bit of
 * each pixel's colour in each, 8 pixels to a byte; a frame is 8000 bytes a plane. There is
 * room for several frames, so we draw into one while the other is shown, then flip (move
 * the CRT controller's start address) during the vertical retrace, so nothing tears.
 * The game draws one byte a pixel (gfx_fb); plat_present turns that into planes.
 *
 * Keyboard: our own INT 9 handler keeps which keys are down, so you can hold several at
 * once (the BIOS only gives you one key at a time, with a repeat delay).
 * Timer: the PIT is sped up from 18.2 to 70 ticks a second, and our INT 8 handler counts
 * them; it passes on every 18.2th of a second to the BIOS, so DOS's clock still keeps time.
 * Mouse: the INT 33h driver, read once a tick; we draw our own crosshair.
 *
 * Sound: the PC speaker is the timer chip's channel 2 gated to the speaker; our timer
 * handler writes it a new divisor (a new pitch) each tick from the script sound.c gave it.
 * A Sound Blaster (found from the BLASTER setting DOS keeps, "A220 I5 D1") plays 8-bit
 * samples at 11 kHz from a buffer in the first megabyte, fetched by the DMA controller
 * without the CPU: "auto-init", round and round, interrupting at each half so we can mix
 * the next while the other plays. It needs a DSP of version 2 or later (a Sound Blaster
 * 2.0, Pro or 16, or anything compatible).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>
#include <dos.h>
#include <i86.h>
#include "common.h"
#include "plat.h"
#include "gfx.h"

#define VRAM        ((unsigned char *)0xA0000)
#define PLANE_BYTES (SCREEN_W / 8 * SCREEN_H)       /* 8000 */
#define PAGE_STEP   0x2000                           /* frames are 8 KB apart in each plane */

#define SC_INDEX    0x3C4       /* sequencer: register 2 is the map mask (planes written) */
#define GC_INDEX    0x3CE       /* graphics controller: register 4 picks the plane read */
#define CRTC_INDEX  0x3D4       /* registers 0Ch, 0Dh: where the shown frame starts */
#define STATUS      0x3DA       /* bit 3: in the vertical retrace */

#define PIT_HZ      1193182L
#define PIT_DIVISOR (PIT_HZ / TICK_HZ)                 /* 17045 */

static unsigned char planes[4][PLANE_BYTES];
static unsigned long pairs[0x1000]; /* see make_pairs */

/* planes.asm: fb to the four planes, using pairs. Its registers, spelled out: */
void to_planes(const unsigned char *fb, unsigned char *planes, const unsigned long *pairs, int n);
#pragma aux to_planes "*" parm [esi] [edi] [ebx] [ecx] modify [eax ecx edx esi edi]
/* And the first of n longs at a and b that differ, or n. */
int first_diff(const unsigned long *a, const unsigned long *b, int n);
#pragma aux first_diff "*" parm [esi] [edi] [ecx] value [eax] modify [ecx esi edi]

/* Pages: three if the EGA has the memory (128 KB or more), else two. We draw into
 * back_page; the others are on the screen, or waiting to be. */
static int pages = 2;
static int back_page = 1;
static unsigned long flip_clock[2]; /* plat_clock() at the last flip [0], and the one before [1] */

/* EGA mode 0Dh is drawn 60 times a second (59.92 on a real EGA; 70 on a VGA): if this long
 * has passed since the last flip, a vertical retrace has certainly come and gone. A quarter
 * of a millisecond spare: with a whole millisecond, frames taking 16.7-17.7 ms waited for
 * a retrace they'd already had, and ran at half the rate. */
#define FRAME_CLOCKS (PIT_HZ / 60 + PIT_HZ / 4000)

static void (__interrupt __far *old_timer)(void);
static void (__interrupt __far *old_keyboard)(void);
static volatile unsigned long ticks;
static unsigned long chain_count;
static volatile unsigned char key_down[128];    /* held now */
static volatile unsigned char key_hit[128];     /* pressed since plat_input last looked */
static unsigned char hit[128];                  /* key_hit, as plat_input took it */
static int have_mouse;
static int started;
static void speaker_step(void);
int plat_vsync = 1;
int plat_full;
void (*plat_trace)(const char *step);
#define STEP(s) do { if (plat_trace) plat_trace(s); } while (0)

/* ---- Interrupt handlers ---- */

static void __interrupt __far timer_handler(void)
{
    ticks++;
    speaker_step();
    chain_count += PIT_DIVISOR;
    if (chain_count >= 0x10000L) {          /* the BIOS's own 18.2 Hz tick is due */
        chain_count -= 0x10000L;
        _chain_intr(old_timer);             /* it acknowledges the interrupt itself */
    }
    outp(0x20, 0x20);                       /* tell the interrupt controller we're done */
}

static void __interrupt __far keyboard_handler(void)
{
    unsigned char code = (unsigned char)inp(0x60);

    /* 0xE0 comes before the grey arrow keys; they then send the same codes as the keypad
     * arrows, which suits us. Bit 7 set means the key went up. A press is also latched in
     * key_hit, until plat_input takes it: a quick tap can come and go between two looks
     * at key_down, and would otherwise be missed. A key held down repeats its press (the
     * keyboard's "typematic" repeat, about ten a second); only the first one counts. */
    if (code != 0xE0) {
        if (!(code & 0x80) && !key_down[code])
            key_hit[code] = 1;
        key_down[code & 0x7F] = (unsigned char)((code & 0x80) == 0);
    }
    outp(0x20, 0x20);
}

/* mode: 0x34 a rate generator (counts down once a tick, so it can be read as a clock),
 * 0x36 a square wave (what the BIOS uses). Both are channel 0, low byte then high. */
static void set_pit(int mode, unsigned divisor)
{
    _disable();
    outp(0x43, mode);
    outp(0x40, divisor & 0xFF);
    outp(0x40, (divisor >> 8) & 0xFF);
    _enable();
}

/* A finer clock than ticks: PIT input clocks (1,193,182 a second) since we started,
 * from the ticks so far and how far the PIT has counted down towards the next one. */
unsigned long plat_clock(void)
{
    unsigned long t;
    unsigned count;

    _disable();
    outp(0x43, 0x00);                       /* latch channel 0's count, then read it */
    count = inp(0x40);
    count |= (unsigned)inp(0x40) << 8;
    t = ticks;
    outp(0x20, 0x0A);                       /* the PIC's request register: */
    if ((inp(0x20) & 1) && count > PIT_DIVISOR / 2)
        t++;                                /* it wrapped, and our handler hasn't run yet */
    _enable();
    return t * PIT_DIVISOR + (PIT_DIVISOR - count);
}

/* ---- Video ---- */

/* pairs[]: two neighbouring pixels at once. Read as a 16-bit word, the frame buffer's two
 * bytes p0, p1 (each 0..15) make the number p0 + p1 * 256, at most 0x0F0F, so that's the
 * index. An entry holds the two pixels' colour bits as the first two pixels (bits 7 and 6)
 * of a byte in each plane, the four plane bytes packed into one long, plane 0 in the low
 * byte. The next pair along is the same entry shifted right by 2 (bits 5 and 4), and so
 * on: the shift never crosses from one plane's byte into the next. */
static void make_pairs(void)
{
    int p0, p1, plane;
    unsigned long v;

    for (p0 = 0; p0 < 16; p0++)
        for (p1 = 0; p1 < 16; p1++) {
            v = 0;
            for (plane = 0; plane < 4; plane++) {
                if (p0 & (1 << plane))
                    v |= 0x80UL << (plane * 8);
                if (p1 & (1 << plane))
                    v |= 0x40UL << (plane * 8);
            }
            pairs[p0 | p1 << 8] = v;
        }
}

static void set_mode(int mode)
{
    union REGS r;

    r.w.ax = (unsigned short)mode;
    int386(0x10, &r, &r);
}

static void set_start(unsigned offset)
{
    outp(CRTC_INDEX, 0x0C);
    outp(CRTC_INDEX + 1, (offset >> 8) & 0xFF);
    outp(CRTC_INDEX, 0x0D);
    outp(CRTC_INDEX + 1, offset & 0xFF);
}

/* Only what changed goes to the EGA. Each page remembers the frame last written to it (a
 * page is written every second or third frame, as they take turns); the new frame is
 * compared with that in strips of 80 pixels, and only the strips that differ are turned
 * into planes and copied. With the camera still, most of a frame is the same as the one
 * this page last showed, so most of the work, and most of the slow writes to video memory,
 * are skipped. When everything changes (the camera moves), it costs only the comparing.
 *
 * The frames remembered aren't copies: the game draws each frame into one of four buffers
 * here (gfx_fb points at it), and after it's shown, the next frame is drawn into a buffer
 * no page needs. So remembering a frame costs nothing. And when the camera has moved since
 * a page was drawn, the part showing the level isn't compared: it's sent whole. */
#define STRIP  80
#define STRIPS (SCREEN_W * SCREEN_H / STRIP)
#define FRAMES 4                            /* one for each of three pages, one being drawn */
static unsigned char frames[FRAMES][SCREEN_W * SCREEN_H];
static int kept[3] = {-1, -1, -1};          /* which of frames each page shows, or -1 */
static int kept_cam[3][2];                  /* and the camera it was drawn from */
static struct { int start, count; } runs[STRIPS / 2 + 1];  /* changed strips, in a row */
static int run_count;

/* Which of frames is fb, or -1 if it's none of them (anything drawn before plat_init). */
static int frame_of(const unsigned char *fb)
{
    int i;

    for (i = 0; i < FRAMES; i++)
        if (fb == frames[i])
            return i;
    return -1;
}

/* Adds strips s0 to s1 - 1 to the runs, joining a run that ends at s0. */
static void add_strips(int s0, int s1)
{
    if (s1 <= s0)
        return;
    if (run_count > 0 && runs[run_count - 1].start + runs[run_count - 1].count == s0) {
        runs[run_count - 1].count += s1 - s0;
        return;
    }
    runs[run_count].start = s0;
    runs[run_count].count = s1 - s0;
    run_count++;
}

/* Adds the strips from s0 to s1 - 1 that differ between fb and old: from each difference
 * to the next, skipping the rest of each strip that's changed. */
static void compare_strips(const unsigned long *src, const unsigned long *old, int s0, int s1)
{
    int s, at, end = s1 * (STRIP / 4);

    for (s = s0; s < s1; s++) {
        at = s * (STRIP / 4);
        s = (at + first_diff(src + at, old + at, end - at)) / (STRIP / 4);
        if (s < s1)
            add_strips(s, s + 1);
    }
}

/* Finds the runs of strips in fb that differ from what the back page shows. With nothing to
 * compare with, that's all of them. When the camera has moved since, the rows that show the
 * level have all but certainly changed, so comparing them would only cost time: they're
 * sent whole, and only the HUD and the letterbox's bands are compared. */
static void find_runs(const unsigned char *fb)
{
    const unsigned long *src = (const unsigned long *)fb, *old;
    int top = gfx_view_top * (SCREEN_W / STRIP), bottom = gfx_view_bottom * (SCREEN_W / STRIP);

    run_count = 0;
    if (kept[back_page] < 0 || plat_full) {
        add_strips(0, STRIPS);
        return;
    }
    old = (const unsigned long *)frames[kept[back_page]];
    if (gfx_camx != kept_cam[back_page][0] || gfx_camy != kept_cam[back_page][1]) {
        compare_strips(src, old, 0, top);
        add_strips(top, bottom);
        compare_strips(src, old, bottom, STRIPS);
        return;
    }
    compare_strips(src, old, 0, STRIPS);
}

void plat_present(const unsigned char *fb)
{
    int plane, i, mine;
    unsigned char *page = VRAM + back_page * PAGE_STEP;

    /* gfx only ever writes colours 0..15, so the pairs can't run off the table */
    STEP("planes");
    find_runs(fb);
    prof_mark(PROF_COMPARE);
    for (i = 0; i < run_count; i++)
        to_planes(fb + runs[i].start * STRIP, &planes[0][runs[i].start * (STRIP / 8)], pairs,
                  runs[i].count * STRIP);
    prof_mark(PROF_CONVERT);
    STEP("clock");

    /* The page we're about to write may still be on the screen: a flip takes effect only
     * at a vertical retrace. If it might be, wait for one, or you'd see the frame being
     * drawn.
     *
     * With two pages, this page was shown until the last flip took effect. With three, it
     * was shown until the flip before that did, a whole frame earlier: so a frame that
     * takes a little longer than a retrace never waits. (With two, the check comes before
     * the copy to video memory, so a frame just over a retrace looked shorter than one,
     * waited for a retrace it had already had, and ran at half the rate.) */
    if (plat_vsync && plat_clock() - flip_clock[pages - 2] < FRAME_CLOCKS) {
        STEP("retrace end");
        while (inp(STATUS) & 8)
            ;
        STEP("retrace start");
        while (!(inp(STATUS) & 8))
            ;
    }
    prof_mark(PROF_WAIT);
    STEP("copy");
    for (plane = 0; plane < 4; plane++) {
        outp(SC_INDEX, 2);
        outp(SC_INDEX + 1, 1 << plane);
        for (i = 0; i < run_count; i++)
            memcpy(page + runs[i].start * (STRIP / 8), &planes[plane][runs[i].start * (STRIP / 8)],
                   runs[i].count * (STRIP / 8));
    }
    outp(SC_INDEX + 1, 0x0F);               /* back to writing all planes, the default */

    STEP("flip");
    set_start(back_page * PAGE_STEP);       /* shown from the next retrace */
    flip_clock[1] = flip_clock[0];
    flip_clock[0] = plat_clock();
    prof_mark(PROF_SEND);
    STEP("done");

    /* This page now shows fb. The next frame is drawn into a buffer no page shows. */
    mine = frame_of(fb);
    kept[back_page] = mine;
    kept_cam[back_page][0] = gfx_camx;
    kept_cam[back_page][1] = gfx_camy;
    for (i = 0; i < FRAMES; i++)
        if (i != kept[0] && i != kept[1] && i != kept[2])
            break;
    gfx_fb = frames[i];
    back_page = (back_page + 1) % pages;
}

/* Reads back the page on the screen, plane by plane, so a dump shows what the EGA shows. */
int plat_dump(const char *path, const unsigned char *fb)
{
    static unsigned char out[SCREEN_W * SCREEN_H];
    const unsigned char *page = VRAM + (back_page + pages - 1) % pages * PAGE_STEP;
    int plane, i, bit;
    FILE *f;

    (void)fb;
    memset(out, 0, sizeof out);
    for (plane = 0; plane < 4; plane++) {
        outp(GC_INDEX, 4);
        outp(GC_INDEX + 1, plane);
        for (i = 0; i < PLANE_BYTES; i++)
            for (bit = 0; bit < 8; bit++)
                if (page[i] & (0x80 >> bit))
                    out[i * 8 + bit] |= (unsigned char)(1 << plane);
    }
    outp(GC_INDEX, 4);
    outp(GC_INDEX + 1, 0);
    f = fopen(path, "wb");
    if (f == 0)
        return 0;
    fwrite(out, 1, sizeof out, f);
    fclose(f);
    return 1;
}

/* ---- Input ---- */

static int mouse_call(int ax, int cx, int dx, int *bx_out, int *cx_out, int *dx_out)
{
    union REGS r;

    memset(&r, 0, sizeof r);
    r.w.ax = (unsigned short)ax;
    r.w.cx = (unsigned short)cx;
    r.w.dx = (unsigned short)dx;
    int386(0x33, &r, &r);
    if (bx_out) *bx_out = r.w.bx;
    if (cx_out) *cx_out = r.w.cx;
    if (dx_out) *dx_out = r.w.dx;
    return r.w.ax;
}

/* Pressed since plat_input last looked, however briefly. */
#define pressed(code) (hit[code] != 0)

/* Held, or tapped too briefly to be seen held: either way it counts for this tick. */
#define held(code) (key_down[code] || hit[code])

#define K_ESC    0x01
#define K_1      0x02
#define K_W      0x11
#define K_R      0x13
#define K_LCTRL  0x1D
#define K_A      0x1E
#define K_S      0x1F
#define K_ENTER  0x1C
#define K_DOWN   0x50
#define K_LSHIFT 0x2A
#define K_D      0x20
#define K_SPACE  0x39
#define K_F1     0x3B
#define K_UP     0x48
#define K_LEFT   0x4B
#define K_RIGHT  0x4D

void plat_input(Input *in)
{
    int i, buttons = 0, x = 0, y = 0;

    /* Take the latched presses and clear them, with interrupts off, so that none arriving
     * in between is lost. */
    _disable();
    for (i = 0; i < 128; i++) {
        hit[i] = key_hit[i];
        key_hit[i] = 0;
    }
    _enable();
    if (plat_trace) {
        char buf[24];
        for (i = 0; i < 128; i++)
            if (hit[i]) {
                sprintf(buf, "key %d at %lu", i, ticks);
                plat_trace(buf);
            }
    }

    memset(in, 0, sizeof *in);
    in->left = held(K_A) || held(K_LEFT);
    in->right = held(K_D) || held(K_RIGHT);
    in->jump = held(K_W) || held(K_UP) || held(K_SPACE);
    in->jump_hit = pressed(K_W) || pressed(K_UP) || pressed(K_SPACE);
    in->fire = held(K_LCTRL);
    in->shield = held(K_LSHIFT);
    for (i = 0; i < 9; i++)
        if (pressed(K_1 + i))
            in->weapon = i + 1;
    in->restart = pressed(K_R);
    in->debug = pressed(K_F1);
    in->quit = pressed(K_ESC);
    in->up = pressed(K_W) || pressed(K_UP);
    in->down = pressed(K_S) || pressed(K_DOWN);
    in->crouch = held(K_S) || held(K_DOWN);
    in->enter = pressed(K_ENTER) || pressed(K_SPACE);
    if (have_mouse) {
        mouse_call(3, 0, 0, &buttons, &x, &y);
        in->have_mouse = 1;
        in->mouse_x = CLAMP(x / 2, 0, SCREEN_W - 1);    /* the driver counts 640 across */
        in->mouse_y = CLAMP(y, 0, SCREEN_H - 1);
        if (buttons & 1)
            in->fire = 1;
        if (buttons & 2)                        /* the right button: the shield */
            in->shield = 1;
    }
}

unsigned long plat_ticks(void)
{
    return ticks;
}

/* ---- Starting and stopping ---- */

int plat_init(void)
{
    union REGS r;

    /* Is there an EGA (or better)? INT 10h AH=12h BL=10h: BL comes back 0..3 (its memory)
     * on an EGA or VGA, and unchanged on anything older. */
    memset(&r, 0, sizeof r);
    r.h.ah = 0x12;
    r.h.bl = 0x10;
    int386(0x10, &r, &r);
    if (r.h.bl > 3) {
        printf("Blueprint needs an EGA or VGA.\n");
        return 0;
    }
    /* 0 is 64 KB (16 KB a plane: two pages of 8 KB); 1 or more is 128 KB or more: three. */
    pages = r.h.bl >= 1 ? 3 : 2;
    make_pairs();
    gfx_fb = frames[0];                     /* drawn into here from now on: see plat_present */
    have_mouse = mouse_call(0, 0, 0, 0, 0, 0) == 0xFFFF;
    set_mode(0x0D);
    if (have_mouse) {
        mouse_call(7, 0, 639, 0, 0, 0);     /* the range it reports in */
        mouse_call(8, 0, 199, 0, 0, 0);
        mouse_call(4, 320, 100, 0, 0, 0);   /* start in the middle; never shown */
    }
    old_keyboard = _dos_getvect(0x09);
    _dos_setvect(0x09, keyboard_handler);
    old_timer = _dos_getvect(0x08);
    _dos_setvect(0x08, timer_handler);
    set_pit(0x34, (unsigned)PIT_DIVISOR);
    started = 1;
    return 1;
}

void plat_shutdown(void)
{
    if (!started)
        return;
    plat_sound_start(0);
    set_pit(0x36, 0);                       /* 0 means 65536: the BIOS's 18.2 Hz */
    _dos_setvect(0x08, old_timer);
    _dos_setvect(0x09, old_keyboard);
    set_mode(0x03);
    started = 0;
}

/* ---- Sound ---- */

void (*plat_mixer)(unsigned char *buf, int n);
static int sound_device;                /* sound.h's SOUND_OFF, _SPEAKER, _BLASTER */

/* The speaker: a script of divisors, a tick each, stepped by the timer interrupt. */
static const unsigned short *volatile spk_script;
static volatile int spk_left;
static int spk_on;

static void speaker_step(void)          /* in the timer interrupt */
{
    unsigned d;

    if (spk_left > 0) {
        d = *spk_script++;
        spk_left--;
        if (d != 0) {
            outp(0x43, 0xB6);           /* channel 2, low byte then high, square wave */
            outp(0x42, d & 0xFF);
            outp(0x42, (d >> 8) & 0xFF);
            if (!spk_on) {
                outp(0x61, inp(0x61) | 3);      /* gate the timer to the speaker, and on */
                spk_on = 1;
            }
            return;
        }
    }
    if (spk_on) {
        outp(0x61, inp(0x61) & 0xFC);
        spk_on = 0;
    }
}

void plat_speaker(const unsigned short *divisors, int n)
{
    _disable();
    spk_script = divisors;
    spk_left = sound_device == 1 ? n : 0;
    _enable();
}

/* The Sound Blaster. */
#define SB_HALF 256                     /* samples in half the buffer: 23 ms */
static int sb_port, sb_irq = -1, sb_dma = -1, sb_checked, sb_found, sb_running;
static unsigned char *dma_buf;
static unsigned long dma_lin;
static unsigned short dma_selector;
static volatile int fill_half;
static unsigned char old_pic_mask[2];
static void (__interrupt __far *old_sb)(void);

static int dsp_reset(int port)
{
    int i;

    outp(port + 6, 1);
    for (i = 0; i < 100; i++)           /* at least 3 microseconds */
        inp(port + 6);
    outp(port + 6, 0);
    for (i = 0; i < 20000; i++)
        if ((inp(port + 0xE) & 0x80) && inp(port + 0xA) == 0xAA)
            return 1;
    return 0;
}

static void dsp_write(int v)
{
    int i;

    for (i = 0; i < 20000 && (inp(sb_port + 0xC) & 0x80); i++)
        ;
    outp(sb_port + 0xC, v);
}

static int sb_vector(void)
{
    return sb_irq < 8 ? 8 + sb_irq : 0x70 + sb_irq - 8;
}

/* A 486 has an alignment check flag, bit 18 of EFLAGS; a 386 can't set it. So flip it, and
 * see if it stays flipped (then put it back). This is the way Intel gave for telling them
 * apart, before the CPUID instruction (which only some 486s have). */
static int ac_flag_sticks(void);
#pragma aux ac_flag_sticks = \
    "pushfd"                    \
    "pop eax"                   \
    "mov ecx, eax"              \
    "xor eax, 40000h"           \
    "push eax"                  \
    "popfd"                     \
    "pushfd"                    \
    "pop eax"                   \
    "push ecx"                  \
    "popfd"                     \
    "xor eax, ecx"              \
    "shr eax, 18"               \
    "and eax, 1"                \
    value [eax] modify [ecx];

int plat_cpu(void)
{
    return ac_flag_sticks() ? 4 : 3;
}

int plat_blaster(void)
{
    const char *e;

    if (sb_checked)
        return sb_found;
    sb_checked = 1;
    e = getenv("BLASTER");              /* "A220 I5 D1 ...": port, IRQ, 8-bit DMA */
    if (e == 0)
        return 0;
    for (; *e != 0; e++) {
        if (*e == 'A' || *e == 'a')
            sb_port = (int)strtol(e + 1, 0, 16);
        else if (*e == 'I' || *e == 'i')
            sb_irq = (int)strtol(e + 1, 0, 10);
        else if (*e == 'D' || *e == 'd')
            sb_dma = (int)strtol(e + 1, 0, 10);
    }
    if (sb_port == 0 || sb_irq < 2 || sb_irq > 15 || sb_dma < 0 || sb_dma > 3 || sb_dma == 2)
        return 0;
    sb_found = dsp_reset(sb_port);
    return sb_found;
}

static void __interrupt __far sb_handler(void)
{
    inp(sb_port + 0xE);                 /* the DSP's interrupt, acknowledged */
    if (plat_mixer != 0)                /* the half that just finished: the next to play */
        plat_mixer(dma_buf + fill_half * SB_HALF, SB_HALF);
    fill_half ^= 1;
    if (sb_irq >= 8)
        outp(0xA0, 0x20);
    outp(0x20, 0x20);
}

/* A buffer for the DMA controller: in the first megabyte (DOS memory, from DPMI), and not
 * across a 64 KB boundary, which an 8-bit channel can't cross: so twice the size, and
 * whichever half doesn't. In DOS/32A's flat model a linear address is a pointer. */
static int sb_buffer(void)
{
    union REGS r;

    if (dma_buf != 0)
        return 1;
    memset(&r, 0, sizeof r);
    r.w.ax = 0x0100;
    r.w.bx = (SB_HALF * 4 + 15) / 16;   /* paragraphs */
    int386(0x31, &r, &r);
    if (r.x.cflag)
        return 0;
    dma_selector = r.w.dx;
    dma_lin = (unsigned long)r.w.ax << 4;
    if ((dma_lin & 0xFFFF) + SB_HALF * 2 > 0x10000)
        dma_lin += SB_HALF * 2;
    dma_buf = (unsigned char *)dma_lin;
    return 1;
}

static void sb_start(void)
{
    static const int page_port[4] = { 0x87, 0x83, 0x81, 0x82 };
    unsigned count = SB_HALF * 2 - 1;

    if (!plat_blaster() || !sb_buffer() || !dsp_reset(sb_port))
        return;
    memset(dma_buf, 128, SB_HALF * 2);
    fill_half = 0;
    old_sb = _dos_getvect(sb_vector());
    _dos_setvect(sb_vector(), sb_handler);
    old_pic_mask[0] = (unsigned char)inp(0x21);
    old_pic_mask[1] = (unsigned char)inp(0xA1);
    if (sb_irq < 8) {
        outp(0x21, old_pic_mask[0] & ~(1 << sb_irq));
    } else {
        outp(0xA1, old_pic_mask[1] & ~(1 << (sb_irq - 8)));
        outp(0x21, old_pic_mask[0] & ~4);       /* the second controller's cascade */
    }
    outp(0x0A, 4 | sb_dma);             /* the DMA channel: masked while it's set up */
    outp(0x0C, 0);                      /* clear the byte flip-flop */
    outp(0x0B, 0x58 | sb_dma);          /* single, auto-init, memory to the card */
    outp(sb_dma * 2, (int)(dma_lin & 0xFF));
    outp(sb_dma * 2, (int)((dma_lin >> 8) & 0xFF));
    outp(page_port[sb_dma], (int)((dma_lin >> 16) & 0xFF));
    outp(sb_dma * 2 + 1, count & 0xFF);
    outp(sb_dma * 2 + 1, (count >> 8) & 0xFF);
    outp(0x0A, sb_dma);                 /* unmasked */
    dsp_write(0xD1);                    /* the speaker output on */
    dsp_write(0x40);                    /* the rate: 256 - 1,000,000 / 11,025 */
    dsp_write(165);
    dsp_write(0x48);                    /* the block: half the buffer */
    dsp_write((SB_HALF - 1) & 0xFF);
    dsp_write(((SB_HALF - 1) >> 8) & 0xFF);
    dsp_write(0x1C);                    /* 8-bit output, auto-init: go */
    sb_running = 1;
}

static void sb_stop(void)
{
    if (!sb_running)
        return;
    dsp_write(0xDA);                    /* out of auto-init */
    dsp_write(0xD3);                    /* the speaker output off */
    dsp_reset(sb_port);
    outp(0x0A, 4 | sb_dma);
    outp(0x21, old_pic_mask[0]);
    outp(0xA1, old_pic_mask[1]);
    _dos_setvect(sb_vector(), old_sb);
    sb_running = 0;
}

void plat_sound_start(int device)
{
    plat_speaker(0, 0);
    sb_stop();
    _disable();
    spk_left = 0;
    outp(0x61, inp(0x61) & 0xFC);       /* the speaker off now: left on, it would whine on */
    spk_on = 0;
    _enable();
    sound_device = device;
    if (device == 2)
        sb_start();
}

void plat_sound_tick(void)
{
}
