"""Fully decode the release film and check its timing and captured pixel content."""

import json
import subprocess
from fractions import Fraction
from pathlib import Path

import numpy as np
from PIL import Image

movie = Path("media/Afterglow.mp4")
probe = json.loads(
    subprocess.check_output(
        ["ffprobe", "-v", "error", "-of", "json", "-show_chapters", "-show_streams", movie]
    )
)
video = next(s for s in probe["streams"] if s["codec_type"] == "video")
audio = next(s for s in probe["streams"] if s["codec_type"] == "audio")
assert (video["codec_name"], video["width"], video["height"]) == ("h264", 1920, 1344)
assert (audio["codec_name"], audio["channels"], int(audio["sample_rate"])) == ("aac", 2, 44100)
assert 59.8 < Fraction(video["avg_frame_rate"]) < 59.9
assert int(video["nb_frames"]) == 7181
assert abs(float(video["duration"]) - 120) < 0.02
assert abs(float(video["duration"]) - float(audio["duration"])) < 0.002
starts = [float(c["start_time"]) for c in probe["chapters"]]
assert np.allclose(starts, [0, 8, 24, 40, 56, 72, 88, 104], atol=0.04)
assert movie.stat().st_size < 100 * 1024 * 1024
with Image.open("media/preview.webp") as preview:
    assert preview.is_animated and preview.size == (640, 448) and preview.n_frames == 120
    for f in range(preview.n_frames):
        preview.seek(f)
        preview.load()

# The first 29 fields precede the downbeat. Compare one frame per chapter
# with the direct, uncompressed emulator stills. Decode through the last frame.
frames = (360, 900, 1800, 2850, 3780, 4561, 5730, 6690)
select = "+".join(f"eq(n,{i - 29})" for i in frames)
raw = subprocess.check_output(
    [
        "ffmpeg",
        "-v",
        "error",
        "-xerror",
        "-i",
        movie,
        "-map",
        "0:v",
        "-vf",
        f"select='{select}',scale=640:448:flags=area",
        "-fps_mode",
        "passthrough",
        "-pix_fmt",
        "rgb24",
        "-f",
        "rawvideo",
        "pipe:1",
        "-map",
        "0:a",
        "-f",
        "null",
        "-",
    ]
)
rgb = np.frombuffer(raw, np.uint8).reshape(len(frames), 448, 640, 3)
for i, image in enumerate(rgb):
    reference = np.asarray(Image.open(f"media/stills/{i}.png"), dtype=float)
    delta = image - reference
    luma_rmse = np.mean((delta @ [0.2126, 0.7152, 0.0722]) ** 2) ** 0.5
    print(f"{i}  mean RGB error {np.abs(delta).mean():.2f}  luma RMS error {luma_rmse:.2f}")
    assert np.abs(delta).mean() < 5 and luma_rmse < 5
print("Complete decode, metadata, preview and eight reference frames OK")
