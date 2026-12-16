/* worldgen_op (2026-12-14): ONE reusable, seeded, deterministic, data-driven world generator. Presets are ROWS (worldgen_presets.pdl); nothing about a world is in this file.
 *   worldgen_op gen <presets.pdl> <preset> <out_dir> [seed=N] [hm=0|1] [features=0|1] [levels=0|1] [crop=x,z,w,h]
 *   worldgen_op noise <seed> <x> <y>        one octave of the value noise at a point (the harness checks the lattice by hand)
 *   worldgen_op list <presets.pdl>          preset names, one per line
 * Output files in <out_dir> (all rewritten, same seed = same bytes):
 *   terrain.heightmap  the exact format of rmmc_heightmap_op / vox_op load_heightmap: META width|height|shift, RUN | z | x | count | ground_y | kind_top | kind_below | water_level (-1 = dry).
 *                      vox limit is HMAX 256 columns: bigger worlds need crop=x,z,w,h (a WARN line is printed on stderr otherwise).  ground_y = level (0..maxh).
 *   height.pgm         P5 8-bit, one byte per column = level (so up to 255 levels)
 *   class.txt          one char per column: ~ deep sea, w shallow water/river/lake, b beach (sand), d bank sand, g grass, f forest-able grass, r rock, s snow
 *   features.pdl       CLASS legend; ISLAND|id|cx|cz|r  PEAK|id|x|z  RIVER|id|points|width0  RIVERPT|id|i|x|z|w  HARBOUR|id|x|z  SITE|id|x|z|w|d|level  MEADOW|id|x|z|w|d|level
 *                      ROAD|id|siteA|siteB|steps|maxslope  ROADPT|id|i|x|z  LEVEL|n|file|w|h|floor_cells|kind  STAIR|n|x|z|n+1|x2|z2
 *   level_<n>.txt      (levels=1) stacked underground floors, '#' wall '.' floor, caves (cellular automata) and dungeons (rooms and corridors), the biggest region only
 * Presets: PRESET|name|W|H|sea|maxh|seed   then LAYER|name|KIND|p1..p8 rows applied in order on a float field of LEVELS (see layer_apply for each KIND), then
 *   CLASSIFY|name|beach_w|rock_slope|rock_level|snow_level|forest_noise   FEATURES|name|site_w|site_d|site_slope|meadow_w|meadow_d|meadow_slope|max_each|roads   LEVELS|name|n|w|h|kind(cave|dungeon|mixed)|fill_pct|iters
 * Noise: 2D VALUE noise with a quintic fade (lattice value = ((ix*73856093 ^ iy*19349663 ^ seed*83492791) >> 11 & 1023) / 1023); fBm and ridged octaves double the frequency.
 * Exit: 0 ok, 2 usage / bad row (nothing written), 3 file error.   Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/worldgen_op.+x ops/worldgen_op.c -lm */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <ctype.h>
#include <sys/stat.h>

/* ---------- noise ---------- */
static double lat(int ix, int iy, uint32_t seed) { uint32_t h = (uint32_t)ix * 73856093u ^ (uint32_t)iy * 19349663u ^ seed * 83492791u; return (double)((h >> 11) & 1023u) / 1023.0; }
static double fade(double t) { return t * t * t * (t * (t * 6 - 15) + 10); }
static double vnoise(double x, double y, uint32_t seed) {
    double fx = floor(x), fy = floor(y); int ix = (int)fx, iy = (int)fy; double u = fade(x - fx), v = fade(y - fy);
    double a = lat(ix, iy, seed), b = lat(ix + 1, iy, seed), c = lat(ix, iy + 1, seed), d = lat(ix + 1, iy + 1, seed);
    return (a + (b - a) * u) + ((c + (d - c) * u) - (a + (b - a) * u)) * v; }
static double fbm(double x, double y, double period, int oct, double pers, uint32_t seed) {
    double s = 0, amp = 1, tot = 0, f = 1.0 / period; for (int o = 0; o < oct; o++) { s += amp * vnoise(x * f, y * f, seed + (uint32_t)o * 1013u); tot += amp; amp *= pers; f *= 2; } return s / tot; }
static double ridged(double x, double y, double period, int oct, double gain, uint32_t seed) {
    double s = 0, amp = 1, tot = 0, f = 1.0 / period; for (int o = 0; o < oct; o++) { double n = 1 - fabs(2 * vnoise(x * f, y * f, seed + (uint32_t)o * 1013u) - 1); s += amp * n * n; tot += amp; amp *= gain; f *= 2; } return s / tot; }

/* ---------- rng ---------- */
static uint64_t rs;
static uint32_t rnd(void) { rs += 0x9E3779B97F4A7C15ull; uint64_t z = rs; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (uint32_t)((z ^ (z >> 31)) >> 16); }
static double rndf(void) { return (rnd() & 0xFFFFu) / 65536.0; }
static int rndi(int n) { return n > 0 ? (int)(rnd() % (uint32_t)n) : 0; }

