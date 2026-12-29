// Dual SH-2 job scheduler for the Sega Saturn.
//
// The master submits jobs into a queue in cache-through work RAM. The slave
// takes jobs from the oldest end as soon as they are published. When the
// master calls sched_wait_all() it helps from the newest end, so the two CPUs
// meet in the middle and the work balances itself without a lock or a
// read-modify-write instruction. Only the last job can be wanted by both at
// once, and a two-word handshake gives it to exactly one of them.
//
// Cache rules (the SH-2 caches do not snoop each other):
//  * The queue and its control words are only ever touched through the
//    cache-through alias (address | 0x20000000).
//  * Both caches are write-through, so anything either CPU writes reaches
//    work RAM. The danger is a stale line in the *other* CPU's cache.
//  * The slave purges its cache once per batch, before its first job, so it
//    never reads input from an older batch out of its cache.
//  * sched_wait_all() purges the master's cache before it returns, so the
//    master never reads slave output from a stale line. sched_wait_all_keep()
//    skips that purge for callers that purge a range themselves or only read
//    results through the cache-through alias.
//  * A job must not write a cache line that the other CPU writes in the same
//    batch if anyone reads it back through the cache before the batch ends.
//
// Jobs run with interrupts in whatever state the calling CPU has. Jobs on the
// slave must not touch master-only hardware (SCU interrupt control, SMPC
// commands) and must not call back into the scheduler.
#pragma once

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef int s32;

typedef void sched_fn(void *ctx, int a, int b);

enum {
    SCHED_POLL = 0,  // idle slave reads the queue every few dozen cycles
    SCHED_SLEEP = 1, // idle slave executes SLEEP; the master wakes it with the
                     // SINIT write (0x21000000, the slave FRT input capture)
};
enum { SCHED_CAP = 256 }; // jobs per batch; a full batch is flushed by submit

typedef struct {
    u32 master_jobs, slave_jobs; // totals since sched_init
    u32 doorbells;               // SINIT writes made by the master
    u32 batches;
} sched_stats;

// Starts the slave (SMPC SSHOFF then SSHON) and waits until it reports in.
// Master only. Interrupts on the master are not changed.
void sched_init(int mode);
// Switches between SCHED_POLL and SCHED_SLEEP. Call between batches.
void sched_mode(int mode);
// Queues fn(ctx, a, b). The slave may start it before this returns.
void sched_submit(sched_fn *fn, void *ctx, int a, int b);
// Runs queued jobs on the master too, returns when every job has finished,
// and purges the master's cache.
void sched_wait_all(void);
void sched_wait_all_keep(void);
// fn(ctx, begin, end) over [0, n) in chunks of grain, then sched_wait_all().
void sched_parallel_for(sched_fn *fn, void *ctx, int n, int grain);

void sched_purge_all(void);                           // this CPU's whole cache
void sched_purge_range(const void *p, unsigned bytes); // 16-byte lines, this CPU
int sched_cpu(void);                                  // 0 master, 1 slave
void sched_get_stats(sched_stats *out);

// Used by the slave entry in sched_entry.s.
void sched_slave_main(void);
