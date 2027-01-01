// Does the dual SH-2 job scheduler beat a well-tuned static split on work that
// Saturn games really do? Four workloads, each run four ways:
//
//   mode 0  1 CPU          the master runs every item itself (same job code, through a pointer)
//   mode 1  naive split    two jobs, half the items each (video: the slave decodes, the master runs the game)
//   mode 2  tuned split    two jobs, cut where the expected cost is even (a cost model, or last frame's
//                          measured cost per item where no model is honest)
//   mode 3  scheduler      small jobs, both CPUs pull from the two-ended queue
//
//   W0  3D scene: cull 256 buildings, transform, light, backface-cull and near-clip the visible ones
//   W1  64 skinned, animated characters with distance LOD
//   W2  24 particle emitters (2,304 particles): bursts, ground and box collision, particle broadphase
//   W3  software video decode (IDCT, motion copy, YUV to RGB into VDP2) beside a 96-building scene
//
// Every item writes only its own outputs, so the results (VDP1 commands, vertex buffers, particle
// state, decoded frames) are identical in every mode; a per-frame checksum proves it. Frames run back
// to back, not tied to the display: the measurement is the master's CPU time per frame.
#include "bench.h"

#define TRACE ((volatile u32 *)0x26003f00)
#define LOG ((volatile u32 *)0x20200000)
#define CONFIG IO32(0x26003ff0) // host poke: 0xC0DE0000 | workload << 4 | mode
enum { LOGW = 8, NFRAMES = 600 };

// ---------------------------------------------------------------- timer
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
static u32 now(void) { // master FRT at clock/8 with a software top half
    u32 sr = getsr();
    setsr(sr | 0xf0);
    u32 h = IO8(0xfffffe12);
    u32 l = h << 8 | IO8(0xfffffe13);
    u32 hi = thi;
    if ((IO8(0xfffffe11) & 2) && l < 0x8000)
        hi++;
    setsr(sr);
    return hi << 16 | l;
}
static void irq_init(void) {
    for (int i = 0; i < 128; i++)
        mvec[i] = (u32)stray;
    mvec[0x6a] = (u32)ovf;
    __asm__ volatile("ldc %0,vbr" : : "r"(mvec));
    IO16(0xfffffee0) = 1;
    IO32(0x25fe00a0) = 0xbfff; // SCU: nothing
    IO16(0xfffffe68) = 0x6a << 8;
    IO16(0xfffffe60) = (IO16(0xfffffe60) & 0xf0ff) | 0x0100;
    IO8(0xfffffe16) = 0;
    IO8(0xfffffe11) = 0;
    IO8(0xfffffe10) = 0x02; // overflow interrupt only
    setsr(0);
}

// Per-CPU busy time (clock/8 ticks) in cache-through RAM. The slave's own timer
// runs at clock/32 so a long job can't wrap its 16 bits.
static u32 busy_raw[4] __attribute__((aligned(16)));
#define BUSY ((volatile u32 *)((u32)busy_raw | 0x20000000))
static int slave_clock_set;
static inline u32 frc16(void) {
    u32 h = IO8(0xfffffe12);
    return h << 8 | IO8(0xfffffe13);
}
static inline u32 job_start(int cpu) {
    if (!cpu)
        return now();
    if (!slave_clock_set)
        IO8(0xfffffe16) = 1, slave_clock_set = 1;
    return frc16();
}
static inline u32 job_ticks(int cpu, u32 t0) {
    return cpu ? (u16)(frc16() - t0) * 4u : now() - t0;
}

// ---------------------------------------------------------------- fixed-point math (16.16)
typedef s32 fx;
#define FX(v) ((fx)((v) * 65536.0))
static inline fx fmul(fx a, fx b) {
    return (fx)(((s64)a * b) >> 16);
}
static inline s32 div64(s64 n, s32 d) { // this CPU's 64/32 divider
    IO32(0xffffff00) = (u32)d;
    IO32(0xffffff10) = (u32)(n >> 32);
    IO32(0xffffff14) = (u32)n;
    return (s32)IO32(0xffffff14);
}
static inline s32 iabs(s32 v) {
    return v < 0 ? -v : v;
}
static inline u32 hsh(u32 a, u32 b) {
    u32 h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca77u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    return h;
}
static fx sintab[1024]; // one turn in 1024 steps
static inline fx fsin(u32 a) {
    return sintab[a & 1023];
}
static inline fx fcos(u32 a) {
    return sintab[(a + 256) & 1023];
}
typedef struct {
    fx m[3][4];
} Mat;
typedef struct {
    fx x, y, z;
} Vec;
static void mat_mul(Mat *o, const Mat *a, const Mat *b) {
    for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++)
            o->m[r][c] = fmul(a->m[r][0], b->m[0][c]) + fmul(a->m[r][1], b->m[1][c]) + fmul(a->m[r][2], b->m[2][c]);
        o->m[r][3] = fmul(a->m[r][0], b->m[0][3]) + fmul(a->m[r][1], b->m[1][3]) + fmul(a->m[r][2], b->m[2][3]) + a->m[r][3];
    }
}
static inline void mat_apply(Vec *o, const Mat *m, const Vec *v) {
    o->x = fmul(m->m[0][0], v->x) + fmul(m->m[0][1], v->y) + fmul(m->m[0][2], v->z) + m->m[0][3];
    o->y = fmul(m->m[1][0], v->x) + fmul(m->m[1][1], v->y) + fmul(m->m[1][2], v->z) + m->m[1][3];
    o->z = fmul(m->m[2][0], v->x) + fmul(m->m[2][1], v->y) + fmul(m->m[2][2], v->z) + m->m[2][3];
}
static void mat_rot_y(Mat *o, u32 a, fx tx, fx ty, fx tz) {
    fx s = fsin(a), c = fcos(a);
    *o = (Mat){{{c, 0, s, tx}, {0, FX(1), 0, ty}, {-s, 0, c, tz}}};
}
static void mat_rot_x(Mat *o, u32 a, fx tx, fx ty, fx tz) {
    fx s = fsin(a), c = fcos(a);
    *o = (Mat){{{FX(1), 0, 0, tx}, {0, c, -s, ty}, {0, s, c, tz}}};
}
// Camera: position and yaw/pitch; view = R(-pitch) R(-yaw) T(-pos).
static Mat view;
static Vec cam_pos;
static void set_camera(fx x, fx y, fx z, u32 yaw, u32 pitch) {
    cam_pos = (Vec){x, y, z};
    Mat ry, rx, t = {{{FX(1), 0, 0, -x}, {0, FX(1), 0, -y}, {0, 0, FX(1), -z}}}, a;
    mat_rot_y(&ry, (u32)-yaw, 0, 0, 0);
    mat_rot_x(&rx, (u32)-pitch, 0, 0, 0);
    mat_mul(&a, &ry, &t);
    mat_mul(&view, &rx, &a);
}
enum { NEAR = FX(2), FOCAL = 160 };

