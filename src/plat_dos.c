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
#include "live.h"
#include "screen.h"

#define VRAM        ((unsigned char *)0xA0000)
#define PAGE_STEP   0x2000      /* without scrolling, frames are 8 KB apart in each plane */
#define WIDE        42          /* with it, a line is this many bytes: 41 show, panned */
#define LINE_BYTES  (SCREEN_W / 8)                   /* 40: a line of the screen, in a plane */
#define PLANE_STRIDE 8400       /* planes[]: WIDE x SCREEN_H; planes.asm says the same */

#define SC_INDEX    0x3C4       /* sequencer: register 2 is the map mask (planes written) */
#define GC_INDEX    0x3CE       /* graphics controller: register 4 picks the plane read */
#define CRTC_INDEX  0x3D4       /* 0Ch, 0Dh: where the shown frame starts; 13h: a line's length */
#define STATUS      0x3DA       /* bit 3: in the vertical retrace */
#define AC_INDEX    0x3C0       /* attribute controller: register 13h is the pel panning */

#define PIT_HZ      1193182L
#define PIT_DIVISOR (PIT_HZ / TICK_HZ)                 /* 17045 */

static unsigned char planes[4][PLANE_STRIDE];  /* a line every `wide` bytes, like a page */
static unsigned long pairs[0x1000]; /* see make_pairs */
unsigned long paper_planes;          /* for planes.asm: see make_pairs */

/* planes.asm: fb to the four planes, using pairs. Its registers, spelled out: */
void to_planes(const unsigned char *fb, unsigned char *planes, const unsigned long *pairs, int n);
#pragma aux to_planes "*" parm [esi] [edi] [ebx] [ecx] modify [eax ecx edx esi edi]
/* And for each screen cell, from its flag (0 no, 1 if it differs from old, 2 yes), whether
 * to send it, into out. */
void compare_cells(const unsigned char *fb, const unsigned char *old, const unsigned char *flags,
                   unsigned char *out);
#pragma aux compare_cells "*" parm [esi] [edi] [ebx] [edx] modify [eax ebx ecx edx esi edi]

/* Pages: three if the EGA has the memory (128 KB or more), else two. We draw into
 * back_page; the others are on the screen, or waiting to be.
 *
 * Hardware scrolling, with 256 KB (64 KB a plane; every VGA has it): each page is a third
 * of each plane, and lines are WIDE bytes long (the CRT controller's Offset register).
 * The screen shows 41 of them from the page's origin, shifted left 0-7 pixels by the pel
 * panning: the camera's x is the origin's byte times 8, plus the panning; its y moves the
 * origin a line at a time. When the camera moves, the origin moves with it, and what's
 * already in video memory stays where it is in the world: only what's new is sent (see
 * find_runs). As the origin wanders, it nears the end of its third; then what the page
 * shows is moved back to the middle within video memory (relocate), and it goes on from
 * there. With less memory, a line is 40 bytes, pages are 8 KB
 * apart and a moved camera sends everything. /NOSCROLL does that on any card. */
extern int pair_pages, record_display;
extern unsigned long display_sample[7];
static int pages = 2;
static int back_page = 1;
static int scrolling;           /* 256 KB: hardware scrolling */
static int wide = LINE_BYTES;   /* bytes a line, in video memory */
static int shown_pan;           /* the pel panning the screen has now */
typedef struct {
    unsigned base, size;        /* its part of each plane */
    unsigned origin;            /* where the screen starts, when it's shown */
    int camx, camy;             /* the camera of the frame it shows */
    int frame;                  /* which of screen_frames that is, or -1 */
} Page;
static Page page_info[3];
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
int plat_noscroll;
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
            for (plane = 0; plane < 4; plane++) {       /* a colour's bits are its pattern's */
                if (plane_code[p0] & (1 << plane))
                    v |= 0x80UL << (plane * 8);
                if (plane_code[p1] & (1 << plane))
                    v |= 0x40UL << (plane * 8);
            }
            pairs[p0 | p1 << 8] = v;
        }
    paper_planes = 0;                           /* planes.asm: eight pixels of paper at once */
    for (plane = 0; plane < 4; plane++)
        if (plane_code[C_BLUE] & (1 << plane))
            paper_planes |= 0xFFUL << (plane * 8);
}

