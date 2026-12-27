# Recent Sega Saturn homebrew techniques (from X, December 2026)

This page collects pointers to techniques and tooling appearing on X after the 2026-12-22 snapshot in the main README. Longer write-ups live on the linked pages. Emulator results and physical-console results are marked where the sources distinguish them.

## VDP2 3D maze (Johannes Fetz / Jo Engine)

See [vdp2-maze.md](vdp2-maze.md). Walls are a bitmap in RBG0; floor and ceiling are on RBG1.

## VDP2 ray tracing at 60 FPS (Johannes Fetz)

Posted 24 December 2026: ray tracing running at 60 FPS driven by the VDP2. Technique, `.RAY` format, and PAL/NTSC VBLANK limits: [vdp2-ray-tracing.md](vdp2-ray-tracing.md).

- Announcement: https://x.com/johannes_fetz/status/2136114652295934148
- Paper: https://github.com/johannes-fetz/joengine/blob/master/Documentation/ray_tracing_vdp2.pdf
- YouTube: https://youtu.be/OUjfiYR8SvY

## Jo Engine 2026.14

Release v2026.14, published 24 December 2026 08:27 CT: https://github.com/johannes-fetz/joengine/releases/tag/v2026.14

Release notes, as listed:

- Ray tracing by the VDP2 from a text scene (`jo_ray.py`), transitions between ray-traced pictures, new sample and paper.
- VDP2: rotation screens driven by the game with a depth and a light per pixel; RBG0 and RBG1 together; 3D mazes and grid worlds (`jo_maze.py`); rotation and zoom of the whole VDP1 image; per-line position and zoom for NBG0/NBG1 and per-column vertical scroll for NBG0; own cells or bitmaps in a scroll screen; `jo_printf()` movable to NBG2; all 2048 colors changed in sync with the image; pictures whose light changes by colors only (`jo_relight.py`).
- Sprites: soft sprites with per-pixel transparency (`jo_soft.py`); lit sprites, turning objects lit per pixel (`jo_normals.py`); masks and shadows as sprites.
- 3D: exact shadow of a 3D model on the ground; optional soft box shadows; vertices up to 15% faster on a real console; faster fog, smooth light, environment maps, water, bump mapping, point lights.
- Fix: lost VDP2 VRAM writes when NBG0 and NBG1 are used together.

Earlier releases: v2026.13 on 2026-12-21 (new 3D pipeline with less texture warping), v2026.12 on 2026-12-13, v2026.11 on 2026-12-12.

74 compiled samples for PAL and NTSC: https://github.com/johannes-fetz/joengine-samples-bin  
Posted 24 December 2026 12:37 CT: https://x.com/johannes_fetz/status/2136169471769292848

Console-versus-emulator notes and the VDP2 memory guide: [reverse-engineering/quirks.md](../reverse-engineering/quirks.md), [hardware/vdp2/modes.md](../hardware/vdp2/modes.md).

Anti-gravity racing and the improved 3D pipeline from v2026.13 remain the mid-December Jo Engine items already noted on this page.

## VDP1 lookup-table Gouraud on 4-bit textures

@yukizokin, 24–26 December 2026: VDP1 lookup-table mode with RGB codes in the table allows Gouraud shading on 4-bit textures. @zeronecool reported the same method working on real hardware. Details: [hardware/vdp1.md](../hardware/vdp1.md).

## XL2 VDP2 3D rendering and VF3 proof of concept

Full VDP2 3D with RBG0 as a blitter, and a VF3 test with fully VDP2 backgrounds: [vdp2-3d-rendering.md](vdp2-3d-rendering.md).

## XL2 ray tracing / dynamic shadows

Already documented in [ray-tracing.md](ray-tracing.md). Demo linked from Sega Saturn Shiro (January 2026).

## Dual SH-2 VF3 with the 4 MB RAM cartridge

@devcris194497, 23 December 2026 18:06 CT, addressed to @yu_suzuki_jp. This is a different project from XL2’s VF3 test.

Translated from the posts: Virtua Fighter 3 is running on a Saturn with the 4 MB expansion RAM cartridge, built from arcade data. The main effort was using both SH-2s fully: each computes one character, then they split the draw list. One CPU handles the back faces and the other the front faces, and the split ratio is adjusted every frame so neither waits. Vertex math is written in assembly. Characters are drawn at 448 lines at about 30 fps, and the stage height differences are reproduced from the original data. The last post asks Yu Suzuki what was hardest when AM2 worked on a Saturn port.

- https://x.com/devcris194497/status/2135889780219036000
- https://x.com/devcris194497/status/2135889852990099481
- https://x.com/devcris194497/status/2135889875304087749

## SCU-DSP lighting, 2-weight animation, 704x480

Video: “(Sega Saturn homebrew) Hi-res realtime lighting with VF3 models and Doom 3 models, 2 weights anim!”, channel XL2, published 2026-12-16. https://www.youtube.com/watch?v=mvy4Jf7d7Vg

From the description:

- 2 weights per vertex animation.
- SCU-DSP vertex transform, including perspective projection and lighting.
- 3,000-vertex models; unreduced Dreamcast VF3 models; Doom 3 models.
- High-resolution real-time shading: in high resolution the framebuffer is limited to 8 bpp and Gouraud does not work, so shading is per face.
- Displayed at 704 × 480 interlaced. It flickers in 480i because the VDP1 must draw the scene in 16 ms with only two framebuffers.
- 704 × 480 works much better than 352 × 480 because there is no Gouraud shading in 8 bpp framebuffer mode.

French part (translated in the research notes): the models move from vertex animation to 2 bones per vertex; the SCU-DSP does the transform and projection and can do the job alone with almost identical performance; per-face lighting works reasonably with only 256 colors.

