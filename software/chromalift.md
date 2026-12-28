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

Multibyte fields are big-endian. [player.h](../demos/video/src/player.h) defines the header, [reference.c](../demos/video/tests/reference.c) implements a portable decoder and [svid.py](../demos/video/tests/svid.py) reconstructs the VDP2 output.

| Byte offset | Layout |
|---:|---|
| 0 | `SVID`, then 32-bit version 2 |
| 8 | Width and height, two 16-bit values, fixed at 320 and 224 |
| 12 | Seven 32-bit words for fps, picture count, audio Hz, samples per picture per channel, SCSP pitch, body sectors and audio lead |
| 40 | Four 16-bit window edges `x0 y0 x1 y1`, with the right and bottom edges exclusive |
| 48 | 32-bit initial sector count, zero selects the original 80 sectors |
| 52 | 32-bit zero-chroma flag, zero selects ordinary colour decoding |
| 2,048 | 256 grayscale words, each `00 BB GG RR` |
| 3,072 | Six luma books followed by two colour books, 256 patches of 16 bytes per book |
| 36,864 | Picture chunks begin at sector 18. Pad the last sector with zeros |

Offsets 48 and 52 use previously zero-filled space. Existing v2 samples decode with the default settings. Use the current player for streams that depend on a larger preload or the new rates.

Each chunk begins with a 32-bit total size, 16-bit flags and a 16-bit audio length. Bit zero introduces a new 1,024-byte colour palette and 256 lift bytes. The first chunk always supplies these tables. Audio follows, then the picture. Each stereo block occupies `samples_per_frame + 8` bytes, with one predictor and index per channel. The first chunk carries five blocks. Later chunks carry one each. Only the end of the entire stream needs silent lookahead. A chunk must be word aligned and smaller than the 24-sector mirror.

A picture begins with fourteen 16-bit row offsets relative to the start of the offset table. The first is 28. Each row must produce exactly twenty blocks. Read the following opcodes as hexadecimal.

| Byte | Meaning |
|---|---|
| `0n` | Keep `n + 1` blocks from two pictures ago |
| `1n` | Copy `n + 1` blocks from the previous picture |
| `2q`, `3q` | Reuse the row’s last motion vector for one 16 × 16 block, initially (0, 0) |
| `4q`, `5q` | Read a signed pair of bytes for a new 16 × 16 vector in half-pixel units |
| `6q`, `7q` | Read four vectors, one for each 8 × 8 quarter |
| `8q`, `9q` | Intra block with sixteen flat 4 × 4 luma values |

For a predicted or intra block, `q` marks luma quarters with corrections, most significant bit first. Each selected quarter carries four two-bit counts. Count three reads its length from a shared extra byte in the range 3–6. The patch numbers follow, using the finest requested stages in coarse-to-fine order. An odd high nibble adds a colour descriptor. Each colour quarter can keep the prediction, use the fine patch, use both patches, or start from a flat code and apply the coarse patch.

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
