"""Toggle the on-screen meter, check its removal and exercise the disc error paths."""

import struct
import tempfile
from pathlib import Path

import numpy as np

from saturn import Saturn
from svid import Movie


def meter(movie):
    reference = movie.reference()
    s = Saturn(movie.cue)
    prev = 0
    marked = restored = 0
    for t in s.playback(movie.frames, image=True):
        # Libretro joypad R is Saturn C in the core's default mapping.
        s.key = 1 << 11 if 12 <= t[1] < 15 or 30 <= t[1] < 33 else 0
        if prev:
            h, w = s.image.shape[:2]
            field = s.image[(h - 224) // 2 :][:224, (w - 320) // 2 :][:, :320]
            if 17 <= prev <= 29:
                diff = np.any(field != picture, axis=-1)
                assert diff.any(), "meter never appeared"
                x, y = (movie.box[0] + 19) & ~3, movie.box[1] + 12
                diff[y : y + 10, x : x + 160] = False
                assert not diff.any(), "meter altered pixels outside its rectangle"
                marked += 1
            if prev >= 36:
                assert np.array_equal(field, picture), "meter left stale pixels"
                restored += 1
        if prev != t[8]:
            picture = movie.render(prev, next(reference))
        prev = t[8]
        if prev == 48:
            break
    reference.close()
    s.close()
    assert marked and restored
    print(f"PASS  C button, {marked} fields with meter and {restored} clean fields after removal")


def reject(movie):
    cue = Path(movie.cue)
    image = cue.with_suffix(".iso").read_bytes()
    off = image.index(movie.path.read_bytes()[:128])
    with tempfile.TemporaryDirectory() as temp:
        copy = Path(temp) / cue.name
        copy.write_bytes(cue.read_bytes())
        for field, value in [(12, 0), (32, 0), (48, 257), (52, 2), (18 * 2048, 4), (18 * 2048 + 4, 0)]:
            bad = bytearray(image)
            struct.pack_into(">I", bad, off + field, value)
            copy.with_suffix(".iso").write_bytes(bad)
            s = Saturn(str(copy))
            for _ in range(1800):
                s.step()
                if s.trace()[0] == 0xBAD3:
                    break
            else:
                raise AssertionError(f"invalid header field at {field} was accepted")
            s.close()
    print("PASS  invalid frame rate, sector count, preload, colour flag, chunk size and first table")


m = Movie("BUNNY24")
meter(m)
reject(m)