// ---------------------------------------------------------------- job plumbing
static int mode, workload;
static u32 frame;
// Runs fn over items [0, n). cost[] (or NULL) is the expected cost per item for
// the tuned split; grain is the scheduler's items per job.
static void run_items(sched_fn *fn, void *ctx, int n, const u32 *cost, int grain) {
    if (n <= 0)
        return;
    if (mode == 0) {
        sched_fn *volatile fp = fn;
        for (int a = 0; a < n; a += grain)
            fp(ctx, a, a + grain < n ? a + grain : n);
    } else if (mode == 1 || (mode == 2 && !cost)) {
        sched_submit(fn, ctx, 0, n / 2); // the slave takes the oldest job
        sched_submit(fn, ctx, n / 2, n);
        sched_wait_all();
    } else if (mode == 2) {
        u32 total = 0, acc = 0;
        for (int i = 0; i < n; i++)
            total += cost[i];
        int k = 0;
        while (k < n && acc + cost[k] / 2 < total / 2)
            acc += cost[k++];
        sched_submit(fn, ctx, 0, k);
        sched_submit(fn, ctx, k, n);
        sched_wait_all();
    } else {
        sched_parallel_for(fn, ctx, n, grain);
    }
}

// VDP1 command slots (written, never drawn: the list starts with an end code).
static inline volatile u32 *cmd(int slot) {
    return (volatile u32 *)(0x25c00000 + 32 + slot * 32);
}
static inline u32 emit_quad(int slot, u32 color, const s32 *xy) { // xy: 4 screen points
    volatile u32 *p = cmd(slot);
    p[0] = 4u << 16; // polygon
    p[1] = 0xc0u << 16 | color;
    p[3] = (u32)(xy[0] & 0xffff) << 16 | (xy[1] & 0xffff);
    p[4] = (u32)(xy[2] & 0xffff) << 16 | (xy[3] & 0xffff);
    p[5] = (u32)(xy[4] & 0xffff) << 16 | (xy[5] & 0xffff);
    p[6] = (u32)(xy[6] & 0xffff) << 16 | (xy[7] & 0xffff);
    return color + xy[0] * 3 + xy[1] * 5 + xy[2] * 7 + xy[3] * 11 + xy[4] * 13 + xy[5] * 17 + xy[6] * 19 + xy[7] * 23;
}
static inline void skip_slot(int slot) {
    cmd(slot)[0] = 0x4000u << 16;
}

// ---------------------------------------------------------------- meshes (cylinders, quads only)
enum { MAXV = 48, MAXF = 36 };
typedef struct {
    int nv, nf;
    Vec v[MAXV];
    u8 f[MAXF][4];
    Vec n[MAXF];
} Mesh;
static Mesh meshes[4];
static void make_cylinder(Mesh *m, int seg, fx r, fx h) {
    m->nv = 2 * seg;
    for (int i = 0; i < seg; i++) {
        u32 a = i * 1024 / seg;
        m->v[i] = (Vec){fmul(r, fcos(a)), 0, fmul(r, fsin(a))};
        m->v[seg + i] = (Vec){fmul(r, fcos(a)), h, fmul(r, fsin(a))};
    }
    int f = 0;
    for (int i = 0; i < seg; i++, f++) {
        int j = (i + 1) % seg;
        m->f[f][0] = i, m->f[f][1] = j, m->f[f][2] = seg + j, m->f[f][3] = seg + i;
        u32 a = (2 * i + 1) * 512 / seg;
        m->n[f] = (Vec){fcos(a), 0, fsin(a)};
    }
    for (int k = 0; 2 * k + 3 <= seg; k++, f++) { // top cap as a fan of quads
        m->f[f][0] = seg, m->f[f][1] = seg + 2 * k + 1, m->f[f][2] = seg + 2 * k + 2;
        m->f[f][3] = seg + (2 * k + 3) % seg;
        m->n[f] = (Vec){0, FX(1), 0};
    }
    m->nf = f;
}

// ---------------------------------------------------------------- shared 3D object pass (W0 and W3)
typedef struct {
    Vec pos;
    u8 mesh, spin;
    u16 slot; // first of 2 * nf command slots
    fx radius, height;
} Obj;
enum { NOBJ = 256 };
static Obj objs[NOBJ];
static u32 objsum[NOBJ];
static u16 vis[NOBJ];
static u32 vis_cost[NOBJ];
static int nvis;
static const Vec light = {FX(0.48), FX(0.8), FX(0.36)};

