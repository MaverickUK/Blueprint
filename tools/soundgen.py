#!/usr/bin/env python3
"""Makes data/SOUNDS.DAT: every sound the game plays, for both devices.

    tools/soundgen.py [out]

The game does no floating point, so its sounds are made here, once: for the PC speaker a
timer divisor for each 70 Hz tick (0 for silence), for the Sound Blaster 8-bit samples at
11,025 a second, built from noise, tones, envelopes and filters. The recipes are the ones
on the sound sheet (docs/roadmap.md, 6). The order of SOUNDS must match the SND_ enum in
src/sound.h; the game checks the names as it loads them.

The file, little-endian: "BPSND1", a u16 count, then for each sound: its name (16 bytes,
zero-padded), priority (u8), gap (u8: ticks before it can play again), ticks (u16), that many
u16 divisors, samples (u32), and that many u8 samples (128 is silence).
"""
import math
import struct
import sys

TICK, PIT, RATE = 70, 1193182, 11025


def rng(seed):
    s = seed or 1
    def r():
        nonlocal s
        s = (s * 1103515245 + 12345) & 0x7fffffff
        return s / 0x7fffffff
    return r


# ---- The PC speaker: a pitch (Hz) a tick ----
def sweep(f0, f1, n, curve=1.0):
    return [f0 * (f1 / f0) ** ((i / max(1, n - 1)) ** curve) for i in range(n)]
def hold(f, n): return [f] * n
def rest(n): return [0] * n
def noise(n, lo, hi, r, fall=0.0):
    return [(lo + (hi - lo) * r()) * (1 - fall * i / n) for i in range(n)]
def notes(fs, length, gap=0): return [x for f in fs for x in [f] * length + [0] * gap]
def wobble(f, depth, n, rate): return [f + depth * math.sin(i * rate) for i in range(n)]


# ---- The Sound Blaster: samples, -1 to 1 while being made ----
def env(t, att, dec): return t / att if t < att else math.exp(-(t - att) / dec)

def add_noise(a, at, dur, amp, att, dec, lp, r, mod=None):
    s0, n, y = round(at * RATE), round(dur * RATE), 0.0
    for i in range(n):
        if s0 + i >= len(a): break
        t = i / RATE
        k = lp[0] + (lp[1] - lp[0]) * i / n
        y += k * ((r() * 2 - 1) - y)
        a[s0 + i] += y * math.sqrt((2 - k) / k) * 0.55 * amp * env(t, att, dec) * (mod(t) if mod else 1)

def add_tone(a, at, dur, f, amp, att, dec, wave='sine', vib=None, mod=None):
    s0, n, ph = round(at * RATE), round(dur * RATE), 0.0
    for i in range(n):
        if s0 + i >= len(a): break
        t = i / RATE
        fr = f[0] * (f[1] / f[0]) ** (i / n) * (1 + vib(t) if vib else 1)
        ph += fr / RATE
        ph -= math.floor(ph)
        if wave == 'sine': v = math.sin(2 * math.pi * ph)
        elif wave == 'square': v = 1 if ph < 0.5 else -1
        elif wave == 'saw': v = 2 * ph - 1
        else: v = 4 * ph - 1 if ph < 0.5 else 3 - 4 * ph
        a[s0 + i] += v * amp * env(t, att, dec) * (mod(t) if mod else 1)

def blaster(sec, seed, build):
    a = [0.0] * round(sec * RATE)
    build(a, rng(seed))
    return bytes(max(0, min(255, round(max(-1, min(1, v)) * 127) + 128)) for v in a)

def shot(a, r, at, amp, bright):
    add_noise(a, at, 0.14, amp, 0.002, 0.035, (bright, 0.08), r)
    add_tone(a, at, 0.06, (1100, 260), amp * 0.35, 0.001, 0.02, 'square')
def thud(a, r, at, amp, f=90):
    add_tone(a, at, 0.3, (f, f * 0.45), amp, 0.003, 0.08)
    add_noise(a, at, 0.18, amp * 0.6, 0.002, 0.05, (0.25, 0.05), r)
def boom(a, r, at, length, amp):
    add_noise(a, at, length, amp, 0.004, length * 0.3, (0.7, 0.03), r)
    add_tone(a, at, length * 0.8, (70, 28), amp * 0.8, 0.01, length * 0.3)


def b_shotgun(a, r):
    add_noise(a, 0, 0.45, 1, 0.002, 0.09, (0.55, 0.03), r)
    add_tone(a, 0, 0.3, (130, 45), 0.7, 0.002, 0.08)
