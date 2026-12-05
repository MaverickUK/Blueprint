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
 * The game draws in the same format (gfx.h), so plat_present only has to find the bytes
 * that changed, and write them.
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
#include "screen.h"

#define VRAM        ((unsigned char *)0xA0000)
#define WIDE        42          /* a line of video memory, in bytes: 41 show, panned */

#define SC_INDEX    0x3C4       /* sequencer: register 2 is the map mask (planes written) */
#define GC_INDEX    0x3CE       /* graphics controller: register 4 picks the plane read */
#define CRTC_INDEX  0x3D4       /* 0Ch, 0Dh: where the shown frame starts; 13h: a line's length */
#define STATUS      0x3DA       /* bit 3: in the vertical retrace */
#define AC_INDEX    0x3C0       /* attribute controller: register 13h is the pel panning */

#define PIT_HZ      1193182L
#define PIT_DIVISOR (PIT_HZ / TICK_HZ)                 /* 17045 */

/* Pages: three, in 256 KB of video memory (64 KB a plane). We draw into back_page; the
 * others are on the screen, or waiting to be.
 *
 * Hardware scrolling: each page is a third of each plane, and lines are WIDE bytes long
 * (the CRT controller's Offset register). The screen shows 41 of them from the page's
 * origin, shifted left 0-7 pixels by the pel panning: the camera's x is the origin's byte
 * times 8, plus the panning; its y moves the origin a line at a time. When the camera
 * moves, the origin moves with it, and what's already in video memory stays where it is in
 * the world: only what's new is sent (see find_writes). As the origin wanders, it nears the
 * end of its third; then what the page shows is moved back to the middle within video
 * memory (relocate), and it goes on from there. */
#define PAGES 3
static int back_page = 1;
static int shown_pan;           /* the pel panning the screen has now */
typedef struct {
    unsigned base, size;        /* its part of each plane */
    unsigned origin;            /* where the screen starts, when it's shown */
    int camx, camy, pan;        /* the camera of the frame it shows, and its panning */
    int frame;                  /* which of screen_frames that is, or -1 */
} Page;
static Page page_info[PAGES];
static void read_page(const Page *pg, unsigned char *out);   /* /CHECKSCREEN and /DUMP */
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
/* The mouse wheel. The mouse interface (INT 33h) has none; the CuteMouse driver added one,
 * the "Wheel API", which other drivers (DOSBox Staging's, for one) copy: INT 33h AX=11h
 * answers 574Dh ("WM") if the driver has it, and from then on function 3 gives, in BH, the
 * notches the wheel has turned since it was last asked, towards you positive. MS-DOS's own
 * MOUSE.COM is older than wheels: with it, there's none, and nothing changes. */
static int have_wheel;
static int started;
static void speaker_step(void);
int plat_vsync = 1;
int plat_full;
int plat_check_screen;
long plat_screen_failures;
long plat_sent_whole;
long plat_pages_moved;
void (*plat_trace)(const char *step);
#define STEP(s) do { if (plat_trace) plat_trace(s); } while (0)

/* ---- Interrupt handlers ---- */

/* /PROFILE: where the time goes. Each timer interrupt (1,000 a second while profiling)
 * counts the instruction it interrupted, in buckets of 16 bytes round plat_init: the
 * address of a function, which tools/profile.py finds in the link map, so that the
 * buckets can be turned into functions. Watcom hands an interrupt function the registers
 * it interrupted, in an INTPACK, eip among them. */
#define PROFILE_SHIFT   4
#define PROFILE_RANGE   0x80000UL       /* 512 KB of code, half each side of plat_init */
#define PROFILE_DIVISOR 1193            /* the PIT at 1,000 a second */
static unsigned long *profile_counts;
static unsigned long profile_misses;
static unsigned pit_divisor = (unsigned)PIT_DIVISOR;

