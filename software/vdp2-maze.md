# VDP2 textured 3D maze — Johannes Fetz (Jo Engine), December 2026

On 25 December 2026, Johannes Fetz (@johannes_fetz) posted a demo of a textured 3D maze running at 60 FPS on the Sega Saturn with no polygons drawn by VDP1 for the environment.

The VDP2 draws the maze. The VDP1 draws only the torches and text. Over 70% of both SH-2 CPUs remain free.

On 25 December 2026 at 09:53 CT the author posted an erratum: the walls are a bitmap in RBG0. Jo Engine’s VDP2 memory guide describes the same split: walls on RBG0, floor and ceiling on RBG1.

## Technique summary (from author replies and Jo Engine notes)

- Grid-aligned walls of uniform height, flat floor and ceiling.
- Walls are a bitmap in RBG0. Floor and ceiling are on RBG1. Exact perspective comes from the VDP2 rotation screens.
- Consumes all VDP2 VRAM banks, leaving no room for additional background layers.
- VDP1 is nearly free for sprites and other effects.
- CPU casts one ray per screen column for wall depths (Doom-style column depth).
- Floor uses per-line depth.
- Every screen column receives its own exact depth; VDP2 applies it at full resolution.
- Sprites are drawn only in columns where they are closer than the wall (Doom occlusion style).
- Lighting is pre-baked from torch positions, then VDP2 adds it to walls in real time. Torch color changes produce flicker.
- Torches themselves are VDP1 sprites.
- No SCU DSP used; math is minimal (one ray per column).
- Hardest part was the VDP2 register setup and timing V-blank writes for real hardware.
- Doom has stairs and angled walls, so Wolfenstein 3D is a better fit for this technique.

## RBG0 / RBG1 layout (Jo Engine VDP2 memory guide)

RBG0 and RBG1 together take the four VRAM banks:

| Bank | Holds |
|------|--------|
| A0 | RBG0 picture, 512 × 256, 256 colors, repeated |
| A1 | depths |
| B0 | RBG1 cells |
| B1 | RBG1 pages and rotation parameters |

- RBG0 has one depth per column (with a color to add). RBG1 has one depth per line.
- No normal scroll screen can be shown alongside, so `jo_printf()` text is drawn with sprites.
- The RBG0 depths (10 KB) are copied in VBLANK.
- `jo_vdp2_maze_draw()` costs about 4 ms per frame and nothing on the VDP1. The maze file comes from `Compiler/COMMON/jo_maze.py`.
- `jo_vdp2_maze_draw_sprite()` draws objects clipped by walls in front. `jo_vdp2_set_depth_light()` adds lamp colors (128 colors).
- RBG0 is a bitmap because its map cannot sit in A1: the map of RBG1 is always in B1.

Related: earlier the same week Fetz demonstrated [VDP2 ray tracing at 60 FPS](vdp2-ray-tracing.md). Bank and access-slot rules are in [hardware/vdp2/modes.md](../hardware/vdp2/modes.md). Console-only failures are listed in [reverse-engineering/quirks.md](../reverse-engineering/quirks.md).

Source posts:
- Demo: https://x.com/johannes_fetz/status/2136384987272196189
- Erratum (walls are a bitmap in RBG0): https://x.com/johannes_fetz/status/2136490484285530501
- Wolfenstein 3D remark: https://x.com/johannes_fetz/status/2136490873193943360
- Jo Engine VDP2 memory guide: https://raw.githubusercontent.com/johannes-fetz/joengine/master/Documentation/vdp2_memory.md (local copy: [`files/joengine/vdp2_memory.md`](../files/joengine/vdp2_memory.md))

See also [ray-tracing.md](ray-tracing.md) for XL2’s vertex visibility approach, [vdp2-3d-rendering.md](vdp2-3d-rendering.md) for XL2’s VDP2 3D work, and the Afterglow demo in this repository.