/* ---------- config ---------- */
#define MAXL 64
typedef struct { char kind[16]; double p[8]; } Layer;
static Layer LY[MAXL]; static int nly;
static int W, H, SEA, MAXH; static uint32_t SEED;
static double cl_beach = 3, cl_slope = 3, cl_rock = 40, cl_snow = 70, cl_forest = 0.5;
static double ft_sw = 10, ft_sd = 10, ft_ss = 1, ft_mw = 32, ft_md = 20, ft_ms = 2, ft_max = 12, ft_roads = 6;
static int lv_n, lv_w = 64, lv_h = 64, lv_fill = 45, lv_iter = 4; static char lv_kind[16] = "mixed";
static int have_preset;
static int split(char *line, char **f, int max) { int n = 0; char *s = line; while (n < max) { while (*s == ' ') s++; f[n++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; }
    for (int i = 0; i < n; i++) { char *e = f[i] + strlen(f[i]); while (e > f[i] && isspace((unsigned char)e[-1])) *--e = 0; } return n; }
static int load_cfg(const char *path, const char *name) {
    FILE *f = fopen(path, "r"); if (!f) return 3; char l[1024], *x[16]; int ln = 0;
    while (fgets(l, sizeof l, f)) { ln++; if (l[0] == '#' || l[0] == '\n') continue; int n = split(l, x, 16); if (n < 2 || strcmp(x[1], name)) continue;
        if (!strcmp(x[0], "PRESET") && n >= 7) { W = atoi(x[2]); H = atoi(x[3]); SEA = atoi(x[4]); MAXH = atoi(x[5]); SEED = (uint32_t)strtoul(x[6], 0, 10); have_preset = 1; }
        else if (!strcmp(x[0], "LAYER") && n >= 3) { if (nly >= MAXL) { fprintf(stderr, "worldgen_op: line %d: too many layers\n", ln); fclose(f); return 2; } Layer *y = &LY[nly++]; snprintf(y->kind, sizeof y->kind, "%s", x[2]); for (int i = 0; i < 8; i++) y->p[i] = i + 3 < n ? atof(x[i + 3]) : 0; }
        else if (!strcmp(x[0], "CLASSIFY") && n >= 7) { cl_beach = atof(x[2]); cl_slope = atof(x[3]); cl_rock = atof(x[4]); cl_snow = atof(x[5]); cl_forest = atof(x[6]); }
        else if (!strcmp(x[0], "FEATURES") && n >= 10) { ft_sw = atof(x[2]); ft_sd = atof(x[3]); ft_ss = atof(x[4]); ft_mw = atof(x[5]); ft_md = atof(x[6]); ft_ms = atof(x[7]); ft_max = atof(x[8]); ft_roads = atof(x[9]); }
        else if (!strcmp(x[0], "LEVELS") && n >= 8) { lv_n = atoi(x[2]); lv_w = atoi(x[3]); lv_h = atoi(x[4]); snprintf(lv_kind, sizeof lv_kind, "%s", x[5]); lv_fill = atoi(x[6]); lv_iter = atoi(x[7]); }
        else { fprintf(stderr, "worldgen_op: line %d: bad row %s\n", ln, x[0]); fclose(f); return 2; } }
    fclose(f); return have_preset ? 0 : 2; }

/* ---------- field ---------- */
static float *F; static short *WL;   /* F: level (float), WL: water level of a column (-1 dry) */
static unsigned char *RV;            /* 1 = river/lake column */
#define AT(x, y) F[(size_t)(y) * W + (x)]
static FILE *feat;
static double wst, wper; static uint32_t wseed;
static int nisl, nriv;
static void wsample(int x, int y, double *sx, double *sy) { *sx = x; *sy = y; if (wst > 0) { *sx += wst * (2 * vnoise(x / wper, y / wper, wseed) - 1); *sy += wst * (2 * vnoise(x / wper + 91.7, y / wper - 13.3, wseed + 7) - 1); } }
static double sstep(double t) { if (t < 0) t = 0; if (t > 1) t = 1; return t * t * (3 - 2 * t); }
static void islands(const Layer *l) {
    int n = (int)l->p[0]; double r = l->p[1] * W, edge = l->p[2], sep = l->p[3] * W, ht = l->p[4], ocean = l->p[5];
    if (n > 64) { n = 64; }
    double cx[64], cy[64]; int placed = 0, tries = 0;
    while (placed < n && tries < 20000) { double x = r * 0.7 + rndf() * (W - 1.4 * r), y = r * 0.7 + rndf() * (H - 1.4 * r); int ok = 1; for (int i = 0; i < placed; i++) if (hypot(x - cx[i], y - cy[i]) < sep) ok = 0;
        tries++; if (ok) { cx[placed] = x; cy[placed] = y; placed++; } if (tries % 2000 == 0) sep *= 0.9; }
    for (int i = 0; i < placed; i++) fprintf(feat, "ISLAND | %d | %d | %d | %d\n", nisl++, (int)cx[i], (int)cy[i], (int)r);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double sx, sy; wsample(x, y, &sx, &sy); double rough = 2 * fbm(sx, sy, r * 0.5, 3, 0.5, SEED + 555) - 1, m = 0;
        for (int i = 0; i < placed; i++) { double d = hypot(sx - cx[i], sy - cy[i]) / (r * (1 + edge * rough)); double mm = sstep(1 - d); if (mm > m) m = mm; }
        AT(x, y) += (float)(m * ht - (1 - m) * ocean); } }
static void rivers(const Layer *l) {
    int cnt = (int)l->p[0]; double wd = l->p[1], depth = l->p[2]; int tries = 6000, got = 0; int *px = malloc(5000 * sizeof(int)), *py = malloc(5000 * sizeof(int)); double *lv = malloc(5000 * sizeof(double));
    int sx[32], sy[32]; double sh[32]; int ns = 0;
    for (int t = 0; t < tries; t++) { int x = rndi(W), y = rndi(H); double h = AT(x, y); if (h < SEA + 6) continue; int ok = 1; for (int i = 0; i < ns; i++) if (hypot(x - sx[i], y - sy[i]) < W * 0.12) ok = 0; if (!ok) continue;
        if (ns < 32) { sx[ns] = x; sy[ns] = y; sh[ns] = h; ns++; } }
    /* highest seeds first */
    for (int i = 0; i < ns; i++) for (int j = i + 1; j < ns; j++) if (sh[j] > sh[i]) { double t = sh[i]; sh[i] = sh[j]; sh[j] = t; int a = sx[i]; sx[i] = sx[j]; sx[j] = a; a = sy[i]; sy[i] = sy[j]; sy[j] = a; }
    for (int s = 0; s < ns && got < cnt; s++) { int x = sx[s], y = sy[s], np = 0; px[np] = x; py[np] = y; np++;
        while (np < 5000) { double best = 1e9; int bx = x, by = y; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { if (!dx && !dy) continue; int nx = x + dx, ny = y + dy; if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                int seen = 0; for (int k = np > 60 ? np - 60 : 0; k < np; k++) if (px[k] == nx && py[k] == ny) { seen = 1; break; } if (seen) continue;
                double v = AT(nx, ny) + 0.01 * (dx && dy) + 0.003 * ((nx * 7 + ny * 13) % 5); if (v < best) { best = v; bx = nx; by = ny; } }
            if (bx == x && by == y) break; x = bx; y = by; px[np] = x; py[np] = y; np++; if (AT(x, y) <= SEA - 0.5 || x == 0 || y == 0 || x == W - 1 || y == H - 1) break; }
        if (np < 12) continue; double run = AT(px[0], py[0]);
        for (int i = 0; i < np; i++) { if (AT(px[i], py[i]) < run) run = AT(px[i], py[i]); lv[i] = run - 0.35 * (i / (double)np > 0 ? 1 : 0) * 0; if (i) lv[i] = fmin(lv[i], lv[i - 1]); }
        for (int i = 0; i < np; i++) { double w = wd * (0.35 + 0.65 * i / (double)np); int rr = (int)ceil(w); for (int dy = -rr; dy <= rr; dy++) for (int dx = -rr; dx <= rr; dx++) { int nx = px[i] + dx, ny = py[i] + dy; if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                double d = hypot(dx, dy); if (d > w) continue; double bed = lv[i] - depth * (1 - (d / w) * (d / w)); if (AT(nx, ny) > bed) AT(nx, ny) = (float)bed; if (d <= w * 0.6) RV[(size_t)ny * W + nx] = 1; } }
        fprintf(feat, "RIVER | %d | %d | %.1f\n", nriv, (np + 3) / 4, wd * 0.35); for (int i = 0; i < np; i += 4) fprintf(feat, "RIVERPT | %d | %d | %d | %d | %.1f\n", nriv, i / 4, px[i], py[i], wd * (0.35 + 0.65 * i / (double)np));
        nriv++; got++; }
    free(px); free(py); free(lv); }
