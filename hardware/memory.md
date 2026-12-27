# Memory map

Work RAM, VDP1/VDP2 VRAM, sound RAM, backup RAM, cartridge space. Cross-check SH7604, SCU, and overview manuals in `files/`.

VDP2 bank addresses (A0 `0x25E00000`, A1 `0x25E20000`, B0 `0x25E40000`, B1 `0x25E60000`, color RAM `0x25F00000`): [`hardware/vdp2/modes.md`](vdp2/modes.md).

SCSP slot and MIDI registers in the cache-through map (`0x25B00000` onward): [`hardware/scsp.md`](scsp.md).