/* The palette. The card shows a pixel's four plane bits, a number 0 to 15, through its 16
 * palette registers (in the attribute controller): each holds the colour that number is
 * shown as. The BIOS sets register n to colour n. We keep the colours and move them: the
 * register for colour c's pattern (live.h's plane_code) gets what the BIOS put in register
 * c. INT 10h AX=1000h sets a register (BL) to a value (BH) on any EGA or VGA.
 *
 * What the BIOS put there, for a 200-line mode like ours, is 0 to 7 and 10h to 17h (the
 * second eight have the "intensity" bit of a CGA monitor's cable). A VGA lets them be read
 * (AX=1007h), so there they're read, not assumed; and read again once they're set, as the
 * bench and /CHECKSCREEN report: -1 if a register doesn't hold what it should, 1 if they
 * all do, 0 on an EGA, whose registers can't be read. */
static int palette_state;

static int vga_present(void)
{
    union REGS r;

    memset(&r, 0, sizeof r);
    r.w.ax = 0x1A00;                            /* the display combination: only a VGA answers */
    int386(0x10, &r, &r);
    return r.h.al == 0x1A;
}

static int palette_register(int n)
{
    union REGS r;

    memset(&r, 0, sizeof r);
    r.w.ax = 0x1007;
    r.h.bl = (unsigned char)n;
    int386(0x10, &r, &r);
    return r.h.bh;
}

