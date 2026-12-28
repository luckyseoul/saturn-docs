"""late.py NAME FPS [core_option=value ...] plays a disc and counts late frames."""

import sys

import numpy as np

from saturn import Saturn
from svid import Movie

name, fps = sys.argv[1], int(sys.argv[2])
options = dict(a.split("=", 1) for a in sys.argv[3:])
m = Movie(name, "build/SLOW/cd/MOVIE.VID" if name == "SLOW" else None)
assert m.fps == fps
s = Saturn(m.cue, options=options)
if options.get("beetle_saturn_region") == "Europe":
    assert s.pal, "core did not select PAL"
times = []
prev = 0
for t in s.playback(m.frames):
    times.extend(sample[1] for sample in s.samples(len(times), t[1]))
    assert prev <= t[8] <= prev + 1, (prev, t[8])
    prev = t[8]
s.close()
load = 100 * np.array(times) * 32 * fps / s.clock
print(f"{name} {'PAL' if s.pal else 'NTSC'}  {len(times)} frames, {t[5]} late, mean {load.mean():.1f}% worst {load.max():.1f}%")
sys.exit(name != "SLOW" and t[5] > 0)
