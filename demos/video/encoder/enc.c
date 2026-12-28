// ChromaLift encoder. Motion compensation and multi-stage 4x4 codebook patches.
// Closed loop, RD optimised, bit exact with the SH-2 decoder's packed 32-bit arithmetic.
#include <immintrin.h>
#include <math.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "chromalift.h"

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int16_t s16;
#define W 320
#define H 224
#define CW (W / 2)
#define CH (H / 2)
#define MBW (W / 16)
#define MBH (H / 16)
#define NMB (MBW * MBH)
#define YS 6 // luma stages, coarse to fine
#define CS 2 // chroma stages
#define K 256
static const float TH[YS] = {22, 14, 9, 5.5, 3, 0}; // rough rms served by each book
#define PED 16                                      // luma pedestal
#define YSC (219.0 / 255.0)

static int NF;
static int monochrome;
static u8 *rgb;        // source
static u8 *Yt;         // target luma code
static float *Ut, *Vt; // target chroma, in index units
static float
    wc = 1.5f,
    ALPHA = 1.0f; // chroma weight, extra weight on the mean chroma error of a patch (hides contours)
static int YMIN = 10; // decoded luma never drops below this, so near-neutral chroma is always legal
typedef struct {
    float lu[16], lv[16], co, si;
    u8 mt[256];    // luma lift needed by a chroma code
    u8 pc[256][3]; // chroma palette
} Scene;
static Scene *scenes;
static int nsc;
static Scene *S_; // scene of the frame being coded
#define MT (S_->mt)
#define PC (S_->pc)

static s16 CB[YS][K][16] __attribute__((aligned(32)));
static int CN[YS][K];
static float CC[CS][K][32] __attribute__((aligned(32))); // du*16,dv*16 as float
static float CCM[CS][K][2];                              // patch means

static inline int clampi(int a, int b, int c) {
    return a < b ? b : a > c ? c : a;
}

static void palette(Scene *s) {
    int low = 255;
    for (int c = 0; c < 256; c++) {
        double u = s->lu[c >> 4], v = s->lv[c & 15];
        double cb = u * s->co - v * s->si, cr = u * s->si + v * s->co;
        double d[3] = {1.402 * cr, -0.344136 * cb - 0.714136 * cr, 1.772 * cb};
        double m = -fmin(d[0], fmin(d[1], d[2]));
        if (m < 0)
            m = 0;
        int mc = clampi((int)ceil(m * YSC - 0.02), 0, 127); // the player reads lifts as signed
        s->mt[c] = mc;
        if (mc < low)
            low = mc;
        for (int k = 0; k < 3; k++)
            s->pc[c][k] = clampi((int)lrint(d[k] + mc / YSC), 0, 255);
    }
    if (low > YMIN) {
        fprintf(stderr, "no near-neutral code (%d)\n", low);
        exit(1);
    }
}
// 16 levels with density ~ p^(1/3) between the tails, always spanning neutral
static void levels(const float *x, int n, float *l) {
    enum { B = 1024 };
    static double h[B];
    memset(h, 0, sizeof h);
    for (int i = 0; i < n; i++)
        h[clampi((int)((x[i] + 256) * 2), 0, B - 1)]++;
    double a = 0;
    int lo = 0, hi = B - 1;
    for (int i = 0; i < B; i++) {
        a += h[i];
        if (a < n * 0.001)
            lo = i;
        if (a < n * 0.999)
            hi = i + 1;
    }
    if (lo > 511)
        lo = 511;
    if (hi < 513)
        hi = 513;
    if (hi - lo < 34)
        hi = lo + 34;
    static double g[B], cu[B + 1];
    for (int i = 0; i < B; i++) { // smooth, then compand
        double t = 0;
        for (int k = -6; k <= 6; k++)
            t += h[clampi(i + k, 0, B - 1)];
        g[i] = i >= lo && i <= hi ? cbrt(t / 13 / n) + 0.02 : 0;
    }
    cu[0] = 0;
    for (int i = 0; i < B; i++)
        cu[i + 1] = cu[i] + g[i];
    for (int k = 0, i = lo; k < 16; k++) {
        double t = cu[B] * k / 15.0;
        while (i < B - 1 && cu[i + 1] < t)
            i++;
        l[k] = (i + (g[i] > 0 ? (t - cu[i]) / g[i] : 0)) / 2 - 256;
    }
    for (int k = 1; k < 16; k++)
        if (l[k] < l[k - 1] + 0.75f)
            l[k] = l[k - 1] + 0.75f;
}
static inline float toidx(float x, const float *l) {
    if (x <= l[0])
        return 0;
    if (x >= l[15])
        return 15;
    int i = 0;
    while (x > l[i + 1])
        i++;
    return i + (x - l[i]) / (l[i + 1] - l[i]);
}
static inline float stepat(float i, const float *l) {
    int k = clampi((int)i, 0, 14);
    return l[k + 1] - l[k];
}
static inline int paly(int w) {
    return clampi((int)lrint((w - PED) / YSC), 0, 255);
}

static void norms(void) {
    for (int s = 0; s < YS; s++)
        for (int i = 0; i < K; i++) {
            int n = 0;
            for (int j = 0; j < 16; j++)
                n += CB[s][i][j] * CB[s][i][j];
            CN[s][i] = n;
        }
    for (int s = 0; s < CS; s++)
        for (int i = 0; i < K; i++) {
            float a = 0, b = 0;
            for (int j = 0; j < 16; j++)
                a += CC[s][i][j], b += CC[s][i][16 + j];
            CCM[s][i][0] = a / 16;
            CCM[s][i][1] = b / 16;
        }
}

// dist[i] = |r|^2 - 2 r.c + |c|^2 for all codewords
static inline void dots(const s16 *r, int s, int *out) {
    __m256i R = _mm256_loadu_si256((const __m256i *)r);
    for (int i = 0; i < K; i += 8) {
        __m256i a[8];
        for (int k = 0; k < 8; k++)
            a[k] = _mm256_madd_epi16(R, _mm256_load_si256((const __m256i *)CB[s][i + k]));
        __m256i b0 = _mm256_hadd_epi32(a[0], a[1]), b1 = _mm256_hadd_epi32(a[2], a[3]);
        __m256i b2 = _mm256_hadd_epi32(a[4], a[5]), b3 = _mm256_hadd_epi32(a[6], a[7]);
        __m256i c0 = _mm256_hadd_epi32(b0, b1), c1 = _mm256_hadd_epi32(b2, b3);
        __m256i lo = _mm256_permute2x128_si256(c0, c1, 0x20),
                hi = _mm256_permute2x128_si256(c0, c1, 0x31);
        __m256i d = _mm256_add_epi32(lo, hi);
        d = _mm256_sub_epi32(_mm256_loadu_si256((const __m256i *)&CN[s][i]), _mm256_slli_epi32(d, 1));
        _mm256_storeu_si256((__m256i *)&out[i], d);
    }
}

typedef struct {
    int n;
    u8 idx[YS];
    int d;
} Atom;

// Best choice for every patch count 0..YS. Count n uses the n finest codebooks, coarse first.
static void vq4(const s16 *r, const u8 *p, int M, Atom best[YS + 1]) {
    int e = 0;
    for (int j = 0; j < 16; j++)
        e += r[j] * r[j];
    best[0].n = 0;
    best[0].d = e;
    typedef struct {
        s16 r[16];
        int d;
        u8 idx[YS];
    } Sv;
    int dist[K] __attribute__((aligned(32)));
    for (int n = 1; n <= YS; n++) {
        best[n].n = n;
        best[n].d = 1 << 30;
        if (n > 1 && e < 16 * 0.36f * TH[YS - n] * TH[YS - n])
            continue;
        Sv cur[8], nxt[8];
        int nc = 1;
        memcpy(cur[0].r, r, 32);
        cur[0].d = e;
        for (int z = 0; z < n; z++) {
            int s = YS - n + z, nn = 0, keep = z == n - 1 ? 8 : M;
            struct {
                int d, a, i;
            } top[8];
            for (int a = 0; a < nc; a++) {
                dots(cur[a].r, s, dist);
                int base = cur[a].d;
                for (int i = 0; i < K; i++) {
                    int d = base + dist[i];
                    if (nn < keep || d < top[nn - 1].d) {
                        int k = nn < keep ? nn++ : keep - 1;
                        while (k > 0 && top[k - 1].d > d)
                            top[k] = top[k - 1], k--;
                        top[k].d = d;
                        top[k].a = a;
                        top[k].i = i;
                    }
                }
            }
            for (int k = 0; k < nn; k++) {
                nxt[k] = cur[top[k].a];
                nxt[k].d = top[k].d;
                nxt[k].idx[z] = top[k].i;
                for (int j = 0; j < 16; j++)
                    nxt[k].r[j] -= CB[s][top[k].i][j];
            }
            nc = nn;
            memcpy(cur, nxt, sizeof(Sv) * nn);
        }
        // the packed adds need every final lane in range
        for (int k = 0; k < nc; k++) {
            int ok = 1;
            for (int j = 0; j < 16; j++) {
                int v = p[j] + r[j] - cur[k].r[j];
                if (v < YMIN || v > 255) {
                    ok = 0;
                    break;
                }
            }
            if (ok) {
                best[n].d = cur[k].d;
                memcpy(best[n].idx, cur[k].idx, YS);
                break;
            }
        }
    }
}

