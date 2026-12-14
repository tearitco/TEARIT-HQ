/* geom_check_op (2026-12-14): do the shapes of a geom3d.txt (written by geom_op) match a table of REAL DIMENSIONS? A judge for worker-drafted designs: a jet that is 3 cells long when the real one is 15 m (7.5 cells) FAILS.
 *   geom_check_op <geom3d.txt> <dims.pdl>     prints one line per design: "OK|FAIL | <name> | shapes <n> | major <m> | minor <m> | height <m> | centre <cx>,<cy> | <reasons>"; exit 0 all OK, 1 any FAIL, 2 usage, 3 unreadable file
 * dims.pdl (" | " separated, '#' comments, blank lines skipped):  DESIGN | name | major_m | minor_m | height_m | cx | cy | min_shapes | max_shapes
 *   A design is every GEO row whose name is "<name>_..." (a name that starts with name + underscore). 1 cell = 2 m, heights are cell levels above the floor top 3.0 (so height_m = (top - 3.0) * 2).
 *   major = the longer side of the design's bounding box in metres, minor = the shorter side (an aircraft: major = the larger of length and wingspan). RULES: major within +-25%, minor within +-35% (a small
 *   absolute allowance of 1.5 m), height within +-30% (allowance 1.0 m), the bounding-box centre within 2 cells of (cx, cy), shapes between min and max. A design with no shape at all FAILS.
 * Bounding box in CELL space: BOX = the 4 corners turned by yaw (cx +- hx, cy +- hy), CYL = cx +- r, PRISM = its corners, SEG = both ends +- radius. Heights: BOX/PRISM/CYL top = z1, SEG top = z + radius.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/geom_check_op.+x ops/geom_check_op.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXD 64
#define MAXS 4096
static struct { char name[64]; double major, minor, height, cx, cy; int mn, mx; } D[MAXD]; static int nd;
static struct { char name[96]; double x0, x1, y0, y1, top; } S[MAXS]; static int ns;
static int split(char *ln, char **f, int max) { int n = 0; for (char *p = ln; n < max;) { f[n++] = p; char *q = strchr(p, 0x7c); if (!q) break; *q = 0; p = q + 1; } for (int i = 0; i < n; i++) { while (*f[i] == ' ') f[i]++; char *e = f[i] + strlen(f[i]); while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; } return n; }
static void grow(int i, double x, double y) { if (x < S[i].x0) S[i].x0 = x; if (x > S[i].x1) S[i].x1 = x; if (y < S[i].y0) S[i].y0 = y; if (y > S[i].y1) S[i].y1 = y; }
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: geom_check_op <geom3d.txt> <dims.pdl>\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) { fprintf(stderr, "geom_check_op: cannot read %s\n", argv[1]); return 3; }
    char ln[2048], *fl[20];
    while (fgets(ln, sizeof ln, f)) {
        if (strncmp(ln, "GEO", 3) || ns >= MAXS) continue;
        int n = split(ln, fl, 20); if (n < 9) continue; int i = ns; snprintf(S[i].name, sizeof S[i].name, "%s", fl[2]); S[i].x0 = S[i].y0 = 1e30; S[i].x1 = S[i].y1 = -1e30; S[i].top = 0;
        if (!strcmp(fl[1], "BOX") && n >= 13) { double yaw = atof(fl[5]) * M_PI / 180, c = cos(yaw), s = sin(yaw), cx = atof(fl[8]), cy = atof(fl[9]), hx = atof(fl[10]), hy = atof(fl[11]);
            for (int k = 0; k < 4; k++) { double lx = (k == 0 || k == 3 ? -1 : 1) * hx, ly = (k < 2 ? -1 : 1) * hy; grow(i, cx + lx * c - ly * s, cy + lx * s + ly * c); } S[i].top = atof(fl[4]); }
        else if (!strcmp(fl[1], "CYL") && n >= 11) { double cx = atof(fl[7]), cy = atof(fl[8]), r = atof(fl[9]); grow(i, cx - r, cy - r); grow(i, cx + r, cy + r); S[i].top = atof(fl[4]); }
        else if (!strcmp(fl[1], "SEG") && n >= 10) { double r = atof(fl[4]), ax, ay, bx, by; if (sscanf(fl[7], "%lf,%lf", &ax, &ay) != 2 || sscanf(fl[8], "%lf,%lf", &bx, &by) != 2) continue; grow(i, ax - r, ay - r); grow(i, ax + r, ay + r); grow(i, bx - r, by - r); grow(i, bx + r, by + r); S[i].top = atof(fl[3]) + r; }
        else if (!strcmp(fl[1], "PRISM")) { char pts[900]; snprintf(pts, sizeof pts, "%s", fl[7]); for (char *t = strtok(pts, " "); t; t = strtok(NULL, " ")) { double x, y; if (sscanf(t, "%lf,%lf", &x, &y) == 2) grow(i, x, y); } S[i].top = atof(fl[4]); }
        else continue;
        ns++; }
    fclose(f);
    f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "geom_check_op: cannot read %s\n", argv[2]); return 3; }
    while (fgets(ln, sizeof ln, f)) { char *h = strchr(ln, '#'); if (h) *h = 0; int n = split(ln, fl, 12); if (n < 9 || strcmp(fl[0], "DESIGN") || nd >= MAXD) continue;
        snprintf(D[nd].name, sizeof D[nd].name, "%s", fl[1]); D[nd].major = atof(fl[2]); D[nd].minor = atof(fl[3]); D[nd].height = atof(fl[4]); D[nd].cx = atof(fl[5]); D[nd].cy = atof(fl[6]); D[nd].mn = atoi(fl[7]); D[nd].mx = atoi(fl[8]); nd++; }
    fclose(f); if (!nd) { fprintf(stderr, "geom_check_op: no DESIGN rows in %s\n", argv[2]); return 3; }
    int bad = 0;
    for (int d = 0; d < nd; d++) {
        char pre[80]; snprintf(pre, sizeof pre, "%.70s_", D[d].name); size_t pl = strlen(pre); int cnt = 0; double x0 = 1e30, x1 = -1e30, y0 = 1e30, y1 = -1e30, top = 0;
        for (int i = 0; i < ns; i++) if (!strncmp(S[i].name, pre, pl)) { cnt++; if (S[i].x0 < x0) x0 = S[i].x0; if (S[i].x1 > x1) x1 = S[i].x1; if (S[i].y0 < y0) y0 = S[i].y0; if (S[i].y1 > y1) y1 = S[i].y1; if (S[i].top > top) top = S[i].top; }
        char why[400] = ""; int ok = 1;
        if (cnt == 0) { snprintf(why, sizeof why, "no shape named %s...", pre); ok = 0; printf("FAIL | %s | shapes 0 | %s\n", D[d].name, why); bad = 1; continue; }
        double ex = (x1 - x0) * 2, ey = (y1 - y0) * 2, major = ex > ey ? ex : ey, minor = ex > ey ? ey : ex, height = (top - 3.0) * 2, ccx = (x0 + x1) / 2, ccy = (y0 + y1) / 2;
        if (cnt < D[d].mn || cnt > D[d].mx) { ok = 0; snprintf(why + strlen(why), sizeof why - strlen(why), "shapes %d outside %d..%d; ", cnt, D[d].mn, D[d].mx); }
        if (fabs(major - D[d].major) > 0.25 * D[d].major + 1.5) { ok = 0; snprintf(why + strlen(why), sizeof why - strlen(why), "major %.1f m vs %.1f; ", major, D[d].major); }
        if (fabs(minor - D[d].minor) > 0.35 * D[d].minor + 1.5) { ok = 0; snprintf(why + strlen(why), sizeof why - strlen(why), "minor %.1f m vs %.1f; ", minor, D[d].minor); }
        if (fabs(height - D[d].height) > 0.30 * D[d].height + 1.0) { ok = 0; snprintf(why + strlen(why), sizeof why - strlen(why), "height %.1f m vs %.1f; ", height, D[d].height); }
        if (fabs(ccx - D[d].cx) > 2 || fabs(ccy - D[d].cy) > 2) { ok = 0; snprintf(why + strlen(why), sizeof why - strlen(why), "centre %.1f,%.1f vs %.0f,%.0f; ", ccx, ccy, D[d].cx, D[d].cy); }
        printf("%s | %s | shapes %d | major %.1f | minor %.1f | height %.1f | centre %.1f,%.1f | %s\n", ok ? "OK" : "FAIL", D[d].name, cnt, major, minor, height, ccx, ccy, why); if (!ok) bad = 1; }
    return bad; }