static void set_palette(void)
{
    static const unsigned char usual[16] = {
        0, 1, 2, 3, 4, 5, 6, 7, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17
    };
    unsigned char shown[16];
    union REGS r;
    int c, vga = vga_present();

    for (c = 0; c < 16; c++)
        shown[c] = vga ? (unsigned char)palette_register(c) : usual[c];
    for (c = 0; c < 16; c++) {
        memset(&r, 0, sizeof r);
        r.w.ax = 0x1000;
        r.h.bl = plane_code[c];
        r.h.bh = shown[c];
        int386(0x10, &r, &r);
    }
    palette_state = 0;
    if (vga) {
        palette_state = 1;
        for (c = 0; c < 16; c++)
            if (palette_register(plane_code[c]) != shown[c])
                palette_state = -1;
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
 * that frame is still in its buffer (screen.h): a page is written every second or third
 * frame, and there are four buffers. Most of the screen can't differ from it.
 *
 * With the camera still, only cells drawn on in this frame or in that one, or whose sheet
 * has changed since (owed), can differ. They're compared with it, and only those that
 * differ are sent: the HUD and labels drawn again in the same place come out the same.
 *
 * With the camera moved (and scrolling), the page's origin moves with it, so what video
 * memory holds stays put in the world. A pixel on the screen can then differ from what
 * the page showed only if something was drawn there, in this frame or (where it is now)
 * in that one; or the sheet changed there; or it wasn't on the screen before: lines new at
 * the top or bottom, and the bytes at the left and right edges, which the panning showed
 * only part of. Those are sent, without comparing; the rest is right already.
 *
 * Cells are screen cells. With the panning at p, a screen cell's 8 pixels are in two
 * bytes of video memory (p of them in the second), so both are sent. */
static unsigned char sending[CELLS];
static unsigned char flags[CELLS];          /* for compare_cells: 0 no, 1 compare, 2 yes */
/* Offsets from the unpanned frame buffer and the EGA page origin. The last
 * panned byte can start at pixel 64000, which still fits an unsigned short. */
static struct { unsigned short pixel, offset; unsigned count; } runs[SCREEN_H * (WIDE / 2 + 1)];
static int run_count;
static int moving;                          /* find_runs: relocate first, from move_from */
static unsigned move_from, move_to;

/* Flags to compare the cells drawn on in the old frame, or owed to it, where they are now
 * that the camera has moved by (dx, dy). Old cell (cx, cy) is now at (cx * CELL - dx,
 * cy * CELL - dy): with dx = qx * CELL + rx (rx 0 to 7), the new cell n along takes the old
 * cells n + qx and, if rx isn't 0, n + qx + 1; and the same down. So the old marks are
 * ORed in shifted, a row at a time, past the rows with none: rather than a clipped
 * rectangle for each old cell, which was most of the cost of a moving frame's choice. */
static void merge_moved(const ScreenFrame *old, int dx, int dy)
{
    static unsigned char was[CELLS], any[CELLS_Y];
    int rx = dx & (CELL - 1), ry = dy & (CELL - 1), qx = (dx - rx) / CELL, qy = (dy - ry) / CELL;
    int i, cy, cx, sy, j, k, s, a, b;
    unsigned int *w = (unsigned int *)was, row;
    const unsigned int *d = (const unsigned int *)old->drawn, *o = (const unsigned int *)old->owed;
    const unsigned char *src;
    unsigned char *dst;

    for (cy = 0, i = 0; cy < CELLS_Y; cy++) {   /* a row is 40 cells: 10 words */
        for (row = 0, k = 0; k < CELLS_X / 4; k++, i++)
            row |= w[i] = d[i] | o[i];
        any[cy] = (unsigned char)(row != 0);
    }
    for (cy = 0; cy < CELLS_Y; cy++)
        for (k = 0; k <= (ry != 0); k++) {
            sy = cy + qy + k;
            if (sy < 0 || sy >= CELLS_Y || !any[sy])
                continue;
            src = was + sy * CELLS_X;
            dst = flags + cy * CELLS_X;
            for (j = 0; j <= (rx != 0); j++) {
                s = qx + j;                     /* dst[cx] takes src[cx + s], where that's a cell */
                a = MAX(0, -s);
                b = MIN(CELLS_X, CELLS_X - s);
                for (cx = a; cx < b; cx++)
                    dst[cx] |= src[cx + s];
            }
        }
}

static void add_run(int pixel, int offset, int count)
{
    runs[run_count].pixel = (unsigned short)pixel;
    runs[run_count].offset = (unsigned short)offset;
    runs[run_count].count = count;
    run_count++;
}

static int same_eight_pixels(const unsigned char *a, const unsigned char *b)
{
    return *(const unsigned *)a == *(const unsigned *)b
        && *(const unsigned *)(a + 4) == *(const unsigned *)(b + 4);
}

/* The runs from sending: along each row of cells, each run of cells sent (a byte more
 * when panned: a cell is then in two bytes), on each of its 8 lines; and the lines
 * new0..new1 - 1 whole. */
static void runs_from_cells(const unsigned char *fb, const unsigned char *old,
                            int dx, int dy, int pan, int new0, int new1)
{
    static short row_b0[CELLS_X], row_n[CELLS_X];   /* a cell row's runs: the same on its 8 lines */
    int shown = pan ? LINE_BYTES + 1 : LINE_BYTES, cy, c0, c1, y, n, r, end;
    const unsigned char *row;
    int pixel = 0, offset = 0;
    int left = MAX(0, -dx), right = MIN(SCREEN_W, SCREEN_W - dx);
    int old_shift = dy * SCREEN_W + dx;

    for (cy = 0; cy < CELLS_Y; cy++) {
        row = sending + cy * CELLS_X;
        for (n = 0, c0 = 0; c0 < CELLS_X; c0 = c1) {
            /* Most cells aren't sent: past them four at a time where they line up (a row
             * is 40 cells, a multiple of 4). */
            while (c0 < CELLS_X && !row[c0])
                if ((c0 & 3) == 0 && *(const unsigned *)(row + c0) == 0)
                    c0 += 4;
                else
                    c0++;
            if (c0 == CELLS_X)
                break;
            for (c1 = c0; c1 < CELLS_X && row[c1]; c1++)
                ;
            end = MIN(c1 + (pan ? 1 : 0), shown);
            if (n > 0 && row_b0[n - 1] + row_n[n - 1] >= c0)    /* widened into the next */
                row_n[n - 1] = (short)(end - row_b0[n - 1]);
            else {
                row_b0[n] = (short)c0;
                row_n[n++] = (short)(end - c0);
            }
        }
        for (y = cy * CELL; y < cy * CELL + CELL; y++, pixel += SCREEN_W, offset += wide) {
            if (y >= new0 && y < new1)
                add_run(pixel, offset, shown);
            else
                for (r = 0; r < n; r++) {
                    int first = row_b0[r], last = first + row_n[r];
                    int x = first * 8 - pan;
                    const unsigned char *a, *b;

                    /* A changed cell covers eight lines. Trim matching eight-pixel
                     * groups from both ends, keeping the middle in one transfer.
                     * At either screen edge we may have no matching old pixels. */
                    if (x >= left && last * 8 - pan <= right) {
                        a = fb + pixel + x;
                        b = old + (pixel + x + old_shift);
                        while (first < last && same_eight_pixels(a, b)) {
                            first++;
                            a += 8;
                            b += 8;
                        }
                        a += (last - first) * 8;
                        b += (last - first) * 8;
                        while (last > first && same_eight_pixels(a - 8, b - 8)) {
                            last--;
                            a -= 8;
                            b -= 8;
                        }
                    }
                    if (first < last)
                        add_run(pixel + first * 8, offset + first, last - first);
                }
        }
    }
}

/* Decides where the back page's screen starts, and what of fb to send there. */
static void find_runs(const unsigned char *fb, unsigned *origin, int *pan)
{
    Page *pg = &page_info[back_page];
    int x = screen_frame_of(fb), k = pg->frame, camx, camy, dx, dy, dbyte, i, cx, cy;
    const ScreenFrame *now, *old;
    const unsigned int *d, *e, *f;
    unsigned int *g;
    unsigned char col_in[CELLS_X], row_in[CELLS_Y];
    long o;

    run_count = 0;
    now = x >= 0 ? &screen_frames[x] : 0;
    old = k >= 0 ? &screen_frames[k] : 0;
    camx = now != 0 ? now->camx : 0;
    camy = now != 0 ? now->camy : 0;
    *pan = scrolling ? camx & 7 : 0;
    dx = camx - pg->camx;
    dy = camy - pg->camy;
    dbyte = (camx >> 3) - (pg->camx >> 3);
    o = (long)pg->origin + (long)dy * wide + dbyte;
    pg->frame = x;
    pg->camx = camx;
    pg->camy = camy;
    moving = 0;
    if (plat_full || now == 0 || old == 0 || k == x || !now->valid || !old->valid
            || old->camx != camx - dx || old->camy != camy - dy
            || ((dx != 0 || dy != 0) && !scrolling)
            || ABS(dbyte) > 4 || ABS(dy) > SCREEN_H / 2) {
        /* Everything: from the middle of the page's part again, when scrolling. */
        plat_sent_whole++;
        *origin = pg->origin = scrolling ? pg->base + (pg->size - wide * SCREEN_H) / 2 : pg->base;
        if (wide == LINE_BYTES) {
            add_run(0, 0, LINE_BYTES * SCREEN_H);   /* packed on both sides */
        } else {
            int y, offset = 0;
            for (y = 0; y < SCREEN_H; y++, offset += wide)
                add_run(y * SCREEN_W, offset, LINE_BYTES + (*pan != 0));
        }
        return;
    }
    if (o < (long)pg->base || o + (long)wide * SCREEN_H > (long)pg->base + pg->size) {
        /* Wandered to the end of its part: move what the page shows so that the new origin
         * is in the middle, and go on from there as usual. */
        moving = 1;
        plat_pages_moved++;
        move_from = pg->origin;
        o = pg->base + (pg->size - wide * SCREEN_H) / 2;
        move_to = (unsigned)(o - (long)dy * wide - dbyte);
    }
    *origin = pg->origin = (unsigned)o;
    if (dx == 0 && dy == 0) {                   /* still: compare the cells that may differ */
        d = (const unsigned int *)now->drawn;   /* four cells at a time */
        e = (const unsigned int *)old->drawn;
        f = (const unsigned int *)old->owed;
        g = (unsigned int *)flags;
        for (i = 0; i < CELLS / 4; i++)
            g[i] = d[i] | e[i] | f[i];
        compare_cells(fb, old->fb, flags, sending);
        runs_from_cells(fb, old->fb, dx, dy, *pan, 0, 0);
        return;
    }
    /* Moved: what's drawn now; what was drawn then, and owed, where it is now. Each is
     * compared with the old frame where that part of the world was then (dx, dy on): a
     * label or a tag on something that hasn't moved is the same, and isn't sent; the HUD,
     * which stays on the screen as the world moves under it, isn't. Then the edges, if it
     * moved sideways, and the new lines, if it moved up or down. A byte b of the page was
     * wholly on the screen before if it's now b + dbyte of 1 to 39 there: so on the left,
     * bytes 0 to -dbyte are sent, and on the right, 40 - dbyte to 40. */
    memcpy(flags, now->drawn, CELLS);
    merge_moved(old, dx, dy);
    /* A cell can only be compared if where it was is wholly on the old screen; else it's
     * sent. */
    for (cx = 0; cx < CELLS_X; cx++)
        col_in[cx] = (unsigned char)(cx * CELL + dx >= 0 && cx * CELL + dx <= SCREEN_W - CELL);
    for (cy = 0; cy < CELLS_Y; cy++)
        row_in[cy] = (unsigned char)(cy * CELL + dy >= 0 && cy * CELL + dy <= SCREEN_H - CELL);
    for (cy = 0, i = 0; cy < CELLS_Y; cy++)
        for (cx = 0; cx < CELLS_X; cx++, i++)
            if (flags[i] && !(row_in[cy] && col_in[cx]))
                flags[i] = 2;
    compare_cells(fb, old->fb + dy * SCREEN_W + dx, flags, sending);
    /* The edge bytes, as the cells that cover them: cell c is in bytes c and c + 1. */
    if (dx != 0)
        for (cy = 0; cy < CELLS_Y; cy++) {
            for (cx = 0; cx <= MAX(0, -dbyte); cx++)
                sending[cy * CELLS_X + cx] = 1;
            for (cx = MIN(CELLS_X - 1, LINE_BYTES - dbyte - 1); cx < CELLS_X; cx++)
                sending[cy * CELLS_X + cx] = 1;
        }
    runs_from_cells(fb, old->fb, dx, dy, *pan, dy > 0 ? SCREEN_H - dy : 0, dy > 0 ? SCREEN_H : -dy);
}

/* Moves n bytes of video memory, in all four planes at once, from one place to another
 * (they may overlap). In write mode 1 the EGA writes its latches, which reading a byte
 * loaded with that byte of each plane: so each byte is a read and a write, where sending
 * it from planes[] is four writes, and converting it first. A byte at a time, or a 16- or
 * 32-bit read on the ISA bus would leave only its last byte in the latches. */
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
        while (n-- > 0)
            *d++ = *s++;
    } else {                                /* from the end, as they may overlap */
        d = VRAM + to + n;
        s = VRAM + from + n;
        while (n-- > 0)
            *--d = *--s;
    }
    outp(GC_INDEX, 5);                      /* back to write mode 0 */
    outp(GC_INDEX + 1, 0);
}

