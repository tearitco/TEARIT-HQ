/* terrain_relief_op - ROLLING LAND for a letter grid, from the command line (2026-12-23, owner: "make a generator or tool to do this", "perlin noise"). A thin wrapper over the pure block terrain_relief.c (which uses perlin_noise.c).
 *   terrain_relief_op <grid.txt> <relief.pdl> <out.txt>     grid.txt = one text row per map row, one letter per cell; out.txt = the same grid with the relief letters raised; prints  relief cells=<n> changed=<n> lowest=<level>
 * relief.pdl (CONFIG, rows split on |, # = comment):
 *   RELIEF | seed | 7   scale | 30   octaves | 3   gain | 0.5   noise | 0.35 (ripple weight)   peak | 1 (the house level)   base | -2 (the beach level)   radius | 60 (cells, apron edge to base)   taper | 8 (cells inland from water)   apron | 6 (cells around the house kept at the peak)
 *   RECT | x0 | y0 | x1 | y1            the kept-flat rectangle (the house), inclusive, in grid cells
 *   WATER | letters                    water letters (relief fades out towards them: a coast is a beach); a water letter also needs a LEVEL row
 *   LEVEL | letters | n                the surface level of those letters (water -3 .. -1, a house or sand 1, a hill 3)
 *   LAND | letter | level:letter level:letter ...   a relief letter and the letter each level of it takes, e.g.  LAND | G | 1:G 0:P -1:Q -2:B  (every level the land can reach needs a letter)
 * Exit 0 ok, 2 usage, 3 a file is missing or bad, 4 the relaxation did not converge (fixed cells too steep), 5 a level has no letter (nothing is written), 9 memory/write. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../terrain_relief.c"
static int split(char *line, char **f, int max) {
    int n = 0; char *p = line; while (n < max) { char *bar = strchr(p, '|'); f[n++] = p; if (!bar) break; *bar = 0; p = bar + 1; }
    for (int i = 0; i < n; i++) { while (*f[i] == ' ' || *f[i] == '\t') f[i]++; size_t l = strlen(f[i]); while (l && (f[i][l - 1] == ' ' || f[i][l - 1] == '\t' || f[i][l - 1] == '\r' || f[i][l - 1] == '\n')) f[i][--l] = 0; }
    return n;
}
int main(int argc, char **argv) {
    if (argc != 4) { fputs("usage: terrain_relief_op <grid.txt> <relief.pdl> <out.txt>\n", stderr); return 2; }
    static ReliefCfg c; memset(&c, 0, sizeof c); c.seed = 1; c.scale = 30; c.octaves = 3; c.gain = 0.5; c.noise = 0.35; c.peak = 1; c.base = -2; c.radius = 60; c.taper = 8; c.apron = 0; c.x0 = 0; c.y0 = 0; c.x1 = -1; c.y1 = -1;
    FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "terrain_relief_op: cannot read %s\n", argv[2]); return 3; }
    char ln[512], err[160];
    while (fgets(ln, sizeof ln, f)) {
        char *fl[8]; if (ln[0] == '#' || ln[0] == '\n') continue; int n = split(ln, fl, 8);
        int r = relief_cfg_row(&c, fl, n, err, sizeof err); if (r < 0) { fprintf(stderr, "terrain_relief_op: %s\n", err); fclose(f); return 3; }
        if (r == 0 && strcmp(fl[0], "SECTION") && fl[0][0]) { fprintf(stderr, "terrain_relief_op: unreadable row starting %s\n", fl[0]); fclose(f); return 3; }
    }
    fclose(f);
    FILE *g = fopen(argv[1], "r"); if (!g) { fprintf(stderr, "terrain_relief_op: cannot read %s\n", argv[1]); return 3; }
    char **rows = (char **)calloc(4096, sizeof *rows); int h = 0, w = 0; static char buf[8192];
    while (fgets(buf, sizeof buf, g) && h < 4096) { size_t l = strcspn(buf, "\r\n"); buf[l] = 0; if (!l) continue; if (h == 0) w = (int)l; else if ((int)l != w) { fprintf(stderr, "terrain_relief_op: row %d has width %zu, not %d\n", h, l, w); fclose(g); return 3; } rows[h] = (char *)malloc(l + 1); memcpy(rows[h], buf, l + 1); h++; }
    fclose(g); if (h == 0) { fputs("terrain_relief_op: empty grid\n", stderr); return 3; }
    int cells = 0; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (c.relief[(unsigned char)rows[y][x]]) cells++;
    int changed = 0, mn = 0, rc = relief_apply(&c, rows, w, h, &changed, &mn);
    if (rc) { fprintf(stderr, "terrain_relief_op: relief failed (code %d)\n", rc); return rc; }
    char tmp[4200]; snprintf(tmp, sizeof tmp, "%s.tmp", argv[3]); FILE *o = fopen(tmp, "w"); if (!o) return 9;
    for (int y = 0; y < h; y++) { fputs(rows[y], o); fputc('\n', o); } if (fclose(o) != 0 || rename(tmp, argv[3]) != 0) return 9;
    printf("relief cells=%d changed=%d lowest=%d\n", cells, changed, mn); return 0;
}
