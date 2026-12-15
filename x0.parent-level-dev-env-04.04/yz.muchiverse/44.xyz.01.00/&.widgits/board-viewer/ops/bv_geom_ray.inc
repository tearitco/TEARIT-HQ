/* bv_geom_ray.inc (2026-12-13): PURE ray tests for the true-geometry primitives of geom3d.txt (BOOK 16.game ENGINE-GEOMETRY-LAYER-SCOPE...). Text-included (pure, 2+ consumers: the 3D renderer and the test op), no state, no allocation.
 * World frame = the GPU header's: X = column, Y = height (levels), Z = row. A ray is o + t*d (d need not be unit; t is in units of d).
 * One rule for every shape (Godot is inconsistent here: its cylinder and AABB tests hit from inside, its convex and sphere tests miss): a ray that starts INSIDE a solid hits at t = 0 with inside = 1 and a zero normal.
 * Method (own code; algorithms checked against Godot's geometry_3d.h and aabb.cpp, MIT, read 2026-12-13): box and prism = Cyrus-Beck clip against half-planes (a box is a 4-corner prism); upright cylinder = xz quadratic intersected with the y slab;
 * capsule = finite cylinder body + two sphere caps (Godot has no direct capsule-ray test). Parallel test: |n.d| < BG_EPS. */
