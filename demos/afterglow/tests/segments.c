// Independent host-side slab intersection oracle for the actual SH-2 predicate.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef struct {
    int x, y, z;
} Vec;
static int ab(int a) {
    return a < 0 ? -a : a;
}
#include "../src/shadow.h"
static int slab(Vec a, Vec b, const Pillar *p) {
    int origin[3] = {a.x, a.y, a.z};
    int delta[3] = {b.x - a.x, b.y - a.y, b.z - a.z};
    int lo[3] = {p->x - R, -p->h, p->z - R}, hi[3] = {p->x + R, 0, p->z + R};
    double start = 0, end = 1;
    for (int i = 0; i < 3; i++) {
        if (delta[i] == 0) {
            if (origin[i] < lo[i] || origin[i] > hi[i])
                return 0;
        } else {
            double u = (double)(lo[i] - origin[i]) / delta[i];
            double v = (double)(hi[i] - origin[i]) / delta[i];
            if (u > v) {
                double tmp = u;
                u = v;
                v = tmp;
            }
            if (u > start)
                start = u;
            if (v < end)
                end = v;
            if (start > end)
                return 0;
        }
    }
    return 1;
}
static uint32_t state = 0x53415455;
static int pick(int width) {
    state = 1664525u * state + 1013904223u;
    return (state >> 8) % (unsigned)width;
}
int main(void) {
    Pillar q = {0, 25, 0};
    Vec near = {0, 0, -32}, end = {0, -50, 32}, above = {0, -70, 32};
    assert(occludes(near, end, &q));
    assert(occludes(end, near, &q));
    assert(!occludes(above, end, &q));
    assert(!occludes(near, (Vec){0, 0, -14}, &q));
    assert(occludes(near, (Vec){0, 0, -13}, &q));
    assert(occludes((Vec){R, 0, 0}, (Vec){R, 0, 0}, &q));
    int hits = 0;
    for (int i = 0; i < 500000; i++) {
        Vec a = {pick(737) - 368, i % 2 ? 0 : -pick(96), pick(321) - 144};
        Vec b = {pick(257) - 128, -pick(110), pick(201) - 100};
        Pillar p = {pick(181) - 90, pick(92) + 1, pick(151) - 75};
        int expected = slab(a, b, &p);
        assert(occludes(a, b, &p) == expected);
        assert(occludes(b, a, &p) == expected);
        hits += expected;
    }
    assert(hits > 10000 && hits < 490000);
    printf("500000 segments, both directions, %d hits, zero disagreements\n", hits);
}
