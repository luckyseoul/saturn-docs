# Motion video on a stock Saturn

A codec, a player and an encoder, work in progress. 320 × 224 in 24-bit colour with stereo sound. No RAM or MPEG cartridge. The stream averages 283 KB/s at most, sound included, so a double-speed drive, Fenrir and SAROO can all feed it.

**It has only run in emulators.** Physical-console boot and timing are untested.

[Captured output with sound](media/capture.mp4?raw=true): 30 seconds of film material, then 10 seconds of a near worst case. [Side by side with Cinepak and still-frame DCT](media/comparison.png).

## Play

Extract one ZIP, keep the CUE and ISO together and put the folder on the SD card. SAROO looks in `/SAROO/ISO/`.

| Disc | Content | Expect on a console |
|---|---|---|
| [BUNNY24](dist/BUNNY24.zip) | 30 s at 24 fps | No late frames |
| [VESPERS30](dist/VESPERS30.zip) | 30 s at 30 fps from the [Vespers](../ram) demo, with flashes | Late frames. It is there to find the limit |

**C** shows the load: `F` frame, `LATE` late frames, `M%` and `S%` main and second SH-2, `BKB` kilobytes buffered. In Beetle Saturn the Bunny disc averages 48 and 50. The console's numbers divided by those give the real difference in speed.

A plain colour means the player stopped. Red: the drive does not accept the disc. Blue: no `MOVIE.VID`. Yellow: `MOVIE.VID` is not a movie for this player.

## Work on it

Needs GNU Make 4.3, big-endian SH-2 GCC with libgcc, GNU 68000 binutils, genisoimage and Python 3.10 with NumPy. Encoding also needs ffmpeg and GCC with OpenMP. Run everything from `demos/video`.

```sh
make                                      # player, then a disc for every file in movies/
SHAPE=stretch ./encode.sh ../ram/media/Breakwater.mp4 BREAK24 24 283 6 5
make BREAK24                              # dist/BREAK24.zip
make slow PERCENT=28 MOVIE=BUNNY24        # dist/SLOW.cue, a player with slower CPUs
```

The top of [encode.sh](encode.sh) explains its options. Films need only the input and a name: they keep their shape, and the window hardware draws the black bars.

| File | What it does |
|---|---|
| [src/player.c](src/player.c) | Buffering, page flips, sharing rows between the CPUs |
| [src/decode.c](src/decode.c) | The whole block decoder |
| [tools/kernels.py](tools/kernels.py) | Writes the SH-2 assembly: motion copies, patch adds, block output |
| [src/audio.c](src/audio.c), [src/sound.s](src/sound.s) | Sound queue and clock, ADPCM decoder for the 68000 |
| [src/cd.c](src/cd.c) | CD block driver |
| [encoder/enc.c](encoder/enc.c) | Motion search, patch training, rate control |
| [tests](tests) | Checks and results |

## How the hardware is used

| Fact and source | What it leads to |
|---|---|
| VDP2 adds two scroll screens in 24-bit colour and can enlarge one ([ST-058](../../files/ST-058-R2-060194.pdf)) | Brightness on NBG0, half-resolution colour on NBG1. The chip does the RGB conversion and the colour scaling |
| Giving up half the cache leaves 2 KB of on-chip RAM per SH-2 ([sh7604.pdf](../../files/sh7604.pdf), 8.5.4) | Blocks are built there. The CPUs take rows from opposite ends of the picture |
| Consoles are slower than Mednafen, worst with multiplies and code outside the cache ([Jo Engine notes](../../files/joengine/emulators_and_console.md)) | No multiplies and no bit-by-bit parsing. Corrections are 4 × 4 patches added four pixels at a time |
| 32-bit VDP2 writes need matching free slots in both halves of a bank ([quirks](../../reverse-engineering/quirks.md)) | Four picture buffers, one per bank, with matching slots |
| Sega advises at most 290 KB/s for a movie ([Cinepak manual](../../files/ssddv1-en/e/e01/hon/p015.htm)) | The encoder plans for that and the player's 512 KB buffer |
| The 68000 has its own RAM | It decodes the sound. That leaves about 1% of one SH-2 |

VDP1, the SCU DSP and SCU DMA are unused.

## Picture quality

Brightness signal against the source, in dB, with one script for every codec. Rates are for the picture alone. Cinepak is ffmpeg's encoder. Still-frame DCT is MPEG-1 without motion, close to what the PlayStation decodes.

| Clip | This | Cinepak | Still-frame DCT |
|---|---|---|---|
| Big Buck Bunny, 24 fps | **42.2** at 182 KB/s | 34.4 at 196 | 33.9 at 237 |
| Vespers, 30 fps, first 6 s | **36.6** at 121 KB/s | 34.6 at 272 | 30.2 at 250 |
| Breakwater, 24 fps, 10 s | **30.1** at 246 KB/s | 26.5 at 260 | 27.0 at 254 |

Breakwater pans fast over unfiltered textures, which motion prediction can barely follow.

## Limits

- Full screen at 30 fps leaves no margin for a real console. See the [load table](tests/README.md#load).
- Frame rates are 24 and 30.
- The encoder trains one set of 1,536 brightness and 512 colour patches per movie. The clips here last 10 to 30 seconds. A long film sharing one set will look worse.
- The encoder keeps the clip in memory, about 0.45 MB per frame, and needs 2 to 5 minutes for 30 seconds of video on two cores.
- The player loops one movie. No pause or seek.

## Stream

`MOVIE.VID` is big-endian. Sector 0 holds the `Header` of [player.h](src/player.h). Next come 1 KB of brightness palette, 24 KB of brightness patches and 8 KB of colour patches. Frames start at sector 18. Each is a chunk: size, flags, sound length, a colour palette and lift table after a cut, IMA ADPCM sound four frames ahead, then the picture.

A picture starts with 14 row offsets, so either CPU can start at any row. A row is a list of bytes:

| Byte | Meaning |
|---|---|
| `0n` | Keep n + 1 blocks from two frames ago, already in this buffer |
| `1n` | Copy n + 1 blocks from the last frame |
| `2q` to `5q` | One half-pixel motion vector for 16 × 16: `2` and `3` repeat the last one, `4` and `5` bring a new one |
| `6q` `7q` | Four vectors for 8 × 8 |
| `8q` `9q` | Sixteen flat 4 × 4 blocks |

`q` marks the 8 × 8 quarters that carry patches. An odd first digit adds a byte of colour patches. Each quarter has a byte with four 2-bit patch counts, then the patch numbers.

VDP2 can only add, so NBG0 holds the brightness minus the lift of the colour above it. The encoder keeps that from going below zero.

## Credits

Big Buck Bunny is © 2008 Blender Foundation, [bigbuckbunny.org](https://www.bigbuckbunny.org), under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). It is cropped and re-encoded here.
