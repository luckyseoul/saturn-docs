#include "saturn.h"

#define LAYERS 5
#define SIDES 8
static Point cage[LAYERS][SIDES];
static int facing[LAYERS - 1][SIDES];
static const int widths[LAYERS] = {2, 48, 62, 44, 2};
static const int heights[LAYERS] = {-84, -39, 0, 42, 79};

static void rotate_gem(int t, int cx, int cy) {
    int a = wave(t, 190) + t, b = wave(2 * t, 100), c = wave(t * 3, 52);
    int depth = 353 + wave(t * 2, 40);
    for (int j = 0; j < LAYERS; j++) {
        for (int i = 0; i < SIDES; i++) {
            int f = a + i * 128;
            Vec v = vec(wave(f, widths[j]), heights[j], wave(f + 256, widths[j]));
            v = roll(pitch(v, cs(b), sn(b)), cs(c), sn(c));
            v.z += depth;
            cage[j][i] = project(v, cx, cy, 330);
        }
    }
    for (int j = 0; j < LAYERS - 1; j++)
        for (int i = 0; i < SIDES; i++) {
            Point p = cage[j][i], q = cage[j][(i + 1) & 7], r = cage[j + 1][i];
            facing[j][i] = (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
        }
}
// A sloping VDP1 quad can visit one pixel several times. For transparent
// glass every such visit would halve the destination again. Cut at vertices,
// then draw shallow edges one row at a time, keeping the true PMOD=3 blend.
static void pane(Point p, Point q, Point r, Point s, int color) {
    Point v[5];
    v[0] = p;
    v[1] = q;
    v[2] = r;
    v[3] = s;
    v[4] = p;
    int lo = min(min(p.y, q.y), min(r.y, s.y)), hi = max(max(p.y, q.y), max(r.y, s.y));
    while (lo < hi) {
        int x0 = 0, x1 = 0, d0 = 0, d1 = 0, next = hi, edges = 0;
        for (int i = 0; i < 4; i++) {
            Point a = v[i], b = v[i + 1];
            if (a.y > b.y) {
                Point swap = a;
                a = b;
                b = swap;
            }
            if (a.y <= lo && b.y > lo) {
                next = min(next, b.y);
                int dx = ((b.x - a.x) * inv[b.y - a.y]) >> 6;
                int x = (a.x << 12) + (lo - a.y) * dx + 2048;
                if (edges++) {
                    x1 = x;
                    d1 = dx;
                } else {
                    x0 = x;
                    d0 = dx;
                }
            }
        }
        if (edges == 2) {
            int num = (ab(d0) > 4096 || ab(d1) > 4096) ? 1 : next - lo;
            for (int y = lo; y < next; y += num) {
                int end = y + num - 1;
                int a = x0 >> 12, b = x1 >> 12;
                int c = (x1 + (num - 1) * d1) >> 12, d = (x0 + (num - 1) * d0) >> 12;
                if (a != b || c != d)
                    poly(pt(a, y), pt(b, y), pt(c, end), pt(d, end), color, HALF);
                x0 += num * d0;
                x1 += num * d1;
            }
        }
        lo = next;
    }
}

static void shell(int t, int front) {
    static const u16 palette[8] = {RGB(3, 5, 22),  RGB(3, 13, 29), RGB(5, 26, 31), RGB(23, 30, 31),
                                   RGB(9, 18, 30), RGB(14, 6, 27), RGB(25, 8, 21), RGB(6, 3, 17)};
    for (int j = 0; j < 4; j++) {
        for (int i = 0; i < 8; i++) {
            int n = facing[j][i];
            if ((n < 0) != front)
                continue;
            int k = (i + 1) & 7;
            Point p = cage[j][i], q = cage[j][k], r = cage[j + 1][k], s = cage[j + 1][i];
            int u = i + j * 2 + (t >> 6);
            int f = t & 63, left = palette[u & 7], right = palette[(u + 1) & 7];
            int color = 0x8000;
            for (int shift = 0; shift <= 10; shift += 5) {
                int l = left >> shift & 31, rgb = right >> shift & 31;
                color |= ((l * (64 - f) + rgb * f) >> 6) << shift;
            }
            if (ab(n) < 180)
                color = RGB(24, 29, 31);
            if (prev_pad & 0x20)
                poly(p, q, r, s, color, 0);
            else
                pane(p, q, r, s, color);
            int wire = front ? RGB(16, 25, 31) : RGB(11, 12, 22);
            line(p, s, wire);
            line(s, r, wire);
            if (front && (((i + j) & 3) == 0)) {
                line(p, r, RGB(18, 27, 30));
                line(q, r, RGB(31, 30, 24));
            }
        }
    }
}
static void orbit(int t, int x, int y, int front) {
    for (int j = 0; j < 2; j++) {
        Point last = pt(0, 0);
        int lean = wave(t + j * 512, 38) + 23 - j * 46;
        for (int i = 0; i <= 48; i++) {
            int a = i * 1024 / 48 + t * (j ? -2 : 2);
            int h = wave(a, 108 - j * 18);
            int v = wave(a + 256, 23 + j * 9) + ((h * lean) >> 7);
            Point p = pt(x + h, y + v);
            if ((cs(a) > 0) == front) {
                if (i > 0)
                    line(last, p, front ? RGB(31, 25, 14) : RGB(18, 13, 12));
                if ((i & 7) == 0) {
                    int r = front ? 5 : 3;
                    poly(pt(p.x - r, p.y), pt(p.x, p.y - r - 2), pt(p.x + r, p.y), pt(p.x, p.y + r + 2),
                         RGB(31, 21, 6), 0);
                    line(pt(p.x, p.y - r), pt(p.x, p.y + 2), RGB(31, 31, 26));
                }
            }
            last = p;
        }
    }
}
// NBG0 and the center patch share identical 15-bit pixels. All glass
// faces have a real RGB destination inside VDP1, while the wings of
// the hall cost no VDP1 fill time.
void glass_init(void) {
    load((volatile u16 *)0x00200000, hall);
    const u16 *src = (const u16 *)0x00200000;
    for (int y = 0; y < 224; y++) {
        transfer(&VR(1024 * y), src + y * 320, 640);
        transfer(&TEX(ASSET + y * 416), src + y * 320 + 56, 416);
    }
    load(&TEX(ASSET + 208 * 224 * 2), sun);
    V2(0x28) = 0x32;
    V2(0x10) = 0x4444;
    BGON = 0x101;
    PRINA = 2;
}
void glass(int t) {
    int cx = 160 + wave(t, 17), cy = 101 + wave(t * 3, 9);
    sprite(ASSET, 208, 224, 56, 0, 0);
    for (int i = 0; i < 69; i++) {
        int x = (i * 73 + wave(i * 41 + t, 12)) & 511;
        int y = (i * 91 - ((t * ((i & 3) + 2)) >> 3)) & 255;
        if (x > 319 || y > 223)
            continue;
        line(pt(x, y), pt(x, y + (i & 1)), RGB(27 + wave(t * 7 + i * 79, 4), 20, 10));
    }
    rotate_gem(t, cx, cy);
    orbit(t, cx, cy, 0);
    shell(t, 0);
    int r = 32 + wave(t * 4, 4) + max(0, 6 - t % 30);
    scale(ASSET + 208 * 224 * 2, 64, 64, cx - r, cy - r, r * 2, r * 2, HALF);
    r = 13 + wave(t * 7, 3);
    poly(pt(cx - r, cy), pt(cx, cy - 21), pt(cx + r, cy), pt(cx, cy + 21), RGB(31, 28, 17), 0);
    line(pt(cx, cy - 34), pt(cx, cy + 34), 0xffff);
    line(pt(cx - 47, cy), pt(cx + 47, cy), 0xffff);
    shell(t, 1);
    orbit(t, cx, cy, 1);
    for (int j = 0; j < 3; j++) {
        Point p = cage[j + 1][(j * 2 + ((t + j * 8) >> 5)) & 7];
        int f = 16 - ab(((t + j * 8) & 31) - 16);
        line(pt(p.x - f, p.y), pt(p.x + f, p.y), 0xffff);
        line(pt(p.x, p.y - f / 2), pt(p.x, p.y + f / 2), 0xffff);
    }
}
