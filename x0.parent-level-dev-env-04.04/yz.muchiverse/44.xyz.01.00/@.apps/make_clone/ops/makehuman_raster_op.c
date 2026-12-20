/* makehuman_raster_op: tiny orthographic software renderer. OBJ -> lit RGBA picture (raw, w*h*4, row 0 = top).
 *   makehuman_raster_op render <obj> <yaw_degrees> <w> <h> <out.rgba>
 * Spec and hand values: jobs/mh_rast.task.txt. Written by hand 2026-12-20 after the free workers failed the judge
 * (jobs/mh_rast_judge.txt). Stopgap for the board: the body is shown as a sprite until the shader has a triangle path. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(void) { fprintf(stderr, "usage: makehuman_raster_op render <obj> <yaw_degrees> <w> <h> <out.rgba>\n"); exit(2); }

int main(int argc, char **argv) {
    if (argc != 7 || strcmp(argv[1], "render") != 0) usage();
    char *e1, *e2, *e3;
    double yaw = strtod(argv[3], &e1); long w = strtol(argv[4], &e2, 10), h = strtol(argv[5], &e3, 10);
    if (*e1 || *e2 || *e3 || argv[3][0] == 0 || w < 16 || w > 4096 || h < 16 || h > 4096) usage();
    FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "error: cannot open %s\n", argv[2]); return 2; }
    size_t vc = 0, vcap = 1024, tc = 0, tcap = 1024; double *V = malloc(vcap * 3 * sizeof *V); long *T = malloc(tcap * 3 * sizeof *T);
    if (!V || !T) return 2;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == 'v' && line[1] == ' ') {
            double x, y, z; if (sscanf(line + 2, "%lf %lf %lf", &x, &y, &z) != 3) continue;
            if (vc == vcap) { vcap *= 2; V = realloc(V, vcap * 3 * sizeof *V); if (!V) return 2; }
            V[vc * 3] = x; V[vc * 3 + 1] = y; V[vc * 3 + 2] = z; vc++;
        } else if (line[0] == 'f' && line[1] == ' ') {
            long a, b, c, d = 0; int n = sscanf(line + 2, "%ld %ld %ld %ld", &a, &b, &c, &d); if (n < 3) continue;
            long ix[4] = {a, b, c, d}; for (int i = 0; i < n; i++) if (ix[i] < 1 || (size_t)ix[i] > vc) { fprintf(stderr, "error: bad face index\n"); return 2; }
            int ntri = n == 4 ? 2 : 1;
            for (int k = 0; k < ntri; k++) {
                if (tc == tcap) { tcap *= 2; T = realloc(T, tcap * 3 * sizeof *T); if (!T) return 2; }
                T[tc * 3] = a - 1; T[tc * 3 + 1] = (k ? c : b) - 1; T[tc * 3 + 2] = (k ? d : c) - 1; tc++;
            }
        }
    }
    fclose(f);
    double t = yaw * 3.14159265358979323846 / 180.0, ct = cos(t), st = sin(t);
    double xmin = 1e30, xmax = -1e30, ymin = 1e30, ymax = -1e30;
    for (size_t i = 0; i < vc; i++) {
        double x = V[i * 3], z = V[i * 3 + 2]; V[i * 3] = x * ct + z * st; V[i * 3 + 2] = -x * st + z * ct;
        if (V[i * 3] < xmin) xmin = V[i * 3];
        if (V[i * 3] > xmax) xmax = V[i * 3];
        if (V[i * 3 + 1] < ymin) ymin = V[i * 3 + 1];
        if (V[i * 3 + 1] > ymax) ymax = V[i * 3 + 1];
    }
    const double margin = 4; double scale = (ymax > ymin) ? (h - 2 * margin) / (ymax - ymin) : 1.0;
    unsigned char *img = calloc((size_t)w * h * 4, 1); double *zb = malloc((size_t)w * h * sizeof *zb);
    if (!img || !zb) return 2;
    for (size_t i = 0; i < (size_t)w * h; i++) zb[i] = -1e30;
    double L[3] = {0.3, 0.5, 1.0}, ln = sqrt(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]); L[0] /= ln; L[1] /= ln; L[2] /= ln;
    long opaque = 0;
    for (size_t k = 0; k < tc; k++) {
        const double *p0 = &V[T[k * 3] * 3], *p1 = &V[T[k * 3 + 1] * 3], *p2 = &V[T[k * 3 + 2] * 3];
        double u[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]}, v[3] = {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]};
        double n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]}, nl = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (nl == 0) continue;
        n[0] /= nl;
        n[1] /= nl;
        n[2] /= nl;
        if (n[2] <= 0) continue;
        double d = n[0] * L[0] + n[1] * L[1] + n[2] * L[2]; if (d < 0) d = 0; double shade = 0.35 + 0.65 * d;
        unsigned char col[3] = {(unsigned char)floor(224 * shade + 0.5), (unsigned char)floor(172 * shade + 0.5), (unsigned char)floor(105 * shade + 0.5)};
        double sx[3], sy[3], sz[3]; const double *pp[3] = {p0, p1, p2};
        for (int i = 0; i < 3; i++) { sx[i] = w / 2.0 + (pp[i][0] - (xmin + xmax) / 2) * scale; sy[i] = margin + (ymax - pp[i][1]) * scale; sz[i] = pp[i][2]; }
        double den = (sy[1] - sy[2]) * (sx[0] - sx[2]) + (sx[2] - sx[1]) * (sy[0] - sy[2]); if (den == 0) continue;
        double bx0 = fmin(sx[0], fmin(sx[1], sx[2])), bx1 = fmax(sx[0], fmax(sx[1], sx[2])), by0 = fmin(sy[0], fmin(sy[1], sy[2])), by1 = fmax(sy[0], fmax(sy[1], sy[2]));
        long ix0 = (long)floor(bx0 - 0.5), ix1 = (long)ceil(bx1 + 0.5), iy0 = (long)floor(by0 - 0.5), iy1 = (long)ceil(by1 + 0.5);
        if (ix0 < 0) ix0 = 0;
        if (iy0 < 0) iy0 = 0;
        if (ix1 > w - 1) ix1 = w - 1;
        if (iy1 > h - 1) iy1 = h - 1;
        for (long j = iy0; j <= iy1; j++) for (long i = ix0; i <= ix1; i++) {
            double px = i + 0.5, py = j + 0.5;
            double l0 = ((sy[1] - sy[2]) * (px - sx[2]) + (sx[2] - sx[1]) * (py - sy[2])) / den;
            double l1 = ((sy[2] - sy[0]) * (px - sx[2]) + (sx[0] - sx[2]) * (py - sy[2])) / den, l2 = 1 - l0 - l1;
            if (l0 < 0 || l1 < 0 || l2 < 0) continue;
            double z = l0 * sz[0] + l1 * sz[1] + l2 * sz[2]; size_t o = (size_t)j * w + i;
            if (z <= zb[o]) continue;
            if (!img[o * 4 + 3]) opaque++;
            zb[o] = z; img[o * 4] = col[0]; img[o * 4 + 1] = col[1]; img[o * 4 + 2] = col[2]; img[o * 4 + 3] = 255;
        }
    }
    FILE *of = fopen(argv[6], "wb"); if (!of || fwrite(img, 1, (size_t)w * h * 4, of) != (size_t)w * h * 4 || fclose(of)) { fprintf(stderr, "error: cannot write %s\n", argv[6]); return 2; }
    printf("render opaque=%ld\n", opaque);
    free(img); free(zb); free(V); free(T);
    return 0;
}
