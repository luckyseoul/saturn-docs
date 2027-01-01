# Hardware quirks

Known Saturn quirks collected from manuals, tech bulletins, emulator RE (Ymir/Kronos/Mednafen), Jo Engine console tests, and Japanese community books. Each item below names whether it was measured, seen, reported, or not checked when the source said so.

Jo Engine tested a PAL Saturn via Saroo against Mednafen 1.29.0. Local copies: [`files/joengine/emulators_and_console.md`](../files/joengine/emulators_and_console.md), [`files/joengine/vdp2_memory.md`](../files/joengine/vdp2_memory.md). Originals: https://raw.githubusercontent.com/johannes-fetz/joengine/master/Documentation/emulators_and_console.md and https://raw.githubusercontent.com/johannes-fetz/joengine/master/Documentation/vdp2_memory.md

## SCU DMA

- SCU DMA level 2 in indirect mode writing VDP2 VRAM freezes the console, including the reset button. Direct mode works. (seen)
- Starting DMA level 2 while level 1 runs is forbidden by the manual. (not checked)

See also [`hardware/scu.md`](../hardware/scu.md).

## VDP2 maps, depths, and VRAM writes

- Maps in banks A1 and B1 in the same image, RBG0’s map included: on console the same cell repeats across the line, a plane disappears, or every other 8-pixel column is wrong. Maps in at most two banks: A0 or B0, and A1 or B1. (seen)
- RBG1 per-line depths stored in color RAM: RBG1 is not displayed or shows vertical bands. Color RAM is only for RBG0 per-pixel depths. (seen)
- 320 depths loaded into color RAM each HBLANK: the first 40 pixels of each line are wrong. Use at most 160. (seen)
- Writing a per-pixel depth bank while the image is displayed: 6 ms and a correct picture in the emulator; 19 ms on console, the CPU waits, and the picture is cut along a diagonal. Write in VBLANK. (measured)
- The same writes in VBLANK by the slave CPU: 1.6 ms emulator, 2.4 ms console. While the main CPU reads the CD, they ended up to 213 lines too late. (measured)
- 32-bit writes to VDP2 VRAM during display when CPU access slots are not free in both halves of a bank: up to one word in three is wrong on console. 16-bit writes and VBLANK writes are fine. (measured)

Bank addresses and slot rules: [`hardware/vdp2/modes.md`](../hardware/vdp2/modes.md).

## VDP1

- Copying textures into VDP1 VRAM while it draws: the VDP1 stops during the copy and the bottom of the image is black at 60 FPS. (reported, then seen)
- VDP1 speed notes marked not checked: reduced texture lines, off-screen pixels and Gouraud cost little in the emulator; a Gouraud color over the maximum is said to wrap to dark on console.

## VBLANK length

With 240 lines displayed: PAL 73 lines (4.7 ms), NTSC 23 lines (1.5 ms). A copy that fits in PAL can be too long in NTSC.

## CPU cycle timings (emulator vs console)

| Case | Emulator | Console |
|------|----------|---------|
| `mul.l` / `dmuls.l` result read immediately | 4 | 7 |
| `muls.w` | 2 | 4 |
| 16.16 fixed-point product | 6 | 11 |
| Three products added | 13 | 24 |
| `mac.l` with data in cache | 2 | 4 |
| Code outside cache, per instruction | 1 | 1.9 |
| 32-bit read of VDP1 VRAM | 29 | 46 |
| 32-bit read of VDP2 VRAM | 41 | 46 |
| 32-bit write to VDP2 VRAM | 5.9 | 7 |

Mednafen was 28% faster than the console in a pure-computation test. Advice from the Jo Engine notes: leave 3 instructions between a product and reading its result; keep hot loops small; never read VDP1 VRAM back.

An HBLANK SCU DMA slows the CPUs more on console: 25% longer with 160 values per line and 63% with 320, versus 16% and 30% in the emulator.

## Dual SH-2

- The slave's interrupt lines carry VDP2 blanking from the SCU: level 2 during H-blank and level 6 during V-blank, held for the whole blanking period (Mednafen/Beetle `scu.inc`). A slave that unmasks interrupts (SR mask 0) with an empty handler re-enters it after every instruction while blanking lasts. A cached loop ran 7.8× slower on the slave in Beetle until the mask went to 14 with the FRT interrupt at 15. (measured in Beetle, not checked on console)
- A CPU spinning on a cache-through word slows the other CPU's bus work. In Beetle a tight flag poll on the master stretched a 19.6 ms slave transform to 20.3 ms. Spinning about 32 NOPs inside the cache between reads removed the difference. (measured in Beetle)
- `TAS.B` on the SH-2s is what Sega's own BIOS uses for master/slave semaphores (`SYS_TASSEM`). The manuals call it atomic. The "TAS is prohibited" notes refer to the 68EC000 sound CPU. Beetle runs `TAS.B` as a bus-locked read that bypasses the cache. (documented, not checked on console)

- Dynamic work sharing rarely beats a static split chosen with some knowledge of the work. A lock-free job scheduler ([`demos/scheduler`](../demos/scheduler/README.md)) was tested in a crowd-runner prototype, on four real Saturn-style workloads and inside the ChromaLift player. Against a split cut by this frame's visible vertex or bone counts it lost 1.6 to 2.1% (its per-job cost and cache purges). Against ChromaLift's own block-row split, where the slave takes rows from the bottom and the master from the top until they meet, it lost 0.4 to 1.4%. It won only where cost can't be known ahead: software video decode beside game work (7.3% against a tuned split) and the worst frames of particle bursts. A plain 50/50 of a unit list was 1.9% faster than it on even work and 10.7% slower when heavy units bunched in one half. Rule of thumb: plain 50/50 for even work, a weighted cut when the cost is known up front, meet in the middle for sequences, a job queue only for unpredictable cost. Avoid fixed role splits such as "slave decodes the video": the scheduler needed 30% less time than that. Details and tables: [which split to use](../demos/scheduler/README.md#which-split-to-use). (measured in Beetle, not checked on console)

Scheduler built on these findings: [`demos/scheduler`](../demos/scheduler/README.md).

See also [`hardware/sh2.md`](../hardware/sh2.md) and [`hardware/sh2/cache.md`](../hardware/sh2/cache.md).

## CD, SCSP, and Yabause-family emulators

- CD reads from Saroo are 1.3 to 2.3 times faster than the emulator’s drive speed.
- Yabause-family emulators: the SH-2 `sleep` instruction goes wrong after an interrupt and the slave CPU never runs again.
- The SCSP MEM4MB bit is ignored by Mednafen and honored by Yabause and Kronos; without it there is no sound above 256 KB.

## MIDI receive: status-byte read loses a byte

Confirmed on a real console in 大神祐真 (Yuma Ohgami), セガサターンとMIDIで通信する本. Reading only the status byte at `0x25B00404` also reads MIBUF internally, so one received byte is lost. Read `0x25B00404` as a 16-bit word, check the status in the high byte, and use the low byte as MIBUF if the buffer is not empty. The sample `080_dump_mibuf` does this.

- Local PDF: [`files/community-jp/Communicating-Sega-Saturn-MIDI.pdf`](../files/community-jp/Communicating-Sega-Saturn-MIDI.pdf)
- Original: https://yuma.ohgami.jp/Communicating-Sega-Saturn-MIDI.pdf
- Samples: https://github.com/cupnes/sh_ss_test
- Register map: [`hardware/scsp.md`](../hardware/scsp.md)
