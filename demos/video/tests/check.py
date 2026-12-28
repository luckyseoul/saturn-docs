"""check.py NAME: compare every decoded frame in Saturn memory with the encoder's own picture, and report the load."""

import sys

import numpy as np
from saturn import CLOCK, Movie, Saturn

m = Movie(sys.argv[1])
want = np.memmap(m.ref + ".yc", dtype=np.uint8, mode="r").reshape(-1, 320 * 224 * 5 // 4)
s = Saturn(m.cue)
last = bad = 0
rows = []
while True:
    s.step()
    t = s.trace()
    if t[1] != last:
        last = t[1]
        n = last - 1
        y = np.frombuffer(s.peek(0x06018000 + (n & 1) * 0x11800, 71680), np.uint8)
        c = np.frombuffer(s.peek(0x0603B000 + (n & 1) * 0x4600, 17920), np.uint8)
        bad += bool((y != want[n][:71680]).any() or (c != want[n][71680:]).any())
        assert (t[4] >> 8 & 255) + (t[4] & 255) == 14, "a row was decoded twice or not at all"
        rows.append((n, t[2], t[3] >> 16, t[3] & 65535, t[4] >> 16, t[6]))
    if t[0] == 0x600D or t[0] & 0xFF00 == 0xBA00:
        break
s.close()
print(f"{last} of {m.frames} frames decoded, {bad} differ from the encoder, {t[5]} late")
r = np.array(rows, float)
slot = CLOCK / m.fps / 32
for name, x in (("frame time", r[:, 1]), ("main SH-2", r[:, 2]), ("second SH-2", r[:, 3]), ("sound", r[:, 4])):
    x = 100 * x / slot
    print(f"  {name:12s} mean {x.mean():5.1f}%  95th percentile {np.percentile(x, 95):5.1f}%  worst {x.max():5.1f}%")
print(f"  buffer never below {r[30:-60, 5].min() / 1024:.0f} KB after the start")
sys.exit(t[0] != 0x600D or last != m.frames or bad or t[5])
