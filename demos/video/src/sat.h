#pragma once
typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef short s16;
typedef unsigned int u32;
typedef int s32;
#define IO8(a) (*(volatile u8 *)(a))
#define IO16(a) (*(volatile u16 *)(a))
#define IO32(a) (*(volatile u32 *)(a))
#define V2(r) IO16(0x25f80000 + (r))
#define V1(r) IO16(0x25d00000 + (r))
#define SMPC(r) IO8(0x20100000 + (r))
#define SCSP(i) IO16(0x25b00000 + (i))
#define TRACE ((volatile u32 *)0x26003f10)
#define NOCACHE(p) ((void *)((u32)(p) | 0x20000000))

enum { W = 320, H = 224, CW = 160, CH = 112, MBW = 20, MBH = 14 };

// 2 KB of zero wait on-chip RAM per CPU (cache in two-way mode)
#define CHIP 0xc0000000
#define SCRY ((u32 *)(CHIP + 0x000)) // 16x16 luma
#define SCRC ((u32 *)(CHIP + 0x100)) // 8x8 chroma
// 512 bytes at 0x140..0x33f. MOV.B sign extends a chroma code, so address
// the table from the middle and use the signed byte directly as the index.
#define LIFT ((u16 *)(CHIP + 0x240))
#define CHIPTOP (CHIP + 0x800)

typedef struct {
    u8 *y, *c;
    u32 vy, vc;
} Dst;
typedef void Mc(const u8 *src, u32 *dst, int adv, int rows);
extern Mc *const mc16[2][4][4], *const mc8[2][4][4], *const cc8[4], *const cc4[4];
const u8 *patch_y(const u8 *p, u32 *dst, const u32 *end, int quads);
const u8 *patch_c(const u8 *p, u32 *dst, const u32 *book);
void put_scratch(const u32 *y, const u32 *c, const Dst *d, const u16 *lift);
void put_ref(const u8 *y, const u8 *c, const Dst *d, const u16 *lift);
void put_page(const u8 *y, const u8 *c, const Dst *d, const u16 *lift);

typedef struct {
    const u8 *video;   // row table + row streams
    u8 *cy, *cc;       // reference being built
    const u8 *ry, *rc; // previous frame
    u32 vy, vc;        // VDP2 pages being built
    const u32 *yend, *cbook;
    int round;
    u16 *vcur, *vref, *vpage; // content version of every block: this buffer, last frame, this VDP2 page
    int id;
} Frame;
void decode_row(const Frame *f, int r);
void decode_gray(const Frame *f, int r);
void lift_table(const u8 *lift);
