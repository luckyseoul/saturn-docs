# VDP2 textured 3D maze — Johannes Fetz (Jo Engine), December 2025

On 25 December 2025, Johannes Fetz (@johannes_fetz) posted a demo of a textured 3D maze running at 60 FPS on the Sega Saturn with no polygons drawn by VDP1 for the environment.

The VDP2 renders the walls, floor and ceiling as tile planes. The VDP1 draws only the torches and text. Over 70% of both SH-2 CPUs remain free.

## Technique summary (from author replies)

- Grid-aligned walls of uniform height, flat floor and ceiling.
- Walls, floor and ceiling are VDP2 tile planes (not sprites), giving exact perspective.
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

Related: earlier the same week Fetz demonstrated ray tracing at 60 FPS using the VDP2.

Source posts:
- https://x.com/johannes_fetz/status/2136384987272196189
- Thread replies detailing the method.

See also the existing [ray-tracing.md](ray-tracing.md) for XL2’s vertex visibility approach and the Afterglow demo in this repository.
