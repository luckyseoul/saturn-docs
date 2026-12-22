# Testing the 4 MB demos

Both titles were built with SH-2 GCC 13.2, binutils 2.46, Python 3.14.4, NumPy 2.4.4, SciPy 1.17.1 and Pillow 12.2.0. A second build in an empty directory reproduced both CUE, ISO and ZIP sets byte for byte. [verify.py](verify.py) checks the Saturn header, initial program, ISO root directory, first-read executable, cue sheet, ZIP entries and 512 audio seek points.

## Playback results

| Test | Vespers | Breakwater |
|---|---:|---:|
| NTSC fields per loop | 3,826 | 3,826 |
| NTSC display lists observed | 2,788 | 3,817 |
| PAL fields per loop | 3,185 | 3,185 |
| PAL display lists observed | 2,321 | 3,177 |
| Most scene commands in one NTSC list | 627 | 380 |
| Unique timeline ticks sampled across tests | 3,246 | 3,831 |
| Peak absolute NTSC PCM sample | 23,011 | 26,762 |
| Peak absolute PAL PCM sample | 22,574 | 26,917 |

[Beetle Saturn](https://github.com/libretro/beetle-saturn-libretro/tree/0094b49fc0c01acb6d6636506559ed6c7378ae1f) ran the first executable from the ISO through a reset-vector fixture. The trace covers initialization, all eight shots, the return to the opening and a separate controller run. The counter measures submitted work. A field can reuse a frame when a list takes longer to build or draw. Vespers runs at about 30 updates per second in the heavier NTSC apparition shots.

The fixture reads nine columns from the host field counter and high work RAM. They record field index, shot or boot state, timeline tick, update number, list length, build time in timer ticks, pad bits, cartridge ID and the XOR of three words read from the current particle block. The sampled values matched across repeated visits to each tick, including after rewind. This is a spot check of the cache. The separate startup probe checks for aliased addresses at the ends of all eight 512 KiB regions. Bus timing uses settings from [libyaul's DRAM cartridge initialization](https://github.com/yaul-org/libyaul/blob/e509124d99ac36bda2ea4149b817cecd19068277/libyaul/scu/bus/a/cs0/dram-cart/dram-cart.c).

Both programs recognized ID `0x5C`. Each halted at the requirement screen with an empty slot, 1 MB RAM or backup memory. Those runs reported IDs `0xFF`, `0x5A` and `0x21` respectively. The program checks the ID before the first write to expansion RAM. The pad runs exercised all eight controls, paused audio and resume.

[Yabause](https://github.com/libretro/yabause/tree/80f30ebb54f5799b5eab577cef4fffb94c9f5ece) booted both CUEs using its high-level BIOS. The test samples each shot, checks stereo output and compares the palette at the end with the opening. Both returned to their titles. Physical-console loading, cartridge behavior and timing remain untested.

## Repeat the tests

From [demos/ram](../), with the [build dependencies](../README.md#build-and-verify) installed, run the commands below. Supply the paths of the two libretro shared libraries. The run needs about 8 GB of scratch space with raw recording enabled. Omit `CAPTURE=1` for the smaller test suite without raw video.

```sh
make -j2 check
sha256sum -c SHA256SUMS
beetle=/path/to/mednafen_saturn_libretro.so
yabause=/path/to/yabause_libretro.so
run=$(mktemp -d)
CAPTURE=1 tests/run.sh "$beetle" "$yabause" "$run"
```

[run.sh](run.sh) uses the [shared headless host](../../afterglow/tests/play.py). [audit.py](audit.py) checks the traces, controller behavior, images and stereo sound. No BIOS files ship with either demo.

## Recordings

The two MP4s show one full NTSC loop each, trimmed at the shot boundary after cartridge preparation. Each uses all 3,826 captured fields at about 59.83 Hz, including repeated frames. The game image is 320 × 224. Nearest-neighbor scaling makes each source pixel four pixels wide and four high in the 1280 × 896 video. The audio comes from the emulator's 44.1 kHz stereo stream. The eight chapter times follow the measured shot changes.

Use FFmpeg with libx264 and AAC, ffprobe and Pillow with animated WebP support. The first command replaces the recordings and previews in `media/`. The second fully decodes both movies, verifies chapter and audio timing, and compares eight decoded frames per film to the raw NTSC captures. Running the second command without a path checks the release media alone.

```sh
python3 tools/record.py "$run"
python3 tests/media.py "$run"
```

Both release recordings passed full decode with 3,826 frames and 63.952 seconds of stereo each. The largest mean absolute RGB difference across the eight comparison frames was 4.66 for Vespers and 6.41 for Breakwater on a 0–255 channel scale. Breakwater uses a higher target video bitrate for the fast horizontal motion.
