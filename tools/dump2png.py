#!/usr/bin/env python3
"""Turns a screen dump (BLUEPRT /DUMP=: 320x200 bytes, one EGA colour 0..15 each) into a PNG,
scaled to 640x480 so it looks as it would on a 4:3 monitor. Standard library only.

    dump2png.py FRAME.BIN out.png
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
    if len(pixels) != W * H:
        sys.exit(f"{src}: {len(pixels)} bytes, not {W * H}")
    rows = bytearray()
    for oy in range(OUT_H):
        y = oy * H // OUT_H
        rows.append(0)                          # PNG filter: none
        for ox in range(OUT_W):
            rows.append(pixels[y * W + ox * W // OUT_W] & 15)
    plte = b"".join(bytes(c) for c in PALETTE)
    ihdr = struct.pack(">IIBBBBB", OUT_W, OUT_H, 8, 3, 0, 0, 0)   # 8-bit palette
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"PLTE", plte)
           + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))
    open(dst, "wb").write(png)


if __name__ == "__main__":
    main()
