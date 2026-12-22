#include "saturn.h"

enum { SECTIONS = 72, SIDES = 10, N = SECTIONS * SIDES };
typedef struct {
    int xx, xy, xz, yx, yy, yz, zx, zy, zz;
} Rotation;
typedef struct {
    u16 a, b, c, d;
    s16 next;
} Facet;
typedef struct {
    int state, time;
    u16 color[N];
} Job;
// P2, uncached on *both* SH-2s. Reserve a separate page below the stacks.
#define JOB ((volatile Job *)0x260f1000)
static Point pos[N];
static s16 zval[N], head[256];
static Facet faces[N];
static int dual;

static void rotation(Rotation *m, int t) {
    int a = t * 2, b = wave(t, 129), c = t;
    int sa = sn(a), ca = cs(a), sb = sn(b), cb = cs(b), sc = sn(c), cc = cs(c);
    m->xx = mul(cc, ca) - mul(sc, mul(sb, sa));
    m->xy = -mul(sc, cb);
    m->xz = mul(cc, sa) + mul(sc, mul(sb, ca));
    m->yx = mul(sc, ca) + mul(cc, mul(sb, sa));
    m->yy = mul(cc, cb);
    m->yz = mul(sc, sa) - mul(cc, mul(sb, ca));
    m->zx = -mul(cb, sa);
    m->zy = sb;
    m->zz = mul(cb, ca);
}

static void reflections(int t) {
    Rotation m;
    rotation(&m, t);
    const s16 *p = normals;
    for (int i = 0; i < N; i++, p += 3) {
        int x = p[0], y = p[1], z = p[2];
        int u = (m.xx * x + m.xy * y + m.xz * z) >> 16;
        int v = (m.yx * x + m.yy * y + m.yz * z) >> 16;
        JOB->color[i] = metal[clamp(v + 32, 0, 63) * 64 + clamp(u + 32, 0, 63)];
    }
}
void worker(void) {
    JOB->state = 1;
    for (;;) {
        while (JOB->state != 2) {
            for (int i = 0; i < 32; i++)
                __asm__ volatile("nop");
        }
        reflections(JOB->time);
        JOB->state = 1;
    }
}
extern void second(void);
static void sync_worker(void) {
    int tries = 90000;
    while (JOB->state != 1 && --tries) {
    }
    if (!tries) {
        smpc(3);
        dual = 0;
    }
}
void nova_init(void) {
    load(&VR(0), vortex);
    load(&TEX(ASSET), outro);
    V2(0x28) = 0x12;
    V2(0x10) = 0x44ff;
    BGON = 0x101;
    PRINA = 2;
    smpc(3);
    JOB->state = 0;
    IO32(0x26000250) = (u32)second;
    smpc(2);
    dual = 1;
    sync_worker();
}
void nova_stop(void) {
    if (dual)
        smpc(3);
}
static int geometry(int t) {
    Rotation m;
    rotation(&m, t);
    int cx = 160 + wave(t, 29), cy = 104 + wave(2 * t, 8) - clamp((t - 755) >> 1, 0, 62);
    int dist = 288 + wave(t * 2, 43) + max(0, 110 - 2 * t) + clamp((t - 733) * 5, 0, 585);
    const s16 *p = normals;
    for (int j = 0; j < SECTIONS; j++) {
        int r = 17 + wave(43 * j + t * 6, 4) + max(0, 4 - (t % 30));
        for (int k = 0; k < SIDES; k++, p += 3) {
            int i = j * SIDES + k;
            int x = spine[j * 3] + ((p[0] * r) >> 6);
            int y = spine[j * 3 + 1] + ((p[1] * r) >> 6);
            int z = spine[j * 3 + 2] + ((p[2] * r) >> 6);
            int a = (m.xx * x + m.xy * y + m.xz * z) >> 15;
            int b = (m.yx * x + m.yy * y + m.yz * z) >> 15;
            int c = (m.zx * x + m.zy * y + m.zz * z) >> 15;
            int q = inv[dist + c] * 266;
            pos[i] = pt(cx + ((q * a) >> 18), cy + ((q * b) >> 18));
            zval[i] = c;
        }
    }
    for (int i = 0; i < 256; i++)
        head[i] = -1;
    int count = 0;
    for (int j = 0; j < SECTIONS; j++) {
        int row = SIDES * j, next = j == SECTIONS - 1 ? 0 : row + SIDES;
        for (int k = 0; k < SIDES; k++) {
            int n = k == SIDES - 1 ? 0 : k + 1;
            int a = row + k, b = next + k, c = next + n, d = row + n;
            int x = pos[c].x - pos[a].x, y = pos[c].y - pos[a].y;
            if (x * (pos[d].y - pos[b].y) <= y * (pos[d].x - pos[b].x))
                continue;
            int z = 128 + ((zval[a] + zval[b] + zval[c] + zval[d]) >> 2);
            Facet *f = faces + count;
            f->a = a;
            f->b = b;
            f->c = c;
            f->d = d;
            f->next = head[z];
            head[z] = count++;
        }
    }
    return count;
}
void nova(int t) {
    if (dual) {
        JOB->time = t;
        JOB->state = 2;
    }
    int count = geometry(t);
    if (dual)
        sync_worker();
    if (!dual)
        reflections(t);
    TRACE[7] = dual * 10000 + count;
    for (int i = 0; i < 82; i++) {
        int a = i * 151 + t / 3, r = (i * 131 + t * 2) & 255;
        if (r < 44)
            continue;
        int x = wave(a, r), y = wave(a + 256, r);
        if (ab(x) > 164 || ab(y) > 118)
            continue;
        line(pt(160 + x, 112 + y), pt(160 + x + (x >> 4), 112 + y + (y >> 4)),
             i & 1 ? RGB(13, 17, 26) : RGB(25, 18, 28));
    }
    for (int z = 255; z >= 0; z--) {
        for (int i = head[z]; i >= 0; i = faces[i].next) {
            Facet *f = faces + i;
            int a = f->a, b = f->b, c = f->c, d = f->d;
            if ((prev_pad & 0x20) || t < 38 + (a / 10)) {
                line(pos[a], pos[b], JOB->color[a]);
                line(pos[b], pos[c], JOB->color[b]);
                continue;
            }
            poly(pos[a], pos[b], pos[c], pos[d], RGB(16, 16, 16), SHADE);
            gradient(JOB->color[a], JOB->color[b], JOB->color[c], JOB->color[d]);
        }
    }
    if (t > 790) {
        int y = 85 + ((max(0, 835 - t) * max(0, 835 - t)) >> 3);
        sprite(ASSET, 272, 56, 24, y, 0);
    }
}
void nova_vblank(int t) {
    V2(0x70) = 96 + wave(t * 2, 26);
    V2(0x74) = 16 + wave(t * 3, 15);
    for (int k = 0; k < 4; k++)
        transfer(&CR(64 * k), stream + k * 128 + (t & 63), 128);
}