typedef struct {
    Vec v;
    s32 sx, sy;
    int front;
} PV;
// Clip a polygon (up to 4 in, 5 out) against z = NEAR in view space.
static int clip_near(const Vec *in, int n, Vec *out) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        const Vec *a = &in[i], *b = &in[(i + 1) % n];
        int ia = a->z >= NEAR, ib = b->z >= NEAR;
        if (ia)
            out[m++] = *a;
        if (ia != ib) {
            fx t = div64((s64)(NEAR - a->z) << 16, b->z - a->z);
            out[m++] = (Vec){a->x + fmul(b->x - a->x, t), a->y + fmul(b->y - a->y, t), NEAR};
        }
    }
    return m;
}
static inline void project(const Vec *v, s32 *sx, s32 *sy) {
    *sx = 160 + div64((s64)v->x * FOCAL, v->z);
    *sy = 112 - div64((s64)v->y * FOCAL, v->z);
}
static void draw_object(int id) {
    const Obj *o = &objs[id];
    const Mesh *me = &meshes[o->mesh];
    Mat model, mv;
    mat_rot_y(&model, o->spin ? frame * 3 + id * 50 : 0, o->pos.x, o->pos.y, o->pos.z);
    mat_mul(&mv, &view, &model);
    PV pv[MAXV];
    for (int i = 0; i < me->nv; i++) {
        mat_apply(&pv[i].v, &mv, &me->v[i]);
        pv[i].front = pv[i].v.z >= NEAR;
        if (pv[i].front)
            project(&pv[i].v, &pv[i].sx, &pv[i].sy);
    }
    u32 sum = 0;
    for (int f = 0; f < me->nf; f++) {
        const u8 *q = me->f[f];
        const int slot = o->slot + 2 * f;
        // Light: the face normal turned by the object's rotation, against the light.
        const Vec *n = &me->n[f];
        fx nx = fmul(model.m[0][0], n->x) + fmul(model.m[0][2], n->z), nz = fmul(model.m[2][0], n->x) + fmul(model.m[2][2], n->z);
        fx d = fmul(nx, light.x) + fmul(n->y, light.y) + fmul(nz, light.z);
        u32 shade = d > 0 ? (u32)(d >> 11) + 4 : 4; // 4..36
        if (shade > 31)
            shade = 31;
        const u32 color = 0x8000 | shade | shade << 5 | (shade >> 1) << 10;
        const int nf = pv[q[0]].front + pv[q[1]].front + pv[q[2]].front + pv[q[3]].front;
        if (nf == 4) {
            s32 xy[8];
            for (int k = 0; k < 4; k++)
                xy[2 * k] = pv[q[k]].sx, xy[2 * k + 1] = pv[q[k]].sy;
            s32 cross = (xy[2] - xy[0]) * (xy[5] - xy[1]) - (xy[3] - xy[1]) * (xy[4] - xy[0]);
            if (cross >= 0) { // facing away
                skip_slot(slot), skip_slot(slot + 1);
                continue;
            }
            sum += emit_quad(slot, color, xy);
            skip_slot(slot + 1);
        } else if (nf) {
            // Crosses the near plane: clip in view space, project, emit as two quads.
            Vec in[4] = {pv[q[0]].v, pv[q[1]].v, pv[q[2]].v, pv[q[3]].v}, out[6];
            const int m = clip_near(in, 4, out);
            s32 p[5][2];
            for (int k = 0; k < m; k++)
                project(&out[k], &p[k][0], &p[k][1]);
            s32 xy[8] = {p[0][0], p[0][1], p[1][0], p[1][1], p[2][0], p[2][1], p[m > 3 ? 3 : 2][0], p[m > 3 ? 3 : 2][1]};
            sum += emit_quad(slot, color, xy);
            if (m == 5) {
                s32 xy2[8] = {p[0][0], p[0][1], p[3][0], p[3][1], p[4][0], p[4][1], p[4][0], p[4][1]};
                sum += emit_quad(slot + 1, color, xy2);
            } else {
                skip_slot(slot + 1);
            }
        } else {
            skip_slot(slot), skip_slot(slot + 1);
        }
    }
    objsum[id] = sum;
}
static void objects_job(void *ctx, int a, int b) {
    (void)ctx;
    const int cpu = sched_cpu();
    const u32 t0 = job_start(cpu);
    for (int i = a; i < b; i++)
        draw_object(vis[i]);
    BUSY[cpu] += job_ticks(cpu, t0);
}
// Serial cull on the master: bounding sphere against the view frustum. Builds
// the visible list in object order with a cost estimate per object.
static void cull(int n) {
    nvis = 0;
    for (int id = 0; id < n; id++) {
        const Obj *o = &objs[id];
        Vec c = {o->pos.x, o->pos.y + o->height / 2, o->pos.z}, v;
        mat_apply(&v, &view, &c);
        const fx r = o->radius;
        if (v.z < NEAR - r || v.z > FX(220) + r || iabs(v.x) > v.z + fmul(r, FX(1.42)) || iabs(v.y) > fmul(v.z, FX(0.72)) + fmul(r, FX(1.25)))
            continue;
        const Mesh *me = &meshes[o->mesh];
        vis[nvis] = (u16)id;
        vis_cost[nvis] = (u32)(me->nv * 60 + me->nf * 90); // cycles, roughly: transform + project, face
        nvis++;
    }
}
static u32 sum_objects(void) {
    u32 s = 0;
    for (int i = 0; i < nvis; i++)
        s = s * 31 + objsum[vis[i]];
    return s;
}
static void make_city(int n, int side, fx spacing) {
    int slot = 0;
    for (int id = 0; id < n; id++) {
        int gx = id % side, gz = id / side;
        u32 r = hsh(id, 0xc17);
        int dx = gx - side / 2, dz = gz - side / 2, core = dx * dx + dz * dz < side * side / 10;
        Obj *o = &objs[id];
        o->mesh = (u8)(core ? 2 + (r & 1) : (r >> 4) & 1);
        o->spin = (id % 7) == 0;
        o->pos = (Vec){(gx - side / 2) * spacing, 0, (gz - side / 2) * spacing};
        o->height = meshes[o->mesh].v[meshes[o->mesh].nv - 1].y;
        o->radius = o->height > FX(14) ? o->height : FX(14);
        o->slot = (u16)slot;
        slot += 2 * meshes[o->mesh].nf;
    }
}

