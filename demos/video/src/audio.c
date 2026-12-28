// Sound: the SH-2 queues compressed blocks, the 68000 decodes them (src/sound.s), two SCSP voices loop
// over the result.
#include "player.h"
enum { BLOCKS = 12, SLOTS = 8 };
#define RAM 0x25a00000
extern const u16 sound_bin[], sound_end[];
static const s16 T[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,   21,    23,
    25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,   73,    80,
    88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,  253,   279,
    307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,  876,   963,
    1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749, 3024,  3327,
    3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487,
    12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static int bytes, base, seen, turn;
static u32 step, frac;
static u16 queued;

void snd_init(int n, int pitch, u32 fpf) {
    bytes = n + 8;
    base = pitch;
    step = BLOCKS * fpf; // fields per turn of the ring, 16.16
    queued = 0;
    smpc(7); // hold the 68000 while its program is replaced (ST-TECH-51 allows only that)
    SCSP(0x400) = 0x020f;
    for (int i = 0; i < 0x400; i += 2)
        SCSP(i) = 0;
    for (u32 a = 0; a < 0x30000; a += 4)
        IO32(RAM + a) = 0;
    volatile u16 *o = (volatile u16 *)RAM;
    for (const u16 *p = sound_bin; p < sound_end;)
        *o++ = *p++;
    for (int i = 0; i < 89; i++)
        for (int k = 0; k < 16; k++) {
            int s = T[i], m = k & 7, d = s >> 3, x = i + (m < 4 ? -1 : (m - 3) * 2);
            if (m & 4)
                d += s;
            if (m & 2)
                d += s >> 1;
            if (m & 1)
                d += s >> 2;
            if (d > 32767)
                d = 32767;
            x = x < 0 ? 0 : x > 88 ? 88 : x;
            IO16(RAM + 0x2000 + i * 64 + k * 4) = k & 8 ? -d : d;
            IO16(RAM + 0x2002 + i * 64 + k * 4) = (x - i) * 64;
        }
    IO16(RAM + 0x104) = bytes;
    IO16(RAM + 0x106) = n / 8 - 1;
    IO16(RAM + 0x108) = n * 2;
    for (int v = 0; v < 2; v++) {
        int r = v * 0x20;
        SCSP(r + 2) = 0;
        SCSP(r + 4) = 0;
        SCSP(r + 6) = BLOCKS * n - 1;
        SCSP(r + 8) = 31;
        SCSP(r + 10) = 31;
        SCSP(r + 12) = 0;
        SCSP(r + 16) = pitch;
        SCSP(r + 22) = 0xe000 | (v ? 0x0f00 : 0x1f00);
        SCSP(r) = 0x0820 | (v + 1);
    }
    smpc(6);
}
void snd_start(void) {
    SCSP(0x408) = 0; // watch voice 0
    seen = turn = frac = 0;
    SCSP(0) = SCSP(0) | 0x1000;
}
// Sound and picture run from different crystals, so they drift apart in a long movie. Called every
// field: when the voice goes back to the start of the ring, compare with the field that should be on
// screen and lean on the pitch by two steps (0.13%, about two cents) until they agree again.
void snd_sync(int fields) {
    int at = SCSP(0x408) >> 7 & 15; // position in units of 4096 samples
    if (at < seen) {
        frac += step;
        turn += frac >> 16;
        frac &= 65535;
        int d = fields - turn; // 1 when in step, since the turn is noticed at the next blanking
        int p = base + (d > 1 ? 2 : d < 1 ? -2 : 0);
        SCSP(0x10) = p;
        SCSP(0x30) = p;
    }
    seen = at;
}
void snd_stop(void) {
    SCSP(0) = SCSP(0) & ~0x0800;
    SCSP(0x20) = SCSP(0x20) & ~0x0800;
    SCSP(0) = SCSP(0) | 0x1000;
}
void snd_block(const u8 *p) {
    const u32 *s = (const u32 *)p;
    while ((u16)(queued - IO16(RAM + 0x102)) >= SLOTS) {
    }
    volatile u32 *o = (volatile u32 *)(RAM + 0x4000 + (queued & (SLOTS - 1)) * bytes);
    for (int i = bytes / 8; i; i--, o += 2) {
        u32 a = *s++, b = *s++;
        o[0] = a, o[1] = b;
    }
    IO16(RAM + 0x100) = ++queued;
}
