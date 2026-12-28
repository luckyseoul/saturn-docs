"""Package one or more ChromaLift video spans against a continuous stereo track."""

import argparse
import math
import struct
import tempfile
from pathlib import Path

LEAD = 4
SECTOR = 2048


def tables(prefix):
    data = Path(prefix + ".scn").read_bytes()
    if not data or len(data) % 1284:
        raise SystemExit(f"{prefix} has an incomplete scene table")
    scenes = {}
    last = -1
    for num, table in struct.iter_unpack(">I1280s", data):
        if num <= last or (last == -1 and num) or max(table[1024:]) > 127:
            raise SystemExit(f"{prefix} has an invalid scene at frame {num}")
        scenes[num] = table
        last = num
    return scenes


def pictures(prefix):
    scenes = tables(prefix)
    frame = 0
    with open(prefix + ".vid", "rb") as f:
        while header := f.read(4):
            n = int.from_bytes(header, "big")
            if len(header) != 4 or not (28 < n < 24 * SECTOR) or n % 4:
                raise SystemExit(f"{prefix} frame {frame} has a bad size")
            video = f.read(n)
            if len(video) != n:
                raise SystemExit(f"{prefix} frame {frame} is truncated")
            yield scenes.pop(frame, b""), video
            frame += 1
    if scenes:
        raise SystemExit(f"{prefix} has a scene past the last frame")


def window(prefix):
    path = Path(prefix + ".box")
    fields = path.read_text().split() if path.exists() else ["0", "0", "320", "224"]
    if len(fields) != 4 and fields[4:] != ["Y"]:
        raise SystemExit(f"{prefix} has bad window metadata")
    x0, y0, x1, y1 = map(int, fields[:4])
    if not (0 <= x0 < x1 <= 320 and 0 <= y0 < y1 <= 224):
        raise SystemExit(f"{prefix} has an invalid display window")
    return (x0, y0, x1, y1), fields[4:] == ["Y"]


def initial_fill(sizes, fps):
    # The first three pictures must be ready before playback. Walk the actual
    # chunks backwards to find the smallest initial fill with 64 KiB to spare.
    # Allow 290 KB/s and reserve room for sector rounding in the 512 KiB ring.
    need = 65536
    for i in range(len(sizes) - 1, -1, -1):
        need += sizes[i]
        if need > 254 * SECTOR:
            raise SystemExit(f"CD burst at frame {i + 1} exceeds the buffer. Encode at a lower rate.")
        if i >= 3:
            need = max(65536, need - 290000 // fps)
    return max(80, math.ceil(need / SECTOR))


def mux(prefix, audio, spf, rate, fps, out, more):
    if (fps, spf) not in ((15, 2304), (24, 1344), (25, 1360), (30, 1152)) or rate != fps * spf:
        raise SystemExit("Unexpected frame rate or stereo block size")
    hdr = Path(prefix + ".hdr").read_bytes()
    if len(hdr) != 33 * 1024:
        raise SystemExit("Expected a grayscale palette and eight patch books")
    box, zero_chroma = window(prefix)
    block = spf + 8
    sizes = []
    # Keep only the chunk sizes in memory, even for a full disc. Never replace
    # a working movie if a later span or the final buffer check fails.
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        path = Path(tmp) / "movie"
        with path.open("wb") as f, audio.open("rb") as sound:
            f.seek(18 * SECTOR)
            for part in [prefix, *more]:
                if len(sizes) % 2:
                    raise SystemExit(f"{part} must start on an even frame for half-pixel rounding")
                part_box, gray = window(part)
                zero_chroma &= gray
                if part_box != box or Path(part + ".hdr").read_bytes() != hdr:
                    raise SystemExit(f"{part} has different patch books, grayscale palette or display window")
                for table, video in pictures(part):
                    # Audio lead crosses span boundaries. Only the final four
                    # blocks of the whole movie are padded with silence.
                    count = block if sizes else block * (1 + LEAD)
                    samples = sound.read(count).ljust(count, b"\0")
                    size = 8 + len(table) + len(samples) + len(video)
                    if size >= 24 * SECTOR:
                        raise SystemExit(f"Frame {len(sizes) + 1} exceeds the CD mirror")
                    f.write(struct.pack(">IHH", size, bool(table), count))
                    f.write(table)
                    f.write(samples)
                    f.write(video)
                    sizes.append(size)
            if audio.stat().st_size != len(sizes) * block:
                raise SystemExit(f"Expected {len(sizes)} complete stereo blocks of {block} bytes")
            f.write(bytes(-f.tell() % SECTOR))
            sectors = f.tell() // SECTOR - 18
            preload = initial_fill(sizes, fps)
            oct_ = math.floor(math.log2(rate / 44100))
            fns = round((rate / 44100 / 2**oct_ - 1) * 1024)
            f.seek(0)
            head = struct.pack(
                ">4sIHHIIIIIII4HII", b"SVID", 2, 320, 224, fps, len(sizes), rate, spf,
                (oct_ & 15) << 11 | fns, sectors, LEAD, *box, preload if preload > 80 else 0, zero_chroma,
            )
            f.write(head.ljust(SECTOR, b"\0"))
            f.write(hdr)
        path.replace(out)
    total = sectors * SECTOR * fps / len(sizes) / 1000
    hz = 44100 * 2**oct_ * (1 + fns / 1024)
    print(f"{len(sizes)} frames, {total:.1f} KB/s with sound, largest chunk {max(sizes)}, "
          f"{preload} sectors preload, sound at {hz:.1f} Hz")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", help="first encoder output prefix, without the extension")
    parser.add_argument("audio", type=Path, help="one ADPCM file covering all spans")
    parser.add_argument("spf", type=int)
    parser.add_argument("rate", type=int)
    parser.add_argument("fps", type=int)
    parser.add_argument("out", type=Path)
    parser.add_argument("more", nargs="*", help="additional prefixes in playback order")
    mux(**vars(parser.parse_args()))
