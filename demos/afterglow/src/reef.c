#include "saturn.h"

#define BELL_SIZE (136 * 192 * 2)
void reef_init(void) {
    sky(abyss);
    for (int i = 0; i < 2; i++) {
        load((volatile u16 *)0x00200000, i ? medusa1 : medusa0);
        transfer(&CR(257 + i * 256), (const u16 *)0x00200000, 510);
        transfer(&TEX(ASSET + BELL_SIZE * i), (const u16 *)0x00200200, BELL_SIZE);
    }
    // Type 0, palette pixels: PP CCC CCCCCCCCCCC. Larger CC gives
    // more weight to the underlying seabed. Title texels use ratio zero.
    SPCTL = 0x700;
    V2(0xf2) = 7; // MSB set on VDP1 direct texels selects priority register 2.
    for (int i = 0; i < 288 * 32; i++) {
        int c = TEX(HUD + i * 2);
        if (c)
            TEX(HUD + i * 2) = 0x8000 | ((c & 31) < 8 ? 770 : ((c >> 10) & 31) < 23 ? 771 : 772);
    }
    CR(770) = RGB(0, 0, 1);
    CR(771) = RGB(12, 31, 31);
    CR(772) = RGB(31, 31, 31);
    CCCTL = 0x40;
    V2(0x100) = 0x0400;
    V2(0x102) = 0x0c08;
    V2(0x104) = 0x1410;
    V2(0x106) = 0x1d19;
}

static void medusa(int t, int x, int y, int zoom, int pink) {
    int beat = sn(t * 7);
    int a = ASSET + pink * BELL_SIZE;
    int sy = y;
    int left = 0, right = 0;
    for (int i = 0; i <= 24; i++) {
        int z = zoom + (i < 10 ? mul(beat, 12) : 0);
        int dx = wave(3 * t - i * 26, 2 + max(i - 6, 0));
        int w = (68 * z) >> 7;
        int l = x + dx - w, r = x + dx + w;
        int bottom = y + ((i * 8 * zoom) >> 7) + mul(beat, min(i, 8));
        if (i > 0) {
            warp(a + (i - 1) * 136 * 16, 136, 8, pt(left, sy), pt(right, sy), pt(r, bottom - 1),
                 pt(l, bottom - 1), 0);
        }
        left = l;
        right = r;
        sy = bottom;
    }
}
void reef(int t) {
    for (int i = 0; i < 11; i++) {
        int x = 395 - ((t / 2 + i * 17) % 540);
        int y = 61 + wave(i * 101 + 3 * t, 10) + (i % 3) * 11;
        if (x > 335 || x < 0)
            continue;
        int k = 3 + wave(13 * t + i * 124, 2);
        poly(pt(x - 7, y), pt(x, y - 3), pt(x + 5, y), pt(x, y + 2), 0x9302, 0);
        poly(pt(x + 4, y), pt(x + 8, y - k), pt(x + 8, y + k), pt(x + 4, y), 0x9302, 0);
    }
    for (int i = 0; i < 55; i++) {
        int x = (143 * i + wave(i * 41 + t * 2, 21)) & 511;
        int y = (31 * i - ((t * (1 + (i & 3))) >> 3)) & 255;
        if (x > 319 || y > 222)
            continue;
        line(pt(x, y), pt(x, y - 1), (5 << 11) | 340);
        if ((i & 7) == 2) {
            line(pt(x - 2, y - 2), pt(x - 1, y - 3), 0x8303);
            line(pt(x + 1, y - 3), pt(x + 2, y - 2), 0x8303);
            line(pt(x - 1, y), pt(x + 1, y), (3 << 11) | 387);
        }
    }
    medusa(t + 53, 284 - wave(t, 30), 47 + wave(2 * t + 483, 59), 49, 0);
    medusa(t + 94, 57 + wave(t + 300, 33), 60 + wave(2 * t + 30, 80), 57, 1);
    medusa(t + 147, 227 + wave(t + 32, 40), 112 + wave(t * 2 + 170, 32), 81, 1);
    medusa(t, 143 + wave(t + 721, 44), 21 + wave(t * 2, 16) - wave(t * 7, 5), 121 + wave(t, 18), 0);
}
