import hashlib
import struct
import zipfile
from pathlib import Path

disc = Path("dist/AFTERGLOW.iso").read_bytes()
exe = Path("build/cd/0.BIN").read_bytes()
assert disc[:16] == b"SEGA SEGASATURN " and disc[0x40:0x44] == b"JTUE"
assert disc[:0x1100] == Path("build/IP.BIN").read_bytes()
assert struct.unpack_from(">II", disc, 240) == (0x06004000, len(exe))
assert len(disc) % 2048 == 0 and len(exe) < 0xEC000
p = 16 * 2048
assert disc[p : p + 7] == b"\1CD001\1"
i = struct.unpack_from("<I", disc, p + 158)[0] * 2048
for _ in range(2):
    i += disc[i]
assert disc[i + 33 : i + 33 + disc[i + 32]] == b"0.BIN;1"
sector, length = struct.unpack_from("<I4xI", disc, i + 2)
assert disc[sector * 2048 : sector * 2048 + length] == exe
print("First read", length, "bytes at sector", sector, "OK")
print("ISO SHA-256", hashlib.sha256(disc).hexdigest())


cue = Path("dist/AFTERGLOW.cue")
with zipfile.ZipFile(cue.with_suffix(".zip")) as bundle:
    assert set(bundle.namelist()) == {"AFTERGLOW.cue", "AFTERGLOW.iso"}
    assert bundle.read(cue.name) == cue.read_bytes()
    assert bundle.read("AFTERGLOW.iso") == disc
assert cue.read_text().split() == [
    "FILE",
    '"AFTERGLOW.iso"',
    "BINARY",
    "TRACK",
    "01",
    "MODE1/2048",
    "INDEX",
    "01",
    "00:00:00",
]
