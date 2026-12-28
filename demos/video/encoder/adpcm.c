// s16le stereo on stdin -> IMA blocks: per frame, per channel {s16 predictor, u8 index, u8 0, n/2 bytes
// high nibble first}
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static const int T[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,   21,    23,
    25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,   73,    80,
    88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,  253,   279,
    307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,  876,   963,
    1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749, 3024,  3327,
    3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487,
    12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int I[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
int main(int c, char **v) {
    int n = atoi(v[1]);
    int16_t *b = malloc(n * 4);
    int p[2] = {0}, x[2] = {0};
    size_t got;
    while ((got = fread(b, 4, n, stdin)) > 0) {
        for (size_t i = got * 2; i < (size_t)n * 2; i++)
            b[i] = 0;
        for (int ch = 0; ch < 2; ch++) {
            putchar(p[ch] >> 8), putchar(p[ch]), putchar(x[ch]), putchar(0);
            int hold = 0;
            for (int i = 0; i < n; i++) {
                int s = T[x[ch]], d = b[i * 2 + ch] - p[ch], k = 0;
                if (d < 0)
                    k = 8, d = -d;
                int q = s >> 3;
                if (d >= s)
                    k |= 4, d -= s, q += s;
                if (d >= s >> 1)
                    k |= 2, d -= s >> 1, q += s >> 1;
                if (d >= s >> 2)
                    k |= 1, q += s >> 2;
                if (q > 32767)
                    q = 32767; // the 68000 works in 16 bits
                p[ch] += k & 8 ? -q : q;
                if (p[ch] > 32767)
                    p[ch] = 32767;
                if (p[ch] < -32768)
                    p[ch] = -32768;
                x[ch] += I[k & 7];
                if (x[ch] < 0)
                    x[ch] = 0;
                if (x[ch] > 88)
                    x[ch] = 88;
                if (i & 1)
                    putchar(hold << 4 | k);
                else
                    hold = k;
            }
        }
    }
}
