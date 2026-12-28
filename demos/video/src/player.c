// ChromaLift. VDP2 adds full-resolution lifted luma and half-resolution colour.
#include "player.h"

typedef struct {
    u32 due;
    const u32 *pal;
} Show;
static volatile Show queue[PAGES];
static volatile u32 field, late;
static u32 first;                 // field of the first picture
static volatile int ready, shown; // frames decoded, frames that have reached the screen

static void display(int k) {
    // The page on show is read in T0-T3. The others keep those slots empty, so the free slots match in
    // both halves of a bank pair and 32-bit writes stay safe (saturn-docs,
    // reverse-engineering/quirks.md).
    for (int i = 0; i < PAGES; i++)
        V2(0x10 + i * 4) = i == k ? 0x4455 : 0xffff;
    V2(0x3c) = k << 4 | k;
}
__attribute__((interrupt_handler)) static void vblank(void) {
    field++;
    if (shown < ready) {
        volatile Show *q = &queue[shown % PAGES];
        if ((s32)(field - q->due) >= 0) {
            const u32 *p = q->pal;
            if (p) {
                volatile u32 *c = (volatile u32 *)0x25f00400;
                for (int i = 0; i < 256; i++)
                    *c++ = *p++;
            }
            display(shown % PAGES);
            if (field != q->due)
                late++;
            if (!shown)
                V2(0) = 0x8000, first = field, snd_start();
            shown++;
            TRACE[8] = shown;
        }
    }
    if (shown)
        snd_sync(field - first);
    IO32(0x25fe00a0) =
        0xbffe; // the SCU masks every source when it hands out a vector: arm the next one
}
__attribute__((interrupt_handler)) static void stray(void) {}

static void video_init(void) {
    V1(4) = 0;
    V2(0) = 0;
    for (int i = 0xe; i <= 0x11e; i += 2)
        V2(i) = 0;
    V2(0x0e) = 0x2300; // 1024 colours of 24 bits, both VRAM halves split into banks
    for (int i = 0x10; i < 0x20; i += 4)
        V2(i) = 0xffff, V2(i + 2) = 0xeeee;
    V2(0x28) = 0x1212;            // NBG0 and NBG1: 512x256 bitmaps, 256 colours
    V2(0x2c) = 0x0100;            // chroma uses the second 256 colours
    V2(0x78) = V2(0x7c) = 1;      // luma 1:1
    V2(0x80) = W;                 // chroma starts right of the luma
    V2(0x8a) = V2(0x8e) = 0x8000; // and is stretched 2x by the scroll hardware
    V2(0xf8) = 0x0304;
    V2(0xec) = 0x0101;               // add NBG1 to NBG0
    V2(0xac) = 3, V2(0xae) = 0xfffe; // black back screen
    for (u32 a = 0; a < 0x80000; a += 4)
        IO32(0x25e00000 + a) = 0;
    V2(0x20) = 0x0303;
}

static Header hd;
static inline void row(const Frame *f, int r) {
#ifdef SLOW
    // Test build only: stretch every block row by SLOW percent on both CPUs.
    int t = ticks();
#endif
    if (hd.zero_chroma)
        decode_gray(f, r);
    else
        decode_row(f, r);
#ifdef SLOW
    int d = (ticks() - t) & 65535, e = d + d * SLOW / 100;
    while (((ticks() - t) & 65535) < e) {
    }
#endif
}

void worker(void) {
    IO8(0xfffffe16) = 1;
    u32 seen = 0;
    JOB->alive = 1;
    for (;;) {
        while (JOB->go == seen)
            for (int i = 0; i < 16; i++)
                __asm__ volatile("nop");
        seen = JOB->go;
        int t = ticks(), n = 0;
        purge();
        Frame f = *(Frame *)&JOB->f;
        if (JOB->lift)
            lift_table((const u8 *)JOB->lift);
        for (int r = MBH - 1; r >= 0; r--) {
            JOB->srow = r;
            if (JOB->mrow >= r) {
                JOB->srow = r + 1;
                break;
            }
            JOB->sown = r;
            row(&f, r);
            n++;
        }
        JOB->rows = n;
        JOB->ticks = (ticks() - t) & 65535;
        JOB->done = seen;
    }
}
extern void second(void);

