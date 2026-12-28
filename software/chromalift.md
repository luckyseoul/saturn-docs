# ChromaLift · Video with two VDP2 scroll screens

[Play the five examples](../demos/video/README.md) · [Inspect a pixel offline](../demos/video/watch.html) · [Measurements and test procedure](../demos/video/tests/README.md)

ChromaLift is this project’s name for a way to turn brightness and colour indices into RGB on the Saturn. The decoder uses **one brightness byte per pixel and one colour byte per 2 × 2 square**. The colour byte selects both an RGB addition and a small brightness subtraction called the *lift*. With the subtraction done in advance, VDP2 can finish the conversion using its ordinary additive colour calculation.

| NBG0 · brightness after subtraction | NBG1 · colour enlarged 2× | VDP2 · sum |
|:---:|:---:|:---:|
| ![Grayscale layer with the lift subtracted](../demos/video/media/NBG0.png) | ![Colour contribution from the second screen](../demos/video/media/NBG1.png) | ![Combined meadow picture](../demos/video/media/BUNNY24.png) |

All three pictures come from frame 360 of `BUNNY24.VID`. The [offline inspector](../demos/video/watch.html#inspector) reads the two original index planes and their lookup tables. You can follow the calculation at any pixel without sampling a compressed screenshot.

## One pixel

Colour differences can be negative. VDP2 can add two screens, so the encoder shifts the three colour differences up together until each fits in an unsigned palette entry. It compensates by taking brightness out of the first screen. The lift is measured in **luma codes**. The RGB addition is measured in **display levels**. A lookup table converts between the two.

At pixel **(160, 112)** in the picture above, the decoder recovers luma code 151 and colour code 42. The scene’s lift for code 42 is 101.

```text
SH-2     151 − 101 = 50                 index written to NBG0
NBG0     gray[50]  = ( 40,  40, 40)
NBG1     rgb[42]   = (147, 125,  1)
VDP2     displayed = (187, 165, 41)
```

More generally, for pixel `(x, y)` and channel `k`,

```text
c       = C[floor(y/2), floor(x/2)]
index   = Y[y,x] − lift[c]
gray[i] = clamp(round((i − 16) × 255 / 219), 0, 255)
out[k]  = min(255, gray[index] + rgb[c,k])
```

The luma code preserves edges inside each 2 × 2 group. All four pixels share a colour contribution. This can soften a narrow coloured edge even where its brightness remains sharp. The display uses 24-bit palette entries and saturates each channel independently. It does not store a 24-bit source pixel at every position.

### Why the subtraction is safe

The encoder must keep `lift[c] ≤ Y` at **every use** of that colour code in the scene, including the hidden parts of letterboxed blocks. The SH-2 subtracts four bytes in one 32-bit word. A borrow between neighbouring bytes would change the wrong pixel. A separate bound, `lift[c] ≤ 127`, lets the SH-2 read two identical lift bytes with a sign-extending word load.

Each CPU keeps the 256 duplicated lifts in 512 bytes of on-chip RAM. The base pointer sits halfway through the table. A signed byte load turns codes 128–255 into negative offsets, so the upper half of the code range lives just before the pointer. [decode.c](../demos/video/src/decode.c) prepares this layout and [kernels.py](../demos/video/tools/kernels.py) emits the packed writes.

## Fitting the palette

[The encoder](../demos/video/encoder/enc.c) averages chroma over each 2 × 2 group, rotates the two chroma axes to suit the scene and quantizes each axis to 16 levels. The two four-bit indices form one colour code. Motion search and patch selection run against reconstructed reference pictures, using the decoder’s rounding and packed arithmetic.

Once the last picture of a scene is encoded, the index planes are fixed. The encoder can still change what VDP2 displays. For each colour code it groups visible source pixels by reconstructed luma, saving a count and three channel sums for each of the 256 possible luma values. It keeps the smallest luma observed anywhere as the safety bound.

For each legal lift, [chromalift.h](../demos/video/encoder/chromalift.h) finds the best red, green and blue additions independently. When an addition increases from `a − 1` to `a`, the change in squared error over the still-unsaturated samples is

```text
2 × sum(gray − source) + (2a − 1) × count
```

A bin leaves this sum as soon as a larger offset can no longer change its displayed value. Scanning the offsets in order therefore handles saturated highlights exactly. The old palette entry wins an equal-error tie. This minimizes squared RGB error **for these fixed indices, lift bounds and grayscale table**. Motion, the scene boundaries and the patch books still depend on search heuristics. The per-scene table stays exactly 1,280 bytes. See the [measured changes](../demos/video/README.md#picture-quality) and the [exhaustive comparison](../demos/video/tests/palette.c).

## One picture per VRAM bank

A 512 × 256 indexed bitmap fills a 128 KiB bank. The two screens use different regions of that same bitmap. Their starting addresses change together on a page flip.

```text
                    320                 480  512 bytes
       ┌────────────────────────┬───────────┬───┐
     0 │                        │  C 160×112│   │
       │  Y − lift              │           │   │
   112 │  320×224               ├───────────┘   │
       │                        │               │
   224 ├────────────────────────┘               │
       │                unused                  │
   256 └────────────────────────────────────────┘
```

The two active planes use 89,600 bytes. Each of four VRAM banks holds a complete page, so the display can read one while the player prepares up to three others. NBG0 reads at unit scale. NBG1 starts at column 320 and advances by half a source pixel horizontally and vertically. The window clips both screens to the active picture and shows the black back screen outside it.

| Setting in [player.c](../demos/video/src/player.c) | Purpose |
|---|---|
| `RAMCTL = 0x2300` | Split both VRAM halves into banks and select 1,024 entries of 24-bit colour |
| `CHCTLA = 0x1212`, `BMPNA = 0x0100` | Two 512 × 256 bitmaps with 256 entries each, using separate palettes |
| `BGON = 0x0303` | Enable both screens and keep index zero opaque |
| `PRINA = 0x0304`, `CCCTL = 0x0101` | Put NBG0 in front and add the NBG1 colour |
| `MPOFN = k × 0x11` | Point both screens at bank `k` |
| `CYCA0L` through `CYCB1L` | Use `0x4455` on the visible page and `0xffff` elsewhere. The other four slots remain `0xeeee` |

The free CPU slots must line up across the two banks of a pair for 32-bit writes. See the [console quirks](../reverse-engineering/quirks.md) and the local VDP2 manual on [access cycles](../files/ssddv25/segahtml/hard/vdp2/hon/p03_35.htm), [colour RAM](../files/ssddv25/segahtml/hard/vdp2/hon/p03_40.htm), [bitmaps](../files/ssddv25/segahtml/hard/vdp2/hon/p04_90.htm), [colour calculation](../files/ssddv25/segahtml/hard/vdp2/hon/p12_11.htm) and [its controls](../files/ssddv25/segahtml/hard/vdp2/hon/p12_14.htm).

### Grayscale movies

When every source pixel has equal red, green and blue, the encoder uses colour index zero throughout. The muxer marks the stream only if **every** span makes that guarantee. The player clears both colour references and the four VRAM pages, skips colour motion copies and leaves the colour plane untouched. It still applies the scene’s lift and RGB addition for index zero. Even a grayscale scene can benefit from a small nonzero lift.

The ordinary colour path can decode the same payload. A portable decoder in the tests verifies that every flagged frame actually has zero for every colour index. This is useful for comparing performance without changing any encoded pictures.

## Timing and sound

- The picture has 20 × 14 blocks of 16 × 16 pixels. The two SH-2s claim whole rows from opposite ends. A handshake resolves simultaneous claims on the middle row. Each CPU uses half its cache as 2 KiB of work RAM. See [SH7604 §8.5.4](../files/sh7604.pdf) and the [row ownership test](../demos/video/tests/claims.py).
- Two work RAM reference pictures alternate. A block can reuse the pixels already in its buffer from two pictures ago or copy the last picture. For moving blocks the decoder predicts at half-pixel luma precision, then adds learned 4 × 4 corrections. Colour prediction copies the nearest colour samples. Book entries are packed so one 32-bit addition applies four corrections.
- The CD ring holds 256 sectors, with the first 24 mirrored after the end. Even a chunk crossing the wrap can be read through a single pointer. [mux.py](../demos/video/tools/mux.py) walks actual chunk sizes backwards at 290,000 bytes/s, allowing for three initial pictures, a 64 KiB reserve and sector rounding. See [Sega’s movie guidance](../files/ssddv1-en/e/e01/hon/p015.htm). For VESPERS25 this selects 160 sectors, twice the usual startup fill.
- After three pictures are ready, the player rounds each presentation time to the nearest vertical blank. It uses the console’s field clock and the movie’s own frame rate. At 25 fps on PAL the first picture gets two fields. The small difference between the field clock and exactly 50 Hz occasionally produces a one-field picture. A missed deadline increments `LATE` and the player displays the picture in order.
- The SH-2 queues stereo IMA ADPCM four pictures ahead. The [68000](../demos/video/src/sound.s) decodes into a 12-block ring for two SCSP voices. [audio.c](../demos/video/src/audio.c) checks each wrap against elapsed fields and nudges both voices’ pitch together to limit clock drift. VDP1, the SCU DSP and SCU DMA are unused.

## SVID v2

This section describes one `.VID` file. On a Saturn disc the player reads it as `MOVIE.VID`. Disc packaging is separate from the stream format. All integers are **big-endian** and unsigned unless marked signed. All offsets and lengths count bytes unless marked as sectors. Pictures, rows, patches and table indices start at zero.

The [muxer](../demos/video/tools/mux.py) writes the stream. The [portable C decoder](../demos/video/tests/reference.c) reconstructs both index planes. The [Python reader](../demos/video/tests/svid.py) applies the display tables and decodes the sound.

### File layout

One sector holds 2,048 bytes. The first 18 sectors contain the header and the tables shared by every picture. The file length is exactly `(18 + body_sectors) × 2048`.

| Offset | Bytes | Field | Value or meaning |
|---:|---:|---|---|
| 0 | 4 | Magic | ASCII `SVID` |
| 4 | 4 | Version | 2 |
| 8 | 4 | Raster | Two 16-bit words, 320 then 224 |
| 12 | 4 | `fps` | Integer pictures per second |
| 16 | 4 | `frames` | Number of pictures, at least one |
| 20 | 4 | `rate` | Stereo sample rate per channel in Hz, `fps × spf` |
| 24 | 4 | `spf` | Samples per picture per channel |
| 28 | 4 | `pitch` | Initial SCSP pitch register value, zero extended |
| 32 | 4 | `body_sectors` | Sector count after the fixed 18 sectors |
| 36 | 4 | `lead` | Four audio blocks of lookahead |
| 40 | 8 | Window | Four 16-bit edges `x0 y0 x1 y1`, with `0 ≤ x0 < x1 ≤ 320` and `0 ≤ y0 < y1 ≤ 224` |
| 48 | 4 | `preload` | Zero selects 80 sectors. Explicit values range from 80 to 256 |
| 52 | 4 | `zero_chroma` | 0 for general decoding, 1 guarantees every reconstructed colour index is zero |
| 56 | 1,992 | Reserved | Write zeros |
| 2,048 | 1,024 | Grayscale palette | 256 words `00 BB GG RR` with equal R, G and B |
| 3,072 | 32,768 | Patch books | Six luma books numbered 0–5 followed by two colour books numbered 6–7 |
| 35,840 | 1,024 | Reserved | Write zeros |
| 36,864 | Variable | Body | Exactly `frames` consecutive picture chunks followed by zero padding to the next sector boundary |

Offsets 48 and 52 occupy previously reserved space. Old streams with both words zero select the original preload and general decoder. A zero colour index still selects palette entry zero and its lift. Decode all pixels before masking the display to `[x0,x1) × [y0,y1)`. A decoder should use the grayscale table stored in the file. The equation in [One pixel](#one-pixel) describes how this encoder constructs it.

### Playback profiles

These four combinations match [the player’s header checks](../demos/video/src/player.c) and the pitch values produced by the muxer. A profile defines the recorded cadence. The console supplies the independent display clock.

| fps | spf | Hz per channel | SCSP pitch | Bytes per stereo block |
|---:|---:|---:|---:|---:|
| 15 | 2,304 | 34,560 | `0x7A45` | 2,312 |
| 24 | 1,344 | 32,256 | `0x79DA` | 1,352 |
| 25 | 1,360 | 34,000 | `0x7A2B` | 1,368 |
| 30 | 1,152 | 34,560 | `0x7A45` | 1,160 |

The Saturn schedules picture `i` relative to the first presentation field. Use a wide product so long movies preserve the phase.

```text
clock = 3920754 on NTSC or 3271557 on PAL
step  = floor(clock / fps)
field = first_field + floor((i × step + 32768) / 65536)
```

### Picture chunk

Read an 8-byte header, any new tables, the indicated audio bytes and finally the coded picture. There are no gaps between chunks. The size includes the header and any alignment padding.

| Relative offset | Bytes | Meaning |
|---:|---:|---|
| 0 | 4 | Total size, a multiple of 4 strictly less than 49,152 |
| 4 | 2 | Flags, either 0 to reuse the preceding tables or 1 to replace them before this picture |
| 6 | 2 | Audio byte count |
| 8 | 0 or 1,280 | If flags equal 1, read 256 colour words `00 BB GG RR` followed by 256 one-byte lifts |
| `8 + 1280 × flags` | Audio byte count | Contiguous stereo blocks |
| After audio | Remaining bytes | Row offset table, row data and up to three zero bytes |

The first picture must supply tables. Each later replacement starts a scene. The encoder writes an all-intra picture there and forbids references across the boundary. In particular, the next picture cannot reuse a block from two pictures ago. A table change does not reset picture parity or restart the audio. At every use of colour code `c`, enforce `lift[c] ≤ min(127, Y)`.

### Stereo IMA ADPCM

Concatenate the audio portions in picture order. The first chunk carries five blocks and every subsequent chunk carries one. The soundtrack contains exactly `frames` blocks. Discard the four remaining lookahead blocks when exporting audio. The current muxer zero-fills these blocks. Readers must tolerate nonzero lookahead in older files. For example, `BUNNY24.VID` contains 724 blocks and block 720 is nonzero, even though the last picture corresponds to block 719.

Each block holds the complete left channel followed by the complete right channel. Each channel has a signed 16-bit predictor, a one-byte IMA step index in 0–88, one zero byte and `spf / 2` data bytes. Reload the state at the start of each channel block. The predictor seeds the decoder. **The first high nibble produces sample zero.** Decode high nibble then low nibble throughout.

For each nibble `k`, use the 89-entry [IMA step table](../demos/video/encoder/adpcm.c) and integer shifts. The 68000 limits the magnitude before applying the sign.

```text
s = steps[index]
d = s >> 3
if k & 4, add s to d
if k & 2, add (s >> 1) to d
if k & 1, add (s >> 2) to d
d = min(d, 32767)
predictor = clamp(predictor + (−d if k & 8 else d), −32768, 32767)
index = clamp(index + [−1, −1, −1, −1, 2, 4, 6, 8][k & 7], 0, 88)
emit predictor
```

### Rows and block commands

Each picture begins with fourteen strictly increasing 16-bit offsets relative to the first byte of this table. The first offset is 28. A row ends at the next offset, or at the chunk end for row 13. Consume exactly twenty 16 × 16 luma blocks from left to right, each with its corresponding 8 × 8 colour block. Only the last row may have alignment padding.

Keep two reconstructed reference pictures, each containing 320 × 224 luma bytes and 160 × 112 colour bytes. For picture `i`, write into slot `i & 1` and predict from the other slot. The destination still contains picture `i − 2` wherever no new data has been written. Both references store **indices before lift subtraction**. Each row starts with saved motion vector `(0, 0)`.

Read one opcode byte at a time. The digits below are hexadecimal. A run cannot cross the end of the row. Whenever a square is split into four, visit top left, top right, bottom left and bottom right, in that order.

| Byte | Operation and immediate operands |
|---|---|
| `0n` | Retain `n + 1` blocks already in the destination |
| `1n` | Copy `n + 1` collocated blocks from the preceding picture |
| `2q`, `3q` | Predict one 16 × 16 block with the saved vector |
| `4q`, `5q` | Read and save one vector, then predict one 16 × 16 block |
| `6q`, `7q` | Read one vector for each 8 × 8 quarter. Save the fourth vector |
| `9q` | Intra. Read sixteen luma bytes, four per 8 × 8 quarter. Each fills a 4 × 4 square. A colour descriptor of `FF` is required after any luma corrections |

Runs have no further operands. Only explicit vectors update the saved vector. Reject `8q` because it omits the colour descriptor required by an intra block. Values `A0`–`FF` are invalid opcodes.

### Motion and rounding

A vector is two signed 8-bit values `dx, dy` in half-luma-pixel units. For a predicted square of side `n` at luma origin `(x,y)`, form `u = 2x + dx` and `v = 2y + dy`. Require `0 ≤ u ≤ 2(320 − n)` and `0 ≤ v ≤ 2(224 − n)`. Sample the preceding picture at integer origin `(floor(u/2), floor(v/2))` with the same fractional phase throughout the square.

Let `a` be a luma sample there, `b` its right neighbour, `c` the one below and `d` the lower-right sample. Read only neighbours needed by the phase. All divisions below round down.

| `u & 1` | `v & 1` | Luma result |
|---:|---:|---|
| 0 | 0 | `a` |
| 1 | 0 | `(a + b + (i & 1)) / 2` |
| 0 | 1 | `(a + c + (i & 1)) / 2` |
| 1 | 1 | `((a + b) / 2 + (c + d) / 2 + 1) / 2` |

Copy a square of `n/2` colour indices per side from `(floor((u + 2)/4), floor((v + 2)/4))`, with no interpolation.

### Corrections

After prediction or intra fill, decode luma corrections first. Then read colour corrections if bit 4 of the opcode is set.

1. **Luma mask.** The low nibble `q` selects the four 8 × 8 quarters, most significant bit first. Each set bit introduces one descriptor byte for that quarter. Its four two-bit fields, high pair first, give the patch counts for four 4 × 4 squares.
2. **Luma counts.** If any field is 3, read one extra byte in 3–6 immediately after the descriptor. It replaces every 3 in that descriptor. For count `m` consume `m` one-byte patch indices, one from each book `6 − m` through 5 in order. A zero count consumes nothing. Finish this quarter before reading the next descriptor.
3. **Colour.** If present, read one descriptor byte containing four two-bit fields, high pair first, one per 4 × 4 colour quarter. An absent descriptor acts as zero. Consume the operands for each quarter in order.

| Colour field | Bytes consumed | Result |
|---:|---:|---|
| 0 | 0 | Keep the prediction |
| 1 | 1 | Apply the index from book 7 |
| 2 | 2 | Apply a book 6 index then a book 7 index |
| 3 | 2 | Fill with the first byte, then use the second byte as a book 6 index |

Book `b` and index `j` select 16 bytes starting at file offset `3072 + 4096 × b + 16 × j`. Each patch has four rows. For each row, add the patch and destination as **big-endian 32-bit integers modulo 2³²**. Carries between bytes within a row are significant. For example, `10 20 30 FF` plus `00 00 00 01` becomes `10 20 31 00`. Keep this arithmetic separate from the later lift subtraction, where a borrow would be a coding error.

### Check a decoder

The first eight chunk bytes of [BUNNY24.VID](../demos/video/movies/BUNNY24.VID) at offset 36,864 are `00 00 3B FC 00 01 1A 68`. They specify 15,356 bytes total, a new table and 6,760 bytes of sound. The picture begins at byte 44,912. Its first two row offsets are 28 and 548. In hexadecimal, the first command `90` supplies sixteen `10` luma bytes, followed by `FF` and four copies of `A9 30`. The next chunk starts at byte 52,220.

For a whole-stream check, compare both columns of [the release hashes](../demos/video/tests/frames.sha256). For the first hash, append each full luma plane and then its colour plane in row-major order, with no row padding. For the second, append each displayed 320 × 224 picture once in packed RGB order, including the black bars. Exclude field repetitions, the performance meter and the final hold. [The test guide](../demos/video/tests/README.md) covers the separate timing checks.

## Long movies

The [quick profiles](../demos/video/README.md#quick-profiles) keep an entire clip in memory. For a feature, train the patch books on representative material, then reuse them across consecutive spans. This bounds the encoder’s memory use while keeping the disc’s single patch table. Scenes can still have different palettes. A shared book can lose detail on shots absent from the training sample.

The following low-level example uses 320 × 224 packed RGB24 inputs and signed little-endian stereo PCM at 32,256 Hz. The training sample contains 480 frames. The two program spans have 720 frames each. Run from `demos/video` and use a fresh output prefix for each span.

```sh
mkdir -p build movies out
gcc -O3 -march=native -fopenmp -ffast-math encoder/enc.c -o build/enc -lm
gcc -O2 encoder/adpcm.c -o build/adpcm
export SPF=1344 OMP_NUM_THREADS=6
build/enc training.rgb 480 92 6 out/book 24
build/enc first.rgb    720 92 0 out/a 24 out/book.cb 45
build/enc second.rgb   720 92 0 out/b 24 out/book.cb 45
build/adpcm 1344 < soundtrack.pcm > out/all.adp
python3 tools/mux.py out/a out/all.adp 1344 32256 24 movies/FEATURE.VID out/b
make FEATURE
```

A zero pass count with a supplied book freezes training and keeps a common full-screen window. The last number, 45 here, is a search cost. A larger value generally saves space at the expense of detail. The 92 KB/s input guides training. With a frozen book and fixed cost, **measure the resulting rate** on representative scenes before deciding how much fits on a disc.

Start every span on an even picture number, counting from zero, because half-pixel rounding alternates. Each span begins with a fresh intra picture. Frequent intra pictures also keep the decoder’s 16-bit block versions from colliding across a wrap. Concatenating complete `.VID` files would repeat the headers and introduce audio gaps. Pass the additional video prefixes to the muxer in order and provide one continuous ADPCM stream. It checks the books, display window, parity, audio length and buffer limits before replacing the output.

The three stills above use a cropped and re-encoded excerpt of Big Buck Bunny © 2008 Blender Foundation, [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). [Original project](https://www.bigbuckbunny.org/).
