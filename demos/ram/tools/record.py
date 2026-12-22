"""Export both films from the 4 MB test suite's raw Beetle Saturn recordings."""

import argparse
import sys
import wave
from fractions import Fraction
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "afterglow/tools"))
from film import encode

CUTS = {
    "Vespers": (
        [
            "The Drowned Choir",
            "The nave",
            "Procession",
            "The antlered one",
            "Porcelain",
            "Pupil",
            "The rush",
            "Eclipse",
        ],
        [147, 630, 1162, 1697, 2159, 2620, 3165, 3525],
    ),
    "Breakwater": (
        [
            "The Last Express",
            "Platform seven",
            "Crossfire",
            "Suspension",
            "Brass",
            "On the deck",
            "Vault",
            "Departure",
        ],
        [129, 526, 1056, 1612, 1980, 2565, 2990, 3510],
    ),
}


def export(root, title, preview_only):
    src = root / title.upper() / "ntsc"
    trace = np.loadtxt(src / "trace.csv", dtype=np.int64, delimiter=",")
    timeline = np.loadtxt(src / "timeline.csv", dtype=np.int64, delimiter=",")
    assert np.array_equal(trace[:, 0], timeline[:, 0])
    scene = trace[:, 1]
    cuts = np.flatnonzero((scene < 8) & (scene != np.roll(scene, 1)))
    assert np.array_equal(scene[cuts], [*range(8), 0])
    first, end = int(cuts[0]), int(cuts[-1])
    raw = np.memmap(src / "frames.rgb", mode="r", dtype=np.uint8, shape=(len(trace), 448, 640, 3))
    assert np.all(timeline[first:end, 1:3] == [330, 240])
    start, stop = (int(timeline[i - 1, 3]) for i in (first, end))
    with wave.open(str(src / "show.wav")) as audio, wave.open(str(src / "cut.wav"), "wb") as dst:
        assert audio.getnframes() == timeline[-1, 3] and audio.getframerate() == 44100
        dst.setparams(audio.getparams())
        audio.setpos(start)
        dst.writeframes(audio.readframes(stop - start))
    rate = Fraction((end - first) * 44100, stop - start).limit_denominator(5000)
    drift = (timeline[first:end, 3] - start) / 44100 - np.arange(1, end - first + 1) / float(rate)
    assert 59 < rate < 60 and np.abs(drift).max() < 0.025
    print(
        title, end - first, "fields at", float(rate), "Hz, max audio skew", max(abs(drift)), flush=True
    )
    titles, offsets = CUTS[title]
    with (src / "chapters.txt").open("w") as metadata:
        print(f";FFMETADATA1\ntitle={title} / {titles[0]}", file=metadata)
        times = [round((int(i) - first) * 1000 / rate) for i in cuts]
        for a, b, label in zip(times, times[1:], titles):
            print(f"[CHAPTER]\nTIMEBASE=1/1000\nSTART={a}\nEND={b}\ntitle={label}", file=metadata)
    excerpts = [
        Image.fromarray(raw[first + i, ::2, ::2])
        for offset in offsets
        for i in range(offset, offset + 70, 5)
    ]
    media = Path("media")
    media.mkdir(exist_ok=True)
    excerpts[0].save(
        media / (title + ".webp"),
        save_all=True,
        append_images=excerpts[1:],
        duration=84,
        loop=0,
        quality=82,
        method=4,
    )
    if not preview_only:
        encode(
            raw,
            range(first, end),
            rate,
            src,
            media / (title + ".mp4"),
            size="1280:896",
            bitrate="6200k" if title == "Breakwater" else "4200k",
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--title", choices=CUTS)
    parser.add_argument("--preview-only", action="store_true")
    args = parser.parse_args()
    for title in [args.title] if args.title else CUTS:
        export(args.capture, title, args.preview_only)
