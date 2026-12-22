#pragma once
// Axis-aligned pillar centered at (x,-h/2,z) in world space, with
// half-width R. The segment and prism are separated iff one of the three
// box normals or its cross product with the ray direction separates them.
// Doubled midpoint coordinates avoid rounding at odd heights.
enum { R = 13 };
typedef struct {
    int x, h, z;
} Pillar;
static inline int occludes(Vec a, Vec b, const Pillar *p) {
    int x = a.x + b.x - 2 * p->x, z = a.z + b.z - 2 * p->z;
    int dx = b.x - a.x, dz = b.z - a.z;
    int ax = ab(dx), az = ab(dz);
    if (ab(x) > 2 * R + ax || ab(z) > 2 * R + az)
        return 0;
    if (ab(x * dz - z * dx) > 2 * R * (ax + az))
        return 0;
    int y = a.y + b.y + p->h, dy = b.y - a.y, ay = ab(dy);
    if (ab(y) > p->h + ay)
        return 0;
    if (ab(y * dx - x * dy) > p->h * ax + 2 * R * ay)
        return 0;
    return ab(y * dz - z * dy) <= p->h * az + 2 * R * ay;
}
