"""Audit uninterrupted playback, cartridge rejection and time travel."""

import itertools
import sys
import wave
from pathlib import Path

import numpy as np
from PIL import Image


def trace(path):
    rows = np.loadtxt(path / "trace.csv", dtype=np.int64, delimiter=",")
    assert np.array_equal(rows[:, 0], np.arange(len(rows)))
    return rows


def pcm(path):
    with wave.open(str(path / "show.wav")) as src:
        assert src.getparams()[:3] == (2, 2, 44100)
        return np.frombuffer(src.readframes(src.getnframes()), "<i2").astype(np.int32).reshape(-1, 2)


def sound(path):
    data = pcm(path)
    assert 70 * 44100 < len(data) < 80 * 44100
    peak = np.abs(data).max()
    assert 3000 < peak < 32767
    assert np.abs(data[:, 0] - data[:, 1]).mean() > 80
    assert all(
        np.abs(data[i : i + 44100]).mean() > 100 for i in range(10 * 44100, len(data) - 44100, 44100)
    )
    print(path.name, "stereo peak", peak)


def playback(path, rate):
    rows = trace(path)
    assert rows[-1, 1] < 8 and np.all(rows[20:, 7] == 0x5C)
    assert 64 in rows[rows[:, 1] == 256, 2]
    groups = np.split(rows, np.flatnonzero(np.diff(rows[:, 1])) + 1)
    assert [g[0, 1] for g in groups] == [128, 256, 512, *range(8), 0]
    first, last = groups[3][0, 0], groups[-1][0, 0]
    assert abs((last - first) / rate - 64) < 0.24
    ticks = rows[first:last, 2]
    assert ticks[0] == 0 and ticks[-1] >= 3836 and np.all(np.diff(ticks) >= 0)
    updates = rows[first + 1 : last, 3]
    assert np.all((np.diff(updates) >= 0) & (np.diff(updates) <= 1))
    for group in groups[3:-1]:
        assert np.all(group[:, 2] // 480 == group[:, 1])
        assert 3 < group[3:, 4].min() and group[:, 4].max() < 1248
        assert group[-1, 3] - group[0, 3] >= len(group) * 0.46
    print(
        path.name,
        last - first,
        "fields",
        len(set(updates)),
        "lists, maximum",
        rows[:, 4].max(),
        "commands",
    )
    sound(path)
    return rows[first:]


def controls(path):
    r = trace(path)
    assert set(r[:, 6]) == {0, 1, 2, 4, 8, 16, 32, 64, 128}
    assert len(set(r[560:620, 2])) == 1
    assert r[670, 2] > r[620, 2] + 24 and r[755, 2] < r[670, 2] - 22
    assert r[820, 2] > r[755, 2] + 20
    assert r[880, 1] == 1 and r[1220, 1] == 0
    assert r[1105, 2] > r[1050, 2] + 65 and r[1160, 2] < r[1105, 2] - 50
    audio = pcm(path)
    assert np.abs(audio[10 * 44100 : 12 * 44100]).max() < 20
    assert np.abs(audio[14 * 44100 : 16 * 44100]).mean() > 300
    return r[r[:, 1] < 8]


def hle(path):
    sound(path)
    views = [np.asarray(Image.open(path / f"{i:05}.png")) for i in range(600, 4441, 480)]
    assert all(a.shape == (224, 320, 3) and a.std() > 19 for a in views)
    assert all((a != b).mean() > 0.22 for a, b in itertools.pairwise(views))

    def palette(im):
        return np.histogramdd(im.reshape(-1, 3), bins=8, range=[(0, 256)] * 3)[0]

    same = [abs(palette(x) - palette(views[0])).sum() for x in views[1:]]
    assert np.argmin(same) == 7, "HLE disc did not return to the opening"
    print("HLE disc rendered eight scenes and looped")


def audit(root):
    print(root.name)
    samples = {}
    for r in [playback(root / "ntsc", 59.84), playback(root / "pal", 49.92), controls(root / "pad")]:
        for row in r:
            t, h = row[2], row[8]
            assert samples.setdefault(t, h) == h, "different cartridge sample at the same tick"
    assert len(set(samples.values())) > 2400
    print(len(samples), "distinct ticks across runs, matching cache samples")
    for cart, code in [("0", 0xFF), ("1", 0x5A), ("backup", 0x21)]:
        path = root / f"refuse-{cart}"
        rows = trace(path)
        assert rows[-1, 7] == code and np.all(rows[-40:, 1] == 0x404)
        assert not np.any(rows[:, 3:5]) and not np.any(rows[:, 8])
        assert np.asarray(Image.open(path / "00089.png")).std() > 19
    print("Pad controls, pause audio and all three cartridge refusals OK")
    hle(root / "disc")


for title in ["VESPERS", "BREAKWATER"]:
    audit(Path(sys.argv[1], title))