static void __interrupt __far timer_handler(union INTPACK r)
{
    unsigned long at;

    if (profile_counts != 0) {
        at = r.x.eip - (unsigned long)plat_init + PROFILE_RANGE / 2;
        if (at < PROFILE_RANGE)
            profile_counts[at >> PROFILE_SHIFT]++;
        else
            profile_misses++;                   /* in DOS, the BIOS or the extender */
    }
    ticks++;
    speaker_step();
    chain_count += pit_divisor;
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

int plat_profile_start(void)
{
    profile_counts = (unsigned long *)calloc(PROFILE_RANGE >> PROFILE_SHIFT, sizeof *profile_counts);
    if (profile_counts == 0)
        return 0;
    pit_divisor = PROFILE_DIVISOR;
    set_pit(0x34, pit_divisor);
    return 1;
}

int plat_profile_write(const char *path)
{
    unsigned long head[5];
    FILE *f;

    if (profile_counts == 0)
        return 0;
    f = fopen(path, "wb");
    if (f == 0)
        return 0;
    head[0] = 0x52504250UL;                     /* "BPPR" */
    head[1] = (unsigned long)plat_init;
    head[2] = PROFILE_SHIFT;
    head[3] = PROFILE_RANGE;
    head[4] = profile_misses;
    fwrite(head, sizeof head, 1, f);
    fwrite(profile_counts, sizeof *profile_counts, PROFILE_RANGE >> PROFILE_SHIFT, f);
    fclose(f);
    return 1;
}

/* ---- Video ---- */

static void set_mode(int mode)
{
    union REGS r;

    r.w.ax = (unsigned short)mode;
    int386(0x10, &r, &r);
}

/* The palette: the card shows a pixel's four plane bits, a number 0 to 15, through its 16
 * palette registers (in the attribute controller), each holding the colour that number is
 * shown as. The BIOS sets register n to colour n; we keep its colours and move them, so
 * that each colour's pattern (gfx.h's gfx_pattern) shows as that colour. In a 200-line
 * mode the BIOS's colours are 0 to 7 and 10h to 17h (an intensity bit for a CGA-style
 * monitor's cable); a VGA lets them be read (INT 10h AX=1007h), so there they're read, not
 * assumed. INT 10h AX=1000h sets a register (BL) to a colour (BH) on an EGA or VGA. */
static void set_palette(void)
{
    static const unsigned char usual[16] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17
    };
    unsigned char shown[16];
    union REGS r;
    int c, vga;

    memset(&r, 0, sizeof r);
    r.w.ax = 0x1A00;                            /* only a VGA answers this one */
    int386(0x10, &r, &r);
    vga = r.h.al == 0x1A;
    for (c = 0; c < 16; c++) {
        shown[c] = usual[c];
        if (vga) {
            memset(&r, 0, sizeof r);
            r.w.ax = 0x1007;
            r.h.bl = (unsigned char)c;
            int386(0x10, &r, &r);
            shown[c] = r.h.bh;
        }
    }
    for (c = 0; c < 16; c++) {
        memset(&r, 0, sizeof r);
        r.w.ax = 0x1000;
        r.h.bl = gfx_pattern[c];
        r.h.bh = shown[c];
        int386(0x10, &r, &r);
    }
}

static void set_start(unsigned offset)
{
    outp(CRTC_INDEX, 0x0C);
    outp(CRTC_INDEX + 1, (offset >> 8) & 0xFF);
    outp(CRTC_INDEX, 0x0D);
    outp(CRTC_INDEX + 1, offset & 0xFF);
}

/* The attribute controller takes an index and then a value at the same port; reading the
 * status port first makes sure the next write is an index. 20h keeps the screen on. */
static void set_pan(int pixels)
{
    inp(STATUS);
    outp(AC_INDEX, 0x13 | 0x20);
    outp(AC_INDEX, pixels);
}

static void wait_retrace_start(void)
{
    STEP("retrace end");
    while (inp(STATUS) & 8)
        ;
    STEP("retrace start");
    while (!(inp(STATUS) & 8))
        ;
}

