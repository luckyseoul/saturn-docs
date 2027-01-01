# Progress — saturn-docs

## 2026-08-04 (recovery)

- Accidental deletion of local tree + GitHub repo `luckyseoul/saturn-docs`.
- **Recovered:** all 103 Antime PDFs re-mirrored; README/index structure restored; MD stubs recreated as pointers to local manuals.
- **Action for owner:** restore original GitHub repo via **Settings → Repositories → Deleted repositories** if still listed (≤90 days). Do **not** recreate the empty repo under the same name until restore is confirmed unavailable.
- Prior tip before delete: `4d81bec` (offline Antime harvest). Unpushed logo commit was discarded.

## 2026-07-14

- Curated Sega Saturn engineering specs and programmer docs collection progress checkpoint.

## 2026-10-12

- SegaSaturn Developer’s Documentation v2.50 bilingual HTML (`files/ssddv25/`) and original Japanese tree (`files/ssddv25-jp/`)
- Developer’s Documentation Vol. 1 Rel. 1 Japanese plus the 2019 English translation (`files/ssddv1-jp/`, `files/ssddv1-en/`)
- PAL service manuals under `files/service/`
- Antime ST PDF set unchanged (still 103). Vol. 2 (B20-1000) disc identity is recorded in the README. The HTML tree is still not public, and no NTSC/JP service PDF under 100 MB turned up.

## 2026-08-04 (archival restore continued)

- Expanded offline mirror: SBL601, SGL (rar + unix-fixed), IP.BIN GNU src, compiler/psy-q, HSI/VCD/WGT tools, graphics/sound .sit packs.
- Recreating public GitHub archive for historical continuity after accidental deletion.

## 2026-12-22

