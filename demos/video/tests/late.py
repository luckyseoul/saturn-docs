"""late.py NAME FPS [core_option=value ...]: play dist/NAME.cue once, count late frames and report the load.
Try beetle_saturn_region=Europe for PAL, or SLOW after "make slow"."""

import sys

import numpy as np
from saturn import CLOCK, Saturn

fps = int(sys.argv[2])
s = Saturn(f"dist/{sys.argv[1]}.cue", options=dict(a.split("=", 1) for a in sys.argv[3:]))
time = []
while True:
    s.step()
    t = s.trace()
    if t[1] != len(time):
        time += [t[2] * 32] * (t[1] - len(time))
    if t[0] == 0x600D or t[0] & 0xFF00 == 0xBA00:
        break
s.close()
load = 100 * np.array(time) / CLOCK * fps
print(f"{sys.argv[1]}: {len(time)} frames, {t[5]} late, load mean {load.mean():.0f}% worst {load.max():.0f}%")
sys.exit(t[0] != 0x600D)
