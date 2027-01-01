"""Tables from demos/video/out/ab/*.json (run from demos/video): decode time per frame, frames inside the frame period, idle per CPU."""
import json, glob
import numpy as np
NAMES = ["BREAK15", "BREAK24", "BUNNY24", "VESPERS25", "VESPERS30"]
MODES = ["as shipped", "7/7 rows", "tuned: bytes", "tuned: last frame", "scheduler"]
res = {}
for slow in (0, 40):
    print(f"\n=== rows stretched {slow}% ===")
    for n in NAMES:
        print(n)
        for m in range(5):
            d = json.load(open(f"out/ab/{n}-{m}-{slow}.json"))
            r = np.array(d["rows"], float)
            k = 32 / d["clock"] * 1000
            e, bm, bs, head = r[:, 1] * k, r[:, 2] * k, r[:, 3] * k, r[:, 4] * k
            budget = 1000 / d["fps"]
            im = (e - head - bm).sum() / e.sum() * 100
            isl = (e - bs).sum() / e.sum() * 100
            row = dict(mean=e.mean(), p95=np.percentile(e, 95), worst=e.max(), inbudget=(e <= budget).mean() * 100,
                       idle_master=im, idle_slave=isl, late=d["late"], frames=len(e), budget=budget)
            res[f"{n}/{m}/{slow}"] = row
            print(f"  {MODES[m]:18s} mean {row['mean']:6.2f} p95 {row['p95']:6.2f} worst {row['worst']:6.2f} ms"
                  f"  in {budget:.1f} ms {row['inbudget']:5.1f}%  idle M {im:4.1f}% S {isl:4.1f}%  late {d['late']}")
        a, b = res[f"{n}/0/{slow}"], res[f"{n}/4/{slow}"]
        print("  scheduler vs shipped: mean %+.1f%% p95 %+.1f%% worst %+.1f%%" % tuple(
            (a[x] - b[x]) / a[x] * 100 for x in ("mean", "p95", "worst")))
json.dump(res, open("out/ab_results.json", "w"), indent=1)
