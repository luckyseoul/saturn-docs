# Dual SH-2 job scheduler

A small job scheduler that lets the master SH-2 hand work to the slave and split it every frame. It works, but real workloads showed that a static split does as well in most cases (see the verdict below). It needs no operating system, no lock and no `TAS.B`. The library is [`src/sched.c`](src/sched.c), [`src/sched.h`](src/sched.h) and [`src/sched_entry.s`](src/sched_entry.s), about 300 lines in total. [`src/bench.c`](src/bench.c) is the test program on [`dist/SCHED.cue`](dist/SCHED.cue).

**Every number below comes from Beetle Saturn with the SH-2 caches fully emulated and the JIT off. Nothing has run on a real Saturn yet.**

**Verdict after testing it on real work (2027-01-01): it is not a speed feature.** The scheduler balances skewed synthetic loads well (1.99× against 1.30× for fixed halves, below), but in a game prototype, four real Saturn-style workloads and the ChromaLift video player, a static split chosen with a little knowledge of the work matched or beat it everywhere except software video decode beside game work. The library still works and is kept here, with the experiments that retired it. [Which split to use](#which-split-to-use) says what to reach for instead.

## Real workloads: it does not pay for itself

### 1. Crowd-runner prototype

An original crowd-runner game (a few hundred runners that shoot, leap into melee and fight large enemies; not in this repo) ran the same frames three ways: master only, a plain 50/50 split of every unit list, and the scheduler. CPU time per frame, uncapped, ms:

| Phase | | Master only | Plain 50/50 | Scheduler |
|---|---|---:|---:|---:|
| Open run, 520 runners (even work) | mean / 95th / worst | 19.42 / 19.60 / 21.44 | **11.68 / 11.86 / 13.69** | 11.90 / 12.05 / 13.85 |
| Whole fight | mean / 95th / worst | 34.55 / 47.35 / 53.50 | 20.98 / 30.78 / 32.07 | **20.31 / 27.51 / 30.92** |
| Melee, 80 heaviest frames | mean / 95th / worst | 38.54 / 46.60 / 52.52 | 24.77 / 31.16 / 31.58 | **22.12 / 26.27 / 29.33** |

On even work the plain 50/50 is 1.9% faster: the scheduler's per-job cost buys nothing. In melee, where the heavy units bunch up in one half of the list, the plain 50/50 leaves the master idle 31% of the parallel part (scheduler 7%) and the scheduler is 10.7% faster. But a plain 50/50 is the weakest baseline there is, so the next test used a tuned one.

### 2. Four real workloads against a tuned static split

[`realworld/`](realworld/README.md) runs four kinds of work Saturn games do, 600 frames each, four ways. The tuned split is two jobs cut where the expected cost is even: from this frame's visible vertex, face and bone counts for the scene and the characters, and from last frame's measured cost per item for particles and video. Master CPU time per frame, ms:

| Workload | | 1 CPU | Plain 50/50 | Tuned split | Scheduler |
|---|---|---:|---:|---:|---:|
| 3D scene: cull, transform, light, clip 256 buildings | mean / 95th / worst | 43.8 / 51.2 / 55.6 | 25.9 / 29.2 / 30.9 | **23.6 / 27.6 / 29.6** | 24.0 / 27.9 / 30.1 |
| 64 skinned characters with distance LOD | mean / 95th / worst | 35.4 / 45.2 / 48.9 | 24.5 / 32.6 / 37.3 | **18.6 / 23.5 / 25.0** | 19.0 / 24.0 / 25.9 |
| 1,024 particles in bursts, collision broadphase | mean / 95th / worst | 32.3 / 45.2 / 50.9 | 20.8 / 27.9 / 32.6 | **20.0** / 27.8 / 33.0 | 20.1 / **27.6 / 30.5** |
| 15 fps FMV decode beside a 64-building scene | mean / 95th / worst | 60.5 / 83.3 / 92.3 | 47.6 / 69.1 / 69.8 | 35.9 / 49.8 / 56.7 | **33.3 / 47.5 / 54.4** |

The FMV row's "plain 50/50" is the usual role split: the slave decodes the video, the master runs the game.

| Scheduler against the tuned split (positive = scheduler faster) | Mean | 95th | Worst |
|---|---:|---:|---:|
| 3D scene | -1.6% | -1.1% | -1.7% |
| Skinned characters | -2.1% | -1.9% | -3.6% |
| Particles | -0.4% | +0.8% | +7.7% |
| FMV beside the game | +7.3% | +4.7% | +4.1% |

Output was identical in every mode on every frame.

### 3. Inside ChromaLift

[`chromalift-ab/`](chromalift-ab/README.md) put the scheduler into the [ChromaLift player](../video/README.md). The player already splits each frame's 14 block rows from both ends: the slave starts at the bottom row, the master decodes the sound and starts at the top, and they meet wherever the work runs out. Against that, on all five clips:

| | Mean decode time | 95th percentile | Worst frame |
|---|---:|---:|---:|
| Scheduler against ChromaLift as shipped (positive = scheduler faster) | -0.4% to -1.4% | -4.9% to +1.3% | +1.0% to +5.0% |

Both CPUs sit idle about 4% of the decode window either way. With every row stretched 40%, the scheduler kept more frames on time on two clips and fewer on the heaviest one (VESPERS30: 584 late frames against 547). A plain 7/7 row split and a split tuned from row sizes both idled the master 10 to 26% and dropped frames the shipped player makes. All 50 runs matched the reference decoder on every plane and displayed field.

### Why it failed

- **Balance is cheap to get without it.** Saturn work is mostly lists whose cost you can see before you start: visible vertices, bones, particles per emitter, bytes per block row. Cutting the list once by that cost balances two CPUs to within a point or two.
- **Its jobs cost something.** About 180 cycles per job plus a cache purge per batch on each CPU. With enough jobs to balance well, that is 1 to 2% of a frame, which is about what a tuned split loses to imbalance.
- **The in-order case is already solved.** When work is a sequence that both CPUs can eat from opposite ends, as ChromaLift's block rows are, two indices and one handshake do the same job inline, with no queue.
- **What's left is unpredictable cost,** and there it gained 4 to 8%: video with keyframes and scene cuts, and fresh particle bursts in the worst frames.

## Which split to use

| Work | Use | Evidence |
|---|---|---|
| Even, predictable: every item costs about the same (a marching crowd, a vertex batch, a uniform particle update) | **Plain 50/50**: two jobs, half the list each. Cheapest there is. | Open run: 1.9% faster than the scheduler |
| Uneven, but the cost is known before the frame's work starts (visible vertex or bone counts, LOD levels, bytes per row, last frame's timing for slowly changing work) | **Weighted static split**: one cut where the summed cost is half. Give the master less if it has other work first (sound, input, the command list). | Scene and characters: 1.6 to 2.1% faster than the scheduler, 9 to 24% less time than a plain 50/50 |
| A sequence both CPUs can take from opposite ends (block rows, scanlines, a sorted list) | **Meet in the middle**: each CPU takes the next item from its own end, a two-word handshake settles the last one. The slave can start before the master is free. | ChromaLift: 0.4 to 1.4% faster than the scheduler, far better than fixed rows |
| Cost unknown until the work runs and it jumps between frames (video keyframes and scene cuts, bursts, mixed job kinds) | **The scheduler**, or meet in the middle if the work is one sequence | FMV beside the game: 7.3% faster than a tuned split |
| Two different jobs (video and game, audio and game) | **Avoid a fixed role split** unless their costs stay in a steady ratio | Against "slave decodes the video", the scheduler needed 30% less time and a tuned split 25% less |

