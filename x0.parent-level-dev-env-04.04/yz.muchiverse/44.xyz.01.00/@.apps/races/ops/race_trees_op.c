/* race_trees_op - ROADSIDE TREES for a races page as GEOMETRY ROWS (2026-12-24, module "trees" of Grok's S1 plan, DELIVERY-2026-12-24k/MODULE-PLAN.md: the friend plants four tree kinds with a noise loop of 21500 tries, Riva.html line 1157; ours is a deterministic scatter with a density per 100 m of road, because a page keeps 12288 shapes).
 * Usage: race_trees_op <route.pdl> <geom3d.txt> <board_w> <board_h> [per100m = 12] [seed = 1] [road_width_m = 14] [clearance_m = road_width/2 + 3.5] [append]
 * Reads route.pdl (LEN, LOOP, S | i | x | z | yaw). Makes n = round(LEN / 100 * per100m) ATTEMPTS: attempt k hashes (seed, k) into a route sample, a side, a distance 0..140 m beyond the clearance and a 6 m jitter along the road, and a kind (60 percent pine = trunk + two cone-like crowns, 40 percent round = trunk + one crown). A tree is DROPPED (never moved) when it is inside the board margin of 3 cells or any route sample is nearer than the clearance, so no tree stands on or beside the tarmac; the same inputs give the same bytes. `append` adds to an existing geom3d.txt (the lamps) instead of replacing it.
 * Shapes are the loader's own rows (CYL | name | z0 | z1 | top | side | cx | cy | r | #rrggbb, cx = x - 0.5). Prints `attempts=<n> placed=<m> shapes=<s>`. Exit: 0 | 2 usage | 3 over the shape budget (12000) | 4 no route | 6 write failed. Case: race_trees. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_trees_op.+x ops/race_trees_op.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "race_relief.c"   /* rl_level_of: the hill letters */
