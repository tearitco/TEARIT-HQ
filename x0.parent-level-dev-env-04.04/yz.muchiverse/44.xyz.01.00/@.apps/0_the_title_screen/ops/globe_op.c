/* globe_op (2026-12-14, owner: "it should be on a globe ... and there should be spaceships"): the planet as DATA for the picture, and the heightmap lookup.
 *   globe_op <app_dir> scale                          the derived R in metres and cells, read from planet_scale.pdl (the SAME file gravity_op reads; no constant here)
 *   globe_op <app_dir> height <lat> <lon>             terrain class 0..9 at that point and the height in metres (class 3 = sea level; the peak is relief_ppm of R)
 *   globe_op <app_dir> geometry <out.pdl> [ship_lat ship_lon ship_alt_m [incl_deg]]   geom_op rows: the planet as stacked PRISM wedges (latitude bands of 10 degrees, wedges by longitude, coloured by terrain), the orbit ring as SEG capsules, the ship as BOX/PRISM shapes at the given point; prints the shape count (engine cap 2048)
 * HEIGHTMAP: planet_data/heightmap.txt when present (the format worldgen_op is to write: a line `HEIGHTMAP <w> <h>` then h lines of w digits 0..9, equirectangular, row 0 = north pole, column 0 = lon -180); else a PROCEDURAL stand-in (sines, labelled a stopgap until worldgen_op's map is installed).
 * DISPLAY: one patch = disp_cells_per_patch cells, so the globe's R is R_cells / patch_cells x that (81.5 display cells) and fits a page; the ship is drawn ship_marker_cells long (a real ship is 6 m = 0.003 display cells): said, not hidden. Slabs are discs at the band's middle latitude (a stepped silhouette, documented limit: the engine draws BOX/CYL/PRISM, not spheres).
 * Exit: 0 ok, 2 usage, 3 missing data. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/globe_op.+x ops/globe_op.c -lm */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define PI_ 3.14159265358979323846
static char app[2000]; static struct { char k[40]; double v; } sc[40]; static int nsc;
static double S(const char *k) { for (int i = 0; i < nsc; i++) if (!strcmp(sc[i].k, k)) return sc[i].v; fprintf(stderr, "globe_op: planet_scale.pdl has no SCALE %s\n", k); exit(3); }
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static void load_scale(void) { char p[2100], ln[600]; snprintf(p, sizeof p, "%s/planet_scale.pdl", app); FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "globe_op: no planet_scale.pdl\n"); exit(3); }
    while (fgets(ln, sizeof ln, f)) { char *g[4]; int k = 0; char *c = ln; while (k < 4) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]); if (k >= 3 && !strcmp(g[0], "SCALE") && nsc < 40) { snprintf(sc[nsc].k, 40, "%.39s", g[1]); sc[nsc].v = atof(g[2]); nsc++; } } fclose(f); }
static double Rm(void) { return S("patches_equator") * S("patch_cells") * S("cell_m") / (2 * PI_); }
static char *hm; static int hw, hh;
static void load_map(void) { char p[2100], ln[4200]; snprintf(p, sizeof p, "%s/planet_data/heightmap.txt", app); FILE *f = fopen(p, "r"); if (!f) return; if (!fgets(ln, sizeof ln, f) || sscanf(ln, "HEIGHTMAP %d %d", &hw, &hh) != 2 || hw < 2 || hh < 2 || hw > 4000 || hh > 4000) { fclose(f); hw = 0; return; }
    hm = calloc((size_t)hw * hh, 1); for (int y = 0; y < hh; y++) { if (!fgets(ln, sizeof ln, f)) break; for (int x = 0; x < hw && ln[x] >= '0' && ln[x] <= '9'; x++) hm[y * hw + x] = ln[x] - '0'; } fclose(f); }
static int cls(double lat, double lon) {
    if (hw) { int x = (int)floor((lon + 180) / 360 * hw), y = (int)floor((90 - lat) / 180 * hh); if (x >= hw) x = hw - 1; if (y >= hh) y = hh - 1; if (x < 0) x = 0; if (y < 0) y = 0; return hm[y * hw + x]; }
    double a = lat * PI_ / 180, b = lon * PI_ / 180, v = sin(2 * b + 0.5) * cos(2 * a) + 0.6 * sin(3 * a + 1.0) * cos(b) + 0.4 * cos(5 * b) * sin(4 * a); int c = (int)floor((v + 1.5) / 3.0 * 10.0); return c < 0 ? 0 : c > 9 ? 9 : c; }
