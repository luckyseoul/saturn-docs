"""Verify the packaged player, movie, row streams and decoded frame hashes without a Saturn core."""

import argparse
import hashlib
import struct
from pathlib import Path
from zipfile import ZipFile

from svid import Movie


def files(iso):
    assert iso[:16] == b"SEGA SEGASATURN "
    pvd = 16 * 2048
    assert iso[pvd : pvd + 7] == b"\x01CD001\x01"
    root = struct.unpack_from("<I", iso, pvd + 158)[0] * 2048
    entries = {}
    pos = root
    while iso[pos]:
        sector, size = struct.unpack_from("<I4xI", iso, pos + 2)
        name = iso[pos + 33 : pos + 33 + iso[pos + 32]].split(b";")[0]
        if not iso[pos + 25] & 2:
            data = iso[sector * 2048 : sector * 2048 + size]
            assert len(data) == size and name not in entries
            entries[name] = data
        pos += iso[pos]
    assert list(entries) == [b"0.BIN", b"MOVIE.VID"]
    assert struct.unpack_from(">II", iso, 0xF0) == (0x06004000, len(entries[b"0.BIN"]))
    return entries


def check(name, release):
    m = Movie(name)
    with ZipFile(f"dist/{name}.zip") as archive:
        cue, iso = f"{name}.cue", f"{name}.iso"
        assert archive.namelist() == [cue, iso]
        assert archive.read(cue).decode() == f'FILE "{iso}" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\n'
        contents = files(archive.read(iso))
        assert contents[b"MOVIE.VID"] == m.path.read_bytes()
        if release:
            archive.extractall("build/replay")
        else:
            assert contents[b"0.BIN"] == Path("build/player.bin").read_bytes()
            for file in (cue, iso):
                assert archive.read(file) == (Path("dist") / file).read_bytes()
    yc, rgb = hashlib.sha256(), hashlib.sha256()
    for i, frame in enumerate(m.reference()):
        yc.update(frame)
        rgb.update(m.render(i, frame))
    if release:
        lines = Path("tests/frames.sha256").read_text().splitlines()
        assert [name, yc.hexdigest(), rgb.hexdigest()] in [line.split() for line in lines]
    print(f"{name}  {m.frames} frames at {m.fps} fps, {m.kbs:.1f} KB/s, {len(m.cuts)} scenes, max {m.largest} bytes")
    return contents[b"0.BIN"]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--release", action="store_true")
    parser.add_argument("names", nargs="+")
    args = parser.parse_args()
    players = {check(name, args.release) for name in args.names}
    assert len(players) == 1, "discs contain different players"
    print("Player SHA256", hashlib.sha256(players.pop()).hexdigest())