typedef struct {
    int type; // 0 nop 1 skip 2 inter16 3 inter8 4 intra
    int mv[4][2];
    int yn[16];
    u8 yi[16][YS];
    u8 dc[16];
    int cn[4]; // 0 pred, 1 +1 atom, 2 +2 atoms, 3 dc + 1 atom
    u8 ci[4][3];
    u8 y[256], c[64];
    u8 py[256], pcx[64];
    double D;
    int bytes;
    double J;
} MB;

static inline int avgf(int a, int b) {
    return (a + b) >> 1;
}
static inline int avgc(int a, int b) {
    return (a + b + 1) >> 1;
}
static void mc(const u8 *ref, int x, int y, int mx, int my, int w, int h, u8 *out, int rnd) {
    const u8 *s = ref + (y + (my >> 1)) * W + x + (mx >> 1);
    int hx = mx & 1, hy = my & 1;
    for (int j = 0; j < h; j++, s += W, out += 16) {
        if (!hx && !hy)
            memcpy(out, s, w);
        else if (hx && !hy)
            for (int i = 0; i < w; i++)
                out[i] = rnd ? avgc(s[i], s[i + 1]) : avgf(s[i], s[i + 1]);
        else if (!hx)
            for (int i = 0; i < w; i++)
                out[i] = rnd ? avgc(s[i], s[i + W]) : avgf(s[i], s[i + W]);
        else
            for (int i = 0; i < w; i++)
                out[i] = avgc(avgf(s[i], s[i + 1]), avgf(s[i + W], s[i + W + 1]));
    }
}
static inline int cmv(int m) {
    return (m + 2) >> 2;
}
static void mcc(const u8 *ref, int x, int y, int mx, int my, int w, int h, u8 *out) {
    const u8 *s = ref + (y + cmv(my)) * CW + x + cmv(mx);
    for (int j = 0; j < h; j++, s += CW, out += 8)
        memcpy(out, s, w);
}
static inline int mvok(int x, int y, int mx, int my, int n) {
    int ax = x + (mx >> 1), ay = y + (my >> 1);
    return ax >= 0 && ay >= 0 && ax + n + (mx & 1) <= W && ay + n + (my & 1) <= H && mx >= -128 &&
           mx < 128 && my >= -128 && my < 128 && x / 2 + cmv(mx) >= 0 && y / 2 + cmv(my) >= 0 &&
           x / 2 + cmv(mx) + n / 2 <= CW && y / 2 + cmv(my) + n / 2 <= CH;
}

// Luma residual for a predicted MB. Returns distortion, adds bytes.
// Per 8x8: one byte of 2-bit codes (0, 1, 2 patches, 3 = heavy). A shared count (3..YS) follows if any
// block is heavy.
static double luma(MB *m, const u8 *t, double lam, int M) {
    double D = 0;
    for (int q = 0; q < 4; q++) {
        Atom b[4][YS + 1];
        int d0 = 0;
        for (int k = 0; k < 4; k++) {
            int bx = (q & 1) * 8 + (k & 1) * 4, by = (q >> 1) * 8 + (k >> 1) * 4, e = 0;
            s16 r[16];
            u8 p[16];
            for (int j = 0; j < 16; j++) {
                p[j] = m->py[(by + (j >> 2)) * 16 + bx + (j & 3)];
                r[j] = t[(by + (j >> 2)) * W + bx + (j & 3)] - p[j];
                e += r[j] * r[j];
            }
            if (e <= lam) {
                for (int n = 0; n <= YS; n++)
                    b[k][n].n = n, b[k][n].d = n ? 1 << 30 : e;
            } else
                vq4(r, p, M, b[k]);
            d0 += b[k][0].d;
        }
        double bj = d0;
        int pick[4] = {0}, bn = 0, bd = d0;
        for (int h = 2; h <= YS; h++) { // h = 2: no heavy blocks
            double j = lam * (h > 2 ? 2 : 1);
            int pk[4], nb = h > 2 ? 2 : 1, d = 0;
            for (int k = 0; k < 4; k++) {
                double z = b[k][0].d;
                pk[k] = 0;
                for (int n = 1; n <= h; n++) {
                    if (n > 2 && n != h)
                        continue;
                    if (b[k][n].d + lam * n < z)
                        z = b[k][n].d + lam * n, pk[k] = n;
                }
                j += z;
                nb += pk[k];
                d += b[k][pk[k]].d;
            }
            if (j < bj)
                bj = j, bn = nb, bd = d, memcpy(pick, pk, sizeof pk);
        }
        D += bd;
        m->bytes += bn;
        for (int k = 0; k < 4; k++) {
            int bx = (q & 1) * 8 + (k & 1) * 4, by = (q >> 1) * 8 + (k >> 1) * 4, n = pick[k];
            m->yn[q * 4 + k] = n;
            memcpy(m->yi[q * 4 + k], b[k][n].idx, YS);
            for (int j = 0; j < 16; j++) {
                int v = m->py[(by + (j >> 2)) * 16 + bx + (j & 3)];
                for (int z = 0; z < n; z++)
                    v += CB[YS - n + z][b[k][n].idx[z]][j];
                m->y[(by + (j >> 2)) * 16 + bx + (j & 3)] = v;
            }
        }
    }
    return D;
}

