#include "saturn.h"

#define STATION 0x3c000

void city_init(void) {
    const u8 *p = rooftop;
    for (int i = 0; i < 2; i++) {
        load((volatile u16 *)0x00200000, p);
        transfer(&CR(256 * i), (const u16 *)0x00200000, 32);
        transfer(&VR(i * 0x40000), (const u16 *)0x00200020, 448 * 512);
        p = skyline;
    }
    for (int i = 0; i < 448; i++)
        VR32(STATION + 4 * i) = 0;
    V2(0x28) = 0x0e0e; // NBG0, NBG1. 1024x512 bitmaps, 16 colors each.
    V2(0x2c) = 0x0100;
    V2(0x3c) = 0x0020;
    V2(0x10) = V2(0x14) = 0x4fff;
    V2(0x18) = V2(0x1c) = 0x5fff;
    table(0xa0, STATION);
    V2(0x9a) = 2;
    PRINA = 0x0205;
    PRISA = 0;
    BGON = 0x203;
}
void city_frame(int t) {
    if (TVSTAT & 2)
        return; // pan once per complete interlace pair
    int travel = wave(t / 2 - 256, 185) + 185;
    int train = (t * 2) & 1023;
    // Three independent scroll bands. Keep the near roof and title locked.
    for (int i = 0; i < 290; i++)
        VR32(STATION + 4 * i) = travel << 16;
    for (int i = 290; i < 346; i++)
        VR32(STATION + 4 * i) = train << 16;
    V2(0x80) = 211 + wave(t / 2 - 256, 122);
    CR(7) = RGB(31, 7 + wave(t * 9, 4), 15 + wave(t * 9, 6));
    CR(12) = RGB(5, 23 + wave(t * 7, 6), 26 + wave(t * 7, 5));
    CR(256 + 6) = RGB(29 + wave(t * 6, 2), 11, 17 + wave(t * 5, 6));
    CR(256 + 12) = RGB(7, 14 + wave(t * 4, 6), 21 + wave(t * 4, 4));
}