#define MAXS 90000
static double sx[MAXS], sz[MAXS], sy[MAXS];
static unsigned h32(unsigned a, unsigned b) { unsigned x = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u); x ^= x >> 16; x *= 0x85EBCA6Bu; x ^= x >> 13; x *= 0xC2B2AE35u; x ^= x >> 16; return x; }
int main(int argc, char **argv) {
    if (argc < 5) { fputs("usage: race_trees_op <route.pdl> <geom3d.txt> <board_w> <board_h> [per100m] [seed] [road_width_m] [clearance_m] [append] [map.txt]\n", stderr); return 2; }
    int W = atoi(argv[3]), H = atoi(argv[4]); double per100 = argc > 5 ? atof(argv[5]) : 12.0; unsigned seed = argc > 6 ? (unsigned)atol(argv[6]) : 1u; double roadw = argc > 7 ? atof(argv[7]) : 14.0, clr = (argc > 8 && argv[8][0]) ? atof(argv[8]) : roadw / 2.0 + 3.5;   /* an EMPTY clearance means the default, never 0 (a 0 put trees on the tarmac in a first run) */
    int append = argc > 9 && !strcmp(argv[9], "append"); char *hmap = NULL;   /* arg 10: the desk map.txt, so trees stand ON the hills */
    if (argc > 10 && W >= 20 && H >= 20 && W <= 4096 && H <= 4096) { hmap = (char *)calloc((size_t)W * H, 1); FILE *mf = hmap ? fopen(argv[10], "r") : NULL; if (!mf) { fputs("race_trees_op: cannot read the map file\n", stderr); return 4; } char ml[8300]; int mr = 0; while (mr < H && fgets(ml, sizeof ml, mf)) { for (int mx = 0; mx < W && ml[mx] && ml[mx] != 0x0a; mx++) { hmap[(size_t)mr * W + mx] = ml[mx]; } mr++; } fclose(mf); }
    if (W < 20 || H < 20 || W > 4096 || H > 4096 || per100 < 0 || per100 > 200 || roadw < 2 || roadw > 60 || clr < 0 || clr > 200) { fputs("race_trees_op: bad board size, density, road width or clearance\n", stderr); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) return 4;
    char b[256]; int n = 0, loop = 1; double len = 0;
    while (fgets(b, sizeof b, f)) { int i; double x, z, y, v;
        if (sscanf(b, "S | %d | %lf | %lf | %lf", &i, &x, &z, &y) == 4 && i == n && n < MAXS) { sx[n] = x; sz[n] = z; sy[n] = y; n++; }
        else if (sscanf(b, "LOOP | %lf", &v) == 1) loop = v != 0;
        else if (sscanf(b, "LEN | %lf", &v) == 1) len = v; }
    fclose(f); if (n < 2 || len <= 0) return 4; (void)loop;
    long att = (long)floor(len / 100.0 * per100 + 0.5);
    if (att * 3 > 12000) { fprintf(stderr, "race_trees_op: %ld attempts can make up to %ld shapes, over the page budget of 12000 (lower per100m)\n", att, att * 3); return 3; }
    FILE *o = fopen(argv[2], append ? "a" : "w"); if (!o) return 6;
    if (!append) { const char *bn = strrchr(argv[1], 0x2f); fprintf(o, "# geom3d.txt: written by race_trees_op from %s (%.0f per 100 m, seed %u). Regenerate, do not hand-edit.\n", bn ? bn + 1 : argv[1], per100, seed); }
    long placed = 0, shapes = 0; double c2 = clr * clr;
    for (long k = 0; k < att; k++) {
        unsigned h = h32(seed, (unsigned)k), h2 = h32(h, 7u), h3 = h32(h, 11u), h4 = h32(h, 13u);
        int idx = (int)(h % (unsigned)n); double r = sy[idx] * M_PI / 180.0, nx = -sin(r), nz = cos(r), fx = cos(r), fz = sin(r), side = (h2 & 1u) ? 1.0 : -1.0;
        double off = clr + (double)((h2 >> 1) % 14001u) / 100.0, along = ((double)(h3 % 1201u) - 600.0) / 100.0;
        double px = sx[idx] + side * off * nx + along * fx, pz = sz[idx] + side * off * nz + along * fz;
        if (px < 3 || pz < 3 || px > W - 3 || pz > H - 3) continue;
        int bad = 0; for (int i = 0; i < n && !bad; i++) { double dx = sx[i] - px, dz = sz[i] - pz; if (dx * dx + dz * dz < c2) bad = 1; }
        if (bad) continue;
        placed++; double lift = 0; if (hmap) { int ix = (int)floor(px), iz = (int)floor(pz); if (ix >= 0 && iz >= 0 && ix < W && iz < H) { lift = (double)rl_level_of(hmap[(size_t)iz * W + ix]); } }   /* on a hill the tree stands on the column top: lift = the level of the map letter */
        int pine = (h4 % 10u) < 6u; double sc = 0.8 + (double)((h4 >> 4) % 50u) / 100.0, cx = px - 0.5, cy = pz - 0.5;
        if (pine) {
            fprintf(o, "GEO | CYL | tree%04ld_trunk | %.2f | %.2f | 1 | 1 | %.2f | %.2f | 0.25 | #5a3d24\n", placed, lift, lift + 1.6 * sc, cx, cy);
            fprintf(o, "GEO | CYL | tree%04ld_low | %.2f | %.2f | 1 | 1 | %.2f | %.2f | %.2f | #1f5a2b\n", placed, lift + 1.6 * sc, lift + 6.0 * sc, cx, cy, 1.7 * sc);
            fprintf(o, "GEO | CYL | tree%04ld_top | %.2f | %.2f | 1 | 1 | %.2f | %.2f | %.2f | #2a7036\n", placed, lift + 6.0 * sc, lift + 9.0 * sc, cx, cy, 0.9 * sc); shapes += 3;
        } else {
            fprintf(o, "GEO | CYL | tree%04ld_trunk | %.2f | %.2f | 1 | 1 | %.2f | %.2f | 0.3 | #6b4a2a\n", placed, lift, lift + 2.6 * sc, cx, cy);
            fprintf(o, "GEO | CYL | tree%04ld_crown | %.2f | %.2f | 1 | 1 | %.2f | %.2f | %.2f | #3c8a3c\n", placed, lift + 2.6 * sc, lift + 7.0 * sc, cx, cy, 2.3 * sc); shapes += 2; } }
    if (fclose(o)) return 6;
    printf("attempts=%ld placed=%ld shapes=%ld\n", att, placed, shapes); return 0;
}