void plat_present(const unsigned char *fb)
{
    int plane, i, pan;
    unsigned origin;
    unsigned char *base;

    if(live_ready){
        live_ready=0;
        live_present(plat_check_screen);
        return;
    }
    if(direct_requested)live_invalidate_pages();
    /* gfx only ever writes colours 0..15, so the pairs can't run off the table */
    STEP("planes");
    find_runs(fb, &origin, &pan);
    prof_mark(PROF_CELLS);
    /* A byte of the page is 8 pixels; with the panning at pan, byte b of a line starts at
     * the screen's pixel 8b - pan (the padding round fb covers the first and last). */
    for (i = 0; i < run_count; i++)
        to_planes(fb + runs[i].pixel - pan,
                  &planes[0][runs[i].offset], pairs, runs[i].count * 8);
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
    if (plat_vsync && plat_clock() - flip_clock[pages - 2] < FRAME_CLOCKS)
        wait_retrace_start();
    prof_mark(PROF_WAIT);
    STEP("copy");
    if (moving)
        relocate(move_to, move_from, wide * SCREEN_H);
    base = VRAM + origin;
    outp(SC_INDEX, 2);
    for (plane = 0; plane < 4; plane++) {
        outp(SC_INDEX + 1, 1 << plane);
        for (i = 0; i < run_count; i++)
            memcpy(base + runs[i].offset,
                   &planes[plane][runs[i].offset], runs[i].count);
    }
    outp(SC_INDEX + 1, 0x0F);               /* back to writing all planes, the default */

    /* The flip. The start address is taken at the start of a vertical retrace, but the
     * panning straight away: so when the panning changes, the start address is written
     * first, and the panning once the retrace that takes it has begun. Otherwise the
     * picture would jump sideways for a moment. */
    if (plat_check_screen) {                /* /CHECKSCREEN: is the page what was drawn? */
        static unsigned char back[SCREEN_W * SCREEN_H];

        read_page(&page_info[back_page], back);
        if (memcmp(back, fb, sizeof back) != 0)
            plat_screen_failures++;
    }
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
    back_page = (back_page + 1) % pages;
}

