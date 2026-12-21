/* bv_geom_load.inc (2026-12-13; 2026-12-21 PRISM corners may be fractional: a Mothra base copy on a small body needs them): PURE loader of a desk's geom3d.txt (written by geom_op) into BvGpuGeo shapes, and their placement in world space. Text-included (the renderer and the test op), needs bv_gpu_raymarch.h first.
 * geom3d.txt rows (cell space; heights are cell levels above the floor top): GEO | PRISM | name | z0 | z1 | top | side | x,y x,y ... | #rrggbb
 *   GEO | SEG | name | z | radius | top | top | x1,y1 | x2,y2 | #rrggbb      GEO | CYL | name | z0 | z1 | top | side | cx | cy | r | #rrggbb      GEO | BOX | name | z0 | z1 | yaw | top | side | cx | cy | hx | hy | #rrggbb
 * bvg_load fills out[] in CELL space (a cell (x,y) spans x..x+1, y..y+1; a centre cx,cy is the middle of its cell = cx+0.5); a BOX becomes a 4-corner PRISM. Rows it cannot read are skipped (never half-read). Returns the count.
 * bvg_place moves one shape to WORLD space like the renderer's boxes: X = x - vox, Z = y - voy, Y = zoff + 1 + height (a column of height H has its top at zoff + 1 + H). */
