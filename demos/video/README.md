# ChromaLift · Motion video on a stock Sega Saturn

ChromaLift decodes **320 × 224 video with stereo sound** using two SH-2s, VDP2 and the sound CPU. The SH-2s reconstruct brightness at full resolution and one colour code per 2 × 2 square. VDP2 enlarges the colour layer and adds it to the brightness layer in 24-bit RGB. This leaves the CPUs free to predict motion and repair fine detail. The player needs neither expansion RAM nor an MPEG cartridge.

| Big Buck Bunny · 24 fps | Vespers · 25 fps PAL | Breakwater · 15 fps |
|:---:|:---:|:---:|
| [![Flowers and grass in the meadow](media/BUNNY24.png)](media/BUNNY24.mp4?raw=true) | [![The iris in Vespers](media/VESPERS25.png)](media/VESPERS25.mp4?raw=true) | [![A fast pan across the platform](media/BREAK15.png)](media/BREAK15.mp4?raw=true) |

**[How ChromaLift works](../../software/chromalift.md)** · [Tests and timings](tests/README.md) · [Offline player and pixel inspector](watch.html) · [File checksums](SHA256SUMS)

## Watch or play

Each MP4 records the output of the Saturn player in Beetle Saturn, including its stereo mix. The 25 fps clip uses the PAL clock. The others use NTSC. Fourfold nearest-neighbour scaling preserves the pixel grid. For a lossless still, use the PNGs above. **Breakwater and Vespers contain flashes. Vespers also contains horror imagery.**

| Recording | Saturn disc | Duration | Stream with sound | What to look for |
|---|---|---:|---:|---|
| [Big Buck Bunny · 24 fps](media/BUNNY24.mp4?raw=true) | [BUNNY24.zip](dist/BUNNY24.zip) | 30 s | 215.2 KB/s | Gradients, fur and fine grass in the original film sample |
| [Breakwater · 15 fps](media/BREAK15.mp4?raw=true) | [BREAK15.zip](dist/BREAK15.zip) | 16 s | 277.9 KB/s | More bytes per picture during fast motion |
| [Breakwater · 24 fps](media/BREAK24.mp4?raw=true) | [BREAK24.zip](dist/BREAK24.zip) | 16 s | 282.0 KB/s | The same pan with smoother motion |
| [Vespers · 25 fps PAL](media/VESPERS25.mp4?raw=true) | [VESPERS25.zip](dist/VESPERS25.zip) | 16 s | 263.3 KB/s | Dark tones and a bright iris, usually two fields per picture |
| [Vespers · 30 fps](media/VESPERS30.mp4?raw=true) | [VESPERS30.zip](dist/VESPERS30.zip) | 30 s | 252.7 KB/s | Stained glass, moving figures and the tightest CPU budget |

To compare the clips offline, open [watch.html](watch.html) in a local checkout. Select a recording, then scroll to **Inside one pixel**. Click or move the cursor with the arrow keys to inspect the exact indices and colours from frame 360 of BUNNY24.

