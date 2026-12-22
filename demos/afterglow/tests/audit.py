"""Check execution traces, sound, control paths and selected emulator frames."""

import sys
import wave
from pathlib import Path

import numpy as np
from PIL import Image

root = Path(sys.argv[1])


def timeline(name):
    t = np.loadtxt(root / name / "trace.csv", delimiter=",", dtype=np.int64)
    assert np.array_equal(t[:, 0], np.arange(len(t)))
    groups = np.split(t, np.flatnonzero(np.diff(t[:, 1])) + 1)
    return t, [g for g in groups if g[0, 1] < 8]


def waveform(name):
    with wave.open(str(root / name / "show.wav")) as f:
        assert f.getparams()[:3] == (2, 2, 44100)
        pcm = np.frombuffer(f.readframes(f.getnframes()), "<i2").astype(np.int32).reshape(-1, 2)
    assert 120 * 44100 < len(pcm) < 130 * 44100
    assert 1000 < np.abs(pcm).max() < 32767
    assert np.abs(pcm[:, 0] - pcm[:, 1]).mean() > 100
    assert all(np.abs(pcm[i : i + 44100]).mean() > 100 for i in range(44100, len(pcm) - 44100, 44100))
    print(name, "stereo peak", np.abs(pcm).max())


for name, rate in [("show", 59.84), ("pal", 49.92)]:
    trace, chapters = timeline(name)
    assert [g[0, 1] for g in chapters] == [*range(8), 0]
    fields = chapters[-1][0, 0] - chapters[0][0, 0]
    assert abs(fields / rate - 120) < 0.25
    for scene, rows in enumerate(chapters[:8]):
        # Sample 0 can straddle scene entry before the first list finishes.
        rows = rows[1:]
        assert rows[-1, 2] >= (447 if scene == 0 else 927)
        assert np.all(np.diff(rows[:, 2]) >= 0)
        assert np.all(np.diff(rows[:, 3]) == 1), f"missed field in {scene}"
        assert 3 <= rows[:, 4].min() and rows[:, 4].max() < 1792
        if scene == 4:
            assert np.all(rows[:, 8] == 0x40000), "SCU DSP result mismatch"
        elif scene == 7:
            assert np.all((10000 < rows[:, 8]) & (rows[:, 8] <= 10720)), "worker timed out"
        else:
            assert (
                rows[:, 8].max() in range(58, 64) if not scene else rows[:, 8].max() in range(121, 128)
            )
    print(name, fields, "fields, command high water", trace[:, 4].max(), "DSP and second SH-2 OK")
    waveform(name)

_, changes = timeline("pad")
assert [g[0, 1] for g in changes] == [*range(8), 6, 5]
assert all(np.any(g[:, 6] & 32) for g in changes[1:8])
_, repeat = timeline("repeat")
assert [g[0, 1] for g in repeat] == [0, 0, 1]
print("Next, previous, compare, Start repeat and resume OK")

show, _ = timeline("show")
comparison, _ = timeline("compare")
for scene, frame in enumerate([900, 1800, 2850, 3780, 4561, 5730, 6690], 1):
    assert np.array_equal(show[frame, :4], comparison[frame, :4])
    assert show[frame, 1] == scene and comparison[frame, 6] == 32
    a, b = [
        np.asarray(Image.open(root / run / f"{frame:05}.png")).astype(np.int16)
        for run in ("show", "compare")
    ]
    assert a.shape == b.shape == (448, 640, 3)
    change = np.count_nonzero((a != b).any(axis=2))
    assert change > 1000
    print(scene, "frame", frame, "pixels changed by C", change)

waveform("disc")
# HLE boot has no instrumentation. Check for a rendered scene in each time
# interval, the resolution switch, and a return to the opening star field.
snaps = [
    Image.open(root / "disc" / f"{i:05}.png")
    for i in (345, 1035, 2070, 2760, 3795, 4485, 5865, 6555, 7479)
]
assert [im.size for im in snaps] == [(320, 224)] * 5 + [(640, 448)] + [(320, 224)] * 3
assert all(np.asarray(im).std() > 25 for im in snaps)


def palette(im):
    return np.histogramdd(np.asarray(im).reshape(-1, 3), bins=8, range=[(0, 256)] * 3, density=True)[0]


first = palette(snaps[0])
dist = [np.abs(first - palette(im)).sum() for im in snaps[1:]]
assert np.argmin(dist) == 7
print("HLE disc rendered all eight intervals, switched resolution and looped")

if (root / "stress/trace.csv").exists():
    _, tests = timeline("stress")
    assert [g[0, 1] for g in tests] == [0, 7, 7, 0, 7, 6, 5, 6, 5, 6, 7, 0, 7, *range(8), 0]
    for rows in tests:
        if rows[0, 1] == 7:
            assert rows[1:, 8].min() > 10000
        if rows[0, 1] == 4:
            assert np.all(rows[1:, 8] == 0x40000)
        assert np.all(np.diff(rows[1:, 3]) == 1)
    print("Six worker starts, three interlace visits and automatic loop OK")