/* What to send to the back page. Each page remembers the frame it last showed (frame), and
 * that frame is still in its buffer (screen.h): a page is written every third frame, and
 * there are four buffers. Most of the screen can't differ from it.
 *
 * With the camera still, only cells drawn on in this frame or in that one, or whose sheet
 * has changed since (owed), can differ. Their words are compared with it, and only the
 * plane bytes that differ are written: the HUD and labels drawn again in the same place
 * come out the same, and a yellow spark on blue paper changes two planes, not four.
 *
 * With the camera moved, the page's origin moves with it, so what video memory holds stays
 * put in the world. Frames are fixed to the world too (gfx.h), so word w of line y now is
 * where word w + dbyte of line y + dy was: they're compared. It can only differ if
 * something was drawn there, in this frame or (where it is now) in that one; or the sheet
 * changed there; or it wasn't in the old frame at all: lines new at the top or bottom, and
 * the words at the left and right edges, which the panning showed only part of (or none
 * of: a frame's last word isn't always drawn). Those are written whole. */
static unsigned writes[4][FRAME_SHOWN * SCREEN_H];  /* each plane's: (offset << 8) | its byte */
unsigned *plat_write_end[4];                /* where each plane's list ends (planar.asm) */
static int whole;                           /* or none of that: the frame is sent whole */
static int moving;                          /* relocate first, from move_from to move_to */
static unsigned move_from, move_to;

/* The words to look at, as runs along a line: each compared with the old frame's, where
 * that part of the world was, or (old 0) written whatever it is. */
typedef struct {
    const Planes *now, *old;
    unsigned at, count;                     /* its offset in video memory; how many words */
} Run;
static Run runs[SCREEN_H * 10];
static int run_count;

/* planar.asm: the runs compared, and the plane bytes that differ listed; a list written. */
void compare_runs(const Run *runs, int n);
#pragma aux compare_runs "*" parm [esi] [ecx] modify [eax ebx ecx edx esi edi]
/* The lines' words marked, compared, by groups of 8: see planar.asm. It changes the job. */
typedef struct {
    const Planes *now, *old;                /* the first line; the old frame's word for its 0 */
    unsigned at;                            /* its offset in video memory */
    const LineMarks *marks;                 /* its marks */
    int lines, a, b;                        /* how many; the words compared: a to b - 1 */
} Compare;
void compare_marked(Compare *job);
#pragma aux compare_marked "*" parm [ebx] modify [eax ebx ecx edx esi edi]
void send_writes(const unsigned *list, int n);
void send_plane(const Planes *frame, unsigned char *vram, int shift);
#pragma aux send_plane "*" parm [esi] [edi] [ecx] modify [eax ebx ecx edx esi edi]
#pragma aux send_writes "*" parm [esi] [ecx] modify [eax ecx edx esi]

/* Writes to video memory all reach the card, in order, before anything after this. The PC's
 * video memory is uncached, and the EGA's ways of working depend on that: a byte goes to the
 * planes the map mask has when it arrives, and a latch copy's write must arrive before the
 * next read loads the latches again. But on a Pentium Pro or later, the MTRRs can be set to
 * make the VGA's memory write-combining (some set them so: it makes the screen much faster),
 * and then the processor keeps writes in buffers and sends them when it likes: the last few
 * bytes for a plane could arrive after the map mask has moved on to the next. A locked
 * instruction (xchg with memory always is) empties those buffers. After each plane it's a few
 * clocks a frame, and done always; after each byte of a latch copy (relocate), only on a
 * processor with MTRRs (has_mtrr, in planar.asm, once at the start), as on a 386 it would
 * cost a few milliseconds each time a page is moved. */
void wc_flush(void);
#pragma aux wc_flush = "push eax" "xchg eax, [esp]" "pop eax" modify exact [];
int has_mtrr(void);
#pragma aux has_mtrr "*" value [eax] modify [eax ebx ecx edx]
static int may_combine;                     /* has_mtrr(): video memory may be write-combining */

