#include "engine.h"

enum { LIMIT = 1248, SORT = 1024, STRIDE = 0xa000, WAVE = 0x7f800 };
_Static_assert(sizeof(Particle) == 8, "cartridge sample stride");
_Static_assert(FRAMES * N * sizeof(Particle) == 0x3c0000, "timeline capacity");
#define CACHE ((volatile u32 *)0x22400000)
#define WATER ((volatile u32 *)0x227c0000)
#define SCRATCH ((u8 *)0x00200000)
static Command list[LIMIT + 16];
volatile Command *cmd;
volatile u16 *gouraud;
static u16 first[SORT], last[SORT], next[LIMIT + 16];
static int buffer, prev, buttons, timing, stopped, stats;
int pan, lift, page, exposure, motion, camera_trim;
int yaw0, tilt, bank_angle, lens, distance, center_x, center_y;
static int ca, sa, cb, sb, cc, sc;
Vec target;
_Alignas(4) Particle cloud[N];

void transfer(volatile u16 *dst, const u16 *src, int length) {
    for (; length > 0; length -= 2)
        *dst++ = *src++;
}

static int count(const u8 **p, int length) {
    if (length == 15) {
        int x;
        do {
            x = *(*p)++;
            length += x;
        } while (x == 255);
    }
    return length;
}

// Raw LZ4 block to low RAM before aligned bus writes.
void load(volatile u16 *dst, const u8 *pack) {
    const u8 *p = pack + 4, *end = p + *(const u32 *)pack;
    u8 *q = SCRATCH;
    while (p < end) {
        int tok = *p++;
        int n = count(&p, tok >> 4);
        while (n--)
            *q++ = *p++;
        if (p == end)
            break;
        u8 *match = q - (p[0] + p[1] * 256);
        p += 2;
        n = 4 + count(&p, tok & 15);
        while (n--)
            *q++ = *match++;
    }
    if (dst != (volatile u16 *)SCRATCH)
        transfer(dst, (const u16 *)SCRATCH, q - SCRATCH);
}
static void halt(int code) {
    TRACE[0] = code;
    for (;;) {
    }
}
static void vblank(void) {
    while (TVSTAT & 8) {
    }
    while (!(TVSTAT & 8)) {
    }
}
static int clock_read(void) {
    int hi = FRC_H;
    return hi * 256 + FRC_L;
}
static int nibble(int val) {
    SMPC(0x75) = val;
    for (volatile int i = 0; i < 32; i++) {
    }
    return ~SMPC(0x75) & 15;
}
static int pad(void) {
    int v = nibble(0x20);
    v |= nibble(0x40) << 4;
    SMPC(0x75) = 0x60;
    int key = v & ~prev;
    prev = v;
    buttons = v;
    return key;
}
static void background(const u8 *data, int slot) {
    load((volatile u16 *)SCRATCH, data);
    transfer(&CR(256 * slot), (u16 *)SCRATCH, 512);
    transfer(&VR(slot << 17), (u16 *)(SCRATCH + 512), slot == 3 ? 0x1f800 : 0x20000);
}
static void reset(void) {
    TVMD = 0;
    V1(4) = 0;
    V1(0xc) = 0;
    for (int i = 0xe; i <= 0x11e; i += 2)
        V2(i) = 0;
    for (int i = 0x10; i < 0x20; i += 2)
        V2(i) = 0xffff;
    V2(0x78) = V2(0x7c) = V2(0x88) = V2(0x8c) = 1;
    V2(0x28) = 0x12;
    V2(0x10) = V2(0x14) = V2(0x18) = V2(0x1c) = 0x44ff;
    PRINA = 2;
    BGON = 0x101;
    SPCTL = 0x20;
    PRISA = 0;
    VR(0x7fffc) = 0;
    table(0xac, 0x7fffc);
    V1(0) = 0;
    V1(2) = 2;
    V1(6) = V1(8) = 0;
    V1(10) = (40 << 9) | 223;
    TEX(0) = 0x5000;
}

static void progress(int stage) {
    for (int i = 0; i < 64; i++)
        CR(192 + i) = i < stage ? LOADED : EMPTY;
    TRACE[1] = stage;
}

