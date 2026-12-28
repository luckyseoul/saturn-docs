"""Emit the SH-2 inner loops: motion compensation for every byte alignment and half-pel mode,
codebook patch adds, and the block writer that feeds both work RAM and VDP2."""

out = []
e = out.append


def fn(name):
    e(f"\n    .align 4\n    .global _{name}\n_{name}:")


class Pool:
    def __init__(self, regs):
        self.free = list(regs)
        self.used = set()

    def get(self):
        r = self.free.pop(0)
        self.used.add(r)
        return r

    def put(self, r):
        self.free.insert(0, r)


def avg(a, b, t, mask, ceil):
    """a = average of four packed bytes; b survives."""
    e(f"    mov {a},{t}")
    e(f"    xor {b},{t}")
    e(f"    {'or' if ceil else 'and'} {b},{a}")
    e(f"    and {mask},{t}")
    e(f"    shlr {t}")
    e(f"    {'sub' if ceil else 'add'} {t},{a}")


def off1(l0, l1, t):  # l0 = l0<<8 | l1>>24
    e(f"    mov {l1},{t}")
    e(f"    shll8 {l0}")
    e(f"    shlr16 {t}")
    e(f"    shlr8 {t}")
    e(f"    or {t},{l0}")


def off3(l0, l1, t):  # l0 = l0<<24 | l1>>8
    e(f"    mov {l1},{t}")
    e(f"    shll16 {l0}")
    e(f"    shlr8 {t}")
    e(f"    shll8 {l0}")
    e(f"    or {t},{l0}")


def row(N, a, half, p, mask, sink):
    """Read one row and hand each finished packed word to sink(i, reg)."""
    more = a or half
    l0 = p.get()
    e(f"    mov.l @r4+,{l0}")
    if not more:
        regs = [l0]
        for i in range(1, N):
            r = p.get()
            e(f"    mov.l @r4+,{r}")
            regs.append(r)
        for i, r in enumerate(regs):
            sink(i, r)
            p.put(r)
        return
    l1 = p.get()
    e(f"    mov.l @r4+,{l1}")
    for i in range(N):
        l2 = None
        if i + 1 < N:
            l2 = p.get()
            e(f"    mov.l @r4+,{l2}")
        t = p.get()
        if not half:
            if a == 2:
                e(f"    mov {l1},{t}")
                e(f"    xtrct {l0},{t}")
                l0, t = t, l0
            else:
                (off1 if a == 1 else off3)(l0, l1, t)
            p.put(t)
            sink(i, l0)
            p.put(l0)
        else:
            if a == 0:
                b = p.get()
                e(f"    mov {l0},{b}")
                off1(b, l1, t)
            elif a == 1:
                b = p.get()
                e(f"    mov {l1},{b}")
                e(f"    xtrct {l0},{b}")
                off1(l0, l1, t)
            elif a == 2:
                b = l0
                n = p.get()
                e(f"    mov {l1},{n}")
                e(f"    xtrct {l0},{n}")
                off3(b, l1, t)
                l0 = n
            else:
                off3(l0, l1, t)
                b = l1
            avg(l0, b, t, mask, half == "c")
            if b != l1:
                p.put(b)
            p.put(t)
            sink(i, l0)
            p.put(l0)
        l0, l1 = l1, l2
    p.put(l0)


SAVE = ["r8", "r9", "r10", "r11", "r12", "r13", "r14"]


def mc(name, N, a, mode, stride):
    """r4 word aligned source, r5 destination, r6 bytes from the end of one read to the next row, r7 rows"""
    body_regs = ["r0", "r1", "r2", "r3", "r14", "r12", "r13", "r11", "r10", "r9", "r8"]
    prev = []
    mask = None
    if mode != "F":
        mask = "r8"
        body_regs.remove("r8")
    if mode[0] in "VX":
        prev = ["r9", "r10", "r11", "r12"][:N]
        for r in prev:
            body_regs.remove(r)
    p = Pool(body_regs)
    fn(name)
    top = len(out)
    if mask:
        e("    mov.l 9f,r8")
    if mode[0] in "VX":
        row(N, a, "f" if mode == "X" else None, p, mask, lambda i, r: e(f"    mov {r},{prev[i]}"))
        e("    add r6,r4")
    e("1:")

    def sink(i, r):
        if prev:
            t = p.get()
            avg(prev[i], r, t, mask, mode in ("Vc", "X"))
            p.put(t)
            e(f"    mov.l {prev[i]},@({i * 4},r5)" if i else f"    mov.l {prev[i]},@r5")
            e(f"    mov {r},{prev[i]}")
        else:
            e(f"    mov.l {r},@({i * 4},r5)" if i else f"    mov.l {r},@r5")

    half = {"F": None, "Hf": "f", "Hc": "c", "Vf": None, "Vc": None, "X": "f"}[mode]
    row(N, a, half, p, mask, sink)
    e("    dt r7")
    e(f"    add #{stride},r5")
    e("    bf/s 1b")
    e("    add r6,r4")
    used = {
        r
        for r in SAVE
        if any(
            r in l.replace(",", " ").replace("@", " ").replace("(", " ").replace(")", " ").split() for l in out[top:]
        )
    }
    used = sorted(used, key=lambda r: int(r[1:]))
    out[top:top] = [f"    mov.l {r},@-r15" for r in used]
    for r in reversed(used):
        e(f"    mov.l @r15+,{r}")
    e("    rts")
    e("    nop")
    if mask:
        e("    .align 2")
        e("9:  .long 0xfefefefe")