static void lakes(const Layer *l) {
    int cnt = (int)l->p[0]; double r = l->p[1] * W, depth = l->p[2]; int got = 0;
    for (int t = 0; t < 4000 && got < cnt; t++) { int cx = (int)(r + rndf() * (W - 2 * r)), cy = (int)(r + rndf() * (H - 2 * r)); if (AT(cx, cy) < SEA + 4) continue;
        double rim = 1e9; for (int a = 0; a < 16; a++) { int x = cx + (int)(r * cos(a * 0.3927)), y = cy + (int)(r * sin(a * 0.3927)); double v = AT(x, y); if (v < rim) rim = v; } if (rim < SEA + 2) continue;
        int R = (int)ceil(r); for (int dy = -R; dy <= R; dy++) for (int dx = -R; dx <= R; dx++) { double d = hypot(dx, dy) / r; if (d >= 1) continue; int x = cx + dx, y = cy + dy; double bed = rim - 1 - depth * (1 - d * d); if (AT(x, y) > bed) AT(x, y) = (float)bed;
                if (d < 0.9) { RV[(size_t)y * W + x] = 2; WL[(size_t)y * W + x] = (short)floor(rim - 1); } }
        got++; } }
static void layer_apply(const Layer *l) {
    const double *p = l->p; const char *k = l->kind;
    if (!strcmp(k, "BASE")) { for (size_t i = 0; i < (size_t)W * H; i++) F[i] = (float)p[0]; }
    else if (!strcmp(k, "WARP")) { wst = p[0]; wper = p[1] > 1 ? p[1] : 1; wseed = SEED + 4242; }
    else if (!strcmp(k, "FBM")) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double sx, sy; wsample(x, y, &sx, &sy); AT(x, y) += (float)(p[0] * fbm(sx, sy, p[1], (int)p[2], p[3], SEED + 31)); } }
    else if (!strcmp(k, "RIDGED")) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double sx, sy; wsample(x, y, &sx, &sy); AT(x, y) += (float)(p[0] * ridged(sx, sy, p[1], (int)p[2], p[3], SEED + 77)); } }
    else if (!strcmp(k, "ISLANDS")) islands(l);
    else if (!strcmp(k, "RADIAL")) { double cx = p[0] * W, cy = p[1] * H, r = p[2] * W, edge = p[3], ht = p[4], oc = p[5]; fprintf(feat, "ISLAND | %d | %d | %d | %d\n", nisl++, (int)cx, (int)cy, (int)r);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double sx, sy; wsample(x, y, &sx, &sy); double rough = 2 * fbm(sx, sy, r * 0.5, 3, 0.5, SEED + 555) - 1, m = sstep(1 - hypot(sx - cx, sy - cy) / (r * (1 + edge * rough))); AT(x, y) += (float)(m * ht - (1 - m) * oc); } }
    else if (!strcmp(k, "MOUNTAIN")) { double cx = p[0] * W, cy = p[1] * H, r = p[2] * W, ht = p[3], rg = p[4]; static int npk; fprintf(feat, "PEAK | %d | %d | %d\n", npk++, (int)cx, (int)cy);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double sx, sy; wsample(x, y, &sx, &sy); double c = 1 - hypot(sx - cx, sy - cy) / r; if (c <= 0) continue; AT(x, y) += (float)(ht * c * c * (0.6 + rg * ridged(sx, sy, r / 3, 4, 0.5, SEED + 99)) + 0 * rg); } }
    else if (!strcmp(k, "CRATER")) { double cx = p[0] * W, cy = p[1] * H, r = p[2] * W, dp = p[3], st = p[4], rim = p[5];
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double t = hypot(x - cx, y - cy) / r; if (t < 1) { double prof = 1 - t * t; if (st > 0) prof = floor(prof * st + 0.5) / st; AT(x, y) -= (float)(dp * prof); } else if (t < 1.25) AT(x, y) += (float)(rim * sin((t - 1) / 0.25 * 3.14159265)); } }
    else if (!strcmp(k, "TERRACE")) { double st = p[0] > 1 ? p[0] : 1, str = p[1]; for (size_t i = 0; i < (size_t)W * H; i++) { double q = floor(F[i] / st + 0.5) * st; F[i] = (float)(F[i] + (q - F[i]) * str); } }
    else if (!strcmp(k, "PLATEAU")) { double lo = p[0], sq = p[1]; for (size_t i = 0; i < (size_t)W * H; i++) if (F[i] > lo) F[i] = (float)(lo + (F[i] - lo) * sq); }
    else if (!strcmp(k, "COAST")) { double w = p[0], fl = p[1]; for (size_t i = 0; i < (size_t)W * H; i++) if (F[i] > SEA - 1 && F[i] < SEA + w) { double t = (F[i] - SEA) / w; double tgt = SEA + 1 + t * 1.5; F[i] = (float)(F[i] + (tgt - F[i]) * fl); } }
    else if (!strcmp(k, "SMOOTH")) { int n = (int)p[0]; float *T = malloc((size_t)W * H * sizeof *T); for (int it = 0; it < n; it++) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { double s = 0; int c = 0; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int nx = x + dx, ny = y + dy; if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue; s += AT(nx, ny); c++; } T[(size_t)y * W + x] = (float)(s / c); } memcpy(F, T, (size_t)W * H * sizeof *T); } free(T); }
    else if (!strcmp(k, "VALLEY")) rivers(l);
    else if (!strcmp(k, "LAKE")) lakes(l);
    else { fprintf(stderr, "worldgen_op: unknown LAYER kind %s\n", k); exit(2); } }

/* ---------- classes + features ---------- */
static unsigned char *LV; static char *CL;
static int slope_at(int x, int y) { int m = 0, c = LV[(size_t)y * W + x]; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int nx = x + dx, ny = y + dy; if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue; int d = abs(LV[(size_t)ny * W + nx] - c); if (d > m) m = d; } return m; }
typedef struct { int x, z, w, d, lv; uint32_t key; } Cand;
static int cmpc(const void *a, const void *b) { uint32_t x = ((const Cand *)a)->key, y = ((const Cand *)b)->key; return x < y ? -1 : x > y; }
static int find_blocks(int bw, int bd, int slope, int cap, int sparse_min, Cand *out, int minlv) {
    (void)sparse_min; if (bw < 2) bw = 2; if (bd < 2) bd = 2; size_t cn = 0, capc = 1024; Cand *c = malloc(capc * sizeof *c);
    for (int z = 0; z + bd <= H; z += bd) for (int x = 0; x + bw <= W; x += bw) { int mn = 999, mx = -1, ok = 1;
        for (int j = 0; j < bd && ok; j++) for (int i = 0; i < bw; i++) { size_t q = (size_t)(z + j) * W + x + i; int v = LV[q]; if (v < minlv || WL[q] >= 0 || RV[q]) { ok = 0; break; } if (v < mn) mn = v; if (v > mx) mx = v; }
        if (ok && mx - mn <= slope) { if (cn == capc) { capc *= 2; c = realloc(c, capc * sizeof *c); } c[cn++] = (Cand){x, z, bw, bd, mn, (uint32_t)(x * 2654435761u ^ z * 40503u ^ SEED)}; } }
    qsort(c, cn, sizeof *c, cmpc); int n = 0; for (size_t i = 0; i < cn && n < cap; i++) out[n++] = c[i]; free(c); return n; }
