# Dual SH-2 job scheduler: library (src/sched.*) and test disc (src/bench.c).
# Paths assume this folder sits in saturn-docs/demos/; override them otherwise.
.DELETE_ON_ERROR:
CROSS ?= sh-elf-
CC = $(CROSS)gcc
DISC ?= ../afterglow/tools/disc.py
IPZIP ?= ../../files/IPGNUSRC.zip
CFLAGS = -m2 -mb -O2 -ffreestanding -fno-builtin -fomit-frame-pointer -fno-strict-aliasing -fwrapv -nostdlib -Wall -Wextra -Isrc
SRC = src/entry.s src/sched_entry.s src/sched.c src/bench.c
.PHONY: all clean
all: dist/SCHED.cue
build dist:
	mkdir -p $@
build/bench.elf: $(SRC) src/sched.h src/sat.ld | build
	$(CC) $(CFLAGS) -Wl,-T,src/sat.ld $(SRC) -lgcc -o $@
	$(CROSS)size $@
build/bench.bin: build/bench.elf
	$(CROSS)objcopy -O binary $< $@
dist/SCHED.cue dist/SCHED.iso dist/SCHED.zip &: build/bench.bin $(DISC) $(IPZIP) | dist
	rm -rf build/SCHED && mkdir -p build/SCHED/cd
	cp build/bench.bin build/SCHED/cd/0.BIN
	python3 $(DISC) "$(IPZIP)" SCHED build/SCHED T-99905G "SCHED / DUAL SH-2 JOB SCHEDULER" J
clean:
	rm -rf build dist
