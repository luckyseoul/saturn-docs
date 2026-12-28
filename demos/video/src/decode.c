#include "sat.h"

#define X(p, m) extern Mc p##_##m##0, p##_##m##1, p##_##m##2, p##_##m##3;
#define ALL(p) X(p, F) X(p, Hf) X(p, Vf) X(p, X) X(p, Hc) X(p, Vc)
ALL(mc16) ALL(mc8) extern Mc cc8_0, cc8_1, cc8_2, cc8_3, cc4_0, cc4_1, cc4_2, cc4_3;
#define R(p, m) {p##_##m##0, p##_##m##1, p##_##m##2, p##_##m##3}
// [rounding][half-pel: x | y << 1][byte alignment]
Mc *const mc16[2][4][4] = {{R(mc16, F), R(mc16, Hf), R(mc16, Vf), R(mc16, X)},
                           {R(mc16, F), R(mc16, Hc), R(mc16, Vc), R(mc16, X)}};
Mc *const mc8[2][4][4] = {{R(mc8, F), R(mc8, Hf), R(mc8, Vf), R(mc8, X)},
                          {R(mc8, F), R(mc8, Hc), R(mc8, Vc), R(mc8, X)}};
Mc *const cc8[4] = {cc8_0, cc8_1, cc8_2, cc8_3}, *const cc4[4] = {cc4_0, cc4_1, cc4_2, cc4_3};

void lift_table(const u8 *lift) {
    for (int i = 0; i < 256; i++)
        LIFT[(s8)i] = lift[i] << 8 | lift[i];
}

static inline void luma(Mc *const (*k)[4], const u8 *ref, int mx, int my, u32 *dst, int n) {
    const u8 *s = ref + (my >> 1) * W + (mx >> 1);
    int a = (u32)s & 3, h = (mx & 1) | (my & 1) << 1;
    k[h][a](s - a, dst, W - n - ((a | (h & 1)) ? 4 : 0), n);
}
static inline void chroma(Mc *const *k, const u8 *ref, int mx, int my, u32 *dst, int n) {
    const u8 *s = ref + ((my + 2) >> 2) * CW + ((mx + 2) >> 2);
    int a = (u32)s & 3;
    k[a](s - a, dst, CW - n - (a ? 4 : 0), n);
}

#ifdef PROF
u32 prof[8];
static int pl;
static inline void tk(int k) {
    int h = IO8(0xfffffe12);
    int t = h << 8 | IO8(0xfffffe13);
    prof[k] += (t - pl) & 65535;
    pl = t;
}
#define TK(k) tk(k)
#else
#define TK(k)
#endif

// When the entire colour plane is index zero, both its motion copies and
// its VRAM writes are redundant. The lift for index zero can still vary by scene.
static void put_gray(const u32 *src, int stride, u32 *ref, u32 page) {
    volatile u32 *out = (volatile u32 *)page;
    u32 lift = LIFT[0] * 0x10001u;
    for (int j = 0; j < 16; j++) {
        u32 a = src[0], b = src[1], c = src[2], d = src[3];
        if (ref) {
            ref[0] = a, ref[1] = b, ref[2] = c, ref[3] = d;
            ref += W / 4;
        }
        out[0] = a - lift, out[1] = b - lift, out[2] = c - lift, out[3] = d - lift;
        src += stride;
        out += 512 / 4;
    }
}

// Specialise at compile time to keep the colour loop free of per-block tests.
static inline __attribute__((always_inline)) void decode(const Frame *f, int r, int gray) {
    const u8 *p = f->video + ((const u16 *)f->video)[r];
    int o = r * 16 * W, oc = r * 8 * CW, mx = 0, my = 0;
    const u8 *ry = f->ry + o, *rc = f->rc + oc;
    Dst d = {f->cy + o, f->cc + oc, f->vy + r * 16 * 512, f->vc + r * 8 * 512};
    const u8 *end = ry + W;
    u16 *vc = f->vcur + r * MBW, *vr = f->vref + r * MBW, *vp = f->vpage + r * MBW;
    TK(6);
    while (ry < end) {
        TK(0);
        int op = *p++, n = (op & 15) + 1;
        if (op < 0x20) {
            // 0x0n: this buffer already holds the picture (two frames ago). 0x1n: same as the last
            // frame. Copy only what a buffer or page does not hold yet.
            do {
                if (op & 0x10 && *vc != *vr) {
                    TK(0);
                    if (gray)
                        put_gray((const u32 *)ry, W / 4, (u32 *)d.y, d.vy);
                    else
                        put_ref(ry, rc, &d, LIFT);
                    *vp = *vc = *vr;
                    TK(5);
                } else if (*vp != *vc) {
                    if (gray)
                        put_gray((const u32 *)d.y, W / 4, 0, d.vy);
                    else
                        put_page(d.y, d.c, &d, LIFT);
                    *vp = *vc;
                }
                vc++, vr++, vp++;
                ry += 16, rc += 8, d.y += 16, d.c += 8, d.vy += 16, d.vc += 8;
            } while (--n);
            continue;
        }
        if (op >= 0x80) { // intra: sixteen flat 4x4 blocks
            static const u8 at[16] = {0, 1, 16, 17, 2, 3, 18, 19, 32, 33, 48, 49, 34, 35, 50, 51};
            for (int k = 0; k < 16; k++) {
                u32 v = *p++;
                v |= v << 8;
                v |= v << 16;
                u32 *q = SCRY + at[k];
                q[0] = q[4] = q[8] = q[12] = v;
            }
        } else if (op >= 0x60) { // four vectors
            for (int k = 0; k < 4; k++) {
                mx = (s8)*p++, my = (s8)*p++;
                int x = k & 1, y = k >> 1;
                luma(mc8[f->round], ry + y * 8 * W + x * 8, mx, my, SCRY + y * 32 + x * 2, 8);
                if (!gray)
                    chroma(cc4, rc + y * 4 * CW + x * 4, mx, my, SCRC + y * 8 + x, 4);
            }
        } else {
            if (op >= 0x40)
                mx = (s8)*p++, my = (s8)*p++;
            luma(mc16[f->round], ry, mx, my, SCRY, 16);
            if (!gray)
                chroma(cc8, rc, mx, my, SCRC, 8);
        }
        TK(1);
        if (op & 15)
            p = patch_y(p, SCRY, f->yend, op & 15);
        TK(2);
        if (op & 0x10)
            p = patch_c(p, SCRC, f->cbook);
        TK(3);
        if (gray)
            put_gray(SCRY, 4, (u32 *)d.y, d.vy);
        else
            put_scratch(SCRY, SCRC, &d, LIFT);
        *vc++ = *vp++ = f->id, vr++;
        TK(4);
        ry += 16, rc += 8, d.y += 16, d.c += 8, d.vy += 16, d.vc += 8;
    }
}

void decode_row(const Frame *f, int r) {
    decode(f, r, 0);
}
void decode_gray(const Frame *f, int r) {
    decode(f, r, 1);
}
