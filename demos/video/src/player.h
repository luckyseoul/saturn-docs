#pragma once
#include "sat.h"
// High work RAM map (1 MB at 0x06000000)
#define BOOKS 0x06010000 // 32 KB of 4x4 patches
#define REFY(k) (0x06018000 + (k) * 0x11800)
#define REFC(k) (0x0603b000 + (k) * 0x4600)
#define RING 0x06044000
enum { RSEC = 256, MSEC = 24 };                     // ring sectors, mirrored sectors
#define VERS(k) ((u16 *)(0x060e0000 + (k) * 0x400)) // 0-1 reference buffers, 2-5 VDP2 pages
#define VBR 0x060f0000
#define JOB ((volatile Job *)0x260f1000)
#define PAGEY(k) (0x25e00000 + (k) * 0x20000)
#define PAGEC(k) (PAGEY(k) + W) // chroma sits to the right of the luma in the same 512x256 bitmap
enum { PAGES = 4 };             // one per VRAM bank

typedef struct {
    u32 magic, version;
    u16 w, h;
    u32 fps, frames, rate, spf, pitch, sectors, lead;
    u16 x0, y0, x1, y1; // picture without its black bars
    u32 preload; // optional sector count in the v2 header padding, zero means 80
    u32 zero_chroma; // 1 when every decoded chroma index is zero, otherwise 0
} Header;
typedef struct {
    u32 go, done;   // frame number + 1
    s32 mrow, srow; // row each CPU is asking for
    s32 sown;       // row the second CPU has settled on
    u32 lift, ticks, rows, alive;
    Frame f;
} Job;

int cd_init(void);
int cd_find(const char *name, void *work, u32 *bytes);
void cd_read(int lba, int n, void *dst);
void cd_play(int lba, int n);
int cd_ready(void);
void cd_take(u32 *dst, int n, u32 *mirror);
void snd_init(int spf, int pitch, u32 fpf);
void snd_block(const u8 *p);
void snd_start(void);
void snd_sync(int fields);
void snd_stop(void);
void meter_draw(int page, int x, int y, const int *v, int n);

static inline void purge(void) {
    IO8(0xfffffe92) = 0x19;
}
static inline int ticks(void) {
    int h = IO8(0xfffffe12);
    return h << 8 | IO8(0xfffffe13);
} // clock / 32
static inline void smpc(int c) {
    while (SMPC(0x63) & 1) {
    }
    SMPC(0x63) = 1;
    SMPC(0x1f) = c;
    while (SMPC(0x63) & 1) {
    }
}
