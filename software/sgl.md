# SGL

Sega Graphic Library. Manuals: `files/ST-237-R1-051795.pdf`, `files/ST-238-R1-051795.pdf`.

@yukizokin, 24 December 2026: SGL defaults to color bank mode, not VDP1 lookup-table mode. The SGL Developer’s Manual (1995) says Gouraud works only with RGB direct polygons and 32,768-color RGB textures, even though LUT mode is described just above. Lookup-table Gouraud on 4-bit textures with RGB codes: [`hardware/vdp1.md`](../hardware/vdp1.md#gouraud-shading-on-4-bit-textures-lookup-table-mode).

- https://x.com/yukizokin/status/2136298445501759647
- https://x.com/yukizokin/status/2136301794653564990
