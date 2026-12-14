/* rmmc_decor_op - deterministic grass and flower placement for the rmmc island (2026-12-09). A PURE function of (cell x z, seed, DECOR rows, heightmap): no ledger, no clock, no state.
 *   rmmc_decor_op <decor.pdl> <terrain.heightmap> <biomes.pdl|-> list <cx> <cz> <radius> <seed>   one row `x z kind` per plant, z then x ascending, in the square |x-cx|<=r, |z-cz|<=r
 *   rmmc_decor_op <decor.pdl> <terrain.heightmap> <biomes.pdl|-> at <x> <z> <seed>               prints the kind or `none`
 * Inputs: DECOR | kind | ground_block | biome | density_per_1000 | min_level | rgb | note   (see decor.pdl);  RUN | z | x0 | n | ground_y | kind_top | kind_below | water_level  and META | width | height (terrain.heightmap);
 * TREE | name | cx | cy | ... of biomes.pdl (optional, `-` = none): the trunk cell (cx,cy) = (x,z) never holds a plant. '#' rows and other rows are ignored.
 * Rules: a cell is eligible only if it is on the heightmap, is not water (water_level > ground_y), is not stone or snow, is not a trunk cell, and the DECOR row's ground_block equals kind_top, its min_level <= ground_y and its biome matches
 * (any; plain = ground_y <= 5; hill = ground_y >= 6, ASSUMED). The matching rows share ONE roll r = hash % 1000: walking the rows in file order with a running sum of densities, the first row whose sum exceeds r wins. So at most one plant per cell.
 * hash = splitmix64(seed * 0x9E3779B97F4A7C15 ^ x * 0xBF58476D1CE4E5B9 ^ z * 0x94D049BB133111EB), roll = (hash >> 24) % 1000.
 * Exit 0 ok | 2 usage or bad input. Errors: one short line on stderr.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o rmmc_decor_op rmmc_decor_op.c
 * Test sabotage: -DDECOR_MUT_NO_GROUND ignores the ground_block rule (only for the harness negative control).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>

#define MAXW 256
#define MAXH 256
#define MAXD 32
#define MAXTR 512
#define NM 24
#define LINE 2048

typedef struct { char kind[NM], ground[NM], biome[NM]; int dens, minlv; } Decor;
typedef struct { signed char ground_y; signed char water; char top[NM]; unsigned char have; } Cell;

static Decor dec[MAXD];
static int nd;
static Cell grid[MAXH][MAXW];
static int trx[MAXTR], trz[MAXTR], ntr;
static int W = 216, H = 156;

static char *trim(char *s) {
    char *e;
    while (*s && isspace((unsigned char)*s)) s++;
    e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) e--;
    *e = 0;
    return s;
}
static int split(char *line, char **f, int cap) {
    int n = 0;
    f[n++] = line;
    for (char *p = line; *p; p++) if (*p == '|') { *p = 0; if (n >= cap) return -1; f[n++] = p + 1; }
    for (int i = 0; i < n; i++) f[i] = trim(f[i]);
    return n;
}
static int num(const char *s, long *o) {
    char *e;
    if (!s || !*s) return -1;
    *o = strtol(s, &e, 10);
    return *e ? -1 : 0;
}
static int bad(const char *m, const char *p) { fprintf(stderr, "rmmc_decor_op: %s %s\n", m, p); return 2; }

static int load_decor(const char *path) {
    FILE *in = fopen(path, "r");
    char line[LINE];
    if (!in) return bad("cannot open", path);
    while (fgets(line, sizeof line, in)) {
        char *f[16], *p = line;
        long d, m;
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p || *p == '#') continue;
        if (split(line, f, 16) < 0 || strcmp(f[0], "DECOR")) continue;
        if (!f[1] || !f[5] || !f[6]) { fclose(in); return bad("bad DECOR row in", path); }
        if (num(f[4], &d) || num(f[5], &m) || d < 0 || d > 1000) { fclose(in); return bad("bad DECOR number in", path); }
        if (nd >= MAXD) { fclose(in); return bad("too many DECOR rows in", path); }
        snprintf(dec[nd].kind, NM, "%s", f[1]); snprintf(dec[nd].ground, NM, "%s", f[2]); snprintf(dec[nd].biome, NM, "%s", f[3]);
        dec[nd].dens = (int)d; dec[nd].minlv = (int)m; nd++;
    }
    fclose(in);
    return nd ? 0 : bad("no DECOR rows in", path);
}

static int load_hm(const char *path) {
    FILE *in = fopen(path, "r");
    char line[LINE];
    int runs = 0;
    if (!in) return bad("cannot open", path);
    while (fgets(line, sizeof line, in)) {
        char *f[16], *p = line;
        long z, x0, n, gy, wl, w;
        while (*p && isspace((unsigned char)*p)) p++;
        if (!*p || *p == '#') continue;
        if (split(line, f, 16) < 2) continue;
        if (!strcmp(f[0], "META") && f[2] && !strcmp(f[1], "width") && !num(f[2], &w) && w > 0 && w <= MAXW) W = (int)w;
        if (!strcmp(f[0], "META") && f[2] && !strcmp(f[1], "height") && !num(f[2], &w) && w > 0 && w <= MAXH) H = (int)w;
        if (strcmp(f[0], "RUN")) continue;
        if (!f[7] || num(f[1], &z) || num(f[2], &x0) || num(f[3], &n) || num(f[4], &gy) || num(f[7], &wl)) { fclose(in); return bad("bad RUN row in", path); }
        if (z < 0 || z >= MAXH) continue;
        for (long x = x0; x < x0 + n; x++) {
            if (x < 0 || x >= MAXW) continue;
            Cell *c = &grid[z][x];
            c->have = 1; c->ground_y = (signed char)gy; c->water = (signed char)wl; snprintf(c->top, NM, "%s", f[5]);
        }
        runs++;
    }
    fclose(in);
    return runs ? 0 : bad("no RUN rows in", path);
}

static int load_trees(const char *path) {
    FILE *in;
    char line[LINE];
    if (!strcmp(path, "-")) return 0;
    in = fopen(path, "r");
    if (!in) return bad("cannot open", path);
    while (fgets(line, sizeof line, in)) {
        char *f[16];
        long x, z;
        if (split(line, f, 16) < 4 || strcmp(f[0], "TREE") || num(f[2], &x) || num(f[3], &z)) continue;
        if (ntr < MAXTR) { trx[ntr] = (int)x; trz[ntr] = (int)z; ntr++; }
    }
    fclose(in);
    return 0;
}

static uint64_t mix(uint64_t s) {
    s += 0x9E3779B97F4A7C15ULL;
    s = (s ^ (s >> 30)) * 0xBF58476D1CE4E5B9ULL;
    s = (s ^ (s >> 27)) * 0x94D049BB133111EBULL;
    return s ^ (s >> 31);
}

static const char *plant_at(long x, long z, long seed) {
    const Cell *c;
    int roll, sum = 0;
    if (x < 0 || z < 0 || x >= W || z >= H) return NULL;
    c = &grid[z][x];
    if (!c->have || c->water > c->ground_y) return NULL;
    if (!strcmp(c->top, "stone") || !strncmp(c->top, "snow", 4) || !strncmp(c->top, "water", 5)) return NULL;
    for (int i = 0; i < ntr; i++) if (trx[i] == x && trz[i] == z) return NULL;
    roll = (int)((mix((uint64_t)seed * 0x9E3779B97F4A7C15ULL ^ (uint64_t)x * 0xBF58476D1CE4E5B9ULL ^ (uint64_t)z * 0x94D049BB133111EBULL) >> 24) % 1000);
    for (int i = 0; i < nd; i++) {
        const Decor *d = &dec[i];
#ifndef DECOR_MUT_NO_GROUND
        if (strcmp(d->ground, c->top)) continue;
#endif
        if (c->ground_y < d->minlv) continue;
        if (!strcmp(d->biome, "plain") && c->ground_y > 5) continue;
        if (!strcmp(d->biome, "hill") && c->ground_y < 6) continue;
        sum += d->dens;
        if (roll < sum) return d->kind;
    }
    return NULL;
}

int main(int argc, char **argv) {
    long a, b, r, s;
    int rc;
    if (argc < 5) goto usage;
    if ((rc = load_decor(argv[1])) || (rc = load_hm(argv[2])) || (rc = load_trees(argv[3]))) return rc;
    if (!strcmp(argv[4], "list") && argc == 9 && !num(argv[5], &a) && !num(argv[6], &b) && !num(argv[7], &r) && !num(argv[8], &s) && r >= 0 && r <= 512) {
        for (long z = b - r; z <= b + r; z++) for (long x = a - r; x <= a + r; x++) {
            const char *k = plant_at(x, z, s);
            if (k) printf("%ld %ld %s\n", x, z, k);
        }
        return 0;
    }
    if (!strcmp(argv[4], "at") && argc == 8 && !num(argv[5], &a) && !num(argv[6], &b) && !num(argv[7], &s)) {
        const char *k = plant_at(a, b, s);
        puts(k ? k : "none");
        return 0;
    }
usage:
    fprintf(stderr, "usage: rmmc_decor_op <decor.pdl> <terrain.heightmap> <biomes.pdl|-> list <cx> <cz> <radius> <seed> | at <x> <z> <seed>\n");
    return 2;
}
