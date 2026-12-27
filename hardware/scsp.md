# SCSP (sound)

68EC000 + SCSP DSP, PCM slots, FM, effects. Manual: `files/ST-077-R2-052594.pdf`. DSP notes: [`scsp/dsp.md`](scsp/dsp.md).

The SCSP MEM4MB bit is ignored by Mednafen and honored by Yabause and Kronos; without it there is no sound above 256 KB. See [`reverse-engineering/quirks.md`](../reverse-engineering/quirks.md).

## MIDI (communication connector)

The SCSP contains the MIDI function. Notes from 大神祐真 (Yuma Ohgami), セガサターンとMIDIで通信する本 (“A book on communicating with the Sega Saturn via MIDI”), 32 pages, Japanese.

- Slot registers are 32 bytes each: channel 0 at `0x25B00000` through channel 31 at `0x25B003E0`; common control registers start at `0x25B00400` (cache-through mapping).
- MIDI registers, table 1.1: at `0x25B00404` the high byte holds the status bits and the low byte is MIBUF (receive); at `0x25B00406` the high byte is unused and the low byte is MOBUF (transmit).
- Status bits: MIEMP = receive buffer empty; MIFULL = receive buffer full; MIOVF = receive overflow; MOEMP = transmit buffer empty; MOFULL = transmit buffer full.
- Receive and transmit buffers are 4 bytes each (Yabause `midinbuf[4]`, `midoutbuf[4]`).
- Hardware quirk confirmed on a real console: reading only the status byte at `0x25B00404` also reads MIBUF internally, so one received byte is lost. Read `0x25B00404` as a 16-bit word, check the status in the high byte, and use the low byte as MIBUF if the buffer is not empty. The sample `080_dump_mibuf` does this. Also listed in [`reverse-engineering/quirks.md`](../reverse-engineering/quirks.md).
- Chapter 4 builds a PC-to-Saturn binary loader over MIDI. The protocol resends a byte if the Saturn received `0x00`. The loader calls the loaded address with `bsr`, so the loaded program returns with `rts`. The author notes protocol bugs remain, such as a duplicate if an ACK is lost and the PC times out.

- Local PDF: [`files/community-jp/Communicating-Sega-Saturn-MIDI.pdf`](../files/community-jp/Communicating-Sega-Saturn-MIDI.pdf)
- Original: https://yuma.ohgami.jp/Communicating-Sega-Saturn-MIDI.pdf
- Sample programs: https://github.com/cupnes/sh_ss_test (`080_dump_mibuf`, `083_data_trans_over_midi`, `084_midi_loader`)

## Homemade synthesizer notes

大神祐真 (Yuma Ohgami), セガサターン自作シンセサイザー読本 (“Sega Saturn homemade synthesizer reader”), 40 pages, 2022-08-13. Japanese. Chapters on oscillators and pitch, the envelope generator (EG), and LFO, each with SCSP settings and the matching Yabause code.

- Memory map of slot registers as above.
- Slot register bit layout quoted from Yabause: KYONEX, KYONB, SBCTL, SSCTL, LPCTL, PCM8B, SA.
- Playback: set KYONB (bit 11 of the first 16 bits of the slot) to play or stop, then set KYONEX (bit 12) to 1 to apply it. KYONEX written to any channel’s slot applies to all channels.
- Waveform start address SA and loop settings are in the slot registers.
- LFO controls: LFOF, PLFOWS, PLFOS (pitch), ALFOWS, ALFOS (amplitude).

- Local PDF: [`files/community-jp/Understanding-the-Sega-Saturn4.pdf`](../files/community-jp/Understanding-the-Sega-Saturn4.pdf)
- Original: https://yuma.ohgami.jp/Understanding-the-Sega-Saturn4.pdf
- Index: [`software/japanese-community-docs.md`](../software/japanese-community-docs.md)
