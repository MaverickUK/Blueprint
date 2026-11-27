#!/usr/bin/env bash
# Builds the game for this machine (build/host/blueprt), with the host's own C compiler and
# plat_host.c in place of plat_dos.c. It has no screen or input: it's for running the
# scripted scenes (/DEMO=n /DUMP=file) fast, and the compiler's warnings are a second opinion.
set -euo pipefail
cd "$(dirname "$0")/.."
CC=${CC:-gcc}
mkdir -p build/host
src=$(ls src/*.c | grep -v plat_dos.c)
$CC -std=c99 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -o build/host/blueprt $src
echo build/host/blueprt
