"""ab.py NAME MODE SLOW: play one movie on one decoder variant, check every plane and
field against the reference decoder, and save per-frame timing to out/ab/NAME-MODE-SLOW.json.
Run from demos/video with PYTHONPATH=tests after ab.sh."""

import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np

from saturn import Saturn
from svid import Movie

name, mode, slow = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
pal = name == "VESPERS25"
vol = f"A{mode}{slow:02d}{name[:3]}{name[-2:]}"
work = Path("build/abdisc") / vol
shutil.rmtree(work, ignore_errors=True)
(work / "cd").mkdir(parents=True)
shutil.copy(f"build/ab/p{mode}-{slow}.bin", work / "cd/0.BIN")
shutil.copy(f"movies/{name}.VID", work / "cd/MOVIE.VID")
subprocess.run([sys.executable, "../afterglow/tools/disc.py", "../../files/IPGNUSRC.zip",
                vol, str(work), "T-99904G", f"{vol} / CHROMALIFT AB", "J"], check=True, stdout=subprocess.DEVNULL)
m = Movie(name)
cue = f"dist/{vol}.cue"
s = Saturn(cue, options={"beetle_saturn_region": "Europe"} if pal else None)
reference = m.reference()
last = prev = observed = 0
rows, expected, shown = [], {}, 0
for t in s.playback(m.frames, image=True):
    for sample in s.samples(last, t[1]):
        rows.append([int(x) for x in sample])
        i = sample[0]
        frame = next(reference)
        if i + 1 == t[1]:
            y = s.peek(0x06018000 + (i & 1) * 71680, 71680)
            c = s.peek(0x0603B000 + (i & 1) * 17920, 17920)
            assert y + c == frame.tobytes(), f"SH-2 planes differ on frame {i + 1}"
            observed += 1
        expected[i + 1] = m.render(i, frame)
    last = t[1]
    n = t[8]
    if prev:
        h, w = s.image.shape[:2]
        a = s.image[(h - 224) // 2 :][:224, (w - 320) // 2 :][:, :320]
        assert np.array_equal(a, expected[prev]), f"wrong pixels on field {s.frame}, frame {prev}"
        shown += 1
        if n != prev:
            del expected[prev]
    prev = n
s.close()
late = t[5]
for f in work.parent.glob(vol + "*"):
    shutil.rmtree(f, ignore_errors=True)
for ext in (".cue", ".iso", ".zip"):
    Path(f"dist/{vol}{ext}").unlink(missing_ok=True)
out = Path("out/ab")
out.mkdir(parents=True, exist_ok=True)
json.dump({"name": name, "mode": mode, "slow": slow, "fps": m.fps, "pal": s.pal, "clock": s.clock,
           "late": late, "observed": observed, "fields": shown, "rows": rows},
          open(out / f"{name}-{mode}-{slow}.json", "w"))
r = np.array(rows, float)
ms = r[:, 1] * 32 / s.clock * 1000
print(f"{name} mode {mode} slow {slow}: {len(rows)} frames, {observed} planes and {shown} fields match, "
      f"{late} late, decode mean {ms.mean():.2f} ms p95 {np.percentile(ms, 95):.2f} worst {ms.max():.2f}")