static u32 rd, wrs, left; // ring: bytes consumed, sectors stored, sectors still on the disc
static int feed(void) {
    static int last;
    int room = RSEC - (int)(wrs - (rd >> 11));
    if (!left || room <= 0)
        return 0;
    if (((ticks() - last) & 65535) < 1500)
        return 0; // ask the CD block at most every 1.8 ms
    int n = cd_ready();
    last = ticks();
    if (n > room)
        n = room;
    if (n > (int)left)
        n = left;
    if (n > 8)
        n = 8;
    int got = n;
    while (n > 0) {
        int at = wrs % RSEC, k = RSEC - at, m = at < MSEC;
        if (m && k > MSEC - at)
            k = MSEC - at;
        if (k > n)
            k = n;
        cd_take((u32 *)(RING + at * 2048), k, m ? (u32 *)(RING + (RSEC + at) * 2048) : 0);
        wrs += k, left -= k, n -= k;
    }
    return got;
}

static int pad(void) {
    static int prev;
    int v = 0;
    for (int i = 0; i < 2; i++) {
        SMPC(0x75) = i ? 0x40 : 0x20;
        for (volatile int j = 0; j < 32; j++) {
        }
        v |= (~SMPC(0x75) & 15) << (i * 4);
    }
    SMPC(0x75) = 0x60;
    int e = v & ~prev;
    prev = v;
    return e;
}

static int meter;
static void fail(int code, int bgr) __attribute__((noreturn));

// Round to the nearest field. At 25 fps on PAL, truncation would shorten the
// very first picture to one field even though the cadence is almost exactly two.
static inline u32 due(u32 first_field, u32 fpf, unsigned frame) {
    return first_field + (u32)(((unsigned long long)frame * fpf + 0x8000) >> 16);
}

