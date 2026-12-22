#include "engine.h"

// The rail terminal is a single world. Project floor texels through the
// same camera as the cast, from the camera's actual height above y=0.
enum { COEFF = 0x3f000, PARAM = 0x7f400 };
static u32 coeff[224];
static int floor_on, flash, volley, chapter, local, scroll;
static int pillar_x, pillar_z, impact_x, impact_y, impact_z;
void stage_init(void) {
    for (int p = PARAM; p < PARAM + 128; p += 4)
        VR32(p) = 0;
    VR32(PARAM + 0x14) = VR32(PARAM + 0x4c) = VR32(PARAM + 0x50) = 65536;
    VR32(PARAM + 0x54) = (u32)(COEFF / 4) << 16;
    VR32(PARAM + 0x58) = 65536;
    table(0xbc, PARAM);
    V2(0x0e) = 0x330;
    V2(0x2a) = 0x1200;
    V2(0x3e) = 2;
    V2(0x2e) = 2;
    V2(0xb4) = 1;
    V2(0xfc) = 4;
}
void on_blank(void) {
    BGON = floor_on ? 0x1111 : 0x101;
    if (!floor_on)
        return;
    int c = cs(yaw0), s = sn(yaw0), v = sn(tilt), u = cs(tilt);
    VR32(PARAM + 0x00) = -160 * 65536;
    VR32(PARAM + 0x04) = (lens * u + 112 * v) * 16;
    VR32(PARAM + 0x10) = -v * 16;
    VR32(PARAM + 0x1c) = c * 16;
    VR32(PARAM + 0x20) = -s * 16;
    VR32(PARAM + 0x28) = s * 16;
    VR32(PARAM + 0x2c) = c * 16;
    int depth = mul(distance, u);
    VR32(PARAM + 0x44) = (u32)((target.x + scroll + mul(s, depth) + 128) & 511) << 16;
    VR32(PARAM + 0x48) = (u32)((target.z - mul(c, depth) + 128) & 255) << 16;
    for (int i = 0; i < 224; i++)
        VR32(COEFF + 4 * i) = coeff[i];
}
static void ground(void) {
    floor_on = 1;
    int c = cs(tilt), s = sn(tilt);
    int height = target.y + mul(distance, s);
    int horizon = s * lens - c * 112;
    for (int i = 0; i < 224; i++, horizon += c) {
        int d = horizon >> 12;
        coeff[i] = (d < max(3, height * lens / 1120)) ? 0x80000000u : ((u32)height * inv[d]) >> 2;
    }
}

