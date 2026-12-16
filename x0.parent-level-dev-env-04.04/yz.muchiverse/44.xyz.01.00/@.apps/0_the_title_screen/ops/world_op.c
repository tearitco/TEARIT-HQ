/* world_op (2026-12-14): compose ONE open-world geometry file out of the separate building / yard / lot pages, so they stand on the same map instead of being reached by teleports.
 *   world_op <world.pdl> <out_geometry.pdl>        exit 0 ok, 2 usage, 3 unreadable file, 4 bad row (nothing is written)
 * DATA world.pdl (' | ' separated, '#' comments):   PLACE | file | dx | dy | prefix     the geometry file (relative to the world file) is copied with every x and y moved by (dx, dy) CELLS (integers, so PRISM corners stay integers) and every shape name prefixed "prefix_".
 *                                                    RAW   | geometry row                a row copied as it is (a road, a lawn, a pier)
 * Rows understood (geom_op's): BOX (cx cy at fields 7 8), CYL (cx cy at 6 7), SEG (x,y pairs at 5 6), PRISM (x,y list at 6); every other row is copied unchanged (POLY and the cell shorthands are NOT moved: refused with exit 4 inside a PLACE).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/world_op.+x ops/world_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXF 24
static int split(char *ln, char **f) { int n = 0; char *c = ln; while (n < MAXF) { f[n++] = c; char *b = strchr(c, 0x7c); if (!b) break; *b = 0; c = b + 1; }   /* a bare pipe, like geom_op: worker-written files sometimes lack the spaces */ for (int i = 0; i < n; i++) { while (*f[i] == ' ') f[i]++; char *e = f[i] + strlen(f[i]); while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; } return n; }
static void num(FILE *o, const char *s, double d) { printf("%g", atof(s) + d); (void)o; }
/* print a "x,y" pair moved by (dx,dy) */
static void pair(const char *s, double dx, double dy) { double x, y; if (sscanf(s, "%lf,%lf", &x, &y) == 2) printf("%g,%g", x + dx, y + dy); else printf("%s", s); }
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: world_op <world.pdl> <out_geometry.pdl>\n"); return 2; }
    FILE *w = fopen(argv[1], "r"); if (!w) { fprintf(stderr, "world_op: cannot read %s\n", argv[1]); return 3; }
    char dir[2000]; snprintf(dir, sizeof dir, "%s", argv[1]); char *sl = strrchr(dir, '/'); if (sl) *sl = 0; else snprintf(dir, sizeof dir, ".");
    char *buf = NULL; size_t cap = 0, len = 0; FILE *o = open_memstream(&buf, &len); (void)cap; if (!o) return 3;
    char ln[2000]; int lineno = 0, nplace = 0, rows = 0;
    FILE *save = stdout; stdout = o;
    while (fgets(ln, sizeof ln, w)) { lineno++; if (ln[0] == '#' || ln[0] == '\n') continue; char *f[MAXF]; int k = split(ln, f);
        if (!strcmp(f[0], "RAW") && k >= 2) { printf("%s", f[1]); for (int i = 2; i < k; i++) printf(" | %s", f[i]); printf("\n"); rows++; continue; }
        if (strcmp(f[0], "PLACE") || k < 5) { stdout = save; fprintf(stderr, "world_op: line %d: want PLACE | file | dx | dy | prefix\n", lineno); return 4; }
        char path[4200]; snprintf(path, sizeof path, "%s/%s", dir, f[1]); FILE *g = fopen(path, "r"); if (!g) { stdout = save; fprintf(stderr, "world_op: cannot read %s\n", path); return 3; }
        char pfx[60]; snprintf(pfx, sizeof pfx, "%.50s", f[4]); long dx = atol(f[2]), dy = atol(f[3]); nplace++; printf("# --- %s moved by %ld,%ld as %s_ ---\n", f[1], dx, dy, pfx);
        char gl[3000]; int gn = 0;
        while (fgets(gl, sizeof gl, g)) { gn++; if (gl[0] == '#' || gl[0] == '\n') continue; char *h[MAXF]; int m = split(gl, h);
            const char *kind = h[0]; if (m < 2) continue;
            if (!strcmp(kind, "POLY") || !strcmp(kind, "LINE") || !strcmp(kind, "CIRCLE") || !strcmp(kind, "RING")) { stdout = save; fprintf(stderr, "world_op: %s line %d: %s cannot be moved (use BOX CYL SEG PRISM)\n", f[1], gn, kind); return 4; }
            int isbox = !strcmp(kind, "BOX") && m >= 11, iscyl = !strcmp(kind, "CYL") && m >= 9, isseg = !strcmp(kind, "SEG") && m >= 7, isprism = !strcmp(kind, "PRISM") && m >= 7;
            if (!(isbox || iscyl || isseg || isprism)) { stdout = save; fprintf(stderr, "world_op: %s line %d: row %s is not a movable geometry row\n", f[1], gn, kind); return 4; }
            printf("%s | %s_%s", kind, pfx, h[1]);
            for (int i = 2; i < m; i++) { printf(" | ");
                if (isbox && (i == 7)) num(o, h[i], (double)dx); else if (isbox && i == 8) num(o, h[i], (double)dy);
                else if (iscyl && i == 6) num(o, h[i], (double)dx); else if (iscyl && i == 7) num(o, h[i], (double)dy);
                else if (isseg && (i == 5 || i == 6)) pair(h[i], (double)dx, (double)dy);
                else if (isprism && i == 6) { char *c = h[i]; int first = 1; for (char *t = strtok(c, " "); t; t = strtok(NULL, " ")) { if (!first) printf(" "); pair(t, (double)dx, (double)dy); first = 0; } }
                else printf("%s", h[i]); }
            printf("\n"); rows++; }
        fclose(g); }
    stdout = save; fclose(w); fclose(o);
    FILE *out = fopen(argv[2], "w"); if (!out) { fprintf(stderr, "world_op: cannot write %s\n", argv[2]); return 3; }
    fprintf(out, "# GENERATED by world_op from %s: %d PLACE rows, %d shape rows. Do not edit; edit the world file.\n", argv[1], nplace, rows); fwrite(buf, 1, len, out); fclose(out); free(buf);
    printf("world_op: %d places, %d rows\n", nplace, rows); return 0; }
