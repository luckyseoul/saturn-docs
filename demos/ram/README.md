# Saturn demos for the 4 MB RAM cartridge

| Vespers · The Drowned Choir | Breakwater · The Last Express |
|:---:|:---:|
| [![A moonlit crossing, a choir of hoods and an antlered figure](media/Vespers.webp)](media/Vespers.mp4?raw=true) | [![A train arrives and a courier dives through a cloud of debris](media/Breakwater.webp)](media/Breakwater.mp4?raw=true) |
| [Watch with sound](media/Vespers.mp4?raw=true) · [Download VESPERS.zip](dist/VESPERS.zip) | [Watch with sound](media/Breakwater.mp4?raw=true) · [Download BREAKWATER.zip](dist/BREAKWATER.zip) |

**Both discs require the 4 MB expansion RAM cartridge.** Each runs for 64 seconds and loops automatically. Both include flashes. Vespers has a sudden scare near the end.

## Play

1. Extract one ZIP and keep the CUE and ISO together.
2. With the console powered off, fit a 4 MB RAM cartridge. Use a Saturn homebrew launch method that leaves the RAM expansion available. A retail Saturn drive alone cannot authenticate a burned data disc.
3. In an emulator, explicitly select the 4 MB RAM cartridge before starting the CUE. For Beetle Saturn choose **Extended RAM (4MB)**. For Yabause choose **4M RAM**. Automatic cartridge selection may miss a homebrew title.
4. Wait for the progress bar. The SH-2 builds the particle trajectories in cartridge RAM before the first shot.

Both discs have passed [emulator checks](tests/README.md). Physical console boot and timing remain unverified.

| Pad 1 | Action |
|---|---|
| Start | Pause with the timeline visible, or resume with sound |
| Left / Right | Rewind or advance five timeline ticks per rendered frame |
| Left / Right while paused | Move one tick per rendered frame |
| A / B | Next / previous eight-second shot |
| Up / Down | Adjust the camera angle in 3D shots |
| C | Toggle the status strip and playhead |

A tick is 1/60 of the score's timeline. Rendering speed varies with the scene and video standard. Pausing and scrubbing mute the score. Resuming cues it to the current eighth of a second.

## Scene guide

| Time | [Vespers](src/vespers.c) | [Breakwater](src/breakwater.c) |
|---|---|---|
| 00:00 | Rain moves across a flooded graveyard. The bells sound. | An express crosses the harbor. Cut to boots racing down platform seven. |
| 00:08 | Pass the candles beneath the rose window. | Track the courier between marble columns as the glass starts to fly. |
| 00:16 | The choir emerges from the arches. | Look over the courier's shoulder as the sentries return fire. |
| 00:24 | An antlered figure raises its hands. | Follow a slow-motion dive through a spray of fragments. |
| 00:32 | A cracked mask fills the frame. | A spent casing spins across the focus plane. |
| 00:40 | An iris opens and the walls ripple. | The courier slides under the next burst of fire. |
| 00:48 | The procession parts for a final rush. | The camera follows the courier through a forward flip. |
| 00:56 | An eclipse hangs over the flooded coast. | The last train pulls out over the water. |

Try pausing around **00:27** in Breakwater. Hold **Up** to move around the frozen dive, then tap **Right** to advance the glass, scarf and fighters together. In Vespers, try the same controls as the hands approach the camera.

## Where the RAM goes

[The runtime](src/runtime.c) reads cartridge ID `0x5C` at `0x24FFFFFF` before writing expansion RAM. It enables the cartridge with a word write of 1 to `0x257EFFFE`, sets up bus timing and probes both ends of each 512 KiB block with distinct values. An absent, 1 MB or backup-memory cartridge stops at the requirement screen. A failed probe stops there too. The header declares `JW`. The memory map follows [Sega's extended RAM cartridge manual](../../files/ST-TECH-47.pdf).

| Cartridge addresses | Bytes | Contents |
|---|---:|---|
| `22400000–227BFFFF` | 3,932,160 | 3,840 ticks × 128 particles × 8 bytes. Each particle carries X, Y, Z and a packed effect word. |
| `227C0000–227FFFFF` | 262,144 | 256 phases × 256 rows of 32-bit horizontal line offsets for the iris, apparition and impact effects. |
| Total | 4,194,304 | Data only. The program runs in the Saturn's internal work RAM. |

Each render reads the 1 KiB particle block for its current tick. Seeking jumps straight to the requested positions, including particles that have already bounced or changed direction. The SH-2 still evaluates camera motion, poses, projection and depth ordering in real time. The MP4 recordings are separate from the discs.

Vespers layers VDP1 arches, candles, embers and curved strips of the mask against four VDP2 backgrounds. Breakwater projects its inlaid floor with VDP2 RBG0, using a per-line perspective coefficient and the camera shared with VDP1. Mirrored column faces and simplified silhouettes supply reflections. The fighters use joint positions in 3D, tapered textured strips and view-dependent helmet artwork. Both demos use a depth-sorted draw list, so intersecting surfaces can overlap imperfectly at some camera angles.

Both scores use the [68000 sequencer](../afterglow/src/score.s) and SCSP. The [music generator](tools/music.py) produces instrument samples, the note stream and seek offsets. Breakwater reads its firing times from the same event list as the percussion. The moving camera and suspended debris take inspiration from the [3DMark2001 Lobby test](https://www.youtube.com/watch?v=HO_B-uoalpA). The characters, terminal, action, music and [procedural artwork](tools/breakwater.py) are original to this demo.

## Build and verify

Run these commands from `demos/ram`. The two projects share [Afterglow's startup, sound driver and Saturn helpers](../afterglow/src/). The build uses the repository's [initial program objects](../../files/IPGNUSRC.zip).

```sh
make -j2 check
sha256sum -c SHA256SUMS
```

Use GNU Make 4.3 or later, big-endian SH-2 GCC with libgcc and binutils, GNU 68000 binutils, genisoimage, liblz4, Python 3.10 or later, NumPy, SciPy, Pillow and URW Base 35 fonts in `/usr/share/fonts/opentype/urw-base35`. The default prefixes are `CROSS=sh-elf-` and `M68K=m68k-linux-gnu-`. Use `make VESPERS` or `make BREAKWATER` for a single title.

The [checksums](SHA256SUMS) cover both discs, both ZIPs and all four media files. The [test guide](tests/README.md) describes reproducing the emulator runs and recordings.