// ---------------------------------------------------------------- W0: the city
static u32 w0_frame(void) {
    // Fly around the city, dip into downtown streets (near-clip heavy), look around.
    u32 t = frame;
    u32 ang = t * 2;
    fx rad = FX(150) + fmul(FX(110), fsin(t * 3));
    fx h = FX(34) + fmul(FX(30), fsin(t * 5 + 100));
    fx x = fmul(rad, fcos(ang)), z = fmul(rad, fsin(ang));
    u32 yaw = (u32)(-ang - 256 + (fsin(t * 7) >> 9)) & 1023, pitch = (u32)(-20 + (fsin(t * 4) >> 12)) & 1023;
    set_camera(x, h, z, yaw, pitch);
    cull(NOBJ);
    run_items(objects_job, 0, nvis, vis_cost, 2);
    return sum_objects() ^ (u32)nvis << 20;
}

// ---------------------------------------------------------------- W1: skinned characters
enum { NCHAR = 64, MAXBONE = 16, MAXCV = 160 };
static const int lod_v[4] = {160, 96, 48, 16}, lod_b[4] = {12, 10, 6, 3};
typedef struct {
    Vec p;
    u8 b0, b1;
    fx w;
} SkinV;
static SkinV skin[4][MAXCV];
static Vec bone_off[MAXBONE];
typedef struct {
    Vec pos;
    u32 phase, speed;
    u8 lod, visible;
} Char;
static Char chars[NCHAR];
static u16 cvis[NCHAR];
static u32 ccost[NCHAR];
static int ncvis;
static u32 charsum[NCHAR];
static s16 cverts[NCHAR][MAXCV][2]; // projected vertices, one buffer per character
static void make_chars(void) {
    for (int b = 0; b < MAXBONE; b++)
        bone_off[b] = (Vec){(b & 1 ? FX(0.9) : -FX(0.9)) * (b > 2), b ? FX(1.6) : FX(3), 0};
    for (int l = 0; l < 4; l++)
        for (int k = 0; k < lod_v[l]; k++) {
            u32 r = hsh(k, l);
            int b0 = k * lod_b[l] / lod_v[l];
            skin[l][k] = (SkinV){{(fx)(r & 0xffff) - FX(0.5), (fx)((r >> 8) & 0xffff), (fx)((r >> 16) & 0xffff) - FX(0.5)},
                                 (u8)b0, (u8)(b0 ? (b0 - 1) / 2 : 0), FX(0.5) + (fx)((r >> 3) & 0x7fff)};
        }
    for (int c = 0; c < NCHAR; c++) {
        chars[c].pos = (Vec){(c % 8 - 4) * FX(26), 0, (c / 8 - 4) * FX(26)};
        chars[c].phase = hsh(c, 7) & 1023;
        chars[c].speed = 6 + (hsh(c, 9) & 7);
    }
}
static void char_job(void *ctx, int a, int b) {
    (void)ctx;
    const int cpu = sched_cpu();
    const u32 t0 = job_start(cpu);
    for (int i = a; i < b; i++) {
        const int c = cvis[i];
        const Char *ch = &chars[c];
        const int l = ch->lod, nb = lod_b[l], nv = lod_v[l];
        // Animate: each bone swings about x; bones form a binary tree; the
        // character's view matrix goes into every bone matrix.
        Mat bone[MAXBONE], local, base;
        mat_rot_y(&local, (u32)(c * 97), ch->pos.x, ch->pos.y, ch->pos.z);
        mat_mul(&base, &view, &local);
        for (int k = 0; k < nb; k++) {
            u32 ang = (u32)(fsin(ch->phase + frame * ch->speed + k * 71) >> 9); // about +-45 degrees
            mat_rot_x(&local, ang, bone_off[k].x, bone_off[k].y, bone_off[k].z);
            mat_mul(&bone[k], k ? &bone[(k - 1) / 2] : &base, &local);
        }
        u32 sum = 0;
        for (int k = 0; k < nv; k++) {
            const SkinV *sv = &skin[l][k];
            Vec p1, p2, p;
            mat_apply(&p1, &bone[sv->b0], &sv->p);
            mat_apply(&p2, &bone[sv->b1], &sv->p);
            p.x = p2.x + fmul(p1.x - p2.x, sv->w);
            p.y = p2.y + fmul(p1.y - p2.y, sv->w);
            p.z = p2.z + fmul(p1.z - p2.z, sv->w);
            s32 sx = -1, sy = -1;
            if (p.z >= NEAR)
                project(&p, &sx, &sy);
            cverts[c][k][0] = (s16)sx, cverts[c][k][1] = (s16)sy;
            sum = sum * 3 + (u32)sx * 7 + (u32)sy;
        }
        // One quad per four vertices into VDP1 command slots.
        for (int k = 0; k + 3 < nv; k += 4) {
            s32 xy[8] = {cverts[c][k][0], cverts[c][k][1], cverts[c][k + 1][0], cverts[c][k + 1][1],
                         cverts[c][k + 2][0], cverts[c][k + 2][1], cverts[c][k + 3][0], cverts[c][k + 3][1]};
            sum += emit_quad(c * (MAXCV / 4) + k / 4, 0x8000 | (c & 31) << 5, xy);
        }
        charsum[c] = sum;
    }
    BUSY[cpu] += job_ticks(cpu, t0);
}
static u32 w1_frame(void) {
    // Walk through the plaza: the characters near the camera (full detail) are
    // a contiguous run of the list, and that run moves as the camera walks.
    u32 t = frame, ang = t * 2;
    fx rad = FX(80) + fmul(FX(55), fsin(t * 3));
    u32 yaw = (u32)(-ang - 256 + (fsin(t * 5) >> 9)) & 1023;
    set_camera(fmul(rad, fcos(ang)), FX(8), fmul(rad, fsin(ang)), yaw, (u32)-10 & 1023);
    ncvis = 0;
    for (int c = 0; c < NCHAR; c++) {
        Vec v, at = {chars[c].pos.x, FX(6), chars[c].pos.z};
        mat_apply(&v, &view, &at);
        if (v.z < FX(4) || iabs(v.x) > v.z + FX(12))
            continue;
        fx d = v.z;
        int l = d < FX(30) ? 0 : d < FX(60) ? 1 : d < FX(110) ? 2 : 3;
        chars[c].lod = (u8)l;
        cvis[ncvis] = (u16)c;
        ccost[ncvis] = (u32)(lod_v[l] * 230 + lod_b[l] * 420); // skin+project per vertex, animate per bone
        ncvis++;
    }
    run_items(char_job, 0, ncvis, ccost, 1);
    u32 s = 0;
    for (int i = 0; i < ncvis; i++)
        s = s * 31 + charsum[cvis[i]];
    return s ^ (u32)ncvis << 24;
}

