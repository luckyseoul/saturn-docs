// Independent exhaustive check of the ChromaLift search, including saturation.
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "../encoder/chromalift.h"

typedef unsigned char Byte;
static Byte gray[256];
static unsigned state = 20261228;

static Byte next_byte(void) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

typedef struct {
    Byte y, target[3];
    int n;
} Pixel;

static int64_t cost(const Pixel *pixels, int count, int lift, int channel, int offset) {
    int64_t total = 0;
    for (int i = 0; i < count; i++) {
        const Pixel *p = &pixels[i];
        assert(p->y >= lift);
        int v = gray[p->y - lift] + offset;
        int d = (v > 255 ? 255 : v) - p->target[channel];
        total += (int64_t)p->n * d * d;
    }
    return total;
}

int main(void) {
    for (int i = 0; i < 256; i++)
        gray[i] = i < 16 ? 0 : i >= 235 ? 255 : ((i - 16) * 255 + 109) / 219;
    for (int t = 0; t < 128; t++) {
        LiftSamples s = {0};
        Pixel p[16];
        int count = t % 17;
        s.limit = t % 4 == 0 ? 0 : t % 4 == 1 ? 127 : 255;
        for (int i = 0; i < count; i++) {
            p[i].y = t % 4 == 1 ? 128 + (next_byte() >> 1) : next_byte();
            if (i == 0 && t % 7 == 0)
                p[i].y = 255;
            if (i && i % 3 == 0)
                p[i].y = p[i - 1].y;
            p[i].n = i == 0 ? 4000000 : 1 + next_byte();
            if (s.limit > p[i].y)
                s.limit = p[i].y;
            LiftBin *b = &s.bin[p[i].y];
            b->n += p[i].n;
            for (int k = 0; k < 3; k++) {
                p[i].target[k] = t % 7 == 0 ? (k == 0 ? 0 : 255) : next_byte();
                b->sum[k] += (int64_t)p[i].target[k] * p[i].n;
            }
        }
        Byte rgb[] = {next_byte(), next_byte(), next_byte()}, lift = s.limit & 127;
        Byte old[3], old_lift = lift;
        memcpy(old, rgb, 3);
        int64_t before = 0, after = 0, best = INT64_MAX;
        for (int k = 0; k < 3; k++)
            before += cost(p, count, lift, k, rgb[k]);
        for (int l = 0; l <= s.limit && l < 128; l++) {
            int64_t sum = 0;
            for (int k = 0; k < 3; k++) {
                int64_t least = INT64_MAX;
                for (int a = 0; a < 256; a++) {
                    int64_t v = cost(p, count, l, k, a);
                    if (v < least)
                        least = v;
                }
                sum += least;
            }
            if (sum < best)
                best = sum;
        }
        int64_t saved = fit_entry(&s, gray, &lift, rgb);
        assert(lift <= s.limit && lift < 128);
        for (int k = 0; k < 3; k++)
            after += cost(p, count, lift, k, rgb[k]);
        assert(after == best && before - after == saved && saved >= 0);
        if (!saved)
            assert(lift == old_lift && !memcmp(old, rgb, 3));
        assert(fit_entry(&s, gray, &lift, rgb) == 0);
    }
    puts("128 palette fits matched exhaustive search");
}
