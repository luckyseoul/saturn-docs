# Testing ChromaLift

[Discs and recordings](../README.md) · [Decoder design and stream format](../../../software/chromalift.md) · [Decoded frame hashes](frames.sha256)

All five distribution discs played through in Beetle Saturn with the SH-2 cache fully emulated, JIT disabled and no cartridge. Each disc was tested with the NTSC and PAL clocks and again with an NTSC BIOS cold boot. **No physical Saturn, optical drive or ODE timing result is implied.**

## Results

Each pass covers 2,644 movie pictures. Across the two regional runs, all 11,949 displayed video fields matched the expected 320 × 224 RGB output. Each picture reached the screen in order. Counts include the player’s final hold, which the MP4s omit.

| Disc | Pictures | NTSC fields | PAL fields | Wrong fields | Late pictures |
|---|---:|---:|---:|---:|---:|
| BUNNY24 | 720 | 1,804 | 1,508 | 0 | 0 |
| BREAK15 | 240 | 965 | 807 | 0 | 0 |
| BREAK24 | 384 | 967 | 809 | 0 | 0 |
| VESPERS25 | 400 | 967 | 809 | 0 | 0 |
| VESPERS30 | 900 | 1,805 | 1,508 | 0 | 0 |

For VESPERS25 on PAL, 398 of the first 399 pictures lasted two fields and one lasted a single field. The first picture received two. Both stereo channels were checked at four positions in each recording. The largest absolute offsets measured were **3.1 ms on NTSC** and **4.7 ms on PAL**.

### What the comparisons cover

1. [discs.py](discs.py) opens the ZIPs, checks the cue sheet and Saturn boot header, walks the ISO directory and compares each embedded movie with its `.VID`. The five packages contain one identical player binary.
2. [reference.c](reference.c) independently decodes motion, prediction, patch counts and packed additions to luma and colour indices. [svid.py](svid.py) applies the window, palettes, lifts and saturated addition. [frames.sha256](frames.sha256) records the hash of the complete index stream and the complete RGB stream for each movie, in that order.
3. [check.py](check.py) reads the player’s trace once per field. A four-entry history catches multiple completions in a field. It checks the latest stable work RAM buffer against the portable decoder. An older buffer may already be in use, so this step covered 2,642 of 2,644 pictures on NTSC and 2,637 on PAL. The **screen comparison covers every displayed field** independently of that sampling limit.
4. The checker verifies that every frame accounts for 14 rows, that no picture is skipped and that the last queued presentation is counted. It compares both output channels with the ADPCM reference, or with the original PCM when `--encoder` is set. Silence provides no timing reference. The acceptance threshold is 20 ms with normalized correlation above 0.5.
5. The four newly encoded streams also passed comparison with the encoder’s `.yc` and `.rgb` references for every picture. BUNNY24 uses the unchanged v2 sample and the portable reference. The encoder’s working files for that historical sample are unnecessary.

## Load

Elapsed decode time as a fraction of one frame period on NTSC. The buffer column excludes the first 30 and last 60 frames, where filling and draining dominate. The two rightmost columns count late pictures in separate runs with **each block row** stretched on both CPUs.

| Disc | Mean | 95th percentile | Worst | Minimum buffer | +28% | +40% |
|---|---:|---:|---:|---:|---:|---:|
| BUNNY24 | 47.9% | 61.9% | 70.9% | 291 KiB | 0 | 0 |
| BREAK15 | 47.9% | 55.8% | 60.0% | 157 KiB | 0 | 0 |
| BREAK24 | 64.7% | 74.5% | 82.5% | 156 KiB | 0 | 0 |
| VESPERS25 | 52.7% | 74.5% | 87.0% | 190 KiB | 0 | 0 |
| VESPERS30 | 63.8% | 78.9% | 100.1% | 309 KiB | 0 | 521 |

On PAL, VESPERS25 used 53.0% on average and 87.6% at worst. The minimum buffer was 190 KiB. Neither row delay caused a late frame. The larger initial preload protects the opening burst.

A late picture appears at least one field after its scheduled blank. With three queued pictures, a single frame taking over 100% can still arrive on time. The [Jo Engine measurements](../../../files/joengine/emulators_and_console.md) motivated the 28% stress level. The imposed delay models extra computation only. It cannot reproduce every console cache, bus or drive difference. VESPERS30 is the sample to try when investigating the limit.