typedef struct { int i; float d; } HN; static HN *hp; static int hn;
static void hpush(int i, float d) { int k = hn++; hp[k] = (HN){i, d}; while (k && hp[(k - 1) / 2].d > hp[k].d) { HN t = hp[k]; hp[k] = hp[(k - 1) / 2]; hp[(k - 1) / 2] = t; k = (k - 1) / 2; } }
static HN hpop(void) { HN r = hp[0]; hp[0] = hp[--hn]; int k = 0; for (;;) { int a = 2 * k + 1, b = a + 1, m = k; if (a < hn && hp[a].d < hp[m].d) m = a; if (b < hn && hp[b].d < hp[m].d) m = b; if (m == k) break; HN t = hp[k]; hp[k] = hp[m]; hp[m] = t; k = m; } return r; }
static void roads(const Cand *s, int ns, int maxr) {
    size_t N = (size_t)W * H; float *dist = malloc(N * sizeof *dist); int *prev = malloc(N * sizeof *prev); hp = malloc(N * 4 * sizeof *hp); int nr = 0;
    for (int b = 1; b < ns && nr < maxr; b++) { int a = 0; double bd = 1e18; for (int i = 0; i < b; i++) { double d = hypot(s[i].x - s[b].x, s[i].z - s[b].z); if (d < bd) { bd = d; a = i; } }
        for (size_t i = 0; i < N; i++) dist[i] = 1e30f; hn = 0; int src = (s[a].z + s[a].d / 2) * W + s[a].x + s[a].w / 2, dst = (s[b].z + s[b].d / 2) * W + s[b].x + s[b].w / 2; dist[src] = 0; prev[src] = -1; hpush(src, 0);
        while (hn) { HN t = hpop(); if (t.d > dist[t.i]) continue; if (t.i == dst) break; int x = t.i % W, y = t.i / W; static const int dx4[4] = {1, -1, 0, 0}, dy4[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; k++) { int nx = x + dx4[k], ny = y + dy4[k]; if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue; size_t q = (size_t)ny * W + nx; if (LV[q] < SEA + 1 || WL[q] >= 0 || RV[q]) continue;
                int sl = abs(LV[q] - LV[t.i]); float nd = t.d + 1 + 6.0f * sl * sl; if (nd < dist[q] && hn < (int)N * 4 - 1) { dist[q] = nd; prev[q] = t.i; hpush((int)q, nd); } } }
        if (dist[dst] > 1e29f) { fprintf(feat, "ROADFAIL | %d | %d | %d\n", nr, a, b); continue; }
        int steps = 0, ms = 0; for (int q = dst; q >= 0; q = prev[q]) { steps++; if (prev[q] >= 0) { int sl = abs(LV[q] - LV[prev[q]]); if (sl > ms) ms = sl; } }
        fprintf(feat, "ROAD | %d | %d | %d | %d | %d\n", nr, a, b, steps, ms); int i = 0; int *pt = malloc((size_t)steps * sizeof(int)); int k = steps; for (int q = dst; q >= 0; q = prev[q]) pt[--k] = q; for (i = 0; i < steps; i++) fprintf(feat, "ROADPT | %d | %d | %d | %d\n", nr, i, pt[i] % W, pt[i] / W); free(pt); nr++; }
    free(dist); free(prev); free(hp); }

/* ---------- underground levels ---------- */
static int regions_keep_biggest(char *g, int w, int h) {
    int *lab = calloc((size_t)w * h, sizeof(int)); int *st = malloc((size_t)w * h * sizeof(int)); int nl = 0, best = 0, bestn = 0, *cnt = calloc((size_t)w * h + 1, sizeof(int));
    for (int s = 0; s < w * h; s++) { if (g[s] != '.' || lab[s]) continue; nl++; int sp = 0; st[sp++] = s; lab[s] = nl; while (sp) { int q = st[--sp]; cnt[nl]++; int x = q % w, y = q / w; static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; k++) { int nx = x + dx[k], ny = y + dy[k]; if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue; int n2 = ny * w + nx; if (g[n2] == '.' && !lab[n2]) { lab[n2] = nl; st[sp++] = n2; } } } if (cnt[nl] > bestn) { bestn = cnt[nl]; best = nl; } }
    for (int s = 0; s < w * h; s++) if (g[s] == '.' && lab[s] != best) g[s] = '#';
    free(lab); free(st); free(cnt); return bestn; }
static void gen_cave(char *g, int w, int h) { for (int i = 0; i < w * h; i++) g[i] = (rndi(100) < lv_fill) ? '#' : '.'; char *t = malloc((size_t)w * h);
    for (int it = 0; it < lv_iter; it++) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int c = 0; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { if (!dx && !dy) continue; int nx = x + dx, ny = y + dy; if (nx < 0 || ny < 0 || nx >= w || ny >= h || g[ny * w + nx] == '#') c++; } t[y * w + x] = c >= 5 ? '#' : '.'; } memcpy(g, t, (size_t)w * h); }
    for (int x = 0; x < w; x++) g[x] = g[(h - 1) * w + x] = '#'; for (int y = 0; y < h; y++) g[y * w] = g[y * w + w - 1] = '#'; free(t); }
static void gen_dungeon(char *g, int w, int h) { memset(g, '#', (size_t)w * h); int cx[24], cy[24], n = 0;
    for (int t = 0; t < 120 && n < 16; t++) { int rw = 4 + rndi(7), rh = 4 + rndi(6), x = 1 + rndi(w - rw - 2), y = 1 + rndi(h - rh - 2), ok = 1; if (w < rw + 3 || h < rh + 3) continue;
        for (int j = y - 1; j < y + rh + 1 && ok; j++) for (int i = x - 1; i < x + rw + 1; i++) if (g[j * w + i] == '.') { ok = 0; break; } if (!ok) continue;
        for (int j = y; j < y + rh; j++) for (int i = x; i < x + rw; i++) g[j * w + i] = '.'; cx[n] = x + rw / 2; cy[n] = y + rh / 2; n++; }
    for (int i = 1; i < n; i++) { int x = cx[i - 1], y = cy[i - 1]; while (x != cx[i]) { g[y * w + x] = '.'; x += x < cx[i] ? 1 : -1; } while (y != cy[i]) { g[y * w + x] = '.'; y += y < cy[i] ? 1 : -1; } g[y * w + x] = '.'; } }
static void do_levels(const char *dir) {
    char *prev = NULL; int px = 0, py = 0; (void)px; (void)py;
    for (int n = 1; n <= lv_n; n++) { char *g = malloc((size_t)lv_w * lv_h); int cave = !strcmp(lv_kind, "cave") || (!strcmp(lv_kind, "mixed") && (n % 2 == 1)); if (cave) gen_cave(g, lv_w, lv_h); else gen_dungeon(g, lv_w, lv_h);
        int fl = regions_keep_biggest(g, lv_w, lv_h); char p[1400]; snprintf(p, sizeof p, "%s/level_%d.txt", dir, n); FILE *o = fopen(p, "w"); if (o) { for (int y = 0; y < lv_h; y++) { fwrite(g + y * lv_w, 1, (size_t)lv_w, o); fputc('\n', o); } fclose(o); }
        fprintf(feat, "LEVEL | %d | level_%d.txt | %d | %d | %d | %s\n", n, n, lv_w, lv_h, fl, cave ? "cave" : "dungeon");
        if (prev) { int sx, sy; do { sx = rndi(lv_w); sy = rndi(lv_h); } while (prev[sy * lv_w + sx] != '.'); int bx = -1, by = -1; double bd = 1e18; for (int y = 0; y < lv_h; y++) for (int x = 0; x < lv_w; x++) if (g[y * lv_w + x] == '.') { double d = hypot(x - sx, y - sy); if (d < bd) { bd = d; bx = x; by = y; } }
            fprintf(feat, "STAIR | %d | %d | %d | %d | %d | %d\n", n - 1, sx, sy, n, bx, by); free(prev); }
        prev = g; }
    free(prev); }

