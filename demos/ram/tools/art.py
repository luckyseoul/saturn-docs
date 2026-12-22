"""Generate the two native texture banks. All colors are R,G,B until packing."""

import ctypes as C
import importlib
import sys
from pathlib import Path

import music
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter, maximum_filter, zoom

lz = C.CDLL("liblz4.so.1")
asm = [".section .rodata"]
header = []
atlas = bytearray()
rng = np.random.default_rng(196013)


def save(name, blob, kind="u8", pack=True):
    if pack:
        buf = C.create_string_buffer(len(blob) * 2 + 32)
        n = lz.LZ4_compress_HC(blob, buf, len(blob), len(buf), 10)
        assert n and len(blob) % 2 == 0 and len(blob) < 1048576
        blob = n.to_bytes(4, "big") + buf.raw[:n]
    path = directory / (name + ".dat")
    path.write_bytes(blob)
    print(name, len(blob))
    asm.append(f'.balign 4\n.global _{name}\n_{name}:\n.incbin "{path}"')
    header.append(f"extern const {kind} {name}[];")


def color(s):
    return np.array(tuple(bytes.fromhex(s)), float)


def grad(v, colors):
    if isinstance(colors, str):
        colors = colors.split()
        stops = np.linspace(0, 1, len(colors))
    else:
        stops, colors = zip(*colors)
    pal = np.stack([color(c) for c in colors])
    return np.stack([np.interp(v, stops, channel) for channel in pal.T], -1)


def grid(w, h):
    y, x = np.mgrid[:h, :w]
    return x.astype(float), y.astype(float)


def noise(w, h, sx, sy):
    return zoom(rng.normal(size=(sy, sx)), (h / sy, w / sx), order=3)


def sat(a):
    return np.clip(a, 0, 1)


def u8(a):
    return np.uint8(np.clip(a, 0, 255))


def rgb(a, mask=True):
    a = u8(a).astype(np.uint16) >> 3
    return np.where(mask, 32768 | a[..., 0] | (a[..., 1] << 5) | (a[..., 2] << 10), 0).astype(">u2")


def canvas(a):
    pic = Image.fromarray(u8(a))
    return pic, ImageDraw.Draw(pic)


def quantize(a, n):
    image = Image.fromarray(u8(a)).quantize(n, dither=Image.Dither.NONE)
    pal = np.zeros((256, 3))
    p = np.asarray(image.getpalette()).reshape(-1, 3)
    pal[: len(p)] = p
    return pal, np.array(image)


def bg(index, a):
    assert a.shape == (256, 512, 3)
    pal, pixels = quantize(a, 256)
    save("back" + str(index), rgb(pal).tobytes() + pixels.tobytes())


def tex(name, a, mask=True):
    if isinstance(a, Image.Image):
        if a.mode == "RGBA":
            mask = np.asarray(a)[..., 3] > 120
        a = np.asarray(a)[..., :3]
    h, w = a.shape[:2]
    assert w % 8 == 0 and 8 <= w <= 504 and h <= 255, name
    header.append(f"#define {name} ((Image){{0x{0x18000 + len(atlas):x},{w},{h}}})")
    atlas.extend(rgb(a, mask).tobytes())


def font(name, size):
    return ImageFont.truetype("/usr/share/fonts/opentype/urw-base35/" + name + ".otf", size)


def lettering(text, w, h, face="C059-Roman", space=5):
    f = font(face, 160)
    im = Image.new("L", (max(800, 250 * len(text)), 300))
    draw = ImageDraw.Draw(im)
    x = 10
    for c in text:
        draw.text((x, 0), c, fill=255, font=f)
        x += f.getlength(c) + space
    return np.array(im.crop(im.getbbox()).resize((w, h), Image.Resampling.LANCZOS)) / 255


# 4x6 caps for the small hardware annotations
alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .:/+-%"
glyphs = [
    "699f99",
    "e9e99e",
    "788887",
    "e9999e",
    "f8e88f",
    "f8e888",
    "788b97",
    "999f99",
    "722227",
    "111196",
    "9acaa9",
    "88888f",
    "9ff999",
    "9ddbb9",
    "699996",
    "e99e88",
    "6999b7",
    "e99ea9",
    "78861e",
    "722222",
    "999996",
    "999966",
    "999ff9",
    "996699",
    "996222",
    "f1248f",
    "69bd96",
    "262227",
    "69168f",
    "e1611e",
    "269f22",
    "f8e11e",
    "68e996",
    "f12244",
    "696996",
    "699716",
    "000000",
    "000022",
    "020020",
    "112488",
    "002720",
    "000f00",
    "912489",
]


