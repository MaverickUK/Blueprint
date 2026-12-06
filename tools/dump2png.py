#!/usr/bin/env python3
"""Turns a screen dump (BLUEPRT /DUMP=: 320x200 bytes, one EGA colour 0..15 each) into a PNG,
scaled to 640x480 so it looks as it would on a 4:3 monitor. Standard library only.

    dump2png.py FRAME.BIN out.png

It also reads a level's map (BLUEPRT /MAP=: "BPMP", the width and height in pixels, 16 bits
each, low byte first, then a byte a pixel), scaled the same way as a frame.
"""
import struct
import sys
import zlib

# The EGA's default 16 colours (the same as CGA's).
PALETTE = [
    (0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170),
    (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
    (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255),
    (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255),
]
W, H, OUT_W, OUT_H = 320, 200, 640, 480


def chunk(kind, data):
    body = kind + data
    return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    pixels = open(src, "rb").read()
    w, h = W, H
    if pixels[:4] == b"BPMP":                   # a level's map (BLUEPRT /MAP=)
        w, h = struct.unpack("<HH", pixels[4:8])
        pixels = pixels[8:]
    if len(pixels) != w * h:
        sys.exit(f"{src}: {len(pixels)} bytes, not {w * h}")
    write_png(dst, pixels, w, h, w * OUT_W // W, h * OUT_H // H)


def write_png(dst, pixels, w, h, out_w, out_h):
    rows = bytearray()
    for oy in range(out_h):
        y = oy * h // out_h
        rows.append(0)                          # PNG filter: none
        row = y * w
        for ox in range(out_w):
            rows.append(pixels[row + ox * w // out_w] & 15)
    plte = b"".join(bytes(c) for c in PALETTE)
    ihdr = struct.pack(">IIBBBBB", out_w, out_h, 8, 3, 0, 0, 0)   # 8-bit palette
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"PLTE", plte)
           + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))
    open(dst, "wb").write(png)


if __name__ == "__main__":
    main()
