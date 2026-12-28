# VDP2 display modes

NBG0–3, RBG0/1, windows, priorities, color offset, line scroll, and rotation parameter tables. Manual: `files/ST-058-R2-060194.pdf`.

## Banks, access slots, and rotation depths

Notes below are from Jo Engine’s “The memory of the VDP2” (English). Local copy: [`files/joengine/vdp2_memory.md`](../../files/joengine/vdp2_memory.md). Original: https://raw.githubusercontent.com/johannes-fetz/joengine/master/Documentation/vdp2_memory.md

- Bank addresses: A0 `0x25E00000`, A1 `0x25E20000`, B0 `0x25E40000`, B1 `0x25E60000`, 128 KB each. Color RAM 4 KB at `0x25F00000`.
- Access slots: each bank is read 4 times per pixel (T0–T3, 8 with the CPU). CPU and DMA accesses during display use the free slots, usually T4–T7, and a slot must be free in both halves of a bank.
- High-resolution modes (640 and 704) have no slots beyond T3.
- A bank of per-pixel depths leaves no time for CPU or DMA access during display; a 20 KB copy takes the whole image.
- RBG1 has only one depth per line, the first pixel’s, even with a per-pixel table.
- Per-pixel depths in color RAM (second half, 1024 words) work only for RBG0.
- HBLANK DMA of line depths into color RAM: 160 16-bit depths per line are correct; with 320 the copy runs into the image.
- Per-pixel light: 7 bits of a 32-bit “long depth” select one of 128 line-color-screen colors added to the pixel.
- `map_pages = 16` gives a non-repeating 2048 × 2048 texture. `jo_vdp2_enable_frame_buffer_rotation()` lets the VDP2 rotate and zoom the whole VDP1 image.
- Soft sprites: 8 levels of per-pixel transparency mixed by the VDP2; unused with additive sprites, and unused in 640/704 modes.
- Lit sprites: pixel values are surface directions (2045 of them) looked up in color RAM; two lights cost 7 to 12 ms on each CPU (measured in Mednafen).

Maze use of RBG0 as a bitmap and RBG1 for floor and ceiling: [`software/vdp2-maze.md`](../../software/vdp2-maze.md). Ray-traced pictures stored as RBG0 coefficients: [`software/vdp2-ray-tracing.md`](../../software/vdp2-ray-tracing.md). XL2’s RBG0 3D work: [`software/vdp2-3d-rendering.md`](../../software/vdp2-3d-rendering.md). Console-only picture faults: [`reverse-engineering/quirks.md`](../../reverse-engineering/quirks.md).

## Motion video using two indexed bitmaps

[ChromaLift](../../software/chromalift.md) places 320 × 224 brightness and 160 × 112 colour side by side in each 512 × 256 bitmap. NBG0 reads the brightness indices at unit scale. NBG1 reads from column 320 at half steps in both directions. The SH-2s subtract a per-colour lift before writing the brightness plane, so VDP2 can reproduce signed colour differences with additive colour calculation. The [worked pixel](../../software/chromalift.md#one-pixel) and [register settings](../../software/chromalift.md#one-picture-per-vram-bank) show the complete path.

## Japanese tile-drawing walkthrough

大神祐真 (Yuma Ohgami), セガサターンタイル描画のうすい本 (“A thin book on Sega Saturn tile drawing”), 40 pages, 2024-11-02. Japanese. Traces VDP2 tile drawing through Yabause using Jo Engine samples.

Per-pixel walkthrough of how a scroll coordinate becomes a pixel:

- Plane addresses are computed in `CalcPlaneAddr` / `Vdp2NBG0PlaneAddr` for planes A–D.
- The plane address is the start of the pattern name data table.
- Containment is tile ⊂ character ⊂ page ⊂ plane (512 × 512 px planes).
- The pattern name data (2 bytes in the example) gives the character address, then `Vdp2FetchPixel` reads the pixel and looks up the palette.

- Local PDF: [`files/community-jp/Understanding-the-Sega-Saturn5.pdf`](../../files/community-jp/Understanding-the-Sega-Saturn5.pdf)
- Original: https://yuma.ohgami.jp/Understanding-the-Sega-Saturn5.pdf
- Index: [`software/japanese-community-docs.md`](../../software/japanese-community-docs.md)
