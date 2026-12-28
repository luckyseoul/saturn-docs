// Every kernel against plain C, on the machine itself.
#include "player.h"
void worker(void) {
    for (;;) {
    }
}
static u32 seed = 1;
static u32 rnd(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
static u8 *const ref = (u8 *)0x06020000;
static u8 out[256];
#define FAIL(code)                                                                                     \
    do {                                                                                               \
        TRACE[1] = 0xbad00000 | (code);                                                                \
        TRACE[2] = tests;                                                                              \
        for (;;) {                                                                                     \
        }                                                                                              \
    } while (0)
int main(void) {
    int tests = 0;
    TRACE[0] = 1, TRACE[1] = 0;
    for (int i = 0; i < W * H; i++)
        ref[i] = rnd();
    for (int big = 0; big < 2; big++)
        for (int rd = 0; rd < 2; rd++)
            for (int h = 0; h < 4; h++)
                for (int a = 0; a < 4; a++) {
                    int n = big ? 16 : 8;
                    const u8 *s = ref + 5 * W + 40 + a;
                    (big ? mc16 : mc8)[rd][h][a](s - a, SCRY, W - n - ((a | (h & 1)) ? 4 : 0), n);
                    for (int y = 0; y < n; y++)
                        for (int x = 0; x < n; x++) {
                            const u8 *q = s + y * W + x;
                            int v = h == 0   ? q[0]
                                    : h == 1 ? (q[0] + q[1] + rd) >> 1
                                    : h == 2
                                        ? (q[0] + q[W] + rd) >> 1
                                        : (((q[0] + q[1]) >> 1) + ((q[W] + q[W + 1]) >> 1) + 1) >> 1;
                            if (((u8 *)SCRY)[y * 16 + x] != v)
                                FAIL(big << 12 | rd << 8 | h << 4 | a);
                        }
                    tests++;
                }
    for (int big = 0; big < 2; big++)
        for (int a = 0; a < 4; a++) {
            int n = big ? 8 : 4;
            const u8 *s = ref + 5 * CW + 40 + a;
            (big ? cc8 : cc4)[a](s - a, SCRC, CW - n - (a ? 4 : 0), n);
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++)
                    if (((u8 *)SCRC)[y * 8 + x] != s[y * CW + x])
                        FAIL(0x20000 | big << 4 | a);
            tests++;
        }
    // patches: any words will do, the adds are plain 32-bit
    u32 *book = (u32 *)0x06010000;
    for (int i = 0; i < 8192; i++)
        book[i] = rnd();
    const u32 *yend = book + 6 * 1024, *cb = yend;
    static u8 st[256];
    for (int t = 0; t < 200; t++) {
        u32 y0[64], c0[16];
        for (int i = 0; i < 64; i++)
            SCRY[i] = y0[i] = rnd();
        for (int i = 0; i < 16; i++)
            SCRC[i] = c0[i] = rnd();
        int quads = rnd() & 15, code = 0, len = 0;
        for (int q = 0; q < 4; q++) {
            if (!(quads & (8 >> q)))
                continue;
            int hv = 3 + (rnd() >> 8) % 4, any = 0;
            code = rnd() & 255;
            st[len++] = code;
            for (int k = 0; k < 4; k++)
                any |= ((code >> (k * 2)) & 3) == 3;
            if (any)
                st[len++] = hv;
            for (int k = 0; k < 4; k++) {
                int c = (code >> (6 - k * 2)) & 3, n = c == 3 ? hv : c;
                u32 *d = y0 + (q >> 1) * 32 + (q & 1) * 2 + (k >> 1) * 16 + (k & 1);
                for (int z = 0; z < n; z++) {
                    int i = rnd() & 255;
                    st[len++] = i;
                    const u32 *b = yend - (n - z) * 1024 + i * 4;
                    for (int j = 0; j < 4; j++)
                        d[j * 4] += b[j];
                }
            }
        }
        if (patch_y(st, SCRY, yend, quads) != st + len)
            FAIL(0x30000 | quads);
        code = rnd() & 255;
        for (int i = 0; i < 64; i++)
            if (SCRY[i] != y0[i])
                FAIL(0x40000 | code);
        len = 0;
        st[len++] = code;
        for (int k = 0; k < 4; k++) {
            int c = (code >> (6 - k * 2)) & 3;
            u32 *d = c0 + (k >> 1) * 8 + (k & 1);
            if (!c)
                continue;
            if (c == 3) {
                int v = rnd() & 255;
                st[len++] = v;
                for (int j = 0; j < 4; j++)
                    d[j * 2] = v * 0x01010101u;
            }
            if (c >= 2) {
                int i = rnd() & 255;
                st[len++] = i;
                for (int j = 0; j < 4; j++)
                    d[j * 2] += cb[i * 4 + j];
            }
            if (c <= 2) {
                int i = rnd() & 255;
                st[len++] = i;
                for (int j = 0; j < 4; j++)
                    d[j * 2] += cb[1024 + i * 4 + j];
            }
        }
        if (patch_c(st, SCRC, cb) != st + len)
            FAIL(0x50000 | code);
        for (int i = 0; i < 16; i++)
            if (SCRC[i] != c0[i])
                FAIL(0x60000 | code);
        tests++;
    }
    // block writer
    static u8 lift[256];
    for (int i = 0; i < 256; i++)
        lift[i] = rnd() & 127;
    lift_table(lift);
    u8 *cy = (u8 *)0x06040000, *cc = (u8 *)0x06060000;
    V2(0) = 0;
    for (int t = 0; t < 3; t++) {
        const u8 *ys = t ? ref + 16 : (u8 *)SCRY, *cs = t ? ref + 0x4008 : (u8 *)SCRC;
        int s = t ? W : 16, c = t ? CW : 8;
        for (int i = 0; i < 64; i++)
            SCRY[i] = rnd() | 0x80808080;
        for (int i = 0; i < 16; i++)
            SCRC[i] = rnd();
        for (int i = 0; i < W * 18; i++)
            ref[i] |= 128;
        Dst d = {cy + 32, cc + 16, 0x25e00020, 0x25e40010};
        if (t == 2) {
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++)
                    d.y[y * W + x] = ys[y * s + x];
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++)
                    d.c[y * CW + x] = cs[y * c + x];
            put_page(ys, cs, &d, LIFT);
        } else if (t)
            put_ref(ys, cs, &d, LIFT);
        else
            put_scratch(SCRY, SCRC, &d, LIFT);
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                int v = ys[y * s + x], l = lift[cs[(y >> 1) * c + (x >> 1)]];
                if (((u8 *)NOCACHE(d.y))[y * W + x] != v)
                    FAIL(0x70000 | t << 8 | y << 4 | x);
                if (IO8(d.vy + y * 512 + x) != v - l)
                    FAIL(0x80000 | t << 8 | y << 4 | x);
            }
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int v = cs[y * c + x];
                if (((u8 *)NOCACHE(d.c))[y * CW + x] != v || IO8(d.vc + y * 512 + x) != v)
                    FAIL(0x90000 | t << 8 | y << 4 | x);
            }
        tests++;
    }
    // Visit all signed MOV.B offsets. Put zero headroom and full brightness
    // side by side so a borrow across any of the four lanes is visible.
    for (int i = 0; i < 256; i++)
        lift[i] = (i ^ (i >> 7)) & 127;
    lift_table(lift);
    for (int first = 0; first < 256; first += 64) {
        Dst d = {cy, cc, 0x25e00000, 0x25e40000};
        for (int i = 0; i < 64; i++)
            ((u8 *)SCRC)[i] = first + i;
        for (int i = 0; i < 256; i++) {
            int code = first + (i / 32) * 8 + (i % 16) / 2;
            ((u8 *)SCRY)[i] = ((i ^ (i >> 4)) & 1) ? 255 : lift[code];
        }
        put_scratch(SCRY, SCRC, &d, LIFT);
        for (int i = 0; i < 256; i++) {
            int code = first + (i / 32) * 8 + (i % 16) / 2;
            if (IO8(d.vy + (i / 16) * 512 + i % 16) != ((u8 *)SCRY)[i] - lift[code])
                FAIL(0xc0000 | code);
        }
        tests++;
    }
    // The sound CPU's ADPCM decoder: random codes from any state, so it clips at both rails
    enum { N = 1344 };
    static const s16 T[89] = {
        7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,   21,    23,
        25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,   73,    80,
        88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,  253,   279,
        307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,  876,   963,
        1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749, 3024,  3327,
        3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487,
        12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    static u32 packed[(N + 8) / 4];
    int high = 0, low = 0;
    snd_init(N, 0x7a00, 0);
    for (int t = 0; t < 30; t++) {
        for (int i = 0; i < (N + 8) / 4; i++)
            packed[i] = rnd();
        u8 *b = (u8 *)packed;
        for (int c = 0; c < 2; c++)
            b[c * (N / 2 + 4) + 2] %= 89, b[c * (N / 2 + 4) + 3] = 0;
        snd_block(b);
        while (IO16(0x25a00102) != t + 1) {
        }
        for (int c = 0; c < 2; c++) {
            const u8 *q = b + c * (N / 2 + 4);
            int v = (s16)(q[0] << 8 | q[1]), x = q[2];
            for (int i = 0; i < N; i++) {
                int k = q[4 + i / 2] >> (i & 1 ? 0 : 4) & 15, s = T[x], d = s >> 3;
                if (k & 4)
                    d += s;
                if (k & 2)
                    d += s >> 1;
                if (k & 1)
                    d += s >> 2;
                if (d > 32767)
                    d = 32767;
                v += k & 8 ? -d : d;
                if (v > 32767)
                    v = 32767, high++;
                if (v < -32768)
                    v = -32768, low++;
                x += (k & 7) < 4 ? -1 : ((k & 7) - 3) * 2;
                x = x < 0 ? 0 : x > 88 ? 88 : x;
                if ((s16)IO16(0x25a10000 + c * 0x10000 + (t % 12) * N * 2 + i * 2) != v)
                    FAIL(0xa0000 | t << 12 | i);
            }
        }
        tests++;
    }
    if (!high || !low)
        FAIL(0xb0000);
    snd_stop();
    (void)out;
    TRACE[1] = 0x600d, TRACE[2] = tests;
    for (;;) {
    }
}
