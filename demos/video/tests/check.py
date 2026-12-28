"""Check decoded planes, every displayed field, both audio channels and deadlines."""

import argparse
import hashlib
import wave
from collections import Counter
from contextlib import nullcontext
from pathlib import Path

import numpy as np

from saturn import Saturn, sound_lag
from svid import Movie


def check_audio(m, got, start, src):
    seconds = m.frames // m.fps
    for sec in range(1, seconds - 1, min(60, max(1, seconds // 4))):
        for ch in range(2):
            first = sec * m.rate
            if not src[first : first + m.rate, ch].any():
                continue  # silence cannot give a timing reference
            ms, match = sound_lag(got[:, ch], start + sec * 44100, src[:, ch], m.rate, first)
            print(f"  sound at {sec:2d} s {'LR'[ch]} {ms:+5.1f} ms (match {match:.3f})")
            assert abs(ms) <= 20 and match > 0.5, (sec, ch, ms, match)


def run(name, encoder=False, release=False, record=False, pal=False):
    m = Movie(name)
    if encoder:
        planes = np.memmap(m.ref + ".yc", "u1", "r").reshape(m.frames, 89600)
        pixels = np.memmap(m.ref + ".rgb", "u1", "r").reshape(m.frames, 224, 320, 3)
    cue = f"build/replay/{name}.cue" if release else m.cue
    s = Saturn(cue, options={"beetle_saturn_region": "Europe"} if pal else None)
    assert s.pal == pal, "unexpected video region"
    reference = m.reference()
    s.keep_audio = True
    last = prev = observed = 0
    rows, expected, seen = [], {}, Counter()
    yc, rgb = hashlib.sha256(), hashlib.sha256()
    start = None
    output = Path("build") / name
    fields = round(m.frames * (3271557 if s.pal else 3920754) / (65536 * m.fps))
    with output.with_suffix(".raw").open("wb") if record else nullcontext() as raw:
        for t in s.playback(m.frames, image=True):
            for sample in s.samples(last, t[1]):
                rows.append(sample)
                i = sample[0]
                frame = next(reference)
                # Only the latest completed buffer is stable at the field boundary.
                # The SH-2s may already be overwriting the other one.
                if i + 1 == t[1]:
                    y = s.peek(0x06018000 + (i & 1) * 71680, 71680)
                    c = s.peek(0x0603B000 + (i & 1) * 17920, 17920)
                    assert y + c == frame.tobytes(), f"SH-2 planes differ on frame {i + 1}"
                    observed += 1
                image = m.render(i, frame)
                if encoder:
                    assert np.array_equal(frame, planes[i]), f"decoded planes differ on frame {i + 1}"
                    assert np.array_equal(image, pixels[i]), f"RGB preview differs on frame {i + 1}"
                yc.update(frame)
                rgb.update(image)
                expected[i + 1] = image
                if m.frames > 3600 and (i + 1) % (m.fps * 60) == 0:
                    print(f"  {name}  {i + 1}/{m.frames} frames, {t[5]} late", flush=True)
            last = t[1]
            n = t[8]
            assert prev <= n <= prev + 1, (prev, n)
            if n and start is None:
                start = len(s.pcm) // 4
            if prev:  # the field just received began at the previous VBlank
                assert s.image is not None, f"missing video field {s.frame}"
                h, w = s.image.shape[:2]
                a = s.image[(h - 224) // 2 :][:224, (w - 320) // 2 :][:, :320]
                assert np.array_equal(a, expected[prev]), f"wrong pixels on field {s.frame}, frame {prev}"
                if raw and seen.total() < fields:
                    raw.write(a.tobytes())
                seen[prev] += 1
                if n != prev:
                    del expected[prev]
            prev = n
    s.close()
    assert next(reference, None) is None
    print(f"{name} {'PAL' if s.pal else 'NTSC'}  {last} decoded, {observed} stable buffers, "
          f"{len(seen)} shown, {seen.total()} fields matched, {t[5]} late")
    print("  fields per picture excluding the final hold", dict(sorted(Counter(list(seen.values())[:-1]).items())))
    assert len(seen) == len(rows) == m.frames and t[5] == 0
    hashes = [yc.hexdigest(), rgb.hexdigest()]
    print("  SHA256 (YC, RGB)", *hashes)
    if release:
        lines = Path("tests/frames.sha256").read_text().splitlines()
        assert [name, *hashes] in [line.split() for line in lines], f"{name} release hashes differ"
    r = np.array(rows, float)
    for label, x in zip(("frame time", "main SH-2", "second SH-2", "sound"), r[:, 1:5].T):
        x = x * (100 * 32 * m.fps / s.clock)
        print(f"  {label:12s} mean {x.mean():5.1f}%  95th percentile {np.percentile(x, 95):5.1f}%  worst {x.max():5.1f}%")
    if m.frames > 90:
        print(f"  buffer minimum {r[30:-60, 5].min() / 1024:.0f} KiB excluding first 30 and last 60 frames")
    got = np.frombuffer(s.pcm, "<i2").reshape(-1, 2)
    src = np.memmap(m.ref + ".pcm", "<i2", "r").reshape(-1, 2) if encoder else m.audio()
    check_audio(m, got, start, src)
    if record:
        pcm = got[start : start + round(m.frames * 44100 / m.fps)]
        assert seen.total() >= fields and len(pcm) == round(m.frames * 44100 / m.fps)
        with wave.open(str(output.with_suffix(".wav")), "wb") as wav:
            wav.setparams((2, 2, 44100, 0, "NONE", ""))
            wav.writeframes(pcm.tobytes())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name")
    parser.add_argument("--encoder", action="store_true", help="compare with the original encode in out/NAME")
    parser.add_argument("--release", action="store_true", help="use the discs unpacked by make verify and check hashes")
    parser.add_argument("--pal", action="store_true", help="use the European video clock")
    parser.add_argument("--record", action="store_true", help="save one pass of RGB fields and stereo PCM")
    run(**vars(parser.parse_args()))