static void add_run(const Planes *now, const Planes *old, unsigned at, int count)
{
    Run *r;

    if (count <= 0)
        return;
    if (run_count > 0) {
        r = &runs[run_count - 1];
        if (r->now + r->count == now && r->at + r->count == at
                && (old == 0 ? r->old == 0 : r->old != 0 && r->old + r->count == old)) {
            r->count += count;                  /* it goes on from the last */
            return;
        }
    }
    r = &runs[run_count];
    r->now = now;
    r->old = old;
    r->at = at;
    r->count = count;
    run_count++;
}

/* Marks as they are after the camera moved by words: blocks now that hold any word that
 * was in a marked block (word w now is w + by then). A shift of a block, and one more
 * when by isn't a multiple of 4, since then each block now straddles two. */
static LineMarks shift_marks(LineMarks m, int by)
{
    int q = by >> 2;                            /* blocks, rounded down (by may be negative) */
    unsigned moved = q >= 0 ? (unsigned)m >> q : (unsigned)m << -q;

    if (by & 3)
        moved |= q + 1 >= 0 ? (unsigned)m >> (q + 1) : (unsigned)m << -(q + 1);
    return (LineMarks)(moved & MARKS_ALL);
}

/* Decides where the back page's screen starts, and what of the frame to write there. */
static void find_writes(const Planes *frame, int pan, unsigned *origin)
{
    Page *pg = &page_info[back_page];
    static LineMarks look[SCREEN_H];
    int x = screen_frame_of(frame), k = pg->frame, camx, camy, dx, dy, dbyte, i, y, oy, a, b;
    int y0, y1;
    const ScreenFrame *now, *old;
    Compare job;
    long o;

    for (i = 0; i < 4; i++)
        plat_write_end[i] = writes[i];
    run_count = 0;
    now = x >= 0 ? &screen_frames[x] : 0;
    old = k >= 0 ? &screen_frames[k] : 0;
    camx = now != 0 && now->valid ? now->camx : pan;    /* a screen that doesn't scroll: */
    camy = now != 0 && now->valid ? now->camy : 0;      /* its panning, from the origin */
    dx = camx - pg->camx;
    dy = camy - pg->camy;
    dbyte = (camx >> 3) - (pg->camx >> 3);
    o = (long)pg->origin + (long)dy * WIDE + dbyte;
    pg->frame = x;
    pg->camx = camx;
    pg->camy = camy;
    pg->pan = pan;
    moving = 0;
    whole = 0;
    if (plat_full || now == 0 || old == 0 || k == x || !now->valid || !old->valid
            || old->camx != camx - dx || old->camy != camy - dy
            || ABS(dbyte) > 4 || ABS(dy) > SCREEN_H / 2) {
        /* Everything: from the middle of the page's part again. */
        plat_sent_whole++;
        *origin = pg->origin = pg->base + (pg->size - WIDE * SCREEN_H) / 2;
        whole = 1;
        return;
    }
    if (o < (long)pg->base || o + (long)WIDE * SCREEN_H > (long)pg->base + pg->size) {
        /* Wandered to the end of its part: move what the page shows so that the new origin
         * is in the middle, and go on from there as usual. */
        moving = 1;
        plat_pages_moved++;
        move_from = pg->origin;
        o = pg->base + (pg->size - WIDE * SCREEN_H) / 2;
        move_to = (unsigned)(o - (long)dy * WIDE - dbyte);
    }
    *origin = pg->origin = (unsigned)o;
    /* Moved sideways: the edge words (0 to -dbyte on the left, 39 - dbyte to 40 on the
     * right) are written whole; between them, words a to b - 1, the old frame has them. */
    a = 0;
    b = FRAME_SHOWN;
    if (dx != 0) {
        a = MAX(0, -dbyte) + 1;
        b = MIN(FRAME_SHOWN - 1, FRAME_SHOWN - 2 - dbyte);
    }
    /* What may differ on each line: what's drawn now; what was drawn then, and owed,
     * where it is now. The lines new to the screen (oy off the old one) are written. */
    y0 = MAX(0, -dy);
    y1 = MIN(SCREEN_H, SCREEN_H - dy);
    if (dx == 0 && dy == 0) {                   /* still: the commonest, and the simplest */
        for (y = 0; y < SCREEN_H; y++)
            look[y] = (LineMarks)(now->drawn[y] | old->drawn[y] | old->owed[y]);
        for (y = 0; y < MAX(now->band_lines, old->band_lines); y++)
            if (y < now->band_lines && old->band_lines == now->band_lines
                    && old->band == now->band && old->band_pan == now->band_pan)
                look[y] = 0;                    /* the same band already (see below) */
            else
                look[y] = MARKS_ALL;
        y = SCREEN_H;                           /* the loop below has nothing to do */
    } else
        y = 0;
    for (; y < SCREEN_H; y++) {
        oy = y + dy;
        if (y < y0 || y >= y1) {
            add_run(frame + y * FRAME_WORDS, 0, *origin + y * WIDE, FRAME_SHOWN);
            continue;
        }
        look[y] = (LineMarks)(old->drawn[oy] | old->owed[oy]);
        if (dbyte != 0)
            look[y] = shift_marks(look[y], dbyte);
        look[y] |= now->drawn[y];
        /* The bands (screen.h) aren't marked, so a word there isn't the sheet's, though
         * not marked: the band now, and where this line was the old frame's band, are
         * compared whole; unless the band's the same picture, in the same place. */
        if (y < now->band_lines && dx == 0 && dy == 0 && old->band_lines == now->band_lines
                && old->band == now->band && old->band_pan == now->band_pan)
            look[y] = 0;                        /* the same picture already */
        else if (y < now->band_lines || oy < old->band_lines)
            look[y] = MARKS_ALL;
        if (a > 0) {                            /* the edges */
            add_run(frame + y * FRAME_WORDS, 0, *origin + y * WIDE, a);
            add_run(frame + y * FRAME_WORDS + b, 0, *origin + y * WIDE + b, FRAME_SHOWN - b);
        }
    }
    prof_mark(PROF_CELLS);
    compare_runs(runs, run_count);
    if (y0 < y1) {
        job.now = frame + y0 * FRAME_WORDS;
        job.old = old->frame + (y0 + dy) * FRAME_WORDS + dbyte;
        job.at = *origin + y0 * WIDE;
        job.marks = look + y0;
        job.lines = y1 - y0;
        job.a = a;
        job.b = b;
        compare_marked(&job);
    }
}