def thin(text):
    a = np.zeros((6, len(text) * 5), float)
    for i, c in enumerate(text.upper()):
        for j, row in enumerate(glyphs[alphabet.index(c)]):
            a[j, 5 * i : 5 * i + 4] = [int(x) for x in f"{int(row, 16):04b}"]
    return a


def stamp(a, y, text, tint, spacing=1):
    pixels = thin(text)
    w = pixels.shape[1] * spacing
    x = (a.shape[1] - w) // 2
    for j in range(6):
        a[y + j, x : x + w : spacing][pixels[j] > 0] = color(tint)


def boot(action):
    accent = "ffb249" if action else "e14839"
    dark = "392e27" if action else "39222c"
    for name, s in [("LOADED", accent), ("EMPTY", dark)]:
        header.append(f"#define {name} 0x{int(rgb(color(s))):04x}")
    x, y = grid(320, 224)
    r = np.hypot(x - 160, y - 81)
    angle = np.arctan2(x - 160, y - 81)
    logo = lettering(
        "BREAKWATER" if action else "VESPERS",
        202,
        29,
        "NimbusSans-BoldItalic" if action else "C059-Roman",
        7 if action else 36,
    )
    for error in [False, True]:
        a = grad(r / 168, "203242 0c141c 030607" if action else "34191c 170c14 030508")
        a[abs(r - 60) < 0.55] = color(dark) * 1.7
        a[(abs(r - 56) < 0.54) & (np.cos(angle * 24) > 0.1)] = color(accent) * 0.4
        a[67:96, 59:261] = np.maximum(a[67:96, 59:261], logo[..., None] * color("f7ead1"))
        if not action:
            a[35:59, 159:161] = color(accent)
            a[42:44, 153:167] = color(accent)
        else:
            for j in range(12):
                a[37 + j, 147 + j : 153 + j] = color(accent)
                a[37 + j, 157 + j : 163 + j] = color(accent)
        stamp(a, 107, "S E G A   S A T U R N", accent)
        stamp(a, 157, "4 MB EXPANSION RAM REQUIRED" if error else "4 MB EXPANSION RAM", "f7e7c9")
        stamp(
            a, 186, "POWER OFF BEFORE CHANGING CARTRIDGES" if error else "PREPARING MOTION DATA", accent
        )
        pal, px = quantize(a, 192)
        if not error:
            for i in range(64):
                px[172:175, 64 + 3 * i : 66 + 3 * i] = 192 + i
        save(
            "nocart" if error else "loading",
            rgb(pal).tobytes() + np.pad(px, ((0, 32), (0, 192))).tobytes(),
        )
    text = thin("4 MB RAM  /  128 TRACKS  /  60 HZ TIMELINE")
    a = np.zeros((6, 216, 3))
    a[:, : text.shape[1]] = text[..., None] * color("efebd5")
    tex("status", a, a.max(-1) > 0)


def title(name, sub, palette, action):
    x, y = grid(280, 64)
    a = np.zeros((64, 280, 3))
    mask = lettering(
        name,
        258 if action else 248,
        37,
        "NimbusSans-BoldItalic" if action else "C059-Roman",
        -4 if action else 28,
    )
    m = np.zeros_like(x)
    j = (280 - mask.shape[1]) // 2
    m[4:41, j : j + mask.shape[1]] = mask
    a = grad((y - 4) / 36, palette) * m[..., None]
    a += np.maximum(m - np.roll(m, 1, 0), 0)[..., None] * 48
    a += gaussian_filter(m, 1.6)[..., None] * [22, 6, 0]
    a[45, 18:262] = color("ff924a" if action else "932b33")
    if not action:
        a[42:49, 139:141] = color("ffffcf")
    stamp(a, 52, sub, "fff3dc")
    mask = a.max(-1) > 39
    a[~mask] = color("07090f")
    tex("logo", a, maximum_filter(mask, 3))


def run(name):
    global directory
    directory = Path("build", name)
    action = name == "BREAKWATER"
    assert name in ("BREAKWATER", "VESPERS")
    boot(action)
    for key, a in [
        ("sine", np.rint(4096 * np.sin(np.arange(1024) * np.pi / 512))),
        ("inv", 262144 // np.maximum(1, np.arange(2048))),
    ]:
        save(key, np.array(a, dtype=">i4").tobytes(), "int", False)
    art = importlib.import_module(name.lower())
    art.build()
    print(name, "VDP1 texture bank", len(atlas), "free", 0x68000 - len(atlas))
    assert len(atlas) <= 0x68000
    save("atlas", bytes(atlas))
    music.build(action, save)
    (directory / "data.s").write_text("\n".join(asm) + "\n")
    (directory / "data.h").write_text("\n".join(header) + "\n")


if __name__ == "__main__":
    sys.modules["art"] = sys.modules[__name__]
    run(sys.argv[1])