/* Reads back the page on the screen, plane by plane, so a dump shows what the EGA shows:
 * the screen's 320 x 200 from its origin, shifted by the panning. */
int plat_wheel(void)
{
    return have_wheel;
}

const char *plat_video(void)
{
    static char text[80];

    sprintf(text, "%s; palette %s",
            scrolling ? "256 KB, hardware scrolling"
            : pages == 3 ? "128 KB or more, three pages, no scrolling" : "64 KB, two pages",
            palette_state > 0 ? "read back right" : palette_state < 0 ? "WRONG" : "set (an EGA: not readable)");
    if (palette_state < 0)
        plat_screen_failures++;                 /* the colours on the screen aren't the game's */
    return text;
}

/* Reads a page back from video memory as the screen shows it, a byte a pixel, into out. */
static void read_page(const Page *pg, unsigned char *out)
{
    const unsigned char *line;
    int plane, x, y, px, pan = scrolling ? pg->camx & 7 : 0;

    memset(out, 0, SCREEN_W * SCREEN_H);
    for (plane = 0; plane < 4; plane++) {
        outp(GC_INDEX, 4);
        outp(GC_INDEX + 1, plane);
        for (y = 0; y < SCREEN_H; y++) {
            line = VRAM + pg->origin + y * wide;
            for (x = 0; x < SCREEN_W; x++) {
                px = x + pan;
                if (line[px >> 3] & (0x80 >> (px & 7)))
                    out[y * SCREEN_W + x] |= (unsigned char)(1 << plane);
            }
        }
    }
    outp(GC_INDEX, 4);
    outp(GC_INDEX + 1, 0);
    for (x = 0; x < SCREEN_W * SCREEN_H; x++)   /* from the planes' patterns to colours */
        out[x] = plane_colour[out[x]];
}

