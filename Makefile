# Builds build/BLUEPRT.EXE with Open Watcom v2: a 32-bit protected-mode DOS program for a 386
# or later with an EGA or VGA, run by the DOS/32A extender (build/DOS32A.EXE).
#
#   make            the program (on Windows: mingw32-make)
#   make host       the same game built for this machine, for scripted screenshots
#   make shots      screenshots of every demo scene, from the host build
#   make dosshots   the same, through DOSBox-X: what the EGA really shows
#   make bench      the frame rate at 386 and 486 speeds, in DOSBox-X
#   make clean
#
# WATCOM is where Open Watcom v2 is unpacked (default ~/opt/openwatcom).

WATCOM ?= $(HOME)/opt/openwatcom
UNAME_S := $(shell uname -s)
UNAME_M := $(shell uname -m)
ifeq ($(UNAME_S),Darwin)
  OWBIN ?= $(WATCOM)/$(if $(filter arm64,$(UNAME_M)),armo64,bino64)
else ifeq ($(OS),Windows_NT)
  # Windows (Git Bash and mingw32-make): HOME may come with backslashes, which sh would eat
  WATCOM := $(subst \,/,$(WATCOM))
  OWBIN ?= $(WATCOM)/binnt64
else
  OWBIN ?= $(WATCOM)/$(if $(filter aarch64 arm64,$(UNAME_M)),arml64,binl64)
endif
export WATCOM
export PATH := $(OWBIN):$(PATH)
export INCLUDE := $(WATCOM)/h

# -bt=dos: DOS target; -mf: flat model (the default for 386: one 32-bit address space);
# -3r: 386 instructions, arguments in registers; -ox: optimise; -s: no stack checks (they
# don't belong in interrupt handlers); -w4: all warnings; -zq: quiet.
CFLAGS = -bt=dos -mf -3r -ox -s -w4 -zq

SRC = main.c common.c gfx.c world.c particle.c gib.c fx.c body.c weapon.c prop.c annotate.c boss.c pickup.c mission.c sound.c machine.c sheet.c settings.c game.c demo.c menu.c tour.c plat_dos.c
OBJ = $(patsubst %.c,build/%.obj,$(SRC)) build/planes.obj
HDR = $(wildcard src/*.h)

all: build/BLUEPRT.EXE build/DOS32A.EXE $(patsubst levels/%,build/%,$(wildcard levels/LEVEL*.TXT)) build/SOUNDS.DAT

# system dos4g: a DOS/4G-style ("LE") program; DOS/32A runs those and is quicker to start.
build/BLUEPRT.EXE: $(OBJ)
	$(OWBIN)/wlink option quiet option stack=32k option map=build/BLUEPRT.MAP system dos4g name $@ file { $(OBJ) }

build/%.obj: src/%.c $(HDR) | build
	$(OWBIN)/wcc386 $(CFLAGS) -fo=$@ $<

# Assembly, with Watcom's own assembler (MASM syntax): -q quiet.
build/%.obj: src/%.asm | build
	$(OWBIN)/wasm -q -fo=$@ $<

build/DOS32A.EXE: | build
	cp $(WATCOM)/binw/dos32a.exe $@

build/%.TXT: levels/%.TXT | build
	cp $< $@

# The sounds, made by tools/soundgen.py (kept in data/, so building needs no Python;
# "make sounds" makes them again after a change to the recipes).
build/SOUNDS.DAT: data/SOUNDS.DAT | build
	cp $< $@

sounds:
	python3 tools/soundgen.py data/SOUNDS.DAT

build:
	mkdir -p build

host:
	tools/host.sh

shots:
	tools/shot.sh

dosshots: all
	tools/shot.sh --dos

bench: all
	tools/bench.sh

clean:
	rm -rf build

.PHONY: all host shots dosshots bench clean sounds
