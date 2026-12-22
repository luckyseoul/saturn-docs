"""Two original 64-second scores for the SCSP and the common 68000 player."""

import math
import struct

import numpy as np
from scipy.signal import butter, sosfilt


def build(action, save):
    rng = np.random.default_rng(70092)
    samples = {}
    pcm = bytearray()
    tau = math.tau
    sin, exp = np.sin, np.exp
    slot = 0

    def instrument(name, length, voices, fn, sr=11025, bits=16):
        nonlocal slot
        t = np.arange(round(length * sr)) / sr
        f = fn(t) * np.minimum(1, t * 1900) * np.minimum(1, (length - t) * 25)
        f = f / (np.abs(f).max() + 0.001)
        samples[name] = (slot, voices, len(pcm) + 0x10000, len(f), sr, bits)
        slot += voices
        pcm.extend((f * (30000 if bits == 16 else 119)).astype(">i2" if bits == 16 else "i1").tobytes())
        pcm.extend(bytes(8 - len(pcm) % 8))

    def hiss(t, freq=0.33, kind="high"):
        return sosfilt(butter(3, freq, kind, output="sos"), rng.normal(size=len(t)))

    def tone(t, hz=261.625):
        return sin(tau * hz * t)

    def pad(t):
        v = 0.0
        for h in range(1, 9):
            for det in (0.996, 1, 1.005):
                v += sin(tau * 261.625 * t * h * det + sin(27 * t) * 0.09 + h) / (
                    h ** (1.28 if action else 1.78)
                )
        return v * (1 - exp(-t * 6)) * exp(-0.62 * t) * np.minimum(1, (3.35 - t) * 1.1)

    def bell(t):
        return sum(
            tone(t, k * 261.625) * exp(-t * d) / a
            for k, d, a in (
                (1, 1, 1),
                (0.498, 0.9, 1.8),
                (1.195, 1.6, 2.5),
                (2.01, 2, 2.9),
                (3.005, 1.6, 3.3),
                (4.6, 3, 4.8),
                (6.01, 4, 6),
            )
        ) * exp(-0.29 * t)

    def metal(t):
        v = hiss(t, 0.54, "low") * 0.18
        for hz in [271, 403, 790, 1289, 1308, 1808]:
            v += tone(t, hz) * exp(-t * hz * 0.0016) * 0.19
        return v * exp(-2.5 * t)

    def impact(t):
        h = hiss(t, 0.6, "low")
        wave = (1.6 * sin(480 * t + 13 * (1 - exp(-137 * t))) + hiss(t, 0.045, "low") * 5.2) * exp(
            -10 * t
        )
        crack = h * exp(-59 * t) * 4
        v = wave + crack + 0.29 * h * exp(-2.8 * t)
        return np.tanh(v) + 0.28 * np.roll(v, 1100) + 0.18 * np.roll(v, 2340)

    def chorus(t):
        return (
            sum(
                sin(tau * 261.625 * t * h + sin(31 * t) * h * 0.10) * k
                for h, k in ((1, 0.7), (2, 1), (3, 0.41), (4, 0.11), (5, 0.19), (9, 0.085))
            )
            * np.minimum(1, t * 1.4)
            * np.minimum(1, (3.9 - t) * 0.8)
        )

    instrument("pad", 3.35, 8, pad)
    instrument(
        "low",
        0.71,
        3,
        lambda t: np.tanh(1.4 * tone(t) + 0.39 * tone(t, 523.25) + 0.2 * tone(t, 785)) * exp(-2.9 * t),
    )
    instrument(
        "bass",
        0.62,
        2,
        lambda t: sin(307 * t + 12 * (1 - exp(-50 * t))) * exp(-8 * t) + 0.36 * hiss(t) * exp(-155 * t),
    )
    instrument("hit", 1.05, 4, impact, 22050, 8)
    instrument("bell", 2.75, 4, bell)
    instrument(
        "wind",
        3.7,
        2,
        lambda t: (hiss(t, 0.087, "low") + hiss(t, 0.44) * 0.14) * (1 - 0.95 * np.cos(t * tau / 3.7)),
        11025,
        8,
    )
    instrument("metal", 1.1, 3, metal, 22050, 8)
    if action:
        instrument(
            "snare",
            0.48,
            2,
            lambda t: (
                (0.7 * hiss(t) + 0.4 * hiss(t, 0.52, "low") + tone(t, 188) * exp(-18 * t)) * exp(-9 * t)
            ),
            22050,
            8,
        )
        instrument("tick", 0.14, 2, lambda t: hiss(t, 0.62) * exp(-30 * t), 22050, 8)
        instrument(
            "lead",
            0.48,
            2,
            lambda t: sin(1643.85 * t + sin(3287.7 * t) * (1.4 + 0.25 * sin(77 * t))) * exp(-7 * t),
        )
    else:
        instrument("choir", 3.9, 6, chorus)
    assert len(pcm) <= 0x70000 and slot <= 32
    save("instruments", bytes(pcm))
    data = bytearray(32)
    notes = [[] for _ in range(8 * 64)]

    def play(t, voice, p=60, vol=40, lr=0):
        if 0 <= t < len(notes):
            notes[t].append((voice, p, vol, lr))

    if action:
        # A minor, Fmaj7, Dm9 and the suspended dominant.
        chords = [[33, 52, 57, 60, 64], [29, 53, 57, 60, 64], [26, 50, 53, 57, 64], [28, 52, 56, 59, 62]]
        for b in range(32):
            k = b // 4
            root, *harm = chords[[0, 1, 2, 3, 0, 1, 2, 3][b % 8]]
            t = b * 16
            for j, n in enumerate(harm):
                play(t, "pad", n, 47 + (k in [3, 5]) * 4, [-4, 4, -2, 3][j])
            if k in [0, 4, 7]:
                for i in (0, 6, 10):
                    play(t + i, "bell", harm[(b + i) % 4] + 12, 46, 2 if i else -3)
            if k == 4:
                play(t, "wind", 49, 44, -2)
                play(t, "bass", 49, 33)
                play(t + 3, "low", root, 36)
                continue
            for i in [0, 3, 6, 7, 10, 12, 14]:
                play(t + i, "low", root + (12 if i in [3, 7, 12] else 0), 34 + 3 * (i % 2 != 0))
            for i in [0, 10] if k in [0, 7] else [0, 4, 8, 12]:
                play(t + i, "bass", 60, 28)
            if b > 1 and b < 31:
                for i in (4, 12):
                    play(t + i, "snare", 60, 32)
                for i in range(2, 16, 2):
                    play(t + i, "tick", 58 + (i % 3), 48 + i % 4, 4 if i % 4 else -4)
                for j, i in enumerate([0, 3, 6, 10, 12, 14]):
                    play(t + i, "lead", harm[[0, 2, 3, 1, 3, 2][j]] + 12, 45, (-1) ** j * 3)
        shots = np.zeros((8, 480), dtype=np.uint8)
        for k, offsets in enumerate(
            [
                [28, 53],
                [8, 10, 12, 28, 30, 32, 48, 50, 52],
                [5, 13, 21, 29, 37, 45, 53, 61],
                [9, 12, 27, 33, 47, 58],
                [8, 40],
                [6, 8, 10, 24, 26, 28, 42, 44, 46, 55],
                [4, 10, 16, 27, 35, 43, 51],
                [4, 12, 22],
            ]
        ):
            for j, i in enumerate(offsets):
                shots[k, i * 15 // 2] = j + 1
                play(
                    k * 64 + i, "hit", 48 if k == 4 else 59 + j % 4, 26 if k == 4 else 32, (-1) ** j * 3
                )
                play(k * 64 + i + 3, "metal", 64 + j % 5, 47, (-1) ** (j + 1) * 4)
        save("shots", shots.tobytes(), "u8", False)
        for t in [51, 126, 191, 252, 307, 377, 428, 457, 495]:
            play(t, "wind", 68, 42, -2)
    else:
        # The descending semitone returns in the choir, bells and last pulse.
        chords = [[38, 45, 50, 53], [34, 41, 50, 53], [37, 44, 49, 52], [33, 40, 49, 55]]
        for b in range(32):
            k = b // 4
            t = 16 * b
            noteset = chords[(b // 2) % 4]
            for j, n in enumerate(noteset):
                play(t, "pad", n, 38 + j, (-1) ** j * (2 + j))
            play(t, "wind", 47 + b % 3, 42, (-1) ** b * 3)
            if k in [1, 3, 4, 5, 7] and b % 2 == 0:
                for j, n in enumerate(noteset[1:]):
                    play(t + j, "choir", n + 12, 43, (-1) ** j * 3)
            if k in [2, 4, 5, 6]:
                for i in range(0, 16, 4 if k == 6 else 8):
                    play(t + i, "bass", 56, 29)
                    play(t + i + 1, "bass", 51, 36)
            if b % 2 == 0 or k == 6:
                play(t, "bell", noteset[0] + 12, 33, -3)
                play(t + 3, "bell", noteset[0] + 12, 49, 4)
            for i in [7, 12, 15] if k in [3, 6] else [9]:
                play(t + i, "metal", 37 + b % 4, 46 if k == 6 else 55, (-1) ** b * 5)
            if k in [0, 1, 5, 7] and b % 2 == 1:
                play(t, "bell", 74, 49, 2)
                play(t + 7, "bell", 73, 46, -3)
        for t in [22, 51, 115, 164, 189, 232, 256, 287, 337, 366, 398, 415, 433, 440, 448, 489]:
            play(t, "hit", 38 if t < 400 else 47, 27)
            play(t, "hit", 45, 36, 4)
            play(t + 2, "hit", 32, 42, -4)
    current = {key: 0 for key in samples}
    cues = []
    for i, tick in enumerate(notes):
        cues.append(0x1000 + len(data))
        if not i % 64:
            struct.pack_into(">I", data, i // 16, 0x1000 + len(data))
        data.extend(struct.pack(">H", len(tick)))
        for name, p, vol, pan in tick:
            first, n, offset, length, sr, bits = samples[name]
            voice = first + current[name] % n
            current[name] += 1
            f = math.log2(sr / 44100) + (p - 60) / 12
            octave = math.floor(f)
            pitch = ((octave & 15) << 11) + round((2 ** (f - octave) - 1) * 1024)
            data.extend(
                struct.pack(
                    ">7H",
                    voice * 32,
                    offset & 65535,
                    length - 1,
                    vol,
                    pitch,
                    0xE000 | ((abs(pan) + (16 if pan < 0 else 0)) << 8),
                    0x1800 | (offset >> 16) | (16 if bits == 8 else 0),
                )
            )
        if i % 64 == 63:
            data.extend(b"\xff\xff")
    assert len(data) < 0xF000
    save("score", bytes(data))
    save("cues", np.array(cues, dtype=">u2").tobytes(), "u16", False)
