"""Gothic seascapes, painted glass, stone and the ivory choir."""

from math import cos, pi, sin

import numpy as np
from art import (
    bg,
    canvas,
    color,
    grad,
    grid,
    lettering,
    noise,
    rng,
    sat,
    tex,
    title,
)
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter, maximum_filter


def cathedral(d, cx, base, scale, lit):
    def p(x, y):
        return (round(cx + scale * x), round(base - scale * y))

    ink = "#090d1b" if lit else "#170e1b"
    edge = "#233043" if lit else "#3b1c29"
    warm = "#e75b34" if lit else "#873132"

    def building(x, w, h, spire):
        d.rectangle([p(x - w, h), p(x + w, 0)], ink)
        d.polygon([p(x - w - 2, h), p(x, h + spire), p(x + w + 2, h)], ink)
        d.line([p(x - w - 2, h), p(x, h + spire)], edge)
        if spire > 20:
            d.line([p(x, h + spire - 3), p(x, h + spire + 11)], ink)
            d.line([p(x - 3, h + spire + 7), p(x + 3, h + spire + 7)], ink)
        for j in [-1, 1]:
            d.line([p(x + j * w, h + 7), p(x + j * w, 0)], edge)
            d.polygon([p(x + j * w - 3, h - 1), p(x + j * w, h + 16), p(x + j * w + 3, h - 1)], ink)
        d.line([p(x - w, h - 3), p(x + w, h - 3)], edge)
        for u in range(-w + 4, w - 1, 4):
            d.line([p(x + u, h - 9), p(x + u, h - 19)], edge)
            if rng.random() > 0.24:
                d.line([p(x + u, h - 10), p(x + u, h - 17)], warm)
        for y in range(9, h - 25, 21):
            for u in range(-w + 4, w, 5):
                d.line([p(x + u, y), p(x + u, y + 10)], edge)
                if rng.random() < 0.23:
                    d.point(p(x + u, y + 7), warm)

    building(0, 10, 110, 46)
    for j in (-1, 1):
        for x, w, h, s in [(70, 9, 25, 21), (50, 13, 37, 22), (41, 6, 57, 36), (28, 10, 78, 46)]:
            building(x * j, w, h, s)
    building(0, 21, 58, 33)
    d.line([p(-22, 57), p(0, 89), p(22, 57)], edge)
    for r, fill in [(14, edge), (12, ink), (10, warm), (8, ink), (6, warm)]:
        d.ellipse([p(-r, 50 + r), p(r, 50 - r)], fill)
    for j in range(12):
        a = j * pi / 6
        d.line([p(0, 50), p(11 * cos(a), 50 + 11 * sin(a))], ink)
    d.polygon([p(-8, 0), p(-7, 22), p(0, 32), p(7, 22), p(8, 0)], edge)
    d.polygon([p(-6, 0), p(-5, 21), p(0, 29), p(5, 21), p(6, 0)], "#060712")
    for side in (-1, 1):
        for i in range(6):
            x = side * (20 + i * 12)
            h = 45 - 5 * i
            d.line([p(x, h), p(x + 8 * side, h - 13), p(x + 8 * side, 0)], ink, width=3)
            d.line([p(x + 8 * side, h - 13), p(x + 8 * side, h + 1)], ink)


