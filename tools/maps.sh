#!/usr/bin/env bash
# A picture of every level on the register, whole, as it starts: docs/img/maps/LEVELn.png,
# shown on docs/maps.md. From the host build (BLUEPRT /MAP=), so no emulator is needed.
#
#   tools/maps.sh            every level
#   tools/maps.sh 9          just LEVEL9.TXT
set -euo pipefail
cd "$(dirname "$0")/.."
PYTHON=${PYTHON:-$(python3 -c "" 2>/dev/null && echo python3 || echo python)}
OUT=docs/img/maps
mkdir -p "$OUT"
tools/host.sh > /dev/null
if [ -n "${1:-}" ]; then levels=(levels/LEVEL$1.TXT); else levels=(levels/LEVEL*.TXT); fi
for level in "${levels[@]}"; do
    name=$(basename "$level" .TXT)
    build/host/blueprt -LEVEL="$level" -MAP=build/host/map.bin
    "$PYTHON" tools/dump2png.py build/host/map.bin "$OUT/$name.png"
    echo "$OUT/$name.png"
done
