// Load meter written straight into a hidden page. The reference buffers stay clean, so the movie is
// never affected.
#include "player.h"
// 3x5 glyphs, one row per octal digit: 0-9 then the letters used below
static const u16 G[] = {075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717};
static const struct {
    char c;
    u16 g;
} L[] = {{'F', 074644}, {'P', 075744}, {'S', 074717}, {'L', 044447}, {'A', 075755}, {'T', 072222},
         {'E', 074647}, {'M', 057755}, {'B', 065656}, {'%', 051245}, {'K', 055655}};
void meter_draw(int page, int left, int top, const int *v, int n) {
    static const char *const name[] = {"F", "LATE", "M%", "S%", "BKB"};
    volatile u32 *o = (volatile u32 *)(PAGEY(page) + top * 512 + left);
    static u8 px[10][160];
    for (int y = 0; y < 10; y++)
        for (int x = 0; x < 160; x += 4)
            *(u32 *)&px[y][x] = 0x10101010;
    int x = 3;
    for (int i = 0; i < n; i++) {
        char t[12];
        int k = 0, q = v[i], m = 0;
        for (const char *s = name[i]; *s; s++)
            t[k++] = *s;
        char d[8];
        do
            d[m++] = '0' + q % 10, q /= 10;
        while (q && m < 6);
        while (m)
            t[k++] = d[--m];
        for (int j = 0; j < k && x < 156; j++, x += 4) {
            int g = 0;
            if (t[j] <= '9' && t[j] >= '0')
                g = G[t[j] - '0'];
            else
                for (u32 z = 0; z < sizeof L / sizeof *L; z++)
                    if (L[z].c == t[j])
                        g = L[z].g;
            for (int b = 0; b < 15; b++)
                if (g & (0x4000 >> b))
                    px[2 + b / 3][x + b % 3] = 235;
        }
        x += 4;
    }
    for (int y = 0; y < 10; y++, o += 128)
        for (int j = 0; j < 40; j++)
            o[j] = ((u32 *)px[y])[j];
}
