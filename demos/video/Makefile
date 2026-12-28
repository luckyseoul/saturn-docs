.DELETE_ON_ERROR:
CROSS ?= sh-elf-
M68K ?= m68k-linux-gnu-
CC = $(CROSS)gcc
DISC = ../afterglow/tools/disc.py
IPZIP ?= ../../files/IPGNUSRC.zip
CFLAGS = -m2 -mb -O2 -ffreestanding -fno-builtin -fomit-frame-pointer -fno-strict-aliasing -fwrapv -nostdlib -Wall -Wextra -Isrc
CORE_SRC = src/entry.s build/kernels.s src/blob.s src/decode.c
PLAYER_SRC = $(CORE_SRC) src/cd.c src/audio.c src/meter.c src/player.c
HEADERS = src/player.h src/sat.h src/sat.ld build/sound.bin
# Every movies/NAME.VID becomes dist/NAME.zip, .cue and .iso. "make NAME" builds just that one.
NAMES = $(basename $(notdir $(wildcard movies/*.VID)))
MOVIE ?= BUNNY24
PERCENT ?= 28
.SECONDARY:
.PHONY: all selftest slow clean $(NAMES)
all: $(NAMES:%=dist/%.zip)
$(NAMES): %: dist/%.zip
build dist:
	mkdir -p $@
build/kernels.s: tools/kernels.py | build
	python3 $< > $@
build/sound.bin: src/sound.s | build
	$(M68K)as -m68000 $< -o build/sound.o
	$(M68K)ld -Ttext=0 -e 0 --oformat=binary build/sound.o -o $@
build/player.elf: $(PLAYER_SRC) $(HEADERS)
	$(CC) $(CFLAGS) -Wl,-T,src/sat.ld $(PLAYER_SRC) -lgcc -o $@
	$(CROSS)size $@
build/%.bin: build/%.elf
	$(CROSS)objcopy -O binary $< $@
define disc
	rm -rf build/$(1) && mkdir -p build/$(1)/cd
	cp $(2) build/$(1)/cd/0.BIN
	$(if $(3),cp $(3) build/$(1)/cd/MOVIE.VID)
	python3 $(DISC) "$(IPZIP)" $(1) build/$(1) T-99904G "$(1) / MOTION VIDEO PROTOTYPE" J
endef
dist/%.zip: movies/%.VID build/player.bin $(DISC) $(IPZIP) | dist
	$(call disc,$*,build/player.bin,$<)
# dist/SELFTEST.cue: every assembly kernel and the sound decoder against plain C, on the machine itself
build/selftest.elf: $(CORE_SRC) src/audio.c tests/selftest.c $(HEADERS)
	$(CC) $(CFLAGS) -Wl,-T,src/sat.ld $(CORE_SRC) src/audio.c tests/selftest.c -lgcc -o $@
selftest: build/selftest.bin | dist
	$(call disc,SELFTEST,build/selftest.bin)
# dist/SLOW.cue: MOVIE with every block row stretched by PERCENT on both CPUs, to judge the margin
slow: $(PLAYER_SRC) $(HEADERS) | dist
	$(CC) $(CFLAGS) -DSLOW=$(PERCENT) -Wl,-T,src/sat.ld $(PLAYER_SRC) -lgcc -o build/slow.elf
	$(CROSS)objcopy -O binary build/slow.elf build/slow.bin
	$(call disc,SLOW,build/slow.bin,movies/$(MOVIE).VID)
clean:
	rm -rf build
