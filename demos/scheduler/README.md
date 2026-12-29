# Dual SH-2 job scheduler

A small job scheduler that lets the master SH-2 hand work to the slave and split it every frame. It needs no operating system, no lock and no `TAS.B`. The library is [`src/sched.c`](src/sched.c), [`src/sched.h`](src/sched.h) and [`src/sched_entry.s`](src/sched_entry.s), about 300 lines in total. [`src/bench.c`](src/bench.c) is the test program on [`dist/SCHED.cue`](dist/SCHED.cue).

**Every number below comes from Beetle Saturn with the SH-2 caches fully emulated and the JIT off. Nothing has run on a real Saturn yet.**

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
- **Not measured:** real hardware, other emulators, and the scheduler inside an actual game frame.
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