// weighted distance of a residual to one patch, plus the mean error term
static inline float cdist(const float *r, const float *w, const float *rm, int s, int i) {
    const float *c = CC[s][i];
    __m256 t = _mm256_setzero_ps();
    for (int k = 0; k < 32; k += 8) {
        __m256 d = _mm256_sub_ps(_mm256_loadu_ps(r + k), _mm256_load_ps(c + k));
        t = _mm256_fmadd_ps(_mm256_mul_ps(d, d), _mm256_loadu_ps(w + k), t);
    }
    __m128 x = _mm_add_ps(_mm256_castps256_ps128(t), _mm256_extractf128_ps(t, 1));
    x = _mm_hadd_ps(x, x);
    x = _mm_hadd_ps(x, x);
    float a = rm[0] - CCM[s][i][0], b = rm[1] - CCM[s][i][1];
    return _mm_cvtss_f32(x) + a * a * rm[2] + b * b * rm[3];
}
// chroma for a quadrant: 4x4 codes. Honour nibble range and luma lift limit.
static double chroma(MB *m, int q, const float *ut, const float *vt, double lam, int *bytes,
                     int force_dc) {
    int bx = (q & 1) * 4, by = (q >> 1) * 4;
    float tu[16], tv[16], w[32], rm[4] = {0};
    int lim[16], pu[16], pv[16];
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
            int k = j * 4 + i;
            tu[k] = ut[(by + j) * CW + bx + i];
            tv[k] = vt[(by + j) * CW + bx + i];
            float a1 = stepat(tu[k], S_->lu), b1 = stepat(tv[k], S_->lv);
            w[k] = a1 * a1;
            w[16 + k] = b1 * b1;
            rm[2] += w[k] * ALPHA;
            rm[3] += w[16 + k] * ALPHA;
            const u8 *y = &m->y[(by + j) * 32 + (bx + i) * 2];
            int a = y[0] < y[1] ? y[0] : y[1], b = y[16] < y[17] ? y[16] : y[17];
            lim[k] = a < b ? a : b;
            int c = m->pcx[(by + j) * 8 + bx + i];
            pu[k] = c >> 4;
            pv[k] = c & 15;
        }
    double bj = 1e30, bd = 0;
    int bn = -1, bb = 0;
    u8 bi[3] = {0}, bc[16] = {0};
    // two predictors: motion, and flat code
    for (int pass = force_dc ? 1 : 0; pass < 2; pass++) {
        int dc = 0;
        if (pass) {
            float a = 0, b = 0;
            for (int k = 0; k < 16; k++)
                a += tu[k], b += tv[k];
            int du = clampi(lrintf(a / 16), 0, 15), dv = clampi(lrintf(b / 16), 0, 15);
            dc = du << 4 | dv;
            int ml = 255;
            for (int k = 0; k < 16; k++)
                if (lim[k] < ml)
                    ml = lim[k];
            if (MT[dc] > ml) { // nearest admissible flat code
                float best = 1e30;
                for (int c = 0; c < 256; c++)
                    if (MT[c] <= ml) {
                        float x = (c >> 4) - a / 16, y = (c & 15) - b / 16,
                              z = x * x * rm[2] + y * y * rm[3];
                        if (z < best)
                            best = z, dc = c;
                    }
            }
            for (int k = 0; k < 16; k++)
                pu[k] = dc >> 4, pv[k] = dc & 15;
        }
        float r[32];
        float e = 0;
        int ok = 1;
        for (int k = 0; k < 16; k++) {
            float a = tu[k] - pu[k], b = tv[k] - pv[k];
            r[k] = a;
            r[16 + k] = b;
            e += a * a * w[k] + b * b * w[16 + k];
            if (MT[pu[k] << 4 | pv[k]] > lim[k])
                ok = 0;
        }
        rm[0] = rm[1] = 0;
        for (int k = 0; k < 16; k++)
            rm[0] += r[k] / 16, rm[1] += r[16 + k] / 16;
        e += rm[0] * rm[0] * rm[2] + rm[1] * rm[1] * rm[3];
        if (!pass && ok && e * wc < bj) {
            bj = bd = e * wc;
            bn = 0;
            bb = 0;
            for (int k = 0; k < 16; k++)
                bc[k] = pu[k] << 4 | pv[k];
        }
        if (!pass && ok && e * wc < lam)
            break;
        if (pass && !force_dc && bn >= 0 && bj < 2 * lam)
            break;
        // one patch: fine after motion, coarse after a flat code
        struct {
            float d;
            int i;
        } top[8];
        int nn = 0, s1 = pass ? 0 : 1;
        u8 c[16];
        for (int i = 0; i < K; i++) {
            float d = cdist(r, w, rm, s1, i);
            if (nn < 8 || d < top[nn - 1].d) {
                int k = nn < 8 ? nn++ : 7;
                while (k > 0 && top[k - 1].d > d)
                    top[k] = top[k - 1], k--;
                top[k].d = d;
                top[k].i = i;
            }
        }
        double by1 = pass ? 2 : 1;
        for (int a = 0; a < nn; a++) {
            int i = top[a].i, good = 1;
            if (top[a].d * wc + lam * by1 >= bj)
                break;
            for (int k = 0; k < 16; k++) {
                int u = pu[k] + (int)CC[s1][i][k], v = pv[k] + (int)CC[s1][i][16 + k];
                if ((u | v) & ~15 || MT[(u << 4 | v) & 255] > lim[k]) {
                    good = 0;
                    break;
                }
                c[k] = u << 4 | v;
            }
            if (!good)
                continue;
            bj = top[a].d * wc + lam * by1;
            bd = top[a].d * wc;
            bn = pass ? 3 : 1;
            bb = by1;
            bi[0] = pass ? dc : i;
            bi[1] = i;
            memcpy(bc, c, 16);
            break;
        }
        if (!pass && bj > 2 * lam) { // coarse + fine
            nn = 0;
            for (int i = 0; i < K; i++) {
                float d = cdist(r, w, rm, 0, i);
                if (nn < 3 || d < top[nn - 1].d) {
                    int k = nn < 3 ? nn++ : 2;
                    while (k > 0 && top[k - 1].d > d)
                        top[k] = top[k - 1], k--;
                    top[k].d = d;
                    top[k].i = i;
                }
            }
            for (int a = 0; a < nn; a++) {
                int i = top[a].i;
                float r2[32];
                for (int k = 0; k < 32; k++)
                    r2[k] = r[k] - CC[0][i][k];
                float rm2[4] = {rm[0] - CCM[0][i][0], rm[1] - CCM[0][i][1], rm[2], rm[3]};
                struct {
                    float d;
                    int i;
                } t2[4];
                int n2 = 0;
                for (int z = 0; z < K; z++) {
                    float d = cdist(r2, w, rm2, 1, z);
                    if (n2 < 4 || d < t2[n2 - 1].d) {
                        int k = n2 < 4 ? n2++ : 3;
                        while (k > 0 && t2[k - 1].d > d)
                            t2[k] = t2[k - 1], k--;
                        t2[k].d = d;
                        t2[k].i = z;
                    }
                }
                for (int z = 0; z < n2; z++) {
                    if (t2[z].d * wc + lam * 2 >= bj)
                        break;
                    int g = 1;
                    for (int k = 0; k < 16; k++) {
                        int u = pu[k] + (int)(CC[0][i][k] + CC[1][t2[z].i][k]),
                            v = pv[k] + (int)(CC[0][i][16 + k] + CC[1][t2[z].i][16 + k]);
                        if ((u | v) & ~15 || MT[(u << 4 | v) & 255] > lim[k]) {
                            g = 0;
                            break;
                        }
                        c[k] = u << 4 | v;
                    }
                    if (g) {
                        bj = t2[z].d * wc + lam * 2;
                        bd = t2[z].d * wc;
                        bn = 2;
                        bb = 2;
                        bi[0] = i;
                        bi[1] = t2[z].i;
                        memcpy(bc, c, 16);
                        break;
                    }
                }
            }
        }
        if (pass &&
            bn < 0) { // flat code with the all-zero patch (codeword 0 of stage 1 is reserved for it)
            bn = 3;
            bb = 2;
            bi[0] = dc;
            bi[1] = 0;
            bd = e * wc;
            for (int k = 0; k < 16; k++)
                bc[k] = dc;
            bj = bd + 2 * lam;
        }
    }
    m->cn[q] = bn;
    memcpy(m->ci[q], bi, 3);
    for (int j = 0; j < 4; j++)
        memcpy(&m->c[(by + j) * 8 + bx], &bc[j * 4], 4);
    *bytes += bb;
    return bd;
}

// same chroma metric for blocks that are kept as they are
static double cerr(const u8 *c, const float *tu, const float *tv) {
    if (monochrome)
        return 0;
    double D = 0;
    for (int q = 0; q < 4; q++) {
        float mu = 0, mv = 0, wu = 0, wv = 0, e = 0;
        for (int k = 0; k < 16; k++) {
            int x = (q & 1) * 4 + (k & 3), y = (q >> 1) * 4 + (k >> 2);
            float u = tu[y * CW + x], v = tv[y * CW + x], a = u - (c[y * 8 + x] >> 4),
                  b = v - (c[y * 8 + x] & 15);
            float su = stepat(u, S_->lu), sv = stepat(v, S_->lv);
            e += a * a * su * su + b * b * sv * sv;
            mu += a / 16, mv += b / 16, wu += su * su * ALPHA, wv += sv * sv * ALPHA;
        }
        D += e + mu * mu * wu + mv * mv * wv;
    }
    return D * wc;
}
static double chroma4(MB *m, const float *ut, const float *vt, double lam, int force_dc) {
    if (monochrome) {
        // Index zero is neutral. Intra blocks still initialise all four
        // quarters with a flat code and the reserved zero patch.
        memset(m->c, 0, sizeof m->c);
        memset(m->cn, 0, sizeof m->cn);
        if (force_dc) {
            for (int q = 0; q < 4; q++)
                m->cn[q] = 3;
            memset(m->ci, 0, sizeof m->ci);
            m->bytes += 9;
        }
        return 0;
    }
    int b = 0;
    double D = 0;
    for (int q = 0; q < 4; q++)
        D += chroma(m, q, ut, vt, lam, &b, force_dc);
    int any = m->cn[0] | m->cn[1] | m->cn[2] | m->cn[3];
    m->bytes += b + (any ? 1 : 0);
    return D;
}

// Accumulate by row. Each row has one writer and the reduction order stays
// the same even when OpenMP schedules a different worker for the next frame.
static double Ay[MBH][YS][K][17], Ac[MBH][CS][K][33];

static inline int sad16(const u8 *a, const u8 *b, int bs, int *q) {
    __m128i s0 = _mm_setzero_si128(), s1 = s0;
    for (int j = 0; j < 8; j++)
        s0 = _mm_add_epi32(s0, _mm_sad_epu8(_mm_loadu_si128((const __m128i *)(a + j * W)),
                                            _mm_loadu_si128((const __m128i *)(b + j * bs))));
    for (int j = 8; j < 16; j++)
        s1 = _mm_add_epi32(s1, _mm_sad_epu8(_mm_loadu_si128((const __m128i *)(a + j * W)),
                                            _mm_loadu_si128((const __m128i *)(b + j * bs))));
    q[0] = _mm_cvtsi128_si32(s0);
    q[1] = _mm_extract_epi32(s0, 2);
    q[2] = _mm_cvtsi128_si32(s1);
    q[3] = _mm_extract_epi32(s1, 2);
    return q[0] + q[1] + q[2] + q[3];
}
static int ssd(const u8 *a, const u8 *p, int w, int h) {
    int e = 0;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int d = a[j * W + i] - p[j * 16 + i];
            e += d * d;
        }
    return e;
}
#define RX 24
#define RY 20

// Four independent 8x8 vectors need eight motion kernels instead of two.
// Charge a virtual byte cost during mode selection only. The bitstream still
// contains exactly the vectors and patches used by the winning mode.
static int motion_cost;

