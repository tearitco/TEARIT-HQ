/* geom_op (2026-12-13): GEOMETRY rows -> BIOME rows (the 2D cells, rmmc_biome_op shape span) AND geom3d.txt (true primitives for the 3D engine).
 *   geom_op <geometry.pdl> <out_biomes.pdl> [out_geom3d.txt]      exit 0 ok, 2 usage, 3 file, 4 bad row (nothing is a partial success: the files are removed)
 * Rows ('#' comment, '|' separated, spaces trimmed, cells; heights are cell levels):
 *   cell shorthand (2D only, as before):
 *     POLY   | name | height | top | side | x,y x,y ...           filled polygon (even-odd, cell centres)
 *     LINE   | name | height | top | side | x1 | y1 | x2 | y2     one-cell line
 *     CIRCLE | name | height | top | side | cx | cy | r            disc          RING | ... | cx | cy | r   one-cell outline
 *   true geometry (2D cells AND 3D primitives, one authority, see BOOK 16.game/ENGINE-GEOMETRY-LAYER-SCOPE-AND-GODOT-GAP-2026-12-13.md):
 *     PRISM  | name | z0 | z1 | top | side | x,y x,y ...          CONVEX polygon extruded z0..z1 (concave is refused)
 *     SEG    | name | z | radius | top | x1,y1 | x2,y2            round rail / pipe: a capsule of that radius at height z
 *     CYL    | name | z0 | z1 | top | side | cx | cy | r          upright cylinder
 *     BOX    | name | z0 | z1 | yaw | top | side | cx | cy | hx | hy   box turned yaw degrees about its centre (hx hy half sizes)
 * geom3d.txt: one row per true primitive: GEO | KIND | name | z0 | z1 | top | side | the numbers as written, then the top tile colour #rrggbb read from the 4th argument (TILE rows, fallback_rgb; #808080 if unknown) (SEG: GEO | SEG | name | z | radius | top | top | x1,y1 | x2,y2). Same input = same bytes.
 * Later rows overwrite earlier ones in the 2D cells (BIOME order). Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/geom_op.+x ops/geom_op.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define W 512
#define H 512
#define MP 64
#define FLAT_EPS 0.05   /* 2026-12-14: a flat slab (a road at 3.02, a decal) counts as the level it lies on: its CELL height is ceil(top - 0.05), so a walker or a car is not stopped by a 2 cm curb. The 3D shapes keep their true tops. */
static unsigned char g[H][W];
static char tnames[256][40], tcols[256][8]; static int ntiles;   /* TILE name -> fallback colour, read from the biomes file given as the 4th argument */
static const char *tilecol(const char *n) { for (int i = 0; i < ntiles; i++) if (!strcmp(tnames[i], n)) return tcols[i]; return "#808080"; }
static int bad(const char *m, const char *r) { fprintf(stderr, "geom_op: %s: %s\n", m, r); return 4; }
static int inpoly(const int *px, const int *py, int n, int x, int y) {
    int in = 0; long X = 2L * x + 1, Y = 2L * y + 1;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        long xi = 2L * px[i], yi = 2L * py[i], xj = 2L * px[j], yj = 2L * py[j];
        if ((yi > Y) != (yj > Y) && (((X - xi) * (yj - yi) < (xj - xi) * (Y - yi)) == (yj > yi))) in = !in;
    }
    return in;
}
static void line(int x0, int y0, int x1, int y1) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) { if (x0 >= 0 && x0 < W && y0 >= 0 && y0 < H) g[y0][x0] = 1; if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 >= dy) { e += dy; x0 += sx; } if (e2 <= dx) { e += dx; y0 += sy; } }
}
static int points(char *s, int *px, int *py) { int n = 0; for (char *t = strtok(s, " "); t && n < MP; t = strtok(NULL, " ")) if (sscanf(t, "%d,%d", &px[n], &py[n]) == 2) n++; return n; }
static int convex(const int *px, const int *py, int n) { /* all turns the same way (collinear allowed), not degenerate */
    int pos = 0, neg = 0;
    for (int i = 0; i < n; i++) { long c = (long)(px[(i + 1) % n] - px[i]) * (py[(i + 2) % n] - py[(i + 1) % n]) - (long)(py[(i + 1) % n] - py[i]) * (px[(i + 2) % n] - px[(i + 1) % n]); if (c > 0) pos = 1; if (c < 0) neg = 1; }
    return (pos ^ neg);
}
static double segdist2(double px, double py, double ax, double ay, double bx, double by) {
    double dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, t = l2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0; if (t < 0) t = 0; if (t > 1) t = 1;
    double qx = ax + t * dx - px, qy = ay + t * dy - py; return qx * qx + qy * qy;
}
static void emit_cells(FILE *oc, int h, const char *col) {   /* one "x y h #rrggbb" row per covered cell, row-major; a later primitive writes later rows, so it wins */
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (g[y][x]) fprintf(oc, "%d %d %d %s\n", x, y, h, col);
}
static void emit(FILE *o, const char *name, int h, const char *top, const char *side) {
    int k = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (g[y][x]) {
        int x1 = x; while (x1 + 1 < W && g[y][x1 + 1]) x1++;
        fprintf(o, "BIOME | %s_%d | span | %d | %d | %d | 0 | flat | %d | - | %s | %s | - | - | 0\n", name, k++, x, y, x1, h, top, side); x = x1;
    }
}
int main(int argc, char **argv) {
    if (argc < 3 || argc > 6) { fprintf(stderr, "usage: geom_op <geometry.pdl> <out_biomes.pdl> [out_geom3d.txt [tiles_biomes.pdl [out_geom_cells.txt]]]\n"); return 2; }
    if (argc >= 5) { FILE *tf = fopen(argv[4], "r"); char tl[600]; if (!tf) return 3; while (fgets(tl, sizeof tl, tf) && ntiles < 256) { if (strncmp(tl, "TILE", 4)) continue; char *p[8]; int k = 0; for (char *s = tl; k < 8;) { p[k++] = s; char *q = strchr(s, 0x7c); if (!q) break; *q = 0; s = q + 1; } if (k < 5) continue; for (int i = 0; i < k; i++) { while (*p[i] == 0x20) p[i]++; char *e = p[i] + strlen(p[i]); while (e > p[i] && (e[-1] == 0x20 || e[-1] == 10)) *--e = 0; } if (strlen(p[1]) < 40 && strlen(p[4]) == 6) { snprintf(tnames[ntiles], 40, "%s", p[1]); snprintf(tcols[ntiles], 8, "#%s", p[4]); ntiles++; } } fclose(tf); }
    FILE *f = fopen(argv[1], "r"); if (!f) return 3; FILE *o = fopen(argv[2], "w"); if (!o) { fclose(f); return 3; }
    FILE *o3 = argc >= 4 ? fopen(argv[3], "w") : NULL; if (argc >= 4 && !o3) { fclose(f); fclose(o); return 3; }
    FILE *oc = argc == 6 ? fopen(argv[5], "w") : NULL; if (argc == 6 && !oc) { fclose(f); fclose(o); return 3; }   /* with a cells file, TRUE shapes go there (collision and 2D) and NOT into the terrain rows */
    if (oc) fprintf(oc, "# GENERATED by geom_op: x y height #colour of every cell a true shape covers (later rows win). Collision and 2D picture; the 3D view draws geom3d.txt.\n");
    const char *base = strrchr(argv[1], '/') ? strrchr(argv[1], '/') + 1 : argv[1];
    fprintf(o, "# GENERATED by geom_op from %s - do not edit; edit the geometry file.\n", base);
    if (o3) fprintf(o3, "# GENERATED by geom_op from %s - true primitives for the 3D engine; do not edit.\n", base);
    char ln[2048]; int rc = 0;
    while (fgets(ln, sizeof ln, f)) {
        ln[strcspn(ln, "\r\n")] = 0; char raw[2048]; snprintf(raw, sizeof raw, "%s", ln);
        if (!ln[0] || ln[0] == '#') continue;
        char *fl[16]; int n = 0; for (char *p = ln; n < 16;) { fl[n++] = p; char *q = strchr(p, 0x7c); if (!q) break; *q = 0; p = q + 1; }
        for (int i = 0; i < n; i++) { while (*fl[i] == 0x20) fl[i]++; char *e = fl[i] + strlen(fl[i]); while (e > fl[i] && e[-1] == 0x20) *--e = 0; }
        if (!strcmp(fl[0], "SPIN")) { if (n < 5) { rc = bad("SPIN needs name, pivot x, pivot y, degrees per second", raw); break; } if (o3) fprintf(o3, "SPIN | %s | %s | %s | %s\n", fl[1], fl[2], fl[3], fl[4]); continue; }   /* MOTION (2026-12-13): the shape named fl[1] turns about the cell-index pivot at fl[4] degrees per second; only the 3D view moves, collision stays at the rest pose */
        if (n < 6) { rc = bad("too few fields", raw); break; }
        memset(g, 0, sizeof g);
        const char *kind = fl[0], *top = fl[3], *side = fl[4]; int h = 0; char t3[900] = "";
        if (!strcmp(kind, "POLY") || !strcmp(kind, "PRISM")) {
            int prism = kind[1] == 'R', px[MP], py[MP]; char pts[900];
            if (prism && n < 7) { rc = bad("PRISM fields", raw); break; }
            const char *ps = prism ? fl[6] : fl[5]; snprintf(pts, sizeof pts, "%s", ps); snprintf(t3, sizeof t3, "%s", ps);
            int np = points(pts, px, py); if (np < 3) { rc = bad("needs 3 points", raw); break; }
            if (prism) {
                double z0 = atof(fl[2]), z1 = atof(fl[3]); h = (int)ceil(z1 - FLAT_EPS); top = fl[4]; side = fl[5];
                if (!convex(px, py, np)) { rc = bad("PRISM must be convex and not degenerate", raw); break; }
                if (z1 <= z0 || z0 < 0 || z1 > 200) { rc = bad("PRISM needs 0 <= z0 < z1 <= 200", raw); break; }
            } else h = atoi(fl[2]);
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) g[y][x] = (unsigned char)inpoly(px, py, np, x, y);
            if (prism && o3) fprintf(o3, "GEO | PRISM | %s | %s | %s | %s | %s | %s | %s\n", fl[1], fl[2], fl[3], fl[4], fl[5], t3, tilecol(fl[4]));
        } else if (!strcmp(kind, "LINE") && n >= 9) { h = atoi(fl[2]); line(atoi(fl[5]), atoi(fl[6]), atoi(fl[7]), atoi(fl[8])); }
        else if ((!strcmp(kind, "CIRCLE") || !strcmp(kind, "RING")) && n >= 8) {
            int cx = atoi(fl[5]), cy = atoi(fl[6]), r = atoi(fl[7]), ring = kind[0] == 'R'; h = atoi(fl[2]); if (r < 1) { rc = bad("r >= 1", raw); break; }
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { long d = (long)(x - cx) * (x - cx) + (long)(y - cy) * (y - cy); g[y][x] = d <= (long)r * r && (!ring || d > (long)(r - 1) * (r - 1)); }
        } else if (!strcmp(kind, "SEG") && n >= 7) {
            double z = atof(fl[2]), r = atof(fl[3]); double ax, ay, bx, by; if (r <= 0 || z < 0 || sscanf(fl[5], "%lf,%lf", &ax, &ay) != 2 || sscanf(fl[6], "%lf,%lf", &bx, &by) != 2) { rc = bad("SEG needs z>=0, radius>0, two points", raw); break; }
            double re = r < 0.5 ? 0.5 : r; h = (int)(z + r + 0.999); top = fl[4]; side = fl[4];
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) g[y][x] = segdist2(x + 0.5, y + 0.5, ax + 0.5, ay + 0.5, bx + 0.5, by + 0.5) <= re * re;
            if (o3) fprintf(o3, "GEO | SEG | %s | %s | %s | %s | %s | %s | %s | %s\n", fl[1], fl[2], fl[3], fl[4], fl[4], fl[5], fl[6], tilecol(fl[4]));
        } else if (!strcmp(kind, "CYL") && n >= 9) {
            int cx = atoi(fl[6]), cy = atoi(fl[7]); double z0 = atof(fl[2]), z1 = atof(fl[3]), r = atof(fl[8]); h = (int)ceil(z1 - FLAT_EPS); top = fl[4]; side = fl[5];
            if (z1 <= z0 || z0 < 0 || r <= 0) { rc = bad("CYL needs 0 <= z0 < z1 and r > 0", raw); break; }
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double dx = x + 0.5 - (cx + 0.5), dy = y + 0.5 - (cy + 0.5); g[y][x] = dx * dx + dy * dy <= r * r; }
            if (o3) fprintf(o3, "GEO | CYL | %s | %s | %s | %s | %s | %s | %s | %s | %s\n", fl[1], fl[2], fl[3], fl[4], fl[5], fl[6], fl[7], fl[8], tilecol(fl[4]));
        } else if (!strcmp(kind, "BOX") && n >= 11) {
            double z0 = atof(fl[2]), z1 = atof(fl[3]); h = (int)ceil(z1 - FLAT_EPS); double yaw = atof(fl[4]) * M_PI / 180.0, cx = atof(fl[7]), cy = atof(fl[8]), hx = atof(fl[9]), hy = atof(fl[10]); top = fl[5]; side = fl[6];
            if (z1 <= z0 || z0 < 0 || hx <= 0 || hy <= 0) { rc = bad("BOX needs 0 <= z0 < z1 and half sizes > 0", raw); break; }
            double c = cos(yaw), s = sin(yaw);
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double dx = x + 0.5 - (cx + 0.5), dy = y + 0.5 - (cy + 0.5), lx = dx * c + dy * s, ly = -dx * s + dy * c; g[y][x] = fabs(lx) <= hx + 1e-9 && fabs(ly) <= hy + 1e-9; } /* 1e-9: a centre exactly on the edge counts as inside (cos(90 deg) is 6e-17, not 0) */
            if (o3) fprintf(o3, "GEO | BOX | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s\n", fl[1], fl[2], fl[3], fl[4], fl[5], fl[6], fl[7], fl[8], fl[9], fl[10], tilecol(fl[5]));
        } else { rc = bad("unknown or short row", raw); break; }
        if (oc && (!strcmp(kind, "PRISM") || !strcmp(kind, "SEG") || !strcmp(kind, "CYL") || !strcmp(kind, "BOX"))) emit_cells(oc, h, tilecol(top));
        else emit(o, fl[1], h, top, side);
    }
    fclose(f); fclose(o); if (o3) fclose(o3); if (oc) fclose(oc);
    if (rc) { remove(argv[2]); if (o3) remove(argv[3]); if (oc) remove(argv[5]); }
    return rc;
}
