# Every interleaving of the two CPUs claiming rows from opposite ends (src/player.c: play() and worker()).
# Each step is one bus access. Passes only if every row is decoded exactly once whatever the timing.
from collections import deque


def run(R):
    start = (-1, R, -1, (0, 0, None), (0, R - 1), (0,) * R)
    seen = {start}
    q = deque([start])
    ends = set()
    while q:
        st = q.popleft()
        mrow, srow, sown, m, s, d = st
        nxt = []
        bump = lambda r: tuple(v + (i == r) for i, v in enumerate(d))
        pc, r, o = m
        if pc != 9:
            if r >= R:
                nxt.append((mrow, srow, sown, (9, r, None), s, d))
            elif pc == 0:
                nxt.append((r, srow, sown, (1, r, None), s, d))
            elif pc == 1:
                nxt.append((mrow, srow, sown, (2 if srow == r else 3, r, srow), s, d))
            elif pc == 2:
                nxt.append((mrow, srow, sown, (1 if sown != r else 3, r, o if sown == r else None), s, d))
            elif pc == 3:
                nxt.append((mrow, srow, sown, (9 if o <= r else 4, r, None), s, d))
            elif pc == 4:
                nxt.append((mrow, srow, sown, (0, r + 1, None), s, bump(r)))
        pc, r = s
        if pc != 9:
            if r < 0:
                nxt.append((mrow, srow, sown, m, (9, r), d))
            elif pc == 0:
                nxt.append((mrow, r, sown, m, (1, r), d))
            elif pc == 1:
                nxt.append((mrow, srow, sown, m, (2 if mrow >= r else 3, r), d))
            elif pc == 2:
                nxt.append((mrow, r + 1, sown, m, (9, r), d))
            elif pc == 3:
                nxt.append((mrow, srow, r, m, (4, r), d))
            elif pc == 4:
                nxt.append((mrow, srow, sown, m, (0, r - 1), bump(r)))
        if not nxt:
            ends.add((m[0], s[0], d))
        for n in nxt:
            if n not in seen:
                seen.add(n)
                q.append(n)
    return len(seen), ends


for R in (1, 2, 3, 6, 14):
    n, e = run(R)
    ok = e == {(9, 9, (1,) * R)}
    print(f"{R} rows: {n} states,", "every row decoded exactly once" if ok else f"BROKEN {sorted(e)[:4]}")
    assert ok
