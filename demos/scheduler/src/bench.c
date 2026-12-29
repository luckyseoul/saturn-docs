// Scheduler test program: correctness stress test and timings, master only vs both CPUs.
// Results go to cache-through work RAM at 0x06003000 for tests/run.py to read.
#include "sched.h"

#define IO8(a) (*(volatile u8 *)(a))
#define IO16(a) (*(volatile u16 *)(a))
#define IO32(a) (*(volatile u32 *)(a))
#define RES ((volatile u32 *)0x26003000)
#define NC(p) ((void *)((u32)(p) | 0x20000000))
typedef long long s64;
typedef short s16;

// ---- 32-bit timer: master FRT at clock/8, overflow interrupt counts the top half ----
static volatile u32 thi;
__attribute__((interrupt_handler)) static void ovf(void) {
    IO8(0xfffffe11) = IO8(0xfffffe11) & ~2;
    thi++;
}
__attribute__((interrupt_handler)) static void stray(void) {}
static u32 mvec[128] __attribute__((aligned(16)));
static inline u32 getsr(void) {
    u32 s;
    __asm__ volatile("stc sr,%0" : "=r"(s));
    return s;
}
static inline void setsr(u32 s) {
    __asm__ volatile("ldc %0,sr" : : "r"(s));
}
static u32 now(void) {
    u32 sr = getsr();
    setsr(sr | 0xf0);
    u32 h = IO8(0xfffffe12);
    u32 l = h << 8 | IO8(0xfffffe13);
    u32 hi = thi;
    if ((IO8(0xfffffe11) & 2) && l < 0x8000)
        hi++; // overflow happened, handler not run yet
    setsr(sr);
    return hi << 16 | l;
}
static void timer_init(void) {
    for (int i = 0; i < 128; i++)
        mvec[i] = (u32)stray;
    mvec[0x6a] = (u32)ovf;
    __asm__ volatile("ldc %0,vbr" : : "r"(mvec));
    IO32(0x25fe00a0) = 0xbfff;                               // SCU: everything masked
    IO16(0xfffffe68) = 0x6a << 8;                            // VCRD: overflow vector
    IO16(0xfffffe60) = (IO16(0xfffffe60) & 0xf0ff) | 0x0100; // IPRB: FRT level 1
    IO8(0xfffffe16) = 0;                                     // clock/8
    IO8(0xfffffe11) = 0;
    IO8(0xfffffe10) = 0x03; // overflow interrupt
    setsr(0);
}

// ---- workload 1: vertex transform and projection ----
enum { NV = 2048 };
typedef struct {
    s32 x, y, z;
} V3;
typedef struct {
    s16 sx, sy;
    s32 z;
} P2;
static V3 vin[NV];
static P2 vout[NV], vref[NV];
static s32 mat[12];
typedef struct {
    const V3 *in;
    P2 *out;
    const s32 *m;
} Xf;
static inline s32 mul(s32 a, s32 b) {
    return (s32)(((s64)a * b) >> 16);
}
static inline s32 hwdiv(s32 n, s32 d) { // this CPU's on-chip 32/32 divider
    IO32(0xffffff00) = d;
    IO32(0xffffff04) = n;
    return IO32(0xffffff04);
}
__attribute__((noinline)) static void xform(void *ctx, int a, int b) {
    const Xf *c = ctx;
    const s32 *m = c->m;
    for (int i = a; i < b; i++) {
        const V3 v = c->in[i];
        s32 X = mul(m[0], v.x) + mul(m[1], v.y) + mul(m[2], v.z) + m[3];
        s32 Y = mul(m[4], v.x) + mul(m[5], v.y) + mul(m[6], v.z) + m[7];
        s32 Z = mul(m[8], v.x) + mul(m[9], v.y) + mul(m[10], v.z) + m[11];
        P2 p = {(s16)hwdiv(X * 160, Z >> 8 ? Z >> 8 : 1) + 160, (s16)hwdiv(Y * 160, Z >> 8 ? Z >> 8 : 1) + 112, Z};
        c->out[i] = p;
    }
}

// ---- workload 2: Mandelbrot rows, deliberately uneven per row ----
enum { MW = 128, MH = 96, MIT = 48 };
static u8 img[MH][MW], imgref[MH][MW];
__attribute__((noinline)) static void mandel(void *ctx, int a, int b) {
    u8(*o)[MW] = ctx;
    for (int y = a; y < b; y++) {
        s32 ci = -78643 + y * 1024; // -1.2 .. ~0.3
        for (int x = 0; x < MW; x++) {
            s32 cr = -131072 + x * 1331, zr = 0, zi = 0;
            int n = 0;
            while (n < MIT) {
                s32 r2 = mul(zr, zr), i2 = mul(zi, zi);
                if (r2 + i2 > 4 << 16)
                    break;
                zi = 2 * mul(zr, zi) + ci;
                zr = r2 - i2 + cr;
                n++;
            }
            o[y][x] = n;
        }
    }
}