#ifndef BV_GEOM_LOAD_INC
#define BV_GEOM_LOAD_INC
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int bvg_fields(char *ln, char **fl, int max) { int n = 0; for (char *p = ln; n < max;) { fl[n++] = p; char *q = strchr(p, 0x7c); if (!q) break; *q = 0; p = q + 1; } for (int i = 0; i < n; i++) { while (*fl[i] == 0x20) fl[i]++; char *e = fl[i] + strlen(fl[i]); while (e > fl[i] && (e[-1] == 0x20 || e[-1] == 10 || e[-1] == 13)) *--e = 0; } return n; }
static int bvg_rgb(const char *s, float *rgb) { unsigned v; if (s[0] != 0x23 || strlen(s) != 7 || sscanf(s + 1, "%x", &v) != 1) { rgb[0] = rgb[1] = rgb[2] = 0.5f; return 0; } rgb[0] = ((v >> 16) & 255) / 255.0f; rgb[1] = ((v >> 8) & 255) / 255.0f; rgb[2] = (v & 255) / 255.0f; return 1; }
/* ANCHOR rows (2026-12-21): `ANCHOR | x | y` starts a group; every GEO row after it (until the next ANCHOR) is authored upright around that cell and is placed on the globe there (BvGpuGeo.frame1). Cell coordinates, like every geometry number. */
static float bvg_anc[16][2], bvg_ancs[16], bvg_anco[16][2], bvg_anca[16];   /* target cell, scale, source origin, altitude (cells above the surface; ANCHOR 7th field, 2026-12-21: lift a group off the sea or terrain) */
static int bvg_nanc, bvg_cur;
static int bvg_load(const char *path, BvGpuGeo *out, int max) {
    bvg_nanc = 0;
    bvg_cur = 0;
    FILE *f = fopen(path, "r"); if (!f) return 0;
    char ln[2048]; int cnt = 0;
    while (cnt < max && fgets(ln, sizeof ln, f)) {
        if (!strncmp(ln, "ANCHOR", 6)) {
            char *af[9];
            int an = bvg_fields(ln, af, 9);   /* ANCHOR | x | y [| scale | ox | oy [| alt]]: the group's source point (ox,oy) lands on cell x,y, every number scaled about it (whole-cell geometry cannot be shrunk in the file: it rounds) */
            if (an >= 3 && bvg_nanc < 16) {
                bvg_anc[bvg_nanc][0] = (float)atof(af[1]);
                bvg_anc[bvg_nanc][1] = (float)atof(af[2]);
                bvg_ancs[bvg_nanc] = an >= 4 ? (float)atof(af[3]) : 1.0f;
                if (bvg_ancs[bvg_nanc] <= 0.0f) {
                    bvg_ancs[bvg_nanc] = 1.0f;
                }
                bvg_anco[bvg_nanc][0] = an >= 6 ? (float)atof(af[4]) : bvg_anc[bvg_nanc][0] + 0.5f;
                bvg_anco[bvg_nanc][1] = an >= 6 ? (float)atof(af[5]) : bvg_anc[bvg_nanc][1] + 0.5f;
                bvg_anca[bvg_nanc] = an >= 7 ? (float)atof(af[6]) : 0.0f;
                bvg_nanc++;
                bvg_cur = bvg_nanc;
            }
            continue;
        }
        if (!strncmp(ln, "SPIN", 4)) {   /* SPIN | name | pivot x | pivot y | degrees per second: attaches motion to the shape of that name loaded above */
            char *sf[8]; int sn = bvg_fields(ln, sf, 8);
            if (sn >= 5) for (int i = 0; i < cnt; i++) if (!strcmp(out[i].name, sf[1])) { out[i].spin_dps = (float)atof(sf[4]); out[i].spin_x = (float)atof(sf[2]) + 0.5f; out[i].spin_z = (float)atof(sf[3]) + 0.5f; }
            continue; }
        if (strncmp(ln, "GEO", 3)) continue;
        char *fl[16]; int n = bvg_fields(ln, fl, 16); BvGpuGeo *g = &out[cnt]; memset(g, 0, sizeof *g); g->frame1 = bvg_cur;
        if (n >= 3) snprintf(g->name, sizeof g->name, "%s", fl[2]);
        if (n >= 9 && !strcmp(fl[1], "PRISM")) {
            g->kind = 0; g->y0 = (float)atof(fl[3]); g->y1 = (float)atof(fl[4]); char pts[900]; snprintf(pts, sizeof pts, "%s", fl[7]); int np = 0, bad = 0;
            for (char *t = strtok(pts, " "); t; t = strtok(NULL, " ")) { double x, y; if (sscanf(t, "%lf,%lf", &x, &y) != 2) { bad = 1; break; } if (np >= 8) { bad = 1; break; } g->vx[np] = (float)x; g->vz[np] = (float)y; np++; }
            if (bad || np < 3 || g->y1 <= g->y0) continue;
            g->n = np; bvg_rgb(fl[8], g->rgb); cnt++;
        } else if (n >= 10 && !strcmp(fl[1], "SEG")) {
            double ax, ay, bx, by;
            if (sscanf(fl[7], "%lf,%lf", &ax, &ay) != 2 || sscanf(fl[8], "%lf,%lf", &bx, &by) != 2) continue;
            float r = (float)atof(fl[4]);
            if (r <= 0) continue;
            g->kind = 2; g->rad = r; g->a[0] = (float)ax + 0.5f; g->a[1] = (float)atof(fl[3]); g->a[2] = (float)ay + 0.5f; g->b[0] = (float)bx + 0.5f; g->b[1] = g->a[1]; g->b[2] = (float)by + 0.5f; bvg_rgb(fl[9], g->rgb); cnt++;
        } else if (n >= 11 && !strcmp(fl[1], "CYL")) {
            float r = (float)atof(fl[9]); g->kind = 1; g->y0 = (float)atof(fl[3]); g->y1 = (float)atof(fl[4]);
            if (r <= 0 || g->y1 <= g->y0) continue;
            g->rad = r; g->a[0] = (float)atof(fl[7]) + 0.5f; g->a[2] = (float)atof(fl[8]) + 0.5f; bvg_rgb(fl[10], g->rgb); cnt++;
        } else if (n >= 13 && !strcmp(fl[1], "BOX")) {
            double yaw = atof(fl[5]) * 3.14159265358979323846 / 180.0, c = cos(yaw), s = sin(yaw), cx = atof(fl[8]) + 0.5, cz = atof(fl[9]) + 0.5, hx = atof(fl[10]), hz = atof(fl[11]);
            g->kind = 0; g->y0 = (float)atof(fl[3]); g->y1 = (float)atof(fl[4]);
            if (hx <= 0 || hz <= 0 || g->y1 <= g->y0) continue;
            static const int sx[4] = { -1, 1, 1, -1 }, sz[4] = { -1, -1, 1, 1 }; g->n = 4;
            for (int i = 0; i < 4; i++) { double lx = sx[i] * hx, lz = sz[i] * hz; g->vx[i] = (float)(cx + lx * c - lz * s); g->vz[i] = (float)(cz + lx * s + lz * c); }
            bvg_rgb(fl[12], g->rgb); cnt++;
        }
    }
    for (int i = 0; i < cnt; i++) {   /* ANCHOR groups: source point -> anchor cell, scaled (cell space, before bvg_place) */
        BvGpuGeo *g = &out[i];
        int fr = g->frame1 - 1;
        if (fr < 0) {
            continue;
        }
        float s = bvg_ancs[fr], tx = bvg_anc[fr][0] + 0.5f, ty = bvg_anc[fr][1] + 0.5f, ox = bvg_anco[fr][0], oy = bvg_anco[fr][1];
        if (g->kind == 0) {
            for (int k = 0; k < g->n; k++) {
                g->vx[k] = tx + (g->vx[k] - ox) * s;
                g->vz[k] = ty + (g->vz[k] - oy) * s;
            }
            g->y0 *= s;
            g->y1 *= s;
        } else if (g->kind == 1) {
            g->a[0] = tx + (g->a[0] - ox) * s;
            g->a[2] = ty + (g->a[2] - oy) * s;
            g->y0 *= s;
            g->y1 *= s;
            g->rad *= s;
        } else {
            g->a[0] = tx + (g->a[0] - ox) * s;
            g->a[2] = ty + (g->a[2] - oy) * s;
            g->b[0] = tx + (g->b[0] - ox) * s;
            g->b[2] = ty + (g->b[2] - oy) * s;
            g->a[1] *= s;
            g->b[1] *= s;
            g->rad *= s;
        }
    }
    fclose(f); return cnt;
}
/* bvg_spin (MOTION, 2026-12-13): the shape as it stands at t_sec (seconds, any origin): turned about its pivot by spin_dps * t_sec degrees in the XZ plane
 * (x' = px + dx*c - dz*s, z' = pz + dx*s + dz*c), in CELL space, BEFORE bvg_place. A shape without spin is copied unchanged. Pure: the same t gives the same shape. */
