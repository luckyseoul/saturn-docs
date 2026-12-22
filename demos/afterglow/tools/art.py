"""Source textures, title lettering, fixed-point tables and sample banks."""

import ctypes as C
from math import cos, pi, sin
from pathlib import Path

import music
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import maximum_filter, zoom

lz = C.CDLL("liblz4.so.1")
assembly = [".section .rodata"]
declarations = []


def save(name, data, ctype="u8", packed=True):
    if packed:
        buf = C.create_string_buffer(len(data) * 2 + 128)
        n = lz.LZ4_compress_HC(data, buf, len(data), len(buf), 10)
        assert n and len(data) % 2 == 0 and len(data) < 0x100000
        data = n.to_bytes(4, "big") + buf.raw[:n]
    print(f"{name:18s} {len(data):7,d}")
    file = Path("build", name + ".dat")
    file.write_bytes(data)
    assembly.append(f'.balign 4\n.global _{name}\n_{name}:\n.incbin "{file}"')
    declarations.append(f"extern const {ctype} {name}[];")


def array(name, data):
    save(name, np.array(data, dtype=">i4").tobytes(), "int", False)


array("sine", np.rint(np.sin(np.arange(1024) * np.pi / 512) * 4096))
array("inv", 262144 // np.maximum(1, np.arange(1024)))
music.build(save, array)

# All images are synthesized at build time. RGB arrays use byte-scale linear ramps.

rng = np.random.default_rng(198811)


def grid(w, h):
    y, x = np.mgrid[:h, :w]
    return x.astype(float), y.astype(float)


def col(s):
    return np.array(tuple(bytes.fromhex(s)), float)


def ramp(v, stops):
    return np.stack(
        [np.interp(v, [a for a, c in stops], [col(c)[i] for a, c in stops]) for i in range(3)], -1
    )


def noise(w, h, u, v=None):
    v = v or u
    init = rng.normal(size=(v, u))
    return zoom(init, (h / v, w / u), order=3)


def clamp(a):
    return np.clip(a, 0, 1)


def byte(a):
    return np.uint8(np.clip(a, 0, 255))


def rgb(a, mask=True):
    im = byte(a).astype(np.uint16) >> 3
    return np.where(mask, (32768 | im[..., 0] | (im[..., 1] << 5) | (im[..., 2] << 10)), 0).astype(">u2")


def indexed(a, n=256):
    im = Image.fromarray(byte(a)).quantize(colors=n, dither=Image.Dither.NONE)
    pal = np.zeros((256, 3))
    p = np.array(im.getpalette()).reshape(-1, 3)
    pal[: len(p)] = p
    return pal, np.array(im)


def background(name, a):
    pal, pix = indexed(a)
    h, w = pix.shape
    save(name, rgb(pal).tobytes() + np.pad(pix, ((0, 256 - h), (0, 512 - w))).tobytes())


def stars(a, n, lo=0.15, hi=1):
    h, w = a.shape[:2]
    for _ in range(n):
        x, y = rng.integers([3, 3], [w - 3, h - 3])
        power = rng.uniform(lo, hi) ** 2
        glow = rng.choice([[175, 213, 255], [255, 202, 160], [189, 157, 255]]) * power
        a[y, x] += glow
        if power > 0.72:
            a[y, x - 1 : x + 2] += glow * 0.19
            a[y - 1 : y + 2, x] += glow * 0.19
    return a


def mist(w, h):
    f = (
        noise(w, h, 5, 4) * 0.38
        + noise(w, h, 13, 8) * 0.19
        + noise(w, h, 31, 18) * 0.1
        + noise(w, h, 65, 41) * 0.04
    )
    return np.maximum(0.03, 1 + f)


def letters(text, size, w, h, font="URWGothic-DemiOblique", tracking=0):
    face = ImageFont.truetype("/usr/share/fonts/opentype/urw-base35/" + font + ".otf", size * 4)
    mask = Image.new("L", (w * 6, h * 8))
    d = ImageDraw.Draw(mask)
    x = 0
    for c in text:
        d.text((x, 0), c, font=face, fill=255)
        x += face.getlength(c) + 4 * tracking
    return np.array(mask.crop(mask.getbbox()).resize((w, h), Image.Resampling.LANCZOS)) / 255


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


def caption(idx, title, notes, tint):
    a = np.zeros((32, 288, 3))
    accent = col(tint)
    # Hand drawn double slashes and scene number, with a matching lower rule.
    for j in range(15):
        x = 27 - j // 3
        a[j + 2, x : x + 2] = accent
    a[4:16, 2:21] = letters(f"{idx:02d}", 18, 19, 12, "NimbusSans-BoldItalic")[..., None] * accent
    w = round(len(title) * 10.5)
    a[2:17, 32 : 32 + w] = letters(title, 18, w, 15, tracking=0.2)[..., None] * [255, 253, 242]
    sub = thin(notes)
    a[21:27, 33 : 33 + sub.shape[1]] = sub[..., None] * [247, 251, 255]
    a[23:25, 2:23] = accent
    mask = a.max(axis=2) > 58
    a[~mask] = [4, 7, 20]

    save("label" + str(idx), rgb(a, maximum_filter(mask, 3)).tobytes())


for i, args in enumerate(
    [
        ("GLASS MERIDIAN", "VDP1 / RGB 3D POLYGONS + 50% TRANSPARENCY", "ffd492"),
        ("PELAGIA", "VDP1 + VDP2 / 8 PER-PIXEL BLEND RATIOS", "79fff5"),
        ("ORRERY", "VDP2 / DUAL 3D ROTATION PLANES  RBG0 + RBG1", "ffd48b"),
        ("VERMILION", "VDP2 / LINE COLOR TINT + SCU DSP WATER", "ffaf72"),
        ("ARCOLOGY", "VDP2 / 640 X 448 DOUBLE INTERLACE", "ff8dcf"),
        ("PENUMBRA", "SH-2 + VDP1 / RAY TRACED VERTEX LIGHTING", "ffcf78"),
        ("SUPERNOVA", "DUAL SH-2 + VDP1 / ENVIRONMENT MAPPING", "aaeaff"),
    ],
    1,
):
    caption(i, *args)


def opening():
    x, y = grid(384, 256)
    dust = mist(384, 256) ** 2 * np.exp(-(((y - 166 + x * 0.27) / 46) ** 2))
    a = ramp(y, [(0, "040417"), (96, "110e32"), (206, "07072a"), (255, "010113")])
    a += dust[..., None] * (ramp(x, [(0, "54205a"), (186, "211137"), (384, "053859")]))
    stars(a, 800, 0.09, 0.94)
    background("cosmos", a)
    # A sphere with differential cloud bands and a tilted, shadowed ring system.
    x, y = grid(320, 160)
    x -= 160
    y -= 80
    u = x * cos(0.27) - y * sin(0.27)
    v = y * cos(0.27) + x * sin(0.27)
    r = np.hypot(x, y) / 62
    z = np.sqrt(clamp(1 - r * r))
    lat = v / 62 * 0.972 + z * 0.235 + 0.003 * noise(320, 160, 9, 8)
    cloud = 1 + 0.04 * np.sin(lat * 114) + 0.025 * np.cos(lat * 231) + 0.06 * np.sin(lat * 51)
    base = ramp(
        lat,
        [
            (-1, "8d5f93"),
            (-0.7, "ffb484"),
            (-0.49, "fcd598"),
            (-0.41, "f99b64"),
            (-0.22, "ffbc89"),
            (-0.06, "fde3c2"),
            (0.1, "c7899f"),
            (0.26, "905284"),
            (0.6, "52417c"),
            (1, "192650"),
        ],
    )
    light = clamp((-0.82 * x - 0.56 * y) / 62 + z * 0.13)
    body = base * (cloud * light**0.67)[..., None] + [13, 10, 40]
    body += clamp(r**15)[..., None] * ramp(x, [(-62, "fff3c2"), (15, "90579b"), (62, "327aad")])
    rings = np.hypot(u, v / 0.235)
    ring = ramp(
        rings,
        [
            (74, "3d2351"),
            (82, "e4886e"),
            (86, "fff4ca"),
            (92, "f9cd8e"),
            (111, "a06b76"),
            (118, "fbc18a"),
            (123, "85516d"),
            (126, "473661"),
            (141, "ffe2b1"),
            (149, "825376"),
        ],
    )
    ring *= (
        (0.80 + 0.2 * np.sin(rings * 2.5) + 0.1 * np.cos(rings * 1.4))
        * (1 - 0.7 * clamp(x / 22) * clamp(1 - (y / 44) ** 4))
    )[..., None]
    show = (
        (rings > 74) & (rings < 118) | (rings > 121) & (rings < 144) | (rings > 148) & (rings < 150)
    ) & ((r > 1) | (v > 0))
    shadow = (v > 5) & (v < 16) & (r < 1)
    body[shadow] *= 0.7
    mask = (r < 1) | show
    body[show] = ring[show]
    save("planet", rgb(body, mask).tobytes())
    x, y = grid(272, 56)
    a = np.zeros((56, 272, 3))
    word = letters("AFTERGLOW", 46, 266, 36, "URWGothic-DemiOblique", -1.6)
    tint = ramp(
        y,
        [
            (0, "9dd5ff"),
            (8, "f7ffff"),
            (18, "ffe1b3"),
            (19, "ed835e"),
            (20, "9b445d"),
            (33, "faac86"),
            (39, "fdf3cb"),
        ],
    )
    a[2:38, 3:269] = word[..., None] * tint[2:38, 3:269]
    m = a.max(2) > 62
    border = maximum_filter(m, 3)
    a[border & ~m] = [39, 16, 54]
    a[39:41, 10:262] = [233, 89, 99]
    sub = thin("S E G A   S A T U R N    /    S I X   S T U D I E S")
    a[47:53, 8 : 8 + sub.shape[1]] = sub[..., None] * [255, 240, 213]
    save("logo", rgb(a, border | (a.max(2) > 65)).tobytes())


opening()


def temple():
    # Symmetric brass-inlaid colonnade, clerestory, marble and reflected light.
    w, h = 320, 224
    x, y = grid(w, h)
    dx = np.abs(x - 159.5)
    m = mist(w, h)
    a = ramp(y, [(0, "0e0b25"), (68, "29355a"), (113, "dc8c6d"), (137, "ffdc88"), (167, "423454")])
    a += m[..., None] * np.exp(-(((y - 115) / 22) ** 2))[..., None] * [40, 30, 30]
    a -= clamp(dx / 184)[..., None] * [50, 33, 23]
    a = stars(a, 120, 0.25, 0.91)
    for i in range(4):
        ridge = 140 + i * 7 + noise(w, 1, 26) * 4 - dx * 0.12
        a[y > ridge] = col(["ac6562", "855163", "634364", "382a49"][i])
    for j in (74, 79, 98, 100, 126):
        r = np.hypot(x - 160, y - 100)
        a[abs(r - j) < 1] = [78, 49, 65]
        a[(r - j > 0) & (r - j < 0.65)] = [225, 157, 92]
    for j in range(25):
        angle = pi * j / 24
        X = 160 + 100 * cos(angle)
        Y = 100 - 100 * sin(angle)
        a[(abs(x - X) + abs(y - Y)) < 2.4] = [255, 211, 129]
    for i, (cx, r, base) in enumerate([(63, 3, 146), (87, 6, 151), (118, 12, 160), (159, 18, 170)]):
        d = abs(dx - cx)
        shade = (dx - cx) / r
        p = ramp(
            shade,
            [
                (-1, "ffdb8d"),
                (-0.83, "a6664a"),
                (-0.72, "5b3340"),
                (-0.6, "95604c"),
                (-0.26, "2d243e"),
                (0.36, "191932"),
                (0.8, "39243c"),
                (1, "110f26"),
            ],
        )
        p *= 1 + 0.16 * np.sin(shade * 23)[..., None]
        p += np.maximum(0, y - 90)[..., None] * [0.35, 0.14, 0.02]
        f = (d <= r) & (y < base)
        a[f] = p[f]
        for yy in (base - 9, base - 12, base - 98, base - 105, base - 122):
            f = (d <= r + 2) & (abs(y - yy) < 1.8)
            a[f] = p[f] * 0.46
            a[(d <= r + 3) & (y == yy)] = [217 - i * 15, 154 - i * 14, 96 - i * 10]
        for j in range(4):
            a[(d <= r + 2 + j * 2) & (y == base - 7 + 2 * j)] = [166 - 23 * j, 98 - 12 * j, 70 - 7 * j]
            a[(d <= r + 3 + j * 2) & (y == base - 6 + 2 * j)] = [28, 18, 36]
        a[(d < 1) & (y > base - 82) & (y < base - 28)] = [255, 166, 76]
        a += np.exp(-((d / 5) ** 2 + ((y - base + 55) / 31) ** 2))[..., None] * [80, 38, 9]
    # Floor of the hall
    floor = ramp(y, [(146, "7a4856"), (172, "2a1a30"), (215, "0c1027")])
    for j in [149, 152, 156, 162, 171, 185, 207]:
        floor[y == j] *= 1.65
    for i in range(12):
        floor[np.abs(dx - (y - 134) * i * 0.46) < 0.6] *= 1.55
    a[y >= 155] = floor[y >= 155] * 0.8 + a[154:85:-1].reshape((-1, 3)) * 0.29
    a += np.exp(-((dx / 103) ** 2 + ((y - 145) / 39) ** 2))[..., None] * [64, 29, 9]
    a *= clamp(1.19 - (dx / 247) ** 2 - (np.abs(y - 102) / 190) ** 2)[..., None]
    save("hall", rgb(a).tobytes())
    x, y = grid(64, 64)
    r = np.hypot(x - 31.5, y - 31.5)
    f = ramp(
        r,
        [
            (0, "ffffff"),
            (9, "fffbba"),
            (11, "ffde75"),
            (13, "ff993b"),
            (15, "e24c20"),
            (17, "8a2333"),
            (22, "412037"),
            (31, "170e28"),
        ],
    )
    f += np.exp(-np.minimum(abs(x - 32), abs(y - 32)) * 0.55)[..., None] * [130, 80, 22]
    save("sun", rgb(f, r < 30).tobytes())


temple()


def sea():
    w, h = 384, 256
    x, y = grid(w, h)
    base = ramp(y, [(0, "258497"), (29, "126284"), (75, "083960"), (146, "0a1c45"), (222, "140e2e")])
    m = mist(w, h)
    beams = x - y * 0.47 + np.sin(y * 0.04 + x * 0.06)
    light = (0.5 + 0.5 * np.cos(beams * 0.078 + np.cos(beams * 0.14))) ** 5 + 0.5 * (
        0.5 + 0.5 * np.cos(beams * 0.23)
    ) ** 9
    width = np.exp(-(((x - 228 + y * 0.44) / 130) ** 2) - (y / 107) ** 2)
    a = base + (width * (m + light))[..., None] * [20, 70, 69]
    for i in range(85):
        X, Y = rng.integers([0, 0], [w, 36])
        a += np.exp(
            -(((x - X) / rng.uniform(3, 31)) ** 2) - ((y - Y) / rng.uniform(0.5, 2)) ** 2 - Y * 0.06
        )[..., None] * [30, 115, 123]
    a += noise(w, h, 18, 12)[..., None] * [2, 6, 9]
    for i in range(2):
        ridge = h - 51 + i * 23 + noise(w, 1, 24) * 9 - np.abs(x - w / 2) * 0.28
        a[y > ridge] = col(["102047", "101738"][i])
    im = Image.fromarray(byte(a))
    d = ImageDraw.Draw(im)

    def coral(x0, y0, r, t, level, palette):
        x1 = x0 + r * sin(t)
        y1 = y0 - r * cos(t)
        d.line((x0, y0, x1, y1), palette[level], max(1, int(r * 0.17)))
        if level:
            for k in [-1, 1]:
                coral(
                    x1,
                    y1,
                    r * rng.uniform(0.54, 0.91),
                    t + k * rng.uniform(0.18, 0.69),
                    level - 1,
                    palette,
                )

    for row in range(3):
        palette = [
            [(25, 92, 111), (15, 59, 92), (15, 37, 72), (11, 30, 64), (10, 26, 60), (10, 26, 60)],
            [(165, 65, 136), (99, 30, 104), (49, 22, 77), (27, 13, 60), (14, 10, 44), (14, 10, 44)],
            [(32, 45, 85), (19, 18, 48), (8, 9, 35), (5, 6, 30), (6, 6, 25), (6, 6, 25)],
        ][row]
        for k in range(34):
            u = rng.integers(w)
            v = 231 + row * 12 - int(abs(u - 192) * 0.33) + rng.integers(-14, 19)
            coral(u, v, rng.uniform(6, 19), rng.uniform(-0.5, 0.5), 5, palette)
        for u in range(0, w, 8):
            v = 229 + row * 14 - int(abs(u - 192) * 0.33) + rng.integers(-8, 13)
            d.ellipse((u - 11, v, u + 17, v + 46), palette[4])
    a = np.array(im, float)
    for i in range(140):
        u, v = rng.integers([0, 63], [w, 256])
        rad = rng.uniform(1, 5)
        a += (
            np.exp(-(((x - u) / rad) ** 2 + ((y - v) / rad) ** 2))[..., None]
            * rng.uniform(0.12, 0.85)
            * [53, 98, 112]
        )
    background("abyss", a)
    # Multi-ribbed translucent bell. Each texel selects a VDP2 sprite ratio.
    x, y = grid(136, 192)
    u = x - 67.5
    v = y - 62
    a = np.zeros((192, 136, 3))
    opacity = np.zeros_like(u)

    def over(power, c):
        k = clamp(power)
        a[:] = a * (1 - k[..., None]) + k[..., None] * c
        opacity[:] = np.maximum(opacity, k)

    def thread(xx, width, weight, tint):
        r = abs(u - xx)
        over(weight * np.exp(-((r / (width * 3)) ** 2)) * 0.29, [24, 144, 225])
        over(weight * np.exp(-((r / width) ** 2)), tint)

    for i in range(23):
        length = rng.integers(60, 134)
        xx = (
            rng.uniform(-46, 46)
            + rng.uniform(3, 12) * np.sin(v * 0.09 + i * 5)
            + 0.05 * v * np.cos(v * 0.13 + i)
        )
        thread(
            xx,
            rng.uniform(0.54, 1.4),
            clamp(v / 5 + 2) * clamp((length - v) / 28) * rng.uniform(0.35, 1),
            rng.choice([[255, 110, 218], [80, 240, 255], [133, 137, 255], [255, 184, 232]]),
        )
    for i in range(5):
        xx = i * 11 - 22 + 6 * np.sin(v * 0.089 + i * 4) + 3 * np.cos(v * 0.2 + i)
        r = abs(u - xx)
        edge = abs(r - (0.5 + np.sin(v * 0.15 + i) ** 2 * 5) * clamp(1 - v / 114))
        power = clamp((95 - v + i * 4) / 40) * clamp(v / 10 + 2)
        over(power * np.exp(-((r / 6) ** 2)) * 0.75, [154, 87, 220])
        over(power * np.exp(-((edge / 1.38) ** 2)), [247, 182, 255])
    r = np.hypot(u / 56, v / 51)
    theta = np.arctan2(u, -v)
    phi = theta * 9 + 0.8 * np.sin(theta * 3)
    bottom = v - 3 * np.sin(u * 0.34) - 5 * np.cos(u * 0.077)
    over(np.exp(-(((r - 0.8) / 0.32) ** 2)) * clamp((13 - v) / 14) * 0.4, [60, 164, 255])
    mask = (r <= 1) & (bottom < 4)
    rib = 0.5 + 0.5 * np.cos(phi)
    intensity = 0.15 + 0.36 * r**3 + 0.18 * rib + 0.1 * np.sin(8 * r)
    a[mask] = ramp(
        intensity, [(0, "453798"), (0.3, "5056bb"), (0.5, "339dfb"), (0.72, "53edff"), (1, "fffaff")]
    )[mask]
    opacity[mask] = clamp(intensity + 0.03)[mask]
    over(np.exp(-(((r - 0.974) / 0.043) ** 2)) * clamp(-v * 0.23), [148, 255, 255])
    over((rib**10) * clamp(1 - r) * 1.3 * mask, [94, 237, 253])
    over(np.exp(-(((bottom + 1) / 4) ** 2)) * clamp((58 - abs(u)) / 6), [102, 233, 255])
    over(np.exp(-(((bottom - 2) / 1.4) ** 2)) * clamp((57 - abs(u)) / 3), [240, 245, 255])
    for j in range(4):
        gl = np.hypot((u - 12 * cos(pi * j / 2)) / 11, (v + 14 - 7 * sin(pi * j / 2)) / 7)
        over(np.exp(-((gl / 1.3) ** 2)) * 0.82, [250, 115, 236])
        over(np.exp(-(((gl - 1) / 0.21) ** 2)), [255, 194, 240])
    for i in range(58):
        X = rng.uniform(-51, 51)
        Y = rng.uniform(-46, -3)
        if (X / 53) ** 2 + (Y / 47) ** 2 < 1:
            over(np.exp(-((u - X) ** 2 + (v - Y) ** 2) / 1.35), [242, 251, 255])
    a += np.exp(-((u + 19) ** 2 / 245 + (v + 34) ** 2 / 57))[..., None] * [130, 129, 100]
    opacity += np.exp(-((u + 19) ** 2 / 245 + (v + 34) ** 2 / 57)) * 0.6
    a /= np.maximum(0.05, clamp(opacity))[..., None]
    pal, pix = indexed(a, 255)
    ratio = np.rint((1 - clamp(opacity)) * 7).astype(np.uint16)
    assert set(ratio[opacity > 0.035]) == set(range(8))
    for i in range(2):
        p = pal if not i else pal[:, [2, 0, 1]] * [1, 0.92, 1]
        code = 0x8001 + 256 * (1 + i) + pix.astype(np.uint16) + (ratio << 11)
        save(
            "medusa" + str(i),
            rgb(p[:255]).tobytes()
            + b"\0\0"
            + np.where(opacity > 0.035, code, 0).astype(">u2").tobytes(),
        )


sea()


def orrery():
    p = [
        "080f20",
        "0b1a2c",
        "122739",
        "103642",
        "194b53",
        "2c6663",
        "629282",
        "aad8b7",
        "3b2932",
        "775043",
        "a87146",
        "d79b52",
        "ffcd75",
        "fff1ad",
        "fffbdf",
        "78f2d2",
    ]
    pal = np.array([col(c) for c in p])
    x, y = grid(512, 512)
    x -= 256
    y -= 256
    r = np.hypot(x, y)
    a = np.floor(3 * clamp(1 - r / 260)).astype(int)
    a += np.uint8((abs((np.arctan2(x, y) * 36 / pi) % 2 - 1) < 0.09) & (r < 212))
    for j in range(1800):
        a[rng.integers(512), rng.integers(512)] = rng.choice([3, 4, 6, 7, 12, 13])

    def cog(X, Y, R, num):
        rad = np.hypot(x - X, y - Y)
        angle = np.arctan2(x - X, y - Y)
        f = np.cos(angle * num) > 0.14
        a[(rad < R) & f] = 9
        a[rad < R - 3] = 1
        a[(abs(np.sin(angle * 3)) < 0.12) & (rad < R - 6)] = 9
        for rr, i in [(R - 4, 10), (R - 7, 6), (R - 10, 9), (10, 10), (7, 9), (3, 12)]:
            a[abs(rad - rr) < 0.85] = i

    for j in range(8):
        cog(183 * sin(pi * j / 4), 183 * cos(pi * j / 4), 64, 36)
    theta = np.arctan2(x, y)
    a[abs(r - 111) < 13] = 8
    a[abs(r - 111) < 11] = 3
    for R, c in [
        (27, 5),
        (32, 6),
        (36, 9),
        (62, 4),
        (76, 6),
        (86, 10),
        (93, 9),
        (95, 12),
        (99, 12),
        (101, 8),
        (120, 10),
        (122, 12),
        (126, 9),
        (135, 5),
        (144, 9),
        (215, 4),
        (217, 6),
        (222, 9),
    ]:
        a[abs(r - R) < 0.74] = c
    a[(np.cos(60 * theta) > 0.79) & (r > 102) & (r < 108)] = 11
    a[(np.cos(12 * theta) > 0.984) & (r > 100) & (r < 119)] = 12
    a[(np.cos(120 * theta) > 0.41) & (r > 88) & (r < 92)] = 10
    a[(np.cos(24 * theta) > 0.98) & (r > 36) & (r < 75)] = 5
    for j in range(12):
        t = pi * j / 6
        u, v = 111 * sin(t), 111 * cos(t)
        d = np.hypot(x - u, y - v)
        a[d < 6] = 8
        a[d < 5] = 12
        a[d < 3] = 4
        a[d < 1.6] = 15
        d = np.hypot(x - u * 0.48, y - v * 0.48)
        a[abs(d - 29) < 0.64] = 10
    a[abs(r - 44) < 0.69] = 12
    cells = np.uint8(a).reshape(64, 8, 64, 8).transpose(0, 2, 1, 3).reshape(-1)
    save("dial", rgb(pal).tobytes() + ((cells[::2] << 4) | cells[1::2]).tobytes())
    x, y = grid(256, 256)
    a = np.where(((x // 32 + y // 32) % 2) == 0, 1, 2)
    a[(x % 32 < 2) | (y % 32 < 2)] = 4
    a[(x % 32 == 2) | (y % 32 == 2)] = 3
    r = np.hypot(x - 128, y - 128)
    a[(abs(x - 128) + abs(y - 128)) % 64 < 2] = 5
    a[abs(r - 90) < 10] = 3
    a[abs(r - 90) < 7] = 8
    a[(abs(r - 90) < 5) & (np.cos(np.arctan2(y - 128, x - 128) * 48) > 0.5)] = 11
    for j in (23, 25, 50, 77, 83, 96, 100, 123):
        a[abs(r - j) < 1] = 11
    a[abs(r - 39) < 2] = 15
    save("plaza", np.tile(np.uint8(a), (1, 2)).tobytes())
    # Smooth shaded spheres with different terminators and bands.
    x, y = grid(64, 64)
    x = (x - 31.5) / 31
    y = (y - 31.5) / 31
    r = np.hypot(x, y)
    z = np.sqrt(clamp(1 - r * r))
    all_spheres = b""
    for i, colors in enumerate(
        [("ffa43b", "fffcc3"), ("164467", "c2fff2"), ("9f331e", "ffab60"), ("373049", "ffe0b3")]
    ):
        l = clamp(-x * 0.58 - y * 0.41 + z * 0.65)
        surface = ramp(l, [(0, "110e1b"), (0.4, colors[0]), (1, colors[1])])
        if not i:
            surface = ramp(r, [(0, "ffffef"), (0.7, "fff8a3"), (0.94, "ffc64b"), (1, "e86a36")])
        else:
            surface += r[..., None] ** 12 * col(colors[1]) * 0.6
        surface *= 1 + 0.056 * np.cos(40 * (y + 0.17 * z))[..., None]
        all_spheres += rgb(surface, r <= 1).tobytes()
    save("globes", all_spheres)


orrery()


def vermilion():
    w, h = 416, 224
    x, y = grid(w, h)
    a = ramp(y, [(0, "422758"), (33, "a74062"), (71, "f76f56"), (106, "ffaa60"), (141, "ffd692")])
    a += np.exp(-(((x - 214) / 81) ** 2 + ((y - 82) / 58) ** 2))[..., None] * [84, 50, 20]
    r = np.hypot(x - 214, y - 83)
    a[r < 47] = [255, 245, 191]
    for i in range(95):
        u, v = rng.integers([0, 0], [w, 124])
        size = rng.uniform(7, 61)
        f = ((x - u) / size) ** 2 + ((y - v) / (size / 26 + 0.7)) ** 2
        density = clamp(2 - f * 2) * rng.uniform(0.11, 0.6)
        a += density[..., None] * ([81, 60, 26] if i & 1 else [-32, -50, -22])
    # A cone of snow gullies against the layered ridges.
    dx = x - 126
    top = 61 + np.maximum(0, abs(dx) - 8) * 0.74 - clamp((abs(dx) - 22) / 86) ** 1.3 * 27
    top += noise(w, 1, 167) * 0.84
    a[y > top] = ramp(
        dx, [(-94, "57406b"), (-2, "594777"), (1, "a75672"), (45, "d77766"), (85, "e28c6b")]
    )[y > top]
    streaks = np.sin(77 * dx / np.maximum(7, y - 50) + 0.4 * np.sin(y * 0.6)) + 0.5 * np.cos(dx * 0.83)
    snow = (y > top) & (y < 78 + streaks * 7 + 1.3 * np.abs(dx) ** 0.5)
    a[snow] = ramp(dx, [(-36, "916488"), (-1, "ef9d8e"), (1, "ffdeb0"), (27, "fcac83")])[snow]
    for i, tint in enumerate(["9d5168", "6f3c60", "42264c", "231939"]):
        height = (
            116
            + 8 * i
            + noise(w, 1, 24 + i * 11) * 4
            + noise(w, 1, 152) * 1.2
            - (abs(x - 208) / 208) ** 2 * (36 + i * 2)
        )
        height += np.exp(-(((x - 212) / 54) ** 2)) * 12
        a[y > height] = col(tint)
        a += clamp((y - height) / 27)[..., None] * [33, 16, 7]
    a[136:] = a[135:47:-1] * 0.76 + [9, 1, 12]
    a[y == 136] = [238, 128, 77]
    for i in range(136, 224):
        a[i] = np.roll(a[i], int(rng.normal() * 1.9), axis=0)
        edge = rng.uniform(7, 20) + (i - 136) * 0.25
        a[i] += clamp(1 - ((x[i] - 214) / edge) ** 2)[..., None] * rng.uniform(0.4, 1) * [213, 107, 25]
    for i in range(515):
        u, v = rng.integers([0, 136], [w, 224])
        a[v, u : u + rng.integers(3, 30)] += rng.uniform(-0.5, 1) * np.array([75, 56, 19])
    background("lake", a)
    # Near layer: crooked pines and a lacquered gate on an islet.
    w = 480
    near = Image.new("RGB", (w, 224))
    d = ImageDraw.Draw(near)

    def poly(v, c):
        d.polygon(v, "#" + c)

    def pine(X, Y, R, lean):
        bark = "#100e25"
        pts = [(X, Y)]
        for i in range(1, 10):
            pts.append((X + lean * R * (i / 10) ** 2 + R * 0.078 * sin(i * 1.55), Y - R * i / 10))
            d.line([pts[-2], pts[-1]], bark, max(2, int(R * (12 - i) / 152)))
        for j, (u, v) in enumerate(pts[3:]):
            for sign in (-1, 1):
                length = R * rng.uniform(0.16, 0.42) * (1 - j * 0.106)
                ex = u + length * sign
                ey = v - rng.uniform(0.03, 0.17) * R
                d.line(
                    [(u, v), (u + length * sign * 0.48, v - R * 0.028), (ex, ey)],
                    bark,
                    max(1, int(R * 0.022)),
                )
                for k in range(21):
                    cx = ex + rng.uniform(-0.14, 0.14) * R
                    cy = ey + rng.uniform(-0.033, 0.022) * R + (cx - ex) ** 2 * 0.018
                    rx = rng.uniform(0.018, 0.068) * R
                    d.ellipse((cx - rx, cy - rx * 0.55, cx + rx, cy + rx * 0.44), bark)

    pine(35, 175, 171, 0.44)
    pine(434, 156, 115, -0.31)
    pine(402, 165, 71, -0.31)
    for j in range(2):
        base = 305 + j * 56
        a0 = base + (-5 if j == 0 else 5)
        poly([(base - 4, 70), (base + 4, 70), (a0 + 5, 163), (a0 - 5, 163)], "340d27")
        poly([(base - 4, 83), (base + 2, 83), (a0 + 1, 145), (a0 - 5, 145)], "b82b28")
        d.line((base - 4, 83, a0 - 5, 144), "#ff783c")
        d.rectangle((a0 - 6, 144, a0 + 6, 162), "#180f23")
    poly(
        [(273, 60), (294, 66), (372, 66), (393, 60), (383, 71), (363, 75), (302, 75), (282, 71)],
        "140e22",
    )
    poly(
        [(283, 70), (313, 73), (355, 73), (383, 70), (380, 76), (353, 80), (313, 80), (286, 76)],
        "be3026",
    )
    d.rectangle((285, 89, 381, 95), "#7a1923")
    d.line((285, 89, 381, 89), "#ff7a41")
    d.rectangle((328, 73, 338, 94), "#7c171f")
    d.rectangle((330, 78, 336, 89), "#2e1422")
    d.arc((302, 77, 364, 112), 32, 148, "#351022", 2)
    for j in range(5):
        u = 315 + j * 9
        v = 109 - abs(2 - j) * 2
        d.line([(u, v), (u - 1, v + 4), (u + 1, v + 5), (u, v + 8)], "#ffda97")
    poly([(0, 136), (46, 143), (104, 162), (149, 191), (188, 205), (234, 224), (0, 224)], "110c1f")
    poly([(480, 112), (399, 140), (385, 150), (302, 159), (268, 163), (258, 170), (480, 171)], "130f26")
    for j in range(175):
        u = rng.integers(245, 480)
        v = 170 - (u - 235) // 10 + rng.integers(-4, 5)
        d.ellipse((u - 7, v - 4, u + 9, v + 4), "#110e24")
    water = np.array(near)
    water[171, 265:] = [17, 14, 36]
    for i in range(172, 224):
        row = np.roll(water[343 - i], int(rng.normal() * 1.8), axis=0)
        active = (row.sum(1) > 0) & (np.arange(w) > 210)
        water[i, active] = row[active] * 0.45 + [22, 7, 23]
    save("pines", rgb(water, water.sum(2) > 0).tobytes())


vermilion()


def nyx():
    # Two independent 4bpp panoramas. Every pixel and sign is drawn at native
    # interlace resolution. The train runs on a third scrolling band.
    far = [
        "090c25",
        "18163e",
        "29204e",
        "422458",
        "692d68",
        "a63c78",
        "f05c85",
        "ff916e",
        "ffdc9a",
        "fff4c6",
        "38295e",
        "393e87",
        "3875aa",
        "31b9c6",
        "94fcf7",
        "fbadd2",
    ]
    near = [
        "000000",
        "05091a",
        "11112a",
        "201a3a",
        "362452",
        "603267",
        "b84079",
        "fe4988",
        "ff9bb3",
        "fff0d1",
        "294166",
        "147292",
        "23c3cb",
        "a5fff4",
        "ff815f",
        "f8befa",
    ]
    w, h = 1024, 448
    a = Image.new("L", (w, h))
    d = ImageDraw.Draw(a)
    rnd = lambda i, j: int(rng.integers(i, j + 1))

    def box(x, y, w, h, c):
        d.rectangle((x, y, x + w - 1, y + h - 1), c)

    def line(x, y, x1, y1, c, l=1):
        d.line((x, y, x1, y1), c, l)

    def circle(x, y, r, c):
        d.ellipse((x - r, y - r, x + r, y + r), c)

    def sign(x, y, msg, size, c):
        f = ImageFont.truetype("/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf", size)
        d.fontmode = "1"
        d.text((x, y), msg, font=f, fill=c)

    def skyline(left, end, depth):
        px = left
        while px < end:
            wid = rnd(16, 39) + depth * 9
            tall = rnd(0, 75)
            top = 151 + depth * 39 - tall + int(59 * np.exp(-(((px - 505) / 136) ** 2)))
            if depth == 2:
                top -= rnd(0, 60)
            c = [3, 2, 1][depth]
            box(px, top, wid, 410, c)
            box(px + wid * 2 // 3, top, wid // 3, 410, c - 1)
            box(px + 3, top - rnd(4, 10), wid // 2, 14, c)
            for j in range(rnd(1, 5)):
                bx = px + rnd(1, wid - 2)
                ht = rnd(4, 21)
                line(bx, top, bx, top - ht, c)
                if j == 1:
                    box(bx, top - ht, 2, 2, 6)
            for j in range(top + 4, 384, 5 + depth):
                if rnd(0, 3) == 0:
                    continue
                tint = rnd(0, 5)
                for u in range(px + 3, px + wid - 3, 4 + depth):
                    if rnd(0, 4) < 2:
                        box(u, j, 2 + depth, 2, [4, 5, 10, 11, 6, 12][tint] if rnd(0, 6) else 7)
            if depth and rnd(0, 2):
                line(px, top, px, 380, rnd(4, 6))
                for j in range(rnd(1, 4)):
                    box(px + wid - 4 - j * 4, top + 6, 2, rnd(18, 112), rnd(10, 13))
            px += wid + rnd(-4, 5)

    for j in range(h):
        k = np.interp(j, [0, 45, 86, 126, 145, 175, 225], [1, 2, 3, 4, 5, 6, 7])
        line(0, j, w, j, int(k))
        if k % 1 > 0.8:
            for u in range((j & 1) * 2, w, 4):
                d.point((u, j), int(k + 1))
    for i in range(850):
        u, v = rnd(0, 1023), rnd(0, 140)
        d.point((u, v), rnd(5, 13))
    circle(528, 107, 80, 5)
    circle(528, 107, 74, 6)
    circle(528, 107, 68, 15)
    circle(528, 107, 67, 9)
    for i in range(112):
        u, v = rnd(-55, 56), rnd(-53, 56)
        if u * u + v * v < 2850:
            circle(528 + u, 107 + v, rnd(1, 9), 8)
    for i in range(80):
        u, v = rnd(0, w), rnd(63, 190)
        box(u, v, rnd(12, 122), rnd(1, 3), 5 if v < 139 else 6)
    for i in range(3):
        skyline(0, w, i)

    def tower(x, y, w, c):
        # A stepped spire and stacked observation decks.
        box(x - w // 2, y, w, 400, 1)
        box(x, y, w // 2, 390, 0)
        for i in range(1, 6):
            j = y - i * 14
            b = w // 2 - i * 4
            box(x - b, j, b * 2, 14, 1)
            box(x - b, j, 2 * b, 2, c)
            line(x + b - 1, j, x + b - 1, j + 13, 11)
        for j in range(y, 364, 8):
            box(x - w // 2 + 2, j, w - 4, 2, 10)
            if rnd(0, 3) == 0:
                box(x - w // 2 + 4, j, w // 2, 1, c)
        for i in [-1, 0, 1]:
            u = x + i * w // 4
            line(u, y - 60, u, y - 112 + abs(i) * 22, 1, 2)
            circle(u, y - 112 + abs(i) * 22, 2, 6)
        for i in range(-3, 4):
            u = x + i * 7
            box(u, y + 4, 2, 190, c if i % 2 == 0 else 2)
        box(x - w // 2 - 3, y + 45, w + 6, 11, 0)
        box(x - w // 2 - 4, y + 47, w + 8, 3, c)
        box(x - w // 2 - 3, y + 51, w + 6, 1, 9)

    tower(312, 140, 74, 13)
    tower(715, 127, 62, 6)
    tower(80, 163, 62, 12)
    tower(939, 176, 67, 6)
    for j in (205, 272, 373):
        box(0, j, w, 8, 1)
        box(0, j, w, 1, 12)
        for k in range(0, w, 9):
            box(k, j + 3, 6, 2, 5 if k % 4 else 7)
    for u in (223, 395, 581, 814):
        j = rnd(170, 229)
        box(u, j, 29, 81, 0)
        box(u + 2, j + 2, 25, 77, 4)
        box(u + 4, j + 4, 21, 73, 1)
        for i, ch in enumerate(rng.choice(["電波塔", "夜行線", "流星群", "星光街"])):
            sign(u + 6, j + 5 + 22 * i, ch, 17, 13 if u % 2 else 6)

    def export(name, palette):
        pix = np.array(a)
        save(
            name,
            rgb(np.array([col(c) for c in palette])).tobytes()
            + (pix[:, ::2] * 16 + pix[:, 1::2]).tobytes(),
        )

    export("skyline", far)
    a = Image.new("L", (w, h))
    d = ImageDraw.Draw(a)
    # Service wires, nearby commercial buildings and animated neon.
    for i in range(8):
        z = rnd(-32, 2)
        d.line([(u, int(z + (0.19 + 0.016 * i) * u - 0.00019 * u * u)) for u in range(w)], 1, 1 + i % 2)
    for u in (96, 936):
        box(u - 74, 0, 148, 289, 1)
        for j in range(0, 288, 16):
            box(u - 69, j, 140, 9, 3)
            for k in range(u - 69, u + 68, 12):
                box(k, j, 8, 8, rnd(2, 6))
        box(u - 58, 26, 116, 262, 4)
        box(u - 54, 30, 108, 258, 1)
        for j in range(44, 278, 14):
            box(u - 50, j, 100, 3, 2)
        box(u - 42, 39, 84, 240, 6)
        box(u - 40, 41, 80, 236, 1)
        for i, ch in enumerate("電脳都市"):
            sign(u - 24, 43 + i * 56, ch, 49, 7)
            sign(u - 23, 42 + i * 56, ch, 49, 8)
    for u in (233, 811):
        box(u, 142, 60, 148, 1)
        box(u + 3, 144, 54, 146, 3)
        box(u + 6, 147, 48, 140, 1)
        for i, ch in enumerate("光速"):
            sign(u + 10, 152 + i * 41, ch, 37, 12)
        for j in range(249, 278, 6):
            box(u + 10, j, 39, 2, 10 if j % 4 else 13)
        for dx in (0, 4, 26, 44, 59):
            line(u + dx, 143, u + dx, 111 - rnd(0, 29), 1)
        for i in range(3):
            box(u + 5 + i * 16, 137, 8, 3, 7)
    # Monorail cars separated by rubber bellows. One gap lets the vista through.
    for i in range(5):
        u = i * 172
        box(u, 293, 166, 48, 2)
        box(u + 3, 290, 159, 4, 10)
        box(u, 296, 166, 3, 6)
        box(u, 299, 166, 1, 8)
        box(u, 303, 166, 22, 3)
        box(u, 327, 166, 3, 11)
        for j in range(8):
            v = u + 5 + j * 20
            box(v, 304, 16, 17, 12 if i % 2 == 0 else 10)
            box(v, 304, 16, 3, 13)
            if rnd(0, 1):
                circle(v + 5, 312, 3, 2)
                box(v + 2, 315, 8, 7, 2)
        for j in [0, 80, 158]:
            box(u + j, 301, 8, 32, 2)
            box(u + j + 2, 303, 2, 20, 4)
        if i < 4:
            box(u + 166, 298, 6, 40, 1)
        box(u + 6, 341, 151, 5, 1)
    box(0, 345, 1024, 18, 1)
    for i in range(0, w, 18):
        box(i, 349, 15, 5, 4)
    box(0, 345, 1024, 2, 7)
    box(0, 356, 1024, 1, 10)
    # Rooftop parapet, railings, reflected neon and a solitary cat.
    box(0, 388, 1024, 60, 1)
    for i in range(0, w, 64):
        box(i, 360, 4, 36, 1)
        box(i + 2, 362, 1, 18, 6)
    box(0, 366, 1024, 3, 1)
    box(0, 388, 1024, 2, 11)
    for i in range(440):
        u, v = rnd(0, 1023), rnd(391, 447)
        box(u, v, rnd(2, 47), 1, rnd(2, 5) if u < 452 else rnd(2, 10))
    d.ellipse((506, 354, 535, 388), 1)
    circle(520, 351, 12, 1)
    d.polygon([(510, 347), (509, 333), (519, 342), (530, 333), (530, 352)], 1)
    d.arc((522, 365, 560, 395), -33, 133, 1, 5)
    line(510, 334, 514, 338, 8)
    line(530, 333, 530, 353, 12, 2)
    d.arc((506, 354, 535, 388), -51, 17, 12, 2)
    # Native 640-mode type, including a one-pixel keyline.
    title = np.zeros((64, 470), np.uint8)
    title[7:31, 3:42] = np.where(letters("05", 36, 39, 24, "NimbusSans-BoldItalic") > 0.45, 8, 0)
    title[3:33, 64:232] = np.where(letters("ARCOLOGY", 36, 168, 30, tracking=0.3) > 0.45, 9, 0)
    for j in range(30):
        title[4 + j, 54 - j // 3 : 58 - j // 3] = 7
    title[46:50, 4:46] = 7
    sub = thin("VDP2 / 640 X 448 DOUBLE INTERLACE").repeat(2, 0).repeat(2, 1)
    title[42:54, 66 : 66 + sub.shape[1]] = np.uint8(sub * 9)
    for j, k in zip(*np.where(maximum_filter(title, 5))):
        d.point((k + 26, j + 370), int(title[j, k]) or 1)
    export("rooftop", near)


nyx()


def eclipse():
    w, h = 416, 224
    x, y = grid(w, h)
    r = np.hypot(x - 208, y - 44)
    a = ramp(
        y,
        [(0, "101433"), (42, "453359"), (62, "db6463"), (78, "ffad64"), (90, "2e1e37"), (164, "101021")],
    )
    a += mist(w, h)[..., None] * [17, 10, 21]
    stars(a, 380)
    a += np.exp(-abs(r - 27) / 11)[..., None] * [189, 67, 26]
    a[r < 28] = [15, 11, 33]
    a[(r >= 27) & (r < 29)] = [255, 237, 168]
    a += np.exp(-abs(y - 44) / 2.3 - abs(x - 208) / 98)[..., None] * [140, 38, 8]
    a += np.exp(-np.hypot(x - 180, y - 44) / 6)[..., None] * [255, 230, 196]
    for i in range(4):
        horizon = (
            76 + 4 * i + noise(w, 1, 44) * 5 + noise(w, 1, 120) * 2 - abs(x - 208) * (0.16 - i * 0.026)
        )
        a[y > horizon] = col(["8d4260", "52294c", "271d3b", "110e27"][i])
    for j in range(40):
        u = int(rng.integers(0, w))
        v = int(rng.integers(52, 89))
        b = int(rng.integers(1, 5))
        if abs(u - 208) < 49:
            continue
        a[v : v + 40, u : u + b * 2] = [13, 10, 28]
        a[v : v + 40, u : u + 1] = [146, 66, 62]
        a[v : v + 1, u : u + b * 2] = [238, 133, 78]
    background("horizon", a)
    # Neutral 16 is unchanged under VDP1 Gouraud shading.
    x, y = grid(32, 96)
    a = 15 + 3 * noise(32, 96, 16, 38)
    a = np.repeat(a[..., None], 3, axis=2)
    a += np.where((x < 4) | (x >= 28), -3, 0)[..., None]
    a[:, 0:1] = [176, 138, 91]
    a[:, 30:] = [41, 36, 51]
    a[:, 3:5] = [79, 65, 68]
    a[:, 27:29] = [80, 68, 67]
    a[:, 6:26] = [48, 49, 64]
    a[:, 8:24] = ramp(x[:, 8:24], [(8, "55424b"), (19, "332d46"), (24, "241f35")])
    for j in [0, 6, 10, 80, 85, 92]:
        a[j : j + 4] = [120, 82, 53]
        a[j : j + 1] = [241, 171, 84]
        a[j + 3 : j + 4] = [49, 30, 40]
    a[:, 1:2] = [146, 98, 61]
    dx = abs(x - 15.5)
    for j in (29, 47, 65):
        b = np.abs(dx * 2 + abs(y - j) - 10) < 2
        a[b] = [249, 176, 79]
        a[np.abs(dx * 2 + abs(y - j)) < 5] = [114, 201, 213]
    save("obelisk", rgb(a).tobytes())
    x, y = grid(16, 16)
    raw = b""
    for j in range(8):
        field = 128 + noise(16, 16, 7, 7) * 5
        field[:, 0] -= 27
        field[0] -= 27
        field[:, 1] += 6
        field[1] += 6
        if j % 3 == 0:
            field[2:14, 2:14] += 9
        if j % 4 == 0:
            field[3:13, 3:13] -= 12
        raw += rgb(np.repeat(field[..., None], 3, axis=2)).tobytes()
    save("flagstones", raw)
    x, y = grid(96, 96)
    x -= 47.5
    y -= 47.5
    r = np.hypot(x, y)
    halo = b""
    for tint in ["ff9b32", "77dcff"]:
        core = col(tint)
        power = (
            np.exp(-r / 12) * 1.85
            + np.exp(-abs(y) * 1.62 - abs(x) / 31)
            + 0.73 * np.exp(-abs(x) - abs(y) / 15)
        )
        glow = power[..., None] * core + [21, 11, 22]
        glow += clamp((power - 0.57) * 1.6)[..., None] * [98, 80, 129]
        glow[r < 7] = [255, 253, 224]
        halo += rgb(glow, (power > 0.46) & (r < 47)).tobytes()
        halo += rgb(glow, ((power > 0.84) | (r < 7)) & (r < 47)).tobytes()
    save("aura", halo)


eclipse()


def nova():
    # Sweep a circular cross section along a (2,3) torus knot. Store only
    # centerline + normals. Both processors transform these at runtime.
    f = np.arange(72) * 2 * pi / 72
    z = 32 * np.sin(3 * f)
    r = 56 + 24 * np.cos(3 * f)
    center = np.stack((r * np.cos(2 * f), r * np.sin(2 * f), z), -1)

    def unit(v):
        return v / np.linalg.norm(v, axis=-1, keepdims=True)

    tangent = unit(np.roll(center, -1, axis=0) - np.roll(center, 1, axis=0))
    right = unit(np.cross(tangent, [0, 0, 1]))
    up = np.cross(tangent, right)
    t = np.arange(10) * pi / 5
    norm = np.cos(t[:, None]) * right[:, None, :] + np.sin(t[:, None]) * up[:, None, :]
    save("spine", np.rint(center * 8).astype(">i2").tobytes(), "s16", False)
    save("normals", np.rint(norm * 512).astype(">i2").tobytes(), "s16", False)
    x, y = grid(64, 64)
    x = x / 31.5 - 1
    y = y / 31.5 - 1
    r = np.hypot(x, y)
    v = y - 0.22 * x + 0.08 * np.sin(5 * x)
    chrome = ramp(
        v,
        [
            (-1, "0b3864"),
            (-0.84, "41c4d5"),
            (-0.7, "c9fffc"),
            (-0.49, "579cf9"),
            (-0.27, "251358"),
            (-0.16, "121027"),
            (-0.09, "f8b2dc"),
            (-0.02, "fffedf"),
            (0.07, "ed7751"),
            (0.22, "aa286e"),
            (0.38, "31164f"),
            (0.59, "151539"),
            (0.81, "4c49b9"),
            (1, "68e3fc"),
        ],
    )
    chrome += np.exp(-((x + 0.32) ** 2 + (y + 0.46) ** 2) * 24)[..., None] * [240, 233, 176]
    chrome += np.exp(-abs(x - 0.62) * 19)[..., None] * [62, 87, 115]
    chrome += clamp((r - 0.84) * 7)[..., None] * [134, 82, 79]
    save("metal", rgb(chrome).tobytes(), "u16", False)
    x, y = grid(512, 256)
    x -= 256
    y -= 128
    r = np.maximum(3, np.hypot(x, y))
    theta = np.arctan2(x, y)
    idx = np.floor((2200 / r + theta * 2 + np.sin(8 * theta + 0.03 * r) * 2) % 64)
    f = (np.sin(theta * 32 + np.log(r) * 2.8) + np.cos(theta * 59 + 0.04 * r)) / 2
    levels = np.clip(np.floor((f + 0.9) * 2), 0, 3)
    save("vortex", (idx + levels * 64).astype(np.uint8).tobytes())
    p = np.arange(64)
    pal = ramp(
        p,
        [
            (0, "111235"),
            (8, "272263"),
            (20, "080d20"),
            (34, "130d29"),
            (49, "151c47"),
            (57, "453a86"),
            (61, "70d1f5"),
            (63, "222864"),
        ],
    )
    save("stream", b"".join(rgb(pal * i).tobytes() * 2 for i in [0.22, 0.43, 0.71, 1.0]), "u16", False)
    a = np.zeros((56, 272, 3))
    a[0:30, 36:236] = letters("AFTERGLOW", 36, 200, 30, "URWGothic-DemiOblique", -1.4)[..., None] * [
        255,
        242,
        202,
    ]
    subtitle = thin("E N D   O F   T R A N S M I S S I O N")
    a[42:48, 44 : 44 + subtitle.shape[1]] = subtitle[..., None] * [175, 240, 255]
    m = a.max(2) > 72
    a[~m] = [8, 8, 19]
    save("outro", rgb(a, maximum_filter(m, 3)).tobytes())


nova()

Path("build/data.s").write_text("\n".join(assembly) + "\n")
Path("build/data.h").write_text("\n".join(declarations) + "\n")