The [grayscale check](grayscale.py) uses the same 48-picture moving test pattern twice, changing only the zero-chroma flag. The general decoder averaged 23.4% of the frame period. The grayscale path averaged 17.7%. Both produced identical index and RGB hashes, and all 129 fields in each run matched the same reference.

## Repeat the tests

Run from `demos/video`. Start with a clean checkout to verify the distributed files before rebuilding them. Local builds can differ when toolchains change.

```sh
make verify
make check-profiles
export CORE=/absolute/path/to/mednafen_saturn_libretro.so
make replay
python3 tests/check.py VESPERS25 --release --pal
make check-gray
make check
```

| Command | Coverage |
|---|---|
| `make check-host` | [128 palette fits](palette.c) against exhaustive search, [row ownership](claims.py) including 4,216 states for 14 rows, and the portable decoder build |
| `make verify` | Host checks, [distribution hashes](../SHA256SUMS), ZIP contents and decoded frame hashes. Extracts the verified discs into `build/replay/` |
| `make check-profiles` | [All four presets](profiles.py), exact cut lengths, a one-frame silent black movie, delayed sound, continuous audio over a shared-book join, thread counts and invalid inputs |
| `make check-gray` | Compare both decode paths on the same generated grayscale movie in Beetle Saturn |
| `make replay` | Verification followed by NTSC playback of the extracted releases |
| `make check` | Rebuilt discs, [309 on-machine cases](selftest.c), the [meter and six rejection cases](player.py) and NTSC playback |
| `tests/run.sh NAME` | A fresh encode in `out/NAME` against both video standards, followed by the two NTSC slowdown runs |

A reset stub starts the test program by default. To exercise the boot ROM, point `IPL` to a local directory containing your own `mpr-17933.bin` for the US or European tests. The harness links it into a temporary directory for the life of the core.

```sh
IPL=/path/to/firmware python3 tests/check.py BUNNY24 --release
SHAPE=stretch ./encode.sh ../ram/media/Breakwater.mp4 TEST24 24 "" 16 5
tests/run.sh TEST24
make slow PERCENT=28 MOVIE=VESPERS25
python3 tests/late.py SLOW 25 beetle_saturn_region=Europe
python3 tests/long.py VESPERS30 20 1
```

[long.py](long.py) repeats the stream as one continuous movie and biases the SCSP pitch by the last argument in register steps. The command above ran for ten minutes with a clock error of about 0.07%. All 18,000 pictures arrived on time. The largest absolute sound offset across 12 samples was 19.3 ms against actual presentation times.

## Reproduce the media

```sh
make verify
python3 tests/stills.py
for name in BUNNY24 BREAK15 BREAK24 VESPERS25 VESPERS30
do
    python3 tests/capture.py "$name"
done
```

[stills.py](stills.py) reconstructs the PNGs and the pixel inspector data directly from the movie indices. [capture.py](capture.py) runs the checked disc in the emulator, saves RGB fields and aligned 44.1 kHz stereo PCM, then writes an H.264/AAC file to `build/recordings/`. It checks field counts, dimensions and duration. The field clocks are `3920754/65536` Hz for NTSC and `3271557/65536` Hz for PAL. The capture starts on the first picture. The container’s field rate preserves the actual repeats that show 15, 24, 25 or 30 distinct pictures per second.

## Build record

The distribution was built with SH-2 GCC 14.2.0, SH binutils 2.42 and 68000 binutils 2.46. Tests used Python 3.14.4, NumPy 2.4.4 and FFmpeg 8.0.1.

| File | SHA-256 |
|---|---|
| `player.bin` | `3911357c5589f5803dee6f958480ada7afc0fe790fbe6fbdd131421ed7024b6f` |
| `mednafen_saturn_libretro.so` | `98de64b49c5498c44e504eeded6bce36156b12c1ef88f8dd3d256c0a595575d0` |

For a console report, include the title, video region, drive or ODE and firmware, the `LATE` count near the end, the lowest `BKB` you see and any audible drift. Press **C** twice to show and clear the meter. The automated test found the meter in 32 fields and verified 30 clean fields after it was hidden.
