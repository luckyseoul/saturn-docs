// One histogram per chroma index. Each bin represents source pixels which
// share that index and the same decoded luma byte.
#pragma once
#include <stdint.h>

typedef struct {
    int64_t n, sum[3];
} LiftBin;

typedef struct {
    LiftBin bin[256];
    int limit; // minimum decoded Y, including pixels outside the display window
} LiftSamples;

// Leave out the sum of squared source values. It is the same for every candidate.
static int64_t lift_error(const LiftSamples *s, const uint8_t gray[256], int lift,
                          const uint8_t rgb[3]) {
    int64_t error = 0;
    for (int y = lift; y < 256; y++) {
        const LiftBin *b = &s->bin[y];
        for (int k = 0; k < 3; k++) {
            int v = gray[y - lift] + rgb[k];
            v = v > 255 ? 255 : v;
            error += v * (v * b->n - 2 * b->sum[k]);
        }
    }
    return error;
}

// Exact least squares for fixed index planes and a nondecreasing gray table.
// Return the reduction in squared RGB error. Keep the old entry on ties.
static int64_t fit_entry(const LiftSamples *s, const uint8_t gray[256], uint8_t *lift,
                         uint8_t rgb[3]) {
    int64_t original = lift_error(s, gray, *lift, rgb), best = original;
    int hi = 255;
    while (hi >= 0 && !s->bin[hi].n)
        hi--;
    if (hi < 0)
        return 0;

    // The SH-2 loads a duplicated lift byte as a signed word. Bit 7 must stay clear.
    for (int l = 0; l <= s->limit && l <= 127; l++) {
        int64_t n = 0, delta[3] = {0}, error[3] = {0}, least[3];
        uint8_t offsets[3] = {0};
        for (int y = l; y <= hi; y++) {
            const LiftBin *b = &s->bin[y];
            int g = gray[y - l];
            n += b->n;
            for (int k = 0; k < 3; k++) {
                delta[k] += g * b->n - b->sum[k];
                error[k] += g * (g * b->n - 2 * b->sum[k]);
            }
        }
        for (int k = 0; k < 3; k++)
            least[k] = error[k];
        int last = hi;
        for (int a = 1; a <= 255; a++) {
            // Once a bin saturates, increasing the offset costs it nothing more.
            while (last >= l && gray[last - l] + a > 255) {
                const LiftBin *b = &s->bin[last];
                n -= b->n;
                for (int k = 0; k < 3; k++)
                    delta[k] -= gray[last - l] * b->n - b->sum[k];
                last--;
            }
            if (!n)
                break;
            for (int k = 0; k < 3; k++) {
                // Difference between squared errors at offsets a and a - 1.
                error[k] += 2 * delta[k] + (2 * a - 1) * n;
                if (error[k] < least[k]) {
                    least[k] = error[k];
                    offsets[k] = a;
                }
            }
        }
        int64_t total = least[0] + least[1] + least[2];
        if (total < best) {
            best = total;
            *lift = l;
            for (int k = 0; k < 3; k++)
                rgb[k] = offsets[k];
        }
    }
    return original - best;
}
