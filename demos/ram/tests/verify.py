"""Check both Saturn boot headers, the first-read extent and each download."""

import hashlib
import itertools
import struct
import zipfile
from pathlib import Path

for name, product in [("VESPERS", b"T-99902G"), ("BREAKWATER", b"T-99903G")]:
    iso = Path("dist", name + ".iso")
    cue = iso.with_suffix(".cue")
    work = Path("build", name)
    disc = iso.read_bytes()
    exe = (work / "cd/0.BIN").read_bytes()
    assert disc[:16] == b"SEGA SEGASATURN " and disc[32:40] == product
    assert disc[64:80].strip() == b"JTUE" and disc[80:96].strip() == b"JW"
    assert disc[96:208].strip() == (name + " / 4MB RAM").encode()
    assert disc[:0x1100] == (work / "IP.BIN").read_bytes()
    assert struct.unpack_from(">II", disc, 240) == (0x06004000, len(exe))
    assert len(exe) < 0xEC000 and len(disc) % 2048 == 0 and len(disc) >= 450 * 2048
    p = 16 * 2048
    assert disc[p : p + 7] == b"\1CD001\1" and disc[p + 40 : p + 72].strip() == name.encode()
    root = struct.unpack_from("<I", disc, p + 158)[0] * 2048
    i = root
    for _ in range(2):
        i += disc[i]
    assert disc[i + 33 : i + 33 + disc[i + 32]] == b"0.BIN;1"
    sector, length = struct.unpack_from("<I4xI", disc, i + 2)
    assert disc[sector * 2048 : sector * 2048 + length] == exe
    assert cue.read_text().split() == [
        "FILE",
        f'"{iso.name}"',
        "BINARY",
        "TRACK",
        "01",
        "MODE1/2048",
        "INDEX",
        "01",
        "00:00:00",
    ]
    with zipfile.ZipFile(iso.with_suffix(".zip")) as download:
        assert download.namelist() == [cue.name, iso.name]
        assert download.read(cue.name) == cue.read_bytes() and download.read(iso.name) == disc
    offsets = struct.unpack(">512H", (work / "cues.dat").read_bytes())
    assert offsets[0] == 0x1020 and all(a < b for a, b in itertools.pairwise(offsets))
    print(name, length, "first-read bytes at LBA", sector, hashlib.sha256(disc).hexdigest())