static void refine(const u8 *ref, const u8 *t, int x, int y, int n, int *mv, int rnd) {
    u8 p[256];
    int bx = mv[0], by = mv[1], best = 1 << 30;
    int cx = bx, cy = by;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            int mx = cx + dx, my = cy + dy;
            if (!mvok(x, y, mx, my, n))
                continue;
            mc(ref, x, y, mx, my, n, n, p, rnd);
            int e = ssd(t, p, n, n);
            if (dx || dy)
                e += n * n / 16; // slight bias to full pel
            if (e < best)
                best = e, bx = mx, by = my;
        }
    mv[0] = bx;
    mv[1] = by;
}

static void finish(MB *m, double lam, const u8 *yt, const float *ut, const float *vt, int M, int dc,
                   int base) {
    m->bytes = base;
    m->D = luma(m, yt, lam, M);
    m->D += chroma4(m, ut, vt, lam, dc);
    m->J = m->D + lam * m->bytes;
}

static u8 *RY_[2], *RC_[2]; // reference pair
static MB *mbs;

static long enc_frame(int f, double lam, int M, int cut, int cut1, u8 *out, int train) {
    const u8 *yt = Yt + (size_t)f * W * H;
    const float *ut = Ut + (size_t)f * CW * CH, *vt = Vt + (size_t)f * CW * CH;
    u8 *cy = RY_[f & 1], *cc = RC_[f & 1];
    const u8 *ry = RY_[~f & 1], *rc = RC_[~f & 1];
    int rnd = f & 1;
#pragma omp parallel for schedule(dynamic, 1)
    for (int r = 0; r < MBH; r++) {
        int last[2] = {0, 0};
        for (int c = 0; c < MBW; c++) {
            int x = c * 16, y = r * 16;
            const u8 *t = yt + y * W + x;
            const float *tu = ut + y / 2 * CW + x / 2, *tv = vt + y / 2 * CW + x / 2;
            MB best, m;
            best.D = best.J = 1e30; // no two-frame predictor right after a cut
            // nop: keep what this buffer already holds
            if (f > 1 && !cut && !cut1) {
                m.type = 0;
                for (int j = 0; j < 16; j++)
                    memcpy(&m.y[j * 16], cy + (y + j) * W + x, 16);
                for (int j = 0; j < 8; j++)
                    memcpy(&m.c[j * 8], cc + (y / 2 + j) * CW + x / 2, 8);
                double D = ssd(t, m.y, 16, 16);
                D += cerr(m.c, tu, tv);
                m.D = D;
                m.J = D + lam * 0.3;
                m.bytes = 0;
                best = m;
            }
            if (f && !cut) {
                // motion search
                int bs = 1 << 30, bq[4] = {1 << 30, 1 << 30, 1 << 30, 1 << 30}, mv[2] = {0, 0},
                    mq[4][2] = {{0}};
                double ls = sqrt(lam) * 1.0;
                for (int dy = -RY; dy <= RY; dy++) {
                    if (y + dy < 0 || y + dy + 16 > H)
                        continue;
                    for (int dx = -RX; dx <= RX; dx++) {
                        if (x + dx < 0 || x + dx + 16 > W)
                            continue;
                        int q[4], s = sad16(t, ry + (y + dy) * W + x + dx, W, q);
                        int pen = (dx * 2 == (last[0] & ~1) && dy * 2 == (last[1] & ~1)) ? 0 : (int)ls;
                        if (!dx && !dy)
                            pen = pen ? ls / 2 : 0;
                        if (s + pen < bs)
                            bs = s + pen, mv[0] = dx * 2, mv[1] = dy * 2;
                        for (int k = 0; k < 4; k++)
                            if (q[k] + (int)ls * (dx || dy) < bq[k])
                                bq[k] = q[k] + (int)ls * (dx || dy), mq[k][0] = dx * 2,
                                mq[k][1] = dy * 2;
                    }
                }
                int cand[4][2], nc = 0;
                cand[nc][0] = 0, cand[nc++][1] = 0;
                if ((last[0] || last[1]) && mvok(x, y, last[0], last[1], 16))
                    cand[nc][0] = last[0], cand[nc++][1] = last[1];
                refine(ry, t, x, y, 16, mv, rnd);
                int dup = 0;
                for (int k = 0; k < nc; k++)
                    dup |= cand[k][0] == mv[0] && cand[k][1] == mv[1];
                if (!dup && mvok(x, y, mv[0], mv[1], 16))
                    cand[nc][0] = mv[0], cand[nc++][1] = mv[1];
                for (int k = 0; k < nc; k++) {
                    MB *b = &m;
                    b->type = 2;
                    for (int q = 0; q < 4; q++)
                        b->mv[q][0] = cand[k][0], b->mv[q][1] = cand[k][1];
                    mc(ry, x, y, cand[k][0], cand[k][1], 16, 16, b->py, rnd);
                    mcc(rc, x / 2, y / 2, cand[k][0], cand[k][1], 8, 8, b->pcx);
                    int same = cand[k][0] == last[0] && cand[k][1] == last[1];
                    if (ssd(t, b->py, 16, 16) > best.D * 6 + 256 * 40 && k + 1 < nc)
                        continue;
                    finish(b, lam, t, tu, tv, M, 0, same ? 1 : 3);
                    // plain copy at zero motion is a skip, runs cost almost nothing
                    if (!cand[k][0] && !cand[k][1]) {
                        int any = 0;
                        for (int q = 0; q < 16; q++)
                            any |= b->yn[q];
                        for (int q = 0; q < 4; q++)
                            any |= b->cn[q];
                        if (!any)
                            b->type = 1, b->J = b->D + lam * 0.3, b->bytes = 0;
                    }
                    if (b->J < best.J)
                        best = *b;
                }
                // four vectors
                int diff = 0;
                for (int k = 0; k < 4; k++) {
                    refine(ry, t + (k >> 1) * 8 * W + (k & 1) * 8, x + (k & 1) * 8, y + (k >> 1) * 8, 8,
                           mq[k], rnd);
                    diff |= mq[k][0] != mq[0][0] || mq[k][1] != mq[0][1];
                }
                if (diff) {
                    int good = 1;
                    m.type = 3;
                    for (int k = 0; k < 4; k++) {
                        int qx = (k & 1) * 8, qy = (k >> 1) * 8;
                        good &= mvok(x + qx, y + qy, mq[k][0], mq[k][1], 8);
                        if (!good)
                            break;
                        m.mv[k][0] = mq[k][0], m.mv[k][1] = mq[k][1];
                        mc(ry, x + qx, y + qy, mq[k][0], mq[k][1], 8, 8, &m.py[qy * 16 + qx], rnd);
                        mcc(rc, (x + qx) / 2, (y + qy) / 2, mq[k][0], mq[k][1], 4, 4,
                            &m.pcx[qy / 2 * 8 + qx / 2]);
                    }
                    if (good) {
                        finish(&m, lam, t, tu, tv, M, 0, 9);
                        m.J += lam * motion_cost;
                        if (m.J < best.J)
                            best = m;
                    }
                }
            }
            // intra: flat 4x4 blocks
            if (cut || !f || best.D > 256 * 60) {
                m.type = 4;
                for (int k = 0; k < 16; k++) {
                    int q = k >> 2, bx = (q & 1) * 8 + (k & 1) * 4,
                        by = (q >> 1) * 8 + ((k >> 1) & 1) * 4, a = 8;
                    for (int j = 0; j < 16; j++)
                        a += t[(by + (j >> 2)) * W + bx + (j & 3)];
                    m.dc[k] = a >> 4;
                    for (int j = 0; j < 4; j++)
                        memset(&m.py[(by + j) * 16 + bx], a >> 4, 4);
                }
                memset(m.pcx, 0, 64);
                finish(&m, lam, t, tu, tv, M, 1, 17);
                if (m.J < best.J)
                    best = m;
            }
            if (best.type == 2 || best.type == 3)
                last[0] = best.mv[3][0], last[1] = best.mv[3][1];
            for (int j = 0; j < 16; j++)
                memcpy(cy + (y + j) * W + x, &best.y[j * 16], 16);
            for (int j = 0; j < 8; j++)
                memcpy(cc + (y / 2 + j) * CW + x / 2, &best.c[j * 8], 8);
            for (int k = 0; k < 64; k++) { // the display subtract must never borrow
                const u8 *a = &best.y[(k >> 3) * 32 + (k & 7) * 2];
                int l = MT[best.c[k]];
                if (a[0] < l || a[1] < l || a[16] < l || a[17] < l) {
                    fprintf(stderr,
                            "lift violation f%d mb%d,%d type %d k%d code %02x lift %d y %d %d %d %d cn "
                            "%d ci %d %d\n",
                            f, c, r, best.type, k, best.c[k], l, a[0], a[1], a[16], a[17],
                            best.cn[(k >> 5) * 2 + ((k & 7) >> 2)],
                            best.ci[(k >> 5) * 2 + ((k & 7) >> 2)][0],
                            best.ci[(k >> 5) * 2 + ((k & 7) >> 2)][1]);
                    exit(1);
                }
            }
            mbs[r * MBW + c] = best;
            if (train && best.type >= 2) {
                for (int b = 0; b < 16; b++) {
                    int q = b >> 2, bx = (q & 1) * 8 + (b & 1) * 4,
                        by = (q >> 1) * 8 + ((b >> 1) & 1) * 4, n = best.yn[b];
                    for (int z = 0; z < n; z++) {
                        int s = YS - n + z;
                        double *a = Ay[r][s][best.yi[b][z]];
                        for (int j = 0; j < 16; j++) {
                            int jx = j & 3, jy = j >> 2;
                            a[j] += (t[(by + jy) * W + bx + jx] - best.y[(by + jy) * 16 + bx + jx]) /
                                        (double)n +
                                    CB[s][best.yi[b][z]][j];
                        }
                        a[16]++;
                    }
                }
                for (int q = 0; q < 4; q++) {
                    int n = best.cn[q], bx = (q & 1) * 4, by = (q >> 1) * 4;
                    for (int z = 0; z < (n == 3 ? 1 : n); z++) {
                        int s = n == 3 ? 0 : n == 1 ? 1 : z, i = n == 3 ? best.ci[q][1] : best.ci[q][z];
                        double *a = Ac[r][s][i];
                        for (int j = 0; j < 16; j++) {
                            int jx = j & 3, jy = j >> 2, cd = best.c[(by + jy) * 8 + bx + jx];
                            a[j] += (tu[(by + jy) * CW + bx + jx] - (cd >> 4)) / (n == 2 ? 2 : 1) +
                                    CC[s][i][j];
                            a[16 + j] += (tv[(by + jy) * CW + bx + jx] - (cd & 15)) / (n == 2 ? 2 : 1) +
                                         CC[s][i][16 + j];
                        }
                        a[32]++;
                    }
                }
            }
        }
    }
    // serialise: row offset table, then one byte stream per MB row
    u8 *base = out, *o = out + MBH * 2;
    for (int r = 0; r < MBH; r++) {
        int off = o - base;
        base[r * 2] = off >> 8;
        base[r * 2 + 1] = off;
        int last[2] = {0, 0};
        for (int c = 0; c < MBW;) {
            MB *m = &mbs[r * MBW + c];
            if (m->type < 2) {
                int n = 1;
                while (n < 16 && c + n < MBW && mbs[r * MBW + c + n].type == m->type)
                    n++;
                *o++ = m->type << 4 | (n - 1);
                c += n;
                continue;
            }
            int cf = m->cn[0] | m->cn[1] | m->cn[2] | m->cn[3], qf = 0;
            for (int q = 0; q < 4; q++)
                if (m->yn[q * 4] | m->yn[q * 4 + 1] | m->yn[q * 4 + 2] | m->yn[q * 4 + 3])
                    qf |= 8 >> q;
            int same = m->type == 2 && m->mv[0][0] == last[0] && m->mv[0][1] == last[1];
            int op = m->type == 4 ? 8 : m->type == 3 ? 6 : same ? 2 : 4;
            *o++ = (op | !!cf) << 4 | qf;
            if (op == 4)
                *o++ = m->mv[0][0], *o++ = m->mv[0][1];
            if (op == 6)
                for (int k = 0; k < 4; k++)
                    *o++ = m->mv[k][0], *o++ = m->mv[k][1];
            if (op == 8)
                for (int k = 0; k < 16; k++)
                    *o++ = m->dc[k];
            if (op != 8)
                last[0] = m->mv[3][0], last[1] = m->mv[3][1];
            for (int q = 0; q < 4; q++) {
                if (!(qf & (8 >> q)))
                    continue;
                int cd = 0, hv = 0;
                for (int k = 0; k < 4; k++) {
                    int n = m->yn[q * 4 + k];
                    if (n > 2)
                        hv = n, n = 3;
                    cd = cd << 2 | n;
                }
                *o++ = cd;
                if (hv)
                    *o++ = hv;
                for (int k = 0; k < 4; k++)
                    for (int s = 0; s < m->yn[q * 4 + k]; s++)
                        *o++ = m->yi[q * 4 + k][s];
            }
            if (cf) {
                *o++ = m->cn[0] << 6 | m->cn[1] << 4 | m->cn[2] << 2 | m->cn[3];
                for (int q = 0; q < 4; q++) {
                    int n = m->cn[q] == 3 ? 2 : m->cn[q];
                    for (int s = 0; s < n; s++)
                        *o++ = m->ci[q][s];
                }
            }
            c++;
        }
    }
    while ((o - base) & 3)
        *o++ = 0;
    return o - base;
}

