"""Run the disc with Yabause HLE, or its program in Beetle with a reset vector fixture."""

import ctypes as C
import os
import struct
import sys
import tempfile
import wave
from contextlib import ExitStack
from pathlib import Path

import numpy as np
from PIL import Image

core_path, limit, output = sys.argv[1:4]
limit = int(limit)
disc = Path(os.environ.get("DISC", "dist/AFTERGLOW.cue"))
out = Path(output)
out.mkdir(parents=True, exist_ok=True)
interval = int(os.getenv("EVERY", "60"))
skip = int(os.getenv("SKIP", "0"))
stills = set(map(int, os.getenv("STILLS", "").split()))
system = tempfile.TemporaryDirectory()
folder = system.name.encode()
direct = "yabause" not in core_path and not os.getenv("IPL")
if os.getenv("IPL"):
    folder = os.path.abspath(os.getenv("IPL")).encode()
if direct:
    # Cores treat ROMs as BE and expose work RAM as native-endian 16-bit words.
    reset = struct.pack(">II", 0x10, 0x060FF000) * 2
    # Slave reset dispatch via the Saturn entry vector.
    reset += struct.pack(
        ">8H2I", 0xD103, 0x6012, 0x2008, 0x8B00, 0xD002, 0x402B, 9, 9, 0x26000250, 0x06004000
    )
    for name in ("mpr-17933.bin", "sega_101.bin"):
        (Path(system.name) / name).write_bytes(reset.ljust(524288, b"\0"))
core = C.CDLL(core_path)
p = C.c_void_p
u = C.c_uint
s = C.c_size_t
b = C.c_bool
cp = C.c_char_p


def cb(t, *args):
    return C.CFUNCTYPE(t, *args)


@cb(None, C.c_int, cp)
def log(level, fmt):
    if os.getenv("VERBOSE") or level >= 3:
        print(fmt.decode(errors="ignore").strip(), file=sys.stderr)


fmt = 0
options = {
    k.encode(): v.encode() for k, v in (item.split("=", 1) for item in os.getenv("OPTIONS", "").split())
}


if "CART" in os.environ:
    cart = os.environ["CART"]
    options[b"beetle_saturn_cart"] = {
        "1": b"Extended RAM (1MB)",
        "4": b"Extended RAM (4MB)",
        "0": b"None",
        "backup": b"Backup Memory",
    }[cart]
    options[b"yabause_addon_cartridge"] = {
        "1": b"1M_ram",
        "4": b"4M_ram",
        "0": b"none",
        "backup": b"none",
    }[cart]


@cb(b, u, p)
def env(cmd, d):
    global fmt
    if cmd in (9, 31):
        C.cast(d, C.POINTER(cp))[0] = folder
    elif cmd == 10:
        fmt = u.from_address(d).value
    elif cmd == 27:
        p.from_address(d).value = C.cast(log, p).value
    elif cmd == 15:
        var = C.cast(d, C.POINTER(cp))
        var[1] = options.get(var[0])
        return bool(var[1])
    elif cmd in (17, 3):
        b.from_address(d).value = cmd == 3
    elif cmd == 52:
        u.from_address(d).value = 2
    elif cmd not in (8, 11, 13, 16, 18, 32, 34, 35, 36, 37, 42, 44, 53, 54, 55, 57, 58, 67, 68, 69):
        return False
    return True


@cb(s, p, s)
def audio(d, n):
    if d:
        wav.writeframesraw(C.string_at(d, n * 4))
    return n


@cb(None, C.c_int16, C.c_int16)
def sample(l, r):
    wav.writeframesraw(struct.pack("<hh", l, r))


@cb(None)
def poll():
    pass


buttons = {}
for instr in os.getenv("BUTTONS", "").split():
    start, key, duration = map(int, instr.split(","))
    for j in range(start, start + duration):
        buttons[j] = key


@cb(C.c_int16, u, u, u, u)
def pad(port, dev, index, key):
    if port or frame not in buttons:
        return 0
    return (1 << buttons[frame]) if key == 256 else int(buttons[frame] == key)