MODES = ["F", "Hf", "Vf", "X", "Hc", "Vc"]
for N in (4, 2):
    for m in MODES:
        for a in range(4):
            mc(f"mc{N * 4}_{m}{a}", N, a, m, 16)
for N in (2, 1):
    for a in range(4):
        mc(f"cc{N * 4}_{a}", N, a, "F", 8)

# ---- luma patches for a whole 16x16 block -----------------------------------------------------
# r4 stream, r5 scratch luma (16 bytes per row), r6 end of the books, r7 quadrant flags (8 4 2 1). Returns the stream.
fn("patch_y")
for r in SAVE:
    e(f"    mov.l {r},@-r15")
e("""    sts.l pr,@-r15
    mov.w 9f,r14
    mov r5,r0
    mov.l r5,@-r15
    add #64,r0
    add #64,r0
    mov.l r0,@-r15
    mov.l r7,@-r15
    mov r7,r0""")
for q, (bit, slot, off) in enumerate(((8, 8, 0), (4, 8, 8), (2, 4, 0), (1, 4, 8))):
    e(f"""    tst #{bit},r0
    bt {q + 1}8f
    mov.l @({slot},r15),r5
    bsr quad
    add #{off},r5
    mov.l @r15,r0
{q + 1}8:""")
e("""    add #12,r15
    lds.l @r15+,pr
    mov r4,r0""")
for r in reversed(SAVE):
    e(f"    mov.l @r15+,{r}")
e("    rts\n    nop")
e("    .align 1\n9:  .word 4096")
# Iterate TL, TR, BL, BR in one loop to keep the SH-2 instruction cache hot.
# SCRY is 256-byte aligned. Each quadrant starts at +0, +8, +128 or +136.
# After advancing a word, bit 2 selects the right block. Bit 6 is set only
# after the lower pair. The final delay-slot add is harmless (r5 is dead).
e("""    .align 4
quad:
    mov.b @r4+,r7
    extu.b r7,r7
    mov r7,r0
    shlr r0
    and r7,r0
    shll16 r7
    tst #0x55,r0
    bt/s 1f
    shll8 r7
    mov.b @r4+,r13
1:
7:  rotl r7
    rotl r7
    mov r7,r0
    and #3,r0
    tst r0,r0
    bt 5f
    cmp/eq #3,r0
    bf/s 3f
    mov.l @r5,r8
    mov r13,r0
3:
    mov r0,r3
    mov.l @(16,r5),r9
    shll8 r3
    mov.l @(32,r5),r10
    shll2 r3
    mov.l @(48,r5),r11
    shll2 r3
    neg r3,r3
    add r6,r3
4:
    mov.b @r4+,r1
    extu.b r1,r1
    shll2 r1
    shll2 r1
    add r3,r1
    mov.l @r1+,r2
    add r14,r3
    mov.l @r1+,r12
    add r2,r8
    mov.l @r1+,r2
    add r12,r9
    mov.l @r1,r12
    add r2,r10
    dt r0
    bf/s 4b
    add r12,r11
    mov.l r8,@r5
    mov.l r9,@(16,r5)
    mov.l r10,@(32,r5)
    mov.l r11,@(48,r5)
5:  add #4,r5
    mov r5,r0
    tst #4,r0
    bf 7b
    tst #64,r0
    bt/s 7b
    add #56,r5""")
e("    rts\n    nop")

# ---- chroma patches: r4 stream, r5 scratch chroma (8 bytes per row), r6 coarse book (fine book follows) ---------
fn("patch_c")
for r in SAVE:
    e(f"    mov.l {r},@-r15")
e("""    mov.b @r4+,r7
    mov.w 9f,r14
    shll16 r7
    mov r6,r13
    shll8 r7
    add r14,r13""")
ADD = """    mov.b @r4+,r1
    extu.b r1,r1
    shll2 r1
    shll2 r1
    add {book},r1
    mov.l @r1+,r2
    mov.l @r1+,r12
    add r2,r8
    mov.l @r1+,r2
    add r12,r9
    mov.l @r1,r12
    add r2,r10
    add r12,r11"""