// ---- codebook training ----
static unsigned rs = 12345;
static unsigned rnd32(void) {
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return rs;
}

static void kmeans(float *v, int n, int dim, float *cb, int iters) {
    if (!n) { // solid colour or a training stage with no residuals
        memset(cb, 0, K * dim * sizeof *cb);
        return;
    }
    float *c = cb;
    // seeds: random picks, energy spread
    for (int i = 0; i < K; i++)
        memcpy(c + i * dim, v + (size_t)(rnd32() % n) * dim, dim * 4);
    int *as = malloc(n * sizeof(int));
    float *ds = malloc(n * sizeof(float));
    for (int it = 0; it < iters; it++) {
#pragma omp parallel for schedule(static)
        for (int i = 0; i < n; i++) {
            const float *x = v + (size_t)i * dim;
            float best = 1e30;
            int b = 0;
            for (int k = 0; k < K; k++) {
                __m256 s = _mm256_setzero_ps();
                for (int d = 0; d < dim; d += 8) {
                    __m256 z = _mm256_sub_ps(_mm256_loadu_ps(x + d), _mm256_loadu_ps(c + k * dim + d));
                    s = _mm256_fmadd_ps(z, z, s);
                }
                float t[8];
                _mm256_storeu_ps(t, s);
                float e = t[0] + t[1] + t[2] + t[3] + t[4] + t[5] + t[6] + t[7];
                if (e < best)
                    best = e, b = k;
            }
            as[i] = b;
            ds[i] = best;
        }
        double *sum = calloc(K * dim, 8), *err = calloc(K, 8);
        int *cnt = calloc(K, 4);
        for (int i = 0; i < n; i++) {
            cnt[as[i]]++;
            err[as[i]] += ds[i];
            for (int d = 0; d < dim; d++)
                sum[as[i] * dim + d] += v[(size_t)i * dim + d];
        }
        for (int k = 0; k < K; k++)
            if (cnt[k])
                for (int d = 0; d < dim; d++)
                    c[k * dim + d] = sum[k * dim + d] / cnt[k];
        for (int k = 0; k < K; k++)
            if (cnt[k] < n / K / 20 + 1) {
                int w = 0;
                for (int j = 0; j < K; j++)
                    if (err[j] > err[w])
                        w = j;
                for (int d = 0; d < dim; d++)
                    c[k * dim + d] = c[w * dim + d] * 1.05f + ((int)(rnd32() % 100) - 50) * 0.01f;
                err[w] *= 0.5;
            }
        free(sum), free(err), free(cnt);
    }
    // leave residuals behind for the next stage
    for (int i = 0; i < n; i++)
        for (int d = 0; d < dim; d++)
            v[(size_t)i * dim + d] -= c[as[i] * dim + d];
    free(as), free(ds);
}

