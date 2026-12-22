#pragma once
typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned int u32;
typedef int s32;
typedef struct __attribute__((aligned(4))) {
    s16 x, y;
} Point;
typedef struct {
    int x, y, z;
} Vec;

#define IO8(a) (*(volatile u8 *)(a))
#define IO16(a) (*(volatile u16 *)(a))
#define IO32(a) (*(volatile u32 *)(a))
#define V1(r) IO16(0x25d00000 + (r))
#define V2(r) IO16(0x25f80000 + (r))
#define SMPC(r) IO8(0x20100000 + (r))
#define CR(i) IO16(0x25f00000 + 2 * (i))
#define VR(i) IO16(0x25e00000 + (i))
#define VR32(i) IO32(0x25e00000 + (i))
#define TEX(i) IO16(0x25c00000 + (i))
#define SCSP(i) IO16(0x25b00000 + (i))
#define SOUND(i) IO16(0x25a00000 + (i))
#define TVMD V2(0)
#define TVSTAT V2(4)
#define BGON V2(0x20)
#define SPCTL V2(0xe0)
#define CCCTL V2(0xec)
#define PRISA V2(0xf0)
#define PRINA V2(0xf8)
#define EDSR V1(0x10)
#define FRC_H IO8(0xfffffe12)
#define FRC_L IO8(0xfffffe13)
#define RGB(r, g, b) ((u16)(0x8000 | (r) | ((g) << 5) | ((b) << 10)))
#define HALF 3
#define SHADE 4
#define ASSET 0x24000
#define HUD 0x1f800
#define TRACE ((volatile u32 *)0x26003f10)

#include "data.h"
static inline int min(int a, int b) {
    return a < b ? a : b;
}
static inline int max(int a, int b) {
    return a > b ? a : b;
}
static inline int clamp(int a, int b, int c) {
    return max(b, min(a, c));
}
static inline int ab(int a) {
    return a < 0 ? -a : a;
}
static inline int sn(int a) {
    return sine[a & 1023];
}
static inline int cs(int a) {
    return sn(a + 256);
}
static inline int wave(int a, int r) {
    return (sn(a) * r) >> 12;
}
static inline int mul(int a, int b) {
    return (a * b) >> 12;
}
static inline Point pt(int x, int y) {
    return (Point){x, y};
}
static inline Vec vec(int x, int y, int z) {
    return (Vec){x, y, z};
}
static inline Vec yaw(Vec a, int c, int s) {
    return vec(mul(c, a.x) + mul(s, a.z), a.y, mul(c, a.z) - mul(s, a.x));
}
static inline Vec pitch(Vec a, int c, int s) {
    return vec(a.x, mul(c, a.y) - mul(s, a.z), mul(s, a.y) + mul(c, a.z));
}
static inline Vec roll(Vec a, int c, int s) {
    return vec(mul(c, a.x) - mul(s, a.y), mul(s, a.x) + mul(c, a.y), a.z);
}
static inline Point project(Vec a, int x, int y, int f) {
    int q = inv[clamp(a.z, 1, 1023)] * f;
    return pt(x + ((a.x * q) >> 18), y + ((a.y * q) >> 18));
}
static inline void table(int reg, int addr) {
    V2(reg) = addr >> 17;
    V2(reg + 2) = addr >> 1;
}
static inline void smpc(int cmd) {
    while (SMPC(0x63) & 1) {
    }
    SMPC(0x63) = 1;
    SMPC(0x1f) = cmd;
    while (SMPC(0x63) & 1) {
    }
}

typedef struct {
    u16 ctrl, link, mode, color, source, size;
    Point a, b, c, d;
    u16 gouraud, unused;
} Command;
_Static_assert(sizeof(Command) == 32, "VDP1 command stride");
extern int prev_pad;
extern volatile Command *cmd;
extern volatile u16 *gouraud;
static inline void poly(Point a, Point b, Point c, Point d, int color, int mode) {
    volatile Command *p = cmd++;
    p->ctrl = 4;
    p->mode = 0xc0 | mode;
    p->color = color;
    p->a = a;
    p->b = b;
    p->c = c;
    p->d = d;
}
static inline void gradient(int a, int b, int c, int d) {
    volatile u16 *p = gouraud;
    cmd[-1].gouraud = (u32)p >> 3;
    p[0] = a;
    p[1] = b;
    p[2] = c;
    p[3] = d;
    gouraud = p + 4;
}
static inline void line(Point a, Point b, int color) {
    volatile Command *p = cmd++;
    p->ctrl = 6;
    p->mode = 0xc0;
    p->color = color;
    p->a = a;
    p->b = b;
}
static inline void sprite(int addr, int w, int h, int x, int y, int mode) {
    volatile Command *p = cmd++;
    p->ctrl = 0;
    p->mode = 0xa8 | mode;
    p->source = addr >> 3;
    p->size = (w << 5) | h;
    p->a = pt(x, y);
}
static inline void warp(int addr, int w, int h, Point a, Point b, Point c, Point d, int mode) {
    volatile Command *p = cmd++;
    p->ctrl = 2;
    p->mode = 0xa8 | mode;
    p->source = addr >> 3;
    p->size = (w << 5) | h;
    p->a = a;
    p->b = b;
    p->c = c;
    p->d = d;
}
static inline void scale(int addr, int w, int h, int x, int y, int sx, int sy, int mode) {
    volatile Command *p = cmd++;
    p->ctrl = 1;
    p->mode = 0xa8 | mode;
    p->source = addr >> 3;
    p->size = (w << 5) | h;
    p->a = pt(x, y);
    p->c = pt(x + sx - 1, y + sy - 1);
}
void transfer(volatile u16 *dst, const u16 *src, int bytes);
void load(volatile u16 *dst, const u8 *pack);
void sky(const u8 *pack);
void music_init(void);
void glass_init(void);
void glass(int t);
void reef_init(void);
void reef(int t);
void orrery_init(void);
void orrery(int);
void turn_planes(int);
void lake_init(void);
void lake_frame(int);
void lake_vblank(void);
void city_init(void);
void city_frame(int);
void shadow_init(void);
void shadow(int);
void shadow_vblank(void);
void nova_init(void);
void nova(int);
void nova_vblank(int);
void setup(int scene);
void nova_stop(void);
void render(int scene, int t);
void raster(int scene, int t);
