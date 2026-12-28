"""Record a verified distribution disc and make a fourfold pixel-scaled MP4."""

import argparse
import json
import subprocess
from pathlib import Path

from check import run
from svid import Movie


def record(name):
    pal = name == "VESPERS25"
    clock = 3271557 if pal else 3920754
    run(name, release=True, record=True, pal=pal)
    m = Movie(name)
    build = Path("build")
    out = build / "recordings"
    out.mkdir(exist_ok=True)
    path = out / f"{name}.mp4"
    credit = ("Big Buck Bunny © 2008 Blender Foundation, https://www.bigbuckbunny.org/ "
              "(CC BY 3.0, https://creativecommons.org/licenses/by/3.0/). Cropped and re-encoded."
              if name == "BUNNY24" else "From the saturn-docs RAM cartridge demos.")
    subprocess.run([
        "ffmpeg", "-v", "error", "-y",
        "-f", "rawvideo", "-pixel_format", "rgb24", "-video_size", "320x224",
        "-framerate", f"{clock}/65536", "-i", build / f"{name}.raw", "-i", build / f"{name}.wav",
        "-vf", "scale=1280:896:flags=neighbor:out_color_matrix=bt709,format=yuv420p",
        "-colorspace", "bt709", "-color_trc", "bt709", "-color_primaries", "bt709",
        "-c:v", "libx264", "-threads", "4", "-preset", "slow", "-crf", "13", "-g", "120",
        "-video_track_timescale", "90000", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart",
        "-metadata", f"title=ChromaLift · {name} · Sega Saturn",
        "-metadata", "comment=Beetle Saturn capture. " + credit, path,
    ], check=True)
    probe = subprocess.check_output(["ffprobe", "-v", "error", "-show_streams", "-of", "json", path])
    video, audio = json.loads(probe)["streams"]
    assert (video["codec_name"], video["width"], video["height"]) == ("h264", 1280, 896)
    assert int(video["nb_frames"]) == round(m.frames * clock / (65536 * m.fps))
    assert (audio["codec_name"], audio["channels"], audio["sample_rate"]) == ("aac", 2, "44100")
    for stream in video, audio:
        assert abs(float(stream["duration"]) - m.frames / m.fps) < 65536 / clock
    print(f"PASS  {path}  {video['nb_frames']} fields, {audio['duration']} s stereo")


if __name__ == "__main__":
    names = [line.split()[0] for line in Path("tests/frames.sha256").read_text().splitlines()]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name", choices=names)
    record(parser.parse_args().name)