static void play(int lba) {
    const int frames = hd.frames, spf = hd.spf, pal = V2(4) & 1;
    // fields per movie frame, 16.16 (263 or 313 lines, 320 dot clock)
    const u32 fpf = (pal ? 3271557u : 3920754u) / hd.fps;
    const int tick = (pal ? 833984 : 839816) / hd.fps; // clock/32 ticks per movie frame
    static u32 pals[PAGES][256];
    IO32(0x25fe00a0) = 0xbfff;
    field = late = ready = shown = 0;
    TRACE[1] = TRACE[5] = TRACE[8] = 0;
    rd = wrs = 0, left = hd.sectors;
    for (int i = 0; i < 6; i++)
        for (int j = 0; j < MBW * MBH; j++)
            ((u16 *)NOCACHE(VERS(i)))[j] = 0xffff - i;
    snd_init(spf, hd.pitch, fpf);
    cd_play(lba + 18, left);
    while (left && wrs < (hd.preload ? hd.preload : 80))
        feed(); // let a movie with a costly opening request a longer head start
    IO32(0x25fe00a0) = 0xbffe;
    u32 due0 = 0;
    int m = 0, s = 0, clean = 0;
    for (int n = 0; n < frames; n++) {
        const u32 *c;
        for (;;) { // whole chunk in memory and a free page
            feed();
            u32 have = wrs * 2048 - rd;
            c = (const u32 *)(RING + rd % (RSEC * 2048));
            if (have < 8) {
                if (!left)
                    fail(3, 0x03ff);
                continue;
            }
            u32 need = ((const u32 *)NOCACHE(c))[0];
            if (need < 8 || need >= MSEC * 2048 || (need & 3) || (!left && need > have))
                fail(3, 0x03ff);
            if (n - shown < PAGES - (shown > 0) && have >= need)
                break;
        }
        purge();
        int t0 = ticks();
        u32 size = c[0], flags = c[1] >> 16, ab = c[1] & 0xffff;
        if (flags > 1 || (!n && !flags) || ab != (n ? 1u : 1 + hd.lead) * (spf + 8) ||
            size < 8 + flags * 1280 + ab + 2 * MBH)
            fail(3, 0x03ff);
        const u8 *p = (const u8 *)(c + 2), *lift = 0;
        int k = n & 1, g = n % PAGES;
        queue[g].pal = 0;
        if (flags & 1) {
            for (int i = 0; i < 256; i++)
                pals[g][i] = ((const u32 *)p)[i];
            queue[g].pal = pals[g];
            lift = p + 1024;
            lift_table(lift);
            p += 1280;
        }
        Frame f = {p + ab,
                   (u8 *)REFY(k),
                   (u8 *)REFC(k),
                   (u8 *)REFY(k ^ 1),
                   (u8 *)REFC(k ^ 1),
                   PAGEY(g),
                   PAGEC(g),
                   (u32 *)(BOOKS + 0x6000),
                   (u32 *)(BOOKS + 0x6000),
                   k,
                   VERS(k),
                   VERS(k ^ 1),
                   VERS(2 + g),
                   n + 1};
        JOB->mrow = JOB->sown = -1;
        JOB->srow = MBH;
        JOB->f = f;
        JOB->lift = (u32)lift;
        JOB->go++;
        for (int a = ab / (spf + 8); a > 0; a--, p += spf + 8)
            snd_block(p);
        int t1 = ticks(), own = 0;
        for (int r = 0; r < MBH; r++) {
            int other;
            JOB->mrow = r;
            do
                other = JOB->srow;
            while (other == r && JOB->sown != r); // both want this row: the second CPU decides
            if (other <= r)
                break;
            row(&f, r);
            own++;
        }
        int t2 = ticks();
        while (JOB->done != JOB->go) {
        }
        int t3 = ticks();
        if (pad() & 0x20)
            meter ^= 1, clean = PAGES;
        // Keep the meter and its restore pass inside the luma bitmap even
        // when the detected picture is a small region near an edge.
        const int left = hd.x0 > 144 ? W - 160 : (hd.x0 + 19) & ~3;
        const int top = hd.y0 > H - 22 ? H - 10 : hd.y0 + 12;
        if (meter) {
            int v[5] = {n, late, m, s, (int)(wrs * 2048 - rd) >> 10};
            meter_draw(g, left, top, v, 5);
        } else if (clean) { // put the picture back where the meter was
            for (int y = top >> 4; y <= (top + 9) >> 4; y++)
                for (int x = left >> 4; x <= (left + 159) >> 4 && x < MBW; x++) {
                    Dst d = {(u8 *)REFY(k) + y * 16 * W + x * 16, (u8 *)REFC(k) + y * 8 * CW + x * 8,
                             PAGEY(g) + y * 8192 + x * 16, PAGEC(g) + y * 4096 + x * 8};
                    put_page(d.y, d.c, &d, LIFT);
                }
            clean--;
        }
        int bm = (t2 - t0) & 65535, bs = JOB->ticks;
        m += (bm * 100 / tick - m) / 4, s += (bs * 100 / tick - s) / 4;
        rd += size;
        // A field can contain several completions during pre-roll. Keep four
        // samples below the program at 0x06004000 and publish the count last.
        volatile u32 *sample = TRACE + 12 + (n & 3) * 4;
        sample[0] = (t3 - t0) & 65535; // elapsed timer ticks
        sample[1] = bm << 16 | bs;     // busy time per CPU
        sample[2] = ((t1 - t0) & 65535) << 16 | own << 8 | JOB->rows;
        sample[3] = wrs * 2048 - rd;
        TRACE[5] = late;
        TRACE[7] = n + 1 - shown; // frames in hand
        TRACE[1] = n + 1;
        if (n == 2 || n == frames - 1)
            if (!due0) { // three pictures ready: start the clock
                due0 = field + 2;
                for (int i = 0; i <= n; i++)
                    queue[i].due = due(due0, fpf, i);
                ready = n + 1;
                continue;
            }
        if (due0) {
            queue[g].due = due(due0, fpf, n);
            ready = n + 1;
        }
    }
    while (shown < frames) {
    }
    TRACE[5] = late; // include the last queued presentations
    for (u32 e = field + 12; (s32)(field - e) < 0;) {
    }
    snd_stop();
    V2(0) = 0;
}