// ---- workload 3: empty jobs, for the cost of the scheduler itself ----
static void empty(void *ctx, int a, int b) {
    (void)ctx, (void)a, (void)b;
}

// ---- workload 4: bus load on the master while the slave idles ----
__attribute__((noinline, noipa)) static u32 bus_loop(void) { // 16 KB through the cache-through alias
    const volatile u32 *p = NC(vin);
    u32 s = 0;
    for (int i = 0; i < 4096; i++)
        s += p[i];
    return s;
}
static volatile u32 sink;
__attribute__((noinline, noipa)) static u32 cpu_loop(void) { // stays inside the cache
    u32 s = 1;
    for (int i = 0; i < 20000; i++)
        s = s * 1103515245 + 12345;
    return s;
}

// ---- stress: every job runs exactly once ----
static u16 marks[2][320];
static u32 rng = 12345;
static u32 rnd(void) {
    rng = rng * 1103515245 + 12345;
    return rng >> 16;
}
static void mark(void *ctx, int a, int spin) {
    for (volatile int i = 0; i < spin; i++) {
    }
    ((volatile u16 *)NC(marks[sched_cpu()]))[a] = (u16)(u32)ctx;
}

// ---- probes: the slave alone, and the master with a busy slave ----
static volatile u32 flag[4] __attribute__((aligned(16)));
#define FLAG ((volatile u32 *)NC(flag))
static P2 vout2[NV];
static void xform_then_flag(void *ctx, int a, int b) {
    xform(ctx, a, b);
    FLAG[0] = 1;
}
static void busy(void *ctx, int kind, int b) { // runs until the master sets FLAG[1]
    (void)b;
    FLAG[2] = 1;
    u32 s = 1;
    while (!FLAG[1]) {
        if (kind)
            xform(ctx, 0, 256);
        else
            for (int i = 0; i < 256; i++)
                s = s * 1103515245 + 12345;
    }
    FLAG[3] = s;
}