X post: @OLTA20021219, 16 December 2026 19:23 CT (Japanese) — the Saturn SCU-DSP is used to run VF3 models with lighting and 2-weight animation. https://x.com/OLTA20021219/status/2133372587426382018

SCU DSP manuals: [hardware/scu/dsp.md](../hardware/scu/dsp.md).

## Ridge Racer Type 4 glows (Burning Rangers method)

@OLTA20021219, 22 December 2026 05:06 CT. Translated: in the R4 port to Saturn, street-lamp and tail-lamp light is made by drawing a “light only” image in the VDP1 framebuffer, sending it by DMA into VDP2 VRAM, and compositing it with VDP2 color calculation — the “Burning Rangers method”.

- Post: https://x.com/OLTA20021219/status/2135331081432031587
- Video: “Ridge Racer Type 4 - Sega Saturn - glows and trails (part 2)”, channel jnmartin84, published 2026-12-12, https://youtu.be/nyoVT2mOiQM (“VDP2 glows and brakelight trails”).
- Context: @Wamphyre88, 17 December 2026 15:26 CT — R39 beta of the R4 Saturn port released; the author is stepping away and says others can pick it up by reverse engineering. https://x.com/Wamphyre88/status/2133675164281757712

## Software-rendered Doom (Doom CD32X Fusion) with the 4 MB RAM cartridge

@SegaFanatic5188. The original post was seen only as a truncated retweet: “If anyone was curious how well the Saturn could handle actual software rendered Doom, here you go. This is a straight…” Technical details below come from the author’s replies.

Original post, 21 December 2026 22:28 CT: https://x.com/SegaFanatic5188/status/2135230856130429380

Technical reply, 22 December 2026 00:10 CT: https://x.com/SegaFanatic5188/status/2135256562633449791

- Double buffers in HWRAM; the finished frame is sent by DMA to VDP2 VRAM during VBLANK.
- Sound is done entirely on the SCSP, driven by the 68000.
- The SCU DSP is not used.
- Runs in 352-wide mode for the additional 2 MHz CPU boost.
- Data is rearranged among HWRAM, LWRAM and the RAM cart so the most heavily used data sits in the faster memory banks.

Source base, 22 December 2026 14:03 CT: Doom CD32X Fusion, optimized around the 32X’s dual SH-2; the Saturn uses the same CPUs but faster, with more and faster RAM. https://x.com/SegaFanatic5188/status/2135466288793395347

Release status, 22 December 2026 11:34 CT: not releasing yet, at Vic’s request, because the master branch has work-in-progress fixes for his next 32X release. https://x.com/SegaFanatic5188/status/2135428756563218625

## Sonic Adventure on Saturn: VMU emulator and cache tip

@YTNaiAdventure, 23 December 2026 18:35 CT. “Sonic Adventure on Sega Saturn – Update #14”. All three Chao Gardens are playable. The author ported a VMU emulator to the Saturn and made tools that transfer Chao between Saturn and Dreamcast both ways. Chao Adventure can be played directly on the Saturn. The port is based on @angelofpontes’s VMU emulator for the DreamColor Plus.

https://x.com/YTNaiAdventure/status/2135897207815414181

Cache tip, 25 December 2026 09:29 CT (Portuguese). Translated: it can always be done; the secret of the Saturn is trying to use the cache as efficiently as possible to avoid the two SH-2s contending for the bus. https://x.com/YTNaiAdventure/status/2136484427551158555

See also [hardware/sh2/cache.md](../hardware/sh2/cache.md).

## Quake II on a stock Saturn

@tbc19822, 27 December 2026 09:54 CT: “Quake 2 running on actual stock #Sega #Saturn”. https://x.com/tbc19822/status/2137215526791184582

Reply, 07:28 CT: “It's using Slavedrive engine from powerslave.” https://x.com/tbc19822/status/2137178918297772212

Little technical detail beyond the engine name. Showcase only.

## Janus 0.1 SDK (Sebastian Toyos / cheviman)

Complete Saturn SDK that does not require Sega’s libraries. One download for Windows, Linux and macOS.

- Announcement: https://x.com/chevoz/status/2134615396015571127
- Release: https://github.com/cheviman/saturn-fullset/releases/tag/v0.1.0
- Docs: https://cheviman.github.io/saturn-fullset/

Holiday follow-ups (showcases): @chevoz, “Sonic 2 on Saturn”, 26 December 2026 10:33 CT, https://x.com/chevoz/status/2136862896583799260; “Hypetrain?”, 27 December 2026 08:12 CT, https://x.com/chevoz/status/2137189767666168164.

## SAROO King of Fighters ’97 mod

@LockerGnome, 19 December 2026 22:01 CT: NoLoading#001 uses a SAROO cartridge’s 32 MB RAM to remove loading screens, upgrades audio to 18.5 kHz on the slave SH-2, and fixes VRAM bugs. https://x.com/LockerGnome/status/2134499371400007888

Article: https://lockergnome.com/saroo-mod-removes-loading-screens-king-of-fighters-saturn/

## Unverified secondhand roundup

@AlexvrbX, 25 December 2026 21:32 CT, https://x.com/AlexvrbX/status/2136666398025793902

Lists recent capabilities without primary links. Treat these as leads only. No primary source was located for the SH-1 or SCSP ADPCM claims.

- XL2 demonstrated hardware-assisted environment mapping and arbitrary texture coordinates (uses up CRAM).
- The SH-1 in the CD block has been “jailbroken” and could decompress data before passing it to main RAM, or decode audio streams.
- The SCSP DSP can decode ADPCM, at a cost of 4 channels per ADPCM channel.
- Limited vertex-level dynamic ray-traced lighting.
- Adaptive mesh subdivision.