def b_rocket(a, r):
    add_noise(a, 0, 0.75, 0.9, 0.05, 0.25, (0.06, 0.45), r)
    add_tone(a, 0, 0.5, (140, 420), 0.25, 0.02, 0.2, 'saw')
def b_steel(a, r):
    add_noise(a, 0, 0.02, 0.6, 0.001, 0.005, (0.9, 0.9), r)
    add_tone(a, 0, 0.38, (2450, 2440), 0.35, 0.001, 0.09)
    add_tone(a, 0, 0.3, (3710, 3700), 0.2, 0.001, 0.06)
def b_stone(a, r):
    add_noise(a, 0, 0.12, 0.85, 0.001, 0.025, (0.45, 0.2), r)
    for i in range(4):
        add_noise(a, 0.03 + i * 0.035 + r() * 0.02, 0.02, 0.3, 0.001, 0.006, (0.7, 0.7), r)
def b_wood(a, r):
    add_tone(a, 0, 0.15, (210, 120), 0.6, 0.001, 0.04, 'tri')
    add_noise(a, 0, 0.06, 0.5, 0.001, 0.015, (0.3, 0.12), r)
def b_glass(a, r):
    add_noise(a, 0, 0.12, 0.8, 0.001, 0.03, (0.95, 0.8), r)
    for _ in range(16):
        add_tone(a, 0.02 + r() * 0.6, 0.05, (3000 + r() * 3000, 2900 + r() * 3000), 0.22, 0.001, 0.012)
def b_gas(a, r):
    add_noise(a, 0, 0.16, 0.7, 0.12, 0.05, (0.03, 0.5), r)
    boom(a, r, 0.13, 1.1, 0.9)
def b_collapse(a, r):
    for i, t in enumerate([0, 0.16, 0.27, 0.45, 0.62, 0.8]):
        thud(a, r, t, 0.75 - i * 0.07, 70 + r() * 40)
    add_noise(a, 0.05, 1.3, 0.4, 0.05, 0.4, (0.3, 0.05), r)
def b_door(a, r):
    add_noise(a, 0, 0.3, 0.85, 0.002, 0.07, (0.55, 0.1), r)
    for t in (0.05, 0.14, 0.22):
        add_tone(a, t, 0.12, (200, 110), 0.4, 0.001, 0.03, 'tri')
def b_hurt(a, r):
    add_tone(a, 0, 0.18, (520, 200), 0.4, 0.002, 0.06, 'square')
    add_noise(a, 0, 0.1, 0.4, 0.001, 0.03, (0.3, 0.1), r)
def b_death(a, r):
    add_tone(a, 0, 1.1, (700, 55), 0.45, 0.01, 0.5, 'square')
    add_noise(a, 0.05, 1.2, 0.35, 0.05, 0.4, (0.2, 0.02), r)
def b_pk_weapon(a, r):
    for f, t in ((660, 0), (880, 0.05), (1320, 0.1)):
        add_tone(a, t, 0.15, (f, f), 0.3, 0.002, 0.06, 'square')
    add_noise(a, 0, 0.05, 0.35, 0.001, 0.01, (0.6, 0.4), r)
def b_pk_health(a, r):
    for i, f in enumerate((523, 659, 784, 1047)):
        add_tone(a, i * 0.06, 0.2, (f, f), 0.28, 0.002, 0.08, 'tri')
def b_pk_shield(a, r):
    add_tone(a, 0, 0.35, (380, 1600), 0.3, 0.01, 0.2, 'tri', vib=lambda t: 0.03 * math.sin(t * 200))
    add_tone(a, 0.02, 0.33, (760, 3200), 0.12, 0.01, 0.18)
def b_step(a, r):
    add_tone(a, 0, 0.45, (62, 34), 1, 0.004, 0.12)
    add_noise(a, 0, 0.2, 0.4, 0.002, 0.05, (0.12, 0.03), r)
    add_tone(a, 0.01, 0.08, (920, 900), 0.18, 0.001, 0.02, 'square')
def b_mortar(a, r):
    thud(a, r, 0, 0.8, 120)
    add_noise(a, 0.06, 0.45, 0.4, 0.02, 0.12, (0.4, 0.1), r)
def b_vent(a, r):
    thud(a, r, 0, 0.4, 200)
    add_noise(a, 0.04, 1.0, 0.55, 0.04, 0.45, (0.75, 0.55), r)
