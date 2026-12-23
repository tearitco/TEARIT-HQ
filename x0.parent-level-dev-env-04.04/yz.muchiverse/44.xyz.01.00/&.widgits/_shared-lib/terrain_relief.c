/* terrain_relief.c - A MOUNTAIN WITH ROLLING LAND for a letter grid: a PURE text-include block (2026-12-23, owner: "land is completely flat, it should be wavy, like real land", "make a generator or tool to do this", "perlin noise",
 * "the house should be on a mountain top of the island, the rest being lower level"). The grid is a page's map, one letter per cell. Some letters are RELIEF letters (grass, forest, rock, sand). Each relief cell gets a LEVEL (a surface height in
 * whole levels): the PEAK level on the kept-flat RECTANGLE (the house) and its APRON, falling with the distance from it over RADIUS cells down to the BASE level (the beach), faded to the base towards WATER (a coast is a beach, within TAPER cells),
 * with fractal Perlin noise (perlin_noise.c, weight NOISE, first wavelength SCALE cells) rippling the slope so the land rolls instead of sloping like a cone. A RELAXATION then makes every pair of neighbouring land cells differ by AT MOST ONE level
 * (no cliffs except a coast too close to the house), and each cell's letter becomes the letter its level has (out[base letter][level]). The engine draws whole levels per letter, so the result is one-metre terraces; a smooth surface needs the curved terrain of the planet pages.
 *   int relief_apply(const ReliefCfg *c, char **rows, int w, int h, int *changed, int *minlev)   rewrites rows[y][x] in place. 0 ok, 4 = the relaxation did not converge, 5 = a level has no letter (c->out), 9 = memory.
 * ReliefCfg: seed; scale, gain, octaves (fBm); noise = the ripple weight 0..1; peak, base = the highest and lowest land level; radius = cells from the apron edge down to the base; taper = cells from the water over which land rises from the
 * base; apron = cells around the rectangle (x0, y0)-(x1, y1) (inclusive; x1 < x0 = none) held at the peak; lvl[letter] = the surface level of a FIXED letter (house, water: water < base; 0 = unset = counts as the peak); water[letter] = 1 for water;
 * relief[letter] = 1 for a relief letter; out[letter][level + 8] = the letter of that level (-8..8). Pure: no I/O, no globals, the same input gives the same grid (case terrain_relief). Consumers: huum_interior_op, terrain_relief_op. */
#ifndef TERRAIN_RELIEF_C
#define TERRAIN_RELIEF_C
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "perlin_noise.c"

typedef struct {
    unsigned seed; double scale, gain, noise; int octaves, peak, base, radius, taper, apron; int x0, y0, x1, y1;
    int lvl[256]; char water[256], relief[256]; char out[256][17];
} ReliefCfg;