record = bool(os.getenv("CAPTURE"))
frames = []
if record:
    blank = bytes(640 * 448 * 3)
    last_image = blank
    active_size = (0, 0)


@cb(None, p, u, u, s)
def video(d, w, h, stride):
    global last_image, active_size
    save = frame in stills or (
        not os.getenv("NOIMAGE") and (frame % interval == 0 or frame == limit - 1)
    )
    if not d or frame < skip or (not record and not save):
        return
    raw = C.string_at(d, stride * h)
    if fmt == 1:
        img = Image.frombytes("RGB", (w, h), raw, "raw", "BGRX", stride)
    else:
        img = Image.frombytes("RGB", (w, h), raw, "raw", "BGR;16" if fmt == 2 else "BGR;15", stride)
    if record or frame in stills:
        active_size = (w, h)
        # Crop only the NTSC overscan border. Keep a full-height double-density field pair.
        if (w, h) == (330, 240):
            img = img.crop((5, 8, 325, 232))
        if (w, h) == (660, 480):
            img = img.crop((10, 16, 650, 464))
        if img.size == (320, 224):
            img = img.resize((640, 448), Image.Resampling.NEAREST)
        if img.size != (640, 448):
            frames.append((frame, w, h))
            return
        last_image = img.tobytes()
    if save:
        img.save(out / f"{frame:05}.png")


for name, fun in zip(
    ("environment", "video_refresh", "audio_sample_batch", "audio_sample", "input_poll", "input_state"),
    (env, video, audio, sample, poll, pad),
):
    getattr(core, "retro_set_" + name)(fun)


class Game(C.Structure):
    _fields_ = [("path", cp), ("data", p), ("size", s), ("meta", cp)]


with ExitStack() as streams:
    wav = streams.enter_context(wave.open(str(out / "show.wav"), "wb"))
    wav.setparams((2, 2, 44100, 0, "NONE", ""))
    if record:
        rawvideo = streams.enter_context((out / "frames.rgb").open("wb"))
        timeline = streams.enter_context((out / "timeline.csv").open("w"))
    frame = 0
    core.retro_init()
    core.retro_load_game.restype = b
    path = os.path.abspath(disc).encode()
    if not core.retro_load_game(C.byref(Game(path, None, 0, None))):
        raise RuntimeError("disc load failed")
    core.retro_set_controller_port_device(0, 1)
    core.retro_get_memory_data.restype = p
    ram = core.retro_get_memory_data(2)
    if direct:
        iso = disc.with_suffix(".iso").read_bytes()

        def extent(rec):
            return struct.unpack_from("<I4xI", iso, rec + 2)

        sector, _ = extent(16 * 2048 + 156)
        offset = sector * 2048
        for _ in range(2):
            offset += iso[offset]
        sector, length = extent(offset)
        binary = iso[sector * 2048 : sector * 2048 + length]
        assert struct.unpack_from(">II", iso, 0xF0) == (0x06004000, length)
        assert core.retro_get_memory_size(2) == 2097152 and ram
        binary += bytes(len(binary) & 1)
        w = np.frombuffer(binary, ">u2").astype(np.uint16).tobytes()
        C.memmove(ram + 0x104000, w, len(w))
    with (out / "trace.csv").open("w") as trace:
        for frame in range(limit):
            core.retro_run()
            if record:
                rawvideo.write(last_image)
                print(frame, *active_size, wav.tell(), file=timeline, sep=",")
            if direct:
                st = struct.unpack("<16H", C.string_at(ram + 0x103F10, 32))
                print(frame, *[x * 65536 + y for x, y in zip(st[::2], st[1::2])], sep=",", file=trace)
        if direct:
            print("RAM:", st, file=sys.stderr)
    if frames:
        raise ValueError(f"Unexpected video geometry {frames[:4]}")
    core.retro_unload_game()
    core.retro_deinit()