// The impact site follows the moving architecture. Cached coordinates
// stay relative to the point of impact through slow time and camera cuts.
typedef struct {
    int x, y, z, vx, vy, vz, age, life;
} Piece;
static Piece bits[N];
static u32 seed = 0xeca203;
static int dice(int range) {
    seed = seed * 1664525u + 1013904223u;
    return ((seed >> 16) * range) >> 16;
}
void simulate(int t, Particle *out) {
    int k = t / CUT, hit = shots[t], slow = k == 3 || k == 4;
    int dt = slow ? 1 : 4;
    for (int i = 0; i < N; i++) {
        Piece *p = &bits[i];
        if (t % CUT == 0 || (hit && (slow || ((i + hit) & 1) == 0))) {
            p->age = t % CUT == 0 ? dice(96) : 0;
            p->life = 120 + dice(180);
            p->x = (dice(12) - 6) * 256;
            p->y = (dice(18) - 9) * 256;
            p->z = (dice(12) - 6) * 256;
            p->vx = dice(671) - 445;
            p->vy = dice(590) - 220;
            p->vz = dice(570) - 392;
            if (!hit) {
                p->x *= 24;
                p->y *= 12;
                p->z *= 24;
            }
        }
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->z += p->vz * dt;
        p->vy -= 3 * dt;
        if (p->y < -256 * 105) {
            p->y = -256 * 105;
            p->vy = (-p->vy * 3) >> 3;
            p->vx = p->vx * 3 >> 2;
            p->vz = p->vz * 3 >> 2;
        }
        p->age += dt;
        out[i] = (Particle){p->x >> 8, p->y >> 8, p->z >> 8,
                            ((min(255, p->age >> 1)) << 8) | clamp(p->life - p->age, 0, 255)};
    }
}
static void fragments(int t) {
    int slow = chapter == 3 || chapter == 4;
    for (int i = 0; i < N; i++) {
        Particle p = cloud[i];
        int life = p.effect & 255, age = p.effect >> 8;
        if (!life)
            continue;
        Screen a = view(vec(impact_x + p.x, impact_y + p.y, impact_z + p.z));
        if (a.z < 34 || a.x < -27 || a.x > 347 || a.y < -17 || a.y > 239)
            continue;
        int spin = (t * (slow ? 5 : 19) + 397 * i);
        int r = clamp(radius(a.z, 2 + (i % 5)), 1, 19);
        int z = a.z;
        if (i % 16 == 0) {
            int size = min(54, 9 + age / 2);
            card(cloudlet, a.x - size / 2, a.y - size / 2, size, size, z, HALF);
        } else if (i % 4 == 1) {
            int u = wave(spin, r * 2), v = wave(spin + 256, r * 2);
            stroke(pt(a.x - u, a.y - v), xy(a), age > 19 ? RGB(31, 13, 3) : RGB(31, 30, 19), z);
        } else {
            int u = wave(spin, r), v = wave(spin + 256, r);
            int l = (i & 1) ? RGB(5, 10, 12) : RGB(16, 20, 21);
            if (sn(spin * 2) > 1150)
                l = RGB(30, 26, 17);
            Point b = pt(a.x - u, a.y - v), c = pt(a.x + u, a.y + v);
            poly(b, c, pt(a.x + v, a.y - u), pt(a.x + v / 2 - u, a.y - v - u / 2), l, 0);
            place(z);
            if (r > 2)
                stroke(b, c, RGB(29, 30, 28), z - 1);
        }
    }
    if (flash < 8) {
        Screen a = view(vec(impact_x, impact_y, impact_z));
        a.z -= 14;
        decal(burst, a, 110 - flash * 8, 110 - flash * 8, 0);
    }
}
static void pier(int x, int z, int broken) {
    Screen base = view(vec(x, 0, z));
    if (base.z < 72 || base.z > 1020 || base.x + radius(base.z, 82) < 0 ||
        base.x - radius(base.z, 82) > 320)
        return;
    int axis = mul(distance, cs(tilt));
    int dx = target.x + mul(sn(yaw0), axis) - x;
    int dz = target.z - mul(cs(yaw0), axis) - z;
    int dir = dx < 0 ? -1 : 1;
    int front = dz < 0 ? -1 : 1;
    int l = x - 30, r = x + 30, b = z - 30, f = z + 30;
    int p = z + 30 * front, q = x + 30 * dir;
    Image tile = broken ? chipped : marble;
    for (int i = 0; i < 2; i++) {
        int y = i ? 0 : 302, bot = i ? -302 : 0;
        // Reflections dim into the tiled floor, behind every ground contact.
        int shade = i ? RGB(10, 12, 13) : RGB(14, 15, 15), bias = i ? 400 : 0;
        if (i && base.y >= 219)
            break;
        if (ab(dz) > 30) {
            face(tile, vec(l, y, p), vec(r, y, p), vec(r, bot, p), vec(l, bot, p), bias, shade);
        }
        if (ab(dx) > 30) {
            face(tile, vec(q, y, b), vec(q, y, f), vec(q, bot, f), vec(q, bot, b), bias,
                 i ? RGB(8, 10, 11) : RGB(11, 13, 14));
        }
    }
}
static void hall(int t) {
    ground();
    page = 1;
    pan = (96 + mul(-yaw0, 5500) + (scroll >> 2)) & 511;
    lift = clamp(14 + tilt, 0, 22);
    // Leave the dolly aisle open on the camera side of the fight.
    for (int i = -3; i <= 3; i++) {
        int x = i * 224 - (scroll % 224);
        pier(x, 240, (x < pillar_x || volley) && chapter != 0);
        if ((i & 1) && ab(cs(yaw0)) > 1450) {
            face(signage, vec(x + 35, 211, 229), vec(x + 189, 211, 229), vec(x + 189, 155, 229),
                 vec(x + 35, 155, 229), 0, 0);
        } else {
            flare(dial, vec(x, 222, 206), 53, -3);
        }
        if (chapter == 2 && x > 40)
            pier(x, -240, 0);
    }
    if (chapter == 2 || chapter == 5) {
        for (int j = -1; j <= 1; j++) {
            pier(674, j * 212, volley > 0);
        }
        face(signage, vec(637, 224, 102), vec(637, 224, -102), vec(637, 146, -102), vec(637, 146, 102),
             0, 0);
    }
    if (flash < 5)
        exposure = (5 - flash) * 10;
    if (chapter == 3 && t > 413)
        exposure += (t - 413) * 2;
}