static void initial(const int *cuts) {
    // open loop residuals: integer motion against the previous source frame
    int cap = 220000, n = 0, nc = 0;
    float *v = malloc((size_t)cap * 16 * 4), *vc = malloc((size_t)cap / 2 * 32 * 4);
    for (int f = 1; f < NF && n < cap - 5000; f += 1 + NF / 90) {
        const u8 *a = Yt + (size_t)f * W * H, *b = Yt + (size_t)(f - 1) * W * H;
        for (int r = 0; r < MBH; r++)
            for (int c = 0; c < MBW; c++) {
                int x = c * 16, y = r * 16, bs = 1 << 30, bx = 0, by = 0, q[4];
                for (int dy = -8; dy <= 8; dy++)
                    for (int dx = -12; dx <= 12; dx++) {
                        if (x + dx < 0 || y + dy < 0 || x + dx + 16 > W || y + dy + 16 > H)
                            continue;
                        int s = sad16(a + y * W + x, b + (y + dy) * W + x + dx, W, q);
                        if (s < bs)
                            bs = s, bx = dx, by = dy;
                    }
                for (int k = 0; k < 16 && n < cap; k++) {
                    int X = x + (k & 3) * 4, Y = y + (k >> 2) * 4;
                    float e = 0, t[16];
                    int in = cuts[f] || rnd32() % 12 == 0;
                    float m = 0;
                    for (int j = 0; j < 16; j++)
                        m += a[(Y + (j >> 2)) * W + X + (j & 3)] / 16.0f;
                    for (int j = 0; j < 16; j++) {
                        int A = a[(Y + (j >> 2)) * W + X + (j & 3)];
                        t[j] = in ? A - m : A - b[(Y + by + (j >> 2)) * W + X + bx + (j & 3)];
                        e += t[j] * t[j];
                    }
                    if (e < 16)
                        continue;
                    memcpy(v + (size_t)n++ * 16, t, 64);
                }
                for (int k = 0; k < 4 && nc < cap / 2; k++) {
                    int X = x / 2 + (k & 1) * 4, Y = y / 2 + (k >> 1) * 4;
                    const float *u0 = Ut + (size_t)f * CW * CH, *v0 = Vt + (size_t)f * CW * CH;
                    const float *u1 = u0 - CW * CH, *v1 = v0 - CW * CH;
                    float t[32], e = 0, mu = 0, mv = 0;
                    int in = rnd32() % 3 == 0;
                    for (int j = 0; j < 16; j++)
                        mu += u0[(Y + (j >> 2)) * CW + X + (j & 3)] / 16,
                            mv += v0[(Y + (j >> 2)) * CW + X + (j & 3)] / 16;
                    for (int j = 0; j < 16; j++) {
                        int o = (Y + (j >> 2)) * CW + X + (j & 3),
                            oy = clampi(Y + by / 2 + (j >> 2), 0, CH - 1) * CW +
                                 clampi(X + bx / 2 + (j & 3), 0, CW - 1);
                        t[j] = u0[o] - (in ? rintf(mu) : rintf(u1[oy]));
                        t[16 + j] = v0[o] - (in ? rintf(mv) : rintf(v1[oy]));
                        e += t[j] * t[j] + t[16 + j] * t[16 + j];
                    }
                    if (e < 4)
                        continue;
                    memcpy(vc + (size_t)nc++ * 32, t, 128);
                }
            }
    }
    fprintf(stderr, "training vectors: luma %d chroma %d\n", n, nc);
    static float c[K * 32];
    float *v2 = malloc((size_t)cap * 2 * 16 * 4);
    int left = 0;
    for (int s = 0; s < YS; s++) {
        int m = left; // residue of the coarser book is already at the front
        for (int i = 0; i < n; i++) {
            float e = 0;
            for (int j = 0; j < 16; j++)
                e += v[i * 16 + j] * v[i * 16 + j];
            e = sqrtf(e / 16);
            if (e >= TH[s] && (!s || e < TH[s - 1]))
                memcpy(v2 + (size_t)m++ * 16, v + i * 16, 64);
        }
        kmeans(v2, m, 16, c, 12);
        left = m < cap ? m : cap;
        for (int i = 0; i < K * 16; i++)
            CB[s][i / 16][i % 16] = lrintf(c[i]);
    }
    free(v2);
    v2 = malloc((size_t)nc * 32 * 4);
    memcpy(v2, vc, (size_t)nc * 32 * 4);
    kmeans(v2, nc, 32, c, 12);
    for (int i = 0; i < K * 32; i++)
        CC[0][i / 32][i % 32] = rintf(c[i]);
    kmeans(v2, nc, 32, c, 12);
    for (int i = 0; i < K * 32; i++)
        CC[1][i / 32][i % 32] = rintf(c[i]);
    free(v2);
    memset(CC[0][0], 0, 128);
    norms();
    free(v), free(vc);
}

static void update(void) {
    int dead = 0;
    for (int s = 0; s < YS; s++) {
        double cnt[K], tot = 0;
        for (int i = 0; i < K; i++) {
            double a[17] = {0};
            for (int t = 0; t < MBH; t++)
                for (int j = 0; j < 17; j++)
                    a[j] += Ay[t][s][i][j];
            cnt[i] = a[16];
            tot += a[16];
            if (a[16] > 0)
                for (int j = 0; j < 16; j++)
                    CB[s][i][j] = lrint(a[j] / a[16]);
        }
        for (int i = 0; i < K; i++)
            if (cnt[i] < tot / K / 12) {
                int w = 0;
                for (int j = 0; j < K; j++)
                    if (cnt[j] > cnt[w])
                        w = j;
                for (int j = 0; j < 16; j++)
                    CB[s][i][j] = lrint(CB[s][w][j] * 1.3) + (int)(rnd32() % 3) - 1;
                cnt[w] *= 0.5;
                cnt[i] = cnt[w];
                dead++;
            }
    }
    for (int s = 0; s < CS; s++) {
        double cnt[K], tot = 0;
        for (int i = 0; i < K; i++) {
            double a[33] = {0};
            for (int t = 0; t < MBH; t++)
                for (int j = 0; j < 33; j++)
                    a[j] += Ac[t][s][i][j];
            cnt[i] = a[32];
            tot += a[32];
            if (a[32] > 0)
                for (int j = 0; j < 32; j++)
                    CC[s][i][j] = rint(a[j] / a[32]);
        }
        for (int i = 0; i < K; i++)
            if (cnt[i] < tot / K / 12) {
                int w = 0;
                for (int j = 0; j < K; j++)
                    if (cnt[j] > cnt[w])
                        w = j;
                for (int j = 0; j < 32; j++)
                    CC[s][i][j] = CC[s][w][j] + (rnd32() % 4 == 0 ? (int)(rnd32() % 3) - 1 : 0);
                cnt[w] *= 0.5;
                cnt[i] = cnt[w];
                dead++;
            }
    }
    memset(CC[0][0], 0, 128);
    fprintf(stderr, "  reseeded %d\n", dead);
    norms();
}

static int X0 = 0, Y0 = 0, X1 = W, Y1 = H; // the picture without its black bars

// Black bars are measured here and blanked by the console's window hardware, so they cost nothing and
// stay clean.
static void bars(void) {
    int row[H] = {0}, col[W] = {0};
#pragma omp parallel for reduction(| : row[ : H], col[ : W])
    for (int f = 0; f < NF; f++)
        for (int j = 0; j < H; j++)
            for (int i = 0; i < W; i++) {
                const u8 *p = rgb + ((size_t)f * H * W + j * W + i) * 3;
                if (p[0] > 12 || p[1] > 12 || p[2] > 12)
                    row[j] = col[i] = 1;
            }
    while (Y0 < H && !row[Y0])
        Y0++;
    if (Y0 == H) {
        Y0 = 0;
        return;
    } // nothing but black
    while (!row[Y1 - 1])
        Y1--;
    while (!col[X0])
        X0++;
    while (!col[X1 - 1])
        X1--;
    if (X0 || Y0 || X1 < W || Y1 < H)
        fprintf(stderr, "picture %d,%d to %d,%d, the rest is blanked\n", X0, Y0, X1, Y1);
    // Blocks on the edge continue the picture under the bar, which is cheaper than coding the edge.
#pragma omp parallel for
    for (int f = 0; f < NF; f++) {
        u8 *y = Yt + (size_t)f * W * H;
        float *c[2] = {Ut + (size_t)f * CW * CH, Vt + (size_t)f * CW * CH};
        for (int j = Y0; j < Y1; j++) {
            for (int i = X0 & ~15; i < X0; i++)
                y[j * W + i] = y[j * W + X0];
            for (int i = X1; i & 15; i++)
                y[j * W + i] = y[j * W + X1 - 1];
        }
        for (int j = Y0 & ~15; j < Y0; j++)
            memcpy(y + j * W, y + Y0 * W, W);
        for (int j = Y1; j & 15; j++)
            memcpy(y + j * W, y + (Y1 - 1) * W, W);
        for (int k = 0; k < 2; k++) {
            int x0 = X0 / 2, x1 = (X1 + 1) / 2, y0 = Y0 / 2, y1 = (Y1 + 1) / 2;
            for (int j = y0; j < y1; j++) {
                for (int i = x0 & ~7; i < x0; i++)
                    c[k][j * CW + i] = c[k][j * CW + x0];
                for (int i = x1; i & 7; i++)
                    c[k][j * CW + i] = c[k][j * CW + x1 - 1];
            }
            for (int j = y0 & ~7; j < y0; j++)
                memcpy(c[k] + j * CW, c[k] + y0 * CW, CW * 4);
            for (int j = y1; j & 7; j++)
                memcpy(c[k] + j * CW, c[k] + (y1 - 1) * CW, CW * 4);
        }
    }
}

// Keep prediction and patch selection fixed. Fit only the display tables,
// after the last frame in each scene has been encoded.
static LiftSamples samples[256];

static void observe(const u8 *y, const u8 *c, const u8 *src, int first) {
    if (first) {
        memset(samples, 0, sizeof samples);
        for (int i = 0; i < 256; i++)
            samples[i].limit = 127;
    }
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            int pos = j * W + i, v = y[pos];
            LiftSamples *s = &samples[c[(j >> 1) * CW + (i >> 1)]];
            if (v < s->limit)
                s->limit = v; // packed subtraction must work behind the bars too
            if (i < X0 || i >= X1 || j < Y0 || j >= Y1)
                continue;
            LiftBin *b = &s->bin[v];
            b->n++;
            for (int k = 0; k < 3; k++)
                b->sum[k] += src[3 * pos + k];
        }
}