// See Sega STN-47. Reject non-DRAM IDs before enabling any scratch writes.
static void cartridge(void) {
    int id = IO8(0x24ffffff);
    TRACE[6] = id;
    if (id != 0x5c) {
        background(nocart, 0);
        TVMD = 0x8000;
        halt(0x404);
    }
    IO16(0x257efffe) = 1;
    IO32(0x25fe00b0) = 0x23301ff0;
    IO32(0x25fe00b8) = 0x13;
    // Check both halves of each 512 KiB region before trusting a 4 MB ID.
    for (int k = 0; k < 16; k++)
        CACHE[(k >> 1) * 0x20000 + (k & 1) * 0x1ffff] = 0xba5e2100 + k * 0x10001;
    for (int k = 0; k < 16; k++)
        if (CACHE[(k >> 1) * 0x20000 + (k & 1) * 0x1ffff] != 0xba5e2100u + k * 0x10001u) {
            background(nocart, 0);
            TVMD = 0x8000;
            halt(0x405);
        }
    background(loading, 0);
    progress(0);
    TVMD = 0x8000;
    TRACE[0] = 0x100;
    for (int t = 0; t < FRAMES; t++) {
        simulate(t, cloud);
        const u32 *src = (const u32 *)cloud;
        volatile u32 *out = CACHE + t * 256;
        for (int i = 0; i < 256; i++)
            out[i] = src[i];
        if (t % 64 == 63)
            progress((t + 1) >> 6);
    }
    // 256 phases of a fine disturbance field. Extra margin for camera shake.
    for (int j = 0; j < 256; j++) {
        for (int y = 0; y < 256; y++) {
            int u = wave(4 * j + 39 * y, 2) + wave(8 * j - 65 * y, 1) + wave(y * 9 - 4 * j, 2);
            WATER[j * 256 + y] = (u32)(u * 65536);
        }
        if ((j & 63) == 63)
            progress(61 + (j >> 6));
    }
    for (int i = 0; i < 12; i++)
        vblank();
}

