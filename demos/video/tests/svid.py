"""Read SVID v2 tables independently of the SH-2 and reconstruct the VDP2 output."""

import struct
import subprocess
from pathlib import Path

import numpy as np


class Movie:
    def __init__(self, name, path=None):
        self.name = name
        self.cue = f"dist/{name}.cue"
        self.ref = f"out/{name}/movie"
        self.path = Path(path or f"movies/{name}.VID")
        data = self.path.read_bytes()
        h = struct.unpack_from(">4sIHHIIIIIII4H", data)
        assert h[:4] == (b"SVID", 2, 320, 224)
        self.fps, self.frames, self.rate, self.spf, self.pitch, sectors, lead = h[4:11]
        self.box = x0, y0, x1, y1 = h[11:]
        assert 0 <= x0 < x1 <= 320 and 0 <= y0 < y1 <= 224
        assert (self.fps, self.spf) in ((15, 2304), (24, 1344), (25, 1360), (30, 1152))
        assert self.frames > 0 and self.rate == self.fps * self.spf and lead == 4
        self.preload = struct.unpack_from(">I", data, 48)[0] or 80
        assert 80 <= self.preload <= 256
        self.zero_chroma = struct.unpack_from(">I", data, 52)[0]
        assert self.zero_chroma in (0, 1)
        assert len(data) == (18 + sectors) * 2048
        self.kbs = sectors * 2048 * self.fps / self.frames / 1000
        gray = np.frombuffer(data, "u1", 1024, 2048).reshape(256, 4)
        assert (gray[:, 1:] == gray[:, 3:]).all()
        self.gray = gray[:, 3].astype(np.int16)
        self.tables = []
        self.sound = []
        self.cuts = []
        self.largest = 0
        pos = 18 * 2048
        for i in range(self.frames):
            size, flags, audio = struct.unpack_from(">IHH", data, pos)
            self.largest = max(self.largest, size)
            end = pos + size
            assert size % 4 == 0 and size < 24 * 2048 and end <= len(data)
            assert flags in (0, 1) and (i or flags)
            pos += 8
            if flags:
                self.cuts.append(i)
                # The 32-bit colour RAM words on disc are 00 BB GG RR.
                palette = np.frombuffer(data, "u1", 1024, pos).reshape(256, 4)[:, 3:0:-1].astype(np.int16)
                lift = np.frombuffer(data, "u1", 256, pos + 1024).astype(np.int16)
                assert lift.max() < 128
                pos += 1280
            self.tables.append((palette, lift))
            block = self.spf + 8
            assert audio == block * (1 if i else lead + 1)
            self.sound.extend(data[k : k + block] for k in range(pos, pos + audio, block))
            pos += audio
            rows = struct.unpack_from(">14H", data, pos)
            assert rows[0] == 28 and all(a < b for a, b in zip(rows, rows[1:] + (end - pos,)))
            pos = end
        assert len(data) - pos < 2048 and not any(data[pos:])

    def reference(self):
        """Decode in presentation order, independently of the Saturn's two rotating buffers."""
        with self.path.open("rb") as source, subprocess.Popen(
            ["build/reference"], stdin=source, stdout=subprocess.PIPE
        ) as process:
            for i in range(self.frames):
                raw = process.stdout.read(89600)
                assert len(raw) == 89600, f"incomplete frame {i + 1}"
                yield np.frombuffer(raw, np.uint8)
            assert not process.stdout.read(1) and process.wait() == 0

    def layers(self, i, planes):
        """Resolve one grayscale plane and one RGB colour plane before their sum."""
        y = planes[:71680].reshape(224, 320)
        c = planes[71680:].reshape(112, 160)
        if self.zero_chroma:
            assert not c.any(), f"unexpected colour on frame {i}"
        palette, lift = self.tables[i]
        base = y - lift[c].repeat(2, 0).repeat(2, 1)
        assert base.min() >= 0, f"packed subtraction borrowed on frame {i}"
        return self.gray[base], palette[c]

    def render(self, i, planes):
        gray, color = self.layers(i, planes)
        rgb = np.minimum(gray[:, :, None] + color.repeat(2, 0).repeat(2, 1), 255).astype(np.uint8)
        x0, y0, x1, y1 = self.box
        rgb[:y0] = rgb[y1:] = 0
        rgb[:, :x0] = rgb[:, x1:] = 0
        return rgb

    def audio(self):
        """Decode the two independent IMA streams for the sound timing check."""
        steps = (
            7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55,
            60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337,
            371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707,
            1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132,
            7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
            27086, 29794, 32767,
        )
        state = []
        for idx, step in enumerate(steps):
            row = []
            for code in range(16):
                d = (step >> 3) + sum(step >> j for j in range(3) if code & (4 >> j))
                change = (-1, -1, -1, -1, 2, 4, 6, 8)[code & 7]
                row.append((min(32767, d) * (-1 if code & 8 else 1), max(0, min(88, idx + change))))
            state.append(row)
        pcm = np.empty((self.frames * self.spf, 2), np.int16)
        for f, block in enumerate(self.sound[: self.frames]):
            for ch in range(2):
                p = ch * (len(block) // 2)
                value, index = struct.unpack_from(">hB", block, p)
                pos = f * self.spf
                for byte in block[p + 4 : p + len(block) // 2]:
                    for code in (byte >> 4, byte & 15):
                        delta, index = state[index][code]
                        value = max(-32768, min(32767, value + delta))
                        pcm[pos, ch] = value
                        pos += 1
        return pcm