static void show(const u8 *y, const u8 *c, u8 *o) {
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            if (i < X0 || i >= X1 || j < Y0 || j >= Y1) {
                *o++ = 0, *o++ = 0, *o++ = 0;
                continue;
            }
            int cd = c[(j >> 1) * CW + (i >> 1)], w = paly(y[j * W + i] - MT[cd]);
            for (int k = 0; k < 3; k++)
                *o++ = clampi(w + PC[cd][k], 0, 255);
        }
}

static double dn[5][YS + 1], de[5][YS + 1];
static double psnr(double e, double n) {
    return 10 * log10(255.0 * 255.0 * n / e);
}

int main(int ac, char **av) {
    if (ac < 6) {
        fprintf(stderr, "enc src.rgb frames KB/s(video) passes outprefix [fps=24] [firstcb] [lambda]\n");
        return 1;
    }
    if (getenv("WC"))
        wc = atof(getenv("WC"));
    if (getenv("AL"))
        ALPHA = atof(getenv("AL"));
    if (getenv("YM"))
        YMIN = atoi(getenv("YM"));
    NF = atoi(av[2]);
    double target = atof(av[3]) * 1000;
    int passes = atoi(av[4]);
    double fps = ac > 6 ? atof(av[6]) : 24;
    motion_cost = getenv("MOTION_COST") ? atoi(getenv("MOTION_COST")) : 0;
    const char *cbin = ac > 7 ? av[7] : 0;
    // A feature can use one trained book across separately encoded spans.
    // Zero training passes keep that book fixed and use a common full window.
    int fixed = cbin && !passes;
    double lam = ac > 8 ? atof(av[8]) : 300;
    size_t fs = W * H * 3;
    if (NF <= 0 || target <= 0 || passes < 0 || !(lam > 0 && lam <= 1e8)) {
        fprintf(stderr, "Need frames, a positive video budget and a valid search cost\n");
        return 1;
    }
    rgb = malloc(fs * NF);
    FILE *fp = fopen(av[1], "rb");
    if (!fp || !rgb || fread(rgb, fs, NF, fp) != (size_t)NF) {
        fprintf(stderr, "Cannot read %d RGB frames from %s\n", NF, av[1]);
        return 1;
    }
    fclose(fp);
    Yt = malloc((size_t)NF * W * H);
    Ut = malloc((size_t)NF * CW * CH * 4);
    Vt = malloc((size_t)NF * CW * CH * 4);
    int *cuts = calloc(NF + 1, 4);
    float *cbf = Ut, *crf = Vt;
    int color = 0;
#pragma omp parallel for reduction(| : color)
    for (int f = 0; f < NF; f++) {
        const u8 *s = rgb + fs * f;
        u8 *y = Yt + (size_t)f * W * H;
        for (int j = 0; j < H; j++)
            for (int i = 0; i < W; i++) {
                const u8 *p = s + (j * W + i) * 3;
                color |= (p[0] ^ p[1]) | (p[1] ^ p[2]);
                y[j * W + i] = (u8)lrint(PED + YSC * (0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]));
            }
        for (int j = 0; j < CH; j++)
            for (int i = 0; i < CW; i++) {
                double r = 0, g = 0, b = 0;
                for (int k = 0; k < 4; k++) {
                    const u8 *p = s + ((j * 2 + (k >> 1)) * W + i * 2 + (k & 1)) * 3;
                    r += p[0], g += p[1], b += p[2];
                }
                r /= 4, g /= 4, b /= 4;
                double Y = 0.299 * r + 0.587 * g + 0.114 * b;
                cbf[(size_t)f * CW * CH + j * CW + i] = (b - Y) / 1.772;
                crf[(size_t)f * CW * CH + j * CW + i] = (r - Y) / 1.402;
            }
    }
    monochrome = !color;
    if (!fixed)
        bars();
    // A cut is a spike in the frame difference against its neighbours. Steady fast motion or a flash is
    // not one.
    double *df = calloc(NF + 1, 8);
