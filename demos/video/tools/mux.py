"""mux.py prefix audio.adp spf rate fps out.vid: header, tables and one chunk per frame, sound a few frames ahead."""

import math
import os
import struct
import sys

pre, adp, spf, rate, fps, out = (
    sys.argv[1],
    sys.argv[2],
    int(sys.argv[3]),
    int(sys.argv[4]),
    int(sys.argv[5]),
    sys.argv[6],
)
LEAD = 4
hdr = open(pre + ".hdr", "rb").read()
vid = open(pre + ".vid", "rb").read()
scn = open(pre + ".scn", "rb").read()
aud = open(adp, "rb").read()
bl = spf + 8
tables = {struct.unpack_from(">I", scn, o)[0]: scn[o + 4 : o + 1284] for o in range(0, len(scn), 1284)}
frames, o = [], 0
while o < len(vid):
    n = struct.unpack_from(">I", vid, o)[0]
    frames.append(vid[o + 4 : o + 4 + n])
    o += 4 + n
blocks = [aud[i : i + bl] for i in range(0, len(aud), bl)]
quiet = bytes(bl)


def get(i):
    return blocks[i] if i < len(blocks) else quiet


body = bytearray()
big = 0
for n, v in enumerate(frames):
    a = b"".join(get(i) for i in (range(LEAD + 1) if n == 0 else (n + LEAD,)))
    t = tables.get(n, b"")
    size = 8 + len(t) + len(a) + len(v)
    assert size % 4 == 0
    body += struct.pack(">IHH", size, 1 if t else 0, len(a)) + t + a + v
    big = max(big, size)
assert big < 24 * 2048
body += bytes(-len(body) % 2048)
oct_ = math.floor(math.log2(rate / 44100))
fns = round((rate / 44100 / 2**oct_ - 1) * 1024)
box = [int(v) for v in open(pre + ".box").read().split()] if os.path.exists(pre + ".box") else [0, 0, 320, 224]
head = struct.pack(
    ">4sIHHIIIIIII4H",
    b"SVID",
    2,
    320,
    224,
    fps,
    len(frames),
    rate,
    spf,
    (oct_ & 15) << 11 | fns,
    len(body) // 2048,
    LEAD,
    *box,
)
data = head.ljust(2048, b"\0") + hdr
data += bytes(18 * 2048 - len(data))
open(out, "wb").write(data + body)
total = len(body) / len(frames) * fps / 1000
hz = 44100 * 2**oct_ * (1 + fns / 1024)
print(f"{len(frames)} frames, {total:.1f} KB/s with sound, largest chunk {big}, sound at {hz:.1f} Hz")