// ---------------------------------------------------------------- W2: particles
enum { NEMIT = 16, PER = 64, NPART = NEMIT * PER, PG = 32, PCELL = 8 };
typedef struct {
    fx x, y, z, vx, vy, vz;
    s32 life;
    u32 pad;
} Part;
static Part pbuf[2][NPART];
static int pcur;
static u16 pcell_start[PG * PG + 1], pcell_idx[NPART];
static u32 emit_cost[NEMIT], emit_sum[NEMIT];
// Static boxes on a 16x16 grid of 16-unit cells (up to 2 per cell).
typedef struct {
    fx x0, z0, x1, z1, h;
} Box;
static Box boxes[16][16][2];
static u8 nbox[16][16];
static void make_particles(void) {
    for (int gx = 0; gx < 16; gx++)
        for (int gz = 0; gz < 16; gz++) {
            u32 r = hsh(gx * 16 + gz, 0xb0);
            int n = r % 3;
            nbox[gx][gz] = (u8)(n > 2 ? 2 : n);
            for (int k = 0; k < nbox[gx][gz]; k++) {
                fx x = gx * FX(16) + (fx)((r >> (8 + k * 4)) & 7) * FX(1), z = gz * FX(16) + (fx)((r >> (16 + k * 4)) & 7) * FX(1);
                boxes[gx][gz][k] = (Box){x, z, x + FX(6), z + FX(6), FX(4) + (fx)((r >> 24) & 7) * FX(1)};
            }
        }
}
static void particles_job(void *ctx, int a, int b) { // items are emitters
    (void)ctx;
    const int cpu = sched_cpu();
    const Part *in = pbuf[pcur];
    Part *out = pbuf[pcur ^ 1];
    const u32 tj = job_start(cpu);
    for (int e = a; e < b; e++) {
        const u32 t0 = job_start(cpu);
        u32 sum = 0;
        for (int k = e * PER; k < (e + 1) * PER; k++) {
            Part p = in[k];
            if (p.life <= 0) {
                out[k] = p;
                skip_slot(k);
                continue;
            }
            p.life--;
            p.vy -= FX(0.06);
            p.vx -= p.vx >> 6, p.vz -= p.vz >> 6;
            // Neighbours (last frame's positions) within two units push apart.
            const int cx = (p.x >> 19) & (PG - 1), cz = (p.z >> 19) & (PG - 1);
            int budget = 16;
            for (int dz = -1; dz <= 1 && budget; dz++) {
                const int row = ((cz + dz) & (PG - 1)) * PG;
                for (int dx = -1; dx <= 1 && budget; dx++) {
                    const int cell = row + ((cx + dx) & (PG - 1));
                    for (int j = pcell_start[cell]; j < pcell_start[cell + 1] && budget; j++, budget--) {
                        const Part *q = &in[pcell_idx[j]];
                        fx ddx = p.x - q->x, ddy = p.y - q->y, ddz = p.z - q->z;
                        if (pcell_idx[j] == k || iabs(ddx) > FX(2) || iabs(ddz) > FX(2) || iabs(ddy) > FX(2))
                            continue;
                        fx d2 = fmul(ddx, ddx) + fmul(ddy, ddy) + fmul(ddz, ddz);
                        if (d2 < FX(4)) {
                            fx f = (FX(4) - d2) >> 4;
                            p.vx += fmul(ddx, f), p.vy += fmul(ddy, f), p.vz += fmul(ddz, f);
                        }
                    }
                }
            }
            p.x += p.vx, p.y += p.vy, p.z += p.vz;
            if (p.y < 0)
                p.y = -p.y >> 1, p.vy = -fmul(p.vy, FX(0.6)), p.vx = fmul(p.vx, FX(0.8)), p.vz = fmul(p.vz, FX(0.8));
            // Boxes in this 16-unit cell: push out along the shallowest side.
            const int bx = (p.x >> 20) & 15, bz = (p.z >> 20) & 15;
            for (int n = 0; n < nbox[bx][bz]; n++) {
                const Box *bb = &boxes[bx][bz][n];
                if (p.x > bb->x0 && p.x < bb->x1 && p.z > bb->z0 && p.z < bb->z1 && p.y < bb->h) {
                    fx dl = p.x - bb->x0, dr = bb->x1 - p.x, dn = p.z - bb->z0, df = bb->z1 - p.z, dt = bb->h - p.y;
                    fx m = dl < dr ? dl : dr, m2 = dn < df ? dn : df;
                    if (dt < m && dt < m2)
                        p.y = bb->h, p.vy = iabs(p.vy) >> 1;
                    else if (m < m2)
                        p.x = dl < dr ? bb->x0 : bb->x1, p.vx = -p.vx >> 1;
                    else
                        p.z = dn < df ? bb->z0 : bb->z1, p.vz = -p.vz >> 1;
                }
            }
            out[k] = p;
            // A scaled-sprite command per particle.
            Vec v, w = {p.x, p.y, p.z};
            mat_apply(&v, &view, &w);
            if (v.z < NEAR) {
                skip_slot(k);
                continue;
            }
            s32 sx, sy;
            project(&v, &sx, &sy);
            volatile u32 *c = cmd(k);
            c[0] = 1u << 16, c[3] = (u32)(sx & 0xffff) << 16 | (sy & 0xffff), c[5] = (u32)((sx + 2) & 0xffff) << 16 | ((sy + 2) & 0xffff);
            sum = sum * 5 + (u32)p.x + (u32)p.y * 3 + (u32)p.z * 7 + (u32)sx;
        }
        emit_sum[e] = sum;
        emit_cost[e] = job_ticks(cpu, t0); // measured, for next frame's tuned split
    }
    BUSY[cpu] += job_ticks(cpu, tj);
}
static u32 w2_frame(void) {
    // Bursts: each emitter fires on its own schedule at a spot in the yard.
    Part *cur = pbuf[pcur];
    for (int e = 0; e < NEMIT; e++) {
        u32 period = 150 + (hsh(e, 1) & 127);
        if ((frame + hsh(e, 2)) % period)
            continue;
        u32 r = hsh(e, frame);
        fx ex = FX(32) + (fx)(r & 0x7f) * FX(1.5), ez = FX(32) + (fx)((r >> 8) & 0x7f) * FX(1.5);
        for (int k = e * PER; k < (e + 1) * PER; k++) {
            u32 q = hsh(k, frame);
            cur[k] = (Part){ex, FX(2), ez, (fx)(q & 0xffff) - FX(0.5), FX(0.6) + (fx)((q >> 16) & 0x7fff) * 2,
                            (fx)((q >> 8) & 0xffff) - FX(0.5), 90 + (s32)(q & 63), 0};
        }
    }
    // Broadphase grid of live particles (serial counting sort on the master).
    static u16 cnt[PG * PG];
    for (int c = 0; c < PG * PG; c++)
        cnt[c] = 0;
    static u16 cellof[NPART];
    for (int k = 0; k < NPART; k++) {
        if (cur[k].life <= 0) {
            cellof[k] = 0xffff;
            continue;
        }
        int c = ((cur[k].z >> 19) & (PG - 1)) * PG + ((cur[k].x >> 19) & (PG - 1));
        cellof[k] = (u16)c;
        cnt[c]++;
    }
    int acc = 0;
    for (int c = 0; c < PG * PG; c++)
        pcell_start[c] = (u16)acc, acc += cnt[c], cnt[c] = pcell_start[c];
    pcell_start[PG * PG] = (u16)acc;
    for (int k = 0; k < NPART; k++)
        if (cellof[k] != 0xffff)
            pcell_idx[cnt[cellof[k]]++] = (u16)k;
    set_camera(FX(128) + fmul(FX(60), fsin(frame)), FX(70), FX(-60), 0, (u32)-80 & 1023);
    // Tuned split: last frame's measured cost per emitter (copied: the jobs rewrite it).
    static u32 cost[NEMIT];
    for (int e = 0; e < NEMIT; e++)
        cost[e] = emit_cost[e] ? emit_cost[e] : 1;
    run_items(particles_job, 0, NEMIT, cost, 1);
    pcur ^= 1;
    u32 s = 0;
    for (int e = 0; e < NEMIT; e++)
        s = s * 31 + emit_sum[e];
    return s ^ (u32)acc << 20;
}

