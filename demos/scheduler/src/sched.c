// Dual SH-2 job scheduler. See sched.h for the rules.
#include "sched.h"

#define IO8(a) (*(volatile u8 *)(a))
#define IO16(a) (*(volatile u16 *)(a))
#define IO32(a) (*(volatile u32 *)(a))
#define SMPC(r) IO8(0x20100000 + (r))
#define BIG 0x7fffffff

typedef struct {
    sched_fn *fn;
    void *ctx;
    s32 a, b;
} Job;

// Every word has exactly one writer. Master: tail, end, m_want, m_own, floor, gen,
// mode, counters m_*. Slave: s_head, s_want, sleeping, alive, s_jobs.
typedef struct {
    s32 tail;   // jobs [0, tail) are published (absolute count, never reset)
    s32 end;    // tail at the start of the current sched_wait_all
    s32 m_want; // index the master is trying to take, BIG when not helping
    s32 m_own;  // last index the master took
    s32 floor;  // every index below it is finished (set when the master ran a batch alone)
    u32 gen;    // batch number, bumped by the first submit of a batch
    u32 mode;
    u32 m_jobs, bells, batches;
    s32 s_head; // every index below it is finished or belongs to the master
    s32 s_want; // index the slave is trying to take
    u32 sleeping;
    u32 alive, s_jobs;
    Job jobs[SCHED_CAP];
} Shared;

static Shared raw __attribute__((aligned(16)));
#define S ((volatile Shared *)((u32)&raw | 0x20000000))
static s32 start; // master: first index of the open batch

#ifndef SCHED_BACKOFF
#define SCHED_BACKOFF 32 // NOPs between reads of a shared word while waiting
#endif
// Waiting costs the other CPU bus time: every cache-through read is a bus
// cycle, so spin in the cache between reads.
static inline void backoff(void) {
    for (int i = 0; i < SCHED_BACKOFF; i++)
        __asm__ volatile("nop");
}

// Read back a cache-through word just written. The read cannot complete
// before the write, so the store is on the bus before any later load.
#define FENCE(x) ((void)(x))

void sched_purge_all(void) {
    IO8(0xfffffe92) = IO8(0xfffffe92) | 0x10;
}
void sched_purge_range(const void *p, unsigned bytes) {
    u32 a = (u32)p & 0x1ffffff0, e = (u32)p + bytes;
    for (; a < (e & 0x1fffffff); a += 16)
        IO32(0x40000000 | a) = 0;
}
int sched_cpu(void) {
    u32 sp;
    __asm__ volatile("mov r15,%0" : "=r"(sp));
    return sp < 0x060fd000; // slave stack sits below the master's
}

static void bell(void) {
    // Dekker pattern with the slave's sleeping flag: tail is written and
    // read back before sleeping is read, the slave does the reverse.
    if (S->sleeping) {
        IO16(0x21000000) = 0; // pulses the slave's FRT input capture
        S->bells++;
    }
}

void sched_submit(sched_fn *fn, void *ctx, int a, int b) {
    s32 t = S->tail;
    if (t - start == SCHED_CAP) {
        sched_wait_all_keep();
        t = S->tail;
    }
    if (t == start)
        S->gen++; // new batch: the slave purges before its first job
    volatile Job *j = &S->jobs[t & (SCHED_CAP - 1)];
    j->fn = fn, j->ctx = ctx, j->a = a, j->b = b;
    FENCE(j->b);
    S->tail = t + 1;
    FENCE(S->tail);
    bell();
}

void sched_wait_all_keep(void) {
    const s32 t = S->tail;
    if (t == start)
        return;
    S->end = t;
    FENCE(S->end);
    bell(); // a sleeping slave must still answer for the last index
    u32 mine = 0;
    for (s32 j = t - 1; j >= start; j--) {
        S->m_want = j;
        FENCE(S->m_want);
        if (S->s_want >= j) { // the slave has, or is settling, this one
            S->m_want = j + 1;
            break;
        }
        S->m_own = j;
        volatile Job *q = &S->jobs[j & (SCHED_CAP - 1)];
        q->fn(q->ctx, q->a, q->b);
        mine++;
    }
    if (S->s_want < start) {
        // The slave has not claimed anything in this batch, so the master ran
        // it all. Publish that, then look again: if the slave still has not
        // claimed, any claim it makes from now on will see floor and skip.
        S->floor = t;
        FENCE(S->floor);
    }
    if (S->s_want >= start) {
        // The slave finishes what it owns, then tries the next index, finds
        // the master owns it and jumps to end. Only then may m_want go.
        while (S->s_head < t) {
            backoff();
            bell();
        }
    }
    S->m_want = BIG;
    S->m_jobs += mine;
    S->batches++;
    start = t;
}

