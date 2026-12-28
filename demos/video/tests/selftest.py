"""Run dist/SELFTEST.cue: every assembly kernel and the sound decoder against plain C on the emulated Saturn."""

import sys

from saturn import Saturn

s = Saturn("dist/SELFTEST.cue")
for _ in range(1500):
    s.step()
    t = s.trace()
    if t[0] == 1 and (t[1] == 0x600D or t[1] >> 16 == 0xBAD0):
        break
s.close()
print("self-test", "PASS" if t[1] == 0x600D else f"FAIL {t[1]:x}", t[2], "cases")
sys.exit(t[1] != 0x600D)
