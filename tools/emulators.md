# Emulators

- **Ymir** — modern accuracy-focused, Linux/Windows/macOS (https://github.com/StrikerX3/Ymir)
- **Mednafen / Beetle Saturn** — high compatibility
- **Kronos** — Yabause-family fork
- **SSF** — closed source, Windows-centric

## Console differences

Jo Engine’s “Emulators and the console: the differences” records PAL Saturn (Saroo) results against Mednafen 1.29.0, with each line marked measured, seen, reported, or not checked. Collected in [`reverse-engineering/quirks.md`](../reverse-engineering/quirks.md).

- Local: [`files/joengine/emulators_and_console.md`](../files/joengine/emulators_and_console.md)
- Original: https://raw.githubusercontent.com/johannes-fetz/joengine/master/Documentation/emulators_and_console.md

Yabause-family notes from that page: the SH-2 `sleep` instruction goes wrong after an interrupt and the slave CPU never runs again. The SCSP MEM4MB bit is ignored by Mednafen and honored by Yabause and Kronos.

## Japanese emulator-code walkthrough

大神祐真 (Yuma Ohgami), エミュレータのコードを読んでわかるセガサターン (“Understanding the Sega Saturn by reading emulator code”), 100 pages, Japanese. Chapters: classifying Yabause source files; the Yabause core; CPUs; screen drawing; sound. Covers memory mapping, SCU, SMPC (COMREG commands, IREG/OREG), VDP1 commands, VDP2 line scroll and color calculation, SCSP and the 68EC000. Useful as a companion index that ties the official manuals to working code.

- Local PDF: [`files/community-jp/Understanding-the-Sega-Saturn.pdf`](../files/community-jp/Understanding-the-Sega-Saturn.pdf)
- Original: https://yuma.ohgami.jp/Understanding-the-Sega-Saturn.pdf
- Index: [`software/japanese-community-docs.md`](../software/japanese-community-docs.md)
