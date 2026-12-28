# Testing the video player

Built with SH-2 GCC 14.2.0, binutils 2.42, Python 3.13 and NumPy. The host is [Beetle Saturn](https://github.com/libretro/beetle-saturn-libretro/tree/0094b49fc0c01acb6d6636506559ed6c7378ae1f) with full CPU cache emulation. Like the other demos it starts the program from a reset vector, without a BIOS. [Yabause](https://github.com/libretro/yabause/tree/80f30ebb54f5799b5eab577cef4fffb94c9f5ece) booted both discs through its high-level BIOS and showed the right pictures. No console has run this yet.

## Results

| Check | Bunny, 24 fps | Vespers, 30 fps |
|---|---:|---:|
| Frames decoded, compared in memory with the encoder's picture | 720, all equal | 900, all equal |
| Fields with a wrong pixel on the video output, NTSC | 0 | 0 |
| Late frames, NTSC and PAL | 0 | 0 |
| Sound ahead of the picture | 2 to 3 ms | 2 to 3 ms |

A frame counts as late when it appears one field or more after its time. None is ever skipped.

Vespers played twenty times in a row, 18,000 frames in ten minutes, had no late frame. The sound clock was set about 0.07% wrong for that run and the sound stayed within 11 ms of the picture. Without the correction in [audio.c](../src/audio.c) it would have ended about 400 ms off.

## Load

Share of the time a frame may take, and late frames after stretching every block row on both CPUs. The [Jo Engine notes](../../../files/joengine/emulators_and_console.md) measured Mednafen 28% ahead of a console in pure computation.

| Clip | Mean | Worst frame | 28% slower | 40% slower |
|---|---:|---:|---:|---:|
| Bunny, 24 fps | 52% | 76% | 0 late | 0 late |
| Breakwater, 24 fps, 10 s | 69% | 90% | 0 late | 45 of 240 late |
| Vespers, 30 fps | 71% | 126% | 604 of 900 late | 663 of 900 late |

Three pictures wait in VRAM, which is how a frame above 100% can still arrive in time.

## Repeat the tests

`CORE` must hold the path of `mednafen_saturn_libretro.so`. The tests compare with the reference that [encode.sh](../encode.sh) leaves in `out`, so encode a movie first. The example in the [README](../README.md#work-on-it) takes about two minutes:

```sh
SHAPE=stretch ./encode.sh ../ram/media/Breakwater.mp4 BREAK24 24 283 6 5
tests/run.sh BREAK24
```

| File | What it checks |
|---|---|
| [run.sh](run.sh) | Everything below except `long.py`, for one movie |
| [selftest.c](selftest.c) | Every assembly kernel, and the 68000 sound decoder driven into clipping, against plain C on the Saturn itself |
| [claims.py](claims.py) | Every possible interleaving of the two CPUs claiming rows: each row is decoded exactly once |
| [check.py](check.py) | Decoded frames in memory, load, buffer level |
| [film.py](film.py) | Pixels and sound as they leave the console. Leaves a recording in `build` |
| [late.py](late.py) | Late frames for PAL and for slowed CPUs |
| [long.py](long.py) | A movie repeated many times, with the sound clock set wrong if wanted |