Whatever the split, time each CPU's part for a few frames before trusting it. Both CPUs have their own FRT, and the imbalance shows up as idle time on one of them.

## API

```c
sched_init(SCHED_SLEEP);                        // starts the slave (SMPC SSHOFF/SSHON)
sched_parallel_for(xform, &ctx, 2048, 256);     // xform(ctx, begin, end) on both CPUs
sched_submit(fn, ctx, a, b);                    // or queue jobs one by one...
sched_wait_all();                               // ...and help until all are done
```

`sched_mode()` switches the idle slave between `SCHED_SLEEP` (it executes `SLEEP` and the master wakes it) and `SCHED_POLL` (it reads the queue every few dozen cycles). `sched_wait_all_keep()` skips the master's cache purge. `sched_purge_range()` purges 16-byte lines through the associative purge area.

## How it works

- **Queue:** a ring of 256 jobs `{fn, ctx, a, b}` in cache-through work RAM. Every control word has one writer.
- **Two ends:** the slave starts on the oldest job as soon as `submit` publishes it. In `wait_all` the master works down from the newest job, so the two CPUs meet in the middle. The work balances itself, and an expensive job late in the list doesn't strand the other CPU.
- **The last job:** only the job where the two CPUs meet can be wanted by both. Each CPU writes the index it wants, reads it back, then reads the other's. Whatever the order on the bus, at least one CPU sees the other, and the master settles a tie. This is the handshake ChromaLift already uses for its block rows, made general.
- **Running a batch alone:** if the master finishes a batch before the slave has claimed anything, it publishes a floor index and returns at once. A late slave skips everything below the floor. This cut the one-job round trip with a sleeping slave from 6,482 to 719 cycles.
- **Wake-up:** in sleep mode the master writes `0x21000000` (SINIT) only when the slave has flagged that it's asleep. That write pulses the slave's FRT input capture. The interrupt handler steps the saved PC over the `SLEEP` instruction if the interrupt lands between the slave's last queue check and `SLEEP`, so no wake-up is lost.
- **Backoff:** a waiting CPU spins 32 `NOP`s inside its cache between reads of a shared word. Each cache-through read takes the bus away from the other CPU.

