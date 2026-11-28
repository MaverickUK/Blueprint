#!/usr/bin/env bash
# Videos of the levels' tours (tools/tours/LEVELn.TXT), from the host build, in build/video/.
#
#   tools/video.sh        every level with a tour
#   tools/video.sh 3      just level 3
set -euo pipefail
cd "$(dirname "$0")/.."
PYTHON=${PYTHON:-$(python3 -c "" 2>/dev/null && echo python3 || echo python)}
command -v ffmpeg >/dev/null || { echo "Needs ffmpeg" >&2; exit 1; }
tools/host.sh > /dev/null
cp levels/*.TXT build/
mkdir -p build/video
if [ -n "${1:-}" ]; then tours=(tools/tours/LEVEL$1.TXT); else tours=(tools/tours/LEVEL*.TXT); fi
for tour in "${tours[@]}"; do
    name=$(basename "$tour" .TXT)
    (cd build && host/blueprt -LEVEL=$name.TXT -TOUR=../$tour -RECORD=host/rec.bin > /dev/null)
    "$PYTHON" tools/raw2mp4.py build/host/rec.bin "build/video/$name.mp4"
    rm -f build/host/rec.bin
    echo "build/video/$name.mp4"
done
