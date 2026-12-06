#!/usr/bin/env bash
# Videos of the levels' tours (tools/tours/PACK/LEVELn.TXT, each the tour of
# levels/PACK/LEVELn.TXT), from the host build, in build/video/, with the Sound Blaster's
# sound (recorded by the host build: BP_WAV in plat_host.c).
#
#   tools/video.sh               every level with a tour
#   tools/video.sh TRAIN/LEVEL3  just that one
set -euo pipefail
cd "$(dirname "$0")/.."
PYTHON=${PYTHON:-$(python3 -c "" 2>/dev/null && echo python3 || echo python)}
command -v ffmpeg >/dev/null || { echo "Needs ffmpeg" >&2; exit 1; }
tools/host.sh > /dev/null
rm -rf build/LEVELS && cp -R levels build/LEVELS && cp data/SOUNDS.DAT build/
mkdir -p build/video
if [ -n "${1:-}" ]; then tours=(tools/tours/$1.TXT); else tours=(tools/tours/SCENES.TXT tools/tours/*/LEVEL*.TXT); fi
for tour in "${tours[@]}"; do
    level=${tour#tools/tours/}                  # PACK1/LEVEL3.TXT
    name=$(echo "${level%.TXT}" | tr / -)       # PACK1-LEVEL3
    (cd build && BP_WAV=host/rec.wav host/blueprt -LEVEL=LEVELS/$level -TOUR=../$tour -RECORD=host/rec.bin > /dev/null)
    "$PYTHON" tools/raw2mp4.py build/host/rec.bin "build/video/$name.mp4" build/host/rec.wav
    rm -f build/host/rec.bin build/host/rec.wav
    echo "build/video/$name.mp4"
done
