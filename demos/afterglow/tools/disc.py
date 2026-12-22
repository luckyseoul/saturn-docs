"""Assemble a first-read Saturn CD using the archived Sega IP object sections."""

import struct
import subprocess
import sys
import zipfile
from pathlib import Path

root = Path("build/cd")
program = (root / "0.BIN").read_bytes()
ip = bytearray(0x1100)
ip[:0xD0] = (
    b"SEGA SEGASATURN SEGA TP KAISHA-A"
    + b"T-99901G  V1.000"
    + b"20261222CD-1/1  "
    + b"JTUE".ljust(16)
    + b"J".ljust(16)
    + b"AFTERGLOW / SIX STUDIES FOR SEGA SATURN".ljust(112)
)
assert len(ip) == 0x1100
struct.pack_into(">8I", ip, 0xE0, len(ip), 0x060FF000, 0, 0x060FC000, 0x06004000, len(program), 0, 0)
with zipfile.ZipFile(sys.argv[1]) as archive:
    p = 0x100
    for suffix, length in [("SEC", 3328), *((f"ARE{x}", 32) for x in "JTUE"), ("INIT", 128)]:
        obj = archive.read(f"IPGNUSRC/LIB/SYS_{suffix}.O")
        n, offset = struct.unpack_from(">II", obj, 36)
        assert n == length and obj[20:25] == b".text"
        ip[p : p + n] = obj[offset : offset + n]
        p += n
assert p == 0xF00
# PC-relative mov.l entry,r0 / jmp @r0 / nop / padding / first program
ip[p : p + 12] = struct.pack(">4HI", 0xD001, 0x402B, 9, 9, 0x06004000)
Path("build/IP.BIN").write_bytes(ip)
target = Path("dist/AFTERGLOW.iso")
subprocess.run(
    [
        "genisoimage",
        "-quiet",
        "-sysid",
        "SEGA SEGASATURN",
        "-V",
        "AFTERGLOW",
        "-G",
        "build/IP.BIN",
        "-o",
        str(target),
        str(root),
    ],
    check=True,
)
disc = bytearray(target.read_bytes())
# Ensure a data track longer than four seconds. Pin ISO dates for reproducibility.
disc.extend(bytes(max(0, 450 * 2048 - len(disc))))
pvd = 16 * 2048
for i in (813, 830, 847, 864):
    disc[pvd + i : pvd + i + 17] = b"2026122200000000\0"


def stamp(i):
    disc[i + 18 : i + 25] = bytes((126, 12, 22, 0, 0, 0, 0))


stamp(pvd + 156)
i = struct.unpack_from("<I", disc, pvd + 158)[0] * 2048
while disc[i]:
    stamp(i)
    i += disc[i]
target.write_bytes(disc)
target.with_suffix(".cue").write_text(
    'FILE "AFTERGLOW.iso" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\n'
)
# A single download. Both entries extract into the same directory.
with zipfile.ZipFile(target.with_suffix(".zip"), "w") as bundle:
    for file in (target.with_suffix(".cue"), target):
        entry = zipfile.ZipInfo(file.name, (2026, 12, 22, 0, 0, 0))
        entry.external_attr = 0o100644 << 16
        bundle.writestr(entry, file.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)