static double hmeters(int c) { double peak = S("relief_ppm") / 1e6 * Rm(); return c < 3 ? 0 : (c - 3) / 6.0 * peak; }
static const char *tile(double lat, double lon) { if (fabs(lat) >= 75) return "g_snow"; int c = cls(lat, lon); return c < 3 ? "g_sea" : c < 5 ? "g_low" : c < 7 ? "g_hill" : "g_mount"; }
static int nshape;
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: globe_op <app_dir> scale|height|geometry ...\n"); return 2; }
    snprintf(app, sizeof app, "%s", argv[1]); load_scale(); load_map(); const char *v = argv[2];
    if (!strcmp(v, "scale")) { printf("GLOBE R_m=%.1f R_cells=%.1f\n", Rm(), Rm() / S("cell_m")); return 0; }
    if (!strcmp(v, "height") && argc >= 5) { double lat = atof(argv[3]), lon = atof(argv[4]); int c = cls(lat, lon); printf("HEIGHT class=%d height_m=%.1f z_levels=%.1f source=%s\n", c, hmeters(c), hmeters(c) / S("z_m"), hw ? "heightmap.txt" : "procedural-stopgap"); return 0; }
    if (!strcmp(v, "geometry") && argc >= 4) {
        FILE *o = fopen(argv[3], "w"); if (!o) return 3; double Rd = Rm() / S("cell_m") / S("patch_cells") * S("disp_cells_per_patch"), cx = 128, cy = 128, zc = Rd + 24; int bands = 18;
        fprintf(o, "# GENERATED by globe_op from planet_scale.pdl + the heightmap; do not edit. R display = %.2f cells, centre %.0f %.0f z %.1f\n", Rd, cx, cy, zc);
        for (int b = 0; b < bands; b++) { double l0 = -90 + b * 10, l1 = l0 + 10, lm = l0 + 5, r = Rd * cos(lm * PI_ / 180), z0 = zc + Rd * sin(l0 * PI_ / 180), z1 = zc + Rd * sin(l1 * PI_ / 180);
            int n = (int)ceil(24 * cos(lm * PI_ / 180)); if (n < 6) n = 6; for (int s = 0; s < n; s++) { double a0 = 2 * PI_ * s / n, a1 = 2 * PI_ * (s + 1) / n, am = (a0 + a1) / 2, lon = -180 + 360.0 * (s + 0.5) / n; const char *t = tile(lm, lon);
                fprintf(o, "PRISM | g_%d_%d | %.2f | %.2f | %s | %s | %ld,%ld %ld,%ld %ld,%ld %ld,%ld\n", b, s, z0, z1, t, t, lround(cx), lround(cy), lround(cx + r * cos(a0)), lround(cy + r * sin(a0)), lround(cx + r * cos(am) / cos((a1 - a0) / 2)), lround(cy + r * sin(am) / cos((a1 - a0) / 2)), lround(cx + r * cos(a1)), lround(cy + r * sin(a1))); nshape++; } }
        if (argc >= 7) { double lat0 = atof(argv[4]), lon0 = atof(argv[5]), alt = atof(argv[6]), incl = argc >= 8 ? atof(argv[7]) : 0, rd = (Rm() + alt) / Rm() * Rd, i = incl * PI_ / 180; double px = 0, py = 0, pz = 0;
            (void)lat0; for (int k = 0; k <= 48; k++) { double th = 2 * PI_ * k / 48, la = asin(sin(i) * sin(th)), lo = (lon0 + atan2(cos(i) * sin(th), cos(th)) * 180 / PI_) * PI_ / 180, x = cx + rd * cos(la) * cos(lo), y = cy + rd * cos(la) * sin(lo), z = zc + rd * sin(la);
                if (k) { fprintf(o, "SEG | ring_%d | %.2f | 0.12 | o_ring | %.2f,%.2f | %.2f,%.2f\n", k, (z + pz) / 2, px, py, x, y); nshape++; } px = x; py = y; pz = z; }
            double la = lat0 * PI_ / 180, lo = lon0 * PI_ / 180, x = cx + rd * cos(la) * cos(lo), y = cy + rd * cos(la) * sin(lo), z = zc + rd * sin(la), m = S("ship_marker_cells"), yaw = lon0 + 90;
            fprintf(o, "BOX | ship_hull | %.2f | %.2f | %.0f | s_hull | s_hull | %.2f | %.2f | %.2f | %.2f\n", z - m * 0.15, z + m * 0.15, yaw, x, y, m * 0.5, m * 0.14);
            fprintf(o, "BOX | ship_wing | %.2f | %.2f | %.0f | s_wing | s_wing | %.2f | %.2f | %.2f | %.2f\n", z - m * 0.04, z + m * 0.04, yaw, x, y, m * 0.14, m * 0.5);
            fprintf(o, "BOX | ship_fin | %.2f | %.2f | %.0f | s_wing | s_wing | %.2f | %.2f | %.2f | %.2f\n", z, z + m * 0.45, yaw, x, y, m * 0.2, m * 0.03);
            fprintf(o, "BOX | ship_glow | %.2f | %.2f | %.0f | s_glow | s_glow | %.2f | %.2f | %.2f | %.2f\n", z - m * 0.1, z + m * 0.1, yaw, x - m * 0.58 * cos(yaw * PI_ / 180), y - m * 0.58 * sin(yaw * PI_ / 180), m * 0.08, m * 0.1); nshape += 4; }
        fclose(o); printf("SHAPES %d (engine cap 2048)\n", nshape); return 0; }
    fprintf(stderr, "globe_op: bad verb or arguments\n"); return 2; }
