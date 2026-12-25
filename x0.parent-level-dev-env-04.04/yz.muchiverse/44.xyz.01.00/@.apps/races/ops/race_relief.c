/* race_relief.c - ROLLING HILLS around a road as a PURE block (2026-12-24, owner: "try terrain relief"; module "terrain" of Grok's S1 plan, DELIVERY-2026-12-24k: the friend's one height field, noise octaves, road carved flat at line 956). Text-included by race_track_op.c.
 * The road stays FLAT at level 0 (cars never change height: the rules and the driver know no slope), and the land rises away from it: D = the 4-neighbour step distance from the nearest road cell; level = round(amp x smoothstep((D - flat) / ramp) x (0.12 + 0.88 x noise)), noise = 0..1 from fractal Perlin (perlin_noise.c) with its first wavelength `scale` cells. A RELAXATION then makes every pair of 4-neighbours differ by at most ONE level (no cliffs; the engine draws whole levels, so slopes are one-metre terraces). Cells within `flat` steps of the road are level 0.
 * Levels 0..RL_MAXLV (12). Level L (>= 1) is drawn as the glyph RL_LETTERS[L - 1], whose EXTRUDE row in the desk's extrusion.pdl is L + 1 (the floor glyph is 1 high). Pure: no I/O, no globals; the same input gives the same bytes (case race_relief).
 *   int rl_levels(unsigned char *lev, const char *map, int W, int H, double amp, int flat, int ramp, unsigned seed, double scale)   map has 'R' or 'H' on road cells. 0 ok, 9 memory. */
#ifndef RACE_RELIEF_C
#define RACE_RELIEF_C
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../../../&.widgits/_shared-lib/perlin_noise.c"
#define RL_MAXLV 12
static const char RL_LETTERS[] = "ACDEFGIJLMNO";
__attribute__((unused)) static int rl_level_of(char g) { for (int i = 0; i < RL_MAXLV; i++) if (RL_LETTERS[i] == g) return i + 1; return 0; }
__attribute__((unused)) static int rl_levels(unsigned char *lev, const char *map, int W, int H, double amp, int flat, int ramp, unsigned seed, double scale) {
    size_t n = (size_t)W * (size_t)H; int *D = (int *)malloc(n * sizeof *D), *q = (int *)malloc(n * sizeof *q);
    if (!D || !q) { free(D); free(q); return 9; }
    size_t qh = 0, qt = 0; const int FAR = 1 << 28;
    for (size_t i = 0; i < n; i++) { if (map[i] == 'R' || map[i] == 'H') { D[i] = 0; q[qt++] = (int)i; } else D[i] = FAR; }
    while (qh < qt) { int i = q[qh++], x = i % W, y = i / W, nd = D[i] + 1;
        if (x > 0 && D[i - 1] > nd) { D[i - 1] = nd; q[qt++] = i - 1; } if (x + 1 < W && D[i + 1] > nd) { D[i + 1] = nd; q[qt++] = i + 1; }
        if (y > 0 && D[i - W] > nd) { D[i - W] = nd; q[qt++] = i - W; } if (y + 1 < H && D[i + W] > nd) { D[i + W] = nd; q[qt++] = i + W; } }
    if (ramp < 1) { ramp = 1; }
    if (scale < 1) { scale = 1; }
    for (size_t i = 0; i < n; i++) { lev[i] = 0; if (D[i] <= flat || amp <= 0) { continue; }
        if ((i % W) < 16 && (i / W) < 16) { continue; }   /* the page loader spawns the cursor from the glyph in the first 16 x 16 chunk (pc_generate_chunk): keep that corner FLAT so the cursor starts one level above the floor */
        double t = (double)(D[i] - flat) / (double)ramp; if (t > 1) t = 1; double s = t * t * (3 - 2 * t);
        double nz = 0.5 + 0.5 * pn_fbm2(seed, (double)(i % W) / scale, (double)(i / W) / scale, 4, 0.5); if (nz < 0) nz = 0; if (nz > 1) nz = 1;
        int L = (int)floor(amp * s * (0.12 + 0.88 * nz) + 0.5); if (L > RL_MAXLV) L = RL_MAXLV; if (L < 0) L = 0; lev[i] = (unsigned char)L; }
    for (int pass = 0; pass < 24; pass++) { int ch = 0;      /* relax: |level - neighbour| <= 1, sweeping forward then backward until nothing changes */
        for (size_t i = 0; i < n; i++) { int x = (int)(i % W); unsigned char m = lev[i];
            if (x > 0 && (unsigned)lev[i - 1] + 1 < m) { m = (unsigned char)(lev[i - 1] + 1); }
            if (i >= (size_t)W && (unsigned)lev[i - W] + 1 < m) { m = (unsigned char)(lev[i - W] + 1); }
            if (m != lev[i]) { lev[i] = m; ch = 1; } }
        for (size_t i = n; i-- > 0;) { int x = (int)(i % W); unsigned char m = lev[i];
            if (x + 1 < W && (unsigned)lev[i + 1] + 1 < m) { m = (unsigned char)(lev[i + 1] + 1); }
            if (i + W < n && (unsigned)lev[i + W] + 1 < m) { m = (unsigned char)(lev[i + W] + 1); }
            if (m != lev[i]) { lev[i] = m; ch = 1; } }
        if (!ch) break; }
    free(D); free(q); return 0;
}
#endif
