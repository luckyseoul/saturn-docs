# The scheduler inside ChromaLift: no gain

The ChromaLift player ([`demos/video`](../../video/README.md)) already splits each frame's 14 block rows between the CPUs dynamically: the slave starts at the bottom row as soon as the frame is handed over, the master decodes the sound blocks and then starts at the top row, and the two meet wherever they meet, with a handshake for the last row. That is the scheduler's own algorithm (a two-ended queue, one end per CPU), written inline with less overhead per row.

Five builds of the same player, differing only in who decodes which row:

| Build | Split |
|---|---|
| as shipped | rows from both ends, meeting in the middle |
| 7/7 rows | master rows 0-6 after the sound, slave rows 7-13 |
| tuned: bytes | cut from this frame's row sizes, with a per-row time = a x bytes + b fitted to last frame, and the master's sound time |
| tuned: last frame | cut from last frame's measured time per row and the master's sound time |
| scheduler | 14 one-row jobs through the scheduler in [`../src`](../src), unchanged; the master submits them before the sound blocks, then helps |

All five clips, at normal speed and with every row stretched 40% (the player's own `SLOW` test, standing in for heavier content). Every run checked every decoded plane and every displayed field against the reference decoder: all 50 runs identical.

**Beetle Saturn only. Nothing has run on a real Saturn.**

## Decode time per frame (ms, from the frame's start to both CPUs done, sound included)

Normal speed, mean / 95th percentile / worst:

| Clip | As shipped | Tuned: last frame | Scheduler |
|---|---|---|---|
| BREAK15 | 31.9 / 37.0 / 39.7 | 32.3 / 38.1 / 40.2 | 32.3 / 37.1 / 39.1 |
| BREAK24 | 27.0 / 30.9 / 34.0 | 27.5 / 31.9 / 35.8 | 27.3 / 30.9 / 33.2 |
| BUNNY24 | 20.0 / 25.7 / 29.2 | 20.3 / 26.0 / 31.9 | 20.2 / 27.0 / 27.7 |
| VESPERS25 | 21.2 / 29.8 / 34.8 | 21.6 / 31.0 / 35.2 | 21.5 / 29.8 / 34.3 |
| VESPERS30 | 21.3 / 26.2 / 33.6 | 21.9 / 27.4 / 35.1 | 21.6 / 26.5 / 32.7 |

Scheduler against as shipped, positive = scheduler faster:

| Clip | Mean | 95th | Worst | Frames in budget, rows +40% (shipped / scheduler) | Late frames, rows +40% |
|---|---|---|---|---|---|
| BREAK15 | -1.0% | -0.2% | +1.4% | 100 / 100% | 0 / 0 |
| BREAK24 | -1.1% | +0.1% | +2.3% | 90.4 / 93.5% | 0 / 0 |
| BUNNY24 | -0.8% | -4.9% | +5.0% | 100 / 100% | 0 / 0 |
| VESPERS25 | -1.2% | -0.1% | +1.4% | 91.2 / 93.0% | 0 / 0 |
| VESPERS30 | -1.4% | -1.2% | +2.8% | 80.3 / 78.1% | 547 / 584 |

Idle time in the decode window: as shipped, master 4-6%, slave 3-5%; scheduler the same within a point. The 7/7 split idles the master 10-26%, the byte-tuned split 11-17%, and both miss frames the shipped player makes.

## Verdict

Drop it. The shipped player already balances per row dynamically, so there is nothing left for the scheduler to balance: it costs 0.4-1.4% on the mean (its per-job handshake and the extra cache purge), trims the worst frame by 1-5%, and on the heaviest case (VESPERS30 with rows +40%) misses more frames, not fewer. Both static splits are worse than what ships.

## Files

- [`player-modes.patch`](player-modes.patch): the five builds as `-DMODE=0..4` in `demos/video/src/player.c` and `player.h`, plus per-row timing that is identical in every build.
- [`ab.sh`](ab.sh): builds all ten players into `demos/video/build/ab/`. [`ab.py`](ab.py): plays one clip on one build, checks every plane and field against the reference decoder, and writes timing. [`abreport.py`](abreport.py): the tables. [`results.json`](results.json): every number.

```sh
git apply demos/scheduler/chromalift-ab/player-modes.patch
demos/scheduler/chromalift-ab/ab.sh
cd demos/video && make build/reference
cp ../scheduler/chromalift-ab/ab.py tests/ && cp ../scheduler/chromalift-ab/abreport.py tools/
for n in BREAK15 BREAK24 BUNNY24 VESPERS25 VESPERS30; do for m in 0 1 2 3 4; do for s in 0 40; do
  CORE=/path/to/mednafen_saturn_libretro.so PYTHONPATH=tests python3 tests/ab.py $n $m $s
done; done; done
python3 tools/abreport.py
```

Each run takes 10 to 40 seconds. VESPERS25 runs with the European clock.
