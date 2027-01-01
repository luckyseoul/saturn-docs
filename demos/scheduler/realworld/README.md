# Real workloads: scheduler against a tuned static split

A benchmark disc that runs four kinds of work Saturn games actually do, each four ways, and measures the master's CPU time per frame. It uses the scheduler in [`../src`](../src) unchanged. The summary and the verdict are in the [scheduler README](../README.md#real-workloads-it-does-not-pay-for-itself).

**Every number comes from Beetle Saturn (SH-2 caches emulated, JIT off). Nothing has run on a real Saturn.**

## The four ways

| Mode | How the work is shared |
|---|---|
| 1 CPU | the master runs everything (same job code, through a pointer) |
| Naive split | two jobs of half the items each; for the FMV workload, the usual role split: the slave runs the video, the master runs the game |
| Tuned split | two jobs, cut where the expected cost is even. Scene and characters: a cost model from vertex, face and bone counts of what is visible this frame. Particles and video: the cost of each item measured last frame (timed on whichever CPU ran it) |
| Scheduler | small jobs (2 buildings, 1 character, 1 emitter, or 1 video item each); both CPUs pull from the two-ended queue |

Every item writes only its own outputs, so the VDP1 commands, vertex buffers, particle state and decoded frames are identical in all four modes on every frame (checksummed). Frames run back to back, not tied to the display; each workload runs 600 frames.

## The workloads

- **W0 scene:** 256 buildings (cylinders of 8 to 48 vertices, denser downtown) in object order. The master culls them against the view (bounding spheres); the jobs transform, light per face, backface-cull, clip against the near plane (up to five vertices, two quads) and write VDP1 polygon commands. The camera circles the city and dips into downtown streets.
- **W1 characters:** 64 skinned characters on a plaza. Bones (3 to 12, a binary tree) swing on their own cycles; vertices (16 to 160 by distance LOD) blend two bones, then project. The characters near the camera are a contiguous run of the list, and the run moves as the camera walks.
- **W2 particles:** 16 emitters of 64 particles firing in bursts. Gravity, drag, ground bounce, static box collision, and particle-particle push through a broadphase grid (a serial counting sort on the master, then neighbour checks). Dense fresh bursts cost far more than spread-out ones.
- **W3 FMV beside the game:** 192x128 4:2:0 video at 15 fps, with intra frames at scene cuts and every 24 video frames and motion-compensated P frames whose coded-block share varies. Each game frame decodes two macroblock rows (integer IDCT, motion copy) and converts the two rows decoded the frame before from YUV to RGB555 into VDP2 VRAM, beside a 64-building scene from W0.

Each workload is sized to a 30 fps budget (33.4 ms) on two CPUs.

## Results: master CPU time per frame, ms

| Workload | | 1 CPU | Naive split | Tuned split | Scheduler |
|---|---|---|---|---|---|
| W0 scene | mean / 95th / worst | 43.8 / 51.2 / 55.6 | 25.9 / 29.2 / 30.9 | **23.6 / 27.6 / 29.6** | 24.0 / 27.9 / 30.1 |
| W1 characters | mean / 95th / worst | 35.4 / 45.2 / 48.9 | 24.5 / 32.6 / 37.3 | **18.6 / 23.5 / 25.0** | 19.0 / 24.0 / 25.9 |
| W2 particles | mean / 95th / worst | 32.3 / 45.2 / 50.9 | 20.8 / 27.9 / 32.6 | **20.0** / 27.8 / 33.0 | 20.1 / **27.6 / 30.5** |
| W3 FMV + game | mean / 95th / worst | 60.5 / 83.3 / 92.3 | 47.6 / 69.1 / 69.8 | 35.9 / 49.8 / 56.7 | **33.3 / 47.5 / 54.4** |

Scheduler against the tuned split (positive means the scheduler is faster):

| Workload | Mean | 95th percentile | Worst |
|---|---|---|---|
| W0 scene | -1.6% | -1.1% | -1.7% |
| W1 characters | -2.1% | -1.9% | -3.6% |
| W2 particles | -0.4% | +0.8% | +7.7% |
| W3 FMV + game | +7.3% | +4.7% | +4.1% |

W3 frames within the 30 fps budget: tuned split 40%, scheduler 57% (role split 11%).

## What it means

- **Against a naive split or a fixed role split the scheduler wins** on the mean by 3% (particles), 7% (scene), 23% (characters) and 30% (FMV): the naive cut strands one CPU whenever the visible or expensive items bunch up in one half, and "slave decodes the video" overloads the slave on intra frames and idles it on quiet P frames.
- **Against a tuned split it doesn't, where cost is predictable.** With a cost model from this frame's visible vertex and bone counts, a two-job split balances the scene and the characters to within a point or two, and the scheduler's many small jobs cost it 1.6% to 2.1%.
- **It gains only where cost can't be predicted ahead:** FMV decode beside the game (7% mean, 17 more points of frames inside the 30 fps budget), where intra frames and scene cuts make last frame's costs wrong, and the worst frames of particle bursts (8%), where a fresh burst doubles an emitter's cost from one frame to the next.
- **The remaining value is not having to tune.** The scheduler matches a hand-built cost model or per-item timing without either. That is convenience, not speed.

## Files

- [`src/bench.c`](src/bench.c): the four workloads, modes and measurement. The scheduler, boot code and linker script come from [`../src`](../src).
- [`dist/REALBNCH.cue`](dist/REALBNCH.cue), `.iso`, `.zip`: the benchmark disc. Checksums in [`../SHA256SUMS`](../SHA256SUMS).
- [`results.json`](results.json): every number above, with the slave's share of the job time per mode.
- [`tests/run.py`](tests/run.py): headless Beetle run of one workload and mode (it uses [`../tests/saturn.py`](../tests/saturn.py)). [`tools/report.py`](tools/report.py): the tables.

```sh
make
mkdir -p build/runs
for w in 0 1 2 3; do for m in 0 1 2 3; do
  CORE=/path/to/mednafen_saturn_libretro.so python3 tests/run.py dist/REALBNCH.cue $w $m --out build/runs/rb_${w}_${m}.json
done; done
python3 tools/report.py
```

`run.py` pokes `0xC0DE0000 | workload << 4 | mode` at `0x06003FF0`. Per-frame records (8 words: frame, CPU ticks at clock/8, checksum, master and slave job ticks, visible items) go to low work RAM at `0x00200000`.
