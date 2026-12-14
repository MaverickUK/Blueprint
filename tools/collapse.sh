#!/usr/bin/env bash
# How much of a level can come down at once (tools/collapse.c): every timber prop, or those
# in a box of tiles, lit or blasted at once, the level run for 30 seconds (or as many as
# given), and the tiles that fall counted each second, with the particles and gibs.
#
#   tools/collapse.sh PACK2/LEVEL4 lit
#   tools/collapse.sh PACK2/LEVEL4 blast 90 30 110 40       just the props in that box
#   tools/collapse.sh PACK2/LEVEL4 lit 60 build/after.txt   then the level as it's left
#
# Built with the host's C compiler from the game's own sources, like make host.
set -euo pipefail
cd "$(dirname "$0")/.."
CC=${CC:-gcc}
[ $# -ge 2 ] || { sed -n '2,9p' "$0"; exit 2; }
mkdir -p build/host
src=$(ls src/*.c | grep -v -e plat_dos.c -e main.c)
$CC -std=c99 -O2 -w -Isrc -o build/host/collapse tools/collapse.c $src
rm -rf build/LEVELS && cp -R levels build/LEVELS     # the levels, as the game finds them
level=$1
shift
map=()
args=("$@")
if [ ${#args[@]} -gt 0 ] && [[ ${args[-1]} == *.txt ]]; then   # a map: given from the repo root
    map=("$(pwd)/${args[-1]}")
    unset 'args[-1]'
fi
(cd build && host/collapse "LEVELS/$level.TXT" "${args[@]}" "${map[@]}")
