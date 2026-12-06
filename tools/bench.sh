#!/usr/bin/env bash
# The frame rate (BLUEPRT /BENCH) in DOSBox-X with no window, at the speeds of a few real CPUs,
# and the milliseconds a frame each part of it takes (the PROF_ sections in src/plat.h).
# Every tick is drawn, so the fps is the most the machine can draw; the game itself always
# runs at 70 ticks a second. Run it before and after a change meant to make things faster.
#
#   tools/bench.sh               386DX-33, 486DX-33 and 486DX2-66
#   tools/bench.sh 386           one of them: 386, 486 or 486dx2
#   BENCH_ARGS=/FULL tools/bench.sh   with more arguments: /FULL sends every frame whole
#
# The cycles are DOSBox-X's own "emulate CPU speed" settings. DOSBox doesn't slow down video
# memory the way a real 8- or 16-bit EGA card on the ISA bus would, so real hardware will
# spend longer "to the screen". Compare runs with each other, not with a stopwatch.
set -euo pipefail
cd "$(dirname "$0")/.."
hostpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
source tools/dosbox.sh
[ -f build/BLUEPRT.EXE ] || { echo "Build first: make" >&2; exit 1; }

bench() { # name cputype cycles
    local work
    work=$(mktemp -d)
    cp build/BLUEPRT.EXE "$work/"
    cp -R levels "$work/LEVELS"
    cat > "$work/bench.conf" <<CONF
[sdl]
output=surface
[dosbox]
machine=ega
memsize=16
quit warning=false
[cpu]
core=normal
cputype=$2
cycles=fixed $3
[autoexec]
mount c "$(hostpath "$work")"
c:
BLUEPRT /BENCH ${BENCH_ARGS:-} > BENCH.TXT
exit
CONF
    dosbox_run "$work/bench.conf" 300
    echo "== $1 (cycles $3)"
    tr -d '\r' < "$work/BENCH.TXT"
    rm -rf "$work"
}

case "${1:-all}" in
    386)    bench "386DX-33" 386 6075 ;;
    486)    bench "486DX-33" 486 12019 ;;
    486dx2) bench "486DX2-66" 486 23880 ;;
    all)    bench "386DX-33" 386 6075; bench "486DX-33" 486 12019; bench "486DX2-66" 486 23880 ;;
    *)      echo "386, 486 or 486dx2" >&2; exit 1 ;;
esac
