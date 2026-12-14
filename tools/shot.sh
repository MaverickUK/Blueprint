#!/usr/bin/env bash
# Screenshots of the scripted demo scenes as PNGs in build/shots/: demoN-name.png.
#
#   tools/shot.sh            every scene, from the host build (fast: no emulator)
#   tools/shot.sh 4          just scene 4
#   tools/shot.sh --dos      every scene through DOSBox-X: read back from the EGA's memory,
#   tools/shot.sh --dos 4    so it checks the real video path too
set -euo pipefail
cd "$(dirname "$0")/.."
hostpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
PYTHON=${PYTHON:-$(python3 -c "" 2>/dev/null && echo python3 || echo python)}
source tools/dosbox.sh

dos=0
if [ "${1:-}" = --dos ]; then dos=1; shift; fi
OUT=build/shots
mkdir -p "$OUT"
names=(start shotgun rocket rocket-after flamer gas gas-fire door door-after rocket-jump collapse collapse-after grenade grenade-after title jetpack skid landing span office office-inside window furniture partition facade shield
       jumbo jumbo-cabin yacht yacht-salon rig rig-deck walker factory factory-boiler shield-jump climb fortress trooper
       laser-cut laser-mirrors laser-mirrors-after laser-glass laser-bank laser-vault laser-tower
       tnt-throw tnt-wall tnt-chain tnt-chimney
       water-dive water-hut water-flush water-flush-after water-dam
       acid-wall acid-moat acid-deck acid-house
       control-lever control-plate control-lift control-boiler control-vat
       pc-acid pc-power loft-signal loft-tank loft-fire
       gh-heater gh-butt gh-weedkiller gh-grill
       mine-firedamp mine-pump mine-fall station-window station-airlock station-purge)
scenes=${1:-$(seq 0 $((${#names[@]} - 1)))}

if [ $dos = 0 ]; then
    tools/host.sh > /dev/null
    rm -rf build/LEVELS && cp -R levels build/LEVELS     # the levels, as the game finds them
    for n in $scenes; do
        out="$OUT/demo$n-${names[$n]}.png"
        (cd build && host/blueprt -DEMO=$n -DUMP=host/frame.bin)
        "$PYTHON" tools/dump2png.py build/host/frame.bin "$out"
        echo "$out"
    done
    if [ -z "${1:-}" ]; then                # and the level register
        (cd build && host/blueprt -MENU -DUMP=host/frame.bin)
        "$PYTHON" tools/dump2png.py build/host/frame.bin "$OUT/menu.png"
        echo "$OUT/menu.png"
        (cd build && host/blueprt -MENU=SETTINGS -DUMP=host/frame.bin)
        "$PYTHON" tools/dump2png.py build/host/frame.bin "$OUT/settings.png"
        echo "$OUT/settings.png"
    fi
    exit 0
fi

[ -f build/BLUEPRT.EXE ] || { echo "Build first: make" >&2; exit 1; }
work=$(mktemp -d)
cp build/BLUEPRT.EXE "$work/"
cp -R levels "$work/LEVELS"
{
    echo "@echo off"
    for n in $scenes; do echo "BLUEPRT /DEMO=$n /DUMP=D$n.BIN ${SHOT_ARGS:-}"; done
} > "$work/SHOTS.BAT"
cat > "$work/shot.conf" <<CONF
[sdl]
output=surface
[dosbox]
machine=ega
memsize=16
quit warning=false
[cpu]
core=dynamic
cputype=pentium
cycles=max
[autoexec]
mount c "$(hostpath "$work")"
c:
call SHOTS.BAT > LOG.TXT
exit
CONF
dosbox_run "$work/shot.conf" 240
for n in $scenes; do
    if [ ! -f "$work/D$n.BIN" ]; then
        echo "no dump for scene $n; see $work/LOG.TXT" >&2
        cat "$work/LOG.TXT" >&2 || true
        exit 1
    fi
    out="$OUT/dos$n-${names[$n]}.png"
    "$PYTHON" tools/dump2png.py "$(hostpath "$work/D$n.BIN")" "$out"
    echo "$out"
done
rm -rf "$work"