// A segment is a tapered VDP1 strip around an articulated 3-D bone.
// The orthogonal of its projected axis gives the two edge directions.
static Screen edge(Screen a, int x, int y) {
    return screen(a.x + x, a.y + y, a.z);
}
static void strip(Screen a, Screen b, int w, int h, Image mat, int color, int bias) {
    if (min(a.z, b.z) < 14)
        return;
    int u = b.y - a.y, v = a.x - b.x;
    int n = max(ab(u), ab(v)) + ((min(ab(u), ab(v)) * 3) >> 3);
    if (n < 1) {
        u = 1;
        n = 1;
    }
    int scale = inv[min(2047, n)] >> 6;
    u *= scale;
    v *= scale;
    int r = max(1, radius(a.z, w)), q = max(1, radius(b.z, h));
    int x = mul(u, r), y = mul(v, r), dx = mul(u, q), dy = mul(v, q);
    Screen A = edge(a, x, y), B = edge(a, -x, -y), C = edge(b, -dx, -dy), D = edge(b, dx, dy);
    if (mat.w)
        texture(mat, A, B, C, D, bias, color);
    else
        patch(A, B, C, D, color, bias);
}
#define SOLID ((Image){0})
static void piece(Screen a, Screen b, int w, int q, int col, int bias) {
    strip(a, b, w, q, SOLID, col, bias);
}
static void joint(Screen a, int size, int c, int bias) {
    if (a.z < 17)
        return;
    int r = max(1, radius(a.z, size));
    if (a.x + r < 0 || a.x - r > 320 || a.y + r < 10 || a.y - r > 214)
        return;
    int h = r * 3 >> 2;
    patch(edge(a, -r, -h), edge(a, h, -r), edge(a, r, h), edge(a, -h, r), c, bias);
    beam(edge(a, -r, -h), edge(a, h, -r), RGB(23, 23, 22), bias - 1);
}
static Screen mirror(Vec a) {
    a.y = -a.y;
    Screen p = view(a);
    p.z += 4;
    return p;
}
static void reflection(Vec a, Vec b, int width) {
    Screen s = mirror(a), e = mirror(b);
    if (min(s.y, e.y) < 234)
        piece(s, e, width, width - 2, RGB(3, 6, 9), 343);
}
typedef struct {
    Vec origin;
    int dir, co, si;
} Rig;
static Vec link(Rig r, int x, int y, int z) {
    Vec a = roll(vec(x, y, z), r.co, r.si);
    a.x *= r.dir;
    return add(r.origin, a);
}
static void scarf(Rig rig, int t) {
    Vec root = link(rig, 0, 47, 0);
    Screen last0 = view(add(root, vec(0, 7, 0))), last1 = view(add(root, vec(0, -8, 0)));
    for (int j = 1; j <= 11; j++) {
        int x = -9 * j;
        int y = wave(13 * t - j * 82, 4 + j) - j + mul(j * 4, -rig.si), z = wave(9 * t - j * 73, 9);
        Vec p = add(root, vec(x, y, z));
        Screen a = view(add(p, vec(0, 8 - (j >> 1), 0))), b = view(add(p, vec(0, -9 + (j >> 1), 0)));
        int c = RGB(24 + wave(13 * t - j * 82, 6), 4 + wave(12 * t - j * 82, 2), 2);
        patch(last0, a, b, last1, c, 4);
        beam(last0, a, RGB(31, 18, 6), 3);
        last0 = a;
        last1 = b;
    }
}

