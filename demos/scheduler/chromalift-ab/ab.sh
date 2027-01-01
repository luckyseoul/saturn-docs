#!/bin/bash
# Run from demos/video after `git apply demos/scheduler/chromalift-ab/player-modes.patch`.
# Builds build/ab/pMODE-SLOW.bin for MODE 0..4, at normal speed and with every block row stretched 40%.
set -e
cd "$(dirname "$0")/../../video"
make -s build/kernels.s build/sound.bin >/dev/null
CFLAGS="-m2 -mb -O2 -ffreestanding -fno-builtin -fomit-frame-pointer -fno-strict-aliasing -fwrapv -nostdlib -Wall -Wextra -Isrc -I../scheduler/src"
SRC="src/entry.s build/kernels.s src/blob.s src/decode.c src/cd.c src/audio.c src/meter.c src/player.c"
mkdir -p build/ab
for slow in 0 40; do for m in 0 1 2 3 4; do
  extra=""; [ $m = 4 ] && extra="../scheduler/src/sched.c ../scheduler/src/sched_entry.s"
  def="-DMODE=$m"; [ $slow != 0 ] && def="$def -DSLOW=$slow"
  sh-elf-gcc $CFLAGS $def -Wl,-T,src/sat.ld $SRC $extra -lgcc -o build/ab/p$m-$slow.elf
  sh-elf-objcopy -O binary build/ab/p$m-$slow.elf build/ab/p$m-$slow.bin
done; done
