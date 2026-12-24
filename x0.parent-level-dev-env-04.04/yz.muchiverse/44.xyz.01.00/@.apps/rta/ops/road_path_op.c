/* road_path_op: route over the ROAD cells of a city grid and print a closed traffic LOOP (for traffic_loop_op). Prototype 2026-12-24.
 * Usage: road_path_op <grid.txt> <road glyphs> <loop id> <x,z> <x,z> [<x,z> ...]
 * grid.txt: glyph rows, north row first, column x, row z (a `#` first line is skipped). Each stop is snapped to the nearest road cell; consecutive stops (and last back to first) are joined by the SHORTEST 4-neighbour path over road cells (breadth first, ties: east, west, south, north).
 * Output (stdout): `# road_path_op <id> cells=<n> stops=<n>` then `LOOP | <id> | <x> | <z>` rows holding only the TURNING points (straight runs are merged), first row = first stop. The closing leg back to the first waypoint is implicit.
 * Exit 0 ok, 2 usage or bad input, 3 no route between two stops (nothing printed). Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o road_path_op road_path_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXG 512
static char grid[MAXG][MAXG + 2]; static int w, h; static const char *G;
static int road(int x, int z) { return x >= 0 && z >= 0 && x < w && z < h && grid[z][x] && strchr(G, grid[z][x]); }
static int px[MAXG * MAXG], pz[MAXG * MAXG], np; static int prev[MAXG * MAXG];
static int route(int sx, int sz, int tx, int tz, int append) {   /* BFS, appends cells after the start (or including it when !append) */
    for (int i = 0; i < w * h; i++) prev[i] = -2;
    int *q = malloc(sizeof(int) * (size_t)w * h); if (!q) return 0; int qh = 0, qt = 0; q[qt++] = sz * w + sx; prev[sz * w + sx] = -1;
    static const int dx[4] = { 1, -1, 0, 0 }, dz[4] = { 0, 0, 1, -1 };
    while (qh < qt) { int c = q[qh++]; int x = c % w, z = c / w; if (x == tx && z == tz) break; for (int d = 0; d < 4; d++) { int nx = x + dx[d], nz = z + dz[d]; if (!road(nx, nz) || prev[nz * w + nx] != -2) continue; prev[nz * w + nx] = c; q[qt++] = nz * w + nx; } }
    free(q); if (prev[tz * w + tx] == -2) return 0;
    int len = 0, cur = tz * w + tx; int tmp[MAXG * MAXG]; while (cur != -1) { tmp[len++] = cur; cur = prev[cur]; }
    for (int i = len - 1 - (append ? 1 : 0); i >= 0; i--) { px[np] = tmp[i] % w; pz[np] = tmp[i] / w; np++; } return 1;
}
int main(int argc, char **argv) {
    if (argc < 6) { fputs("usage: road_path_op <grid.txt> <road glyphs> <loop id> <x,z> <x,z> [...]\n", stderr); return 2; }
    G = argv[2]; FILE *f = fopen(argv[1], "r"); if (!f) return 2; char ln[700];
    while (fgets(ln, sizeof ln, f)) { int n = (int)strcspn(ln, "\r\n"); if (ln[0] == '#') continue; if (n > MAXG || h >= MAXG) { fclose(f); return 2; } memcpy(grid[h], ln, (size_t)n); if (!w) w = n; h++; }
    fclose(f); if (w < 1) return 2; int ns = argc - 4; if (ns < 2 || ns > 16) return 2; int sx[16], sz[16];
    for (int i = 0; i < ns; i++) { int x, z; if (sscanf(argv[4 + i], "%d,%d", &x, &z) != 2) return 2; int best = 1 << 30, bx = -1, bz = -1;
        for (int zz = 0; zz < h; zz++) for (int xx = 0; xx < w; xx++) if (road(xx, zz)) { int d = (xx - x) * (xx - x) + (zz - z) * (zz - z); if (d < best) { best = d; bx = xx; bz = zz; } }
        if (bx < 0) return 2;
        sx[i] = bx;
        sz[i] = bz;
    }
    for (int i = 0; i < ns; i++) { int j = (i + 1) % ns; if (!route(sx[i], sz[i], sx[j], sz[j], i > 0)) { fprintf(stderr, "road_path_op: no road route from stop %d to %d\n", i + 1, j + 1); return 3; } }
    if (np > 1 && px[np - 1] == px[0] && pz[np - 1] == pz[0]) np--;
    printf("# road_path_op %s cells=%d stops=%d\n", argv[3], np, ns);
    for (int i = 0; i < np; i++) { int a = (i + np - 1) % np, b = (i + 1) % np; int rev = (px[a] == px[b] && pz[a] == pz[b]); int turn = rev || !((px[a] == px[i] && px[i] == px[b]) || (pz[a] == pz[i] && pz[i] == pz[b])); if (i == 0 || turn) printf("LOOP | %s | %d | %d\n", argv[3], px[i], pz[i]); }
    return 0;
}
