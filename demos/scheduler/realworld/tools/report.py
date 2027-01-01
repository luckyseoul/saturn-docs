"""Summary of the benchmark runs (build/runs/rb_{workload}_{mode}.json) into results.json."""
import json
TICK_MS = 8 / 26.8741e3
W = ["scene: cull, transform, light, clip 256 buildings", "64 skinned characters with LOD",
     "1,024 particles in bursts with collision broadphase", "15 fps FMV decode beside a 64-building scene"]
M = ["one_cpu", "naive_split", "tuned_split", "scheduler"]
def pct(v, p):
    v = sorted(v); return v[min(len(v) - 1, int(round(p / 100 * (len(v) - 1))))]
out = {"units": "ms of master CPU time per frame (Beetle Saturn, 26.87 MHz)", "workloads": {}}
for w in range(4):
    runs = [json.load(open(f"build/runs/rb_{w}_{m}.json"))["frames"] for m in range(4)]
    same = all(len({runs[m][i]["sum"] for m in range(4)}) == 1 for i in range(len(runs[0])))
    d = {"name": W[w], "identical_output_every_frame": same}
    for m in range(4):
        t = [r["ticks"] * TICK_MS for r in runs[m]]
        par = [max(r["busy_m"], r["busy_s"]) for r in runs[m]]
        bm = sum(r["busy_m"] for r in runs[m]); bs = sum(r["busy_s"] for r in runs[m])
        d[M[m]] = {"mean": round(sum(t) / len(t), 2), "p95": round(pct(t, 95), 2), "worst": round(max(t), 2),
                   "frames_under_16_7": round(100 * sum(1 for x in t if x <= 16.68) / len(t), 1),
                   "frames_under_33_4": round(100 * sum(1 for x in t if x <= 33.37) / len(t), 1),
                   "slave_share_of_job_time_pct": round(100 * bs / (bm + bs), 1) if bm + bs else 0}
    for m in (1, 2):
        d[f"scheduler_vs_{M[m]}_mean_pct"] = round(100 * (1 - d["scheduler"]["mean"] / d[M[m]]["mean"]), 1)
        d[f"scheduler_vs_{M[m]}_p95_pct"] = round(100 * (1 - d["scheduler"]["p95"] / d[M[m]]["p95"]), 1)
        d[f"scheduler_vs_{M[m]}_worst_pct"] = round(100 * (1 - d["scheduler"]["worst"] / d[M[m]]["worst"]), 1)
    out["workloads"][f"W{w}"] = d
json.dump(out, open("results.json", "w"), indent=1)
for k, d in out["workloads"].items():
    print(k, d["name"], "identical" if d["identical_output_every_frame"] else "MISMATCH")
    for m in M:
        x = d[m]
        print(f"   {m:12s} mean {x['mean']:6.2f}  p95 {x['p95']:6.2f}  worst {x['worst']:6.2f}  <=33.4ms {x['frames_under_33_4']:5.1f}%  slave {x['slave_share_of_job_time_pct']}%")
    print("   scheduler vs naive: mean %+.1f%% p95 %+.1f%% worst %+.1f%% | vs tuned: mean %+.1f%% p95 %+.1f%% worst %+.1f%%" % tuple(
        d[f"scheduler_vs_{M[m]}_{s}_pct"] for m in (1, 2) for s in ("mean", "p95", "worst")))
