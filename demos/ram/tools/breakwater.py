"""Procedural backplates and VDP1 materials for the coastal express."""

import numpy as np
from art import bg, canvas, color, grad, grid, lettering, noise, rng, sat, tex, title
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter


def port():
    x, y = grid(512, 256)
    r = np.hypot(x - 298, y - 99)
    clouds = noise(512, 256, 6, 55) + noise(512, 256, 24, 93) * 0.35
    a = grad(y / 147, "083760 267e9e 60c7ce fde6ac f78661")
    a += sat((clouds - 0.16) * 1.8)[..., None] * [45, 29, 18]
    a += np.exp(-r[..., None] / 72) * [164, 78, 18]
    a += sat(31 - r)[..., None] * [93, 141, 151]
    # A receding series of headlands and towers below the rail viaduct.
    for j in range(3):
        hills = noise(512, 1, 14 + j * 8, 1) * 4 + np.abs(np.arange(512) - 298) * 0.052
        a[y > 127 + 7 * j - hills] = grad(
            r / 220, ["ffc580 7aa4b0", "ee9570 436785", "cb7263 294761"][j]
        )[y > 127 + 7 * j - hills]
    im, d = canvas(a)
    for j in range(92):
        i = int(rng.integers(-5, 512))
        if 211 < i < 363:
            continue
        h = int(
            rng.integers(9, 29) + (max(0, 1 - abs(i - 145) / 78) ** 2) * 53 + max(0, 32 - abs(i - 423))
        )
        w = int(rng.integers(5, 16))
        b = 151 - h
        d.rectangle((i, b, i + w, 151), "#25374c")
        d.rectangle((i + w - 3, b, i + w, 151), "#bd7861")
        d.line((i, b, i + w, b), "#ffbb73")
        if j % 3 == 0:
            d.line((i + 3, b - 10, i + 3, b), "#594657")
            d.rectangle((i + 1, b - 4, i + w - 2, b), "#324858")
        for v in range(b + 3, 149, 4):
            d.line((i + 1, v, i + w - 5, v), "#4b7890" if rng.random() < 0.86 else "#ffd58e")
    for i in (66, 117, 152, 446):
        b = 55 + (i % 4) * 9
        for w, h in ((10, b + 22), (7, b + 12), (5, b + 4), (2, b - 3)):
            d.rectangle((i - w, h, i + w, 151), "#0f3147")
            d.rectangle((i + w // 2, h, i + w, h + 99), "#df9466")
            d.line((i - w, h, i + w, h), "#ffdc9e")
        d.line((i, b - 25, i, b), "#374667")
        for dx in range(-7, 1, 2):
            d.line((i + dx, b + 25, i + dx, 151), "#6798aa")
    d.line((0, 148, 511, 148), "#ffbb77", 2)
    a = np.asarray(im).astype(float)
    f = noise(512, 106, 70, 106)
    xx = (x[150:] + f * 3).astype(int) % 512
    yy = np.clip((149 - (y[150:] - 150) * 1.18 + f * 7).astype(int), 0, 149)
    a[150:] = a[yy, xx] * 0.35 + grad((y[150:] - 150) / 95, "20858c 142f4a 030829")
    a[150:] += (
        np.exp(-(((x[150:] - 298 + f * 8) / 33) ** 2))[..., None]
        * sat((f + 0.15) * 4)[..., None]
        * [256, 169, 55]
    )
    a[150:] += f[..., None] * 12
    im, d = canvas(a)
    for i in (86, 386):
        d.polygon([(i - 11, 209), (i - 4, 56), (i + 4, 56), (i + 10, 209)], "#0c2435")
        d.line((i + 4, 55, i + 10, 209), "#cc845e", 2)
        d.rectangle((i - 2, 53, i + 2, 55), "#ff5d23")
        for n in range(9):
            for s in (-1, 1):
                d.line((i, 58 + n * 5, i + s * (150 - 14 * n), 169), "#404252")
    d.rectangle((0, 169, 511, 173), "#091624")
    d.line((0, 169, 511, 169), "#ffca8a")
    return np.array(im)


def terminal(outside):
    x, y = grid(512, 256)
    u = x % 128
    r = np.hypot(u - 64, np.minimum(y - 87, 0))
    a = outside[(y * 0.74 + 20).astype(int), x.astype(int)] * 0.74 + [15, 28, 33]
    a += np.exp(-(((u - 32 - y * 0.38) % 128) ** 2) / 65)[..., None] * [55, 65, 80]
    a[r > 55] = grad(y / 238, "0a1b25 256278 203043 061b29")[r > 55]
    for w, c in [
        (64, "b78953"),
        (63, "493d32"),
        (59, "113243"),
        (57, "edae62"),
        (55, "916b55"),
        (53, "17354a"),
        (50, "ffda9a"),
    ]:
        a[abs(r - w) < 0.76] = color(c)
    im, d = canvas(a)
    for i in range(0, 512, 128):
        for a0 in np.linspace(0, np.pi, 13):
            d.line((i + 64, 87, i + 64 - 53 * np.cos(a0), 87 - 53 * np.sin(a0)), "#243341", 2)
        for j in range(14, 118, 17):
            d.line((i + j, 87, i + j, 167), "#1e323e", 2)
        for j in (87, 92, 140, 166, 171):
            d.line((i + 9, j, i + 119, j), "#142233", 3)
            d.line((i + 9, j - 2, i + 119, j - 2), "#ffda86")
        for k in [8, 10, 24, 28]:
            d.arc((i + 64 - k, 87 - k, i + 64 + k, 87 + k), 180, 360, "#192937", 2)
        for w, c in [(10, "122a35"), (8, "bf8856"), (6, "2c4550"), (3, "21303a"), (1, "f9da92")]:
            d.rectangle((i - w, 68, i + w, 188), "#" + c)
        for j in range(13, 66, 4):
            d.line((i - j // 3, j, i + j // 3, j), "#9e7254")
        d.rectangle((i, 178, i + 127, 255), "#0b1827")
    for yy, col in [
        (10, "07121c"),
        (13, "7d6052"),
        (17, "102438"),
        (19, "d9ab69"),
        (177, "c88847"),
        (183, "405b64"),
        (189, "ed9652"),
    ]:
        d.line((0, yy, 511, yy), "#" + col, 2)
    a = np.asarray(im).astype(float)
    a += (
        sat(np.cos((x - y * 0.64) * np.pi / 64) * 0.78)[..., None]
        * np.exp(-abs(y - 95)[..., None] / 81)
        * [45, 70, 79]
    )
    return a


def stone(x, y):
    n = np.zeros_like(x)
    for f in range(1, 6):
        n += np.sin((x * 0.091 + y * 0.049 + n * 1.74) * f + np.sin(y * f * 0.23) + f * 0.45) / f
    return n * 0.22 + np.exp(-abs(n - 0.64) * 18) + np.exp(-abs(n + 0.9) * 18) * 0.56


def floor():
    x, y = grid(512, 256)
    X = (x % 256) - 128
    Y = y - 128
    r = np.hypot(X, Y)
    ang = np.arctan2(Y, X)
    a = grad(
        0.41
        + 0.16 * np.cos(x * 0.049)
        + 0.085 * stone(x, y)
        + 0.15 * (np.floor(x / 64) + np.floor(y / 64)) % 0.3,
        "071020 173447 2f515e",
    )
    a[(x % 64 < 1) | (y % 64 < 1)] = color("0b1825")
    a[np.minimum(x % 256, 256 - x % 256) < 2] = color("c07c38")
    a[(abs(Y) > 118) & (abs(Y) < 125)] = color("8e603a")
    a[(abs(Y) > 119) & (abs(Y) < 124)] = color("0d2837")
    a[(abs(r - 101) < 2) | (abs(r - 95) < 0.9) | (abs(r - 29) < 1)] = color("bf985a")
    a[(abs(r - 90) < 1.3) & (np.sin(ang * 48) > 0)] = color("b8824a")
    a[r < (1 / (1 + abs(np.sin(ang * 4)) * 3)) * 89] = color("996a49")
    a[r < (1 / (1 + abs(np.sin(ang * 4)) * 3)) * 78] = color("e9b476")
    a[r < 19] = color("193744")
    # Pools of raking sunlight, fragmented by the mullions.
    n = np.sin(x * 1.2 + y * 1.9) * 1.2
    p = (x + y * 0.32 + n) % 128
    f = sat((50 - abs(p - 63)) / 12) * sat((abs(p % 20 - 10) - 1) / 5) * sat((93 - abs(Y)) / 56)
    return a * 0.77 + f[..., None] * [39, 63, 74]


def pillar():
    x, y = grid(64, 224)
    w = abs(x - 31.5)
    v = np.minimum(y, 223 - y)
    c = stone(x, y)
    a = grad(0.32 + 0.11 * np.cos(x * 0.31) + 0.16 * c, "07101b 0d2733 265465 859293")
    a += np.exp(-(((x - 10) / 5) ** 2))[..., None] * [39, 39, 27]
    a[w > 27] *= 0.45
    m = (
        (w > 22) & (w < 25)
        | (v < 2)
        | (abs(v - 8) < 3)
        | (abs(v - 22) < 2)
        | (abs(v - 26) < 0.8)
        | (abs(v - 12) < 1)
    )
    m |= ((abs(w + v * 0.32 - 29) < 0.9) | (abs(w + v * 0.32 - 33) < 0.9)) & (v > 27) & (v < 95)
    m |= (abs(w - 15) < 1) & (v > 27)
    g = grad(0.45 + 0.36 * np.sin(x * 0.39) + 0.1 * np.cos(y * 0.66), "502d27 d58c41 ffdea1")
    a[m] = g[m]
    a[(w < 2) & (v > 50)] = color("c98a49")
    a[(w < 0.6) & (v > 50)] = color("fffde9")
    a = gaussian_filter(a, (0.49, 0.64, 0))
    tex("marble", a)
    im, d = canvas(a)
    for n in range(14):
        i, j = (int(rng.integers(2, 62)), int(rng.integers(102, 167)))
        for k in range(5):
            x1, y1 = i, j
            for l in range(5):
                x2 = x1 + int(rng.integers(-5, 6))
                y2 = y1 + int(rng.integers(-7, 7))
                d.line((x1, y1, x2, y2), "#151918")
                d.line((x1 + 1, y1, x2 + 1, y2), "#b7b8a2")
                x1, y1 = x2, y2
        d.ellipse((i - 3, j - 3, i + 3, j + 3), "#e8d7af")
        d.ellipse((i - 3, j - 4, i + 2, j + 1), "#0c1821")
    tex("chipped", im)
    plate = np.zeros((42, 112, 3)) + color("101c23")
    plate[1:-1, 1:-1] = color("eabc7b")
    plate[2:-2, 2:-2] = color("162433")
    plate[6:36, 6:38] = lettering("07", 32, 30, "NimbusSans-Bold")[..., None] * color("ffeac8")
    plate[8:16, 44:104] = lettering("EXPRESS", 60, 8, "NimbusSans-Bold")[..., None] * color("ffc25a")
    plate[19, 44:104] = color("b57539")
    plate[23:34, 44:104] = lettering("18  40", 60, 11, "NimbusSans-Bold")[..., None] * color("e2f1e8")
    tex("signage", plate)
    dial = Image.new("RGBA", (64, 64))
    d = ImageDraw.Draw(dial)
    for j, c in [(0, "1c2d34"), (2, "c28c51"), (3, "ffe299"), (5, "112031"), (7, "f2dba3")]:
        d.ellipse((j, j, 63 - j, 63 - j), "#" + c)
    for a0 in np.arange(60) * np.pi / 30:
        short = round(a0 * 30 / np.pi) % 5
        d.line(
            [(32 + np.cos(a0) * r, 32 + np.sin(a0) * r) for r in ((22, 24) if short else (18, 24))],
            "#122130",
            1 if short else 2,
        )
    d.line([(25, 47), (32, 32), (13, 44)], "#233646", 3)
    d.line([(32, 32), (42, 13)], "#dc2409")
    tex("dial", dial)


def props():
    x, y = grid(304, 42)
    a = grad(y / 41, "e8feff 97d5db 274859 112330 375265 f4e5c6 d5b692 d12821 781119 242432 030812")
    a[(y > 8) & (y < 19) & (x % 26 < 24)] = grad(y / 32, "fffaba ffc159 ff5a2f")[
        (y > 8) & (y < 19) & (x % 26 < 24)
    ]
    a[(x % 116 < 13) & (y > 4) & (y < 33)] *= 0.58
    a[(y == 5) | (y == 26)] = color("fffecb")
    a[(x > 246) & (y < 21)] = color("162c38")
    a[(x > 278) & (y > 21) & (y < 24)] = color("fff9b5")
    a[20:29, 202:244] = lettering("AERO", 42, 9, "NimbusSans-BoldItalic")[..., None] * color(
        "bd1e15"
    ) + [29, 36, 49]
    tex("train", a, x < 265 + 35 * sat(y / 25) ** 2)
    for enemy in range(2):
        # Rounded helmets with a wrap-around visor and ceramic jaw guard.
        x, y = grid(64, 64)
        u = (x - 31.5) / 31
        v = (y - 31.5) / 31
        r = u * u + v * v
        a = grad(
            0.67 - 0.35 * u - 0.37 * v - r * 0.31,
            "080f20 192e46 24649a 81c8ea" if not enemy else "292c34 686a70 b8bdb9 f2ede0",
        )
        a[r > 0.89] *= 0.58
        a[(abs(u + 0.12) < 0.091) & (v < -0.15)] = color("ef5724" if not enemy else "2a313b")
        a[(v > 0.41) & (abs(u) < 0.49)] *= 0.37
        a[(abs(v - 0.5 - 0.19 * u) < 0.039) & (abs(u) < 0.53)] = color("7f9aa1")
        for i in range(3):
            a[(abs(u - 0.17 * i + 0.13) < 0.043) & (v > 0.61) & (v < 0.8)] = color("090e19")
        v0 = v - u**2 * 0.16
        a[(abs(v0 + 0.073) < 0.43) & (abs(u) < 0.92)] = color("05081a")
        mask = (abs(v0 + 0.101) < (0.075 if enemy else 0.315 - 0.15 * u * u)) & (abs(u) < 0.854)
        visor = grad(
            (v0 + 0.4) * 1.6,
            "ca190c fff1bd ff2c0e" if enemy else "86221a ff941a fff6a4 ffbc32 9e2715 452521 e55d1a",
        )
        a[mask] = (visor * (1 - u**2 * 0.44)[..., None])[mask]
        a[mask & (abs(u + v * 0.43 + 0.52) < 0.048)] = color("fff6d5")
        a[abs(r - 0.91) < 0.04] += 22
        name = "sentry" if enemy else "visor"
        tex(name, a, (r < 1) & (v < 0.94))
        # Swept cheek plate and comms gear in the profile views.
        dome = grad(
            0.53 - 0.36 * u - 0.38 * v - r * 0.24,
            "020919 182538 255890 68aada" if not enemy else "242431 565563 a8a594 e9e7d9",
        )
        dome[abs(v + 0.69 + 0.21 * u) < 0.055] = color("de3425" if not enemy else "101323")
        dome[abs(v - 0.37 - u * 0.28) < 0.048] = color("b57535" if not enemy else "1a202c")
        side = np.where((u - v * 0.23 < -0.09)[..., None], dome, a)
        radio = np.hypot(u + 0.25, v - 0.05)
        for size, c in [
            (0.38, "080f17"),
            (0.30, "697b8a"),
            (0.25, "263249"),
            (0.16, "0d1b2f"),
            (0.11, "ffab39" if not enemy else "fb2309"),
        ]:
            side[radio < size] = color(c)
        tex(name + "side", side, (r < 1) & (v < 0.94))
        tex(name + "back", dome, (r < 1) & (v < 0.94))
        x, y = grid(32, 56)
        metal = grad(
            x / 31,
            "050919 10233e 215b91 3c91d3 12416f 0f1632"
            if not enemy
            else "21212e 58606c bcbfbf fffff2 868484 282733",
        )
        metal[(y + x * 0.3 > 44) | (y + x * 0.3 < 17)] *= 0.48
        metal[(abs(y + x * 0.3 - 43) < 1.1)] = color("e6964c" if not enemy else "201926")
        metal[(y % 7 < 1) & (y < 11)] *= 0.59
        metal[(y > 26) & (y < 28) & (x > 8) & (x < 23)] = color("c8daeb")
        tex(
            "bonewhite" if enemy else "denim",
            metal,
            abs(x - 15.5) < 16 - np.maximum(0, abs(y - 28) - 19) * 0.65,
        )
        x, y = grid(48, 80)
        n = abs(x - 23)
        plate = grad(
            sat(0.99 - n / 24 + 0.1 * np.sin(y * 0.2)),
            "172533 7c858d faf1d4" if enemy else "090e1a 174575 308cd0",
        )
        plate[(abs(y - 22 - n * 0.35) < 3) | (y > 41) & (y % 12 < 4)] *= 0.34
        plate[(abs(y - 14 - n * 0.35) < 2) | (y == 37)] = color("211e24" if enemy else "ffe09e")
        plate[(n < 2) & (y < 42)] = color("ed4b2a")
        plate[(y > 65) & (y < 76)] = color("151d2a")
        plate[(n < 5) & (y > 66) & (y < 75)] = color("efae5f")
        tex("armor" if enemy else "jacket", plate, n < 22 - sat((y - 24) / 31) * 6)
    x, y = grid(64, 20)
    a = grad(y / 19, "fff2b8 8ba1a9 62737e 303c44 132133 0d1018")
    a[(y < 3) & (x > 13) & (x < 54)] = color("192638")
    a[(y < 13) & (y > 4) & (x < 16) & ((x + y * 0.43) % 4 < 2)] *= 0.4
    a[(y == 9) & (x > 24) & (x < 58)] = color("fff7d9")
    a[(y > 15) & (x > 43) & (x < 59)] = color("ff8b26")
    a[x > 60] *= 0.38
    tex("slide", a, (y > 2) | (x < 8) | (x > 53))
    x, y = grid(40, 28)
    a = grad(y / 27, "060f24 2f4765 0d152b 17233c 030915")
    a[(y > 21) & (x % 4 < 2)] = color("606d80")
    a[(abs(y - 0.41 * x - 2) < 1.5) & (x < 26)] = color("db7523")
    a[(y == 21)] = color("95897d")
    a[(y > 10) & (y < 13) & (x > 25)] = color("c1dcdd")
    tex("boot", a, (y > np.maximum(0, 0.46 * x - 4)) & (np.hypot(np.maximum(0, x - 32), y - 17) < 11.8))
    x, y = grid(96, 96)
    r = np.hypot(x - 47.5, y - 47.5)
    angle = np.arctan2(y - 47.5, x - 47.5)
    m = (
        np.exp(-r / 11) * 1.47
        + 0.74 * np.exp(-abs(x - 48) / 1.7 - r / 34)
        + np.exp(-abs(y - 48) / 1.9 - r / 54)
    )
    m += np.exp(-r / 17) * np.maximum(0, np.cos(angle * 7)) ** 3
    tex("burst", grad(m, "840e09 f8650f ffed50 ffffff"), m > 0.21)
    m = (1 + noise(96, 96, 9, 9) * 0.38 + noise(96, 96, 38, 38) * 0.12) * sat(1 - r / 47)
    tex("cloudlet", grad(m, "4b5963 adac9b fff1d6"), m > 0.25)
    x, y = grid(120, 36)
    a = grad(y / 36, "1d1720 894419 dc8420 fff7af d7a940 b96926 3a1d12 150f14 ab6518")
    a += (rng.random(x.shape)[..., None] - 0.5) * 28
    a[(x > 7) & (x < 13)] *= 0.36
    a[x == 14] = color("ffe894")
    a[(x % 3 == 0) & (x < 5)] += 45
    a[(x > 44) & (x < 76) & (y > 12) & (y < 23)] *= 0.84
    tex("casing", a, np.hypot(np.maximum(0, abs(x - 60) - 53) * 2, y - 18) < 18)
    x, y = grid(40, 40)
    r = np.hypot(x - 20, y - 20)
    tex(
        "primer",
        grad(
            sat(0.54 + 0.17 * np.cos(r * 0.81) - 0.23 * np.cos(y * 0.14)), "251319 7c3f0d ebb84e fff8bf"
        ),
        r < 19.9,
    )
    for i, s in enumerate(("LAST TRAIN  /  PIER 07", "18 : 40")):
        mask = lettering(s, 184 if not i else 88, 13, "NimbusSans-BoldItalic", 17) > 0.3
        tex("message" + str(i), np.zeros((*mask.shape, 3)) + color("ffefbd"), mask)


def build():
    harbor = port()
    hall = terminal(harbor)
    bg(0, harbor)
    bg(1, gaussian_filter(hall, (0.47, 0.47, 0)) * 0.86 + [1, 6, 9])
    bg(2, floor())
    bg(3, gaussian_filter(hall, (2.3, 6.5, 0)))
    pillar()
    props()
    title("BREAKWATER", "T H E   L A S T   E X P R E S S", "fff4d7 f5f7e1 ffb346 ee3514", True)