/* ---------- globe (equirectangular 2:1, noise sampled in 3D on the sphere so the longitude seam and the poles have no artefact) ---------- */
static double lat3(int ix, int iy, int iz, uint32_t s) { uint32_t h = (uint32_t)ix * 73856093u ^ (uint32_t)iy * 19349663u ^ (uint32_t)iz * 83492791u ^ s * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (double)(h & 1023u) / 1023.0; }
static double vn3(double x, double y, double z, uint32_t s) { double fx = floor(x), fy = floor(y), fz = floor(z); int ix = (int)fx, iy = (int)fy, iz = (int)fz; double u = fade(x - fx), v = fade(y - fy), w = fade(z - fz), r[2];
    for (int k = 0; k < 2; k++) { double a = lat3(ix, iy, iz + k, s), b = lat3(ix + 1, iy, iz + k, s), c = lat3(ix, iy + 1, iz + k, s), d = lat3(ix + 1, iy + 1, iz + k, s); double ab = a + (b - a) * u, cd = c + (d - c) * u; r[k] = ab + (cd - ab) * v; } return r[0] + (r[1] - r[0]) * w; }
static double fbm3(double x, double y, double z, int oct, double pers, uint32_t s) { double sum = 0, amp = 1, tot = 0; for (int o = 0; o < oct; o++) { sum += amp * vn3(x, y, z, s + (uint32_t)o * 1013u); tot += amp; amp *= pers; x *= 2; y *= 2; z *= 2; } return sum / tot; }
static double rid3(double x, double y, double z, int oct, uint32_t s) { double sum = 0, amp = 1, tot = 0; for (int o = 0; o < oct; o++) { double n = 1 - fabs(2 * vn3(x, y, z, s + (uint32_t)o * 1013u) - 1); sum += amp * n * n; tot += amp; amp *= 0.5; x *= 2; y *= 2; z *= 2; } return sum / tot; }
/* globe <out_dir> [radius=m | planet=planet_scale.pdl] [cell=2] [width=1024] [patch=512] [seed=N] [peak_frac=0.001] [wrap=1|0]   wrap=0 is the MUTATION: planar noise in (lon,lat), the seam shows. */
static int cmd_globe(int argc, char **argv) {
    const char *dir = argv[2]; double R = 6371000, cell = 2, pf = 0.001; int Wd = 1024, patch = 512, wrap = 1; uint32_t seed = 1; const char *planet = NULL;
    for (int i = 3; i < argc; i++) { if (!strncmp(argv[i], "radius=", 7)) R = atof(argv[i] + 7); else if (!strncmp(argv[i], "planet=", 7)) planet = argv[i] + 7; else if (!strncmp(argv[i], "cell=", 5)) cell = atof(argv[i] + 5); else if (!strncmp(argv[i], "width=", 6)) Wd = atoi(argv[i] + 6);
        else if (!strncmp(argv[i], "patch=", 6)) patch = atoi(argv[i] + 6); else if (!strncmp(argv[i], "seed=", 5)) seed = (uint32_t)strtoul(argv[i] + 5, 0, 10); else if (!strncmp(argv[i], "peak_frac=", 10)) pf = atof(argv[i] + 10); else if (!strncmp(argv[i], "wrap=", 5)) wrap = atoi(argv[i] + 5); else return 2; }
    if (planet) { FILE *f = fopen(planet, "r"); if (f) { char l[512]; while (fgets(l, sizeof l, f)) { if (l[0] == '#') continue; char lo[512]; size_t n = strlen(l); for (size_t i = 0; i <= n; i++) lo[i] = (char)tolower((unsigned char)l[i]); if (strstr(lo, "radius")) { char *b = strrchr(l, '|'); double v = atof(b ? b + 1 : l); if (v > 1000) { R = v; break; } } } fclose(f); } }
    if (Wd < 16 || Wd > 16384 || (Wd & 1) || patch < 8 || R < 1000 || cell <= 0) return 2; int Hd = Wd / 2; mkdir(dir, 0755);
    double relief = pf * R / cell; if (relief > 65000) relief = 65000; double sea = relief * 0.25; double period = R * 0.9, mper = R * 0.12;
    unsigned short *G = malloc((size_t)Wd * Hd * sizeof *G); if (!G) return 3; unsigned short mx = 0;
    for (int j = 0; j < Hd; j++) { double lat = M_PI / 2 - (j + 0.5) / Hd * M_PI; for (int i = 0; i < Wd; i++) { double lon = (i + 0.5) / Wd * 2 * M_PI - M_PI, c, m;
            if (wrap) { double px = cos(lat) * cos(lon), py = sin(lat), pz = cos(lat) * sin(lon); c = fbm3(px * R / period, py * R / period, pz * R / period, 5, 0.5, seed); m = rid3(px * R / mper, py * R / mper, pz * R / mper, 4, seed + 9); }
            else { c = fbm(lon * R, lat * R, period, 5, 0.5, seed); m = 1 - fabs(2 * vnoise(lon * R / mper, lat * R / mper, seed + 9) - 1); }
            double land = sstep((c - 0.5) / 0.15), v = sea + (c - 0.5) * relief * 0.5 + land * m * m * relief * 0.7; if (v < 0) v = 0; if (v > 65535) v = 65535; G[(size_t)j * Wd + i] = (unsigned short)v; if (G[(size_t)j * Wd + i] > mx) mx = G[(size_t)j * Wd + i]; } }
    char p[1400]; snprintf(p, sizeof p, "%s/globe.pgm", dir); FILE *o = fopen(p, "wb"); if (!o) return 3; fprintf(o, "P5\n%d %d\n65535\n", Wd, Hd); for (size_t k = 0; k < (size_t)Wd * Hd; k++) { fputc(G[k] >> 8, o); fputc(G[k] & 255, o); } fclose(o);
    int pw = Wd / patch + (Wd % patch ? 1 : 0), ph = Hd / patch + (Hd % patch ? 1 : 0), np = 0; snprintf(p, sizeof p, "%s/patches.pdl", dir); FILE *pl = fopen(p, "w"); if (!pl) return 3;
    fprintf(pl, "# worldgen_op globe: R=%.0f m cell=%.2f m width=%d height=%d patch=%d sea_level=%.0f peak_levels=%.0f (1 cell = %.2f m, 1 level = %.2f m); one PATCH row per file, named by the lat/long of its centre\n", R, cell, Wd, Hd, patch, sea, relief, cell, cell);
    for (int pj = 0; pj < ph; pj++) for (int pi = 0; pi < pw; pi++) { int x0 = pi * patch, y0 = pj * patch, w = x0 + patch > Wd ? Wd - x0 : patch, h = y0 + patch > Hd ? Hd - y0 : patch;
        double clat = 90.0 - (y0 + h / 2.0) / Hd * 180.0, clon = (x0 + w / 2.0) / Wd * 360.0 - 180.0; char nm[96]; snprintf(nm, sizeof nm, "p_%c%02d_%c%03d.pgm", clat >= 0 ? 'N' : 'S', (int)fabs(clat), clon >= 0 ? 'E' : 'W', (int)fabs(clon));
        snprintf(p, sizeof p, "%s/%s", dir, nm); o = fopen(p, "wb"); if (!o) return 3; fprintf(o, "P5\n%d %d\n65535\n", w, h); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { unsigned short v = G[(size_t)(y0 + y) * Wd + x0 + x]; fputc(v >> 8, o); fputc(v & 255, o); } fclose(o);
        fprintf(pl, "PATCH | %s | %d | %d | %d | %d | %.3f | %.3f\n", nm, x0, y0, w, h, clat, clon); np++; }
    fclose(pl);
    double edge = 0, inner = 0; for (int j = 0; j < Hd; j++) { edge += abs((int)G[(size_t)j * Wd] - (int)G[(size_t)j * Wd + Wd - 1]); for (int i = 0; i + 1 < Wd; i++) inner += abs((int)G[(size_t)j * Wd + i] - (int)G[(size_t)j * Wd + i + 1]); }
    edge /= Hd; inner /= (double)Hd * (Wd - 1); printf("globe R=%.0f width=%d height=%d patches=%d maxlevel=%d edge=%.2f inner=%.2f seam=%s\n", R, Wd, Hd, np, mx, edge, inner, edge <= 2 * inner + 1 ? "OK" : "BROKEN"); free(G); return 0; }
