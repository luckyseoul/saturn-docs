"""film.py NAME: record one pass of the video and audio outputs and check both.
Leaves build/NAME.raw (rgb24, 320x224, one picture per field) and build/NAME.wav."""

import collections
import struct
import sys

import numpy as np
from saturn import Movie, Saturn, sound_lag, symbol

m = Movie(sys.argv[1])
out = "build/" + sys.argv[1]
want = np.memmap(m.ref + ".rgb", dtype=np.uint8, mode="r").reshape(-1, 224, 320, 3)
shown = symbol("_shown")
s = Saturn(m.cue, wav=out + ".wav")
prev = wrong = 0
seen = collections.Counter()
start = None
with open(out + ".raw", "wb") as raw:
    while True:
        s.step(image=True)
        t = s.trace()
        n = struct.unpack(">I", s.peek(shown, 4))[0]
        if n and s.image is not None:
            h, w = s.image.shape[:2]
            a = s.image[(h - 224) // 2 :][:224, (w - 320) // 2 :][:, :320]
            if start is None:
                start = len(s.pcm) // 4
            if prev:  # this field shows the frame that was current at the last blanking
                wrong += bool((a != want[prev - 1]).any())
                seen[prev] += 1
                raw.write(a.tobytes())
        prev = n
        if t[0] == 0x600D or t[0] & 0xFF00 == 0xBA00:
            break
got = np.frombuffer(bytes(s.pcm), "<i2").reshape(-1, 2).astype(np.float32)
s.close()
fields = dict(sorted(collections.Counter(seen.values()).items()))
print(f"{len(seen)} of {m.frames} frames on screen, fields per frame {fields}, {wrong} fields with a wrong pixel")
src = np.fromfile(m.ref + ".pcm", "<i2").reshape(-1, 2).astype(np.float32)[: m.frames * m.spf]
worst = 0
for sec in range(1, m.frames // m.fps - 1, max(1, m.frames // m.fps // 4)):
    lag = [sound_lag(got[:, c], start + sec * 44100, src[:, c], m.rate, sec * m.rate) for c in (0, 1)]
    worst = max(worst, abs(lag[0][0]), abs(lag[1][0]))
    print(f"  sound at {sec:2d} s: " + ", ".join(f"{c} {ms:+.1f} ms (match {q:.3f})" for c, (ms, q) in zip("LR", lag)))
sys.exit(t[0] != 0x600D or len(seen) != m.frames or wrong > 0 or worst > 20)
