.DELETE_ON_ERROR:
CROSS ?= sh-elf-
CC = $(CROSS)gcc
CFLAGS = -m2 -mb -O2 -ffreestanding -fno-builtin -fomit-frame-pointer -fno-strict-aliasing -fwrapv -nostdlib -Wall -Wextra -Werror -Ibuild
IPZIP ?= ../../files/IPGNUSRC.zip
SRC := $(wildcard src/*.c)
OBJ := $(SRC:src/%.c=build/%.o) build/entry.o build/data.o build/driver.o
.PHONY: all disc check
all: disc
build dist build/cd:
	mkdir -p $@
build/data.s build/data.h &: tools/art.py tools/music.py | build
	python3 tools/art.py
build/data.o: build/data.s
	$(CC) $(CFLAGS) -c $< -o $@
build/entry.o: src/entry.s | build
	$(CC) $(CFLAGS) -c $< -o $@
build/%.o: src/%.c src/saturn.h build/data.h
	$(CC) $(CFLAGS) -c $< -o $@
build/show.elf: $(OBJ) src/saturn.ld
	$(CC) $(CFLAGS) -Wl,-T,src/saturn.ld,-Map,build/show.map $(OBJ) -lgcc -o $@
	$(CROSS)size $@
build/cd/0.BIN: build/show.elf | build/cd
	$(CROSS)objcopy -O binary $< $@
dist/AFTERGLOW.iso dist/AFTERGLOW.cue dist/AFTERGLOW.zip &: build/cd/0.BIN tools/disc.py $(IPZIP) | dist
	python3 tools/disc.py "$(IPZIP)"
disc: dist/AFTERGLOW.iso dist/AFTERGLOW.cue dist/AFTERGLOW.zip
check: disc
	python3 tests/verify.py
	cc -O2 -Wall -Wextra -Werror -std=c11 tests/segments.c -o build/segments
	build/segments
M68K ?= m68k-linux-gnu-
build/driver.o: src/driver.s src/score.s | build
	$(M68K)as -m68000 src/score.s -o build/score.o
	$(M68K)ld -Ttext=0 -e 0 --oformat=binary build/score.o -o build/score.bin
	$(CC) $(CFLAGS) -c src/driver.s -o $@
build/shadow.o: src/shadow.h
