"""Decode the same achromatic stream through both Saturn code paths."""

import os
import subprocess
import sys
import tempfile
from pathlib import Path

from svid import Movie


root = Path.cwd()
ip = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(dir="build") as temp:
    work = Path(temp).resolve()
    for item in ("encoder", "tools", "encode.sh"):
        (work / item).symlink_to(root / item)
    os.chdir(work)
    subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                    "testsrc2=size=320x224:rate=24:duration=2,format=gray",
                    "-c:v", "ffv1", "gray.mkv"], check=True)
    subprocess.run(["./encode.sh", "gray.mkv", "GRAY", "24", "150"], check=True)
    Path("build/reference").symlink_to(root / "build/reference")
    original = Movie("GRAY")
    assert original.frames == 48 and original.zero_chroma
    for frame in original.reference():
        assert not frame[71680:].any()
    general = bytearray(original.path.read_bytes())
    general[52:56] = bytes(4)
    Path("movies/GENERAL.VID").write_bytes(general)
    Path("out/GENERAL").symlink_to(work / "out/GRAY")
    Path("dist").mkdir()
    for name in ("GRAY", "GENERAL"):
        cd = Path("build") / name / "cd"
        cd.mkdir(parents=True)
        (cd / "0.BIN").write_bytes((root / "build/player.bin").read_bytes())
        (cd / "MOVIE.VID").write_bytes(Path(f"movies/{name}.VID").read_bytes())
        subprocess.run([sys.executable, root / "../afterglow/tools/disc.py", ip,
                        name, cd.parent, "T-99904G", name, "J"], check=True)
        subprocess.run([sys.executable, root / "tests/check.py", name, "--encoder"], check=True)
    print("PASS  both player paths agree with the same monochrome encoder references")