def b_approved(a, r):
    for i, f in enumerate((523, 659, 784)):
        add_tone(a, i * 0.1, 0.18, (f, f), 0.28, 0.003, 0.08, 'square')
    add_tone(a, 0.3, 0.6, (1047, 1047), 0.28, 0.003, 0.25, 'square')
    add_tone(a, 0.3, 0.6, (523, 523), 0.18, 0.003, 0.25, 'tri')
    thud(a, r, 1.15, 0.9, 110)
    add_noise(a, 1.15, 0.12, 0.5, 0.001, 0.03, (0.5, 0.3), r)
def b_laser(a, r):
    add_tone(a, 0, 1, (180, 180), 0.35, 0.01, 3, 'saw', mod=lambda t: 0.8 + 0.2 * math.sin(t * 113))
    add_tone(a, 0, 1, (2200, 2200), 0.12, 0.01, 3, 'sine', vib=lambda t: 0.04 * math.sin(t * 31))
    add_noise(a, 0, 1, 0.12, 0.01, 3, (0.5, 0.4), r)
def b_tnt(a, r):                       # a fuse lit: a strike, then its hiss, and the throw
    add_noise(a, 0, 0.06, 0.6, 0.002, 0.03, (0.7, 0.6), r)
    add_noise(a, 0.04, 0.7, 0.25, 0.02, 0.5, (0.85, 0.75), r, mod=lambda t: 0.7 + 0.3 * math.sin(t * 90))
    thud(a, r, 0, 0.3, 140)
def b_rejected(a, r):
    for i, f in enumerate((392, 370, 349)):
        add_tone(a, i * 0.16, 0.15, (f, f), 0.3, 0.003, 0.1, 'saw')
    add_tone(a, 0.48, 0.8, (330, 315), 0.3, 0.003, 0.4, 'saw')
    thud(a, r, 0.5, 0.6, 90)