/* Moves n bytes of video memory, in all four planes at once, from one place to another
 * (they may overlap). In write mode 1 the EGA writes its latches, which reading a byte
 * loaded with that byte of each plane: so each byte is a read and a write, where sending
 * it from the frame is four writes. A byte at a time: a 16- or 32-bit read on the ISA bus
 * would leave only its last byte in the latches. Each write is flushed (wc_flush) before the
 * next read, where video memory may be write-combining: then the read could reach the card first and load the latches
 * with the next byte before the write had stored this one. */
static void relocate(unsigned to, unsigned from, unsigned n)
{
    volatile unsigned char *d, *s;

    outp(SC_INDEX, 2);
    outp(SC_INDEX + 1, 0x0F);
    outp(GC_INDEX, 5);                      /* the mode register: write mode 1 */
    outp(GC_INDEX + 1, 1);
    if (to < from) {
        d = VRAM + to;
        s = VRAM + from;
        if (may_combine)
            while (n-- > 0) {
                *d++ = *s++;
                wc_flush();
            }
        else
            while (n-- > 0)
                *d++ = *s++;
    } else {                                /* from the end, as they may overlap */
        d = VRAM + to + n;
        s = VRAM + from + n;
        if (may_combine)
            while (n-- > 0) {
                *--d = *--s;
                wc_flush();
            }
        else
            while (n-- > 0)
                *--d = *--s;
    }
    outp(GC_INDEX, 5);                      /* back to write mode 0 */
    outp(GC_INDEX + 1, 0);
}