def coast(dawn):
    x, y = grid(512, 256)
    mx, my, r = (270, 109, 75) if dawn else (200, 79, 53)
    rr = np.hypot(x - mx, y - my)
    a = grad(y / 185, "231227 87323b f16d45 f8ae75" if dawn else "060a18 1b2b41 465969 628683")
    cloud = (
        noise(512, 256, 12, 9) * 0.44 + noise(512, 256, 29, 22) * 0.28 + noise(512, 256, 79, 51) * 0.13
    )
    a += np.exp(-(rr[..., None] ** 2) / 14000) * color("ff7839" if dawn else "6c7875")
    stars = rng.random(x.shape) > 0.995
    a[stars] += color("736156")
    moon = grad(rr / r, "fffad0 f8caa2 e58c6f" if dawn else "fffbdc f3edd8 ded3af")
    moon += noise(512, 256, 99, 53)[..., None] * 7 + noise(512, 256, 28, 19)[..., None] * 10
    a = a * (1 - sat(r - rr)[..., None]) + moon * sat(r - rr)[..., None]
    if dawn:
        a[rr < r - 3] = grad(y[rr < r - 3] / 170, "180f20 2a1823 87342b")
    a *= 1 - 0.79 * sat(0.18 + cloud + noise(512, 256, 11, 33) * 0.24)[..., None]
    a += noise(512, 256, 6, 46)[..., None] * 5
    img, d = canvas(a)
    for i in range(3):
        base = 144 + 13 * i
        pal = ["#71313b", "#3f192c", "#251521"] if dawn else ["#384859", "#233346", "#101725"]
        ridge = noise(512, 1, 23, 1)[0] * 14 + noise(512, 1, 126, 1)[0] * 4
        for j in range(512):
            h = int(base + ridge[j])
            d.line([(j, h), (j, 190)], pal[i])
            if j % 2 == 0:
                s = int(rng.integers(3, 18))
                d.polygon([(j - 2, h + 2), (j, h - s), (j + 2, h + 2)], pal[i])
    cathedral(d, 215 if dawn else 285, 181, 0.86 if dawn else 1, not dawn)
    a = np.array(img, float)
    for xc in [285, 257, 313] if not dawn else [215]:
        a += np.exp(-((x - xc) ** 2 + (y - 131) ** 2)[..., None] / 219) * [68, 12, 4]
    fog = sat(np.exp(-(((y - 168) / 20) ** 2)) * (0.48 + noise(512, 256, 13, 25) * 0.17))
    a = a * (1 - fog[..., None]) + fog[..., None] * color("f79263" if dawn else "89b8bb")
    for j in range(182, 256):
        k = j - 182
        shift = (np.sin(x[j] * 0.067 + j * 16.9) * k * 0.13).astype(int) + rng.integers(-3, 4)
        a[j] = a[max(0, 181 - int(k * 2.07)), (np.arange(512) + shift) % 512] * rng.uniform(0.36, 0.87)
    a *= np.maximum(0.3, 1 - ((x - 256) / 293) ** 2)[..., None]
    bg(3 if dawn else 0, a)


def chapel():
    x, y = grid(512, 256)
    a = grad(y / 223, "050612 201b29 645054")
    a *= 0.86 + noise(512, 256, 33, 23)[..., None] * 0.24
    im, d = canvas(a)
    for j in range(-5, 6):
        u = 256 + j * 45
        for s in (-1, 1):
            d.polygon([(u, 51), (u + 20 * s, 106), (u + 20 * s, 192), (u, 192)], "#481d2a")
            d.line([(u, 51), (u + 20 * s, 106), (u + 20 * s, 192)], "#9c6043", 3)
            for k in range(3):
                xc = u + s * (4 + 6 * k)
                d.line([(xc, 68 + 16 * k), (xc, 186)], "#130e1d", 3)
                for q in range(7):
                    h = 104 + 11 * q
                    d.polygon(
                        [(xc, h), (xc + 2, h + 4), (xc, h + 9), (xc - 2, h + 4)],
                        rng.choice(["#cd4036", "#ee6d33", "#742440", "#632032", "#eca469"]),
                    )
        d.rectangle((u - 25, 0, u - 21, 194), "#100d18")
        d.line((u - 20, 0, u - 20, 194), "#6e3931")
    for i in range(0, 512, 64):
        d.line([(i, 0), (256 + (i - 256) * 0.55, 70)], "#080510", 10)
        d.line([(i, 0), (256 + (i - 256) * 0.55, 70)], "#69473b", 1)
    d.rectangle((181, 0, 331, 195), "#0b0914")
    for c in (186, 194, 318, 326):
        d.line([c, 0, c, 195], "#442732", 4)
        d.line([c + 1, 0, c + 1, 195], "#987258")
    u, v = x - 256, y - 87
    r = np.hypot(u, v)
    theta = np.arctan2(u, v)
    glass = grad(
        0.42
        + np.sin(r * 0.48 + np.cos(16 * theta) * 2.4) * 0.27
        + np.sin(8 * theta) * 0.18
        + noise(512, 256, 121, 62) * 0.19,
        "421227 b72835 ff5339 fca54b fff7bd",
    )
    for i in (24, 44, 62):
        for k in range(16 if i > 24 else 8):
            ang = k * tau / (16 if i > 24 else 8)
            rho = np.hypot(u - i * sin(ang), v - i * cos(ang))
            glass[abs(rho - 10) < 1.65] = [35, 13, 21]
            glass[abs(rho - 8) < 0.5] = [255, 175, 64]
    glass[(abs(np.sin(8 * theta)) < 0.14) | (np.abs(r - 31) < 1.5) | (abs(r - 54) < 2)] = [25, 11, 20]
    glass[(r > 59) & (r < 63)] = [26, 15, 25]
    glass[(r > 63) & (r < 65)] = [174, 95, 58]
    glass[abs(r - 16) < 2.0] = [40, 16, 14]
    glass[r < 12] = [255, 238, 134]
    a = np.array(im, float)
    a[r <= 66] = glass[r <= 66]
    a += gaussian_filter(np.maximum(0, a - 105), (4, 4, 0)) * 0.94
    a += np.exp(-(r[..., None] ** 2) / 3300) * [57, 8, 3]
    a[y > 182] = [25, 14, 24]
    for j in range(183, 256):
        a[j] = a[182 - (j - 182) * 2] * 0.32
    im, d = canvas(a)
    for i in range(5):
        w = 42 + i * 14
        d.rectangle([256 - w, 159 + i * 7, 256 + w, 166 + i * 7], "#120e18")
        d.line([256 - w, 159 + i * 7, 256 + w, 159 + i * 7], "#8d4b37")
    for x0 in range(0, 512, 7):
        if 223 < x0 < 289:
            continue
        y0 = int(rng.integers(151, 185))
        d.line((x0, y0, x0, 189), "#15101a", 3)
        d.point((x0, y0 - 1), "#fff2a5")
    bg(1, np.array(im, float))


