#pragma once
#include "saturn.h"

// World coordinates in artist units, +y up. 1024 phase units per turn.
typedef struct {
    s16 x, y, z;
    u16 effect;
} Particle;
typedef struct {
    int x, y, z;
} Screen;
typedef struct {
    int addr, w, h;
} Image;
enum { N = 128, SECONDS = 64, FRAMES = SECONDS * 60, CUT = 480 };
extern Particle cloud[N];
extern int yaw0, tilt, bank_angle, lens, distance, center_x, center_y;
extern int pan, lift, page, exposure, motion;
extern int camera_trim;
extern Vec target;

void simulate(int time, Particle *frame);
void scene(int time);
void focus(int x, int y, int z, int range, int angle, int pitch_angle, int roll_angle, int focal);
Screen view(Vec p);
void place(int z);
void card(Image pic, int x, int y, int w, int h, int z, int mode);
void decal(Image pic, Screen a, int size, int height, int mode);
void beam(Screen a, Screen b, int color, int bias);
void patch(Screen a, Screen b, Screen c, Screen d, int color, int bias);
void texture(Image im, Screen a, Screen b, Screen c, Screen d, int bias, int shade);
void caption(Image pic, int y, int amount);
void stage_init(void);
void on_blank(void);

static inline Vec add(Vec a, Vec b) {
    return vec(a.x + b.x, a.y + b.y, a.z + b.z);
}
static inline Vec sub(Vec a, Vec b) {
    return vec(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline Vec mid(Vec a, Vec b) {
    return vec((a.x + b.x) >> 1, (a.y + b.y) >> 1, (a.z + b.z) >> 1);
}
static inline Vec times(Vec a, int q) {
    return vec(mul(a.x, q), mul(a.y, q), mul(a.z, q));
}
static inline Vec forward(Vec p, int a) {
    return yaw(p, cs(a), sn(a));
}
static inline Point xy(Screen a) {
    return pt(a.x, a.y);
}
static inline Screen screen(int x, int y, int z) {
    return (Screen){x, y, z};
}
static inline int mix(int a, int b, int q) {
    return a + mul(b - a, q);
}
static inline int ease(int t, int length) {
    int x = clamp(t, 0, length) * 4096 / length;
    return mul(mul(x, x), 12288 - 2 * x);
}
static inline int fade(int t, int total, int len) {
    return clamp(min(t, total - t) * 4096 / len, 0, 4096);
}
static inline int proj(int z) {
    return inv[clamp(z, 1, 2047)] * lens;
}
static inline int radius(int z, int n) {
    return (n * proj(z)) >> 18;
}
static inline void rect(int x, int y, int x1, int y1, int c, int z) {
    poly(pt(x, y), pt(x1, y), pt(x1, y1), pt(x, y1), c, 0);
    place(z);
}
static inline void stroke(Point a, Point b, int col, int z) {
    line(a, b, col);
    place(z);
}
static inline void panel(Vec a, Vec b, Vec c, Vec d, int col, int bias) {
    patch(view(a), view(b), view(c), view(d), col, bias);
}
static inline void face(Image im, Vec a, Vec b, Vec c, Vec d, int bias, int shade) {
    texture(im, view(a), view(b), view(c), view(d), bias, shade);
}
static inline void ray(Vec a, Vec b, int c, int bias) {
    beam(view(a), view(b), c, bias);
}
static inline void flare(Image im, Vec v, int size, int bias) {
    Screen p = view(v);
    p.z += bias;
    decal(im, p, size, size, 0);
}
