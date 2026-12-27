# Japanese community technical books

Yuma Ohgami (大神祐真), circle へにゃぺんて, publishes Japanese doujin technical books linked from https://yuma.ohgami.jp/. They explain Saturn hardware by reading Yabause emulator source alongside the official manuals, and they include real-hardware observations. This repository already mirrors the official Japanese manuals; the added value is the worked walkthroughs and the hardware quirks.

Local copies and SHA-256 checksums: [`files/community-jp/`](../files/community-jp/) and [`files/community-jp/SHA256SUMS`](../files/community-jp/SHA256SUMS).

## Books with technical additions

| Book | Pages / date | Local PDF | Original URL | Used in |
|------|----------------|-----------|--------------|---------|
| セガサターンCDシステムのうすい本 (“A thin book on the Sega Saturn CD system”) | 28 pages, Comic Market 99, 2021-12-31, ver 1.0 | [`Understanding-the-Sega-Saturn2.pdf`](../files/community-jp/Understanding-the-Sega-Saturn2.pdf) | https://yuma.ohgami.jp/Understanding-the-Sega-Saturn2.pdf | [hardware/cdblock.md](../hardware/cdblock.md) |
| セガサターンとMIDIで通信する本 (“A book on communicating with the Sega Saturn via MIDI”) | 32 pages | [`Communicating-Sega-Saturn-MIDI.pdf`](../files/community-jp/Communicating-Sega-Saturn-MIDI.pdf) | https://yuma.ohgami.jp/Communicating-Sega-Saturn-MIDI.pdf | [hardware/scsp.md](../hardware/scsp.md), [reverse-engineering/quirks.md](../reverse-engineering/quirks.md) |
| セガサターン自作シンセサイザー読本 (“Sega Saturn homemade synthesizer reader”) | 40 pages, 2022-08-13 | [`Understanding-the-Sega-Saturn4.pdf`](../files/community-jp/Understanding-the-Sega-Saturn4.pdf) | https://yuma.ohgami.jp/Understanding-the-Sega-Saturn4.pdf | [hardware/scsp.md](../hardware/scsp.md) |
| セガサターンタイル描画のうすい本 (“A thin book on Sega Saturn tile drawing”) | 40 pages, 2024-11-02 | [`Understanding-the-Sega-Saturn5.pdf`](../files/community-jp/Understanding-the-Sega-Saturn5.pdf) | https://yuma.ohgami.jp/Understanding-the-Sega-Saturn5.pdf | [hardware/vdp2/modes.md](../hardware/vdp2/modes.md) |
| エミュレータのコードを読んでわかるセガサターン (“Understanding the Sega Saturn by reading emulator code”) | 100 pages | [`Understanding-the-Sega-Saturn.pdf`](../files/community-jp/Understanding-the-Sega-Saturn.pdf) | https://yuma.ohgami.jp/Understanding-the-Sega-Saturn.pdf | [tools/emulators.md](../tools/emulators.md) |

MIDI sample programs cited by the MIDI book: https://github.com/cupnes/sh_ss_test (`080_dump_mibuf`, `083_data_trans_over_midi`, `084_midi_loader`).

## Further reading

セガサターンのことをしゃべって文字起こしした本 (“A book transcribed from talking about the Sega Saturn”), 128 pages, PDF created 2026-08-22, © 2026. Transcript of a spoken talk: an introduction to the Saturn, then drawing features and developers’ tricks, the license/anti-piracy system compared with other makers’ hardware, and homemade software. The PDF uses vertical text, so normal extraction is scrambled. No specific technical detail beyond what this repository already holds was confirmed.

- Local: [`files/community-jp/A-Book-Based-on-a-Monologue-About-the-Sega-Saturn.pdf`](../files/community-jp/A-Book-Based-on-a-Monologue-About-the-Sega-Saturn.pdf)
- Original: https://yuma.ohgami.jp/A-Book-Based-on-a-Monologue-About-the-Sega-Saturn.pdf
