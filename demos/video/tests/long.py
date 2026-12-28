"""long.py NAME TIMES [PITCH]: play a movie TIMES times as one long file, count late frames and follow the sound.
PITCH shifts the sound clock by that many steps of about 0.07%, far more than two crystals ever differ."""

import struct
import subprocess
import sys

import numpy as np
from svid import Movie
from saturn import Saturn, sound_lag

name, times = sys.argv[1], int(sys.argv[2])
shift = int(sys.argv[3]) if len(sys.argv) > 3 else 0
m = Movie(name)
assert m.frames % 2 == 0, "the two reference buffers swap every frame"
data = open(f"movies/{name}.VID", "rb").read()
lead = struct.unpack_from(">I", data, 36)[0]
size = m.spf + 8
tables, sound, video, flags = [], [], [], []
at = 18 * 2048
for _ in range(m.frames):
    n, fl, ab = struct.unpack_from(">IHH", data, at)
    a = at + 8 + (1280 if fl & 1 else 0)
    tables.append(data[at + 8 : a])
    sound += [data[k : k + size] for k in range(a, a + ab, size)]
    video.append(data[a + ab : at + n])
    flags.append(fl)
    at += n
subprocess.check_call(["mkdir", "-p", "build/long"])
total = m.frames * times
with open("build/long/MOVIE.VID", "wb") as f:
    f.write(bytes(18 * 2048))
    for n in range(total):
        k = n % m.frames
        a = b"".join(sound[i % m.frames] for i in (range(lead + 1) if n == 0 else (n + lead,)))
        f.write(
            struct.pack(">IHH", 8 + len(tables[k]) + len(a) + len(video[k]), flags[k], len(a))
            + tables[k]
            + a
            + video[k]
        )
    f.write(bytes(-f.tell() % 2048))
    head = bytearray(data[: 18 * 2048])
    struct.pack_into(">I", head, 16, total)
    struct.pack_into(">II", head, 28, m.pitch + shift, f.tell() // 2048 - 18)
    f.seek(0)
    f.write(head)
subprocess.check_call(["mkdir", "-p", "build/LONG/cd"])
subprocess.check_call(["cp", "build/player.bin", "build/LONG/cd/0.BIN"])
subprocess.check_call(["mv", "build/long/MOVIE.VID", "build/LONG/cd/MOVIE.VID"])
disc = ["../afterglow/tools/disc.py", "../../files/IPGNUSRC.zip", "LONG", "build/LONG", "T-99904G", "LONG", "J"]
subprocess.check_call([sys.executable, *disc])
s = Saturn("dist/LONG.cue")
s.keep_audio = True
when, prev = {}, 0
for t in s.playback(total):
    n = t[8]
    if n and n != prev:
        when[n - 1] = len(s.pcm) // 4
    prev = n
got = np.frombuffer(s.pcm, "<i2").reshape(-1, 2)
s.close()
print(f"{len(when)} of {total} frames shown, {total / m.fps / 60:.1f} minutes, {t[5]} late")
src = m.audio()
worst = 0
for n in range(m.fps, total - 2 * m.fps, max(1, total // 12)):
    n -= max(0, n % m.frames - (m.frames - 2 * m.fps))
    ms, q = sound_lag(got[:, 0], when[n], src[:, 0], m.rate, n % m.frames * m.spf)
    assert q > 0.5, (n, ms, q)
    worst = max(worst, abs(ms))
    print(f"  minute {n / m.fps / 60:5.2f}: sound {ms:+5.1f} ms (match {q:.3f})")
sys.exit(len(when) != total or t[5] > 0 or worst > 20)
