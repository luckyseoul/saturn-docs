# VDP2 ray tracing — Johannes Fetz (Jo Engine), December 2026

On 24 December 2026 Johannes Fetz (@johannes_fetz) posted ray tracing on a stock Sega Saturn at 60 FPS, driven by the VDP2. The console never traces a ray. A PC traces the scene while the game is made and stores a `.RAY` file on the CD. On the Saturn the VDP2 turns those stored coefficients into pixels.

The technical paper is “Ray Tracing with the VDP2 of the Sega Saturn”, Johannes Fetz, Jo Engine, version 1.0, 24 December 2026, 17 pages. The paper notes that it was consolidated by AI from the notes and the work of the author. Local copy: [`files/joengine/ray_tracing_vdp2.pdf`](../files/joengine/ray_tracing_vdp2.pdf).

The YouTube capture is Mednafen, PAL 50 Hz. The video description says the demo was also tested on a real Saturn, with mirrors, gold and glass at 60 FPS (50 in PAL) and less than 2% of the main CPU.

## Why the rays are precomputed

A 288 × 224 picture needs at least 64,512 rays. A benchmark on a PAL console with both SH-2s reached 127,000 to 182,000 rays per second, which is 4 to 18 frames per second for a few balls with nothing left for the game.

## Division of work

- A PC traces the rays once and stores, for each pixel, which point of the floor is seen (directly or through mirrors and lenses) plus a color to add. The result is a `.RAY` file on the CD.
- On the console the master CPU writes the camera position (two small tables) once per frame.
- The slave CPU writes the pixels that change during VBLANK.
- The VDP2 finds each pixel’s color.

Tools in `Compiler/COMMON`: `jo_ray.py` (reads the scene text, traces shapes, writes the `.RAY` file and a preview PNG) and `JoEngineRayTracer.c` (traces scenes). Command:

```text
python3 Compiler/COMMON/jo_ray.py SCENES.TXT cd/SCENES.RAY
```

## Precomputation per pose

- Light on the floor from 2,000,000 light particles, plus soft shadows with 16 rays per grid point.
- 16 rays per pixel on a 4 × 4 grid, up to 14 hits for a scene and 12 for a shape.
- Objects described by distance functions.
- From the second pose on, only pixels that visibly change are kept (color error above 3.5%, or floor point more than 0.6 texel away).
- About 0.5 s per pose for GOLD MOON and 2.8 s for CUBE AND KNOT on a two-core PC.

## Coefficient format

RBG0 uses a per-pixel 32-bit coefficient:

- bit 31 = transparent
- bits 30–24 = index into 128 added colors
- bits 23–0 = signed coefficient *k*, −128..128 in steps of 1/65536

The VDP2 computes the texture coordinate as `T = S + kV`.

## Shapes and scenes

- A **shape** is one object round about the line of sight. *k* is a distance, so the camera can turn and move freely.
- A **scene** holds any objects, possibly animated and reflected in each other. *k* is an address, with V = (4000, 8) texels, so the camera can slide and cannot turn.

Window 0 selects rotation parameters B (the ray-traced picture) versus A (the floor, one coefficient per line).

## Memory and lighting

- Coefficients in VRAM banks A0/A1, tiles in B0, map in B1.
- Scenes use all banks, so no NBG planes are left. Shapes leave NBG0/NBG1.
- The added color uses the line color screen with additive color calculation.
- Registers named in the paper: RAMCTL, RPMD, WCTLD, WPSX0/WPSY0/WPEX0/WPEY0, KTCTL, KTAOF, MPABRB–MPOPRB, RPTAU/RPTAL, LNCLEN, CCCTL, BKTAU/BKTAL.

## Timing

Coefficients must be written in VBLANK. With 240 lines displayed, VBLANK is 73 lines (about 4.7 ms) in PAL and 23 lines (about 1.5 ms) in NTSC. The engine writes up to 5,000 pixels per frame in PAL and 1,500 in NTSC. Master CPU cost is about 0.3 ms per frame or less. Shapes use 31–48 KB. A still scene costs 0.16 ms per frame.

## Mixing VDP1

VDP1 polygons can be drawn into the scene. Occlusion behind ray-traced objects uses color-0 masks. Polygons are not reflected in mirrors.

## Console and emulator

Test setup named in the paper: PAL console via Saroo, modified Mednafen 1.29.0, Jo Engine 2026.14.

- Slave-CPU coefficient writes in VBLANK take 2.4 ms on console versus 1.6 ms in the emulator.
- 32-bit writes to VDP2 VRAM during display can lose up to one word in three unless the access slot is free in both halves of a bank.
- Maps placed in banks A1 and B1 together repeat tiles.

Further console-versus-emulator notes: [`files/joengine/emulators_and_console.md`](../files/joengine/emulators_and_console.md) and [reverse-engineering/quirks.md](../reverse-engineering/quirks.md).

## `.RAY` contents (scenes)

- Header 460 bytes
- Common colors 1.3 KB
- Floor without objects 1 KB
- Six 256-color material palettes 3 KB
- 256 × 256 8-bit floor texture 64 KB
- First pose: 64,512 32-bit coefficients compressed by bands of 8 lines (149–157 KB)
- Later poses store only changed pixels

## Sources

- Announcement, 24 December 2026 08:59 CT: https://x.com/johannes_fetz/status/2136114652295934148
- Technical link, 24 December 2026 09:20 CT: https://x.com/johannes_fetz/status/2136119785113124975
- Paper: https://github.com/johannes-fetz/joengine/blob/master/Documentation/ray_tracing_vdp2.pdf
- Video: https://youtu.be/OUjfiYR8SvY (channel “johannes fetz”, published 2026-12-24)
- Jo Engine v2026.14: https://github.com/johannes-fetz/joengine/releases/tag/v2026.14
- Compiled samples: https://github.com/johannes-fetz/joengine-samples-bin
- Sample post: https://x.com/johannes_fetz/status/2136169471769292848
- Ray-tracing sample link: https://x.com/johannes_fetz/status/2136163937229951100

See also [vdp2-maze.md](vdp2-maze.md), [hardware/vdp2/modes.md](../hardware/vdp2/modes.md), and [recent-homebrew.md](recent-homebrew.md).
