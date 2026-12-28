"""Exercise the public presets on disposable footage, including a silent one-frame movie."""

import os
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np

from svid import Movie


def encode(root, src, name, args, threads, silent=True):
    command = ["./encode.sh", str(src), name, *args]
    result = subprocess.run(command, cwd=root, env=dict(os.environ, OMP_NUM_THREADS=str(threads)),
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    assert result.returncode == 0, result.stdout
    movie = Movie(name, root / "movies" / (name + ".VID"))
    prefix = root / "out" / name
    yc = np.memmap(prefix / "movie.yc", "u1", "r").reshape(movie.frames, 89600)
    rgb = np.memmap(prefix / "movie.rgb", "u1", "r").reshape(movie.frames, 224, 320, 3)
    for i, frame in enumerate(movie.reference()):
        assert np.array_equal(yc[i], frame)
        assert np.array_equal(rgb[i], movie.render(i, frame))
    if silent:
        assert not movie.audio().any()
    return movie


def spans(root):
    # The sound starts a quarter second into the source. Cut out the first
    # eighth, then split the resulting video but keep one continuous track.
    src = root / "delayed.mkv"
    subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "testsrc2=size=320x224:rate=24:d=1",
                    "-itsoffset", "0.25", "-f", "lavfi", "-i", "anoisesrc=r=44100:d=0.75:seed=5",
                    "-c:v", "ffv1", "-c:a", "pcm_s16le", src], check=True)
    m = encode(root, src, "DELAY", ["24", "", "0.125", "0.5"], 2, silent=False)
    assert m.frames == 12
    pcm = m.audio()
    assert not pcm[:m.rate // 9].any() and pcm[m.rate // 7:m.rate // 6].any()
    d = root / "out/DELAY"
    rgb = (d / "source.rgb").read_bytes()
    planes = bytearray()
    for i, name in enumerate(("first", "second")):
        (d / "part.rgb").write_bytes(rgb[i * len(rgb) // 2:(i + 1) * len(rgb) // 2])
        subprocess.run(["./enc", "part.rgb", "6", "250", "0", name, "24", "movie.cb", "300"],
                       cwd=d, check=True, stderr=subprocess.PIPE,
                       env=dict(os.environ, OMP_NUM_THREADS="1", SPF="1344"))
        planes.extend((d / (name + ".yc")).read_bytes())
    join = [sys.executable, "tools/mux.py", str(d / "first"), str(d / "movie.adp"),
            "1344", "32256", "24", str(d / "joined.VID"), str(d / "second")]
    subprocess.run(join, check=True)
    joined = Movie("JOIN", d / "joined.VID")
    assert joined.frames == 12 and 6 in joined.cuts and joined.sound == m.sound
    assert b"".join(frame.tobytes() for frame in joined.reference()) == planes
    before = joined.path.read_bytes()
    for bad in (join[:-1], join[:-1] + [str(root / "out/ONE/movie")]):
        assert subprocess.run(bad, stderr=subprocess.PIPE).returncode != 0
        assert joined.path.read_bytes() == before
    print("PASS  delayed soundtrack, shared patch books, continuous audio and rejected joins")


with tempfile.TemporaryDirectory(dir="build") as temp:
    root = Path(temp).resolve()
    for item in ("encoder", "tools", "encode.sh"):
        (root / item).symlink_to(Path(item).resolve())
    pattern = root / "test.mkv"
    black = root / "black.mkv"
    for source, path, count in [("testsrc2", pattern, 80), ("color=black", black, 3)]:
        join = ":" if "=" in source else "="
        video = source + join + "size=320x224:rate=60000/1001"
        subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", video,
                        "-frames:v", str(count), "-c:v", "ffv1", path], check=True)
    for option, fps, rate in [("15", 15, 34560), ("24", 24, 32256), ("pal", 25, 34000), ("30", 30, 34560)]:
        args = [option, "", "0.2", "1"]
        m = encode(root, pattern, f"TEST{fps}", args, 2)
        assert (m.fps, m.frames, m.rate) == (fps, fps, rate)
        print(f"PASS  {fps} fps, {rate} Hz, {m.frames} frames")
    repeat = encode(root, pattern, "REPEAT", args, 1)
    assert m.path.read_bytes() == repeat.path.read_bytes()
    still = encode(root, black, "ONE", [], 1)
    assert still.frames == 1 and still.fps == 24 and still.zero_chroma and not repeat.zero_chroma
    assert not (root / "out/ONE/movie.rgb").read_bytes().strip(b"\0")
    for args in [["BAD", "29"], ["BAD", "30", "3"], ["bad/name", "25"]]:
        assert subprocess.run(["./encode.sh", str(pattern), *args], cwd=root,
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode != 0
    print("PASS  thread counts, one black frame, invalid names, frame rates and budgets")
    spans(root)