# name, priority, gap (ticks before the same sound again), speaker script, Blaster samples.
# In the game a machine gun shot is one shot (the sheet's burst is eight), a grenade is its
# launch, and the flamer and jetpack are held: their gap stops them starting over each tick.
SOUNDS = [
    ('pistol', 3, 0, lambda r: sweep(1800, 420, 5), lambda: blaster(0.2, 1, lambda a, r: shot(a, r, 0, 0.9, 0.6))),
    ('shotgun', 5, 0, lambda r: noise(9, 150, 1400, r, 0.7) + sweep(300, 70, 8), lambda: blaster(0.5, 2, b_shotgun)),
    ('machine gun', 3, 0, lambda r: sweep(1500, 520, 3), lambda: blaster(0.12, 3, lambda a, r: shot(a, r, 0, 0.75, 0.5))),
    ('rockets', 6, 0, lambda r: sweep(180, 900, 6) + noise(24, 250, 900, r, 0.6), lambda: blaster(0.8, 4, b_rocket)),
    ('flamer', 2, 60, lambda r: noise(70, 90, 380, r),
     lambda: blaster(1.0, 5, lambda a, r: add_noise(a, 0, 1, 0.8, 0.04, 3, (0.18, 0.22), r, mod=lambda t: 0.75 + 0.25 * math.sin(t * 47) * math.sin(t * 13)))),
    ('grenades', 4, 0, lambda r: sweep(520, 200, 4), lambda: blaster(0.3, 6, lambda a, r: thud(a, r, 0, 0.6, 190))),
    ('hit steel', 2, 3, lambda r: hold(2600, 1) + hold(3200, 1) + hold(2600, 2), lambda: blaster(0.4, 7, b_steel)),
    ('hit stone', 2, 3, lambda r: noise(3, 250, 900, r), lambda: blaster(0.25, 8, b_stone)),
    ('hit wood', 2, 3, lambda r: hold(190, 2) + hold(130, 2), lambda: blaster(0.25, 9, b_wood)),
    ('glass', 4, 4, lambda r: [x for _ in range(12) for x in noise(1, 2500, 5500, r) + rest(1 + int(r() * 2))], lambda: blaster(0.8, 10, b_glass)),
    ('hit body', 3, 3, lambda r: sweep(320, 150, 3), lambda: blaster(0.2, 11, lambda a, r: thud(a, r, 0, 0.55, 160))),
    ('explosion', 9, 2, lambda r: noise(52, 40, 650, r, 0.85), lambda: blaster(1.4, 12, lambda a, r: boom(a, r, 0, 1.3, 1.0))),
    ('gas', 9, 4, lambda r: sweep(70, 420, 6) + noise(42, 60, 300, r, 0.8), lambda: blaster(1.3, 13, b_gas)),
    ('canister', 3, 20, lambda r: noise(40, 3000, 6000, r, 0.3), lambda: blaster(0.8, 14, lambda a, r: add_noise(a, 0, 0.8, 0.9, 0.01, 0.4, (0.85, 0.75), r))),
    ('creak', 4, 70, lambda r: [f if i % 7 < 5 else 0 for i, f in enumerate(wobble(95, 30, 60, 0.35))],
     lambda: blaster(1.0, 15, lambda a, r: add_tone(a, 0, 1, (70, 95), 0.5, 0.05, 3, 'saw', vib=lambda t: 0.15 * math.sin(t * 19), mod=lambda t: 1 if math.sin(t * 61) > 0.1 else 0.15))),
    ('collapse', 7, 25, lambda r: noise(8, 60, 320, r, 0.5) + rest(3) + noise(6, 50, 260, r, 0.5) + rest(4) + noise(14, 40, 240, r, 0.9), lambda: blaster(1.4, 16, b_collapse)),
    ('door', 6, 10, lambda r: noise(10, 200, 1200, r) + sweep(400, 90, 7), lambda: blaster(0.6, 17, b_door)),
    ('jetpack', 2, 50, lambda r: noise(50, 55, 150, r),
     lambda: blaster(1.0, 18, lambda a, r: add_noise(a, 0, 1, 0.75, 0.05, 3, (0.1, 0.12), r, mod=lambda t: 0.8 + 0.2 * math.sin(t * 90)))),
    ('hurt', 5, 12, lambda r: sweep(620, 210, 5), lambda: blaster(0.3, 19, b_hurt)),
    ('death', 10, 0, lambda r: sweep(820, 55, 70, 0.6), lambda: blaster(1.3, 20, b_death)),
    ('pickup weapon', 4, 0, lambda r: notes([660, 880], 3) + hold(1320, 4), lambda: blaster(0.35, 21, b_pk_weapon)),
    ('pickup health', 4, 0, lambda r: notes([523, 659, 784, 1047], 3), lambda: blaster(0.45, 22, b_pk_health)),
    ('pickup shield', 4, 0, lambda r: sweep(400, 1700, 12), lambda: blaster(0.45, 23, b_pk_shield)),
    ('walker step', 5, 0, lambda r: sweep(130, 38, 7) + hold(900, 1), lambda: blaster(0.5, 24, b_step)),
    ('walker mortar', 6, 0, lambda r: sweep(160, 60, 4) + rest(3) + hold(80, 2) + noise(8, 600, 1200, r, 0.8), lambda: blaster(0.6, 25, b_mortar)),
    ('walker vent', 4, 30, lambda r: hold(70, 2) + noise(50, 2800, 5500, r, 0.4), lambda: blaster(1.1, 26, b_vent)),
    ('approved', 10, 0, lambda r: notes([523, 659, 784, 1047], 6, 1) + hold(1047, 10) + rest(14) + sweep(150, 45, 5), lambda: blaster(1.6, 27, b_approved)),
    ('rejected', 10, 0, lambda r: notes([392, 370, 349], 9, 2) + hold(330, 24), lambda: blaster(1.4, 28, b_rejected)),
    ('laser', 3, 60, lambda r: [f if i % 3 else f * 1.5 for i, f in enumerate(wobble(1400, 90, 70, 0.7))],
     lambda: blaster(1.0, 29, b_laser)),
    ('tnt', 3, 0, lambda r: noise(3, 3000, 6000, r) + noise(30, 4000, 7000, r, 0.6), lambda: blaster(0.8, 30, b_tnt)),
]


def divisor(f):
    return 0 if f < 20 else max(1, min(65535, round(PIT / f)))


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else 'data/SOUNDS.DAT'
    data = bytearray(b'BPSND1' + struct.pack('<H', len(SOUNDS)))
    for i, (name, prio, gap, spk, sb) in enumerate(SOUNDS):
        ticks = [divisor(f) for f in spk(rng(100 + i))]
        samples = sb()
        data += name.encode().ljust(16, b'\0')[:16]
        data += struct.pack('<BBH', prio, gap, len(ticks)) + struct.pack('<%dH' % len(ticks), *ticks)
        data += struct.pack('<I', len(samples)) + samples
    with open(out, 'wb') as f:
        f.write(data)
    print('%s: %d sounds, %d bytes' % (out, len(SOUNDS), len(data)))


if __name__ == '__main__':
    main()