## Cache rules

The two caches don't see each other's writes. Both are write-through, so the danger is a stale line in the *other* CPU's cache.

1. Queue and control words are only touched through the cache-through alias (`| 0x20000000`).
2. The slave purges its whole cache once per batch, before its first job (48 cycles, plus refills).
3. `sched_wait_all()` purges the master's cache before it returns. Callers that read results through the cache-through alias, or purge a range, can use `sched_wait_all_keep()`.
4. Two jobs in the same batch shouldn't write into one 16-byte line if anyone reads it back through the cache before the batch ends.

## TAS.B

Sega's own documents use the SH-2 `TAS.B` instruction for master/slave semaphores. The BIOS call `SYS_TASSEM` runs it on either CPU, and the System Program User's Manual calls it atomic, since it doesn't release the bus ([`files/ssddv25/segahtml/prgg/sysg/prog/hon/p01_10.htm`](../../files/ssddv25/segahtml/prgg/sysg/prog/hon/p01_10.htm)). The "TAS is prohibited on Saturn" notes are about the **68EC000 sound CPU** ([`ver250/hard.htm`](../../files/ssddv25/segahtml/xhistory/ver250/hard.htm), [`ssddv1-en/d/d09/hon/p043.htm`](../../files/ssddv1-en/d/d09/hon/p043.htm)). Beetle runs `TAS.B` as a bus-locked read that bypasses the cache. The scheduler still doesn't use it, because it needs no read-modify-write and nothing has been checked on hardware.

## Results (Beetle Saturn, 26.87 MHz NTSC clock)

Single-CPU baselines call the same job functions through a pointer, so both sides run identical machine code. The full output is in [`results.json`](results.json). Times are the best of four runs.