tau = 2 * pi


def witness():
    x, y = grid(512, 256)
    u = x - 256
    v = y - 123
    r = np.hypot(u, v)
    q = np.arctan2(u, v)
    bits = noise(512, 256, 41, 42)
    a = grad(
        0.38 + bits * 0.13 + np.sin(q * 23 + r * 0.07) * 0.14 + (r - 120) * 0.002,
        "090216 431026 983339 f57848",
    )
    wave = 0
    for j in (15, 29, 43, 50, 69, 107, 119, 202, 310):
        wave += np.sin(q * j + r * 0.114 + np.cos(q * 11 + r * 0.022) * 2.65)
    eye = grad((r - 24) / 53 + wave * 0.046, "210616 862529 e84320 ff9331 ffde77 73141f")
    eye += np.clip(wave[..., None] * 16, -49, 65)
    eye[(r < 30 + np.sin(q * 7) * 0.5)] = [5, 4, 13]
    eye[abs(r - 31) < 1] = [228, 43, 19]
    eye[abs(r - 76) < 2.5] = [39, 12, 21]
    a[r < 78] = eye[r < 78]
    for i in range(40):
        j = rng.uniform(-pi, pi)
        for t in range(82, 177):
            j += rng.uniform(-0.014, 0.014)
            ix, iy = int(256 + t * cos(j)), int(123 + t * sin(j))
            if iy >= 0 and iy < 256:
                a[iy, ix] *= 0.42
    a += np.exp(-((u + 37) ** 2 + (v + 41) ** 2)[..., None] / 119) * [164, 101, 74]
    a[np.hypot(u + 37, v + 41) < 6] = [255, 247, 215]
    a[np.hypot(u + 19, v + 38) < 3] = [255, 247, 215]
    bg(2, a)