To play a disc, extract its ZIP and keep the CUE and ISO together. Put one folder per title on a Fenrir card, or under `/SAROO/ISO/` on SAROO. In an emulator, load the CUE. Each movie starts automatically and loops. **Physical console boot and timing remain unverified.** All five discs completed both NTSC and PAL emulator tests with zero late pictures. The [stress tests](tests/README.md#load) show where the margin runs out.

Press **C** on controller 1 to toggle the performance meter. `F` counts frames, `LATE` counts missed presentation deadlines, `M%` and `S%` show the share of a frame spent on each SH-2 and `BKB` gives the compressed data left in the buffer. A solid red screen means the drive rejected the disc, blue means the player could not find `MOVIE.VID` and yellow means it rejected the stream. The player has no pause or seek controls.

## Quick profiles

Run from `demos/video`. For a first encode, try a short section with the default 24 fps profile.

```sh
./encode.sh --profiles
./encode.sh input.mp4 MYCLIP 24 "" 0 15
make MYCLIP
```

The result is `dist/MYCLIP.zip`. The command takes `INPUT NAME [FPS] [KB/s] [START] [SECONDS]`. Use a new name of up to 32 uppercase letters, digits or underscores. Omit the optional arguments to encode the whole input at 24 fps. An empty argument keeps that setting’s default. Encoding again with the same name replaces that stream and its reference files.

| FPS argument | Target including audio | Stereo rate | Samples per channel per frame | When to use it |
|---|---:|---:|---:|---|
| `15` | 283 KB/s | 34,560 Hz | 2,304 | More detail per frame or more CPU headroom |
| `24` (default) | 283 KB/s | 32,256 Hz | 1,344 | Film and general use |
| `25` or `pal` | 280 KB/s | 34,000 Hz | 1,360 | 25 fps material on a PAL display |
| `30` | 255 KB/s | 34,560 Hz | 1,152 | Smooth motion on NTSC when the material fits the decode budget |

All profiles also accept `15fps`, `24fps`, `25fps` and `30fps`. The player reads the console’s video standard separately. Selecting `pal` changes the movie cadence without forcing a video mode. The 30 fps profile charges an extra 16 virtual bytes when considering four separate motion vectors for a block. This discourages costly predictions. To experiment, override `MOTION_COST`, which defaults to zero in the other profiles.

Rates are targets in decimal KB/s. The encoder adjusts its search to the footage and the muxer checks individual bursts against a 512 KiB buffer. If a burst exceeds the model, lower the target. A good average alone cannot guarantee smooth playback.

- `SHAPE=fit` preserves the image within a 4:3 display, with black bars where needed. This is the default.
- `SHAPE=fill` crops to fill a 4:3 display.
- `SHAPE=stretch` uses the whole raster for material already framed for the Saturn, such as the captures below.

### Recreate the four new samples

These use the existing [Saturn RAM demo captures](../ram/README.md). The player on each new disc reads compressed video from the CD.

```sh
export SHAPE=stretch
./encode.sh ../ram/media/Breakwater.mp4 BREAK15   15  "" 16 16
./encode.sh ../ram/media/Breakwater.mp4 BREAK24   24  "" 16 16
./encode.sh ../ram/media/Vespers.mp4    VESPERS25 pal "" 32 16
./encode.sh ../ram/media/Vespers.mp4    VESPERS30 30  ""  0 30
make BREAK15 BREAK24 VESPERS25 VESPERS30
```

The original `BUNNY24.VID` is unchanged so it can serve as a compatibility check. Its disc includes the current player.

## Build and test

- To encode, use Bash, FFmpeg with ffprobe, Python 3.10+ and GCC with OpenMP on an x86 host with AVX2 and FMA. The encoder keeps the source and working planes in memory, roughly 0.45 MB per frame. For longer movies, [train once and encode in spans](../../software/chromalift.md#long-movies).
- To build a disc, use GNU Make 4.3+, big-endian SH-2 GCC with libgcc, GNU 68000 binutils, Python and genisoimage. The defaults are `CROSS=sh-elf-` and `M68K=m68k-linux-gnu-`. The build uses the repository’s [disc builder](../afterglow/tools/disc.py) and [IP source](../../files/IPGNUSRC.zip).
- To verify the published ZIPs without cross-compilers, use a C11 host compiler, Make, Python, NumPy and sha256sum. For playback tests, set `CORE` to the absolute path of your Beetle Saturn libretro core. See the [test guide](tests/README.md).

```sh
make verify          # check the distributed files and decode every picture on the host
make check-profiles  # encode short test clips with all four presets
make                 # rebuild a disc for every movies/*.VID
make check           # run the rebuilt discs and the diagnostic player in Beetle Saturn
make check-gray      # run the same grayscale clip through both decoder paths
tests/run.sh MYCLIP  # compare a fresh encode against its source references
```

## Picture quality

The encoder refits the palette of each scene after motion and patch selection. These measurements compare the same decoded indices before and after fitting. RGB PSNR is measured against the scaled source across the whole clip. The new colours cost **zero additional stream bytes**.

| Clip | Before | After |
|---|---:|---:|
| Breakwater 15 | 25.970 dB | **26.144 dB** |
| Breakwater 24 | 24.836 dB | **24.998 dB** |
| Vespers 25 | 28.099 dB | **28.388 dB** |
| Vespers 30 | 28.920 dB | **29.172 dB** |

<details>
<summary>Earlier comparison with FFmpeg Cinepak and all-intra MPEG-1</summary>

The [original video-decoder revision](https://github.com/luckyseoul/saturn-docs/commit/1d08c2ec58c1681922ecb1da767a057d3a6e514c) included a [side-by-side still](media/comparison.png), [recording](media/capture.mp4?raw=true) and these measurements. They use brightness PSNR and video-only rates. The clips and metric differ from those above. The MPEG-1 figures describe a software all-intra encode.

| Original test | Original Saturn codec | Cinepak | All-intra MPEG-1 |
|---|---:|---:|---:|
| Big Buck Bunny, 24 fps | 42.2 dB at 182 KB/s | 34.4 at 196 | 33.9 at 237 |
| Vespers, first 6 s, 30 fps | 36.6 dB at 121 KB/s | 34.6 at 272 | 30.2 at 250 |
| Breakwater, 10 s, 24 fps | 30.1 dB at 246 KB/s | 26.5 at 260 | 27.0 at 254 |

</details>

## Source guide

| Component | Implementation |
|---|---|
| Motion search, patch training, colour fitting | [enc.c](encoder/enc.c) and [chromalift.h](encoder/chromalift.h) |
| Disc stream, prefetch and audio interleave | [mux.py](tools/mux.py) and [SVID v2 format](../../software/chromalift.md#svid-v2) |
| Buffering, dual-CPU work, page flips and scheduling | [player.c](src/player.c), [player.h](src/player.h) and [cd.c](src/cd.c) |
| Motion copies, patch adds and VDP2 writes | [decode.c](src/decode.c) and [kernels.py](tools/kernels.py) |
| Stereo queue and 68000 ADPCM decoder | [audio.c](src/audio.c) and [sound.s](src/sound.s) |
| Portable decoder and VDP2 reference | [reference.c](tests/reference.c) and [svid.py](tests/svid.py) |

## Credits

Big Buck Bunny © 2008 Blender Foundation, [bigbuckbunny.org](https://www.bigbuckbunny.org/), [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). The excerpt was cropped and re-encoded. Breakwater and Vespers use the picture and sound of the [Saturn RAM demos](../ram/README.md). The recordings and stills show the output of their ChromaLift conversions.
