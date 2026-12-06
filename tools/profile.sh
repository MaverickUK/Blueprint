#!/usr/bin/env bash
# Where the time goes in a benchmark scene, in DOSBox-X: BLUEPRT /BENCH=n /PROFILE (see
# src/plat_dos.c), read against the link map by tools/profile.py.
#
#   tools/profile.sh 6            scene 6 (gas-fire) at 386 speed
#   tools/profile.sh 6 486        ... at 486 speed (386, 486 or 486dx2)
#   tools/profile.sh 6 386 50     ... and list 50 functions, not 30
#
# DOSBox counts instructions, not clocks, so this is where the instructions go; on a real
# PC, run BLUEPRT /BENCH=n /PROFILE=PROF.BIN and read PROF.BIN with tools/profile.py.
set -euo pipefail
cd "$(dirname "$0")/.."
hostpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
source tools/dosbox.sh
PYTHON=${PYTHON:-python3}
[ -f build/BLUEPRT.EXE ] || { echo "Build first: make" >&2; exit 1; }
scene=${1:?which benchmark scene: see BLUEPRT /BENCH}
case "${2:-386}" in
    386)    cpu=386; cycles=6075 ;;
    486)    cpu=486; cycles=12019 ;;
    486dx2) cpu=486; cycles=23880 ;;
    *)      echo "386, 486 or 486dx2" >&2; exit 1 ;;
esac
work=$(mktemp -d)
cp build/BLUEPRT.EXE "$work/"
cp -R levels "$work/LEVELS"
cat > "$work/profile.conf" <<CONF
[sdl]
output=surface
[dosbox]
machine=ega
memsize=16
quit warning=false
[cpu]
core=normal
cputype=$cpu
cycles=fixed $cycles
[autoexec]
mount c "$(hostpath "$work")"
c:
BLUEPRT /BENCH=$scene /PROFILE=PROF.BIN > OUT.TXT
exit
CONF
dosbox_run "$work/profile.conf" 600
"$PYTHON" tools/profile.py build/BLUEPRT.MAP "$work/PROF.BIN" "${3:-30}"
rm -rf "$work"
