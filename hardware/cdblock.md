# CD Block

Disc format, TOC, security, ISO9660 layout. Manual: `files/ST-040-R4-051795.pdf`. Boot/IP.BIN: [`boot/ipbin.md`](boot/ipbin.md).

## Japanese community walkthrough

大神祐真 (Yuma Ohgami), セガサターンCDシステムのうすい本 (“A thin book on the Sega Saturn CD system”), 28 pages, Comic Market 99, 2021-12-31, ver 1.0. Japanese. Complements the author’s first book on the parts of the CD system it did not cover.

Added notes from that book:

- The CD system is its own subsystem; the SH-2 controls it through registers. In Yabause the CS2 register area is mapped at offsets `0x580`–`0x58F`.
- CR1–CR4 issue commands and return results. The upper 8 bits of CR1 select the command; the lower 8 bits of CR1 and CR2–CR4 are parameters whose meaning depends on the command. The command executes when CR4 is written.
- CR1–CR4 are used for status and some parameters, and are unused for reading disc data. Bulk data comes through the DTR (data transfer register): a command loads data from the disc into the CD system’s buffer, then reading the DTR returns the buffered data.
- The DTR differs from the other registers: the access width used to read it changes which kind of data is read.
- Chapter 3 adds CD-command logging to Yabause and traces a Jo Engine sample’s file access in phases: initialization, reading the PVD, reading the root directory records, reading a subdirectory’s records, then reading the file.

- Local PDF: [`files/community-jp/Understanding-the-Sega-Saturn2.pdf`](../files/community-jp/Understanding-the-Sega-Saturn2.pdf)
- Original: https://yuma.ohgami.jp/Understanding-the-Sega-Saturn2.pdf
- Index: [`software/japanese-community-docs.md`](../software/japanese-community-docs.md)
