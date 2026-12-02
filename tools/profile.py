#!/usr/bin/env python3
"""Where the time goes: a /PROFILE file (see src/plat_dos.c) read against the link map.

    tools/profile.py build/BLUEPRT.MAP PROF.BIN [how many functions to list]

The game counted, a thousand times a second, the instruction the timer interrupted, in
buckets of 16 bytes round plat_init. The map (linked with "option statics", so static
functions are in it too) says where each function starts; a bucket counts for the last
function that starts at or before it.
"""
import re
import struct
import sys
from bisect import bisect_right


def read_map(path):
    syms = []
    for line in open(path, errors="replace"):
        m = re.match(r"0001:([0-9a-f]{8})[s*+]*\s+(\S+)", line)
        if m:
            syms.append((int(m.group(1), 16), m.group(2).rstrip("_")))
    syms.sort()
    return syms


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    syms = read_map(sys.argv[1])
    data = open(sys.argv[2], "rb").read()
    magic, plat_init, shift, span, misses = struct.unpack_from("<5I", data)
    if magic != 0x52504250:
        sys.exit("%s isn't a /PROFILE file" % sys.argv[2])
    counts = struct.unpack_from("<%dI" % (span >> shift), data, 20)
    base = plat_init - dict((n, a) for a, n in syms)["plat_init"]  # where the code was
    starts = [a for a, n in syms]
    per = {}
    for i, c in enumerate(counts):
        if c:
            at = plat_init - span // 2 + (i << shift) - base
            k = bisect_right(starts, at) - 1
            name = syms[k][1] if k >= 0 else "?"
            per[name] = per.get(name, 0) + c
    total = sum(per.values()) + misses
    top = int(sys.argv[3]) if len(sys.argv) > 3 else 30
    print("%d samples; %.1f%% outside the game (the BIOS, DOS or the extender)"
          % (total, 100.0 * misses / max(total, 1)))
    for name, c in sorted(per.items(), key=lambda kv: -kv[1])[:top]:
        print("%6.1f%%  %6d  %s" % (100.0 * c / total, c, name))


main()