static int same_xf(void) {
    const volatile u32 *a = NC(vout), *b = NC(vref);
    for (unsigned i = 0; i < sizeof vout / 4; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}
static int same_img(void) {
    const volatile u32 *a = NC(img), *b = NC(imgref);
    for (unsigned i = 0; i < sizeof img / 4; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}
static void clear(void *p, unsigned n) {
    volatile u32 *q = NC(p);
    for (unsigned i = 0; i < n / 4; i++)
        q[i] = 0xdeadbeef;
    sched_purge_all();
}

// Baselines call the job functions through a pointer, exactly as the
// scheduler does, so both sides run the same machine code.
static sched_fn *volatile direct_xform = xform, *volatile direct_mandel = mandel;

#define REPS 4
// Best of REPS runs (the first run warms the caches).
#define TIME(slot, body)                                 \
    do {                                                 \
        u32 best = ~0u;                                  \
        for (int r_ = 0; r_ < REPS; r_++) {              \
            u32 t0_ = now();                             \
            body;                                        \
            u32 d_ = now() - t0_;                        \
            if (d_ < best)                               \
                best = d_;                               \
        }                                                \
        RES[slot] = best;                                \
    } while (0)

int main(void) {
    for (int i = 0; i < 128; i++)
        RES[i] = 0;
    RES[0] = 1;
    timer_init();
    sched_init(SCHED_SLEEP);
    RES[0] = 2;

    // inputs
    for (int i = 0; i < NV; i++) {
        vin[i].x = ((s32)(rnd() & 0xff) - 128) << 15;
        vin[i].y = ((s32)(rnd() & 0xff) - 128) << 15;
        vin[i].z = ((s32)(rnd() & 0xff) - 128) << 15;
    }
    static const s32 m0[12] = {58000, -30000, 0, 0, 15000, 28000, -56000, 0, 26000, 50000, 32000, 300 << 16};
    for (int i = 0; i < 12; i++)
        mat[i] = m0[i];
    Xf xf = {vin, vout, mat}, xr = {vin, vref, mat};

    // ---- stress test first: exactly-once over 3000 batches, both idle modes ----
    RES[1] = 1;
    u32 fails = 0, total = 0;
    sched_stats st0;
    sched_get_stats(&st0);
    for (int batch = 1; batch <= 3000; batch++) {
        sched_mode(batch / 100 & 1 ? SCHED_POLL : SCHED_SLEEP);
        int n = 1 + rnd() % 300;
        for (int i = 0; i < n; i++)
            sched_submit(mark, (void *)(u32)batch, i, rnd() % 64 * (rnd() & 1));
        sched_wait_all();
        for (int i = 0; i < n; i++) {
            int a = ((volatile u16 *)NC(marks[0]))[i] == batch, b = ((volatile u16 *)NC(marks[1]))[i] == batch;
            fails += a + b != 1;
        }
        total += n;
        RES[52] = batch;
    }
    sched_stats st1;
    sched_get_stats(&st1);
    RES[50] = 3000, RES[51] = fails, RES[53] = total, RES[54] = st1.slave_jobs - st0.slave_jobs;
    RES[55] = st1.master_jobs - st0.master_jobs;

    // ---- transform ----
    RES[1] = 2;
    sched_mode(SCHED_SLEEP);
    TIME(10, direct_xform(&xr, 0, NV));
    static const int grains[3] = {64, 256, 16};
    int ok = 1;
    for (int g = 0; g < 3; g++)
        for (int mode = 0; mode < 2; mode++) {
            sched_mode(mode);
            clear(vout, sizeof vout);
            TIME(11 + g * 2 + mode, sched_parallel_for(xform, &xf, NV, grains[g]));
            ok &= same_xf();
        }
    RES[29] = ok;
    {
        sched_mode(SCHED_POLL);
        sched_stats a, b;
        sched_get_stats(&a);
        sched_parallel_for(xform, &xf, NV, 64);
        sched_get_stats(&b);
        RES[27] = b.master_jobs - a.master_jobs, RES[28] = b.slave_jobs - a.slave_jobs;
    }

    // ---- Mandelbrot ----
    RES[1] = 3;
    sched_mode(SCHED_SLEEP);
    TIME(20, direct_mandel(imgref, 0, MH));
    ok = 1;
    sched_mode(SCHED_POLL);
    clear(img, sizeof img);
    TIME(21, sched_parallel_for(mandel, img, MH, MH / 2)); // static halves
    ok &= same_img();
    clear(img, sizeof img);
    TIME(22, sched_parallel_for(mandel, img, MH, 1));
    ok &= same_img();
    clear(img, sizeof img);
    TIME(23, sched_parallel_for(mandel, img, MH, 4));
    ok &= same_img();
    sched_mode(SCHED_SLEEP);
    clear(img, sizeof img);
    TIME(24, sched_parallel_for(mandel, img, MH, 1));
    ok &= same_img();
    RES[25] = ok;
    // the two halves alone, to show how uneven they are
    sched_mode(SCHED_SLEEP);
    TIME(26, direct_mandel(imgref, 0, MH / 2));
    TIME(30, direct_mandel(imgref, MH / 2, MH));

    // ---- overhead ----
    RES[1] = 4;
    for (int mode = 0; mode < 2; mode++) {
        sched_mode(mode);
        TIME(32 + mode, {
            for (int i = 0; i < 256; i++)
                sched_submit(empty, 0, i, 0);
            sched_wait_all_keep();
        });
        TIME(34 + mode, {
            for (int k = 0; k < 64; k++) {
                sched_submit(empty, 0, 0, 0);
                sched_wait_all_keep();
            }
        });
    }
    TIME(36, {
        for (int k = 0; k < 64; k++)
            sched_purge_all();
    });
    { // purge plus the refill it causes, on the transform loop
        u32 t = now();
        for (int k = 0; k < 8; k++)
            direct_xform(&xr, 0, 64);
        RES[37] = now() - t;
        t = now();
        for (int k = 0; k < 8; k++) {
            sched_purge_all();
            direct_xform(&xr, 0, 64);
        }
        RES[38] = now() - t;
    }

    // ---- the slave alone, and the master next to a busy slave ----
    RES[1] = 6;
    sched_mode(SCHED_POLL);
    for (int r = 0; r < REPS; r++) {
        FLAG[0] = 0;
        u32 t = now();
        sched_submit(xform_then_flag, &xr, 0, NV);
        while (!FLAG[0])
            for (int i = 0; i < 64; i++)
                __asm__ volatile("nop");
        u32 d = now() - t;
        sched_wait_all();
        if (!r || d < RES[46])
            RES[46] = d;
    }
    Xf x2 = {vin, vout2, mat};
    for (int kind = 0; kind < 2; kind++) {
        FLAG[1] = FLAG[2] = 0;
        sched_submit(busy, &x2, kind, 0);
        while (!FLAG[2]) {
        }
        TIME(47 + kind, direct_xform(&xr, 0, NV));
        FLAG[1] = 1;
        sched_wait_all();
    }
    sched_mode(SCHED_SLEEP);
    TIME(44, direct_mandel(imgref, 0, MH));
    sched_mode(SCHED_POLL);
    TIME(45, direct_mandel(imgref, 0, MH));
    sched_mode(SCHED_SLEEP);
    TIME(49, direct_xform(&xr, 0, NV));

    // ---- bus interference from an idle slave ----
    RES[1] = 5;
    for (int mode = 0; mode < 2; mode++) {
        sched_mode(mode == 0 ? SCHED_SLEEP : SCHED_POLL);
        TIME(40 + mode, sink = bus_loop());
        TIME(42 + mode, sink = cpu_loop());
    }
    sched_mode(SCHED_SLEEP);

    sched_stats s;
    sched_get_stats(&s);
    RES[60] = s.master_jobs, RES[61] = s.slave_jobs, RES[62] = s.doorbells, RES[63] = s.batches;
    RES[0] = 0x600d;
    for (;;) {
    }
}