# SCRC is 64-byte aligned. The lower pair starts 32 bytes below the first.
e("""7:  rotl r7
    rotl r7
    mov r7,r0
    and #3,r0
    tst r0,r0
    bt 5f
    cmp/eq #3,r0
    bf/s 2f
    mov.l @r5,r8
    mov.b @r4+,r8
    extu.b r8,r8
    mov r8,r1
    shll8 r1
    or r1,r8
    mov r8,r1
    shll16 r1
    or r1,r8
    mov r8,r9
    mov r8,r10
    bra 3f
    mov r8,r11
2:
    mov.l @(8,r5),r9
    cmp/eq #1,r0
    mov.l @(16,r5),r10
    bt/s 4f
    mov.l @(24,r5),r11""")
e("3:")
e(ADD.format(book="r6"))
e("    cmp/eq #3,r0")
e("    bt 6f")
e("4:")
e(ADD.format(book="r13"))
e("""6:
    mov.l r8,@r5
    mov.l r9,@(8,r5)
    mov.l r10,@(16,r5)
    mov.l r11,@(24,r5)
5:  add #4,r5
    mov r5,r0
    tst #4,r0
    bf 7b
    tst #32,r0
    bt/s 7b
    add #24,r5""")
e("    mov r4,r0")
for r in reversed(SAVE):
    e(f"    mov.l @r15+,{r}")
e("    rts\n    nop")
e("    .align 1\n9:  .word 4096")

# ---- write one finished block: reference copy, plus lifted luma and chroma for VDP2 -----------------------------
# r4 luma source, r5 chroma source, r6 -> {luma ref, chroma ref, luma vram, chroma vram}, r7 lift table (16-bit pairs)
for name, ys, cs, both in (("put_scratch", 16, 8, True), ("put_ref", 320, 160, True), ("put_page", 320, 160, False)):
    fn(name)
    for r in SAVE:
        e(f"    mov.l {r},@-r15")
    e("    mov.l r5,@-r15")
    e("    mov.l r6,@-r15")
    # r4/r8 luma rows, r9/r10 ref rows, r11/r12 vram rows, r5 chroma, r7 lift, r13 count, r14 lift word
    e("""    mov.l @r6,r9
    mov.l @(8,r6),r11
    mov.w 8f,r0
    mov r9,r10
    add r0,r10
    mov.w 7f,r0
    mov r11,r12
    add r0,r12""")
    if ys == 16:
        e("    mov r4,r8\n    add #16,r8")
    else:
        e("    mov.w 8f,r0\n    mov r4,r8\n    add r0,r8")
    e("    mov #8,r13\n1:")
    # LIFT points to the middle of the two signed halves. Interleave each
    # signed byte load with a luma read, then use the doubled index directly.
    for i in range(4):
        d = i * 4
        e(f"""    mov.b @r5+,r0
    mov.l @r4+,r2
    shll r0
    mov.w @(r0,r7),r14
    mov.b @r5+,r0
    mov.l @r8+,r3
    shll r0
    mov.w @(r0,r7),r1
    shll16 r14
    or r1,r14
{f"    mov.l r2,@({d},r9)" if both else ""}
    sub r14,r2
{f"    mov.l r3,@({d},r10)" if both else ""}
    sub r14,r3
    mov.l r2,@({d},r11)
    mov.l r3,@({d},r12)""")
    e("    mov.w 6f,r0")  # two reference rows
    e("    add r0,r9\n    add r0,r10")
    if ys == 16:
        e("    add #16,r4\n    add #16,r8")
    else:
        e("    add r0,r4\n    add #-16,r4\n    add r0,r8\n    add #-16,r8\n    mov.w 5f,r1\n    add r1,r5")
    e("""    mov.w 4f,r0
    add r0,r11
    dt r13
    bf/s 1b
    add r0,r12""")
    # chroma words
    e(f"""    mov.l @r15+,r6
    mov.l @r15+,r5
    mov.l @(4,r6),r9
    mov.l @(12,r6),r11
    mov.w 5f,r2
    mov.w 3f,r3
    mov #8,r13
2:  mov.l @r5+,r0
    mov.l @r5+,r1
{"    mov.l r0,@r9" if both else ""}
{"    mov.l r1,@(4,r9)" if both else ""}
    mov.l r0,@r11
    mov.l r1,@(4,r11)""")
    if cs == 160:
        e("    add r2,r5")
    e("""    add r3,r9
    mov.w 7f,r0
    dt r13
    bf/s 2b
    add r0,r11""")
    for r in reversed(SAVE):
        e(f"    mov.l @r15+,{r}")
    e("""    rts
    nop
    .align 1
3:  .word 160
4:  .word 1024
5:  .word 152
6:  .word 640
7:  .word 512
8:  .word 320""")

print("    .text")
print("\n".join(out))
