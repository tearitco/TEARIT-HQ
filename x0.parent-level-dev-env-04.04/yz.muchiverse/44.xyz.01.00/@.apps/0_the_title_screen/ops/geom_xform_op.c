/* geom_xform_op (2026-12-14): move, scale, turn and recolour a GEOMETRY file, so ONE model (a globe, a tower, a car from the planet-foundry library) can be placed many times.
 *   geom_xform_op <in.pdl> <out.pdl> <ox> <oy> <oz> <scale> <tx> <ty> <tz> <name_prefix> [rot=0|90|180|270] [from>to ...]
 * Every point p becomes t + R(p - o) * scale, R = a quarter-turn rotation (default 0; the turn is clockwise seen from above in the page's x right, y down), z becomes tz + (z - oz) * scale (levels),
 * box half sizes (swapped for 90 and 270, and the box rotation field gains the angle), cylinder and segment radii scale by <scale>.
 * Points of PRISM and SEG are written as WHOLE cells (geom_op reads %d,%d); a prism that rounding makes degenerate or non-convex is dropped and counted on stderr.
 * name_prefix is put in front of every shape name ("-" = none). Each "from>to" is a TILE PREFIX swap applied to the top and side columns: "g_>d_" turns g_sea into d_sea.
 * Rows read and written ('#' lines and rows it does not know are copied as they are):
 *   BOX   | name | z0 | z1 | rot | top | side | x | y | hx | hy
 *   CYL   | name | z0 | z1 | top | side | x | y | r
 *   SEG   | name | z | radius | material | x1,y1 | x2,y2     (geom_op's round rail: ONE height z)
 *   PRISM | name | z0 | z1 | top | side | x,y x,y ...
 * Exit 0 ok, 2 usage, 3 file, 4 a number does not parse (nothing is a partial success: the output is removed).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/geom_xform_op.+x ops/geom_xform_op.c -lm */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double ox, oy, oz, sc, tx, ty, tz; static const char *pre; static int nsw, rotk, ndrop; static char swf[16][40], swt[16][40];

static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int num(const char *s, double *v) { char *e; *v = strtod(s, &e); return e != s && *e == 0; }
static double Z(double z) { return tz + (z - oz) * sc; }
/* the one place a point is moved: turn about o by rotk quarter turns, scale, translate */
static void T(double x, double y, double *rx, double *ry) {
    double dx = x - ox, dy = y - oy, ex = dx, ey = dy;
    if (rotk == 1) { ex = -dy; ey = dx; } else if (rotk == 2) { ex = -dx; ey = -dy; } else if (rotk == 3) { ex = dy; ey = -dx; }
    *rx = tx + ex * sc; *ry = ty + ey * sc; }
static int convex_ok(const int *px, const int *py, int n) {
    if (n < 3) return 0;
    int pos = 0, neg = 0;
    for (int i = 0; i < n; i++) {
        long c = (long)(px[(i + 1) % n] - px[i]) * (py[(i + 2) % n] - py[(i + 1) % n]) - (long)(py[(i + 1) % n] - py[i]) * (px[(i + 2) % n] - px[(i + 1) % n]);
        if (c > 0) pos = 1;
        if (c < 0) neg = 1;
    }
    return pos ^ neg; }
static void tile(const char *in, char *out, size_t n) {
    for (int i = 0; i < nsw; i++) { size_t l = strlen(swf[i]); if (!strncmp(in, swf[i], l)) { snprintf(out, n, "%s%s", swt[i], in + l); return; } }
    snprintf(out, n, "%s", in); }
static int pt(const char *s, char *out, size_t n) {
    double a, b, rx, ry; char c[80]; snprintf(c, sizeof c, "%s", s); char *comma = strchr(c, ','); if (!comma) return 0; *comma = 0;
    if (!num(c, &a) || !num(comma + 1, &b)) return 0;
    T(a, b, &rx, &ry); snprintf(out, n, "%.0f,%.0f", rx, ry); return 1; }

