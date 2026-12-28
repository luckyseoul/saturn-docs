// CD block streaming. Works the same from a pressed disc, a CD-R, Fenrir/Satiator (same CD block) or
// SAROO (emulated CD block).
#include "player.h"
#define HIRQ IO16(0x25890008)
#define CR(n) IO16(0x25890014 + (n) * 4)
#define FIFO IO32(0x25818000)
enum { CMOK = 1, DRDY = 2, ESEL = 0x40, EHST = 0x80, EFLS = 0x200 };

static u16 rs[5];
static int cmd(int a, int b, int c, int d) {
    HIRQ = (u16)~CMOK;
    CR(1) = a, CR(2) = b, CR(3) = c, CR(4) = d;
    for (int i = 0; !(HIRQ & CMOK); i++)
        if (i > 2000000)
            return -1;
    rs[1] = CR(1), rs[2] = CR(2), rs[3] = CR(3), rs[4] = CR(4);
    return rs[1] >> 8;
}
static void waitirq(int m) {
    for (int i = 0; !(HIRQ & m) && i < 2000000; i++) {
    }
}
static void sel(int a, int b, int c, int d) {
    HIRQ = (u16)~ESEL;
    cmd(a, b, c, d);
    waitirq(ESEL);
}
int cd_ready(void) { // sectors waiting in partition 0
    int s = cmd(0x5100, 0, 0, 0);
    return s < 0 || s == 0xff ? 0 : rs[4];
}
// Move n sectors to memory. Sectors landing in the first part of the ring are mirrored past its end.
void cd_take(u32 *dst, int n, u32 *mirror) {
    HIRQ = (u16) ~(DRDY | EHST);
    for (;;) {
        int s = cmd(0x6300, 0, 0, n); // get then delete
        if (s != 0xff && !(s & 0x80))
            break;
    }
    waitirq(DRDY);
    u32 *d = NOCACHE(dst), *m = mirror ? NOCACHE(mirror) : 0;
    for (int i = n * 64; i; i--) {
        u32 a = FIFO, b = FIFO, c = FIFO, e = FIFO;
        d[0] = a, d[1] = b, d[2] = c, d[3] = e;
        if (m)
            m[0] = a, m[1] = b, m[2] = c, m[3] = e, m += 4;
        a = FIFO, b = FIFO, c = FIFO, e = FIFO;
        d[4] = a, d[5] = b, d[6] = c, d[7] = e;
        if (m)
            m[0] = a, m[1] = b, m[2] = c, m[3] = e, m += 4;
        d += 8;
    }
    cmd(0x0600, 0, 0, 0);
    waitirq(EHST);
}
void cd_play(int lba, int n) {
    u32 s = 0x800000 + lba + 150, e = 0x800000 + n;
    cmd(0x4800, 0, 0, 0); // empty the partition
    waitirq(ESEL);
    cmd(0x1000 | s >> 16, s & 0xffff, e >> 16, e & 0xffff);
}
static void read(int lba, int n, void *dst) {
    cd_play(lba, n);
    u8 *d = dst;
    while (n) {
        int k = cd_ready();
        if (k > n)
            k = n;
        if (k > 16)
            k = 16;
        if (!k)
            continue;
        cd_take((u32 *)d, k, 0);
        d += k * 2048, n -= k;
    }
}
int cd_init(void) {
    cmd(0x7500, 0, 0, 0); // stop any file access the loader left running
    waitirq(EFLS);
    cmd(0x0600, 0, 0, 0);
    cmd(0x0400, 0, 0, 0x040f); // double speed
    sel(0x48fc, 0, 0, 0);
    cmd(0x6000, 0, 0, 0); // 2048 byte sectors
    waitirq(ESEL);
    cmd(0xe100, 0, 0, 0);
    if (!rs[2]) { // a loader normally leaves the disc authenticated already
        HIRQ = (u16)~EFLS;
        cmd(0xe000, 0, 0, 0);
        for (int i = 0; i < 40; i++) {
            waitirq(EFLS);
            cmd(0xe100, 0, 0, 0);
            if (rs[2])
                break;
        }
        if (!rs[2])
            return 1;
    }
    sel(0x4400, 0, 0, 0);      // filter 0: accept everything
    sel(0x4603, 0x00ff, 0, 0); // true output to partition 0
    sel(0x3000, 0, 0, 0);      // drive feeds filter 0
    return 0;
}
static u32 le(const u8 *p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24;
}
int cd_find(const char *name, void *work, u32 *bytes) {
    u8 *w = work;
    read(16, 1, w);
    const u8 *r = NOCACHE(w + 156);
    int lba = le(r + 2), n = (le(r + 10) + 2047) >> 11;
    read(lba, n, w);
    r = NOCACHE(w);
    for (const u8 *e = r + n * 2048; r < e && r[0]; r += r[0]) {
        int k = 0;
        while (name[k] && k < r[32] && name[k] == r[33 + k])
            k++;
        if (!name[k] && (k == r[32] || r[33 + k] == ';')) {
            *bytes = le(r + 10);
            return le(r + 2);
        }
    }
    return 0;
}
void cd_read(int lba, int n, void *dst) {
    read(lba, n, dst);
}
