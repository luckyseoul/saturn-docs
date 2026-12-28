"""Headless Beetle Saturn host after ../../afterglow/tests/play.py: a reset vector starts the program, no BIOS is used.
CORE holds the path of mednafen_saturn_libretro.so."""

import ctypes as C
import os
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np

CORE = os.environ["CORE"]
CLOCK = 26.8741e6  # SH-2, 320 dot modes


class Movie:
    """What the header of movies/NAME.VID says, and where the files that belong to it are."""

    def __init__(self, name):
        with open(f"movies/{name}.VID", "rb") as f:
            h = struct.unpack(">4sIHHIIIIIII4H", f.read(48))
        self.fps, self.frames, self.rate, self.spf, self.pitch = h[4:9]
        self.cue = f"dist/{name}.cue"
        self.ref = f"out/{name}/movie"  # written by encode.sh: .yc decoded planes, .rgb picture, .pcm sound


def symbol(name, elf="build/player.elf"):
    nm = subprocess.check_output([os.environ.get("CROSS", "sh-elf-") + "nm", elf], text=True)
    return next(int(line.split()[0], 16) for line in nm.splitlines() if line.split()[-1] == name)


def sound_lag(got, at, src, rate, first):
    """Milliseconds by which the recording lags the source, and how well one second of both matches."""
    x = np.arange(44100) * rate / 44100 + first
    a = np.interp(x, np.arange(len(src)), src)
    b = got[at - 4000 : at + 48100]
    a, b = a - a.mean(), b - b.mean()
    c = np.fft.irfft(np.fft.rfft(b, 1 << 17) * np.conj(np.fft.rfft(a, 1 << 17)))[:8000]
    k = int(c.argmax())
    return (k - 4000) / 44.1, c[k] / np.sqrt((a**2).sum() * (b[k : k + 44100] ** 2).sum() + 1)


class Saturn:
    def __init__(self, cue, wav=None, options=None):
        self.opt = {
            b"beetle_saturn_cpucache_emumode": b"full",
            b"beetle_saturn_sh2_jit": b"disabled",
            b"beetle_saturn_cart": b"None",
        }
        self.opt.update({k.encode(): v.encode() for k, v in (options or {}).items()})
        self.tmp = tempfile.TemporaryDirectory()
        reset = struct.pack(">II", 0x10, 0x060FF000) * 2
        reset += struct.pack(">8H2I", 0xD103, 0x6012, 0x2008, 0x8B00, 0xD002, 0x402B, 9, 9, 0x26000250, 0x06004000)
        for n in ("mpr-17933.bin", "sega_101.bin"):
            (Path(self.tmp.name) / n).write_bytes(reset.ljust(524288, b"\0"))
        self.folder = self.tmp.name.encode()
        self.core = core = C.CDLL(CORE)
        self.frame = 0
        self.want = False
        self.image = None
        self.fmt = 0
        self.key = 0
        self.pcm = bytearray()
        self.keep_audio = wav is not None
        self.wav = wav
        u, p, s, b, cp = C.c_uint, C.c_void_p, C.c_size_t, C.c_bool, C.c_char_p
        cb = lambda t, *a: C.CFUNCTYPE(t, *a)

        @cb(None, C.c_int, cp)
        def log(level, fmt):
            if level >= 3 or os.getenv("VERBOSE"):
                print("core:", fmt.decode(errors="ignore").strip(), file=sys.stderr)

        @cb(b, u, p)
        def env(cmd, d):
            if cmd in (9, 31):
                C.cast(d, C.POINTER(cp))[0] = self.folder
            elif cmd == 10:
                self.fmt = u.from_address(d).value
            elif cmd == 27:
                p.from_address(d).value = C.cast(log, p).value
            elif cmd == 15:
                v = C.cast(d, C.POINTER(cp))
                v[1] = self.opt.get(v[0])
                return bool(v[1])
            elif cmd in (17, 3):
                b.from_address(d).value = cmd == 3
            elif cmd == 52:
                u.from_address(d).value = 2
            elif cmd not in (8, 11, 13, 16, 18, 32, 34, 35, 36, 37, 42, 44, 53, 54, 55, 57, 58, 67, 68, 69):
                return False
            return True

        @cb(s, p, s)
        def audio(d, n):
            if d and self.keep_audio:
                self.pcm += C.string_at(d, n * 4)
            return n

        @cb(None, C.c_int16, C.c_int16)
        def sample(l, r):
            pass

        @cb(None)
        def poll():
            pass

        @cb(C.c_int16, u, u, u, u)
        def pad(port, dev, index, key):
            if port:
                return 0
            return self.key if key == 256 else (self.key >> key) & 1

        @cb(None, p, u, u, s)
        def video(d, w, h, stride):
            if d and self.want:
                a = np.frombuffer(C.string_at(d, stride * h), np.uint8).reshape(h, stride)
                assert self.fmt == 1
                self.image = a[:, : w * 4].reshape(h, w, 4)[:, :, 2::-1].copy()

        self.cbs = [log, env, audio, sample, poll, pad, video]
        for n, f in zip(
            ("environment", "video_refresh", "audio_sample_batch", "audio_sample", "input_poll", "input_state"),
            (env, video, audio, sample, poll, pad),
        ):
            getattr(core, "retro_set_" + n)(f)

        class Game(C.Structure):
            _fields_ = [("path", cp), ("data", p), ("size", s), ("meta", cp)]

        core.retro_init()
        core.retro_load_game.restype = b
        self.path = os.path.abspath(cue).encode()
        if not core.retro_load_game(C.byref(Game(self.path, None, 0, None))):
            raise RuntimeError("disc load failed")
        core.retro_set_controller_port_device(0, 1)
        core.retro_get_memory_data.restype = p
        self.ram = core.retro_get_memory_data(2)
        assert core.retro_get_memory_size(2) == 2097152
        iso = Path(cue).with_suffix(".iso").read_bytes()
        ext = lambda r: struct.unpack_from("<I4xI", iso, r + 2)
        sec, _ = ext(16 * 2048 + 156)
        o = sec * 2048
        for _ in range(2):
            o += iso[o]
        sec, n = ext(o)
        self.poke(0x06004000, iso[sec * 2048 : sec * 2048 + n])

    def _at(self, addr):
        return self.ram + (addr - 0x06000000 + 0x100000 if addr >= 0x06000000 else addr - 0x00200000)

    def poke(self, addr, data):
        data += bytes(len(data) & 1)
        w = np.frombuffer(data, ">u2").astype(np.uint16).tobytes()
        C.memmove(self._at(addr), w, len(w))

    def peek(self, addr, n):
        return np.frombuffer(C.string_at(self._at(addr), n), np.uint16).astype(">u2").tobytes()

    def trace(self, n=8):
        return struct.unpack(f">{n}I", self.peek(0x06003F10, n * 4))

    def step(self, image=False):
        self.want = image
        self.core.retro_run()
        self.frame += 1

    def close(self):
        if self.wav:
            with wave.open(self.wav, "wb") as w:
                w.setparams((2, 2, 44100, 0, "NONE", ""))
                w.writeframes(bytes(self.pcm))
        self.core.retro_unload_game()
        self.core.retro_deinit()