- Added BABAX’s VA0.5 Rev. 10 schematic from [RetroTechCollection](https://retrotechwiki.com/images/7/70/Sega_Saturn_VA0.5_Schematics.pdf). Rendered all three pages. SHA-256 `413106c80a5eba4c07343e676cedeed451a5effc6a77f138d782f617927dfe82`.
- Documented [XL2’s dynamic shadows](software/ray-tracing.md) and included illustrative pseudocode.
- The [Antime index](https://antime.kapsi.fi/sega/docs.html) matched the saved HTML byte for byte. [Exodus](https://techdocs.exodusemulator.com/Console/SegaSaturn/Software.html) still lists B20-1000 as missing.

### Afterglow

- Added [the demo and scene guide](demos/afterglow/README.md), a [single-track Saturn disc](demos/afterglow/dist/AFTERGLOW.zip), the [two-minute NTSC capture](demos/afterglow/media/Afterglow.mp4) and an [offline player with comparison frames](demos/afterglow/watch.html).
- Checked a clean rebuild, the disc layout, 500,000 segment tests in both directions, NTSC and PAL program loops in Beetle Saturn, disc loading in Yabause, and all pad controls. [Verification notes](demos/afterglow/tests/README.md) distinguish emulator results from the pending physical-console test.
- [Release checksums](demos/afterglow/SHA256SUMS) cover the disc, ZIP, video, preview and lossless stills. ISO SHA-256 `94934e6d1f1f1ce36c0c2b4fdfb070b9a710b09316346410b1bde937005db836`. Film SHA-256 `c4be32d476ca1364d7685770a2906f153c9022e697cc376b80ea8a5e1b7fa9e7`.

### 4 MB expansion RAM demos

- Added [Vespers and Breakwater](demos/ram/README.md), two independent 64-second Saturn programs with original stereo scores, downloadable discs and chaptered NTSC recordings. Both require the 4 MB RAM cartridge.
- Verified clean rebuilds, 4 MB operation, refusal of three unsupported cartridge configurations, NTSC and PAL loops, controls, cached samples and Yabause disc boot. [Test results](demos/ram/tests/README.md) and [checksums](demos/ram/SHA256SUMS) cover the release. Physical Saturn tests remain open.

## 2026-12-25

- Scanned X for new Sega Saturn techniques and docs.
- Added [software/vdp2-maze.md](software/vdp2-maze.md) documenting Johannes Fetz’s 60 FPS textured 3D maze using VDP2 tile planes for walls/floor/ceiling (no environment polygons).
- Added [software/recent-homebrew.md](software/recent-homebrew.md) with pointers to VDP2 ray tracing (Fetz), Janus 0.1 SDK (cheviman), and related late-2025 homebrew.
- Updated README software section and last-updated note.

## 2026-12-27

- Corrected [software/vdp2-maze.md](software/vdp2-maze.md): Johannes Fetz’s 25 December 2026 erratum says the walls are a bitmap in RBG0; floor and ceiling are on RBG1. Added the Jo Engine bank layout and the ~4 ms per frame cost. Fixed December 2025 dates that belong to December 2026.
- Added [software/vdp2-ray-tracing.md](software/vdp2-ray-tracing.md) from Fetz’s 17-page paper “Ray Tracing with the VDP2 of the Sega Saturn” (24 December 2026).
- Added [software/vdp2-3d-rendering.md](software/vdp2-3d-rendering.md) for XL2’s full VDP2 3D video and VF3 proof of concept.
- Expanded [software/recent-homebrew.md](software/recent-homebrew.md) with Jo Engine 2026.14, VDP1 LUT Gouraud, dual SH-2 VF3, SCU-DSP lighting, Ridge Racer Type 4 glows, software-rendered Doom, Sonic Adventure VMU work, Quake II / Slavedrive, SAROO KOF ’97, and unverified leads.
- Documented VDP1 lookup-table Gouraud on 4-bit textures in [hardware/vdp1.md](hardware/vdp1.md), citing the mirrored v2.50 page `p06_37`, the @yukizokin thread, and @zeronecool’s real-hardware confirmation.
- Filled [reverse-engineering/quirks.md](reverse-engineering/quirks.md) from Jo Engine console-versus-emulator notes and the MIDI status-byte read quirk.
- Expanded [hardware/vdp2/modes.md](hardware/vdp2/modes.md), [hardware/cdblock.md](hardware/cdblock.md), [hardware/scsp.md](hardware/scsp.md), and [tools/emulators.md](tools/emulators.md).
- Mirrored Yuma Ohgami’s Japanese technical books under `files/community-jp/` and Jo Engine notes plus the ray-tracing paper under `files/joengine/`. Index: [software/japanese-community-docs.md](software/japanese-community-docs.md).

## 2026-12-28

- Documented [ChromaLift](software/chromalift.md) with the two VDP2 layers, the calculation for a real pixel, the SVID v2 layout and the [offline inspector](demos/video/watch.html).
- Added [15, 24, PAL 25 and 30 fps profiles](demos/video/README.md#quick-profiles), joint palette and lift fitting, grayscale decoding and continuous audio across separately encoded spans.
- Published [five self-playing disc images and captures](demos/video/README.md#watch-or-play). [Playback checks](demos/video/tests/README.md) cover both video standards, sound timing, reference pixels and deliberately slower SH-2 decoding. Physical console tests remain open.

## 2026-12-29

- Added a [dual SH-2 job scheduler](demos/scheduler/README.md): a lock-free two-ended job queue in cache-through work RAM, SINIT wake-up for a sleeping slave, cache purge rules and a self-checking test disc ([checksums](demos/scheduler/SHA256SUMS)).
- Beetle Saturn with full cache emulation: 2,048-vertex transform 19.31 → 9.91 ms (1.95×), uneven Mandelbrot rows 496.8 → 249.5 ms (1.99×; a fixed half split gives 382.4 ms), about 180 cycles per job, and 455,540 random jobs with none missed or run twice. Physical console tests remain open.
- Added [dual SH-2 notes](reverse-engineering/quirks.md#dual-sh-2): the slave's blanking interrupt levels, bus cost of spinning on cache-through memory, and SH-2 `TAS.B` versus the 68EC000 prohibition.

## 2027-01-01

- Tested the [dual SH-2 scheduler](demos/scheduler/README.md#real-workloads-it-does-not-pay-for-itself) beyond synthetic loads, in Beetle: a crowd-runner prototype, a [real-workload benchmark disc](demos/scheduler/realworld/README.md) (3D scene, skinned characters, particle bursts, FMV beside a scene) and the [ChromaLift player](demos/scheduler/chromalift-ab/README.md). A tuned static split matched or beat it everywhere but FMV decode beside game work (+7.3%); inside ChromaLift it was 0.4 to 1.4% slower than the player's own meet-in-the-middle row split. Outputs were identical in every mode.
- Added a guide to [which split to use](demos/scheduler/README.md#which-split-to-use) and a summary to the [dual SH-2 notes](reverse-engineering/quirks.md#dual-sh-2). Physical console tests remain open.
