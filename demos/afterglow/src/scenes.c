#include "saturn.h"

static const u8 *const labels[] = {0, label1, label2, label3, label4, label5, label6, label7};

static void sparkle(int x, int y, int size, int color) {
    line(pt(x - size, y), pt(x + size, y), color);
    line(pt(x, y - size), pt(x, y + size), color);
    if (size > 2)
        line(pt(x - 1, y), pt(x + 1, y), 0xffff);
}
static void starfield(int t, int n) {
    for (int i = 0; i < n; i++) {
        int x = (i * 1577 - ((t * ((i & 3) + 1)) >> 4)) & 511;
        int y = (i * i * 137 + i * 57 + 7) & 255;
        if (x > 319 || y > 222)
            continue;
        int b = wave(i * 51 + t * 6, 9) + 13;
        if (b > 19)
            sparkle(x, y, (b - 16) >> 1, RGB(b, b, 31));
        else
            line(pt(x, y), pt(x, y), RGB(b, b, b + 5));
    }
}
static void intro(int t) {
    starfield(t, 130);
    for (int i = 0; i < 4; i++) {
        int v = (t * 4 - i * 463) & 1023;
        if (v < 432) {
            int y = 15 + (i * 77 % 90) + (v >> 2);
            line(pt(v, y), pt(v + 36, y + 9), RGB(14, 13, 22));
            line(pt(v + 36, y + 9), pt(v + 44, y + 11), RGB(30, 24, 23));
        }
    }
    int zoom = 260 + (t >> 2);
    int y = 104 - (min(t, 170) >> 3) + wave(t, 5);
    scale(ASSET, 320, 160, 160 - zoom / 2, y - zoom / 4, zoom, zoom / 2, 0);
    int v = wave(t * 5, 240);
    if (v < 197 && v > -197 && cs(t * 5) > 0) {
        int x = 160 + v;
        sparkle(x, y + 28 - ((v * 69) >> 8), 3, RGB(29, 22, 16));
    }
    int flare = 4 + wave(t * 5, 3);
    sparkle(160 - (zoom * 52 >> 8), y - (zoom * 78 >> 9), flare, RGB(31, 29, 24));
    for (int i = 0; i < 14; i++) {
        int start = clamp(89 + i * 2 - t, 0, 30);
        int end = clamp(t - 413 - i, 0, 35);
        int x = 24 + (i & 1 ? 1 : -1) * ((start * start + end * end) >> 1);
        if (start < 25 && end < 25)
            sprite(ASSET + 320 * 160 * 2 + 272 * 8 * i, 272, 4, x, 133 + 4 * i, 0);
    }
    if (t > 126 && t < 408) {
        int a = (t - 126) * 2 % 320;
        sparkle(a, 172, 2 + wave(t * 13, 2), RGB(31, 26, 17));
    }
}

void setup(int scene) {
    if (scene && scene != 5)
        load(&TEX(HUD), labels[scene]);
    switch (scene) {
    case 0:
        sky(cosmos);
        load(&TEX(ASSET), planet);
        load(&TEX(ASSET + 320 * 160 * 2), logo);
        break;
    case 1:
        glass_init();
        break;
    case 2:
        reef_init();
        break;
    case 3:
        orrery_init();
        break;
    case 4:
        lake_init();
        break;
    case 5:
        city_init();
        break;
    case 6:
        shadow_init();
        break;
    case 7:
        nova_init();
        break;
    }
}
void render(int scene, int t) {
    switch (scene) {
    case 0:
        intro(t);
        break;
    case 1:
        glass(t);
        break;
    case 2:
        reef(t);
        break;
    case 3:
        orrery(t);
        break;
    case 4:
        lake_frame(t);
        break;
    case 6:
        shadow(t);
        break;
    case 7:
        nova(t);
        break;
    }
    if (scene && scene != 5 && (scene != 7 || t < 790)) {
        int dy = max(0, 28 - t);
        sprite(HUD, 288, 32, 13, 184 + ((dy * dy) >> 4), 0);
    }
}
void raster(int scene, int t) {
    int compare = prev_pad & 0x20;
    switch (scene) {
    case 0:
        V2(0x70) = t >> 3;
        V2(0x74) = 12 + wave(t * 2, 10);
        break;
    case 2:
        CCCTL = compare ? 0 : 0x40;
        V2(0x70) = 30 + wave(t, 28);
        V2(0x74) = 14 + wave(t, 12);
        break;
    case 3:
        PRINA = compare ? 0 : 2;
        turn_planes(t);
        break;
    case 4:
        CCCTL = compare ? 0 : 1;
        lake_vblank();
        break;
    case 5:
        PRINA = compare ? 0x0200 : 0x0205;
        city_frame(t);
        break;
    case 6:
        shadow_vblank();
        break;
    case 7:
        nova_vblank(t);
        break;
    }
}