static int relief_apply(const ReliefCfg *c, char **rows, int w, int h, int *changed, int *minlev) {
    size_t n = (size_t)w * (size_t)h; int rc = 0;
    int *lev = (int *)malloc(n * sizeof *lev), *dw = (int *)malloc(n * sizeof *dw), *q = (int *)malloc(n * sizeof *q); unsigned char *rel = (unsigned char *)calloc(n, 1);
    if (!lev || !dw || !q || !rel) { free(lev); free(dw); free(q); free(rel); return 9; }
    int qh = 0, qt = 0; const int FAR = 1 << 20; int peak = c->peak, base = c->base < c->peak ? c->base : c->peak; double radius = c->radius > 0 ? (double)c->radius : 1.0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        unsigned char ch = (unsigned char)rows[y][x]; size_t i = (size_t)y * w + x;
        lev[i] = c->lvl[ch] != 0 ? c->lvl[ch] : peak; if (c->water[ch]) { dw[i] = 0; q[qt++] = (int)i; } else dw[i] = FAR;
    }
    while (qh < qt) { int i = q[qh++], x = i % w, y = i / w; const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; k++) { int nx = x + dx[k], ny = y + dy[k]; if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue; int j = ny * w + nx; if (dw[j] > dw[i] + 1) { dw[j] = dw[i] + 1; q[qt++] = j; } } }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        unsigned char ch = (unsigned char)rows[y][x]; size_t i = (size_t)y * w + x; if (!c->relief[ch]) continue;
        int dh = FAR; if (c->x1 >= c->x0 && c->y1 >= c->y0) { int ddx = c->x0 - x > x - c->x1 ? c->x0 - x : x - c->x1, ddy = c->y0 - y > y - c->y1 ? c->y0 - y : y - c->y1; if (ddx < 0) ddx = 0; if (ddy < 0) ddy = 0; dh = ddx > ddy ? ddx : ddy; }
        rel[i] = 1;
        if (dh <= c->apron) { lev[i] = peak; continue; }                                  /* the house platform and its apron: the peak */
        double tm = dh >= FAR ? 0.5 : 1.0 - ((double)(dh - c->apron)) / radius; if (tm < 0.0) tm = 0.0; if (tm > 1.0) tm = 1.0;                /* the mountain: 1 at the apron edge, 0 one radius away */
        double tc = c->taper > 0 ? ((double)(dw[i] - 1)) / (double)c->taper : 1.0; if (tc < 0.0) tc = 0.0; if (tc > 1.0) tc = 1.0;                     /* the coast: 0 at the water's edge, 1 one taper inland */
        double ripple = pn_fbm2(c->seed, (double)x / c->scale, (double)y / c->scale, c->octaves, c->gain) * c->noise;                                 /* [-noise, noise] */
        double t = tm + ripple * (tm > 0.0 ? 1.0 : 0.5); if (t < 0.0) t = 0.0; if (t > 1.0) t = 1.0; if (t > tc) t = tc;
        lev[i] = base + (int)floor(t * (double)(peak - base) + 0.5);
    }
    for (int it = 0;; it++) {      /* relaxation: a relief cell is LOWERED to its neighbour + 1 (monotone, so it always converges; a fixed high neighbour such as the house is never raised to, a coast too close to the house leaves a cliff there) */
        int moved = 0;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            size_t i = (size_t)y * w + x; if (!rel[i] || lev[i] == peak) { if (!rel[i]) continue; }
            const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
            for (int k = 0; k < 4; k++) { int nx = x + dx[k], ny = y + dy[k]; if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue; size_t j = (size_t)ny * w + nx; if (dw[j] == 0) continue;
                if (lev[i] > lev[j] + 1) { lev[i] = lev[j] + 1; moved = 1; } }
        }
        if (!moved) break;
        if (it >= 2000) { rc = 4; break; }
    }
    if (rc == 0) {
        int r = 0, mn = peak;
        for (int y = 0; y < h && rc == 0; y++) for (int x = 0; x < w; x++) { size_t i = (size_t)y * w + x; if (!rel[i]) continue; unsigned char ch = (unsigned char)rows[y][x];
            if (lev[i] < -8 || lev[i] > 8) { rc = 5; break; } char o = c->out[ch][lev[i] + 8]; if (!o) { rc = 5; break; } if (o != (char)ch) r++; rows[y][x] = o; if (lev[i] < mn) mn = lev[i]; }
        if (changed) *changed = r;
        if (minlev) *minlev = mn;
    }
    free(lev); free(dw); free(q); free(rel); return rc;
}

/* ONE row of a relief config (the same rows in a relief.pdl and in a page's own pdl): fields already split on | and trimmed. Returns 1 when the row was a relief row (consumed), 0 when it is not one (the caller handles it), -1 when it IS one
 * but unreadable (a message in err). RELIEF | key | v (seed scale octaves gain noise peak base radius taper apron) | RECT | x0 | y0 | x1 | y1 | WATER | letters | LEVEL | letters | n | LAND | letter | level:letter level:letter ... */
static int relief_cfg_row(ReliefCfg *c, char **fl, int n, char *err, size_t errn) {
    if (!strcmp(fl[0], "RELIEF") && n >= 3) { const char *k = fl[1]; double v = atof(fl[2]);
        if (!strcmp(k, "seed")) c->seed = (unsigned)v; else if (!strcmp(k, "scale")) c->scale = v; else if (!strcmp(k, "octaves")) c->octaves = (int)v; else if (!strcmp(k, "gain")) c->gain = v;
        else if (!strcmp(k, "noise")) c->noise = v; else if (!strcmp(k, "peak")) c->peak = (int)v; else if (!strcmp(k, "base")) c->base = (int)v; else if (!strcmp(k, "radius")) c->radius = (int)v;
        else if (!strcmp(k, "taper")) c->taper = (int)v; else if (!strcmp(k, "apron")) c->apron = (int)v; else { snprintf(err, errn, "unknown RELIEF key %s", k); return -1; }
        return 1; }
    if (!strcmp(fl[0], "RECT") && n >= 5) { c->x0 = atoi(fl[1]); c->y0 = atoi(fl[2]); c->x1 = atoi(fl[3]); c->y1 = atoi(fl[4]); return 1; }
    if (!strcmp(fl[0], "WATER") && n >= 2) { for (char *p = fl[1]; *p; p++) c->water[(unsigned char)*p] = 1; return 1; }
    if (!strcmp(fl[0], "LEVEL") && n >= 3) { for (char *p = fl[1]; *p; p++) c->lvl[(unsigned char)*p] = atoi(fl[2]); return 1; }
    if (!strcmp(fl[0], "LAND") && n >= 3 && strlen(fl[1]) == 1) { unsigned char b = (unsigned char)fl[1][0]; c->relief[b] = 1; char *p = fl[2];
        while (*p) { while (*p == ' ') p++; if (!*p) break; char *e = p; while (*e && *e != ' ') e++; char sv = *e; *e = 0; char *col = strchr(p, ':'); if (col && col[1] && col != p) { int lv = atoi(p); if (lv >= -8 && lv <= 8) c->out[b][lv + 8] = col[1]; } *e = sv; p = e; }
        return 1; }
    return 0;
}
#endif
