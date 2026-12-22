#include "saturn.h"
extern const u16 driver[], driver_end[];

void music_init(void) {
    smpc(7); // Halt the sound CPU before replacing its program.
    SCSP(0x400) = 0x200;
    for (int i = 0; i < 0x400; i += 2)
        SCSP(i) = 0;
    SCSP(0x41e) = 0;
    SCSP(0x42a) = 0;
    transfer(&SOUND(0), driver, (u32)driver_end - (u32)driver);
    SOUND(0x400) = 0;
    load(&SOUND(0x1000), score);
    load(&SOUND(0x10000), instruments);
    smpc(6);
}
