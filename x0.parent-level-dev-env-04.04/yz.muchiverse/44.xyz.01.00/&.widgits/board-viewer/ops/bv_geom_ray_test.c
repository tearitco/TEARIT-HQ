/* bv_geom_ray_test (2026-12-13): checks bv_geom_ray.inc.
 *   bv_geom_ray_test ray box   cx cz hx hz yaw y0 y1 -- ox oy oz dx dy dz     prints HIT t=.. inside=.. n=x,y,z  or  MISS
 *   bv_geom_ray_test ray prism y0 y1 x1 z1 x2 z2 ... -- ox oy oz dx dy dz
 *   bv_geom_ray_test ray cyl   cx cz r y0 y1 -- ...      bv_geom_ray_test ray cap ax ay az bx by bz r -- ...
 *   bv_geom_ray_test oracle                                                   20000 seeded rays per shape, first entry found by SAMPLING points with an independent membership test (even-odd polygon, distances), never by the clip maths
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o bv_geom_ray_test bv_geom_ray_test.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bv_geom_ray.inc"
static int run_ray(int argc, char **argv) {
    int dd = -1; for (int i = 0; i < argc; i++) if (!strcmp(argv[i], "--")) dd = i; if (dd < 0 || argc - dd - 1 != 6) return 2;
    double o[3], d[3], v[64]; for (int i = 0; i < 3; i++) { o[i] = atof(argv[dd + 1 + i]); d[i] = atof(argv[dd + 4 + i]); }
    int nv = dd - 1; if (nv > 64) return 2; for (int i = 0; i < nv; i++) v[i] = atof(argv[1 + i]); BgHit h; const char *k = argv[0];
    if (!strcmp(k, "box") && nv == 7) bg_box(o, d, v[0], v[1], v[2], v[3], v[4], v[5], v[6], &h);
    else if (!strcmp(k, "cyl") && nv == 5) bg_cyl(o, d, v[0], v[1], v[2], v[3], v[4], &h);
    else if (!strcmp(k, "cap") && nv == 7) { double a[3] = { v[0], v[1], v[2] }, b[3] = { v[3], v[4], v[5] }; bg_capsule(o, d, a, b, v[6], &h); }
    else if (!strcmp(k, "prism") && nv >= 8 && nv % 2 == 0) { double px[BG_MAXV], pz[BG_MAXV]; int n = (nv - 2) / 2; if (n > BG_MAXV) return 2; for (int i = 0; i < n; i++) { px[i] = v[2 + 2 * i]; pz[i] = v[3 + 2 * i]; } bg_prism(o, d, n, px, pz, v[0], v[1], &h); }
    else return 2;
    if (!h.hit) printf("MISS\n"); else printf("HIT t=%.6f inside=%d n=%.3f,%.3f,%.3f\n", h.t, h.inside, h.n[0] + 0.0, h.n[1] + 0.0, h.n[2] + 0.0);
    return 0;
}
/* ---- oracle: membership by independent code ---- */
typedef struct { int kind; double v[16]; int n; double px[8], pz[8]; } Shape;
static int inside_pt(const Shape *s, double x, double y, double z) {
    if (s->kind == 0) { double c = cos(s->v[4] * M_PI / 180), sn = sin(s->v[4] * M_PI / 180), dx = x - s->v[0], dz = z - s->v[1], lx = dx * c + dz * sn, lz = -dx * sn + dz * c; return fabs(lx) <= s->v[2] && fabs(lz) <= s->v[3] && y >= s->v[5] && y <= s->v[6]; }
    if (s->kind == 1) { double dx = x - s->v[0], dz = z - s->v[1]; return dx * dx + dz * dz <= s->v[2] * s->v[2] && y >= s->v[3] && y <= s->v[4]; }
    if (s->kind == 2) { double ax = s->v[0], ay = s->v[1], az = s->v[2], ux = s->v[3] - ax, uy = s->v[4] - ay, uz = s->v[5] - az, l2 = ux * ux + uy * uy + uz * uz, t = ((x - ax) * ux + (y - ay) * uy + (z - az) * uz) / l2; if (t < 0) t = 0; if (t > 1) t = 1; double qx = ax + t * ux - x, qy = ay + t * uy - y, qz = az + t * uz - z; return qx * qx + qy * qy + qz * qz <= s->v[6] * s->v[6]; }
    if (y < s->v[0] || y > s->v[1]) return 0;
    int in = 0; for (int i = 0, j = s->n - 1; i < s->n; j = i++) if ((s->pz[i] > z) != (s->pz[j] > z) && x < (s->pz[j] == s->pz[i] ? 0 : (s->px[j] - s->px[i]) * (z - s->pz[i]) / (s->pz[j] - s->pz[i]) + s->px[i])) in = !in; return in;
}
static unsigned long long rs = 88172645463325252ULL;
static double rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (double)(rs >> 11) / 9007199254740992.0; }
static int oracle(const char *name, const Shape *s) {
    const double STEP = 0.002; long rays = 0, hits = 0, bad = 0, graze = 0, inside_n = 0;
    for (int r = 0; r < 20000; r++) {
        double o[3] = { -6 + 24 * rnd(), -2 + 12 * rnd(), -6 + 24 * rnd() }, tg[3] = { 2 + 10 * rnd(), 0 + 8 * rnd(), 2 + 10 * rnd() }, d[3] = { tg[0] - o[0], tg[1] - o[1], tg[2] - o[2] }, l = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (l < 1e-6) continue;
        for (int i = 0; i < 3; i++) d[i] /= l;
        rays++;
        BgHit h; if (s->kind == 0) bg_box(o, d, s->v[0], s->v[1], s->v[2], s->v[3], s->v[4], s->v[5], s->v[6], &h); else if (s->kind == 1) bg_cyl(o, d, s->v[0], s->v[1], s->v[2], s->v[3], s->v[4], &h);
        else if (s->kind == 2) { double a[3] = { s->v[0], s->v[1], s->v[2] }, b[3] = { s->v[3], s->v[4], s->v[5] }; bg_capsule(o, d, a, b, s->v[6], &h); } else bg_prism(o, d, s->n, s->px, s->pz, s->v[0], s->v[1], &h);
        double ts = -1; for (double t = 0; t <= 40; t += STEP) if (inside_pt(s, o[0] + t * d[0], o[1] + t * d[1], o[2] + t * d[2])) { ts = t; break; }
        if (ts == 0) { inside_n++; if (!(h.hit && h.inside)) bad++; continue; }
        if (ts > 0) { hits++; if (!h.hit || h.inside || h.t > ts + 1e-9 || h.t < ts - STEP - 1e-9) bad++; }
        else if (h.hit) { if (h.inside) bad++; else graze++; }
    }
    printf("oracle %s rays=%ld entries=%ld inside_starts=%ld mismatches=%ld grazes=%ld\n", name, rays, hits, inside_n, bad, graze); return bad ? 1 : 0;
}
int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "ray")) return run_ray(argc - 2, argv + 2);
    if (argc == 2 && !strcmp(argv[1], "oracle")) {
        int rc = 0; Shape b = { 0, { 8, 8, 3, 2, 30, 1, 4 }, 0, { 0 }, { 0 } }, c = { 1, { 8, 8, 2.5, 1, 5 }, 0, { 0 }, { 0 } }, k = { 2, { 5, 3, 5, 11, 4, 9, 0.75 }, 0, { 0 }, { 0 } };
        Shape p = { 3, { 0, 3 }, 6, { 5, 9, 11, 11, 9, 5 }, { 4, 3, 5, 9, 11, 9 } };
        rc |= oracle("box", &b); rc |= oracle("cyl", &c); rc |= oracle("capsule", &k); rc |= oracle("prism", &p); return rc;
    }
    fprintf(stderr, "usage: see header\n"); return 2;
}