#ifndef BV_GEOM_RAY_INC
#define BV_GEOM_RAY_INC
#include <math.h>
#define BG_EPS 1e-12
#define BG_MAXV 32
typedef struct { int hit, inside; double t, n[3]; } BgHit;
static void bg_clear(BgHit *h) { h->hit = 0; h->inside = 0; h->t = 0; h->n[0] = h->n[1] = h->n[2] = 0; }
/* convex prism: polygon (px[i], pz[i]) in the XZ plane, solid between heights y0 and y1 */
static int bg_prism(const double o[3], const double d[3], int n, const double *px, const double *pz, double y0, double y1, BgHit *h) {
    bg_clear(h); if (n < 3 || n > BG_MAXV) return 0;
    double area = 0; for (int i = 0; i < n; i++) { int j = (i + 1) % n; area += px[i] * pz[j] - px[j] * pz[i]; }
    double sgn = area >= 0 ? 1.0 : -1.0, tmin = -1e300, tmax = 1e300, nin[3] = { 0, 0, 0 };
    for (int i = -2; i < n; i++) {
        double nx, ny = 0, nz, qx, qy = 0, qz;
        if (i == -2) { nx = 0; ny = -1; nz = 0; qx = o[0]; qy = y0; qz = o[2]; }
        else if (i == -1) { nx = 0; ny = 1; nz = 0; qx = o[0]; qy = y1; qz = o[2]; }
        else { int j = (i + 1) % n; double ex = px[j] - px[i], ez = pz[j] - pz[i]; nx = sgn * ez; nz = -sgn * ex; double l = sqrt(nx * nx + nz * nz); if (l == 0) continue; nx /= l; nz /= l; qx = px[i]; qz = pz[i]; }
        double den = nx * d[0] + ny * d[1] + nz * d[2], dist = nx * (o[0] - qx) + ny * (o[1] - qy) + nz * (o[2] - qz); /* dist > 0: origin outside this plane */
        if (fabs(den) < BG_EPS) { if (dist > 0) return 0; continue; }
        double t = -dist / den;
        if (den < 0) { if (t > tmin) { tmin = t; nin[0] = nx; nin[1] = ny; nin[2] = nz; } } else if (t < tmax) tmax = t;
        if (tmin > tmax) return 0;
    }
    if (tmax < 0) return 0;
    h->hit = 1;
    if (tmin < 0) { h->inside = 1; h->t = 0; return 1; }
    h->t = tmin; h->n[0] = nin[0]; h->n[1] = nin[1]; h->n[2] = nin[2]; return 1;
}
/* box turned yaw degrees about the vertical axis through (cx, cz), half sizes hx (local x) and hz (local z); same turn as geom_op (lx = dx*c + dz*s) */
static int bg_box(const double o[3], const double d[3], double cx, double cz, double hx, double hz, double yaw_deg, double y0, double y1, BgHit *h) {
    double c = cos(yaw_deg * 3.14159265358979323846 / 180.0), s = sin(yaw_deg * 3.14159265358979323846 / 180.0), px[4], pz[4];
    static const int sx[4] = { -1, 1, 1, -1 }, sz[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) { double lx = sx[i] * hx, lz = sz[i] * hz; px[i] = cx + lx * c - lz * s; pz[i] = cz + lx * s + lz * c; }
    return bg_prism(o, d, 4, px, pz, y0, y1, h);
}
/* upright cylinder: axis through (cx, cz), radius r, solid between y0 and y1 */
static int bg_cyl(const double o[3], const double d[3], double cx, double cz, double r, double y0, double y1, BgHit *h) {
    bg_clear(h); double ox = o[0] - cx, oz = o[2] - cz, a = d[0] * d[0] + d[2] * d[2], b = 2 * (ox * d[0] + oz * d[2]), cc = ox * ox + oz * oz - r * r, t0 = -1e300, t1 = 1e300;
    if (a < BG_EPS) { if (cc > 0) return 0; } else { double disc = b * b - 4 * a * cc; if (disc < 0) return 0; double q = sqrt(disc); t0 = (-b - q) / (2 * a); t1 = (-b + q) / (2 * a); }
    double u0 = -1e300, u1 = 1e300; int cap = 0;
    if (fabs(d[1]) < BG_EPS) { if (o[1] < y0 || o[1] > y1) return 0; } else { double ta = (y0 - o[1]) / d[1], tb = (y1 - o[1]) / d[1]; if (ta > tb) { double x = ta; ta = tb; tb = x; } u0 = ta; u1 = tb; }
    double tin = t0 > u0 ? t0 : u0, tout = t1 < u1 ? t1 : u1; if (u0 > t0) cap = 1;
    if (tin > tout || tout < 0) return 0;
    h->hit = 1; if (tin < 0) { h->inside = 1; h->t = 0; return 1; }
    h->t = tin;
    if (cap) h->n[1] = d[1] > 0 ? -1 : 1; else { double px = ox + tin * d[0], pz = oz + tin * d[2], l = sqrt(px * px + pz * pz); if (l > 0) { h->n[0] = px / l; h->n[2] = pz / l; } }
    return 1;
}
static int bg_sphere(const double o[3], const double d[3], const double c[3], double r, double *t) { /* smallest t >= 0 of the entry, 0 if o inside is NOT handled here */
    double m[3] = { o[0] - c[0], o[1] - c[1], o[2] - c[2] }, a = d[0] * d[0] + d[1] * d[1] + d[2] * d[2], b = m[0] * d[0] + m[1] * d[1] + m[2] * d[2], cc = m[0] * m[0] + m[1] * m[1] + m[2] * m[2] - r * r;
    if (a < BG_EPS) return 0;
    double disc = b * b - a * cc;
    if (disc < 0) return 0;
    double ts = (-b - sqrt(disc)) / a;
    if (ts < 0) return 0;
    *t = ts;
    return 1;
}
/* capsule: all points within r of the segment a-b (round rail / pipe) */
static int bg_capsule(const double o[3], const double d[3], const double a[3], const double b[3], double r, BgHit *h) {
    bg_clear(h); double u[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, L2 = u[0] * u[0] + u[1] * u[1] + u[2] * u[2], L = sqrt(L2);
    double w[3] = { o[0] - a[0], o[1] - a[1], o[2] - a[2] }, s = L2 > 0 ? (w[0] * u[0] + w[1] * u[1] + w[2] * u[2]) / L2 : 0; if (s < 0) s = 0; if (s > 1) s = 1;
    double q[3] = { w[0] - s * u[0], w[1] - s * u[1], w[2] - s * u[2] };
    if (q[0] * q[0] + q[1] * q[1] + q[2] * q[2] <= r * r) { h->hit = 1; h->inside = 1; return 1; }
    double best = 1e300, bn[3] = { 0, 0, 0 };
    if (L > 0) { /* cylinder body: infinite cylinder about the axis, kept only where the foot point lies between the ends */
        double ax[3] = { u[0] / L, u[1] / L, u[2] / L }, dp = d[0] * ax[0] + d[1] * ax[1] + d[2] * ax[2], wp = w[0] * ax[0] + w[1] * ax[1] + w[2] * ax[2];
        double dd[3] = { d[0] - dp * ax[0], d[1] - dp * ax[1], d[2] - dp * ax[2] }, ww[3] = { w[0] - wp * ax[0], w[1] - wp * ax[1], w[2] - wp * ax[2] };
        double A = dd[0] * dd[0] + dd[1] * dd[1] + dd[2] * dd[2], B = 2 * (dd[0] * ww[0] + dd[1] * ww[1] + dd[2] * ww[2]), C = ww[0] * ww[0] + ww[1] * ww[1] + ww[2] * ww[2] - r * r;
        if (A > BG_EPS) { double disc = B * B - 4 * A * C; if (disc >= 0) { double t = (-B - sqrt(disc)) / (2 * A); if (t >= 0) { double along = wp + t * dp; if (along >= 0 && along <= L) { best = t; double p[3] = { w[0] + t * d[0] - along * ax[0], w[1] + t * d[1] - along * ax[1], w[2] + t * d[2] - along * ax[2] }; double l = sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]); if (l > 0) { bn[0] = p[0] / l; bn[1] = p[1] / l; bn[2] = p[2] / l; } } } } }
    }
    for (int e = 0; e < 2; e++) { const double *c = e ? b : a; double t; if (bg_sphere(o, d, c, r, &t) && t < best) { best = t; double p[3] = { o[0] + t * d[0] - c[0], o[1] + t * d[1] - c[1], o[2] + t * d[2] - c[2] }; bn[0] = p[0] / r; bn[1] = p[1] / r; bn[2] = p[2] / r; } }
    if (best > 1e299) return 0;
    h->hit = 1; h->t = best; h->n[0] = bn[0]; h->n[1] = bn[1]; h->n[2] = bn[2]; return 1;
}
#endif