// Show a plain colour instead of a black screen, so a failure on a console can be told apart.
static void fail(int code, int bgr) {
    TRACE[0] = 0xbad0 | code;
    IO16(0x25e7fffc) = 0x8000 | bgr;
    V2(0x20) = 0;
    V2(0) = 0x8000;
    for (;;) {
    }
}

int main(void) {
    TRACE[0] = 1;
    for (int i = 1; i < 9; i++)
        TRACE[i] = 0;
    IO32(0x25fe00a0) = 0xbfff;
    video_init();
    IO8(0xfffffe16) = 1;
    SMPC(0x7d) = 1;
    SMPC(0x79) = 0x60;
    SMPC(0x75) = 0x60;
    u32 *v = (u32 *)VBR;
    for (int i = 0; i < 128; i++)
        v[i] = (u32)stray;
    v[0x40] = (u32)vblank;
    __asm__ volatile("ldc %0,vbr" : : "r"(v));
    IO16(0xfffffee0) = 1;
    TRACE[0] = 2;
    if (cd_init())
        fail(1, 0x001f); // red: the drive does not accept the disc
    TRACE[0] = 3;
    u32 bytes;
    int lba = cd_find("MOVIE.VID", (void *)RING, &bytes);
    if (!lba)
        fail(2, 0x7c00); // blue: no MOVIE.VID on it
    if (bytes < 19 * 2048 || (bytes & 2047))
        fail(3, 0x03ff);
    cd_read(lba, 18, (void *)RING);
    hd = *(Header *)NOCACHE(RING);
    if (hd.magic != 0x53564944 || hd.version != 2 || hd.w != W || hd.h != H || !hd.frames ||
        hd.sectors != bytes / 2048 - 18 || hd.lead != 4 || hd.preload > RSEC ||
        hd.zero_chroma > 1 ||
        (hd.preload && hd.preload < 80) || hd.x0 >= hd.x1 || hd.x1 > W ||
        hd.y0 >= hd.y1 || hd.y1 > H || hd.rate != hd.fps * hd.spf ||
        !((hd.fps == 15 && hd.spf == 2304) || (hd.fps == 24 && hd.spf == 1344) ||
          (hd.fps == 25 && hd.spf == 1360) || (hd.fps == 30 && hd.spf == 1152)))
        fail(3, 0x03ff); // yellow: MOVIE.VID is something else
    V2(0xc0) = hd.x0 * 2, V2(0xc2) = hd.y0;
    V2(0xc4) = hd.x1 * 2 - 2, V2(0xc6) = hd.y1 - 1;
    V2(0xd0) = 0x0303; // outside window 0 both screens turn transparent: the bars are the back screen
    const u32 *s = NOCACHE(RING + 2048);
    for (int i = 0; i < 256; i++)
        IO32(0x25f00000 + i * 4) = *s++;
    for (int i = 0; i < 8192; i++)
        ((u32 *)NOCACHE(BOOKS))[i] = *s++;
    // video_init already cleared all four colour pages. Clear both work
    // RAM references too, including on a cold boot with unknown RAM contents.
    if (hd.zero_chroma)
        for (u32 a = REFC(0); a < REFC(2); a += 4)
            IO32(a | 0x20000000) = 0;
    TRACE[0] = 4;
    smpc(3);
    JOB->go = JOB->done = JOB->alive = 0;
    IO32(0x26000250) = (u32)second;
    smpc(2);
    while (!JOB->alive) {
    }
    {
        int sr = 0;
        __asm__ volatile("ldc %0,sr" : : "r"(sr));
    }
    for (int loop = 0;; loop++) {
        TRACE[0] = 7 + (loop << 8);
        play(lba);
        TRACE[0] = 0x600d;
        for (volatile int i = 0; i < 400000; i++) {
        }
    }
}
