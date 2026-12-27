# VDP2 3D rendering — XL2, December 2026

XL2 posted two December 2026 homebrew videos that draw 3D scenes with the VDP2. VDP1 is left unused for those backgrounds. This is separate from XL2’s January 2026 vertex-visibility shadows in [ray-tracing.md](ray-tracing.md). No original XL2 account on X was found; the X links below are shares and follow-ups.

## Full VDP2 3D, RBG0 as a blitter

Video: “Sega Saturn homebrew - full VDP2 3D!”, channel XL2, published 2026-12-24. https://www.youtube.com/watch?v=QkBRv6r-8oQ

The description says the renderer uses the RBG0 layer like a blitter, with no VDP1. Textures are not always sharp because 16-bit coefficients leave only 32 KB of texture memory. Perspective correction is done every 16 pixels, with a goal of every 4. Raising the frame rate is the short-term goal.

Shared on X by @greayson2532, 24 December 2026 14:05 CT: https://x.com/greayson2532/status/2136191661482897411

Follow-up by @greayson2532, 25 December 2026 08:14 CT: when RBG0 is configured with 32-bit coefficients, additive lighting and reflections using cubic maps are enabled. CPU overhead and bandwidth limits are described as enormous. https://x.com/greayson2532/status/2136465534489161947

## VF3 proof of concept with fully VDP2 backgrounds

Video: “(Sega Saturn homebrew) VF3 test/proof of concept, full 3D VDP2 backgrounds”, channel XL2, published 2026-12-22. https://www.youtube.com/watch?v=duN49Ys8XCE

English part of the description:

- Real hardware via the author’s USB cart.
- Dreamcast VF3 models, automatically reduced to about 75% of the Dreamcast polygon count. The LOD model is reduced by about 50%.
- Backgrounds are fully VDP2 and do not use VDP1: RBG0 with a coefficient table and 2 rotation parameters fakes fully 3D backgrounds, with stairs and height differences, plus NBG layers.
- About 30 fps. 60 fps is described as possible if an artist optimizes the models.
- The debug build wastes about 2–3 ms on timers and USB transfers.
- No VF3 source code exists.
- The author has not used interrupts yet and thinks more 3D effects may be possible without touching the NBG layers.

French part of the same description (translated in the research notes): the 3D background effects use a coefficient table, which amounts to per-line software rendering, used to connect the diagonals. Stairs and walls are done by the VDP2.

X posts:

- @greayson2532, 22 December 2026 10:27 CT — entire 3D scenes from the VDP2 (RBG0 + coefficients) without VDP1. https://x.com/greayson2532/status/2135411800745144589
- @DriveMilli31816, 22 December 2026 11:07 CT (Japanese) — VDP2-only 3D background and floor, tech demo, no collision, 30 fps, 60 fps possibility mentioned in the description. https://x.com/DriveMilli31816/status/2135422086504202713
- @yoshinokentarou, 24 December 2026 03:03 CT (Japanese) — Dreamcast VF3 character models reused, 3D reproduced with VDP2 only, about 30 fps on real hardware. https://x.com/yoshinokentarou/status/2136024953170587993
- @tsumeclippers, 24 December 2026 03:17 CT — links the XL2 video. https://x.com/tsumeclippers/status/2136028403061096935

This VF3 test is a different project from the dual SH-2 VF3 work that uses the 4 MB RAM cartridge; see [recent-homebrew.md](recent-homebrew.md#dual-sh-2-vf3-with-the-4-mb-ram-cartridge).

See also [vdp2-maze.md](vdp2-maze.md), [vdp2-ray-tracing.md](vdp2-ray-tracing.md), and [hardware/vdp2/modes.md](../hardware/vdp2/modes.md).