/* The whole frame to the back page at origin: each plane's byte of each word. */
static void send_whole(const Planes *frame, unsigned origin)
{
    int plane;

    for (plane = 0; plane < 4; plane++) {
        outp(SC_INDEX + 1, 1 << plane);
        send_plane(frame, VRAM + origin, plane * 8);     /* planar.asm */
        wc_flush();                         /* all of it in this plane */
    }
}
STATIC_CHECK(send_plane_sizes, FRAME_SHOWN == 41 && FRAME_WORDS == 64 && WIDE == 42
                               && SCREEN_H == 200);

void plat_present(const Planes *frame, int pan)
{
    int plane;
    unsigned origin;

    STEP("compare");
    find_writes(frame, pan, &origin);
    prof_mark(PROF_CONVERT);
    STEP("clock");

    /* The page we're about to write may still be on the screen: a flip takes effect only
     * at a vertical retrace. If it might be, wait for one, or you'd see the frame being
     * drawn. With three pages, this page was shown until the flip before last took effect,
     * a whole frame earlier: so a frame that takes a little longer than a retrace never
     * waits. */
    if (plat_vsync && plat_clock() - flip_clock[1] < FRAME_CLOCKS)
        wait_retrace_start();
    prof_mark(PROF_WAIT);
    STEP("copy");
    if (moving)
        relocate(move_to, move_from, WIDE * SCREEN_H);
    outp(SC_INDEX, 2);
    if (whole)
        send_whole(frame, origin);
    else
        for (plane = 0; plane < 4; plane++) {
            outp(SC_INDEX + 1, 1 << plane);
            send_writes(writes[plane], (int)(plat_write_end[plane] - writes[plane]));
            wc_flush();                     /* all of them in this plane */
        }
    outp(SC_INDEX + 1, 0x0F);               /* back to writing all planes, the default */

    if (plat_check_screen) {                /* /CHECKSCREEN: is the page what was drawn? */
        static unsigned char back[SCREEN_W * SCREEN_H], drawn[SCREEN_W * SCREEN_H];

        read_page(&page_info[back_page], back);
        gfx_unpack(frame, pan, drawn);
        if (memcmp(back, drawn, sizeof back) != 0)
            plat_screen_failures++;
    }
    /* The flip. The start address is taken at the start of a vertical retrace, but the
     * panning straight away: so when the panning changes, the start address is written
     * first, and the panning once the retrace that takes it has begun. Otherwise the
     * picture would jump sideways for a moment. */
    STEP("flip");
    set_start(origin);
    if (pan != shown_pan) {
        wait_retrace_start();
        set_pan(pan);
        shown_pan = pan;
    }
    flip_clock[1] = flip_clock[0];
    flip_clock[0] = plat_clock();
    prof_mark(PROF_SEND);
    STEP("done");
    back_page = (back_page + 1) % PAGES;
}

int plat_wheel(void)
{
    return have_wheel;
}

const char *plat_video(void)
{
    return may_combine ? "256 KB, hardware scrolling; MTRRs, so latch copies flushed"
                       : "256 KB, hardware scrolling";
}

/* Reads a page back from video memory as the screen shows it, a byte a pixel, into out:
 * the screen's 320 x 200 from its origin, shifted by the panning. */
static void read_page(const Page *pg, unsigned char *out)
{
    const unsigned char *line;
    int plane, x, y, px;

    memset(out, 0, SCREEN_W * SCREEN_H);
    for (plane = 0; plane < 4; plane++) {
        outp(GC_INDEX, 4);
        outp(GC_INDEX + 1, plane);
        for (y = 0; y < SCREEN_H; y++) {
            line = VRAM + pg->origin + y * WIDE;
            for (x = 0; x < SCREEN_W; x++) {
                px = x + pg->pan;
                if (line[px >> 3] & (0x80 >> (px & 7)))
                    out[y * SCREEN_W + x] |= (unsigned char)(1 << plane);
            }
        }
    }
    outp(GC_INDEX, 4);
    outp(GC_INDEX + 1, 0);
    for (x = 0; x < SCREEN_W * SCREEN_H; x++)   /* from the planes' patterns to colours */
        out[x] = gfx_colour_of[out[x]];
}

