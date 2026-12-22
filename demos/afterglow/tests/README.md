# Reproducing the checks and recording

Run all commands from [demos/afterglow](../). `make check` verifies the disc layout and shadow-ray predicate without an emulator. To check just the release media, install FFmpeg with ffprobe, Pillow with WebP support and NumPy, then run the following.

```sh
sha256sum -c SHA256SUMS
python3 tests/film.py
```

The film check decodes the full H.264 video and AAC soundtrack. It checks the MP4 chapters, duration, channel count, preview animation and eight decoded frames against lossless emulator stills. To measure encoding error it reduces each decoded frame to 640 × 448 using area averaging. The largest mean absolute RGB error among those eight samples was 3.24 on a 0–255 scale.

## Emulator runs

The tested Linux x86-64 libretro cores were [Beetle Saturn at 0094b49](https://github.com/libretro/beetle-saturn-libretro/tree/0094b49fc0c01acb6d6636506559ed6c7378ae1f) and [Yabause at 80f30eb](https://github.com/libretro/yabause/tree/80f30ebb54f5799b5eab577cef4fffb94c9f5ece). Supply their shared-library paths. The following commands run the full suite and write the film to a separate directory. Allow about 7 GB of temporary space. Omit `CAPTURE=1` for a much smaller test run without raw video.

```sh
beetle=/path/to/mednafen_saturn_libretro.so
yabause=/path/to/yabause_libretro.so
run=$(mktemp -d)
STRESS=1 CAPTURE=1 tests/run.sh "$beetle" "$yabause" "$run"
python3 tools/film.py "$run/show" --compare "$run/compare" --out "$run/film"
```

The optional `STRESS=1` run adds 11,630 fields of repeat, previous, next and unattended playback. It checks that the second SH-2 starts on all six visits to the finale and that the update counter keeps advancing across three visits to the interlaced scene.

[play.py](play.py) hosts each core headlessly. Yabause uses its own high-level BIOS and reads the CUE, IP and first program from the disc. Its checks sample each chapter, both display geometries, the return to the title and stereo audio. Beetle uses a small test reset vector and loads the first executable from its ISO extent into work RAM. The secondary reset path dispatches the slave entry vector. This isolates the program from the retail BIOS boot process. Both cores run the same Saturn program. The fixture is confined to the test process.

To exercise a normal Beetle boot separately, supply a directory containing your own compatible firmware. The direct-program trace is unavailable in this mode.

```sh
IPL=/path/to/firmware EVERY=120 python3 tests/play.py "$beetle" 8500 "$run/boot"
```

## Observed results

| Check | Result |
|---|---|
| NTSC, first title to next title | 7,181 fields, 120.002 seconds to the nearest millisecond |
| PAL, same interval | 5,991 fields, about 120 seconds |
| VDP1 high-water mark | 1,001 commands before the end marker in a 1,792-entry bank |
| SCU DSP | No checked mismatches in Vermilion |
| Dual SH-2 | Worker remained active throughout Supernova |
| Pad | Previous, next, repeat, resume and all seven comparisons passed |
| Second build | Identical CUE, ISO, ZIP, NTSC raw pixels and PCM recording |
| Physical console | Pending |

The counters in [main.c](../src/main.c) and [audit.py](audit.py) measure completed update iterations per emulated field. During each active scene, after the entry sample, the counter advanced once per recorded field. Arcology intentionally holds its scroll for a full pair. Fade and scene-load intervals are separate. This is an emulator observation. It does not measure hardware throughput.

The trace columns are field number, scene ID, scene time in sixtieths, update count, VDP1 command count, build ticks, pad mask, elapsed ticks and diagnostic. IDs 0–7 are active chapters. Larger IDs mark startup and loading. The diagnostic normally holds the sequencer step. In Vermilion it holds `0x40000` plus the number of DSP mismatches. In Supernova it holds visible faces plus 10,000 while the second SH-2 is active.

## Recording method

The [film](../media/Afterglow.mp4) comes from the NTSC Beetle run. The capture path takes RGB output and 44.1 kHz stereo directly from the core. It crops the overscan border, doubles the 320 × 224 material to 640 × 448 and preserves the full 640 × 448 interlaced scene. [film.py](../tools/film.py) checks alternate field pairs against the moving train and keeps each complete pair for two fields. This preserves both sets of scanlines without mixing two train positions.

The cut spans fields 29 through 7,209 inclusive. It runs from the first title cue to the next. The encoder scales every source pixel by an integer factor to 1920 × 1344 with square pixels. It uses two-pass libx264 at 2,633/44 frames per second and AAC stereo. All motion, titles, transitions and music come from the Saturn program. The [player](../watch.html) offers a separate wipe between lossless frames with and without C held at the same instant. The encoded film itself is one uninterrupted loop.

## Console checks still needed

On a physical machine, verify a cold start with a homebrew-compatible loader and no RAM expansion, uninterrupted stereo playback, and return to the opening after two loops. Check that both halves of the dial and floor display together, the line tint changes smoothly, and the display regains sync on both sides of Arcology. Try the pad controls and compare the shadows in Penumbra. Record the console revision, region, launch method and video chain with any result.
