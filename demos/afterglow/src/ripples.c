#include "saturn.h"

#define PC IO32(0x25fe0080)
#define PROGRAM IO32(0x25fe0084)
#define ADDRESS IO32(0x25fe0088)
#define DATA IO32(0x25fe008c)

// SCU DSP, 64 complex rotations. MD0/1 hold the depth-dependent wave
// shape as a sine/cosine pair. MD2 is the time phase. MD3 gets Q24 dx.
// Deliberately leave a multiplier latency slot and the BTM delay slot.
static const u32 kernel[] = {0x00001c00, // MOV #0,CT0
                             0x00001d00, // MOV #0,CT1
                             0x00001f00, // MOV #0,CT3
                             0x00001a3f, // MOV #63,LOP
                             0x00001b05, // MOV #5,TOP
                             0x00001e00, // MOV #0,CT2
                             0x024b8000, // MOV MC0,X  MOV MC2,Y  CLR A
                             0,
                             0x01000000, // MOV MUL,P
                             0x02588000, // MOV MC1,X  MOV M2,Y
                             0x10040000, // ADD  MOV ALU,A
                             0x01000000, // MOV MUL,P
                             0x10003309, // ADD  MOV ALL,MC3
                             0xe0000000, // BTM
                             0,
                             0xf0000000, // END
                             0};
static int basis(int i, int phase) {
    return (sn(phase + 38 * i - (i * i >> 2)) * (i + 22)) >> 4;
}
void ripple_init(void) {
    PC = 0;
    PC = 0x8000;
    for (unsigned j = 0; j < sizeof(kernel) / 4; j++)
        PROGRAM = kernel[j];
    PC = 0x8000;
    for (int k = 0; k < 2; k++) {
        ADDRESS = k * 64;
        for (int i = 0; i < 64; i++)
            DATA = basis(i, k * 256);
    }
}
void ripple_start(int t) {
    PC = 0x8000;
    ADDRESS = 128;
    DATA = cs(t * 6);
    DATA = sn(t * 6);
    PC = 0x10000;
}
void ripple_finish(u32 *dst, int t) {
    int tries = 4096;
    while ((PC & 0x10000) && --tries) {
    }
    PC = 0x8000;
    ADDRESS = 192;
    int wrong = 0;
    for (int i = 0; i < 64; i++) {
        int raw = DATA;
        // Check the whole first vector, then the endpoints. Fall back
        // to the same fixed-point expression if the DSP misses its budget.
        if (i == 0 || i == 63 || !t || wrong || !tries) {
            int ref = basis(i, 0) * cs(t * 6) + basis(i, 256) * sn(t * 6);
            if (raw != ref) {
                wrong++;
                raw = ref;
            }
        }
        dst[i] += ((raw >> 24) * 65536);
    }
    TRACE[7] = 0x40000 + wrong;
}
