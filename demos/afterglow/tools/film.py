"""Export an integer-scaled movie and inline preview of a Beetle NTSC run."""

import argparse
import subprocess
import wave
from fractions import Fraction
from pathlib import Path

import numpy as np
from PIL import Image

chapters = [
    "Afterglow",
    "Glass Meridian / VDP1 half-transparency",
    "Pelagia / Eight per-pixel blend ratios",
    "Orrery / RBG0 and RBG1",
    "Vermilion / Line color and SCU DSP",
    "Arcology / 640 x 448 interlaced",
    "Penumbra / Ray-traced vertex lighting",
    "Supernova / Dual SH-2 environment mapping",
]


def cut(path):
    t = np.loadtxt(path / "timeline.csv", dtype=np.int64, delimiter=",")
    scene = np.loadtxt(path / "trace.csv", dtype=np.int64, delimiter=",")[:, 1]
    assert len(scene) == len(t)
    starts = np.flatnonzero((scene < 8) & (scene != np.roll(scene, 1)))
    assert np.array_equal(scene[starts[:9]], [*range(8), 0]), "Record a full automatic loop"
    first, end = int(starts[0]), int(starts[8])
    raw = np.memmap(path / "frames.rgb", dtype=np.uint8, mode="r", shape=(len(t), 448, 640, 3))
    # Arcology updates scroll once per field pair. A woven output at the
    # intermediate field mixes two positions. Select the complete pairs,
    # holding each for two fields. Do not interpolate, blur or drop scanlines.
    hires = np.flatnonzero(t[:, 1] == 660)
    lo, hi = hires[0], hires[-1]
    assert starts[4] < lo < starts[5] < hi < starts[6] and len(hires) == hi - lo + 1

    def comb(frame):
        a = raw[frame, 280:352].astype(np.int16)
        return np.abs(np.diff(a, axis=0)).mean()

    scores = [np.mean([comb(i) for i in range((lo + 100) // 2 * 2 + k, hi - 100, 16)]) for k in range(2)]
    parity = np.argmin(scores)
    assert max(scores) > 1.05 * min(scores), "Check field pairing"
    video = np.arange(first, end)
    mask = (video >= lo) & (video < hi) & (video % 2 != parity)
    video[mask] += 1
    audio_start, audio_stop = (int(t[i - 1, -1]) for i in (first, end))
    with wave.open(str(path / "show.wav"), "rb") as src, wave.open(str(path / "cut.wav"), "wb") as dst:
        assert src.getnframes() == t[-1, -1] and src.getframerate() == 44100
        src.setpos(audio_start)
        dst.setparams(src.getparams())
        dst.writeframes(src.readframes(audio_stop - audio_start))
    rate = Fraction(len(video) * 44100, audio_stop - audio_start).limit_denominator(5000)
    drift = (t[first:end, -1] - audio_start) / 44100 - np.arange(1, len(video) + 1) / float(rate)
    assert 59 < rate < 60 and np.abs(drift).max() < 0.025
    print(
        f"Loop [{first},{end}), {rate} Hz, paired on parity {parity}, max A/V skew {max(abs(drift)):.4f}s",
        flush=True,
    )
    with (path / "chapters.txt").open("w") as f:
        print(";FFMETADATA1\ntitle=Afterglow / Six studies for Sega Saturn", file=f)
        times = [round((int(i) - first) * 1000 / rate) for i in starts[:9]]
        for start, stop, name in zip(times, times[1:], chapters):
            print(f"[CHAPTER]\nTIMEBASE=1/1000\nSTART={start}\nEND={stop}\ntitle={name}", file=f)
    return raw, video, rate


def preview(raw, video, output):
    # Eight short excerpts from the captured loop, at the original gameplay speed.
    frames = []
    for offset in [300, 843, 1960, 2555, 3650, 4470, 5690, 6670]:
        for i in range(offset, offset + 72, 5):
            frames.append(Image.fromarray(raw[video[i]]))
    frames[0].save(
        output, save_all=True, append_images=frames[1:], duration=84, loop=0, quality=82, method=4
    )


def save_stills(raw, companion, output):
    # Use a second run of the unmodified disc with C held for each
    # comparison. Avoid lossy encoding differences across the wipe.
    output.mkdir(parents=True, exist_ok=True)
    Image.fromarray(raw[360]).save(output / "0.png")
    for i, f in enumerate((900, 1800, 2850, 3780, 4561, 5730, 6690), 1):
        normal = Image.fromarray(raw[f])
        comparison = companion / f"{f:05}.png"
        with Image.open(comparison) as img:
            assert img.size == normal.size and img.tobytes() != normal.tobytes()
        normal.save(output / f"{i}.png")
        (output / f"{i}-c.png").write_bytes(comparison.read_bytes())


def encode(raw, video, rate, path, output, *, size="1920:1344", bitrate="6100k"):
    # Stream the original pixels twice. Avoid an extra 6 GB intermediate.
    for stage in (1, 2):
        args = [
            "ffmpeg",
            "-y",
            "-loglevel",
            "warning",
            "-stats",
            "-stats_period",
            "10",
            "-f",
            "rawvideo",
            "-pix_fmt",
            "rgb24",
            "-s",
            "640x448",
            "-framerate",
            str(rate),
            "-i",
            "pipe:0",
        ]
        if stage == 2:
            args += [
                "-i",
                path / "cut.wav",
                "-f",
                "ffmetadata",
                "-i",
                path / "chapters.txt",
                "-map",
                "0:v:0",
                "-map",
                "1:a:0",
                "-map_metadata",
                "2",
                "-map_chapters",
                "2",
            ]
        args += [
            "-vf",
            f"scale={size}:flags=neighbor:out_color_matrix=bt709,format=yuv420p",
            "-c:v",
            "libx264",
            "-preset",
            "slow",
            "-tune",
            "animation",
            "-threads",
            "20",
            "-colorspace",
            "bt709",
            "-color_primaries",
            "bt709",
            "-color_trc",
            "bt709",
            "-b:v",
            bitrate,
            "-maxrate",
            "18000k",
            "-bufsize",
            "24000k",
            "-g",
            "180",
            "-passlogfile",
            path / "film",
            "-pass",
            str(stage),
        ]
        if stage == 1:
            args += ["-an", "-f", "null", "-"]
        else:
            args += ["-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", output]
        with subprocess.Popen(args, stdin=subprocess.PIPE) as proc:
            for frame in video:
                proc.stdin.write(raw[frame])
            proc.stdin.close()
            if proc.wait():
                raise subprocess.CalledProcessError(proc.returncode, args)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--out", type=Path, default=Path("media"))
    parser.add_argument("--preview-only", action="store_true")
    parser.add_argument("--compare", type=Path, help="Comparison run from tests/run.sh")
    opts = parser.parse_args()
    opts.out.mkdir(parents=True, exist_ok=True)
    pixels, frames, fps = cut(opts.capture)
    preview(pixels, frames, opts.out / "preview.webp")
    if opts.compare:
        save_stills(pixels, opts.compare, opts.out / "stills")
    if not opts.preview_only:
        encode(pixels, frames, fps, opts.capture, opts.out / "Afterglow.mp4")
