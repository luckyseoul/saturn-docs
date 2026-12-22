#include "saturn.h"

volatile Command *cmd;
volatile u16 *gouraud;
static unsigned bank;

int prev_pad;

void transfer(volatile u16 *dst, const u16 *src, int bytes) {
    while (bytes > 0) {
        *dst++ = *src++;
        bytes -= 2;
    }
}

// Raw LZ4 blocks. Stage in low work RAM, since the VDPs require word writes.
void load(volatile u16 *dst, const u8 *pack) {
    const u8 *p = pack + 4, *end = p + *(const u32 *)pack;
    u8 *base = (u8 *)0x00200000, *q = base;
    while (p < end) {
        int token = *p++, n = token >> 4;
        if (n == 15) {
            int b;
            do {
                b = *p++;
                n += b;
            } while (b == 255);
        }
        while (n--)
            *q++ = *p++;
        if (p == end)
            break;
        int distance = p[0] + (p[1] << 8);
        p += 2;
        u8 *match = q - distance;
        n = token & 15;
        if (n == 15) {
            int b;
            do {
                b = *p++;
                n += b;
            } while (b == 255);
        }
        n += 4;
        while (n--)
            *q++ = *match++;
    }
    if (dst != (volatile u16 *)base)
        transfer(dst, (u16 *)base, q - base);
}

void sky(const u8 *pack) {
    // 512x256 8-bit NBG0 bitmap, palette in the first 512 bytes.
    load((volatile u16 *)0x00200000, pack);
    transfer(&CR(0), (const u16 *)0x00200000, 512);
    transfer(&VR(0), (const u16 *)0x00200200, 512 * 256);
    V2(0x28) = 0x12;
    V2(0x10) = V2(0x14) = 0x44ff;
    BGON = 0x101;
    PRINA = 2;
}

static void blank(void) {
    while (TVSTAT & 8) {
    }
    while (!(TVSTAT & 8)) {
    }
}
static int clock_read(void) {
    int h = FRC_H;
    return (h << 8) | FRC_L;
}
static int pad(int port) {
    SMPC(0x75) = port;
    for (volatile int i = 0; i < 32; i++) {
    }
    return ~SMPC(0x75) & 15;
}
static int controls(void) {
    int v = pad(0x20);
    v |= pad(0x40) << 4;
    SMPC(0x75) = 0x60;
    int edge = v & ~prev_pad;
    prev_pad = v;
    return edge;
}
static void start_list(void) {
    cmd = (volatile Command *)(0x25c00020 + bank * 0xe000);
    gouraud = &TEX(0x1c020 + bank * 0x1800);
    cmd->ctrl = 9;
    cmd->c = pt(319, 223);
    cmd++;
    cmd->ctrl = 10;
    cmd->a = pt(0, 0);
    cmd++;
    // NTSC V-blank erase cannot cover 320x224. Clear the tail explicitly.
    poly(pt(0, 176), pt(319, 176), pt(319, 223), pt(0, 223), 0, 0);
}
static void end_list(void) {
    cmd->ctrl = 0x8000;
    int count = ((u32)cmd - (0x25c00020 + bank * 0xe000)) / 32;
    TRACE[3] = count;
    if (count >= 1792 || (u32)gouraud > 0x25c1d820 + bank * 0x1800) {
        TRACE[7] = 0xbad;
        for (;;) {
        }
    }
}
static void swap(void) {
    TEX(2) = (0x20 + bank * 0xe000) >> 3;
    bank ^= 1;
    V1(0) = 8;
    V1(2) = 3;
}
static void reset_video(void) {
    V1(4) = 0;
    V1(0xc) = 0;
    TVMD = 0;
    for (int i = 0xe; i <= 0x11e; i += 2)
        V2(i) = 0;
    for (int i = 0x10; i < 0x20; i += 2)
        V2(i) = 0xffff;
    V2(0x78) = V2(0x7c) = V2(0x88) = V2(0x8c) = 1;
    VR(0x7fffc) = 0;
    table(0xac, 0x7fffc);
    SPCTL = 0x20;
    PRISA = 7;
    V2(0x110) = 0x7f;
    V2(0x114) = V2(0x116) = V2(0x118) = 0x100;
    V1(0) = 0;
    V1(2) = 2;
    V1(6) = 0;
    V1(8) = 0;
    V1(10) = (40 << 9) | 223;
    TEX(0) = 0x5000;
    bank = 0;
}
void show(void) {
    TRACE[0] = 0x100;
    IO32(0x25fe00a0) = 0xbfff;
    IO8(0xfffffe16) = 2;
    const int pal = TVSTAT & 1;
    TVMD = 0;
    music_init();
    TRACE[0] = 0x200;
    SMPC(0x7d) = 1;
    SMPC(0x79) = 0x60;
    SMPC(0x75) = 0x60;
    (void)controls();
    int scene = 0, hold = 0, force = 1;
    for (;;) {
        TRACE[0] = 0x300 + scene;
        reset_video();
        setup(scene);
        TRACE[0] = 0x400 + scene;
        int hi = scene == 5;
        // The last four sixteenths of each phrase cover the next scene load.
        int length = scene ? 930 : 450;
        int t = 0;
        int last = 0, frac = 0, frames = 0;
        start_list();
        end_list();
        V1(4) = 2;
        TVMD = hi ? 0x80c2 : 0x8000;
        blank();
        swap();
        while (TVSTAT & 8) {
        }
        V1(0) = 0;
        SOUND(0x400) = (force ? 0x8000 : 0) | (scene + 1);
        // Queue regular cuts on the next downbeat. Manual changes are immediate.
        for (int wait = 0; SOUND(0x400) && wait < 45; wait++)
            blank();
        force = 0;
        last = clock_read();
        int jump = 1;
        for (;;) {
            TRACE[0] = scene;
            TRACE[1] = t;
            TRACE[2] = frames++;
            start_list();
            render(scene, t);
            end_list();
            if (scene != 4 && scene != 7)
                TRACE[7] = SOUND(0x402);
            TRACE[4] = (clock_read() - last) & 65535;
            do {
                blank();
            } while (!(EDSR & 2));
            swap();
            raster(scene, t);
            int fade = clamp(min(t, length - t) * 11, 0, 255) - 255;
            V2(0x114) = V2(0x116) = V2(0x118) = fade & 511;
            while (TVSTAT & 8) {
            }
            V1(0) = 0;
            int key = controls();
            TRACE[5] = prev_pad;
            if (key & 0x80)
                hold ^= 1;
            if (key & (4 | 0x10)) {
                jump = 7;
                force = 1;
                break;
            }
            if (key & (8 | 0x40)) {
                force = 1;
                break;
            }
            int now = clock_read();
            int dt = (now - last) & 65535;
            last = now;
            TRACE[6] = dt;
            frac += dt;
            int period = pal ? 3464 : 3496;
            while (frac >= period) {
                t++;
                frac -= period;
            }
            if (t >= length) {
                if (hold)
                    jump = 0;
                break;
            }
        }
        blank();
        if (scene == 7)
            nova_stop();
        scene = (scene + jump) & 7;
    }
}