static void pistol(Vec wrist, int dir, int enemy, int slope, int fire, int offset) {
    int length = enemy ? 42 : 22;
    Vec mid0 = add(wrist, vec(0, 7, 0)), end = add(mid0, vec(length * dir, slope, offset));
    Vec rear = add(mid0, vec(-8 * dir, -1, -offset / 4));
    Screen a = view(rear), b = view(end);
    piece(view(wrist), view(add(wrist, vec(-3 * dir, -9, 0))), 4, 3, RGB(5, 6, 9), -3);
    if (enemy)
        piece(view(add(rear, vec(-28 * dir, -3, -offset))), b, 6, 4, RGB(9, 10, 12), 0);
    piece(a, b, 5, 4, RGB(2, 3, 5), -4);
    if (enemy)
        piece(edge(a, 0, -2), edge(b, 0, -2), 3, 2, RGB(6, 7, 8), -5);
    else
        strip(a, b, 5, 5, slide, 0, -6);
    if (fire && flash < 32) {
        int d = flash;
        Vec brass0 = add(mid0, vec(-d, ((19 - d) * d) >> 2, d));
        Screen j = view(brass0);
        Screen k = view(add(brass0, vec(wave(67 * d, 7), wave(67 * d + 256, 7), 0)));
        piece(j, k, 2, 2, RGB(29, 17, 5), -6);
        beam(j, k, RGB(31, 29, 17), -7);
    }
    if (!fire)
        return;
    if (flash < 6) {
        int size = 68 - flash * 8;
        if (flash < 3) {
            Vec hit = vec(impact_x, impact_y, impact_z);

            Screen c = view(hit);
            beam(b, c, RGB(31, 29, 16), -11);
            beam(edge(b, 0, 1), edge(c, 0, 1), RGB(31, 15, 3), -11);
        }
        b.z -= 12;
        decal(burst, b, size, size, 0);
        Screen d = mirror(end);
        decal(burst, d, size >> 1, size >> 2, 0);
    } else if (flash < 23) {
        int age = flash - 6;
        Vec p = add(end, vec(age * dir, age * 2, 0));
        decal(cloudlet, view(p), 14 + age, 14 + age, HALF);
    }
}
enum { RUN, DIVE, SLIDE, WATCH, FALL };
static void fighter(int x, int y, int z, int kind, int phase, int twist, int range, int trigger) {
    int enemy = kind >= WATCH, dir = enemy ? -1 : 1;
    int offset = wave(phase, 3);
    Rig rig = {vec(x, y, z), dir, cs(twist), sn(twist)};
    Image suit = enemy ? bonewhite : denim;
    int shade = flash < 4 ? RGB(20, 19, 17) : 0;
    int c = enemy ? RGB(10, 11, 12) : RGB(3, 5, 10);
    int steel = enemy ? RGB(22, 23, 23) : RGB(4, 10, 19);
    int p = enemy ? RGB(22, 2, 2) : RGB(31, 13, 3);
    Vec hip = rig.origin, neck = link(rig, 6, 46, 0), head = link(rig, 9, 61, 0);
    Screen a = view(hip), b = view(neck), h = view(head);
    if (a.z < 22 || a.z > 1100)
        return;
    // Plane contacts and simplified mirrored body, drawn before the cast.
    Screen foot = view(vec(x, 1, z));
    if (foot.z > 22 && foot.y < 219) {
        int w = kind == SLIDE ? 73 : 46;
        panel(vec(x - w, 1, z), vec(x - 8, 1, z - 22), vec(x + w, 1, z), vec(x + 8, 1, z + 24),
              RGB(2, 5, 7), 266);
        reflection(hip, neck, 17);
    }
    if (!enemy)
        scarf(rig, phase >> 3);
    piece(b, h, 9, 9, c, 0);
    piece(b, a, 19, 12, c, 0);
    strip(b, a, 23, 16, enemy ? armor : jacket, shade, -4);
    joint(a, 12, c, 0);
    for (int s = -1; s <= 1; s += 2) {
        int front = s < 0, cycle = phase + (front ? 0 : 512);
        int reach = wave(cycle + 256, 39);
        int bend = max(0, -wave(cycle, 33));
        int fy = -61 + (ab(reach) * 5 >> 4) + bend;
        int kx = reach / 2 + 10 + (bend * 5 >> 3), ky = fy / 2 + ((reach * (11 + bend / 2)) >> 6);
        int fx = reach;
        if (enemy) {
            fx = s * 25;
            fy = -56;
            kx = fx / 2 + 12;
            ky = -27;
        }
        if (kind == SLIDE) {
            fx = front ? 63 : 34;
            fy = -14;
            kx = front ? 29 : 19;
            ky = front ? 1 : 14;
        }
        if (kind == DIVE) {
            fx = mix(fx, s * 23 + offset, range);
            fy = mix(fy, -55 + 7 * s, range);
            kx = mix(kx, 10 + s * 20, range);
            ky = mix(ky, -27 + 4 * s, range);
        }
        // Heels are constrained to the deck throughout the landing.
        Vec leg = link(rig, 0, -1, 9 * s), knee = link(rig, kx, ky, s * 11);
        Vec heel = link(rig, fx, fy, s * 13);
        heel.y = max(8, heel.y);
        knee.y = max(9, knee.y);
        Vec toe = add(heel, vec(15 * dir, -1, 0));
        if (kind == DIVE)
            toe = add(heel, vec(15 - mul(25, range), -2, 0));
        Screen l = view(leg), k = view(knee), f = view(heel), e = view(toe);
        if (foot.y < 219) {
            reflection(leg, knee, 9);
            reflection(knee, heel, 8);
            reflection(heel, toe, 6);
        }
        strip(l, k, 12, 8, suit, shade, 1);
        strip(k, f, 9, 6, suit, shade, 0);
        joint(k, 8, c, -3);
        joint(f, 6, c, -2);
        piece(edge(f, 0, 2), edge(e, 0, 2), 7, 5, RGB(2, 2, 4), -3);
        if (enemy)
            piece(f, e, 5, 3, steel, -4);
        else
            strip(view(add(heel, vec(-5, 0, 0))), e, 8, 7, boot, 0, -5);
        // Elbows and gun axes move independently of the torso in flight.
        int active = trigger && (enemy ? front : front == (volley & 1));
        int kick = active ? max(0, 11 - flash) : 0;
        int swing = enemy ? 0 : wave(cycle, 6);
        Vec shoulder = link(rig, 5, 37, s * 19);
        int lift0 = enemy ? -5 : front ? -6 : 10;
        if (kind == SLIDE)
            lift0 = 10;
        if (kind == DIVE)
            lift0 += mul(s * 18, range);
        if (kind == RUN && !enemy)
            lift0 += wave(5 * local + s * 91, 8);
        int side = enemy ? -s * 14 : s * 9;
        Vec elbow = add(shoulder, vec(dir * (23 - kick + offset), -14 + lift0 / 2 + swing, side >> 1));
        Vec hand = add(shoulder, vec(dir * (51 - kick), lift0 + kick + swing, side));
        if (kind == FALL) {
            elbow = link(rig, 14, 64, 30 * s);
            hand = link(rig, 6, 86, 39 * s);
        }
        Screen u = view(shoulder), v = view(elbow), w = view(hand);
        strip(u, v, 9, 7, suit, shade, -2);
        strip(v, w, 8, 5, suit, shade, -2);
        joint(u, 9, steel, -5);
        joint(v, 6, c, -4);
        joint(w, 6, c, -4);
        beam(edge(u, -3, -1), edge(u, 4, -1), p, -7);
        if (!enemy || front)
            pistol(hand, dir, enemy, (kick >> 1) + swing / 2, active, enemy ? 1 : side);
    }
    joint(b, 10, enemy ? c : RGB(26, 4, 2), -8);
    // Select the correct plate for the view and rotate it with the spine.
    int turn = sn(yaw0) * dir;
    Image cap = enemy ? sentry : visor;
    if (turn < -2950)
        cap = enemy ? sentryback : visorback;
    else if (turn < 2700)
        cap = enemy ? sentryside : visorside;
    int size = enemy ? 14 : 15;
    int side = cs(yaw0) * dir < 0 ? -size : size;
    int chin = kind == DIVE ? twist / 4 : twist;
    Vec dx = vec(mul(side, cs(chin)), mul(side * dir, sn(chin)), 0);
    Vec dy = vec(-mul(size * dir, sn(chin)), mul(size, cs(chin)), 0);
    int rad = radius(h.z, size);
    if (h.z > 25 && rad > 0) {
        int u = radius(h.z, dx.x), v = radius(h.z, -dx.y);
        int g = radius(h.z, dy.x), j = radius(h.z, -dy.y);
        texture(cap, edge(h, g - u, j - v), edge(h, g + u, j + v), edge(h, -g + u, -j + v),
                edge(h, -g - u, -j - v), -9, shade);
    }
}