int plat_dump(const char *path, const unsigned char *fb)
{
    static unsigned char out[SCREEN_W * SCREEN_H];
    FILE *f;

    (void)fb;
    read_page(&page_info[(back_page + pages - 1) % pages], out);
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
    /* 0 is 64 KB (16 KB a plane: two pages of 8 KB); 1 or more is 128 KB or more: three;
     * 3 is 256 KB, room to scroll. */
    pages = r.h.bl >= 1 ? 3 : 2;
    scrolling = r.h.bl == 3 && !plat_noscroll;
    if (scrolling && pair_pages) pages = 2;
    wide = scrolling ? WIDE : LINE_BYTES;
    {
        int p;

        for (p = 0; p < pages; p++) {
            page_info[p].base = scrolling ? p * (0x10000U / pages) : p * PAGE_STEP;
            page_info[p].size = scrolling ? 0x10000U / pages : PAGE_STEP;
            page_info[p].origin = page_info[p].base;
            page_info[p].frame = -1;
        }
    }
    make_pairs();
    have_mouse = mouse_call(0, 0, 0, 0, 0, 0) == 0xFFFF;
    have_wheel = have_mouse && mouse_call(0x11, 0, 0, 0, 0, 0) == 0x574D;
    set_mode(0x0D);
    set_palette();
    if (scrolling) {                        /* the Offset register: a line is twice it */
        outp(CRTC_INDEX, 0x13);
        outp(CRTC_INDEX + 1, WIDE / 2);
    }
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

#include "live.h"
/* Track damage separately for each hardware page, in that page's coordinates.
 * A scrolling frame also compares newly exposed parts against the plane shadow. */
PlaneWord live_mirror[65536];
#define mirror live_mirror
static RowDamage saved_damage[3][200];
static unsigned char page_valid[3];
/* The HUD's bar is on every page, on its top lines, though the canvas doesn't mark it as
 * damage each frame (live.h). So: a page's damage always has those lines whole (what was
 * there must go when the page scrolls); a page being scrolled has them compared whole (the
 * bar goes where the level was); and a page whose camera hasn't moved has them compared
 * unless it already shows this very bar (page_hud is the bar it shows). */
static int page_hud[3];
void live_damage_tile(int tx,int ty)
{
    int pg,y,lo,dy;
    for(pg=0;pg<3;pg++)if(page_valid[pg]){
        lo=tx-(page_info[pg].camx>>3);dy=8*ty-page_info[pg].camy;
        if((unsigned)lo>=41)continue;
        for(y=MAX(0,dy);y<MIN(200,dy+8);y++){
            saved_damage[pg][y] |= DAMAGE_RANGE(lo,lo+1);
        }
    }
}
/* What to send, a list for each plane: a record is a byte's address in the plane, times
 * 256, plus the byte. planes.asm's compare_words and compare_rows add to them (through
 * live_tails) as they find plane words that differ from the page's mirror. */
typedef unsigned PlaneWrite;
static PlaneWrite changes[4][STRIDE*200];
PlaneWrite *live_tails[4];
#define tails live_tails
extern void compare_words(const PlaneWord *src,PlaneWord *old,int n);
#pragma aux compare_words "*" parm [esi] [edi] [ecx] modify [eax ebx ecx edx esi edi];
extern void compare_rows(const RowDamage *old,PlaneWord *mirror_at_screen,int words_shown);
#pragma aux compare_rows "*" parm [esi] [edi] [ecx] modify [eax ebx ecx edx esi edi];

static void compare_range(unsigned address,int y,int lo,int hi)
{
    compare_words(canvas[y]+lo,mirror+address+lo,hi-lo);
}
/* An old page may have a different world origin. Translate both ends of each
 * old 32-pixel block, conservatively including the next block after a shift. */
static unsigned translated_damage(unsigned mask,int delta)
{
    int blocks, fraction;
    if (delta<0) {
        delta=-delta; blocks=delta/4; fraction=delta&3;
        mask <<= blocks;
        if (fraction) mask |= mask<<1;
    } else {
        blocks=delta/4; fraction=delta&3;
        mask >>= blocks;
        if (fraction) mask |= mask>>1;
    }
    return mask & 2047;
}
static void compare_damage(unsigned address,int y,unsigned mask,int begin,int end)
{
    const DamageRuns *list=&damage_runs[mask];
    int i,lo,hi;
    for (i=0; i<list->count; i++) {
        lo=MAX(begin,list->runs[i].first);
        hi=MIN(end,list->runs[i].end);
        if (lo<hi) compare_range(address,y,lo,hi);
    }
}
static void send_plane(PlaneWrite *p,int n);
#pragma aux send_plane = \
    "mov edx,ecx" "shr ecx,2" "jz send_tail" \
    "send_bulk:" \
    "mov eax,[esi]" "mov bl,al" "shr eax,8" "mov [eax+0a0000h],bl" \
    "mov eax,[esi+4]" "mov bl,al" "shr eax,8" "mov [eax+0a0000h],bl" \
    "mov eax,[esi+8]" "mov bl,al" "shr eax,8" "mov [eax+0a0000h],bl" \
    "mov eax,[esi+12]" "mov bl,al" "shr eax,8" "mov [eax+0a0000h],bl" \
    "add esi,16" "dec ecx" "jnz send_bulk" \
    "send_tail:" "and edx,3" "jz send_done" "send_one:" \
    "mov eax,[esi]" "mov bl,al" "shr eax,8" "mov [eax+0a0000h],bl" \
    "add esi,4" "dec edx" "jnz send_one" "send_done:" \
    parm [esi] [ecx] modify [esi ecx edx eax ebx];
static void initial_line(const unsigned char *src,unsigned char *dst,int n);
#pragma aux initial_line = \
    "copy_loop:" "mov al,[esi]" "mov ah,[esi+4]" "mov [edi],ax" \
    "add esi,8" "add edi,2" "dec ecx" "jnz copy_loop" \
    parm [esi] [edi] [ecx] modify [eax esi edi ecx];
int live_present(int verify)
{
    int y,b,plane,pan=gfx_camx&7,cols=40+(pan!=0);
    int reset=!page_valid[back_page],dy,db,oldcols;
    unsigned origin,address;long wanted;
    unsigned long copy_start=0, flip_start=0, pan_start=0;
    int pan_changed = pan != shown_pan;
    Page *pg=&page_info[back_page];

    RowDamage *old=saved_damage[back_page];
    if(!scrolling)return 0;
    for(plane=0;plane<4;plane++)tails[plane]=changes[plane];
    dy=gfx_camy-pg->camy;db=(gfx_camx>>3)-(pg->camx>>3);
    oldcols=40+((pg->camx&7)!=0);
    wanted=(long)pg->origin+dy*STRIDE+db;
    if(wanted<(long)pg->base || wanted+200*STRIDE>(long)(pg->base+pg->size))reset=1;
    origin=reset?pg->base+(pg->size-200*STRIDE)/2:(unsigned)wanted;
    if (!reset && !db && !dy && oldcols==cols) {
        /* The usual case: the camera where it was, to the byte. If it's where it was to the
         * pixel too (the same panning), the bar the page shows is in the same place. */
        if (live_hud_lines && page_hud[back_page]==live_hud_serial && pg->camx==gfx_camx) {
            static RowDamage without_bar[200];
            memcpy(without_bar,old,sizeof without_bar);
            memset(without_bar,0,live_hud_lines*sizeof without_bar[0]);
            compare_rows(without_bar,mirror+origin,cols);
        } else
            compare_rows(old,mirror+origin,cols);
    } else for(y=0,address=origin;y<200;y++,address+=STRIDE){
        int old_y=y+dy,begin,end;
        unsigned mask;
        if(reset){memcpy(mirror+address,canvas[y],cols*4);continue;}
        /* In the overlap the paper is world-aligned. Only old or new drawing,
         * including tiles changed since this page was drawn, can differ. */
        if((unsigned)old_y>=200 || db<=-cols || db>=oldcols){
            for(b=0;b<cols;b++)mirror[address+b]=~canvas[y][b];
            compare_range(address,y,0,cols);
            continue;
        }
        begin=MAX(0,-db);end=MIN(cols,oldcols-db);
        mask=live_dirty[y] | translated_damage(old[old_y],db);
        if(y<live_hud_lines)mask=2047;          /* the bar, over what was the level */
        for(b=0;b<begin;b++)mirror[address+b]=~canvas[y][b];
        for(b=end;b<cols;b++)mirror[address+b]=~canvas[y][b];
        if(begin)compare_range(address,y,0,begin);
        if(mask)compare_damage(address,y,mask,begin,end);
        if(end<cols)compare_range(address,y,end,cols);
    }


    prof_mark(PROF_CELLS);
    prof_mark(PROF_CONVERT);
    memcpy(old,live_dirty,sizeof live_dirty);
    for(y=0;y<live_hud_lines;y++)old[y]=2047;
    page_hud[back_page]=live_hud_serial;
    pg->camx=gfx_camx;pg->camy=gfx_camy;pg->origin=origin;page_valid[back_page]=1;
    if (record_display) {
        display_sample[0]=0;
        for (plane=0; plane<4; plane++)
            display_sample[0] += reset ? cols*200 : tails[plane]-changes[plane];
        display_sample[1]=reset | (pan_changed<<1) | (back_page<<2) | (pages<<4);
    }
    if(plat_vsync && plat_clock()-flip_clock[pages-2]<FRAME_CLOCKS)wait_retrace_start();
    prof_mark(PROF_WAIT);
    if (record_display) copy_start=plat_clock();
    outp(SC_INDEX,2);
    for(plane=0;plane<4;plane++){
        outp(SC_INDEX+1,1<<plane);
        if(!reset)send_plane(changes[plane],tails[plane]-changes[plane]);
        else for(y=0,address=origin;y<200;y++,address+=STRIDE){
            initial_line((unsigned char *)canvas[y]+plane,VRAM+address,20);
            if(cols==41)VRAM[address+40]=(unsigned char)(canvas[y][40]>>(8*plane));
        }
    }
    outp(SC_INDEX+1,15);
    if (record_display) flip_start=plat_clock();
    set_start(origin);
    if (pan_changed) {
        if (record_display) pan_start=plat_clock();
        wait_retrace_start();
        set_pan(pan);
        shown_pan=pan;
    }
    flip_clock[1]=flip_clock[0];flip_clock[0]=plat_clock();
    if (record_display) {
        display_sample[2]=flip_start-copy_start;
        display_sample[3]=pan_changed ? flip_clock[0]-pan_start : 0;
    }
    prof_mark(PROF_SEND);
    pg->frame=-1;
    if(verify){
        static unsigned char from_card[SCREEN_W*SCREEN_H];
        live_unpack(gfx_fb);read_page(pg,from_card);
        if(memcmp(gfx_fb,from_card,sizeof from_card))plat_screen_failures++;
    }
    back_page=(back_page+1)%pages;return 1;
}



int live_available(void){return scrolling && !plat_full;}
void live_invalidate_pages(void){memset(page_valid,0,sizeof page_valid);}