void sched_wait_all(void) {
    sched_wait_all_keep();
    sched_purge_all();
}

void sched_parallel_for(sched_fn *fn, void *ctx, int n, int grain) {
    for (int b = 0; b < n; b += grain)
        sched_submit(fn, ctx, b, b + grain < n ? b + grain : n);
    sched_wait_all();
}

void sched_get_stats(sched_stats *o) {
    o->master_jobs = S->m_jobs;
    o->slave_jobs = S->s_jobs;
    o->doorbells = S->bells;
    o->batches = S->batches;
}

// ---- slave side ----

extern void sched_slave_entry(void); // sched_entry.s
extern void sched_ici(void);         // sched_entry.s
extern void sched_sleep_here(void);  // sched_entry.s: the SLEEP instruction
static u32 svec[128] __attribute__((aligned(16)));
extern void sched_stray(void);

static void slave_irq_setup(void) {
    for (int i = 0; i < 128; i++)
        svec[i] = (u32)sched_stray;
    svec[0x68] = (u32)sched_ici;
    __asm__ volatile("ldc %0,vbr" : : "r"(svec));
    IO16(0xfffffe66) = 0x68 << 8 | 0x69;            // VCRC: input capture vector 0x68
    IO16(0xfffffe60) = (IO16(0xfffffe60) & 0xf0ff) | 0x0f00; // IPRB: FRT level 15
    IO8(0xfffffe16) = 0;                            // TCR: falling edge, clock/8
    IO8(0xfffffe11) = 0;                            // FTCSR: clear flags
    IO8(0xfffffe10) = 0x81;                         // TIER: input capture interrupt
    // Mask level 14 and below. The SCU also drives the slave's interrupt
    // lines (blanking signals); left unmasked and unacknowledged, a
    // level-triggered request re-enters the handler after every instruction.
    __asm__ volatile("ldc %0,sr" : : "r"(0xe0));
}

static void idle(void) {
    if (S->mode == SCHED_SLEEP) {
        S->sleeping = 1;
        FENCE(S->sleeping);
        if (S->s_head >= S->tail)
            sched_sleep_here(); // the interrupt handler skips a SLEEP it lands on
        S->sleeping = 0;
    } else {
        backoff();
    }
}

void sched_slave_main(void) {
    slave_irq_setup();
    u32 gen = S->gen;
    S->s_head = S->tail; // nothing queued yet: start where the master is
    S->s_want = -1;
    S->alive = 1;
    for (;;) {
        const s32 h = S->s_head;
        if (h >= S->tail) {
            idle();
            continue;
        }
        if (S->gen != gen) {
            gen = S->gen;
            sched_purge_all();
        }
        S->s_want = h;
        FENCE(S->s_want);
        const s32 f = S->floor;
        if (h < f) { // the master already ran this batch on its own
            S->s_head = f;
            continue;
        }
        s32 d;
        while ((d = S->m_want) == h && S->m_own != h) // both want h: the master decides
            backoff();
        if (d <= h) {                    // the master owns h and the rest of the batch
            S->s_head = S->end;
            continue;
        }
        volatile Job *q = &S->jobs[h & (SCHED_CAP - 1)];
        q->fn(q->ctx, q->a, q->b);
        S->s_jobs++;
        S->s_head = h + 1; // after the job's own writes, in program order
    }
}

static inline void smpc(int c) {
    while (SMPC(0x63) & 1) {
    }
    SMPC(0x63) = 1;
    SMPC(0x1f) = c;
    while (SMPC(0x63) & 1) {
    }
}

void sched_init(int mode) {
    S->tail = S->end = S->m_own = S->floor = start = 0;
    S->m_want = BIG;
    S->gen = S->m_jobs = S->bells = S->batches = 0;
    S->mode = mode;
    S->alive = S->s_jobs = S->sleeping = 0;
    S->s_head = 0;
    S->s_want = -1;
    smpc(3);                                     // SSHOFF
    IO32(0x26000250) = (u32)sched_slave_entry;  // the IPL starts the slave here
    smpc(2);                                     // SSHON
    while (!S->alive) {
    }
}

void sched_mode(int mode) {
    S->mode = mode;
    bell();
}
