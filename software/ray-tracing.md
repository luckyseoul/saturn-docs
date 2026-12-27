# Ray tracing on Saturn — XL2’s dynamic shadows

In [XL2’s January 2026 demo, described by Sega Saturn Shiro](https://www.segasaturnshiro.com/2026/01/16/xl2-demonstrates-raytracing-on-the-saturn/), a pistol shot lights a room. A wall vertex becomes bright if it can see the impact point. Geometry between the two casts a shadow. The rays sample visibility at mesh vertices, so the work scales with the number of vertices tested rather than the screen resolution.

## What XL2 described

- Use the most recently active dynamic light as the source. The demo room has no static lighting.
- Test a quarter of the vertices each frame using the map’s binary space partitioning (BSP) tree.
- Set visible vertices to full brightness immediately. Fade occluded vertices toward black.
- The test omits distance falloff and surface orientation. Entities do not receive the effect in this version.

## One way to reproduce the update

This sketch chooses rotating groups and a linear fade. XL2’s description leaves the scheduling, fade rate and BSP traversal details unspecified.

```text
phase = frame_number % 4
for i in range(phase, vertex_count, 4):
    if bsp_segment_blocked(vertices[i], light_position):
        brightness[i] = max(0, brightness[i] - fade_step)
    else:
        brightness[i] = full_brightness
draw_world(brightness)
```

Keep the brightness array between frames. Test only the segment up to the light, ignoring contact with the receiving surface at the starting point. A wall behind the light should leave the vertex lit.

For 1,024 vertices this schedule tests 256 segments per frame. Moving the light just after a test can leave that vertex stale until its next turn four frames later. Sparse meshes can miss thin shadows entirely when all corners remain lit.

For a Saturn implementation, the [VDP1 manual](../files/ST-013-R3-061694.pdf) describes Gouraud shading tables for interpolating corner color adjustments. Convert brightness to the appropriate RGB adjustments before drawing. This is a possible display path. The BSP visibility calculation is separate from interpolation.

## Working example in this repository

[Penumbra](../demos/afterglow/README.md#06-penumbra) starts at **1:28** in the [Afterglow recording](../demos/afterglow/media/Afterglow.mp4#t=88). The moving light crosses a courtyard with four rising pillars. Hold **C** to let the light pass through the pillars while keeping the same distance falloff.

| Shadow rays enabled | C held |
|---|---|
| ![The near pillar blocks light reaching the stone floor](../demos/afterglow/media/stills/6.png) | ![Light reaches the same vertices behind the pillar](../demos/afterglow/media/stills/6-c.png) |

This is an independent implementation of the vertex visibility idea. Four boxes make a direct test inexpensive, so the [SH-2 lighting code](../demos/afterglow/src/shadow.c) can revisit the relevant vertices each update. The [segment test](../demos/afterglow/src/shadow.h) uses integer separating axes. If the segment and the box are separated on any tested axis, the pillar cannot shadow the vertex. The [host test](../demos/afterglow/tests/segments.c) compares that predicate in both directions against a separate slab intersection implementation.

## Later VDP2 work

XL2’s December 2026 videos draw 3D backgrounds with the VDP2 (RBG0 as a blitter; VF3 proof of concept with a coefficient table). See [vdp2-3d-rendering.md](vdp2-3d-rendering.md). Jo Engine’s precomputed VDP2 ray tracing is in [vdp2-ray-tracing.md](vdp2-ray-tracing.md).