// ---------------------------------------------------------------- W3: video decode beside a scene
// FMV at 15 fps behind the game: 192x128, 4:2:0, intra frames at scene cuts and
// every 24 video frames, motion-compensated P frames with a varying share of
// coded blocks. Each game frame decodes two macroblock rows (four half-row
// items) of the current video frame and colour-converts the two rows decoded
// the frame before (eight items of four lines), straight into VDP2 VRAM.
enum { VW = 192, VH = 128, MBW = VW / 16, MBH = VH / 16, NVOBJ = 64, RPF = 2, NDEC = 2 * RPF, NCONV = 4 * RPF, NVID = NDEC + NCONV };
static u8 ybuf[2][VH][VW], ubuf[2][VH / 2][VW / 2], vbuf[2][VH / 2][VW / 2];
static s16 rv_tab[256], gu_tab[256], gv_tab[256], bu_tab[256];
static const u8 zigzag[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
                              41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
                              30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
static u32 vitem_sum[NVID], vitem_cost[NVID + NOBJ];
static int dec_buf, dec_row0, dec_vf, conv_buf, conv_row0 = -1;
// 1-D 8-point IDCT, integer, butterfly form (11 multiplies, constants in 1.13).
static inline void idct8(s32 *d, int s) {
    s32 x0 = d[0], x1 = d[4 * s], x2 = d[2 * s], x3 = d[6 * s], x4 = d[1 * s], x5 = d[7 * s], x6 = d[5 * s], x7 = d[3 * s];
    s32 a0 = (x0 + x1) * 5793, a1 = (x0 - x1) * 5793;
    s32 t2 = (x2 + x3) * 4433, a2 = t2 - x3 * 15137, a3 = t2 + x2 * 6270;
    s32 e0 = a0 + a3, e3 = a0 - a3, e1 = a1 + a2, e2 = a1 - a2;
    s32 z1 = (x4 + x5) * -7373, z2 = (x6 + x7) * -20995, z3 = (x4 + x7) * -16069, z4 = (x5 + x6) * -3196;
    s32 z5 = (z3 + z4) * 9633 >> 13;
    s32 b4 = x5 * 2446 + z1 + z4, b5 = x6 * 16819 + z2 + z3, b6 = x7 * 25172 + z2 + z4, b7 = x4 * 12299 + z1 + z3;
    b4 += z5, b5 -= z5, b6 += z5, b7 -= z5;
    d[0] = (e0 + b7) >> 13, d[7 * s] = (e0 - b7) >> 13, d[1 * s] = (e1 + b6) >> 13, d[6 * s] = (e1 - b6) >> 13;
    d[2 * s] = (e2 + b5) >> 13, d[5 * s] = (e2 - b5) >> 13, d[3 * s] = (e3 + b4) >> 13, d[4 * s] = (e3 - b4) >> 13;
}
static inline u8 clamp8(s32 v) {
    return v < 0 ? 0 : v > 255 ? 255 : (u8)v;
}
// One 8x8 block: coefficients from the (simulated) bitstream, dequantise, IDCT,
// add to the prediction already in dst.
static void decode_block(u8 *dst, int stride, u32 seed, int ncoef, int intra) {
    s32 blk[64];
    for (int i = 0; i < 64; i++)
        blk[i] = 0;
    u32 r = seed;
    for (int k = 0; k < ncoef; k++) {
        r = r * 1103515245u + 12345u;
        int pos = zigzag[(k * 3 + (r >> 29)) & 63];
        blk[pos] = ((s32)((r >> 16) & 63) - 32) * (16 + pos);
    }
    if (intra)
        blk[0] += 1024;
    for (int i = 0; i < 8; i++)
        idct8(blk + i * 8, 1);
    for (int i = 0; i < 8; i++)
        idct8(blk + i, 8);
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            dst[y * stride + x] = clamp8((intra ? 0 : dst[y * stride + x] - 128) + (blk[y * 8 + x] >> 3));
}
static int vframe_type(u32 vf, int *activity) { // 1 = intra; activity = % of P blocks coded
    u32 scene = vf / 37;
    *activity = 8 + (int)((hsh(scene, 5) & 63) + (iabs(fsin(vf * 23)) >> 12)) % 85;
    return vf % 37 == 0 || vf % 24 == 0;
}
static void decode_half_row(int row, int half) {
    int act;
    const int intra = vframe_type(dec_vf, &act);
    u8(*Y)[VW] = ybuf[dec_buf], (*Yr)[VW] = ybuf[dec_buf ^ 1];
    u8(*U)[VW / 2] = ubuf[dec_buf], (*Ur)[VW / 2] = ubuf[dec_buf ^ 1];
    u8(*V)[VW / 2] = vbuf[dec_buf], (*Vr)[VW / 2] = vbuf[dec_buf ^ 1];
    u32 sum = 0;
    for (int mb = half * MBW / 2; mb < (half + 1) * MBW / 2; mb++) {
        const u32 r = hsh(dec_vf * 256 + row * MBW + mb, 0x71de);
        const int x0 = mb * 16, y0 = row * 16;
        if (!intra) { // motion-compensated copy from the last video frame
            int mx = (int)(r & 15) - 8, my = (int)((r >> 4) & 15) - 8;
            for (int y = 0; y < 16; y++) {
                int sy = y0 + y + my;
                sy = sy < 0 ? 0 : sy >= VH ? VH - 1 : sy;
                for (int x = 0; x < 16; x++) {
                    int sx = x0 + x + mx;
                    sx = sx < 0 ? 0 : sx >= VW ? VW - 1 : sx;
                    Y[y0 + y][x0 + x] = Yr[sy][sx];
                }
            }
            for (int y = 0; y < 8; y++) {
                int sy = y0 / 2 + y + my / 2;
                sy = sy < 0 ? 0 : sy >= VH / 2 ? VH / 2 - 1 : sy;
                for (int x = 0; x < 8; x++) {
                    int sx = x0 / 2 + x + mx / 2;
                    sx = sx < 0 ? 0 : sx >= VW / 2 ? VW / 2 - 1 : sx;
                    U[y0 / 2 + y][x0 / 2 + x] = Ur[sy][sx], V[y0 / 2 + y][x0 / 2 + x] = Vr[sy][sx];
                }
            }
        }
        for (int b = 0; b < 6; b++) {
            const u32 rb = hsh(r, b);
            if (!intra && (int)(rb % 100) >= act)
                continue;
            const int nc = intra ? 10 + (int)(rb & 31) : 3 + (int)(rb & 15);
            if (b < 4)
                decode_block(&Y[y0 + (b >> 1) * 8][x0 + (b & 1) * 8], VW, rb, nc, intra);
            else
                decode_block(b == 4 ? &U[y0 / 2][x0 / 2] : &V[y0 / 2][x0 / 2], VW / 2, rb, nc, intra);
            sum += rb;
        }
        sum = sum * 7 + Y[y0 + 15][x0 + 15] + U[y0 / 2 + 7][x0 / 2 + 7];
    }
    vitem_sum[(row - dec_row0) * 2 + half] = sum;
}
static void convert_lines(int y0) { // four lines of YUV 4:2:0 to RGB555 in VDP2 VRAM, through tables
    u8(*Y)[VW] = ybuf[conv_buf];
    u8(*U)[VW / 2] = ubuf[conv_buf];
    u8(*V)[VW / 2] = vbuf[conv_buf];
    u32 sum = 0;
    for (int y = y0; y < y0 + 4; y++) {
        volatile u32 *dst = (volatile u32 *)(0x25e00000 + y * 512);
        for (int x = 0; x < VW; x += 2) {
            const int u = U[y >> 1][x >> 1], v = V[y >> 1][x >> 1];
            const int rv = rv_tab[v], guv = gu_tab[u] + gv_tab[v], bu = bu_tab[u];
            u32 px2 = 0;
            for (int k = 0; k < 2; k++) {
                const int yy = Y[y][x + k];
                const u32 c = 0x8000 | (u32)(clamp8(yy + rv) >> 3) | (u32)(clamp8(yy - guv) >> 3) << 5 | (u32)(clamp8(yy + bu) >> 3) << 10;
                px2 = px2 << 16 | c;
            }
            dst[x >> 1] = px2;
            sum += px2;
        }
    }
    vitem_sum[NDEC + (y0 - conv_row0 * 16) / 4] = sum;
}
static void w3_job(void *ctx, int a, int b) { // items: decode halves, convert strips, then buildings
    (void)ctx;
    const int cpu = sched_cpu();
    const u32 tj = job_start(cpu);
    for (int i = a; i < b; i++) {
        const u32 t0 = job_start(cpu);
        if (i < NDEC)
            decode_half_row(dec_row0 + i / 2, i & 1);
        else if (i < NVID) {
            if (conv_row0 >= 0)
                convert_lines(conv_row0 * 16 + (i - NDEC) * 4);
            else
                vitem_sum[i] = 0;
        } else
            draw_object(vis[i - NVID]);
        vitem_cost[i] = job_ticks(cpu, t0);
    }
    BUSY[cpu] += job_ticks(cpu, tj);
}
static u32 w3_frame(void) {
    const u32 t = frame;
    set_camera(fmul(FX(70), fsin(t * 2)), FX(30), fmul(FX(70), fcos(t * 2)), (u32)(-(s32)t * 2 - 256 + 512) & 1023, (u32)-24 & 1023);
    cull(NVOBJ);
    dec_vf = (int)(t / (MBH / RPF)), dec_row0 = (int)(t % (MBH / RPF)) * RPF;
    const int n = NVID + nvis;
    if (mode == 1) {
        // The usual role split: the slave runs the video, the master runs the game.
        sched_submit(w3_job, 0, 0, NVID);
        sched_submit(w3_job, 0, NVID, n);
        sched_wait_all();
    } else {
        // Tuned: last frame's measured cost for each video item, the cost model for buildings.
        static u32 cost[NVID + NOBJ];
        for (int i = 0; i < NVID; i++)
            cost[i] = vitem_cost[i] ? vitem_cost[i] : 1000;
        for (int i = 0; i < nvis; i++)
            cost[NVID + i] = vis_cost[i] / 8; // cycles to clock/8 ticks
        run_items(w3_job, 0, n, cost, 1);
    }
    // Next frame converts what this frame decoded; a finished video frame flips the buffers.
    conv_buf = dec_buf, conv_row0 = dec_row0;
    if (dec_row0 + RPF == MBH)
        dec_buf ^= 1;
    u32 s = 0;
    for (int i = 0; i < NVID; i++)
        s = s * 31 + vitem_sum[i];
    return s ^ sum_objects();
}

// ---------------------------------------------------------------- main
int main(void) {
    irq_init();
    for (int i = 0; i < 1024; i++) {
        double a = i * (6.283185307179586 / 1024), x = a > 3.141592653589793 ? a - 6.283185307179586 : a, s = 0, term = x;
        for (int k = 1; k < 24; k += 2) // Taylor series, double precision (init only)
            s += term, term *= -x * x / ((k + 1) * (k + 2));
        sintab[i] = (fx)(s * 65536.0);
    }
    for (int i = 0; i < 256; i++) {
        rv_tab[i] = (s16)((i - 128) * 359 >> 8), gu_tab[i] = (s16)((i - 128) * 88 >> 8);
        gv_tab[i] = (s16)((i - 128) * 183 >> 8), bu_tab[i] = (s16)((i - 128) * 454 >> 8);
    }
    make_cylinder(&meshes[0], 4, FX(9), FX(14));
    make_cylinder(&meshes[1], 8, FX(8), FX(26));
    make_cylinder(&meshes[2], 16, FX(10), FX(44));
    make_cylinder(&meshes[3], 24, FX(11), FX(70));
    IO32(0x25c00000) = 0x80000000u; // VDP1 list: end at once (commands are written, never drawn)
    sched_init(SCHED_SLEEP);
    TRACE[0] = 0x100;
    u32 cfg = CONFIG;
    mode = (cfg >> 16) == 0xc0de ? (int)(cfg & 3) : 3;
    workload = (cfg >> 16) == 0xc0de ? (int)(cfg >> 4 & 3) : 0;
    if (workload == 0)
        make_city(NOBJ, 16, FX(40));
    else if (workload == 3)
        make_city(NVOBJ, 8, FX(34));
    else if (workload == 1)
        make_chars();
    else
        make_particles();
    TRACE[0] = 7;
    for (frame = 0; frame < NFRAMES; frame++) {
        BUSY[0] = BUSY[1] = 0;
        const u32 t0 = now();
        u32 sum = workload == 0 ? w0_frame() : workload == 1 ? w1_frame() : workload == 2 ? w2_frame() : w3_frame();
        const u32 ticks = now() - t0;
        volatile u32 *r = &LOG[frame * LOGW];
        r[0] = frame, r[1] = ticks, r[2] = sum, r[3] = BUSY[0], r[4] = BUSY[1];
        r[5] = workload == 1 ? (u32)ncvis : workload == 2 ? 0 : (u32)nvis;
        TRACE[1] = frame;
    }
    TRACE[0] = 0x600d;
    for (;;) {
    }
}