int main(int argc, char **argv) {
    if (argc < 11) { fprintf(stderr, "usage: geom_xform_op <in> <out> <ox> <oy> <oz> <scale> <tx> <ty> <tz> <name_prefix|-> [rot=N] [from>to ...]\n"); return 2; }
    if (!num(argv[3], &ox) || !num(argv[4], &oy) || !num(argv[5], &oz) || !num(argv[6], &sc) || !num(argv[7], &tx) || !num(argv[8], &ty) || !num(argv[9], &tz) || sc <= 0) { fprintf(stderr, "geom_xform_op: bad number\n"); return 4; }
    pre = strcmp(argv[10], "-") ? argv[10] : "";
    for (int i = 11; i < argc; i++) {
        if (!strncmp(argv[i], "rot=", 4)) { int d = atoi(argv[i] + 4); if (d % 90 || d < 0 || d > 270) { fprintf(stderr, "geom_xform_op: rot must be 0, 90, 180 or 270\n"); return 2; } rotk = d / 90; continue; }
        if (nsw >= 16) continue;
        char *g = strchr(argv[i], '>'); if (!g) { fprintf(stderr, "geom_xform_op: bad swap %s\n", argv[i]); return 2; }
        *g = 0; snprintf(swf[nsw], 40, "%s", argv[i]); snprintf(swt[nsw], 40, "%s", g + 1); nsw++; }
    FILE *f = fopen(argv[1], "r"); if (!f) { fprintf(stderr, "geom_xform_op: cannot read %s\n", argv[1]); return 3; }
    FILE *o = fopen(argv[2], "w"); if (!o) { fclose(f); return 3; }
    char ln[16384]; int bad = 0;
    while (!bad && fgets(ln, sizeof ln, f)) {
        char raw[16384]; snprintf(raw, sizeof raw, "%s", ln); trim(raw);
        char *g[14]; int k = 0; char *c = ln; while (k < 14) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        double a[8], rx, ry; char t1[80], t2[80], nm[120];
        if (g[0][0] == '#' || !k) { fprintf(o, "%s\n", raw); continue; }
        if (!strcmp(g[0], "BOX") && k >= 11) {
            if (!num(g[2], &a[0]) || !num(g[3], &a[1]) || !num(g[4], &a[2]) || !num(g[7], &a[3]) || !num(g[8], &a[4]) || !num(g[9], &a[5]) || !num(g[10], &a[6])) { bad = 1; break; }
            tile(g[5], t1, sizeof t1); tile(g[6], t2, sizeof t2); snprintf(nm, sizeof nm, "%s%s", pre, g[1]); T(a[3], a[4], &rx, &ry);
            fprintf(o, "BOX | %s | %.3f | %.3f | %.3f | %s | %s | %.3f | %.3f | %.3f | %.3f\n", nm, Z(a[0]), Z(a[1]), a[2] + 90.0 * rotk, t1, t2, rx, ry, (rotk & 1 ? a[6] : a[5]) * sc, (rotk & 1 ? a[5] : a[6]) * sc); }
        else if (!strcmp(g[0], "CYL") && k >= 9) {
            if (!num(g[2], &a[0]) || !num(g[3], &a[1]) || !num(g[6], &a[2]) || !num(g[7], &a[3]) || !num(g[8], &a[4])) { bad = 1; break; }
            tile(g[4], t1, sizeof t1); tile(g[5], t2, sizeof t2); snprintf(nm, sizeof nm, "%s%s", pre, g[1]); T(a[2], a[3], &rx, &ry);
            fprintf(o, "CYL | %s | %.3f | %.3f | %s | %s | %.3f | %.3f | %.3f\n", nm, Z(a[0]), Z(a[1]), t1, t2, rx, ry, a[4] * sc); }
        else if (!strcmp(g[0], "SEG") && k >= 7) {   /* geom_op's SEG: name | z | radius | material | x1,y1 | x2,y2 */
            char p1[80], p2[80];
            if (!num(g[2], &a[0]) || !num(g[3], &a[1]) || !pt(g[5], p1, sizeof p1) || !pt(g[6], p2, sizeof p2)) { bad = 1; break; }
            tile(g[4], t1, sizeof t1); snprintf(nm, sizeof nm, "%s%s", pre, g[1]);
            fprintf(o, "SEG | %s | %.3f | %.3f | %s | %s | %s\n", nm, Z(a[0]), a[1] * sc, t1, p1, p2); }
        else if (!strcmp(g[0], "PRISM") && k >= 7) {
            if (!num(g[2], &a[0]) || !num(g[3], &a[1])) { bad = 1; break; }
            tile(g[4], t1, sizeof t1); tile(g[5], t2, sizeof t2); snprintf(nm, sizeof nm, "%s%s", pre, g[1]);
            int qx[64], qy[64], nq = 0; char *sv = NULL;
            for (char *w = strtok_r(g[6], " ", &sv); w && nq < 64; w = strtok_r(NULL, " ", &sv)) {
                char p[80]; int ix, iy;
                if (!pt(w, p, sizeof p) || sscanf(p, "%d,%d", &ix, &iy) != 2) { bad = 1; break; }
                if (nq > 0 && qx[nq - 1] == ix && qy[nq - 1] == iy) continue;
                qx[nq] = ix; qy[nq] = iy; nq++;
            }
            if (bad) break;
            if (nq > 1 && qx[0] == qx[nq - 1] && qy[0] == qy[nq - 1]) nq--;
            if (!convex_ok(qx, qy, nq)) { ndrop++; continue; }   /* rounding to whole cells made it degenerate or non-convex: dropped and counted */
            fprintf(o, "PRISM | %s | %.3f | %.3f | %s | %s |", nm, Z(a[0]), Z(a[1]), t1, t2);
            for (int i = 0; i < nq; i++) fprintf(o, " %d,%d", qx[i], qy[i]);
            fprintf(o, "\n"); }
        else fprintf(o, "%s\n", raw);
    }
    fclose(f); fclose(o);
    if (ndrop) fprintf(stderr, "geom_xform_op: dropped %d prism(s) that rounding to whole cells made degenerate\n", ndrop);
    if (bad) { remove(argv[2]); fprintf(stderr, "geom_xform_op: a number does not parse\n"); return 4; }
    return 0; }
