#!/usr/bin/env python3
"""Turns a recording (BLUEPRT /RECORD=: 320x200 bytes a frame, one EGA colour each, 35 frames
a second) into an MP4 through ffmpeg, scaled to 1280x960, as it would look on a 4:3 monitor.

    raw2mp4.py REC.BIN out.mp4
"""
import subprocess
import sys

PALETTE = [
    (0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170),
    (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
    (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255),
    (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255),
]
FRAME = 320 * 200


def table(channel):
    return bytes(PALETTE[i & 15][channel] for i in range(256))


def main():
    src, dst = sys.argv[1], sys.argv[2]
    r, g, b = table(0), table(1), table(2)
    ff = subprocess.Popen(
        ["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "gbrp",
         "-s", "320x200", "-r", "35", "-i", "-",
         "-vf", "scale=1280:800:flags=neighbor,scale=1280:960:flags=bicubic",
         "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "18", dst],
        stdin=subprocess.PIPE)
    with open(src, "rb") as f:
        while True:
            frame = f.read(FRAME)
            if len(frame) < FRAME:
                break
            ff.stdin.write(frame.translate(g) + frame.translate(b) + frame.translate(r))
    ff.stdin.close()
    sys.exit(ff.wait())


if __name__ == "__main__":
    main()
