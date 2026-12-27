# SCU

Bus controller, DMA, DSP, interrupts. Manual: `files/ST-097-R5-072694.pdf`. DSP: [`scu/dsp.md`](scu/dsp.md), `files/ST-240-*.pdf`.

Jo Engine console tests (PAL Saturn via Saroo): SCU DMA level 2 in indirect mode writing VDP2 VRAM freezes the console, including the reset button; direct mode works (seen). Starting DMA level 2 while level 1 runs is forbidden by the manual (not checked). Details: [`reverse-engineering/quirks.md`](../reverse-engineering/quirks.md).

XL2’s December 2026 homebrew uses the SCU-DSP for vertex transform, perspective projection, and lighting: [`software/recent-homebrew.md`](../software/recent-homebrew.md#scu-dsp-lighting-2-weight-animation-704x480).
