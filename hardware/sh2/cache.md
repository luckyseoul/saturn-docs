# SH-2 cache

See SH7604 Hardware Manual (`files/sh7604.pdf`) and Dual CPU guide. Emulator RE (Ymir/Kronos) documents cache enable/disable and coherency pitfalls for dual-CPU titles.

Jo Engine console measurements: code outside the cache costs about 1.9 cycles per instruction versus 1 in Mednafen; keep hot loops small. [`reverse-engineering/quirks.md`](../../reverse-engineering/quirks.md#cpu-cycle-timings-emulator-vs-console).

@YTNaiAdventure, 25 December 2026 (Portuguese), translated: the secret of the Saturn is trying to use the cache as efficiently as possible to avoid the two SH-2s contending for the bus. https://x.com/YTNaiAdventure/status/2136484427551158555