static void bvg_spin(const BvGpuGeo *g, double t_sec, BvGpuGeo *o) {
    *o = *g; if (g->spin_dps == 0.0f) return;
    double a = fmod((double)g->spin_dps * t_sec, 360.0) * 3.14159265358979323846 / 180.0, c = cos(a), s = sin(a); float px = g->spin_x, pz = g->spin_z;
    if (g->kind == 0) { for (int i = 0; i < o->n; i++) { double dx = o->vx[i] - px, dz = o->vz[i] - pz; o->vx[i] = (float)(px + dx * c - dz * s); o->vz[i] = (float)(pz + dx * s + dz * c); } }
    else if (g->kind == 1) { double dx = o->a[0] - px, dz = o->a[2] - pz; o->a[0] = (float)(px + dx * c - dz * s); o->a[2] = (float)(pz + dx * s + dz * c); }
    else { double dx = o->a[0] - px, dz = o->a[2] - pz; o->a[0] = (float)(px + dx * c - dz * s); o->a[2] = (float)(pz + dx * s + dz * c);
           dx = o->b[0] - px; dz = o->b[2] - pz; o->b[0] = (float)(px + dx * c - dz * s); o->b[2] = (float)(pz + dx * s + dz * c); }
}
static void bvg_place(BvGpuGeo *g, int vox, int voy, int zoff) {
    float lift = (float)(zoff + 1);
    if (g->kind == 0) { for (int i = 0; i < g->n; i++) { g->vx[i] -= (float)vox; g->vz[i] -= (float)voy; } g->y0 += lift; g->y1 += lift; }
    else if (g->kind == 1) { g->a[0] -= (float)vox; g->a[2] -= (float)voy; g->y0 += lift; g->y1 += lift; }
    else { g->a[0] -= (float)vox; g->a[2] -= (float)voy; g->b[0] -= (float)vox; g->b[2] -= (float)voy; g->a[1] += lift; g->b[1] += lift; }
}
#endif
