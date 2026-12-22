# Afterglow

**[Watch the two-minute film](media/Afterglow.mp4)** · [Download the Saturn disc](dist/AFTERGLOW.zip) · [Open the offline player](watch.html) · [Verify the files](SHA256SUMS)

[![Afterglow, six Sega Saturn hardware studies and a dual-processor finale](media/preview.webp)](media/Afterglow.mp4)

A moving light crosses a stone court. Follow the shadow behind the nearest pillar, then hold **C** to see the same light reach the floor through solid stone. Each of the seven titled scenes has a comparison like this. The show runs on the Saturn CPUs, video processors and sound hardware. The disc contains code, textures, instrument samples and score data. The movie is a separate recording.

## Play

Extract [AFTERGLOW.zip](dist/AFTERGLOW.zip) and open **AFTERGLOW.cue** with **AFTERGLOW.iso** beside it. It is a single Mode 1 data track. Playback loops automatically and requires no controller. The disc targets standard NTSC and PAL machines without extra RAM or overclocking. On a console use a [homebrew-capable launch method](https://github.com/cyberwarriorx/pseudosaturn). A stock retail drive by itself will not authenticate a burned copy. No BIOS is included.

**Test status** — The disc completed a loop in Yabause with its high-level BIOS implementation. The first program completed NTSC and PAL loops in Beetle Saturn. Physical-console boot, sync through the interlace switch and timing on original chips remain unverified.

| Pad 1 | Action |
|---|---|
| A or Right | Next chapter |
| B or Left | Previous chapter |
| Start | Toggle repeat at the end of a chapter |
| Hold C | Show the comparison below. Release to restore the effect. |

On a computer, keep [watch.html](watch.html) beside the `media` and `dist` directories and open it locally. Select a scene or press **0–7**. Press **C** to pause and compare two aligned emulator captures with the slider. Press **C** again or **Esc** to return. The player works offline.

## Scene guide

| Film | Scene | What to look for | Holding C |
|---|---|---|---|
| [0:00](media/Afterglow.mp4#t=0) | [Afterglow](src/scenes.c) | Star field, scaled planet and sliced title | Opening plays normally |
| [0:08](media/Afterglow.mp4#t=8) | [Glass Meridian](src/glass.c) | RGB polygons, true VDP1 half-transparency | Opaque facets |
| [0:24](media/Afterglow.mp4#t=24) | [Pelagia](src/reef.c) | VDP1 texels select eight VDP2 blend ratios | Opaque jellyfish |
| [0:40](media/Afterglow.mp4#t=40) | [Orrery](src/orrery.c) | Two simultaneous perspective planes, RBG0 and RBG1 | Hide the dial |
| [0:56](media/Afterglow.mp4#t=56) | [Vermilion](src/lake.c) | VDP2 line color and SCU DSP water ripples | Disable the tint |
| [1:12](media/Afterglow.mp4#t=72) | [Arcology](src/city.c) | 640 × 448 double-density interlace and multiple scroll speeds | Hide the near layer |
| [1:28](media/Afterglow.mp4#t=88) | [Penumbra](src/shadow.c) | Live vertex shadow rays and VDP1 Gouraud interpolation | Disable occlusion |
| [1:44](media/Afterglow.mp4#t=104) | [Supernova](src/nova.c) | Dual-SH-2 environment mapping and a deforming trefoil | Wireframe |

### 01 Glass Meridian

VDP1 can halve two RGB colors when a destination pixel is already present in its own framebuffer. VDP2 displays the hall. VDP1 first draws an identical 208 × 224 RGB patch where the crystal will pass. It then draws the far facets, the luminous core and the near facets in order. Each glass polygon uses `CMDPMOD` color calculation mode 3 with mesh disabled.

A skewed quad can visit one pixel twice, blending it twice. The [pane routine](src/glass.c) splits projected faces at vertex heights into trapezoids and uses single-row polygons on shallow edges. This limits repeat writes while keeping the central hall copy small enough for the fill budget. See the [VDP1 manual](../../files/ST-013-R3-061694.pdf) on polygon drawing and color calculation.

### 02 Pelagia

The [texture generator](tools/art.py) encodes each jellyfish pixel as a type 0 sprite word. Bits 15–14 select priority, 13–11 select a ratio, and 10–0 select color RAM. VDP2 reads the final sprite pixel and blends it against the seabed. The eight codes in `CCRSA` through `CCRSD` are 0, 4, 8, 12, 16, 20, 25 and 29. For code *r*, the foreground contributes *(31 − r)/32* and the layer below contributes *(1 + r)/32*. Overlapping sprites share one VDP1 framebuffer, so the earlier jellyfish cannot supply a separate background layer.

### 03 Orrery

RBG0 uses rotation parameter A for the plaza bitmap in VRAM-A0. RBG1 uses B for a tiled astronomical dial with character patterns in B0 and pattern names in B1. The independent matrices and per-line perspective tables sit in A1. Both planes are enabled at once in rotation parameter mode 0. VDP1 draws the orbit lines, planets and a band of mist where the surfaces meet.

### 04 Vermilion

The line color table points to 224 color RAM entries. Each update recomputes a gradient from the moving light and its reflection. `LNCLEN` inserts that line color immediately below NBG0 and `CCCTL` enables the blend. A separate [SCU DSP program](src/ripples.c) rotates 64 pairs of wave coefficients and returns horizontal displacements for the lower water. The CPU checks the first vector and subsequent endpoints against the fixed-point expression. It can supply the values if the DSP times out.

### 05 Arcology

Two 16-color 1024 × 512 bitmaps occupy the two halves of VDP2 VRAM. The active area is 640 × 448, with `TVMD = 0x80c2`. Horizontal line scroll splits the near skyline, train and stationary roof. The far skyline pans separately. The train position advances once per complete pair of fields. Watch the thin cables against the moon during motion. See [VDP2 chapters 2, 5, 6, 7, 9 and 12](../../files/ST-058-R2-060194.pdf) for the display, scroll, rotation, line color, sprite and blending controls used in these studies.

### 06 Penumbra

The SH-2 projects a 46 × 20 grid of stone tiles and tests finite segments between nearby vertices and the moving light. Four pillars rise and fall. The [integer intersection test](src/shadow.h) rejects a blocker if any of six separating axes separates the box and segment. A blocked vertex gets ambient light. Otherwise the lamp contributes a distance-dependent color. Pillar faces skip their own box and also account for facing. VDP1 interpolates the color adjustments across textured quads using Gouraud tables.

| Shadow rays enabled | Same frame with C held |
|---|---|
| ![A dark wedge behind the left pillar](media/stills/6.png) | ![Light travels through the pillar](media/stills/6-c.png) |

The mesh sets the shadow resolution. A thin shadow between lit vertices can disappear. This is live vertex visibility, with no per-pixel rays or reflected bounces. [XL2’s approach](../../software/ray-tracing.md) inspired the study. The small courtyard allows direct box tests each update without a BSP tree or a four-frame schedule.

### 07 Supernova

The bonus uses a 72 × 10 mesh. One SH-2 animates, projects, culls and depth-sorts faces. The second rotates normals and looks up colors in a 64 × 64 reflection map. They exchange jobs through uncached high work RAM. A timeout falls back to the first CPU. The [dual CPU guide](../../files/ST-202-R1-120994.pdf) covers the underlying architecture. A cycling VDP2 palette animates the vortex behind the knot.

## Sound and memory

The [68000 sequencer](src/score.s) advances an [original score](tools/music.py) with SCSP timer A. Eight instrument groups divide the 32 slots among drums, bass, pads, bells and reeds. The 8-second opening and seven 16-second phrases leave their final half-second for the next scene load. Automatic cuts follow the music. Manual cuts cue the next phrase immediately. See the [SCSP manual](../../files/ST-077-R2-052594.pdf) and [SCU manual](../../files/ST-097-R5-072694.pdf).

| Area | Use in this build |
|---|---|
| High work RAM | 623,252-byte first program at `0x06004000`, including compressed data. BSS ends at `0x060a1f44`. The linker reserves the upper 64 KiB for stacks and the shared job. |
| Low work RAM | LZ4 unpacking at `0x00200000`. Largest individual block is 229,408 bytes. |
| VDP1 VRAM | Two 1,792-entry command banks including end markers, two Gouraud banks, title at offset `0x1f800` and scene textures at `0x24000`. |
| VDP2 VRAM | Scene-specific bitmaps, cells, scroll, coefficient and line color tables within 512 KiB. |
| Sound RAM | Driver at 0, 34,420-byte score at `0x1000` and 184,144-byte sample bank at `0x10000`. |

## Build

Run these commands in `demos/afterglow`. The checked-in disc is ready to play. A source rebuild needs GNU Make 4.3 or newer, a host C compiler, big-endian SH-2 GCC with libgcc and binutils, GNU 68000 binutils, genisoimage, liblz4, Python 3, NumPy, SciPy and Pillow. The art generator reads URW Base 35 and Droid Sans Fallback from the Linux system font directories.

```sh
make -j4 check
sha256sum -c SHA256SUMS
```

The build uses `sh-elf-` and `m68k-linux-gnu-` tool prefixes. Override `CROSS` and `M68K` for equivalent tools. [disc.py](tools/disc.py) reads the Sega system object sections from the repository’s [IPGNUSRC archive](../../files/IPGNUSRC.zip) and constructs the initial program and ISO. See the [disc format manual](../../files/ST-040-R4-051795.pdf). Artwork, tables, instrument samples and music are generated locally. Versions of the compiler, fonts and image libraries can affect the resulting bytes.

The reference build used GCC 13.2, binutils 2.46, Python 3.14.4, NumPy 2.4.4, SciPy 1.17.1 and Pillow 12.2.0. Two clean builds produced the same disc. `make check` verifies its header, first-read extent, payload, ZIP contents and CUE, then checks 500,000 segments in both directions against an independent slab intersection routine.

[Capture and verification instructions](tests/README.md) include the emulator revisions, observed timings and how to regenerate the film and comparison frames.
