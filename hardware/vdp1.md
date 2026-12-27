# VDP1

VDP1 draws sprites/quads into a framebuffer; commands include normal/scaled/distorted sprites, polygons, polylines, clipping, and local coordinates.

## Local manuals
- [`files/ST-013-R3-061694.pdf`](../files/ST-013-R3-061694.pdf)
- [`files/ST-013-SP1-052794.pdf`](../files/ST-013-SP1-052794.pdf)
- Commands detail: [`hardware/vdp1/commands.md`](vdp1/commands.md)
- Japanese v2.50 color-calculation page: [`files/ssddv25-jp/hard/vdp1/hon/p06_37.htm`](../files/ssddv25-jp/hard/vdp1/hon/p06_37.htm)
- Bilingual v2.50: [`files/ssddv25/segahtml/hard/vdp1/hon/p06_37.htm`](../files/ssddv25/segahtml/hard/vdp1/hon/p06_37.htm) and [`p06_37_j.htm`](../files/ssddv25/segahtml/hard/vdp1/hon/p06_37_j.htm)

## Gouraud shading on 4-bit textures (lookup-table mode)

Besides the VDP2 color bank, the Saturn has a palette lookup table for the VDP1. Using that VDP1 LUT with RGB codes in the table allows Gouraud shading on 4-bit textures.

The mirrored VDP1 manual page `p06_37` states that, apart from replace and shadow, color calculation is valid only when the source color code is an RGB code. For sprites this holds when the color mode is mode 1 (lookup table) and the table’s codes are RGB codes, or in mode 5. Results in color bank mode are not guaranteed. There is no color calculation at 8 bits per pixel. Public copy checked in the research notes: https://www.infochunk.com/saturn/segahtml/hard/vdp1/hon/p06_37.htm

@yukizokin documented this in a Japanese thread on 24–26 December 2026:

- First post, 24 December 2026 19:50 CT: https://x.com/yukizokin/status/2136278455629369797
- Saturn versions of multi-platform titles often drop Gouraud. Quotes the SOA tutorial: “Special effects eg : Gouraud shading, cannot be performed on paletted textures.” https://segaretro.org/images/8/89/TUTORIAL.pdf — https://x.com/yukizokin/status/2136279808632058157
- Cites Japanese VDP1 manual page p06_37. Settings given: color mode 1 (VDP1/LUT), color calculation mode 4, RGB code (MSB = 1). Says 4-bit textures can then be Gouraud shaded. https://x.com/yukizokin/status/2136293952475324674
- Sample of 4-bit texture plus Gouraud running in the Yabause emulator. https://x.com/yukizokin/status/2136295314768408645
- SGL defaults to color bank mode, not LUT. https://x.com/yukizokin/status/2136298445501759647
- SGL Developer’s Manual (1995) says Gouraud works only with RGB direct polygons and 32,768-color RGB textures, even though LUT mode is described just above. https://x.com/yukizokin/status/2136301794653564990
- Poster had not yet confirmed it on real hardware (24 December 2026 21:48 CT). https://x.com/yukizokin/status/2136307958279749779
- Points to the same place in the Japanese Developer’s Documentation v2.50. https://x.com/yukizokin/status/2136313257342492739
- 4-bit (16-color) textures with a palette give 4× transfer speed and 4× texture capacity compared with 16-bit (32,768-color) textures; the manuals say this mode cannot use Gouraud. https://x.com/yukizokin/status/2136858325396722121

@zeronecool, 25 December 2026 09:39 CT (translated): uses this method on town textures in a homebrew Saturn game; Gouraud shaded correctly on real hardware; Jo Engine has `jo_sprite_add_4bits_lut`; VRAM use is about a quarter of RGB. https://x.com/zeronecool/status/2136487086609912119

SGL manuals: [`software/sgl.md`](../software/sgl.md).
