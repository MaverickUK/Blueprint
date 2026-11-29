#!/usr/bin/env bash
# Plays the real game loop for a few seconds in DOSBox-X, typing keys into the emulated
# keyboard (Enter on the level register for level 1, then walk right, jump, change weapon,
# the debug line, restart, Esc back to the register and Esc again), and checks that it
# came back to DOS after some seconds of play: the keyboard and timer
# interrupts, which the scripted demos don't use. (If Esc didn't work, it times out.)
#
# The game runs once first, briefly: on Windows, the first run of a freshly built EXE can
# be slow to start while it's scanned, and keys typed before the game is listening are lost.
set -euo pipefail
cd "$(dirname "$0")/.."
hostpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
source tools/dosbox.sh
[ -f build/BLUEPRT.EXE ] || { echo "Build first: make" >&2; exit 1; }

work=$(mktemp -d)
cp build/BLUEPRT.EXE build/DOS32A.EXE build/SOUNDS.DAT levels/*.TXT "$work/"
cat > "$work/smoke.conf" <<CONF
[sdl]
output=surface
[dosbox]
machine=ega
memsize=16
quit warning=false
[cpu]
cputype=486
cycles=fixed 23880
[autoexec]
mount c "$(hostpath "$work")"
c:
echo started > LOG.TXT
DOS32A BLUEPRT /DEMO=0 /TICKS=1 > NUL
autotype -w 3 -p 0.3 enter d d d d w 2 3 f1 r a a esc esc
DOS32A BLUEPRT >> LOG.TXT
echo back in DOS >> LOG.TXT
exit
CONF
dosbox_run "$work/smoke.conf" 90
log=$(tr -d '\r' < "$work/LOG.TXT" 2>/dev/null || true)
echo "$log"
rm -rf "$work"
if echo "$log" | grep -q "played for [1-9]" && echo "$log" | grep -q "back in DOS"; then
    echo "smoke test passed"
else
    echo "smoke test FAILED" >&2
    exit 1
fi
