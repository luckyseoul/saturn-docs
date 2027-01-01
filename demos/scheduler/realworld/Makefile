# Scheduler benchmark on real Saturn-style workloads. Uses the scheduler in ../src unchanged.
.DELETE_ON_ERROR:
CROSS ?= sh-elf-
CC = $(CROSS)gcc
DISC ?= ../../afterglow/tools/disc.py
IPZIP ?= ../../../files/IPGNUSRC.zip
CFLAGS = -m2 -mb -O2 -ffreestanding -fno-builtin -fomit-frame-pointer -fno-strict-aliasing -fwrapv -nostdlib -Wall -Wextra -Isrc -I../src
SRC = ../src/entry.s ../src/sched_entry.s ../src/sched.c src/bench.c
.PHONY: all clean
all: dist/REALBNCH.cue
build dist:
	mkdir -p $@
build/bench.elf: $(SRC) ../src/sched.h src/bench.h ../src/sat.ld | build
	$(CC) $(CFLAGS) -Wl,-T,../src/sat.ld $(SRC) -lgcc -o $@
	$(CROSS)size $@
build/bench.bin: build/bench.elf
	$(CROSS)objcopy -O binary $< $@
dist/REALBNCH.cue dist/REALBNCH.iso dist/REALBNCH.zip &: build/bench.bin $(DISC) $(IPZIP) | dist
	rm -rf build/REALBNCH && mkdir -p build/REALBNCH/cd
	cp build/bench.bin build/REALBNCH/cd/0.BIN
	python3 $(DISC) "$(IPZIP)" REALBNCH build/REALBNCH T-99907G "SCHEDULER BENCHMARK, REAL WORKLOADS" J
clean:
	rm -rf build dist