#pragma omp parallel for
    for (int f = 1; f < NF; f++) {
        long d = 0;
        for (int i = 0; i < W * H; i += 3)
            d += abs(Yt[(size_t)f * W * H + i] - Yt[(size_t)(f - 1) * W * H + i]);
        df[f] = d / (W * H / 3.0);
    }
    for (int f = 1, last = -99; f < NF; f++) {
        double nb[12];
        int n = 0, peak = 1;
        for (int k = -6; k <= 6; k++) {
            if (!k || f + k < 1 || f + k >= NF)
                continue;
            if (abs(k) <= 3 && df[f + k] > df[f])
                peak = 0;
            int j = n++;
            for (; j && nb[j - 1] > df[f + k]; j--)
                nb[j] = nb[j - 1];
            nb[j] = df[f + k];
        }
        if (df[f] <= 22 || !peak || f - last < 8 || (n && df[f] <= 2.2 * nb[n / 2]))
            continue;
        cuts[f] = 1, last = f;
        fprintf(stderr, "cut at %d (%.1f)\n", f, df[f]);
    }
    free(df);
    int *sc = calloc(NF, 4);
    int count = 1;
    for (int f = 1; f < NF; f++)
        count += cuts[f];
    scenes = calloc(count, sizeof *scenes);
    if (!scenes)
        return 1;
    nsc = 0;
    for (int f = 0; f < NF;) {
        int e = f + 1;
        while (e < NF && !cuts[e])
            e++;
        Scene *s = &scenes[nsc];
        size_t o = (size_t)f * CW * CH, m = (size_t)(e - f) * CW * CH;
        double mb = 0, mr = 0, bb = 0, rr = 0, br = 0;
        for (size_t i = o; i < o + m; i++)
            mb += cbf[i], mr += crf[i];
        mb /= m, mr /= m;
        for (size_t i = o; i < o + m; i++)
            bb += (cbf[i] - mb) * (cbf[i] - mb), rr += (crf[i] - mr) * (crf[i] - mr),
                br += (cbf[i] - mb) * (crf[i] - mr);
        double th = 0.5 * atan2(2 * br, bb - rr);
        s->co = cos(th), s->si = sin(th);
#pragma omp parallel for
        for (size_t i = o; i < o + m; i++) {
            float a = cbf[i] * s->co + crf[i] * s->si, b = -cbf[i] * s->si + crf[i] * s->co;
            Ut[i] = a, Vt[i] = b;
        }
        int n = m / 5;
        float *x = malloc(n * 4);
        for (int i = 0; i < n; i++)
            x[i] = Ut[o + (size_t)i * 5];
        levels(x, n, s->lu);
        for (int i = 0; i < n; i++)
            x[i] = Vt[o + (size_t)i * 5];
        levels(x, n, s->lv);
        free(x);
        palette(s);
        if (monochrome) {
            s->mt[0] = 0;
            memset(s->pc[0], 0, 3);
        }
#pragma omp parallel for
        for (size_t i = o; i < o + m; i++)
            Ut[i] = toidx(Ut[i], s->lu), Vt[i] = toidx(Vt[i], s->lv);
        fprintf(stderr, "scene %d frames %d..%d axis %.0f deg, u %.0f..%.0f v %.0f..%.0f\n", nsc, f,
                e - 1, th * 57.3, s->lu[0], s->lu[15], s->lv[0], s->lv[15]);
        for (int i = f; i < e; i++)
            sc[i] = nsc;
        nsc++;
        f = e;
    }
    for (int k = 0; k < 2; k++)
        RY_[k] = calloc(1, W * H + 64), RC_[k] = calloc(1, CW * CH + 64);
    mbs = malloc(sizeof(MB) * NMB);
    if (cbin) {
        FILE *g = fopen(cbin, "rb");
        if (!g || fread(CB, 1, sizeof CB, g) != sizeof CB || fread(CC, 1, sizeof CC, g) != sizeof CC)
            return 1;
        fclose(g);
        norms();
    } else
        initial(cuts);
    u8 gray[256];
    for (int i = 0; i < 256; i++)
        gray[i] = paly(i);
    // Budget one stereo block and the chunk header per frame. The first
    // chunk also has four blocks of audio lead and every scene has a table.
    int spf = getenv("SPF") ? atoi(getenv("SPF")) : 1344;
    double per = 290000 / fps - (spf + 8) - 8, plam = 0, prate = 0;
    u8 *buf = malloc(1 << 20);
    long *size = malloc(sizeof(long) * NF);
    for (int p = 0, extra = 0; p <= passes; p++) {
        int final = p == passes,
            deep = p >=
                   passes - 1; // the last training pass searches like the final one, so its rate holds
        memset(Ay, 0, sizeof Ay);
        memset(Ac, 0, sizeof Ac);
        long tot = 0;
        double t0 = omp_get_wtime();
        // The player's buffer: 160 KB loaded at the start, 512 KB at most. A double speed drive brings
        // 300 KB/s, so count on 290 less the sound, and spend less on a frame only when the buffer is
        // really running down.
        const double cap = 470000, low = 90000;
        double ey = 0, erg = 0;
        int64_t saved = 0;
        FILE *os = 0, *rs_ = 0, *yc = 0;
        char nm[256];
        if (final) {
            snprintf(nm, 256, "%s.vid", av[5]);
            os = fopen(nm, "wb");
            snprintf(nm, 256, "%s.rgb", av[5]);
            rs_ = fopen(nm, "wb");
            snprintf(nm, 256, "%s.yc",
                     av[5]); // decoded planes, for bit exact checks against the console
            yc = fopen(nm, "w+b");
            if (!os || !rs_ || !yc) {
                perror("opening encoder output");
                return 1;
            }
        }
        long hist[5] = {0}, atoms = 0;
        double bufb = 150000 - 4 * (spf + 8), minb = bufb;
        for (int f = 0; f < NF; f++) {
            double l = lam;
            if (bufb < low)
                l *= pow(2.0, (low - bufb) / 30000);
            S_ = &scenes[sc[f]];
            size[f] = enc_frame(f, l, deep ? 4 : 2, cuts[f], f && cuts[f - 1], buf, !final);
            tot += size[f];
            bufb += per - size[f] - (!f || cuts[f] ? 1280 : 0);
            if (bufb > cap)
                bufb = cap;
            if (bufb < minb)
                minb = bufb;
            for (int k = 0; k < NMB; k++) {
                hist[mbs[k].type]++;
                if (mbs[k].type > 1)
                    for (int j = 0; j < 16; j++)
                        atoms += mbs[k].yn[j];
            }
            const u8 *y = RY_[f & 1], *yt = Yt + (size_t)f * W * H;
            if (final && getenv("DBG"))
                for (int k = 0; k < NMB; k++)
                    for (int b = 0; b < 16; b++) {
                        int q = b >> 2, X = (k % MBW) * 16 + (q & 1) * 8 + (b & 1) * 4,
                            Y = (k / MBW) * 16 + (q >> 1) * 8 + ((b >> 1) & 1) * 4, e = 0;
                        for (int j = 0; j < 16; j++) {
                            int z = y[(Y + (j >> 2)) * W + X + (j & 3)] -
                                    yt[(Y + (j >> 2)) * W + X + (j & 3)];
                            e += z * z;
                        }
                        int n = mbs[k].type > 1 ? mbs[k].yn[b] : 0;
                        dn[mbs[k].type][n]++, de[mbs[k].type][n] += e;
                    }
            for (int i = 0; i < W * H; i++)
                ey += (y[i] - yt[i]) * (y[i] - yt[i]);
            if (final) {
                observe(y, RC_[f & 1], rgb + fs * f, !f || cuts[f]);
                if (f + 1 == NF || cuts[f + 1])
                    for (int i = 0; i < 256; i++)
                        saved += fit_entry(&samples[i], gray, &MT[i], PC[i]);
                fwrite(y, 1, W * H, yc), fwrite(RC_[f & 1], 1, CW * CH, yc);
                u8 h[4] = {size[f] >> 24, size[f] >> 16, size[f] >> 8, size[f]};
                fwrite(h, 1, 4, os);
                fwrite(buf, 1, size[f], os);
            }
        }
        double rate = tot * fps / NF;
        fprintf(stderr,
                "pass %d lam %.0f rate %.1f KB/s  Y %.2f dB  minbuf %.0fK  nop %.1f%% skip %.1f%% i16 "
                "%.1f%% i8 %.1f%% intra %.1f%% atoms/frame %.0f  %.1fs\n",
                p, lam, rate / 1000, psnr(ey / (YSC * YSC), (double)NF * W * H), minb / 1000,
                100.0 * hist[0] / NF / NMB, 100.0 * hist[1] / NF / NMB, 100.0 * hist[2] / NF / NMB,
                100.0 * hist[3] / NF / NMB, 100.0 * hist[4] / NF / NMB, atoms / (double)NF,
                omp_get_wtime() - t0);
        if (final) {
            if (getenv("DBG"))
                for (int t = 0; t < 5; t++)
                    for (int n = 0; n <= YS; n++)
                        if (dn[t][n])
                            fprintf(stderr,
                                    "type %d atoms %d: %.2f%% of blocks, mean SSE %.0f, share of error "
                                    "%.1f%%\n",
                                    t, n, 100 * dn[t][n] / (16.0 * NMB * NF), de[t][n] / dn[t][n],
                                    100 * de[t][n] / ey);
            // One sequential read avoids keeping another copy of the entire film.
            static u8 o[W * H * 3], planes[W * H + CW * CH];
            if (fseek(yc, 0, SEEK_SET))
                return 1;
            for (int f = 0; f < NF; f++) {
                S_ = &scenes[sc[f]];
                if (fread(planes, 1, sizeof planes, yc) != sizeof planes)
                    return 1;
                show(planes, planes + W * H, o);
                if (fwrite(o, 1, sizeof o, rs_) != sizeof o)
                    return 1;
                const u8 *s = rgb + fs * f;
                for (size_t i = 0; i < fs; i++)
                    erg += (o[i] - s[i]) * (double)(o[i] - s[i]);
            }
            fprintf(stderr, "RGB PSNR %.3f dB before palette fit, %.3f dB after\n",
                    psnr(erg + saved, (double)NF * fs), psnr(erg, (double)NF * fs));
            fclose(os), fclose(rs_), fclose(yc);
            snprintf(nm, 256, "%s.cb", av[5]);
            FILE *g = fopen(nm, "wb");
            fwrite(CB, 1, sizeof CB, g), fwrite(CC, 1, sizeof CC, g);
            fclose(g);
            snprintf(nm, 256, "%s.hdr", av[5]);
            g = fopen(nm, "wb");
            // tables for the player: palettes, lift, packed patches (big endian)
            u8 z[4];
#define B32(v)                                                                                         \
    (z[0] = (u32)(v) >> 24, z[1] = (u32)(v) >> 16, z[2] = (u32)(v) >> 8, z[3] = (u32)(v),              \
     fwrite(z, 1, 4, g))
            for (int i = 0; i < 256; i++) {
                int v = gray[i];
                B32(v << 16 | v << 8 | v);
            }
            for (int s = 0; s < YS; s++)
                for (int i = 0; i < K; i++)
                    for (int j = 0; j < 16; j += 4) {
                        u32 v = 0;
                        for (int k = 0; k < 4; k++)
                            v = v * 256 + (u32)(int)CB[s][i][j + k];
                        B32(v);
                    }
            for (int s = 0; s < CS; s++)
                for (int i = 0; i < K; i++)
                    for (int j = 0; j < 16; j += 4) {
                        u32 v = 0;
                        for (int k = 0; k < 4; k++)
                            v = v * 256 + (u32)((int)CC[s][i][j + k] * 16 + (int)CC[s][i][16 + j + k]);
                        B32(v);
                    }
            fclose(g);
            snprintf(nm, 256, "%s.scn", av[5]); // per scene: first frame, chroma palette, lift table
            g = fopen(nm, "wb");
            for (int f = 0; f < NF; f++)
                if (!f || cuts[f]) {
                    S_ = &scenes[sc[f]];
                    B32(f);
                    for (int i = 0; i < 256; i++)
                        B32(PC[i][2] << 16 | PC[i][1] << 8 | PC[i][0]);
                    for (int i = 0; i < 256; i += 4)
                        B32((u32)MT[i] << 24 | MT[i + 1] << 16 | MT[i + 2] << 8 | MT[i + 3]);
                }
            fclose(g);
            snprintf(nm, 256, "%s.box", av[5]);
            g = fopen(nm, "w");
            // The optional tag guarantees that every decoded chroma byte is zero.
            fprintf(g, "%d %d %d %d%s\n", X0, Y0, X1, Y1, monochrome ? " Y" : "");
            fclose(g);
            snprintf(nm, 256, "%s.sizes", av[5]);
            g = fopen(nm, "w");
            for (int f = 0; f < NF; f++)
                fprintf(g, "%ld\n", size[f]);
            fclose(g);
        } else {
            update();
            // steer lambda toward the target rate in the log domain, along the slope seen between the
            // last two passes
            double e = log(rate / target), slope = -1 / 1.5;
            if (p && fabs(log(lam / plam)) > 0.05)
                slope = fmin(-0.3, fmax(-1.2, log(rate / prate) / log(lam / plam)));
            plam = lam, prate = rate;
            lam *= exp(fmin(1.2, fmax(-1.2, -e / slope)));
            if (lam < 3)
                lam = 3;
            if (p == passes - 1 && extra < 4 && (e > 0.015 || (e < -0.06 && lam > 3 && minb > low)))
                passes++, extra++; // not on budget yet
        }
    }
    return 0;
}
