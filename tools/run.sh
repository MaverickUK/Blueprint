#!/usr/bin/env bash
# Plays Blueprint in a DOSBox-X window on an emulated EGA, at the speed of a real CPU.
#
#   tools/run.sh             a 486DX2-66
#   tools/run.sh 386         a 386DX-33      (also: 486 for a 486DX-33, fast for flat out)
#   tools/run.sh 486dx2 LEVELS/PACK1/LEVEL1.TXT   straight into a level (otherwise: the register)
#
# Click in the window to give it the mouse (Ctrl+F10 to let go). A/D or the arrows walk,
# W, Up or Space jump, the mouse aims and its left button (or Ctrl) fires, 1-6 change
# weapon (or the mouse wheel), R restarts the level, F1 shows the frame rate, Esc quits.
set -euo pipefail
cd "$(dirname "$0")/.."
hostpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
source tools/dosbox.sh
[ -f build/BLUEPRT.EXE ] || { echo "Build first: make" >&2; exit 1; }

case "${1:-486dx2}" in
    386)    cpu=386; cycles="fixed 6075" ;;
    486)    cpu=486; cycles="fixed 12019" ;;
    486dx2) cpu=486; cycles="fixed 23880" ;;
    fast)   cpu=pentium; cycles=max ;;
    *)      echo "386, 486, 486dx2 or fast" >&2; exit 1 ;;
esac

work=$(mktemp -d)
cp build/BLUEPRT.EXE build/SOUNDS.DAT "$work/"
cp -R levels "$work/LEVELS"
level=${2:+/LEVEL=$2}
cat > "$work/run.conf" <<CONF
[sdl]
autolock=true
# the wheel to the mouse driver (weapons), not turned into arrow keys (jump and duck)
mouse_wheel_key=0
[dosbox]
machine=ega
memsize=16
quit warning=false
[render]
aspect=true
scaler=normal3x
[cpu]
cputype=$cpu
cycles=$cycles
[sblaster]
sbtype=sb16
sbbase=220
irq=7
dma=1
hdma=5
[speaker]
pcspeaker=true
[autoexec]
mount c "$(hostpath "$work")"
c:
BLUEPRT $level
exit
CONF
"$DOSBOX" -conf "$(hostpath "$work/run.conf")"
rm -rf "$work"