int plat_dump(const char *path)
{
    static unsigned char out[SCREEN_W * SCREEN_H];
    FILE *f;

    read_page(&page_info[(back_page + PAGES - 1) % PAGES], out);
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
        in->wheel = have_wheel ? (signed char)(buttons >> 8) : 0;   /* BH */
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
    /* 3 is 256 KB: room for three pages, and to scroll. (0 is 64 KB, 1 128 KB, 2 192 KB.) */
    if (r.h.bl != 3) {
        printf("Blueprint needs an EGA with 256 KB of video memory (or a VGA).\n");
        return 0;
    }
    {
        int p;

        for (p = 0; p < PAGES; p++) {
            page_info[p].base = p * (0x10000U / PAGES);
            page_info[p].size = 0x10000U / PAGES;
            page_info[p].origin = page_info[p].base;
            page_info[p].frame = -1;
        }
    }
    have_mouse = mouse_call(0, 0, 0, 0, 0, 0) == 0xFFFF;
    have_wheel = have_mouse && mouse_call(0x11, 0, 0, 0, 0, 0) == 0x574D;
    may_combine = has_mtrr();
    set_mode(0x0D);
    set_palette();
    outp(CRTC_INDEX, 0x13);                 /* the Offset register: a line is twice it */
    outp(CRTC_INDEX + 1, WIDE / 2);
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

static int dsp_read(void)              /* -1 if nothing comes */
{
    int i;

    for (i = 0; i < 20000; i++)
        if (inp(sb_port + 0xE) & 0x80)
            return inp(sb_port + 0xA);
    return -1;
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
    if (!dsp_reset(sb_port))
        return 0;
    dsp_write(0xE1);                    /* the DSP's version: major, then minor */
    sb_found = dsp_read() >= 2;         /* auto-init (0x1C) came with 2.0: not a 1.x */
    dsp_read();
    return sb_found;
}

/* The mixer is called from the Blaster's interrupt on a stack of our own. The compiler
 * takes SS to be the same as DS (both the flat data segment), and with -ox it uses EBP as
 * an ordinary pointer register; an address made from EBP goes through SS. DOS/32A's own
 * host runs interrupts on the program's stack, so that holds; but under a DPMI host such
 * as HDPMI32i (which SBEMU and VSBHDA, the Sound Blaster emulators for newer PCs, need),
 * an interrupt arrives on the host's own small stack, SS isn't DS, and the mixer would read
 * and write the wrong memory. So: SS:ESP saved, SS = DS, ESP = the top of mix_stack, the
 * mixer called (eax = buf, edx = n, as Watcom passes them), and the old SS:ESP back. */
static unsigned long mix_stack[1024];  /* 4 KB; the mixer needs a few dozen bytes */
static void call_mixer(unsigned char *buf, int n, void *top, void (*mixer)(unsigned char *, int));
#pragma aux call_mixer = \
    "mov ecx, ss"               \
    "mov esi, esp"              \
    "push ds"                   \
    "pop ss"                    \
    "mov esp, edi"              \
    "push ecx"                  \
    "push esi"                  \
    "call ebx"                  \
    "lss esp, [esp]"            \
    parm [eax] [edx] [edi] [ebx] modify [eax ebx ecx edx esi edi];

static void __interrupt __far sb_handler(void)
{
    inp(sb_port + 0xE);                 /* the DSP's interrupt, acknowledged */
    if (plat_mixer != 0)                /* the half that just finished: the next to play */
        call_mixer(dma_buf + fill_half * SB_HALF, SB_HALF, mix_stack + 1024, plat_mixer);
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