/* desk <gen_dir> <template_desk> <desk_dir> [vscale=S] [crop=x,z,w,h]: turn a generated world into the files of a title-screen page desk (map.txt glyph = level, cells.txt tiles by class, legend.txt, extrusion.pdl);
 * the template desk supplies the SLOT rows, atlas (cells.rgba, cells.marker) and header lines. Levels above 60 (glyph limit 0-9 A-Z a b d-z) are scaled by 60/maxlevel unless vscale is given. Prints  desk w=<> h=<> vscale=<> sea=<>  */
static int cmd_desk(int argc, char **argv) {
    const char *gd = argv[2], *td = argv[3], *dd = argv[4]; double vs = -1; int crop = 0, cx0 = 0, cz0 = 0, cw = 0, ch = 0;
    for (int i = 5; i < argc; i++) { if (!strncmp(argv[i], "vscale=", 7)) vs = atof(argv[i] + 7); else if (!strncmp(argv[i], "crop=", 5)) { if (sscanf(argv[i] + 5, "%d,%d,%d,%d", &cx0, &cz0, &cw, &ch) != 4) return 2; crop = 1; } else return 2; }
    char p[1500], l[2048]; snprintf(p, sizeof p, "%s/height.pgm", gd); FILE *f = fopen(p, "rb"); if (!f) return 3; int w, h, mv; if (fscanf(f, "P5 %d %d %d", &w, &h, &mv) != 3) { fclose(f); return 3; } fgetc(f);
    unsigned char *lv = malloc((size_t)w * h); if (fread(lv, 1, (size_t)w * h, f) != (size_t)w * h) { fclose(f); return 3; } fclose(f);
    char *cl = malloc((size_t)w * h); snprintf(p, sizeof p, "%s/class.txt", gd); f = fopen(p, "r"); if (!f) return 3; for (int y = 0; y < h; y++) { if (!fgets(l, sizeof l, f)) { fclose(f); return 3; } memcpy(cl + (size_t)y * w, l, (size_t)w); } fclose(f);
    int sea = 10; snprintf(p, sizeof p, "%s/features.pdl", gd); f = fopen(p, "r"); if (f) { if (fgets(l, sizeof l, f)) { char *s = strstr(l, " sea "); if (s) sea = atoi(s + 5); } fclose(f); }
    int mxl = 0; for (size_t i = 0; i < (size_t)w * h; i++) if (lv[i] > mxl) mxl = lv[i]; if (vs < 0) vs = mxl > 60 ? 60.0 / mxl : 1.0;
    int x0 = 0, z0 = 0, ow = w, oh = h; if (crop) { x0 = cx0; z0 = cz0; ow = cw; oh = ch; if (x0 < 0 || z0 < 0 || ow < 1 || oh < 1 || x0 + ow > w || z0 + oh > h) return 2; }
    mkdir(dd, 0755); static const char HG[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabdefghijklmnopqrstuvwxyz";
    snprintf(p, sizeof p, "%s/map.txt", dd); FILE *fm = fopen(p, "w"); snprintf(p, sizeof p, "%s/cells.txt", dd); FILE *fc = fopen(p, "w"); if (!fm || !fc) return 3;
    snprintf(p, sizeof p, "%s/cells.txt", td); f = fopen(p, "r"); if (!f) return 3; while (fgets(l, sizeof l, f)) { if (!strncmp(l, "width=", 6)) fprintf(fc, "width=%d\n", ow); else if (!strncmp(l, "height=", 7)) fprintf(fc, "height=%d\n", oh); else { fputs(l, fc); if (!strcmp(l, "cells\n")) break; } } fclose(f);
    for (int y = 0; y < oh; y++) { for (int x = 0; x < ow; x++) { size_t q = (size_t)(y + z0) * w + x + x0; char c = cl[q]; int hh = lv[q]; if (c == '~' || c == 'w') hh = lv[q] < sea ? sea : lv[q] + 1; int g = (int)floor(hh * vs + 0.5); if (g > 60) g = 60; if (g < 0) g = 0;
            int top = 1, side = 2; switch (c) { case '~': top = side = 9; break; case 'w': top = side = 8; break; case 'b': case 'd': top = 5; side = 14; break; case 'r': top = side = 4; break; case 's': top = 6; side = 7; break; default: break; }
            fputc(HG[g], fm); fprintf(fc, "%s%d,%d,3", x ? " " : "", top, side); } fputc('\n', fm); fputc('\n', fc); }
    fclose(fm); fclose(fc);
    snprintf(p, sizeof p, "%s/legend.txt", td); f = fopen(p, "r"); snprintf(p, sizeof p, "%s/legend.txt", dd); FILE *o = fopen(p, "w"); if (!f || !o) return 3; while (fgets(l, sizeof l, f)) if (strncmp(l, "GLYPH", 5)) fputs(l, o); fclose(f);
    fprintf(o, "GLYPH | c | 0 | -1\n"); for (int g = 0; g <= 60; g++) fprintf(o, "GLYPH | %c | %d | %d\n", HG[g], g, g); fclose(o);
    snprintf(p, sizeof p, "%s/extrusion.pdl", td); f = fopen(p, "r"); snprintf(p, sizeof p, "%s/extrusion.pdl", dd); o = fopen(p, "w"); if (!f || !o) return 3; while (fgets(l, sizeof l, f)) if (strncmp(l, "EXTRUDE", 7)) fputs(l, o); fclose(f);
    fprintf(o, "EXTRUDE      | c                  | -1\n"); for (int g = 0; g <= 60; g++) fprintf(o, "EXTRUDE      | %-18c | %d\n", HG[g], g); fclose(o);
    snprintf(p, sizeof p, "%s/step_up.txt", dd); o = fopen(p, "w"); if (o) { fputs("2\n", o); fclose(o); } snprintf(p, sizeof p, "%s/blocked_glyphs.txt", dd); o = fopen(p, "w"); if (o) fclose(o);
    snprintf(p, sizeof p, "%s/events.txt", dd); o = fopen(p, "w"); if (o) fclose(o);
    printf("desk w=%d h=%d vscale=%.4f sea=%d maxlevel=%d\n", ow, oh, vs, sea, mxl); free(lv); free(cl); return 0; }
/* preview <gen_dir> <out.ppm>: a PLAN VIEW (class colours x hillshade) of a generated world, for a quick look without the 3D engine (this is NOT the engine render). */
static int cmd_preview(char **argv) {
    char p[1500], l[4096]; snprintf(p, sizeof p, "%s/height.pgm", argv[2]); FILE *f = fopen(p, "rb"); if (!f) return 3; int w, h, mv; if (fscanf(f, "P5 %d %d %d", &w, &h, &mv) != 3) return 3; fgetc(f);
    unsigned char *lv = malloc((size_t)w * h); if (fread(lv, 1, (size_t)w * h, f) != (size_t)w * h) return 3; fclose(f); char *cl = malloc((size_t)w * h);
    snprintf(p, sizeof p, "%s/class.txt", argv[2]); f = fopen(p, "r"); if (!f) return 3; for (int y = 0; y < h; y++) { if (!fgets(l, sizeof l, f)) return 3; memcpy(cl + (size_t)y * w, l, (size_t)w); } fclose(f);
    FILE *o = fopen(argv[3], "wb"); if (!o) return 3; fprintf(o, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { size_t q = (size_t)y * w + x; int r, g, b; switch (cl[q]) { case '~': r = 10; g = 40; b = 110; break; case 'w': r = 40; g = 110; b = 190; break; case 'b': case 'd': r = 220; g = 205; b = 140; break; case 'f': r = 40; g = 120; b = 50; break; case 'r': r = 120; g = 115; b = 110; break; case 's': r = 245; g = 245; b = 250; break; default: r = 110; g = 170; b = 70; }
        int sh = (x + 1 < w ? lv[q + 1] : lv[q]) - (y + 1 < h ? lv[q + w] : lv[q]); double k = 1.0 + 0.08 * sh; if (cl[q] == '~' || cl[q] == 'w') k = 0.85 + 0.15 * lv[q] / 12.0; r = (int)(r * k); g = (int)(g * k); b = (int)(b * k); if (r > 255) r = 255; if (g > 255) g = 255; if (b > 255) b = 255; if (r < 0) r = 0; if (g < 0) g = 0; if (b < 0) b = 0;
        fputc(r, o); fputc(g, o); fputc(b, o); }
    fclose(o); return 0; }
/* ---------- main ---------- */
static const char *kt_of(char c) { switch (c) { case 'b': case 'd': return "sand"; case 'r': return "stone"; case 's': return "snow"; default: return "grass_top"; } }
static const char *kb_of(char c) { switch (c) { case 'b': case 'd': return "sandstone"; case 'r': case 's': return "stone"; default: return "grass_side"; } }
static int cmd_gen(int argc, char **argv) {
    const char *dir = argv[4]; int hm = 1, ftr = 1, lvl = 1, crop = 0, cx0 = 0, cz0 = 0, cw = 0, ch = 0; long seed_ovr = -1;
    for (int i = 5; i < argc; i++) { if (!strncmp(argv[i], "seed=", 5)) seed_ovr = atol(argv[i] + 5); else if (!strncmp(argv[i], "hm=", 3)) hm = atoi(argv[i] + 3); else if (!strncmp(argv[i], "features=", 9)) ftr = atoi(argv[i] + 9);
        else if (!strncmp(argv[i], "levels=", 7)) lvl = atoi(argv[i] + 7); else if (!strncmp(argv[i], "crop=", 5)) { if (sscanf(argv[i] + 5, "%d,%d,%d,%d", &cx0, &cz0, &cw, &ch) != 4) return 2; crop = 1; } else return 2; }
    int rc = load_cfg(argv[2], argv[3]); if (rc) { fprintf(stderr, "worldgen_op: cannot load preset %s from %s\n", argv[3], argv[2]); return rc; }
    if (W < 8 || H < 8 || W > 8192 || H > 8192 || MAXH < 1 || MAXH > 255 || SEA < 1 || SEA >= MAXH) { fprintf(stderr, "worldgen_op: bad PRESET numbers\n"); return 2; }
    if (seed_ovr >= 0) SEED = (uint32_t)seed_ovr; rs = (uint64_t)SEED * 2654435761u + 12345; mkdir(dir, 0755);
    size_t N = (size_t)W * H; F = calloc(N, sizeof *F); WL = malloc(N * sizeof *WL); RV = calloc(N, 1); LV = malloc(N); CL = malloc(N); if (!F || !WL || !RV || !LV || !CL) return 3; for (size_t i = 0; i < N; i++) WL[i] = -1;
    char p[1400]; snprintf(p, sizeof p, "%s/features.pdl", dir); feat = fopen(p, "w"); if (!feat) return 3;
    fprintf(feat, "# worldgen_op features: preset %s seed %u size %dx%d sea %d maxh %d (GENERATED, a projection of the preset rows)\n", argv[3], SEED, W, H, SEA, MAXH);
    fprintf(feat, "CLASS | ~ | deep sea | -\nCLASS | w | shallow water, river, lake | -\nCLASS | b | beach | sand\nCLASS | d | river bank sand | sand\nCLASS | g | grass | grass_top\nCLASS | f | forest-able grass | grass_top\nCLASS | r | rock | stone\nCLASS | s | snow | snow\n");
    for (int i = 0; i < nly; i++) layer_apply(&LY[i]);
    for (size_t i = 0; i < N; i++) { double v = F[i]; if (v < 0) v = 0; if (v > MAXH) v = MAXH; LV[i] = (unsigned char)floor(v + 0.5); }
    for (size_t i = 0; i < N; i++) { if (WL[i] < 0 && RV[i] == 1) WL[i] = (short)(LV[i] + 1); if (WL[i] < 0 && LV[i] < SEA) WL[i] = (short)SEA; }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { size_t q = (size_t)y * W + x; char c; int lv = LV[q];
        if (WL[q] >= 0) c = (LV[q] < SEA - 4 && RV[q] == 0) ? '~' : 'w';
        else { int sl = slope_at(x, y); if (lv >= cl_snow) c = 's'; else if (lv >= cl_rock || sl > cl_slope) c = 'r'; else if (lv <= SEA + cl_beach) c = 'b'; else c = (fbm(x, y, 18, 3, 0.5, SEED + 888) > cl_forest && sl <= 2) ? 'f' : 'g'; }
        CL[q] = c; }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { size_t q = (size_t)y * W + x; if (CL[q] == 'g' || CL[q] == 'f') { int nb = 0; for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int nx = x + dx, ny = y + dy; if (nx >= 0 && ny >= 0 && nx < W && ny < H && RV[(size_t)ny * W + nx]) nb = 1; } if (nb) CL[q] = 'd'; } }
    long land = 0; int mx = 0; for (size_t i = 0; i < N; i++) { if (WL[i] < 0) land++; if (LV[i] > mx) mx = LV[i]; }
    int nh = 0, nsite = 0, nmead = 0, nroad = 0;
    if (ftr) { Cand sites[256], mead[256]; int cap = (int)ft_max > 255 ? 255 : (int)ft_max;
        static int hx[64], hz[64]; static const int ddx[8] = {1, -1, 0, 0, 1, 1, -1, -1}, ddy[8] = {0, 0, 1, -1, 1, -1, 1, -1};
        for (int y = 2; y < H - 2; y += 4) for (int x = 2; x < W - 2 && nh < 64; x += 4) { size_t q = (size_t)y * W + x; if (WL[q] >= 0 || LV[q] < SEA || LV[q] > SEA + 2) continue; int near = 0; for (int i = 0; i < nh; i++) if (abs(hx[i] - x) + abs(hz[i] - y) < 24) near = 1; if (near) continue;
            for (int k = 0; k < 8; k++) { int ok = 1, ex = x, ey = y; for (int s = 1; s <= 8; s++) { ex = x + ddx[k] * s; ey = y + ddy[k] * s; if (ex < 0 || ey < 0 || ex >= W || ey >= H || WL[(size_t)ey * W + ex] < 0) { ok = 0; break; } }
                if (ok && LV[(size_t)ey * W + ex] + 3 <= SEA) { hx[nh] = x; hz[nh] = y; nh++; fprintf(feat, "HARBOUR | %d | %d | %d\n", nh - 1, x, y); break; } } }
        nsite = find_blocks((int)ft_sw, (int)ft_sd, (int)ft_ss, cap, 0, sites, SEA + 2); for (int i = 0; i < nsite; i++) fprintf(feat, "SITE | %d | %d | %d | %d | %d | %d\n", i, sites[i].x, sites[i].z, sites[i].w, sites[i].d, sites[i].lv);
        nmead = find_blocks((int)ft_mw, (int)ft_md, (int)ft_ms, cap, 0, mead, SEA + 2); for (int i = 0; i < nmead; i++) fprintf(feat, "MEADOW | %d | %d | %d | %d | %d | %d\n", i, mead[i].x, mead[i].z, mead[i].w, mead[i].d, mead[i].lv);
        if (nsite > 1 && ft_roads > 0) { roads(sites, nsite > 12 ? 12 : nsite, (int)ft_roads); nroad = (int)ft_roads; } }
    if (lvl && lv_n > 0) do_levels(dir);
    fclose(feat);
    snprintf(p, sizeof p, "%s/height.pgm", dir); FILE *o = fopen(p, "wb"); if (!o) return 3; fprintf(o, "P5\n%d %d\n255\n", W, H); fwrite(LV, 1, N, o); fclose(o);
    snprintf(p, sizeof p, "%s/class.txt", dir); o = fopen(p, "w"); if (!o) return 3; for (int y = 0; y < H; y++) { fwrite(CL + (size_t)y * W, 1, (size_t)W, o); fputc('\n', o); } fclose(o);
    long runs = 0;
    if (hm) { int x0 = 0, z0 = 0, w = W, h = H; if (crop) { x0 = cx0; z0 = cz0; w = cw; h = ch; if (x0 < 0 || z0 < 0 || w < 1 || h < 1 || x0 + w > W || z0 + h > H) return 2; } else if (W > 256 || H > 256) fprintf(stderr, "WARN: vox HMAX is 256 columns, this heightmap is %dx%d: use crop=x,z,w,h\n", W, H);
        snprintf(p, sizeof p, "%s/terrain.heightmap.tmp", dir); o = fopen(p, "w"); if (!o) return 3;
        fprintf(o, "# terrain.heightmap - GENERATED by worldgen_op (preset %s seed %u). Format: @.apps/vox/ops/vox_op.c load_heightmap.\nMETA | width | %d\nMETA | height | %d\nMETA | shift | 0\n", argv[3], SEED, w, h);
        for (int z = 0; z < h; z++) for (int x = 0; x < w; ) { size_t q = (size_t)(z + z0) * W + x + x0; int e = x + 1; char c = CL[q]; int wl = WL[q], lv = LV[q];
            int wet = wl >= 0; while (e < w) { size_t q2 = (size_t)(z + z0) * W + e + x0; if (CL[q2] != c || WL[q2] != wl || LV[q2] != lv) break; e++; }
            fprintf(o, "RUN | %d | %d | %d | %d | %s | %s | %d\n", z, x, e - x, lv, wet ? "sand" : kt_of(c), wet ? "sand" : kb_of(c), wl); runs++; x = e; }
        if (fclose(o)) return 3; char p2[1400]; snprintf(p2, sizeof p2, "%s/terrain.heightmap", dir); if (rename(p, p2)) return 3; }
    printf("worldgen W=%d H=%d seed=%u land=%ld maxlevel=%d islands=%d rivers=%d harbours=%d sites=%d meadows=%d roads=%d levels=%d runs=%ld\n", W, H, SEED, land, mx, nisl, nriv, nh, nsite, nmead, nroad, lvl ? lv_n : 0, runs);
    return 0; }
int main(int argc, char **argv) {
    if (argc >= 5 && !strcmp(argv[1], "gen")) return cmd_gen(argc, argv);
    if (argc == 5 && !strcmp(argv[1], "noise")) { printf("%.4f\n", vnoise(atof(argv[3]), atof(argv[4]), (uint32_t)strtoul(argv[2], 0, 10))); return 0; }
    if (argc == 4 && !strcmp(argv[1], "preview")) return cmd_preview(argv);
    if (argc >= 5 && !strcmp(argv[1], "desk")) return cmd_desk(argc, argv);
    if (argc >= 3 && !strcmp(argv[1], "globe")) return cmd_globe(argc, argv);
    if (argc == 3 && !strcmp(argv[1], "list")) { FILE *f = fopen(argv[2], "r"); if (!f) return 3; char l[1024], *x[4]; while (fgets(l, sizeof l, f)) if (!strncmp(l, "PRESET", 6)) { if (split(l, x, 4) >= 2) puts(x[1]); } fclose(f); return 0; }
    fprintf(stderr, "usage: worldgen_op gen <presets.pdl> <preset> <out_dir> [seed=N] [hm=0|1] [features=0|1] [levels=0|1] [crop=x,z,w,h] | noise <seed> <x> <y> | list <presets.pdl>\n"); return 2; }