static void port(int t, int final) {
    page = 0;
    pan = final ? 160 - t / 3 : 24 + t / 3;
    lift = 16;
    for (int i = 0; i < 18; i++) {
        int x = (827 + i * 75 - t / 3 - pan) % 480 - 80, y = 61 + wave(t + i * 477, 27);
        int h = wave(i * 294 + t * 12, 3);
        stroke(pt(x - 4, y + h), pt(x, y), RGB(3, 6, 7), 330);
        stroke(pt(x, y), pt(x + 4, y + h), RGB(3, 6, 8), 330);
    }
    for (int i = 0; i < N; i++) {
        int x = (cloud[i].x + 160 + t / 4) & 511, y = 138 + (ab(cloud[i].z + i) % 44);
        if (x > 317 || ((i * 33 + t) & 63) > 7)
            continue;
        stroke(pt(x, y), pt(x + 3, y), RGB(31, 26, 14), 365);
    }
    int x = final ? 3 * t - 720 : t * 2 - 378;
    if (final)
        card(train, x + 287, 125, 304, 28, 240, 0);
    card(train, x, 125, 304, 28, 240, 0);
    card(burst, x + (final ? 564 : 277), 129, 29, 24, 230, 0);
    for (int i = 0; i < 7; i++) {
        int u = i * 64 - (pan * 2 % 64);
        rect(u, 178, u + 3, 219, RGB(1, 2, 4), 16);
    }
    rect(0, 177, 319, 180, RGB(1, 2, 4), 15);
    rect(0, 184, 319, 185, RGB(2, 4, 6), 15);
    if (!final) {
        caption(logo, 51, fade(t - 32, 285, 37));
    } else {
        if (t < 105) {
            rect(105, 186, 215, 205, RGB(1, 3, 5), 2);
            caption(message1, 189, fade(t, 105, 14));
        }
        if (t >= 145)
            caption(logo, 51, fade(t - 145, 320, 36));
    }
}

