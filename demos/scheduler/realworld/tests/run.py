"""Run the scheduler benchmark in headless Beetle Saturn for one workload and mode; dump per-frame records."""
import argparse, json, struct, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests"))
from saturn import Saturn  # ../../tests/saturn.py

ap = argparse.ArgumentParser()
ap.add_argument("cue")
ap.add_argument("workload", type=int)
ap.add_argument("mode", type=int)
ap.add_argument("--out", required=True)
ap.add_argument("--max", type=int, default=200000)
a = ap.parse_args()
s = Saturn(a.cue)
s.poke(0x06003FF0, struct.pack(">I", 0xC0DE0000 | a.workload << 4 | a.mode))
trace = lambda: struct.unpack(">4I", s.peek(0x06003F00, 16))
for field in range(a.max):
    s.step()
    t = trace()
    if t[0] == 0x600D:
        break
NF, LOGW = 600, 8
raw = np.frombuffer(s.peek(0x00200000, NF * LOGW * 4), ">u4").reshape(NF, LOGW)
s.close()
recs = [{"f": int(r[0]), "ticks": int(r[1]), "sum": int(r[2]), "busy_m": int(r[3]), "busy_s": int(r[4]), "items": int(r[5])} for r in raw]
print(f"workload {a.workload} mode {a.mode}: status {t[0]:x} after {field + 1} fields", file=sys.stderr)
Path(a.out).write_text(json.dumps({"workload": a.workload, "mode": a.mode, "status": hex(t[0]), "frames": recs}))
