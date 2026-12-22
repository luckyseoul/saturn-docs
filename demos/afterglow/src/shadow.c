#include "saturn.h"
#include "shadow.h"

#define TILE (ASSET + 32 * 96 * 2)
#define HALO (TILE + 4096)
enum { NX = 46, NZ = 20 };
static Pillar pillars[4] = {{-63, 88, 51}, {63, 88, 51}, {-77, 72, -44}, {77, 72, -44}};
static Vec lamp;
static int eye, depth, heat;
static Point points[NZ + 1][NX + 1];
static u16 colors[NZ + 1][NX + 1];
static u8 intensity[4096];

void shadow_init(void) {
    sky(horizon);
    load(&TEX(ASSET), obelisk);
    load(&TEX(TILE), flagstones);
    load(&TEX(HALO), aura);
    for (int i = 0; i < 4096; i++)
        intensity[i] = min(30, 4150 / (i + 55));
}
static Point view(int x, int y, int z) {
    return project(vec(x - eye, y + 91, z + depth), 160, 40, 196);
}

static int trace(int x, int y, int z, int skip) {
    Vec v = vec(x, y, z);
    int dx = x - lamp.x, dy = y - lamp.y, dz = z - lamp.z;
    int r2 = dx * dx + dy * dy + dz * dz;
    if (r2 >= 47000)
        return 0;
    if (!(prev_pad & 0x20)) {
        for (int i = 0; i < 4; i++)
            if (i != skip && occludes(v, lamp, &pillars[i]))
                return 0;
    }
    return max(0, intensity[r2 >> 5] - 2);
}
static int light(int n, int base) {
    int cold = (n * (32 - heat)) >> 5;
    return RGB(min(31, base + n - cold / 2), min(31, base + 1 + ((n * 5) >> 3)),
               min(31, base + 4 + (n >> 3) + cold));
}
static void pave(void) {
    for (int j = 0; j <= NZ; j++) {
        int z = 176 - j * 16;
        int q = inv[z + depth] * 196;
        int sy = 40 + ((91 * q) >> 18);
        int prev = 0;
        for (int i = 0; i <= NX; i++) {
            int x = i * 16 - 368;
            int sx = 160 + (((x - eye) * q) >> 18);
            points[j][i] = pt(sx, sy);
            if (sx >= -48 && sx < 368) {
                int n = trace(x, 0, z, -1);
                colors[j][i] = light(n, 2);
            }
            if (i && j && prev < 320 && sx >= 0 && points[j - 1][i].y < 224) {
                int k = (i * 5 + j * 3) & 7;
                warp(TILE + 512 * k, 16, 16, points[j - 1][i - 1], points[j - 1][i], points[j][i],
                     points[j][i - 1], SHADE);
                gradient(colors[j - 1][i - 1], colors[j - 1][i], colors[j][i], colors[j][i - 1]);
            }
            prev = sx;
        }
    }
}
static int side_color(int i, int x, int y, int z, int normal) {
    int f = normal ? (lamp.x - x) * normal : z - lamp.z;
    int b = normal ? 11 : 8;
    int n = f > 0 ? min(20, (trace(x, y, z, i) * min(f, 47)) >> 5) : 0;
    return light(n, b);
}
static void face(int i, int x, int z, int u, int v, int normal) {
    int h = -pillars[i].h;
    warp(ASSET, 32, 96, view(x, h, z), view(u, h, v), view(u, 0, v), view(x, 0, z), SHADE);
    gradient(side_color(i, x, h, z, normal), side_color(i, u, h, v, normal),
             side_color(i, u, 0, v, normal), side_color(i, x, 0, z, normal));
}
static void column(int i) {
    int x = pillars[i].x, z = pillars[i].z, y = -pillars[i].h;
    if (eye < x - R)
        face(i, x - R, z + R, x - R, z - R, -1);
    if (eye > x + R)
        face(i, x + R, z - R, x + R, z + R, 1);
    face(i, x - R, z - R, x + R, z - R, 0);
    if (y > -91) {
        Point a = view(x - R, y, z + R), b = view(x + R, y, z + R);
        Point c = view(x + R, y, z - R), d = view(x - R, y, z - R);
        poly(a, b, c, d, RGB(13, 10, 12), 0);
        line(d, c, RGB(30, 21, 11));
        line(a, b, RGB(26, 16, 6));
    }
}

static void spark(int t) {
    Point p = view(lamp.x, lamp.y, lamp.z);
    int r = (inv[depth + lamp.z] * 7020) >> 18;
    // RGB light core with VDP1 half-bright fringe against the lit floor.
    int addr = HALO + (heat < 16 ? 36864 : 0);
    scale(addr, 96, 96, p.x - r, p.y - r, 2 * r, 2 * r, HALF);
    scale(addr + 18432, 96, 96, p.x - r, p.y - r, 2 * r, 2 * r, 0);
    for (int i = 0; i < 21; i++) {
        int f = (i * 21 + t) & 63;
        int x = p.x + wave(127 * i + t * 3, 3 + (f >> 2));
        int y = p.y - (f >> 1);
        line(pt(x, y), pt(x, y - 1), heat < 16 ? RGB(11, 25, 31) : RGB(31, 27 - (f >> 2), 14));
    }
}
void shadow(int t) {
    eye = wave(t, 39);
    depth = 238 + wave(t * 2, 10);
    heat = clamp(16 + wave(t + 128, 24), 0, 32);
    int z = t < 384 ? wave(2 * t + 256, 100) : wave(t * 4, 14);
    lamp = vec(wave(t * 2, 116), -38 + wave(t * 5, 10), z);
    for (int i = 0; i < 4; i++)
        pillars[i].h = (i < 2 ? 69 : 51) + wave(3 * t + i * 117, 22);
    pave();
    if (z > 51)
        spark(t);
    column(0);
    column(1);
    if (z <= 51 && z > -44)
        spark(t);
    column(2);
    column(3);
    if (z <= -44)
        spark(t);
}
void shadow_vblank(void) {
    V2(0x70) = 48 + (eye >> 1);
}
