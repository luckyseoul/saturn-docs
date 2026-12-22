#include "saturn.h"

#define PARAM 0x21000
#define K_A 0x20000
#define K_B 0x20400

void turn_planes(int t) {
    // A looks down on a floor, B looks up at a tilted astronomical dial.
    // Inverse project each onto its own plane with separate per-line k.
    int a = t / 2 + wave(t * 2, 44), b = -t + wave(t, 24);
    int p = PARAM;
    VR32(p + 0x00) = -160 * 65536;
    VR32(p + 0x04) = (-157 + wave(t * 2, 18)) * 65536;
    VR32(p + 0x1c) = cs(a) * 16;
    VR32(p + 0x20) = -sn(a) * 16;
    VR32(p + 0x28) = sn(a) * 16;
    VR32(p + 0x2c) = cs(a) * 16;
    VR32(p + 0x44) = 128 * 65536 + cs(a + 256) * 2000;
    VR32(p + 0x48) = 128 * 65536 + sn(a + 256) * 2000;
    p += 128;
    VR32(p) = (-160 - wave(t, 32)) * 65536;
    VR32(p + 4) = (-69 - wave(t * 2, 13)) * 65536;
    VR32(p + 0x10) = 65536;
    int scale = 21 + wave(t * 2, 3);
    VR32(p + 0x1c) = cs(b) * scale;
    VR32(p + 0x20) = -sn(b) * (scale + 4);
    VR32(p + 0x28) = sn(b) * scale;
    VR32(p + 0x2c) = cs(b) * (scale + 4);
    VR32(p + 0x44) = 256 * 65536;
    VR32(p + 0x48) = 256 * 65536;
}
void orrery_init(void) {
    load(&TEX(ASSET), globes);
    load(&VR(0), plaza);
    load((volatile u16 *)0x00200000, dial);
    transfer(&CR(0), (const u16 *)0x00200000, 32);
    transfer(&VR(0x40000), (const u16 *)0x00200020, 0x20000);
    for (int i = 0; i < 4096; i++)
        VR32(0x60000 + i * 4) = 0x2000 + i;
    for (int p = PARAM; p < PARAM + 256; p += 4)
        VR32(p) = 0;
    for (int i = 0; i < 2; i++) {
        int p = PARAM + i * 128;
        VR32(p + 0x14) = 65536;
        VR32(p + 0x4c) = VR32(p + 0x50) = 65536;
        VR32(p + 0x54) = (u32)((i ? K_B : K_A) / 4) << 16;
        VR32(p + 0x58) = 65536;
    }
    for (int i = 0; i < 256; i++) {
        VR32(K_A + 4 * i) = i < 127 ? 0x80000000u : 48u * 65536 / (i - 110);
        VR32(K_B + 4 * i) = 65536u * 310 / (379 - i);
    }
    turn_planes(0);
    table(0xbc, PARAM);
    V2(0x0e) = 0x303; // split both chips. RBG0 bitmap A0, no per-dot coefficient bank.
    V2(0x2a) = 0x1200;
    V2(0xb0) = 0;
    V2(0xb4) = 0x101; // A + B, two-word coefficients set both kx and ky
    for (int i = 0x60; i < 0x70; i += 2)
        V2(i) = 0x1818;
    PRINA = 2;
    V2(0xfc) = 4;
    BGON = 0x1130;
    // Mist at the joint of the two projected surfaces. Use a separate
    // priority field so opaque RGB planets remain crisp over it.
    SPCTL = 0x0520;
    PRISA = 0x0507;
    CCCTL = 0x40;
    V2(0x100) = 0x0a04;
    V2(0x102) = 0x120e;
    V2(0x104) = 0x1916;
    V2(0x106) = 0x1e1c;

    for (int j = 0; j < 32; j++) {
        int d = ab(j - 16);
        CR(256 + j) = RGB(6 + (16 - d) / 2, 12 + (16 - d) / 2, 15);
        for (int x = 0; x < 320; x++)
            TEX(ASSET + 32768 + 2 * (j * 320 + x)) = 0x4000 | (min(7, d / 2) << 11) | (256 + j);
    }
}
void orrery(int t) {
    sprite(ASSET + 32768, 320, 32, 0, 111, 0x40);
    int cx = 160 + wave(t, 32), cy = 69 + wave(t * 2, 13);
    for (int front = 0; front < 2; front++) {
        for (int i = 1; i < 4; i++) {
            int radius = 31 + i * 24;
            int tilt = wave(t + i * 129, 57) - 20;
            Point prev = pt(0, 0);
            for (int j = 0; j <= 48; j++) {
                int angle = (j * 512 / 48) + 512 * front;
                int x = wave(angle + 256, radius);
                Point p = pt(cx + x, cy - wave(angle, 12 + i * 7) + ((tilt * x) >> 8));
                if (j)
                    line(prev, p, front ? RGB(31, 25, 13) : RGB(20, 14, 6));
                prev = p;
            }
            int a = t * (5 - i) + i * 320;
            if ((sn(a) < 0) == front) {
                int x = wave(a + 256, radius);
                int y = cy - wave(a, 12 + i * 7) + ((tilt * x) >> 8);
                int r = 7 + i * 2 - wave(a, 3);
                scale(ASSET + 8192 * i, 64, 64, cx + x - r, y - r, 2 * r, 2 * r, 0);
            }
        }
        if (!front) {
            int r = 20 + wave(t * 4, 3);
            scale(ASSET, 64, 64, cx - r, cy - r, 2 * r, 2 * r, 0);
        }
    }
}
