// Portable SVID v2 reference for the tests. Read one movie on stdin and emit
// Y and colour indices on stdout. No SH-2 code, timing or page reuse here.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint8_t Byte;
enum { W = 320, H = 224, CW = 160, CH = 112 };
typedef struct {
    Byte y[W * H], c[CW * CH];
} Picture;
static Picture frames[2];
static Byte header[18 * 2048], chunk[24 * 2048];
static const Byte *p, *end;

static unsigned be16(const Byte *a) {
    return (unsigned)a[0] << 8 | a[1];
}
static uint32_t be32(const Byte *a) {
    return (uint32_t)be16(a) << 16 | be16(a + 2);
}
static int take(void) {
    assert(p < end);
    return *p++;
}
static void flat(Byte *d, int stride, int v) {
    for (int i = 0; i < 4; i++)
        memset(d + i * stride, v, 4);
}
// Codebook rows are integers. Adding individual bytes would lose carries.
static void patch(Byte *d, int stride, int book) {
    const Byte *a = header + 3072 + book * 4096 + take() * 16;
    for (int j = 0; j < 4; j++, d += stride, a += 4) {
        uint32_t v = be32(d) + be32(a);
        for (int i = 0; i < 4; i++)
            d[i] = v >> (24 - i * 8);
    }
}
static void motion(Picture *to, const Picture *from, int x, int y, int dx, int dy, int n, int round) {
    int u = x * 2 + dx, v = y * 2 + dy;
    assert(0 <= u && u <= (W - n) * 2 && 0 <= v && v <= (H - n) * 2);
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            const Byte *a = from->y + (v / 2 + j) * W + u / 2 + i;
            int b = a[0];
            if ((u & 1) && (v & 1))
                b = ((a[0] + a[1]) / 2 + (a[W] + a[W + 1]) / 2 + 1) / 2;
            else if ((u | v) & 1)
                b = (a[0] + a[u & 1 ? 1 : W] + round) / 2;
            to->y[(y + j) * W + x + i] = b;
        }
    for (int j = 0; j < n / 2; j++)
        memcpy(to->c + (y / 2 + j) * CW + x / 2,
               from->c + ((v + 2) / 4 + j) * CW + (u + 2) / 4, n / 2);
}
static void row(int r, int parity) {
    Picture *to = &frames[parity], *from = &frames[1 - parity];
    int dx = 0, dy = 0, y = r * 16;
    for (int x = 0; x < W;) {
        int op = take();
        assert(op < 0xa0);
        if (op < 0x20) {
            int n = 1 + (op & 15);
            assert(x + n * 16 <= W);
            for (; n; n--, x += 16)
                if (op & 16)
                    motion(to, from, x, y, 0, 0, 16, parity);
            continue;
        }
        Byte *luma = to->y + y * W + x, *color = to->c + (y / 2) * CW + x / 2;
        if (op >= 0x80) {
            for (int q = 0; q < 4; q++)
                for (int k = 0; k < 4; k++)
                    flat(luma + (q / 2 * 8 + k / 2 * 4) * W + q % 2 * 8 + k % 2 * 4, W, take());
        } else {
            int n = op >= 0x60 ? 8 : 16;
            for (int j = 0; j < 16; j += n)
                for (int i = 0; i < 16; i += n) {
                    if (op >= 0x40) {
                        dx = (int8_t)take();
                        dy = (int8_t)take();
                    }
                    motion(to, from, x + i, y + j, dx, dy, n, parity);
                }
        }
        for (int q = 0; q < 4; q++) {
            if (!(op & (8 >> q)))
                continue;
            Byte *d = luma + q / 2 * 8 * W + q % 2 * 8;
            int code = take(), heavy = 0;
            if (code & (code >> 1) & 0x55) {
                heavy = take();
                assert(3 <= heavy && heavy <= 6);
            }
            for (int k = 0; k < 4; k++) {
                int count = (code >> (6 - k * 2)) & 3;
                for (int n = count == 3 ? heavy : count; n; n--)
                    patch(d + k / 2 * 4 * W + k % 2 * 4, W, 6 - n);
            }
        }
        int code = op & 16 ? take() : 0;
        for (int q = 0; q < 4; q++) {
            Byte *d = color + q / 2 * 4 * CW + q % 2 * 4;
            int count = code >> (6 - q * 2) & 3;
            assert(op < 0x80 || count == 3);
            if (count == 3)
                flat(d, CW, take());
            if (count >= 2)
                patch(d, CW, 6);
            if (count == 1 || count == 2)
                patch(d, CW, 7);
        }
        x += 16;
    }
}

int main(void) {
    if (fread(header, 1, sizeof header, stdin) != sizeof header)
        return 1;
    for (uint32_t i = 0; i < be32(header + 16); i++) {
        if (fread(chunk, 1, 8, stdin) != 8)
            return 1;
        unsigned size = be32(chunk), off = 8 + 1280 * be16(chunk + 4) + be16(chunk + 6);
        assert(size < sizeof chunk && size >= off + 28);
        if (fread(chunk + 8, 1, size - 8, stdin) != size - 8)
            return 1;
        const Byte *data = chunk + off;
        for (int r = 0; r < 14; r++) {
            unsigned a = be16(data + 2 * r), b = r == 13 ? size - off : be16(data + 2 * r + 2);
            assert(a >= 28 && a < b && b <= size - off);
            p = data + a;
            end = data + b;
            row(r, i & 1);
            assert(p == end || (r == 13 && end - p < 4));
            for (; p < end; p++)
                assert(*p == 0);
        }
        if (fwrite(&frames[i & 1], sizeof(Picture), 1, stdout) != 1)
            return 1;
    }
    return 0;
}
