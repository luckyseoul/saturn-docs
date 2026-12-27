# SH-2 (dual Hitachi SH7604)

Master/slave SH-2 CPUs at ~28.6 MHz. Cache, on-chip peripherals, and dual-CPU protocols are covered in the manuals below.

## Local manuals
- [`files/h12p0.pdf`](../files/h12p0.pdf) — SH-1/SH-2 Programming Manual
- [`files/sh7604.pdf`](../files/sh7604.pdf) — SH7604 Hardware Manual
- [`files/ST-202-R1-120994.pdf`](../files/ST-202-R1-120994.pdf) — Dual CPU User's Guide
- Cache notes: [`hardware/sh2/cache.md`](sh2/cache.md)

## Console timings

Jo Engine measured SH-2 product, cache, and VRAM access costs on a PAL console against Mednafen 1.29.0. Table and advice: [`reverse-engineering/quirks.md`](../reverse-engineering/quirks.md#cpu-cycle-timings-emulator-vs-console).

A December 2026 fan VF3 build uses both SH-2s: each computes one character, then they split the draw list by back faces and front faces. [`software/recent-homebrew.md`](../software/recent-homebrew.md#dual-sh-2-vf3-with-the-4-mb-ram-cartridge).