def mask():
    # Rounded forehead, cheekbones, sockets, split jaw and a weathered gold leaf seal.
    x, y = grid(176, 195)
    u = x - 87.5
    v = y - 86
    q = abs(u)
    skin = 42 + 160 * sat(1 - (u / 83) ** 2 - ((y - 71) / 126) ** 2) ** 0.52
    skin += 35 * np.exp(-((q - 46) ** 2 / 128 + (y - 98) ** 2 / 160))
    skin -= 21 * noise(176, 195, 17, 24) + noise(176, 195, 64, 61) * 10
    skin += -u * 0.42
    cracks = Image.new("L", (176, 195))
    d = ImageDraw.Draw(cracks)
    for i in range(14):
        a = rng.uniform(0, pi * 2)
        p = (88 + 82 * cos(a), 86 + 90 * sin(a))
        for _ in range(int(rng.integers(7, 16))):
            t = a + rng.uniform(-1, 1)
            b = (p[0] - cos(t) * 6, p[1] - sin(t) * 7)
            d.line([p, b], 110)
            if rng.random() > 0.63:
                d.line([b, (b[0] + rng.uniform(-7, 7), b[1] + rng.uniform(-10, 10))], 66)
            p = b
    skin -= np.array(cracks)
    nose = np.exp(-((u / 8) ** 2) - ((v - 3) / 28) ** 2)
    skin += nose * 56
    skin -= np.exp(-(((q - 10) / 5) ** 2) - ((v - 7) / 16) ** 2) * 34
    eye = np.hypot((q - 33) * 0.78, v + 11 + (q - 33) * 0.17)
    skin -= 147 * sat((27 - eye) / 12)
    skin += np.exp(-(((eye - 25) / 3) ** 2)) * 65
    skin -= np.exp(-(((q - 27) / 8) ** 2) - ((v - 38) / 22) ** 2) * 132
    skin += 46 * np.exp(-(((q - 14) / 12) ** 2) - ((v - 39) / 5) ** 2)
    skin *= 0.8 + 0.21 * sat((y - 10) / 62)
    a = grad(skin / 254, "150c16 392830 6b4d42 c8a879 ebd499 fff6dc")
    edges = np.interp(
        y, [0, 20, 55, 85, 105, 122, 137, 160, 176, 191], [23, 64, 78, 72, 69, 58, 42, 36, 28, 10]
    )
    outline = (q < edges) & (y < 191)
    a[eye < 16 + np.cos(q * 0.17)] = [7, 4, 12]
    a[(q < 2 + (v - 13) * 0.59) & (v > 8) & (v < 32 + 0.32 * q)] = [28, 13, 18]
    for i in range(9):
        t = 17 + 4 * i
        a[
            (abs(q - t - np.sin(y * 0.12 + i * 4) * 2) < (1 + i % 3) * 0.47)
            & (v > -1)
            & (v < 15 + (i * 73) % 52)
        ] = [44, 6, 13]
    # Gnashing grin carved into the porcelain.
    dy = y - (149 - 0.014 * q * q)
    a[(abs(dy) < 8 + q * 0.11) & (q < 42)] = [16, 8, 13]
    for i in range(7):
        t = 3 + 6 * i
        x0 = abs(q - t)
        for side in [-1, 1]:
            tooth = (
                (x0 < 2.8)
                & (q < 41)
                & (dy * side < 8 + t * 0.09)
                & (dy * side > abs(x0 * 0.82) + 1 - (i % 3) * 1.7)
            )
            a[tooth] = grad((6 - x0[tooth] - 0.22 * abs(dy[tooth])) / 6, "291319 866240 e9d697")
    im, d = canvas(a)
    for s in (-1, 1):
        for i in range(3):
            d.line(
                [(88 + s * 11, 6 + i * 3), (88 + s * 28, 37 + i * 2), (88 + s * 60, 20 + i * 3)],
                "#6e4d2f",
                2,
            )
            d.line(
                [(88 + s * 11, 5 + i * 3), (88 + s * 28, 36 + i * 2), (88 + s * 60, 19 + i * 3)],
                "#e7c46d",
            )
    d.polygon([(88, 5), (98, 34), (88, 52), (78, 34)], "#64411e")
    d.polygon([(88, 9), (95, 34), (88, 48), (81, 34)], "#e0a947")
    d.polygon([(88, 15), (92, 35), (88, 42), (84, 35)], "#8c1114")
    tex("ivory", np.asarray(im), outline)


