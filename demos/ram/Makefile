.DELETE_ON_ERROR:
CROSS ?= sh-elf-
M68K ?= m68k-linux-gnu-
CC = $(CROSS)gcc
SHARED = ../afterglow
IPZIP ?= ../../files/IPGNUSRC.zip
CFLAGS = -m2 -mb -O3 -flto -finline-functions -fno-unroll-loops -ffreestanding -fno-builtin -fomit-frame-pointer -fno-strict-aliasing -fwrapv -nostdlib -Wall -Wextra -Werror -I$(SHARED)/src -Isrc
.PHONY: all check
all: VESPERS BREAKWATER
build dist:
	mkdir -p $@
build/score.bin: $(SHARED)/src/score.s | build
	$(M68K)as -m68000 $< -o build/score.o
	$(M68K)ld -Ttext=0 -e 0 --oformat=binary build/score.o -o $@
build/driver.o: $(SHARED)/src/driver.s build/score.bin
	$(CC) $(CFLAGS) -c $< -o $@
build/entry.o: $(SHARED)/src/entry.s | build
	$(CC) $(CFLAGS) -c $< -o $@
define project
.PHONY: $(1)
$(1): dist/$(1).iso dist/$(1).cue dist/$(1).zip
build/$(1)/data.s build/$(1)/data.h &: tools/art.py tools/$(2).py tools/music.py
	mkdir -p build/$(1)/cd
	python3 tools/art.py $(1)
build/$(1)/show.elf: src/runtime.c src/$(2).c src/engine.h $(SHARED)/src/saturn.h $(SHARED)/src/audio.c $(SHARED)/src/saturn.ld build/entry.o build/driver.o build/$(1)/data.s build/$(1)/data.h
	$$(CC) $$(CFLAGS) -Ibuild/$(1) -Wl,-T,$$(SHARED)/src/saturn.ld,-Map,build/$(1)/show.map,--gc-sections src/runtime.c src/$(2).c $$(SHARED)/src/audio.c build/entry.o build/driver.o build/$(1)/data.s -lgcc -o $$@
	$$(CROSS)size $$@
build/$(1)/cd/0.BIN: build/$(1)/show.elf
	$$(CROSS)objcopy -O binary $$< $$@
dist/$(1).iso dist/$(1).cue dist/$(1).zip &: build/$(1)/cd/0.BIN $(SHARED)/tools/disc.py $(IPZIP) | dist
	python3 $(SHARED)/tools/disc.py "$(IPZIP)" $(1) build/$(1) $(3) "$(1) / 4MB RAM" JW
endef
$(eval $(call project,VESPERS,vespers,T-99902G))
$(eval $(call project,BREAKWATER,breakwater,T-99903G))
check: all
	python3 tests/verify.py
