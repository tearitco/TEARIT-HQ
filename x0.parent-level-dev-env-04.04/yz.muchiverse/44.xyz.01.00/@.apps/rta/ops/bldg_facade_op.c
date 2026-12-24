/* bldg_facade_op: windows on the facades of the extruded buildings of a city desk, as engine voxedit rows (glass blocks).
 * Human scale: 1 block = 1 m, a storey = STOREY blocks. Generated from the map and a style file, never hand-placed.
 * Usage: bldg_facade_op <map.txt> <extrusion.pdl> <style.pdl> <out voxedit.txt>
 * map.txt: glyph grid, north row first, column = x, row = z. extrusion.pdl: `EXTRUDE | <glyph> | <levels>`.
 * style.pdl keys: STOREY, BUILDING (glyph string), SLOT, SHAPE, WINDOW_PITCH, SHOP_PITCH, ROWS_MAX.
 * Rules: facade cell = building cell with a non-building 4-neighbour; corner = two or more such neighbours (no glass).
 *   Upper storeys s=1..nst-1: non-corner facade cell with (x+z)%WINDOW_PITCH==0 gets glass at levels s*STOREY+1 and +2.
 *   Ground storey (H >= STOREY): (x+z)%SHOP_PITCH==0 gets glass at levels 1 and 2.
 * Output: `x z level slot shape` rows sorted by level, z, x. stdout: rows=<n> facade_cells=<n> buildings_cells=<n>.
 * Exit 0 ok (also when rows are capped, a note goes to stderr), 2 usage or bad input, 6 write failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o bldg_facade_op bldg_facade_op.c
 * Written by the supervisor (claude) 2026-12-24 after the free worker produced no file in 7 minutes; same spec as its TASK.md. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXG 512
static char grid[MAXG][MAXG + 2]; static int gh_[256]; static int w, h;
typedef struct { int x, z, l; } Row;
static int cmp(const void *a, const void *b) { const Row *p = a, *q = b; if (p->l != q->l) return p->l - q->l; if (p->z != q->z) return p->z - q->z; return p->x - q->x; }
static int bld(const char *B, int x, int z) { if (x < 0 || z < 0 || x >= w || z >= h) return 0; unsigned char g = (unsigned char)grid[z][x]; return g && strchr(B, g) && gh_[g] >= 1; }
int main(int argc, char **argv) {
    if (argc != 5) { fputs("usage: bldg_facade_op <map.txt> <extrusion.pdl> <style.pdl> <out>\n", stderr); return 2; }
    int storey = 3, slot = 1, shape = 6, wp = 3, sp = 4, rmax = 16000; char B[64] = "";
    FILE *f = fopen(argv[3], "r"); if (!f) return 2; char ln[700];
    while (fgets(ln, sizeof ln, f)) { char k[40], v[300]; if (ln[0] == '#') continue; if (sscanf(ln, " %39[^ |] | %299[^\r\n]", k, v) != 2) continue;
        if (!strcmp(k, "STOREY")) storey = atoi(v); else if (!strcmp(k, "SLOT")) slot = atoi(v); else if (!strcmp(k, "SHAPE")) shape = atoi(v); else if (!strcmp(k, "WINDOW_PITCH")) wp = atoi(v);
        else if (!strcmp(k, "SHOP_PITCH")) sp = atoi(v); else if (!strcmp(k, "ROWS_MAX")) rmax = atoi(v); else if (!strcmp(k, "BUILDING")) { char *e = v + strlen(v); while (e > v && e[-1] == ' ') *--e = 0; snprintf(B, sizeof B, "%s", v); } }
    fclose(f); if (storey < 1 || wp < 1 || sp < 1 || !B[0]) return 2;
    f = fopen(argv[2], "r"); if (!f) return 2;
    while (fgets(ln, sizeof ln, f)) { char g[8]; int lv; if (sscanf(ln, " EXTRUDE | %7[^ |] | %d", g, &lv) == 2 && g[0]) gh_[(unsigned char)g[0]] = lv > 255 ? 255 : lv; }
    fclose(f);
    f = fopen(argv[1], "r"); if (!f) return 2;
    while (fgets(ln, sizeof ln, f)) { int n = (int)strcspn(ln, "\r\n"); if (ln[0] == '#') continue; if (n > MAXG || h >= MAXG) { fclose(f); return 2; } memcpy(grid[h], ln, (size_t)n); if (!w) w = n; h++; }
    fclose(f); if (w < 1 || h < 1) return 2;
    Row *rows = malloc(sizeof(Row) * (size_t)(rmax + 4)); if (!rows) return 6; int n = 0, fc = 0, bc = 0, capped = 0;
    for (int z = 0; z < h; z++) for (int x = 0; x < w; x++) {
        if (!bld(B, x, z)) continue;
        bc++;
        int nb = !bld(B, x - 1, z) + !bld(B, x + 1, z) + !bld(B, x, z - 1) + !bld(B, x, z + 1);
        if (nb == 0) continue;
        fc++;
        if (nb >= 2) continue;
        int H = gh_[(unsigned char)grid[z][x]], nst = H / storey;
        for (int s = 0; s < (nst > 0 ? nst : 1); s++) {
            int ok = s == 0 ? (H >= storey && (x + z) % sp == 0) : ((x + z) % wp == 0); if (!ok) continue;
            for (int k = 1; k <= 2; k++) { if (n >= rmax) { capped = 1; break; } rows[n].x = x; rows[n].z = z; rows[n].l = s * storey + k; n++; }
        } }
    qsort(rows, (size_t)n, sizeof(Row), cmp);
    char tmp[1200]; snprintf(tmp, sizeof tmp, "%s.tmp", argv[4]); FILE *o = fopen(tmp, "w"); if (!o) return 6;
    fputs("# PROJECTION of bldg_facade_op (never hand-edit): voxedit rows x z level slot shape\n", o);
    for (int i = 0; i < n; i++) fprintf(o, "%d %d %d %d %d\n", rows[i].x, rows[i].z, rows[i].l, slot, shape);
    if (fclose(o) || rename(tmp, argv[4])) return 6;
    if (capped) fputs("bldg_facade_op: rows capped\n", stderr);
    printf("rows=%d facade_cells=%d buildings_cells=%d\n", n, fc, bc); free(rows); return 0;
}