def objects():
    x, y = grid(152, 192)
    p = (x - 76) * 123 / (61 + y * 0.38)
    shade = (
        0.31
        + 0.2 * np.sin(p * 0.34)
        + 0.13 * np.cos(p * 0.61)
        + 0.09 * np.cos(p * 0.12)
        - 0.24 * y / 192
    )
    a = grad(shade, "060612 170e1b 2b1724 5d1a24 9c2630")
    detail = abs(abs(p) - 21)
    a[detail < 3] = [126, 74, 39]
    a[detail < 1.1] = [255, 182, 90]
    a[(abs(abs(p) - 28) < 2.4) & (np.sin(y * 0.47) > 0)] = [235, 183, 104]
    a[(abs(p) < 17) & (abs(y - 90 - abs(p)) % 25 < 2)] = [74, 32, 24]
    a += noise(152, 192, 28, 44)[..., None] * 4
    tex(
        "robes",
        a,
        (abs(x - 76) < 48 + y * 0.16 + 7 * np.sin(y * 0.11)) & (y < 177 + 9 * np.sin(x * 0.31)),
    )
    x, y = grid(112, 224)
    base = noise(112, 224, 32, 42) * 6 + noise(112, 224, 7, 17) * 7
    r = np.hypot(1.7 * (x - 146), y - 119)
    k = 12 + 18 * (np.cos(x * 0.62) + 1) + base
    k -= np.where(y % 32 < 1, 22, 0)
    a = grad(k / 130, "080810 282434 6a4e40 b29878")
    a += np.exp(-((abs(x - 31) / 3) ** 2))[..., None] * [98, 54, 15]
    mask = (x < 36) | ((r > 199) & (y < 116))
    for yy in (91, 97, 104, 201, 205, 214):
        a[abs(y - yy) < 3] = [25, 16, 24]
        a[abs(y - yy) < 1] = [170, 111, 61]
        mask |= (abs(y - yy) < 3) & (x < 42)
    for t in (203, 209, 223, 232):
        a[(abs(r - t) < 1.6) & (y < 101)] = [147, 97, 46]
    a[((y % 12) < 2) & (abs(x - 12) < 4)] = [193, 145, 71]
    tex("gothic", a, mask)
    x, y = grid(64, 64)
    r = np.hypot(x - 32, y - 32)
    tile = grad((noise(64, 64, 9, 14) * 9 + 43) / 96, "0b0e18 312930 715046")
    tile += np.sin(x[..., None] * 0.35 + noise(64, 64, 6, 6)[..., None]) * 6
    tile[((x < 2) | (y < 2) | (y >= 62) | (x >= 62))] = [11, 9, 16]
    tile[(abs(r - 22) < 0.78) | (abs(x - 32) + abs(y - 32) == 29)] = [126, 84, 48]
    tile[(x < 6) | (x >= 58)] = [18, 15, 22]
    tile[(x == 6) | (x == 57)] = [194, 129, 61]
    tex("floor_tile", tile)
    x, y = grid(48, 64)
    r = np.sqrt((x - 24) ** 2 + (0.54 * (y - 29)) ** 2)
    a = grad(r / 22, "fffdbb ffb431 e34916 74211c 230d19")
    tex("glow", a, r < 19)
    x, y = grid(128, 128)
    q = np.hypot(x - 64, y - 64)
    a = grad(q / 64, "120713 190811 4e1320 d24428")
    tex("pupil", a, q < 63)
    im = Image.new("RGBA", (96, 132))
    d = ImageDraw.Draw(im)
    d.polygon(
        [
            (0, 131),
            (13, 78),
            (29, 64),
            (26, 39),
            (38, 10),
            (50, 1),
            (63, 13),
            (72, 49),
            (68, 67),
            (87, 84),
            (95, 131),
        ],
        "#0b0a16",
    )
    d.line([(5, 131), (20, 82), (34, 64), (28, 40), (40, 10), (51, 3), (64, 16), (73, 54)], "#665057", 2)
    d.line([(20, 88), (48, 98), (77, 83)], "#bd7c44", 2)
    d.polygon([(29, 49), (48, 14), (68, 49), (62, 65), (49, 80), (34, 69)], "#04030a")
    for i in range(4):
        d.arc([11 - i * 2, 33 + i * 9, 83 + i * 2, 102 + i * 7], 35, 142, fill="#403041", width=2)
    d.line([(48, 98), (48, 120)], "#f6c780", 2)
    d.line([(41, 108), (55, 108)], "#f6c780", 2)
    tex("choir", im)
    # Short, distressed intertitles. All typography is part of the Saturn display.
    for i, s in enumerate(["THE BELLS FELL SILENT", "THE CHOIR DID NOT", "DO NOT ANSWER"]):
        a = np.zeros((20, 232, 3))
        w = min(225, len(s) * 10)
        a[2:16, 116 - w // 2 : 116 - w // 2 + w] = lettering(s, w, 14, "C059-Roman", 26)[
            ..., None
        ] * color("ecdab5")
        tex("verse" + str(i), a, maximum_filter(a.max(-1) > 62, 3))


def build():
    title("VESPERS", "T H E   D R O W N E D   C H O I R", "fff9d7 cda881 f9e8ca af362c", False)
    coast(False)
    chapel()
    witness()
    coast(True)
    mask()
    objects()