// A tumbling brass shell crosses the focus plane, with a true rotating
// circular end cap. Its depth and foreshortening are independent.
static void brass(int t) {
    page = 3;
    lift = 13 + wave(t, 9);
    pan = (t * 2) & 511;
    if (flash < 16) {
        motion = 1;
        exposure = 34 - 2 * flash;
    }
    int depth = 264 + wave(t * 2 + 302, 108);
    focus(0, 102, 0, depth, 0, 0, 0, 224);
    impact_x = 0;
    impact_y = 108;
    impact_z = 80;
    fragments(t);
    int angle = t * 4, spin = t * 3;
    int x = wave(t * 2, 42), y = 112 + wave(t * 2 - 97, 32);
    Vec center = vec(x, y, 0);
    Vec axis = roll(vec(wave(angle + 256, 67), 0, wave(angle, 67)), cs(spin), sn(spin));
    Vec radial = roll(vec(0, 20, 0), cs(spin), sn(spin));
    Vec across = roll(vec(-wave(angle, 20), 0, wave(angle + 256, 20)), cs(spin), sn(spin));
    Vec a = sub(center, axis), b = add(center, axis);
    face(casing, add(a, radial), add(b, radial), sub(b, radial), sub(a, radial), 0, 0);
    int base = axis.z > 0;
    Vec q = base ? a : b;
    face(primer, sub(add(q, radial), across), add(add(q, radial), across), add(sub(q, radial), across),
         sub(sub(q, radial), across), -3, base ? 0 : RGB(4, 5, 6));
    for (int i = 0; i < 8; i++) {
        int u = (t * 6 + i * 471) % 740 - 170, v = 38 + i * 23;
        if (i % 3 == 0)
            stroke(pt(u - 90, v + 4), pt(u, v), RGB(31, 25, 13), 514);
    }
    if ((angle & 255) < 24)
        flare(burst, add(q, radial), 39, -8);
}

