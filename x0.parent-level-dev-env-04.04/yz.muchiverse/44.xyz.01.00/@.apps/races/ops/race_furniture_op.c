/* race_furniture_op - ROADSIDE LAMPS for a races page as GEOMETRY ROWS (2026-12-24, module "furniture" of Grok's S1 plan: DELIVERY-2026-12-24k/MODULE-PLAN.md; the friend's rule READ at Riva.html line 1160: a lamp every 23rd sample, rails skip bridges).
 * Usage: race_furniture_op <route.pdl> <out geom3d.txt> [spacing_m = 80] [road_width_m = 14] [max_shapes = 6000]
 * Reads route.pdl written by race_track_op (LEN, LOOP, S | i | x | z | yaw_deg at equal spacing: closed step = LEN/n, open step = LEN/(n-1); forward = (cos yaw, sin yaw) in x,z). One lamp every spacing_m of road, alternating sides (first = the side of the left normal (-sin, cos)), set 2 m outside the road edge. A lamp = 3 shapes: a post (CYL 0..5 m), an arm over the road (BOX 4.8..5.0 m) and a lit head (BOX 4.65..4.85 m). Rows are the loader's own form (bv_geom_load.inc: a CYL/BOX centre cx,cy is cell index, the world centre is +0.5, so cx = x - 0.5).
 * The page may hold BV_PAGE_MAX_GEO shapes and the GPU draws the NEAREST 2048: a request over max_shapes (default 6000) is REFUSED (exit 3), never cut. Exit: 0 ok | 2 usage or bad spacing/width | 3 over the shape budget | 4 no route | 6 write failed.
 * Prints `lamps=<n> shapes=<m>`. Case: race_furniture (hand values on a straight 300 m route). Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_furniture_op.+x ops/race_furniture_op.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXS 90000
#define MAXSH_DEF 6000   /* a page keeps up to 12288 shapes (BV_PAGE_MAX_GEO) and the GPU draws the nearest 2048 per frame; every shape is spun and placed on the CPU each frame, so the DEFAULT budget is 6000, an argument can lower or raise it (never past 12000) */
static double sx[MAXS], sz[MAXS], sy[MAXS];
int main(int argc, char **argv) {
    if (argc < 3) { fputs("usage: race_furniture_op <route.pdl> <out geom3d.txt> [spacing_m] [road_width_m]\n", stderr); return 2; }
    double spacing = argc > 3 ? atof(argv[3]) : 80.0, roadw = argc > 4 ? atof(argv[4]) : 14.0; long MAXSH = argc > 5 ? atol(argv[5]) : MAXSH_DEF; if (MAXSH < 3 || MAXSH > 12000) { fputs("race_furniture_op: max_shapes 3..12000\n", stderr); return 2; }
    if (!(spacing >= 10.0 && spacing <= 5000.0) || !(roadw >= 2.0 && roadw <= 60.0)) { fputs("race_furniture_op: spacing 10..5000 m, road width 2..60 m\n", stderr); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) return 4;
    char b[256]; int n = 0, loop = 1; double len = 0;
    while (fgets(b, sizeof b, f)) { int i; double x, z, y, v;
        if (sscanf(b, "S | %d | %lf | %lf | %lf", &i, &x, &z, &y) == 4 && i == n && n < MAXS) { sx[n] = x; sz[n] = z; sy[n] = y; n++; }
        else if (sscanf(b, "LOOP | %lf", &v) == 1) loop = v != 0;
        else if (sscanf(b, "LEN | %lf", &v) == 1) len = v; }
    fclose(f); if (n < 2 || len <= 0) return 4;
    double step = loop ? len / n : len / (n - 1); long lamps = 0; double lim = loop ? len : len - 1.0;
    for (double d = spacing; d < lim; d += spacing) lamps++;
    if (lamps * 3 > MAXSH) { fprintf(stderr, "race_furniture_op: %ld lamps = %ld shapes is over the budget of %ld (raise the spacing)\n", lamps, lamps * 3, MAXSH); return 3; }
    FILE *o = fopen(argv[2], "w"); if (!o) return 6;
    { const char *bn = strrchr(argv[1], 0x2f); fprintf(o, "# geom3d.txt: written by race_furniture_op from %s (spacing %.0f m, road %.0f m). Lamp rows only; regenerate, do not hand-edit.\n", bn ? bn + 1 : argv[1], spacing, roadw); }   /* the file NAME only: the bytes must not depend on how the path was spelled */
    int k = 0;
    for (double d = spacing; d < lim; d += spacing) {
        int idx = (int)floor(d / step + 0.5); if (loop) idx %= n; else if (idx > n - 1) idx = n - 1;
        double yaw = sy[idx], r = yaw * M_PI / 180.0, nx = -sin(r), nz = cos(r), side = (k % 2 == 0) ? 1.0 : -1.0, off = roadw / 2.0 + 2.0;
        double px = sx[idx] + side * off * nx, pz = sz[idx] + side * off * nz;           /* the post */
        double ax = px - side * 0.9 * nx, az = pz - side * 0.9 * nz;                      /* the arm's middle: 0.9 m toward the road */
        double hx = px - side * 1.7 * nx, hz = pz - side * 1.7 * nz;                      /* the lit head at the arm's end */
        k++;
        fprintf(o, "GEO | CYL | lamp%03d_post | 0 | 5 | 1 | 1 | %.2f | %.2f | 0.12 | #3a3f46\n", k, px - 0.5, pz - 0.5);
        fprintf(o, "GEO | BOX | lamp%03d_arm | 4.8 | 5.0 | %.1f | 1 | 1 | %.2f | %.2f | 0.08 | 0.90 | #3a3f46\n", k, yaw, ax - 0.5, az - 0.5);
        fprintf(o, "GEO | BOX | lamp%03d_head | 4.65 | 4.85 | %.1f | 1 | 1 | %.2f | %.2f | 0.40 | 0.25 | #ffe786\n", k, yaw, hx - 0.5, hz - 0.5); }
    if (fclose(o)) return 6;
    printf("lamps=%d shapes=%d\n", k, k * 3); return 0;
}