| Workload | Master only | Both CPUs | Speedup |
|---|---:|---:|---:|
| 2,048 vertices: 3×4 fixed-point transform + projection on each CPU's divider, 8 jobs | 19.31 ms | 9.91 ms | **1.95×** |
| Same, 32 jobs | 19.31 ms | 9.99 ms | 1.93× |
| Same, 128 jobs | 19.31 ms | 10.44 ms | 1.85× |
| Mandelbrot 128×96, rows 3.3× uneven between halves, 1 row per job | 496.8 ms | 249.5 ms | **1.99×** |
| Same, split statically into two halves | 496.8 ms | 382.4 ms | 1.30× |

Both CPUs' outputs matched the single-CPU output word for word in every run.

| Scheduler cost | Cycles |
|---|---:|
| Per empty job (submit, claim, run, both CPUs busy) | 180 |
| One-job batch, submit to return, slave polling | 420 |
| One-job batch, slave asleep | 719 |
| Whole-cache purge | 48 |
| Purge plus refill, 64-vertex transform | +520 per purge |

| Idle slave's effect on the master | Slave asleep | Slave polling |
|---|---:|---:|
| 16 KB read through the cache-through alias | 53,328 | 56,608 (+6%) |
| Loop that stays in the cache | 220,080 | 220,072 |

**Exactly once:** 3,000 batches of 1 to 300 random jobs (455,540 jobs), switching between poll and sleep every 100 batches, with random job lengths. No job was missed or run twice. The slave took 292,265 jobs and the master 163,275.

## Two pitfalls found along the way

1. **The slave's interrupt lines are not idle.** The SCU drives the slave's IRL from VDP2's blanking signals, level 2 during H-blank and level 6 during V-blank (Beetle `scu.inc`: `SH7095_SetIRL(&CPU[1], ...)`). These are levels, not pulses. With the slave's SR mask at 0, an empty handler is re-entered after every instruction for as long as blanking lasts. A cached Mandelbrot loop ran **7.8× slower** on the slave until the mask went to 14 with the FRT interrupt at 15. ChromaLift avoids this by never unmasking the slave.
2. **Spinning on cache-through memory slows the other CPU.** With the master polling a flag in a tight loop, the slave's 2,048-vertex transform took 20.30 ms. With 32 `NOP`s of in-cache backoff between polls it took 19.61 ms, against 19.31 ms on the master alone. An idle slave that polls costs an uncached master loop 6% (table above).

## What's measured and what's inferred

- **Measured in Beetle:** every timing, the exactly-once test and the output comparisons.
- **Not measured:** real hardware and other emulators. Game frames, real workloads and the ChromaLift player were measured in Beetle, above.
- **Inferred, open on hardware:**
  - The handshake assumes a store is on the bus before a later load. The read-back after each store is there to force that, but whether the SH7604 can forward a buffered store to that read hasn't been checked.
  - Beetle runs the slave after each master instruction and lets the master's bus accesses go first. Real arbitration may share the bus differently.
  - The repo notes a 1.5× gap between emulator and console for slave writes in V-blank ([`reverse-engineering/quirks.md`](../../reverse-engineering/quirks.md)).
  - Yabause-family emulators break the slave after `SLEEP` (same file). Use `SCHED_POLL` there.

## Build and run

```sh
make                                   # dist/SCHED.cue, .iso, .zip (sh-elf-gcc 13.2 tested)
cd tests && CORE=/path/to/mednafen_saturn_libretro.so python3 run.py ../dist/SCHED.cue
```

The Makefile assumes this folder sits in `saturn-docs/demos/` (it uses `../afterglow/tools/disc.py` and `../../files/IPGNUSRC.zip`). [`tests/saturn.py`](tests/saturn.py) is the headless Beetle host from `demos/video/tests`. Beetle was built from libretro/beetle-saturn-libretro at `863e876`. A run takes about 1,130 emulated fields.

- `SCHED.iso` SHA-256 `00e505d3d42124fe790d3ec9908eb892b6a218d5ce0730dfd265d5aee10c45ae`
- `SCHED.zip` SHA-256 `c1a828bd51789ac44eba95b8af13482c321b10af0083b05de8be1b53a157169f`