void scene(int time) {
    local = time % CUT;
    chapter = time / CUT;
    int t = local;
    floor_on = 0;
    flash = 63;
    volley = 0;
    for (int i = 0; i <= t; i++)
        if (shots[time - t + i]) {
            volley = shots[time - t + i];
            flash = t - i;
        }
    if (chapter == 7 || (chapter == 0 && t < 334)) {
        port(t, chapter == 7);
        return;
    }
    if (chapter == 4) {
        brass(t);
        return;
    }
    int phase = time * 21, hip = 69 + wave(phase * 2, 2), tilt0 = 0, kind = RUN, air = 0;
    scroll = t * 4;
    switch (chapter) {
    case 0:
        focus(7, 27, 0, 104 + (t - 334) / 3, -32 + (t - 334) / 2, -11, 0, 235);
        break;
    case 1:
        focus(22, 85, 0, 207 + wave(2 * t + 135, 41), -63 + t / 3, -22 + wave(t * 3, 20), 0, 207);
        tilt0 = -21;
        break;
    case 2:
        scroll = 0;
        focus(140, 83, 0, 311 + wave(2 * t, 40), -192 - wave(2 * t, 40), wave(t * 3, 22), 0, 247);
        phase = t * 2;
        hip = 66;
        break;
    case 3:
        scroll = t;
        phase = 900 + t * 3;
        kind = DIVE;
        air = mul(ease(t, 120), ease(480 - t, 90));
        hip = 69 + mul(62 + wave(t * 2 - 175, 15), air);
        tilt0 = -mul(197 + wave(2 * t, 24), air);
        focus(29, hip + 14, 0, 231 + wave(t * 2 + 200, 39), -146 + t * 2 / 3,
              -5 + wave(t * 2 - 224, 43), 0, 215);
        break;
    case 5:
        scroll = 0;
        focus(154, 65, 0, 375 + wave(2 * t + 201, 37), -117 + t * 2 / 5, -17 + wave(t * 2, 13), 0, 230);
        kind = SLIDE;
        tilt0 = 31;
        hip = 21;
        phase = t * 3;
        break;
    case 6:
        focus(18, 77 + mul(53, mul(ease(t, 98), ease(295 - t, 92))), 0, 266 - t / 5, 133 - t / 2,
              -16 + wave(t * 2, 17), 0, 197);
        air = mul(ease(t, 98), ease(295 - t, 92));
        hip += mul(83, air);
        tilt0 = -mul(1024, ease(t - 18, 252));
        phase = t * 13;
        break;
    }
    pillar_x = 224 - scroll % 224;
    pillar_z = 240;
    impact_x = pillar_x - 20;
    impact_z = pillar_z - 41;
    impact_y = 107;
    if (chapter == 3) {
        impact_x = 124;
        impact_z = 39;
        impact_y = 135;
    }
    if (chapter == 2 || chapter == 5) {
        impact_x = 260;
        impact_z = volley & 1 ? 48 : -49;
    }
    hall(t);
    int return_fire = (chapter == 2 || chapter == 5) && !(volley & 1);
    if (return_fire) {
        impact_x = 16;
        impact_z = volley & 2 ? 64 : -54;
        impact_y = 79;
    }
    fighter(0, hip, 0, kind, phase, tilt0, air, !return_fire);
    if (chapter == 2 || chapter == 5) {
        for (int s = -1; s <= 1; s += 2) {
            int j = chapter == 5 ? ease(t - (s > 0 ? 190 : 326), 96) : 0;
            int x = 283 + s * 32 + mul(j, 44), y = 66 + wave(5 * t + s * 90, 4) - mul(j, 46);
            fighter(x, y, 70 * s, j ? FALL : WATCH, t * 3, 6 - mul(j, 243), 0,
                    return_fire && s == ((volley & 2) ? 1 : -1));
        }
    }
    fragments(t);
    if (chapter == 0)
        caption(message0, 173, fade(t - 341, 132, 20));
}
