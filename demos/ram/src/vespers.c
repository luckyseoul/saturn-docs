#include "engine.h"
typedef struct {
    int x, y, z, vx, vy, vz;
} Fall;
static Fall drops[N];
static u32 rng = 0x736164;
static int dice(int n) {
    rng = rng * 1664525u + 1013904223u;
    return ((rng >> 16) * n) >> 16;
}
void stage_init(void) {}
void on_blank(void) {}

// Integrate the storm, falling embers and the updraft beneath the choir once.
// Only the cartridge holds the past positions, including their random walks.
void simulate(int t, Particle *out) {
    int s = t / CUT;
    int rain = s == 0 || s == 7;
    for (int i = 0; i < N; i++) {
        Fall *f = drops + i;
        if (t % 480 == 0 || f->y > 280 * 32 || f->y < 0 || f->z < 50 * 32 || f->z > 730 * 32 ||
            ab(f->x) > 365 * 32) {
            f->y = 32 * (t % 480 == 0 ? dice(271) + 1 : rain ? 270 : 1);
            f->x = (dice(615) - 307) * 32;
            f->z = 32 * (dice(620) + 76);
            f->vx = dice(38) - 19;
            f->vy = dice(26) + 8;
            f->vz = dice(30) - 15;
            if (rain) {
                f->vx = -64 - dice(39);
                f->vy = -155 - dice(214);
            }
        }
        if (!rain) {
            int dx = f->x >> 5, dz = (f->z >> 5) - 350;
            f->vx += (-(dx * 3 + dz * 9) >> 8) - (f->vx >> 4) + dice(9) - 4;
            f->vz += ((dx * 9 - dz * 3) >> 8) - (f->vz >> 4) + dice(9) - 4;
            f->vy = 14 + ((i * 47) & 31) + wave(t * 5 + i * 392, 13) + (s == 6 ? 46 : 0);
        }
        f->x += f->vx;
        f->y += f->vy;
        f->z += f->vz;
        out[i] = (Particle){
            f->x >> 5, f->y >> 5, f->z >> 5,
            (u16)(0x8000 | ((f->vy < 0 ? -f->vy : f->vx + 256) & 511) | ((i * 13 & 63) << 9))};
    }
}
static void rain(int t, int dawn) {
    for (int i = 0; i < N; i++) {
        int x = cloud[i].x + 160, y = cloud[i].y - 25;
        if (x <= -5 || x >= 324 || y < 2 || y > 222)
            continue;
        int h = 2 + ((cloud[i].effect & 511) >> 5);
        stroke(pt(x, y), pt(x - h / 3, y + h), dawn ? RGB(22, 10, 8) : RGB(8, 12, 14), 26);
    }
    for (int k = 0; k < 13; k++) {
        int x = ((t * (k % 2 + 1) + k * 157) & 511) - 34;
        int y = 35 + wave(k * 971 + t * 2, 16) + (k * 23 % 55);
        int h = wave(t * 19 + k * 13, 4), w = 5 + (k % 3);
        stroke(pt(x - w, y + h), pt(x, y), RGB(1, 1, 2), 65);
        stroke(pt(x, y), pt(x + w, y + h), RGB(1, 1, 2), 65);
        stroke(pt(x - w, y + h + 1), pt(x, y + 2), RGB(1, 1, 2), 65);
        stroke(pt(x, y + 2), pt(x + w, y + h + 1), RGB(1, 1, 2), 65);
    }
}
static void grave(int x, int y, int h, int col, int z) {
    int r = max(h / 16, 1);
    if (x + h / 3 < 0 || x - h / 3 >= 320)
        return;
    rect(x - r, y - h, x + r, y, col, z);
    rect(x - 4 * r, y - 3 * h / 4 - r, x + 4 * r, y - 3 * h / 4 + r, col, z);
    rect(x - 2 * r, y - h + 1, x + 2 * r, y - h + 2 * r, col, z);
    rect(x - 2 * r, y - 3 * r, x + 2 * r, y, col, z);
    rect(x - 4 * r, y - 2 * r, x + 4 * r, y, col, z);
    stroke(pt(x - r - 1, y - h), pt(x - r - 1, y - h / 3), RGB(6, 6, 7), z);
}
static void coast(int t, int dawn) {
    pan = (dawn ? 171 - mix(0, 126, ease(t, 480)) : 15 + mix(0, 154, ease(t, 480)));
    lift = 12 + wave(t * 2, 5);
    page = dawn ? 3 : 0;
    for (int i = 0; i < 16; i++) {
        int x = ((85 * i - 2 * pan) & 511) - 35;
        int h = 14 + (i * 23 % 33);
        grave(x, 224, h, RGB(2, 2, 4), 97);
    }
    for (int i = 0; i < 6; i++)
        grave(175 * i - 4 * pan, 236, 97 + (i * 19 % 38), RGB(1, 1, 2), 85);
    rain(t, dawn);
    if (!dawn) {
        int a = fade(t - 46, 370, 52);
        if (a > 0)
            caption(logo, 128 + ((4096 - a) >> 8), a);
        int b = min(ab(t - 165), ab(t - 382));
        if (b < 12)
            exposure += ((12 - b) * (12 - b)) >> 1;
    } else {
        if (t < 68)
            exposure = 146 - t * 2;
        if (t > 141 && t < 397)
            caption(verse2, 136, fade(t - 141, 256, 39));
    }
    if (t > 451 && !dawn)
        exposure -= 8 * (t - 451);
}
static void embers(int t, int dense) {
    for (int i = 0; i < N; i++) {
        Particle f = cloud[i];
        Screen p = view(vec(f.x, f.y, f.z));
        if (p.x < 0 || p.x > 320 || p.y < 9 || p.y > 213 || p.z < 50)
            continue;
        int a = wave(t * 7 + i * 37, 9) + 18;
        int h = dense ? 1 + ((f.effect >> 9) & 3) : 1;
        int col = dense ? RGB(a, 4 + (a >> 2), 2) : RGB(a, 3 * a / 4, a / 2);
        stroke(xy(p), pt(p.x + ((int)(f.effect & 511) - 256) / 45, p.y + h), col, p.z);
        if (i % 10 == 0)
            stroke(pt(p.x - 2, p.y), pt(p.x + 2, p.y), col, p.z);
    }
}
static void candle(int x, int y, int z, int t) {
    Screen a = view(vec(x, y, z));
    if (a.z < 95 || a.x < -25 || a.x > 345)
        return;
    int h = 5 + wave(x * 5 + t * 14 + z, 2);
    int w = max(1, radius(a.z, 3)), l = radius(a.z, 24);
    rect(a.x - w, a.y + w, a.x + w, a.y + l, RGB(25, 17, 10), a.z);
    stroke(pt(a.x + w, a.y + w), pt(a.x + w, a.y + l), RGB(10, 6, 4), a.z);
    int r = radius(a.z, 14 + h);
    card(glow, a.x - r, a.y - r, 2 * r, 2 * r, a.z - 1, HALF);
    stroke(pt(a.x, a.y + 1), pt(a.x + wave(x + t * 9, 1), a.y - max(2, r / 3)), RGB(31, 27, 14),
           a.z - 2);
}
static void nave(int t, int travel, int crowd) {
    page = 1;
    pan = 96 + wave(t, 12);
    lift = clamp(14 + wave(2 * t, 4), 0, 30);
    int scroll = travel % 126;
    for (int i = 0; i < 8; i++) {
        int z = 157 + i * 126 - scroll;
        for (int j = -3; j < 3; j++) {
            int x = j * 111;
            int v = clamp(18 - i * 2 + wave(13 * t + j * 108 + i * 67, 1), 6, 20);
            int shade = j == -1 || j == 0 ? RGB(v + 1, v - 3, v - 1) : RGB(v - 2, v - 3, v - 2);
            face(floor_tile, vec(x, 0, z + 126), vec(x + 111, 0, z + 126), vec(x + 111, 0, z),
                 vec(x, 0, z), 1510 - i, shade);
        }
    }
    // Tall arcades advancing out of the dark. The masonry crosses the ceiling.
    for (int i = 0; i < 4; i++) {
        int z = 169 + i * 208 - travel % 208;
        if (z < 81)
            continue;
        for (int s = -1; s <= 1; s += 2) {
            int x = s * 218;
            int g = clamp(20 - i * 2, 9, 20);
            face(gothic, vec(x, 337, z), vec(0, 337, z), vec(0, 0, z), vec(x, 0, z), 0,
                 RGB(g, g - 2, g));
            if (crowd) {
                int dx = s * (104 + wave(t * 2 + i * 128, 7)), dy = 66 + wave(t * 3 + i * 87, 5);
                Screen q = view(vec(dx, dy, z - 45));
                decal(choir, q, 86, 151, 0);
                if (t > 1190 && q.z > 44) {
                    int r = radius(q.z, 7);
                    for (int k = -1; k <= 1; k += 2)
                        rect(q.x + r * k, q.y - 2 * r, q.x + r * k + 1, q.y - 2 * r + 1, RGB(31, 6, 3),
                             q.z - 1);
                }
            }
            for (int j = 0; j < 3; j++)
                candle(s * (125 + j * 6), 25 + j * 5, z + 41 + j * 16, t);
            int height = 185 + wave(t * 3 + i, 4);
            int ex = 146 * s + wave(t * 3 + z, 11);
            ray(vec(146 * s, 310, z), vec(ex, height, z), RGB(19, 13, 6), -2);
            candle(ex, height, z, t);
        }
    }
}
static Vec skull(int x, int y, int z, int a, int b) {
    return yaw(roll(vec(x, y, z), cs(b), sn(b)), cs(a), sn(a));
}
static Vec origin;
static int headturn, lean;
static Vec bone(int x, int y, int z) {
    return add(origin, skull(x, y, z, headturn, lean));
}
static void branch(Vec a, Vec b, int radius0, int radius1, int tint) {
    Screen u = view(a), v = view(b);
    if (min(u.z, v.z) < 10)
        return;
    int r = radius(u.z, radius0), q = radius(v.z, radius1);
    Screen left = screen(u.x - r, u.y, u.z), right = screen(v.x - q, v.y, v.z);
    patch(left, screen(u.x + r, u.y, u.z), screen(v.x + q, v.y, v.z), right, tint, 0);
    beam(left, right, RGB(29, 19, 9), -1);
}
static void antlers(int s, int t) {
    Vec a = bone(s * 32, 37, -3);
    int x = 37;
    for (int i = 0; i < 10; i++) {
        x += 9 + wave(i * 183, 6);
        int y = 36 + i * 9 + wave(i * 151, 9);
        Vec b = bone(s * x, y, 9 + wave(i * 121, 18));
        branch(a, b, 8 - i * 7 / 10, 7 - i * 7 / 10, RGB(8, 4, 3));
        if (i == 1 || i == 4 || i == 7) {
            Vec u = bone(s * (x + 6), y + 26, 0);
            Vec v = bone(s * (x + wave(t + i * 134, 5)), y + 51, -3);
            branch(b, u, 4, 2, RGB(9, 5, 3));
            branch(u, v, 3, 0, RGB(13, 8, 4));
        }
        a = b;
    }
}
static void arm(int side, int t, int reach) {
    Vec joint = add(origin, vec(55 * side, -53, 20));
    Vec elbow = add(origin, vec((100 + wave(3 * t, 17)) * side, -105 + wave(3 * t, 29), -reach / 2));
    Vec wrist = add(origin, vec((108 + wave(4 * t + 256, 33)) * side, -40 + wave(5 * t, 31), -reach));
    branch(joint, elbow, 16, 12, RGB(4, 2, 4));
    branch(elbow, wrist, 12, 6, RGB(9, 7, 7));
    Vec tip = add(wrist, vec(side * 2, 22, -6));
    branch(wrist, tip, 8, 10, RGB(15, 12, 9));
    for (int j = -2; j < 3; j++) {
        int f = 4 * j;
        Vec a = add(tip, vec(f * side, 0, 0));
        Vec b = add(tip, vec(side * (f * 2 + wave(6 * t + j * 31, 5)), 24 - ab(f), -10));
        Vec c = add(b, vec(-side * (5 + wave(7 * t + j * 131, 3)), 8 - ab(f), -12));
        branch(a, b, 2, 1, RGB(24, 19, 14));
        branch(b, c, 2, 0, RGB(15, 6, 3));
    }
}
static void specter(int t, int z, int y, int size) {
    origin = vec(wave(t * 2, 16), y + wave(t * 4, 6), z);
    lean = wave(t * 3, 25) + wave(t * 9, 6);
    headturn = wave(t * 2, 58);
    int reach = clamp(z - 74, 0, 100 + wave(5 * t, 65));
    int u = origin.x, v = origin.y;
    // Restless radial halo behind the head.
    for (int i = 0; i < 32; i++) {
        int a = i * 32 + t / 3;
        int r = 106 + (i & 1) * 14 + wave(a * 7 + t * 2, 7);
        Vec p = bone(wave(a, 96), wave(a + 256, 96), 51);
        Vec q = bone(wave(a + 32, 96), wave(a + 288, 96), 51);
        ray(p, q, RGB(27, 17, 6), 0);
        ray(p, bone(wave(a, r), wave(a + 256, r), 51), i & 1 ? RGB(27, 14, 5) : RGB(11, 7, 4), 0);
    }
    for (int s = -1; s <= 1; s += 2) {
        if (!size)
            arm(s, t + 177 * s, reach);
        antlers(s, t);
        Vec a = bone(37 * s, 41, -1);
        for (int i = 1; i <= 18; i++) {
            Vec b = bone((39 + i * 4 + wave(t * 3 - i * 23, 12)) * s, 40 - i * 11,
                         2 + wave(t * 3 + i * 67, 6));
            branch(a, b, 6, 2, RGB(3, 2, 4));
            a = b;
        }
    }
    for (int i = 0; i < 12; i++) {
        int a = i * 15, b = i == 11 ? 192 : a + 15;
        int x0 = u + wave(3 * t + 3 * a, a >> 3), x1 = u + wave(3 * t + 3 * b, b >> 3);
        int l0 = 72 + a / 5, l1 = 72 + b / 5;
        Image im = robes;
        im.addr += a * im.w * 2;
        im.h = b - a;
        face(im, vec(x0 - l0, v - a - 13, z + 5), vec(x0 + l0, v - a - 13, z + 5),
             vec(x1 + l1, v - b - 13, z + 5), vec(x1 - l1, v - b - 13, z + 5), -2, 0);
    }
    // A curved mask in narrow texture strips. Keep each join watertight.
    for (int j = 0; j < 13; j++) {
        int a = 61 - j * 10, b = a - 10;
        int q0 = a * a / 169 - 40, q1 = b * b / 169 - 40;
        Image im = ivory;
        im.addr += j * 15 * im.w * 2;
        im.h = 15;
        face(im, bone(-57, a, q0), bone(57, a, q0), bone(57, b, q1), bone(-57, b, q1), -3, 0);
    }
    for (int s = -1; s <= 1; s += 2) {
        Vec e = bone(21 * s, 11, -47);
        Screen p = view(e);
        int r = radius(p.z, 5 + wave(t * 7, 2));
        if (p.z > 25) {
            rect(p.x - r / 2, p.y - r / 2, p.x + r / 2, p.y + r / 2, RGB(29, 3, 1), p.z - 25);
            stroke(pt(p.x, p.y - r), pt(p.x, p.y + r), RGB(31, 27, 16), p.z - 26);
            stroke(pt(p.x - 3 * r, p.y), pt(p.x + 3 * r, p.y), RGB(31, 7, 2), p.z - 26);
        }
    }
}
static void eye(int t) {
    page = 2;
    pan = 96 + wave(t * 3, 17);
    lift = 12 + wave(t * 5, 7);
    motion = 1;
    int x = 256 - pan, y = 123 - lift;
    int r = 32 + wave(t * 6, 12) + wave(t * 11, 6);
    card(pupil, x - r, y - r, 2 * r, 2 * r, 27, 0);
    int open = clamp(min(t, 480 - t) * 2, 0, 95);
    if (ab(t - 251) < 14)
        open = ab(t - 251) * 7;
    for (int i = 0; i < 32; i++) {
        int a = i * 10 - 160, b = a + 10;
        int h0 = max(0, open - (a * a >> 8)), h1 = max(0, open - (b * b >> 8));
        for (int s = -1; s <= 1; s += 2) {
            int p = y + s * h0, q = y + s * h1;
            poly(pt(a + 160, p), pt(b + 160, q), pt(b + 160, 112 + s * 112), pt(a + 160, 112 + s * 112),
                 RGB(1, 0, 1), 0);
            place(6);
            stroke(pt(a + 160, p), pt(b + 160, q), RGB(14, 3, 2), 5);
        }
    }
}
void scene(int time) {
    int k = time / CUT, t = time % CUT;
    if (k == 0 || k == 7) {
        coast(t, k == 7);
        return;
    }
    if (k == 5) {
        eye(t);
        return;
    }
    int angle = wave(time * 2, 11);
    int pitch0 = wave(time * 3, 4);
    int zoom = 180 + wave(time, 13);
    if (k == 4)
        zoom = 222;
    focus(0, k < 3 ? 80 : 107, 332, 332, angle, pitch0, wave(time * 3, 5), zoom);
    int travel = k == 1 ? time * 2 : k == 2 ? time : 0;
    nave(time, travel, k == 2 || k == 6);
    if (k == 1 && t > 63 && t < 390)
        caption(verse0, 179, fade(t - 63, 327, 38));
    if (k == 2 && t > 128 && t < 434)
        caption(verse1, 179, fade(t - 128, 306, 28));
    if (k == 3)
        specter(time, mix(604, 258, ease(t, 480)), 118, 0);
    if (k == 4)
        specter(time, mix(242, 155, ease(t, 480)), 111, 1);
    if (k == 6) {
        int z = t < 326 ? 490 + wave(t * 4, 103) : mix(389, 152, ease(t - 326, 101));
        specter(time, z, 115, 0);
        if (t > 402)
            motion = 1 + ((t - 402) >> 5);
        if (t > 433)
            exposure = (t - 433) * 4;
    }
    embers(time, k >= 3);
    int b = ab(t - 382);
    if (b < 8)
        exposure += 2 * (8 - b) * (8 - b);
    if (k == 1 && t < 30)
        exposure -= 8 * (30 - t);
}