static void start(void) {
    cmd = list;
    gouraud = &TEX(0x14020 + buffer * 0x1800);
    for (int i = 0; i < SORT; i++)
        first[i] = 0;
}
void place(int z) {
    int k = cmd - list;
    if (k >= LIMIT)
        halt(0xBAD);
    z = clamp(z, 0, SORT - 1);
    if (first[z])
        next[last[z]] = k;
    else
        first[z] = k;
    last[z] = k;
    next[k] = 0;
}
static void end(void) {
    TRACE[3] = cmd - list;
    if ((u32)gouraud > 0x25c15820u + buffer * 0x1800)
        halt(0xBAD);
    volatile Command *out = (volatile Command *)(0x25c00020 + buffer * STRIDE);
    out->ctrl = 9;
    out->c = pt(319, 223);
    out++;
    out->ctrl = 10;
    out->a = pt(0, 0);
    out++;
    out->ctrl = 4;
    out->mode = 0xc0;
    out->color = 0;
    out->a = pt(0, 176);
    out->b = pt(319, 176);
    out->c = pt(319, 223);
    out->d = pt(0, 223);
    out++;
    for (int z = SORT - 1; z >= 0; z--) {
        for (int j = first[z]; j; j = next[j]) {
            const u32 *p = (const u32 *)&list[j - 1];
            volatile u32 *v = (volatile u32 *)out++;
            v[0] = p[0];
            v[1] = p[1];
            v[2] = p[2];
            v[3] = p[3];
            v[4] = p[4];
            v[5] = p[5];
            v[6] = p[6];
            v[7] = p[7];
        }
    }
    out->ctrl = 0x8000;
}
static void swap(void) {
    TEX(2) = (0x20 + buffer * STRIDE) >> 3;
    buffer ^= 1;
    V1(0) = 8;
    V1(2) = 3;
}
void focus(int x, int y, int z, int range, int angle, int pitch_angle, int roll_angle, int focal) {
    target = vec(x, y, z);
    distance = range;
    yaw0 = angle + camera_trim;
    tilt = pitch_angle;
    bank_angle = roll_angle;
    lens = focal;
    ca = cs(yaw0);
    sa = sn(yaw0);
    cb = cs(tilt);
    sb = sn(tilt);
    cc = cs(bank_angle);
    sc = sn(bank_angle);
    center_x = 160;
    center_y = 112;
}
Screen view(Vec p) {
    p = sub(p, target);
    int x = (p.x * ca + p.z * sa) >> 12;
    int z = (p.z * ca - p.x * sa) >> 12;
    int y = -(p.y * cb + z * sb) >> 12;
    z = distance + ((z * cb - p.y * sb) >> 12);
    int f = proj(max(z, 12));
    int sx = (x * cc - y * sc) >> 12, sy = (y * cc + x * sc) >> 12;
    return screen(center_x + ((sx * f) >> 18), center_y + ((sy * f) >> 18), z);
}
static int visible(Screen a, Screen b, Screen c, Screen d) {
    if (min(min(a.z, b.z), min(c.z, d.z)) < 10)
        return 0;
    if (max(max(a.x, b.x), max(c.x, d.x)) < 0 || min(min(a.x, b.x), min(c.x, d.x)) >= 320)
        return 0;
    if (max(max(a.y, b.y), max(c.y, d.y)) < 10 || min(min(a.y, b.y), min(c.y, d.y)) >= 214)
        return 0;
    return 1;
}
static Point bounded(Screen p) {
    return pt(clamp(p.x, -960, 960), clamp(p.y, -960, 960));
}
void patch(Screen a, Screen b, Screen c, Screen d, int color, int bias) {
    if (!visible(a, b, c, d))
        return;
    poly(bounded(a), bounded(b), bounded(c), bounded(d), color, 0);
    place(((a.z + b.z + c.z + d.z) >> 2) + bias);
}
void texture(Image im, Screen a, Screen b, Screen c, Screen d, int bias, int shade) {
    if (!visible(a, b, c, d))
        return;
    warp(im.addr, im.w, im.h, bounded(a), bounded(b), bounded(c), bounded(d), shade ? SHADE : 0);
    if (shade)
        gradient(shade, shade, shade, shade);
    place(((a.z + b.z + c.z + d.z) >> 2) + bias);
}
void beam(Screen a, Screen b, int color, int bias) {
    if (min(a.z, b.z) < 10 || min(a.x, b.x) >= 320 || max(a.x, b.x) < 0 || min(a.y, b.y) > 214 ||
        max(a.y, b.y) < 10)
        return;
    line(bounded(a), bounded(b), color);
    place(((a.z + b.z) >> 1) + bias);
}
void card(Image pic, int x, int y, int w, int h, int z, int mode) {
    if (x >= 320 || x + w <= 0 || y >= 224 || y + h <= 0 || w < 1 || h < 1)
        return;
    if (w == pic.w && h == pic.h)
        sprite(pic.addr, pic.w, pic.h, x, y, mode);
    else
        scale(pic.addr, pic.w, pic.h, x, y, w, h, mode);
    place(z);
}
void decal(Image pic, Screen a, int w, int h, int mode) {
    if (a.z < 12)
        return;
    int f = proj(a.z);
    w = (w * f) >> 18;
    h = (h * f) >> 18;
    if (w > 660 || h > 660)
        return;
    card(pic, a.x - w / 2, a.y - h / 2, w, h, a.z, mode);
}
void caption(Image pic, int y, int amount) {
    if (amount < 1)
        return;
    card(pic, 160 - pic.w / 2, y, pic.w, pic.h, 1, amount == 4096 ? 0 : SHADE);
    if (amount != 4096) {
        int k = amount >> 8;
        int col = RGB(k, k, k);
        gradient(col, col, col, col);
    }
}
static void scanout(int t) {
    on_blank();
    V2(0x3c) = page;
    V2(0x2c) = page;
    V2(0x70) = pan;
    V2(0x74) = lift;
    V2(0x9a) = motion ? 2 : 0;
    if (motion) {
        volatile u32 *offsets = WATER + ((t & 255) << 8);
        for (int i = 0; i < 224; i++)
            VR32(WAVE + i * 4) = (pan << 16) + (s32)offsets[i] * motion;
        V2(0x70) = 0;
    }
    int v = clamp(exposure, -255, 200) & 511;
    V2(0x114) = V2(0x116) = V2(0x118) = v;
}
static void draw_frame(int t) {
    start();
    pan = 96;
    lift = 16;
    motion = 0;
    exposure = 0;
    page = 0;
    const volatile u32 *p = CACHE + (t << 8);
    u32 *dst = (u32 *)cloud;
    for (int i = 0; i < 256; i++)
        dst[i] = p[i];
    TRACE[7] = dst[0] ^ dst[127] ^ dst[255];
    scene(t);
    rect(0, 0, 319, 9, 0x8000, 0);
    rect(0, 214, 319, 223, 0x8000, 0);
    if (stats || stopped) {
        card(status, 6, 2, status.w, status.h, 0, 0);
        int x = 6 + (t * 306) / FRAMES;
        rect(6, 218, 312, 219, RGB(6, 7, 9), 0);
        rect(6, 218, x, 219, LOADED, 0);
        rect(x, 216, x + 1, 221, 0xffff, 0);
        if (stopped) {
            rect(304, 2, 306, 7, 0xffff, 0);
            rect(309, 2, 311, 7, 0xffff, 0);
        }
    }
    exposure -= clamp(255 - min(t, FRAMES - t) * 6, 0, 255);
    end();
}
void show(void) {
    TRACE[0] = 0x80;
    IO32(0x25fe00a0) = 0xbfff;
    IO8(0xfffffe16) = 2;
    timing = TVSTAT & 1 ? 3464 : 3496;
    reset();
    cartridge();
    TRACE[0] = 0x200;
    music_init();
    load(&TEX(0x18000), atlas);
    SMPC(0x7d) = 1;
    SMPC(0x79) = SMPC(0x75) = 0x60;
    (void)pad();
    vblank();
    TVMD = 0;
    background(back0, 0);
    background(back1, 1);
    background(back2, 2);
    background(back3, 3);
    stage_init();
    table(0xa0, WAVE);
    V2(0x110) = 0x7f;
    V2(0x114) = V2(0x116) = V2(0x118) = 0x100;
    start();
    end();
    V1(4) = 2;
    TVMD = 0x8000;
    vblank();
    swap();
    while (TVSTAT & 8) {
    }
    V1(0) = 0;
    PRISA = 7;
    int t = 0, old = -1, lastclock = clock_read(), frac = 0, n = 0;
    for (;;) {
        int shot = t / CUT;
        if (shot != old && !stopped && !(buttons & 12)) {
            // The common sound driver reads an absolute longword pointer per cut.
            // Seek its low half to the matching eighth of a second after a scrub.
            SOUND(0x1002 + 4 * shot) = cues[t * 2 / 15];
            SOUND(0x400) = 0x8001 + shot;
            old = shot;
            SCSP(0x400) = 0x20f;
        }
        TRACE[0] = shot;
        TRACE[1] = t;
        TRACE[2] = n++;
        draw_frame(t);
        TRACE[4] = (clock_read() - lastclock) & 65535;
        do {
            vblank();
        } while (!(EDSR & 2));
        swap();
        scanout(t);
        while (TVSTAT & 8) {
        }
        V1(0) = 0;
        int key = pad();
        TRACE[5] = buttons;
        int now = clock_read();
        frac += (now - lastclock) & 65535;
        lastclock = now;
        int step = 0;
        while (frac >= timing) {
            step++;
            frac -= timing;
        }
        if (key & 128)
            stopped ^= 1;
        if (stopped || (buttons & 12)) {
            SCSP(0x400) = 0x200;
            old = -1;
        }
        if (key & 32)
            stats ^= 1;
        if (key & 16)
            t = ((shot + 7) & 7) * CUT;
        else if (key & 64)
            t = ((shot + 1) & 7) * CUT;
        else if (buttons & 12)
            t += (buttons & 4 ? -1 : 1) * (stopped ? 1 : 5);
        else if (!stopped)
            t += step;
        if (buttons & 1)
            camera_trim += 2;
        if (buttons & 2)
            camera_trim -= 2;
        if (t < 0)
            t += FRAMES;
        if (t >= FRAMES)
            t -= FRAMES;
    }
}
