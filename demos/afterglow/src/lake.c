#include "saturn.h"

void ripple_init(void);
void ripple_start(int);
void ripple_finish(u32 *, int);
#define WATER 0x40000
#define LINES 0x41000
static u16 light[224];
static u32 ripple[224];

void lake_init(void) {
    sky(lake);
    ripple_init();
    load(&TEX(ASSET), pines);
    for (int y = 0; y < 224; y++)
        VR(LINES + 2 * y) = 256 + y;
    table(0xa8, LINES);
    V2(0xa8) = 0x8002;
    V2(0xe8) = 1; // insert the line-color screen immediately below NBG0
    CCCTL = 1;
    V2(0x108) = 11;
    V2(0x9a) = 2; // horizontal scroll every line
    table(0xa0, WATER);
}
void lake_frame(int t) {
    ripple_start(t);
    int scroll = 46 + wave(t - 256, 41);
    int offset = 93 + wave(t - 256, 51);
    int day = wave(2 * t, 11) + 12;
    int sun = 79 + wave(2 * t, 30);
    for (int y = 0; y < 224; y++) {
        int h = y < 136 ? y : 272 - y;
        int strength = max(0, 48 - ab(h - sun));
        int shine = wave(3 * t + h * 6, 4);
        int red = clamp(day + strength / 3 + shine, 0, 31);
        int green = clamp(2 + day / 3 + strength / 4 + shine, 0, 31);
        int blue = clamp(25 - day + shine + ((128 - h) >> 4), 0, 31);
        int dx = 0;
        if (y >= 136) {
            dx = wave(y * 57 + t * 4, 2) + wave(y * 11 - t * 5, 1);
            red = clamp(red + dx, 0, 31);
            green = max(0, green - 3);
        }
        light[y] = RGB(red, green, blue);
        ripple[y] = (scroll + dx) << 16;
    }
    for (int i = 0; i < 12; i++) {
        int x = 390 - ((t / 2 + i * 19) % 573);
        int y = 41 + ab(i - 6) * 5 + wave(t + i * 107, 14);
        int k = wave(t * 9 + 131 * i, 4);
        if (x < -10 || x > 330)
            continue;
        line(pt(x - 5, y - k), pt(x, y + 1), RGB(3, 2, 6));
        line(pt(x, y + 1), pt(x + 5, y - k), RGB(3, 2, 6));
        line(pt(x - 1, y), pt(x + 1, y), RGB(3, 2, 6));
    }
    ripple_finish(ripple + 160, t);
    sprite(ASSET, 480, 172, -offset, 0, 0);
    for (int j = 172; j < 224; j += 2) {
        int dx = wave(13 * j + t * 5, 3) + wave(171 * j + t * 2, 2);
        sprite(ASSET + j * 960, 480, 2, -offset + dx, j, 0);
    }
    for (int i = 0; i < 35; i++) {
        int x = (t / 2 + i * 83 + wave(t * 2 + i * 69, 24)) & 511;
        int y = (t / 4 + i * 131 + wave(t * 3 + i * 37, 9)) & 255;
        if (x > 319 || y > 223)
            continue;
        line(pt(x, y), pt(x + 2, y + wave(t * 7 + i * 269, 2)), RGB(31, 15 + i % 10, 15));
    }
}
void lake_vblank(void) {
    for (int i = 0; i < 224; i++) {
        CR(256 + i) = light[i];
        VR32(WATER + i * 4) = ripple[i];
    }
}
