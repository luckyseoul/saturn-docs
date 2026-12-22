"""Fully decode the movie releases, optionally comparing against raw core frames."""

import json
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image


def check(title):
    movie = Path("media", title + ".mp4")
    probe = json.loads(
        subprocess.check_output(
            ["ffprobe", "-v", "error", "-of", "json", "-show_streams", "-show_chapters", movie]
        )
    )
    v = next(s for s in probe["streams"] if s["codec_type"] == "video")
    a = next(s for s in probe["streams"] if s["codec_type"] == "audio")
    assert (v["codec_name"], v["width"], v["height"]) == ("h264", 1280, 896)
    assert (a["codec_name"], a["channels"], a["sample_rate"]) == ("aac", 2, "44100")
    assert (
        abs(float(v["duration"]) - 64) < 0.1 and abs(float(a["duration"]) - float(v["duration"])) < 0.05
    )
    assert len(probe["chapters"]) == 8
    for i, ch in enumerate(probe["chapters"]):
        assert abs(float(ch["start_time"]) - 8 * i) < 0.11 and ch["tags"]["title"]
    with Image.open(movie.with_suffix(".webp")) as image:
        assert image.size == (320, 224) and image.n_frames >= 85
        for i in range(image.n_frames):
            image.seek(i)
            image.load()
    subprocess.run(["ffmpeg", "-v", "error", "-xerror", "-i", movie, "-f", "null", "-"], check=True)
    print(title, v["nb_frames"], "video frames,", a["duration"], "seconds of stereo")
    if len(sys.argv) == 1:
        return
    src = Path(sys.argv[1], title.upper(), "ntsc")
    trace = np.loadtxt(src / "trace.csv", dtype=int, delimiter=",")
    offset = np.flatnonzero(trace[:, 1] == 0)[0]
    raw = np.memmap(src / "frames.rgb", mode="r", dtype="u1", shape=(len(trace), 448, 640, 3))
    data = subprocess.check_output(
        [
            "ffmpeg",
            "-v",
            "error",
            "-i",
            movie,
            "-an",
            "-vf",
            r"select=eq(mod(n\,478)\,193),scale=320:224:flags=area",
            "-fps_mode",
            "passthrough",
            "-pix_fmt",
            "rgb24",
            "-f",
            "rawvideo",
            "-",
        ]
    )
    decoded = np.frombuffer(data, np.uint8).reshape(8, 224, 320, 3)
    sample = raw[offset + np.arange(8) * 478 + 193, ::2, ::2]
    error = np.abs(sample.astype(np.int16) - decoded).mean((1, 2, 3))
    print("RGB mean absolute errors", np.round(error, 2))
    assert max(error) < 10


for name in ("Vespers", "Breakwater"):
    check(name)
