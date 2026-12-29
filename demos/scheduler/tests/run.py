"""Boot dist/SCHED.cue in Beetle Saturn (cache fully emulated, JIT off) and print the results table as JSON."""

import json
import struct
import sys

from saturn import Saturn

CLOCK = 26.8741e6  # ticks are clock / 8


def res(s, n=64):
    return struct.unpack(f">{n}I", s.peek(0x06003000, n * 4))


s = Saturn(sys.argv[1] if len(sys.argv) > 1 else "dist/SCHED.cue")
for field in range(20000):
    s.step()
    r = res(s)
    if r[0] == 0x600D or r[0] >> 8 == 0xBA:
        break
s.close()
print(f"stopped after {field + 1} fields, status {r[0]:x}, phase {r[1]}", file=sys.stderr)
ms = lambda t: round(t * 8 / CLOCK * 1000, 3)
out = {
    "status": hex(r[0]),
    "fields": field + 1,
    "stress": {"batches": r[50], "jobs": r[53], "failures": r[51], "slave_jobs": r[54], "master_jobs": r[55]},
    "transform_2048": {
        "ok": r[29],
        "master_only_ms": ms(r[10]),
        **{f"grain{g}_{m}_ms": ms(r[11 + i * 2 + j]) for i, g in enumerate((64, 256, 16)) for j, m in enumerate(("poll", "sleep"))},
        "grain64_poll_jobs_master_slave": [r[27], r[28]],
    },
    "mandelbrot_128x96": {
        "ok": r[25],
        "master_only_ms": ms(r[20]),
        "top_half_ms": ms(r[26]),
        "bottom_half_ms": ms(r[30]),
        "static_halves_ms": ms(r[21]),
        "rows1_poll_ms": ms(r[22]),
        "rows4_poll_ms": ms(r[23]),
        "rows1_sleep_ms": ms(r[24]),
    },
    "overhead": {
        "empty256_poll_cycles_per_job": r[32] * 8 / 256,
        "empty256_sleep_cycles_per_job": r[33] * 8 / 256,
        "one_job_batch_poll_cycles": r[34] * 8 / 64,
        "one_job_batch_sleep_cycles": r[35] * 8 / 64,
        "purge_all_cycles": r[36] * 8 / 64,
        "xform64_x8_cycles": r[37] * 8,
        "xform64_x8_with_purge_cycles": r[38] * 8,
    },
    "idle_slave_interference": {
        "bus_loop_slave_sleeping_cycles": r[40] * 8,
        "bus_loop_slave_polling_cycles": r[41] * 8,
        "cache_loop_slave_sleeping_cycles": r[42] * 8,
        "cache_loop_slave_polling_cycles": r[43] * 8,
    },
    "probes": {
        "xform2048_slave_alone_ms": ms(r[46]),
        "xform2048_master_alone_ms_again": ms(r[49]),
        "xform2048_master_while_slave_computes_in_cache_ms": ms(r[47]),
        "xform2048_master_while_slave_also_transforms_ms": ms(r[48]),
        "mandel_master_only_again_sleep_ms": ms(r[44]),
        "mandel_master_only_again_poll_ms": ms(r[45]),
    },
    "totals": {"master_jobs": r[60], "slave_jobs": r[61], "doorbells": r[62], "batches": r[63]},
}
print(json.dumps(out, indent=1))
