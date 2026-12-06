#!/usr/bin/env bash
# Plays the real game loop for a few seconds in DOSBox-X, typing keys into the emulated
# keyboard (Enter on the level register for level 1, then walk right, jump, change weapon,
# the debug line, restart, Esc back to the register and Esc again), and checks that it
# came back to DOS after some seconds of play: the keyboard and timer
# interrupts, which the scripted demos don't use. (If Esc didn't work, it times out.)
#
# The game runs once first, briefly: on Windows, the first run of a freshly built EXE can
# be slow to start while it's scanned, and keys typed before the game is listening are lost.
#
# A failed run is tried again, up to three times. DOSBox-X's autotype types from a thread of
# its own, which calls into the emulated keyboard without a lock (its source says so, in a
# TODO above class Typer). About one run in eight, the two collide and the keyboard is left
# waiting for a transfer that never comes: no key reaches the game again, though the game
# runs on. Traced (keyboard interrupts counted, the PIC and the 8042 read once a second),
# the interrupt controller is clear and the 8042's buffer empty: DOSBox-X has stopped
# sending, not the game receiving. A real fault in the game's keyboard fails every time.
set -euo pipefail
cd "$(dirname "$0")/.."
hostpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
source tools/dosbox.sh
[ -f build/BLUEPRT.EXE ] || { echo "Build first: make" >&2; exit 1; }

attempt() {
work=$(mktemp -d)
cp build/BLUEPRT.EXE build/SOUNDS.DAT "$work/"
cp -R levels "$work/LEVELS"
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
BLUEPRT /DEMO=0 /TICKS=1 > NUL
autotype -w 3 -p 0.3 enter d d d d w 2 3 f1 r a a esc esc
BLUEPRT >> LOG.TXT
echo back in DOS >> LOG.TXT
exit
CONF
dosbox_run "$work/smoke.conf" 90
log=$(tr -d '\r' < "$work/LOG.TXT" 2>/dev/null || true)
echo "$log"
rm -rf "$work"
echo "$log" | grep -q "played for [1-9]" && echo "$log" | grep -q "back in DOS"
}

for try in 1 2 3; do
    if attempt; then
        echo "smoke test passed"
        exit 0
    fi
    [ "$try" -lt 3 ] && echo "no luck (DOSBox-X's autotype stalls about one run in eight); trying again" >&2
done
echo "smoke test FAILED three times" >&2
exit 1
