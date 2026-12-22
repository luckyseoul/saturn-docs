"""Original eight-part score. One-shots, detuned pads and stereo tapped echoes."""

import math
import struct

import numpy as np
from scipy.signal import butter, sosfilt


def build(save, array):
    rng = np.random.default_rng(31997)
    pcm = bytearray()
    sounds = {}

    def sample(name, duration, fn, root=60, hz=11025, bits=16):
        t = np.arange(int(duration * hz)) / hz
        a = fn(t) * np.minimum(1, t * 2000) * np.minimum(1, (duration - t) * 14)
        a /= max(abs(a))
        sounds[name] = (0x10000 + len(pcm), len(a), hz, root, bits)
        pcm.extend((a * (30000 if bits == 16 else 119)).astype(">i2" if bits == 16 else "i1").tobytes())
        pcm.extend(bytes(8 - len(pcm) % 8))

    s = np.sin
    e = np.exp
    pi = np.pi
    noise = lambda t: rng.normal(size=len(t))

    def high(t):
        return sosfilt(butter(3, 0.5, "high", output="sos"), noise(t))

    sample(
        "kick",
        0.43,
        lambda t: (
            (s(2 * pi * (49 * t + 1.88 * (1 - e(-55 * t)))) + 0.16 * noise(t) * e(-360 * t)) * e(-10 * t)
        ),
    )
    sample(
        "snare",
        0.40,
        lambda t: (
            (noise(t) * 0.62 + high(t) * 0.58) * e(-13 * t) + s(2 * pi * 195 * t) * e(-27 * t) * 1.2
        ),
        60,
        22050,
        8,
    )
    sample("hat", 0.145, lambda t: high(t) * e(-42 * t), 60, 22050, 8)
    sample("wash", 1.31, lambda t: high(t) * e(-3.4 * t), 60, 22050, 8)
    sample(
        "sub",
        0.395,
        lambda t: (
            np.tanh(
                1.8 * s(411 * t + 0.55 * s(822 * t) * e(-19 * t))
                + 0.2 * s(822 * t)
                + 0.27 * s(1233 * t) * e(-8 * t)
            )
            * e(-5 * t)
            * np.minimum(1, t * 150)
        ),
        36,
    )
    sample(
        "glass",
        1.42,
        lambda t: (
            s(1643.84 * t + 1.45 * e(-7 * t) * s(3279 * t)) * e(-3.4 * t)
            + 0.34 * s(4937 * t) * e(-5 * t)
            + 0.28 * s(1650 * t) * e(-2 * t)
        ),
    )

    def bloom(t):
        a = 0
        for h in range(1, 7):
            for det in [-0.004, 0, 0.005]:
                a += s(1643.84 * t * h * (1 + det) + 0.07 * s(27 * t) + h * 0.57) / (h**1.62)
        return a * (1 - e(-6 * t)) * e(-0.85 * t) * np.minimum(1, (2.6 - t) * 1.9)

    sample("pad", 2.6, bloom, 60, 11025, 16)
    sample(
        "reed",
        1.65,
        lambda t: (
            (s(1643.84 * t + 0.32 * s(35 * t)) + 0.29 * s(3287.68 * t) + 0.22 * s(4940 * t))
            * e(-2.4 * t)
            * (1 - e(-23 * t))
        ),
    )
    assert len(pcm) <= 0x70000
    save("instruments", bytes(pcm))
    # D minor, Bb major seventh, F major ninth, C add nine and inversions.
    chords = [
        (38, 53, 57, 60, 64),
        (34, 53, 57, 62, 65),
        (41, 53, 57, 60, 67),
        (36, 52, 55, 60, 62),
        (31, 50, 53, 58, 65),
        (33, 52, 55, 61, 64),
        (36, 53, 55, 60, 64),
        (38, 53, 57, 62, 69),
    ]
    progressions = [
        [0, 1, 2, 3],
        [0, 1, 2, 3, 0, 1, 4, 5],
        [1, 3, 0, 7, 1, 3, 0, 2],
        [4, 1, 0, 3, 4, 1, 3, 5],
        [1, 2, 3, 0, 4, 1, 3, 3],
        [0, 2, 1, 3, 0, 2, 4, 5],
        [0, 0, 1, 1, 4, 4, 5, 5],
        [7, 1, 2, 3, 7, 1, 3, 7],
    ]
    song = bytearray(32)
    for k, prog in enumerate(progressions):
        struct.pack_into(">I", song, 4 * k, 0x1000 + len(song))
        notes = [[] for i in range(16 * len(prog))]
        free = {n: 0 for n in sounds}
        lanes = {
            "kick": (0, 2),
            "snare": (2, 2),
            "hat": (4, 2),
            "wash": (6, 2),
            "sub": (8, 2),
            "pad": (10, 8),
            "glass": (18, 10),
            "reed": (28, 4),
        }

        def play(t, n, pitch=60, tl=26, pan=0, *, notes=notes):
            if t < len(notes):
                notes[t].append((n, pitch, tl, pan))

        def melody(t, n, p, vol, lr):
            play(t, n, p, vol, lr)
            play(t + 3, n, p, vol + 24, -lr * 2)
            if n == "glass":
                play(t + 6, n, p, vol + 40, lr * 3)

        for bar, ch in enumerate(prog):
            start = bar * 16
            root, *shape = chords[ch]
            if bar % 4 == 0:
                play(start, "wash", 55 + k, 34, 2)
            for i, p in enumerate(shape):
                play(start, "pad", p, 33 + (k == 6) * 3, [4, -3, 2, -5][i])
            if k in (1, 3, 5, 6, 7):
                pattern = [0, 6, 10, 14] if k in (1, 6) else [0, 4, 8, 12]
                if k == 6 and bar < 4:
                    pattern = [0, 3, 10]
                for i in pattern:
                    play(start + i, "kick", 60, 16 if i in (0, 8) else 19)
                for i in (4, 12):
                    play(start + i, "snare", 61, 20 if k != 6 else 28)
                for i in range(2, 16, 2):
                    play(
                        start + i,
                        "hat",
                        58 + 2 * ((i >> 1) % 3),
                        31 + (i % 4 == 0) * 7,
                        (-1) ** (i // 2) * 3,
                    )
                if bar % 4 == 3:
                    for i in (13, 15):
                        play(start + i, "snare", 63, 29 if i == 13 else 25, 3)
            elif k in (2, 4):
                play(start, "kick", 56, 23)
                play(start + 8, "snare", 51, 29, -4)
                for i in (2, 6, 10, 14):
                    play(start + i, "hat", 55, 39, 4)
            for i in [0, 6, 10] if k in (0, 2, 4, 6) else [0, 3, 6, 8, 11, 14]:
                play(start + i, "sub", root + (12 if i in (3, 11) else 0), 20 + (i % 4 != 0) * 4)
            pattern = [
                [0, 6, 10, 14],
                [0, 2, 6, 8, 12, 14],
                [2, 7, 10],
                [0, 3, 6, 8, 10, 12, 14],
                [0, 6, 12],
                [0, 2, 4, 6, 8, 10, 12, 14],
                [3, 10],
                [0, 2, 4, 7, 8, 10, 12, 14],
            ][k]
            for i, off in enumerate(pattern):
                j = [0, 2, 3, 1, 2, 0, 3, 2][(i + bar % 2) % 8]
                p = shape[j] + 12 + (12 if k == 2 else 0)
                melody(start + off, "glass", p, 27 + 3 * (i % 2) + (k == 6) * 4, (-1) ** i * 2)
            if k in (1, 2, 4, 5, 7):
                for off, j in ((0, 3), (6, 2), (12, 1)):
                    melody(start + off, "reed", shape[j] + 12, 32 if k != 4 else 25, 2)
        for tick in notes:
            song.extend(struct.pack(">H", len(tick)))
            for name, p, tl, pan in tick:
                first, count = lanes[name]
                slot = first + free[name] % count
                free[name] += 1
                addr, length, hz, base, bits = sounds[name]
                octs = math.log2(hz / 44100) + (p - base) / 12
                octv = math.floor(octs)
                pitch = ((octv & 15) << 11) + round((2 ** (octs - octv) - 1) * 1024)
                song.extend(
                    struct.pack(
                        ">7H",
                        slot * 32,
                        addr & 65535,
                        length - 1,
                        tl + 14,
                        pitch,
                        0xE000 | ((abs(pan) + (16 if pan < 0 else 0)) << 8),
                        0x1800 | (addr >> 16) | (16 if bits == 8 else 0),
                    )
                )
        song.extend(b"\xff\xff")
    assert len(song) < 0xF000
    save("score", bytes(song))
