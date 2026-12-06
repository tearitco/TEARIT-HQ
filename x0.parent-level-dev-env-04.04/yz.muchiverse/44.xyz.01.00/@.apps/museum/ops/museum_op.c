/* museum_op - build the PAGES of the museum book from exhibits.pdl (D209 v0.3, 2026-11-30; every rule is an op, D92).
 *   museum_op build <book dir> <rmmc dir> [page]      one page, or every EXHIBIT row
 * exhibits.pdl row:  EXHIBIT | page | model | margin | ground_h | caption
 *   The page is a SMALL desk sized to the item: (L + 2 margin) x (W + 2 margin) cells of flat ground ground_h levels high (L, W from the MODEL row of <rmmc>/vox/rules.pdl, so a bigger item makes a bigger patch), nothing else (no island, no trees, no actors).
 *   It writes, per page: <book>/seeds/<page>/ (CONFIG made from the book's template seed/: map.txt, cells.txt, empty events.txt, the support files), <book>/ledgers/<page>.txt (one VSPAWN row at margin,ground_h+3,margin facing east),
 *   and the PROJECTION <book>/museum-pchq/pieces/system/maps/museum/<page>/ by running rmmc_project_op with a scratch vox folder made at run time from the house files (rules, terrain.heightmap for its shift, vehicle tiles; NO building.pdl: it is island coordinates).
 * Exit: 0 built, 2 usage or bad row, 3 unknown model, 4 file error, 5 projector refused. Prints one line per page: page=<id> w=<w> d=<d> h=<h> cells=<voxedit rows>. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
static int copyf(const char *a, const char *b) { FILE *i = fopen(a, "rb"); if (!i) return 1; FILE *o = fopen(b, "wb"); if (!o) { fclose(i); return 1; } char buf[8192]; size_t n; while ((n = fread(buf, 1, sizeof buf, i)) > 0) fwrite(buf, 1, n, o); fclose(i); return fclose(o); }
static void mkdirs(const char *path) { char t[PATH_MAX]; snprintf(t, sizeof t, "%s", path); for (char *c = t + 1; *c; c++) if (*c == 0x2f) { *c = 0; mkdir(t, 0775); *c = 0x2f; } mkdir(t, 0775); }   /* mkdir -p */
static int run(char *const av[]) { pid_t c = fork(); if (c < 0) return 99; if (c == 0) { if (!freopen("/dev/null", "w", stdout)) _exit(126); execv(av[0], av); _exit(127); } int st = 0; waitpid(c, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : 99; }
static int split(char *l, char **x, int max) { int n = 0; char *s = l; while (n < max) { while (*s == ' ') s++; x[n++] = s; char *b = strchr(s, '|'); if (!b) { s += strlen(s); break; } *b = 0; char *e = b; while (e > s && (e[-1] == ' ')) *--e = 0; s = b + 1; } if (n) { size_t k = strlen(x[n - 1]); while (k && (x[n - 1][k - 1] == ' ' || x[n - 1][k - 1] == '\n' || x[n - 1][k - 1] == '\r')) x[n - 1][--k] = 0; } return n; }
static int model_dims(const char *rules, const char *model, int *L, int *W, int *H) { FILE *f = fopen(rules, "r"); if (!f) return 1; char l[512], *x[8]; int ok = 1; while (fgets(l, sizeof l, f)) { int n = split(l, x, 8); if (n >= 5 && !strcmp(x[0], "MODEL") && !strcmp(x[1], model)) { *L = atoi(x[2]); *W = atoi(x[3]); *H = atoi(x[4]); ok = 0; break; } } fclose(f); return ok; }
static int build_page(const char *book, const char *rmmc, const char *page, const char *model, int margin, int gh) {
    char p[PATH_MAX], q[PATH_MAX], rules[PATH_MAX]; int L, W, H; snprintf(rules, sizeof rules, "%s/vox/rules.pdl", rmmc);
    if (model_dims(rules, model, &L, &W, &H)) { fprintf(stderr, "museum_op: unknown model %s\n", model); return 3; }
    if (margin < 0 || margin > 8 || gh < 1 || gh > 9) { fprintf(stderr, "museum_op: margin 0..8 and ground_h 1..9\n"); return 2; }
    int w = L + 2 * margin, d = W + 2 * margin;
    char sd[PATH_MAX]; snprintf(sd, sizeof sd, "%s/seeds/%s", book, page); snprintf(p, sizeof p, "%s/seeds", book); mkdir(p, 0775); mkdir(sd, 0775);
    const char *sup[] = { "legend.txt", "extrusion.pdl", "cells.rgba", "skin.txt", "cells.marker" };
    for (int i = 0; i < 5; i++) { snprintf(p, sizeof p, "%s/seed/%s", book, sup[i]); snprintf(q, sizeof q, "%s/%s", sd, sup[i]); if (copyf(p, q)) { fprintf(stderr, "museum_op: cannot copy %s\n", p); return 4; } }
    snprintf(q, sizeof q, "%s/events.txt", sd); { FILE *e = fopen(q, "w"); if (!e) return 4; fclose(e); }
    snprintf(q, sizeof q, "%s/map.txt", sd); { FILE *m = fopen(q, "w"); if (!m) return 4; for (int z = 0; z < d; z++) { for (int x = 0; x < w; x++) fputc('0' + gh, m); fputc('\n', m); } fclose(m); }
    snprintf(p, sizeof p, "%s/seed/cells.txt", book); snprintf(q, sizeof q, "%s/cells.txt", sd);
    { FILE *t = fopen(p, "r"), *o = fopen(q, "w"); if (!t || !o) return 4; char l[8192]; while (fgets(l, sizeof l, t)) { if (!strncmp(l, "width=", 6)) fprintf(o, "width=%d\n", w); else if (!strncmp(l, "height=", 7)) fprintf(o, "height=%d\n", d); else fputs(l, o); if (!strncmp(l, "cells", 5)) break; }
        for (int z = 0; z < d; z++) { for (int x = 0; x < w; x++) fprintf(o, "%s1,2,%d", x ? " " : "", gh); fputc('\n', o); } fclose(t); if (fclose(o)) return 4; }
    snprintf(p, sizeof p, "%s/ledgers", book); mkdir(p, 0775); snprintf(p, sizeof p, "%s/ledgers/%s.txt", book, page);
    { FILE *l = fopen(p, "w"); if (!l) return 4; fprintf(l, "VSPAWN | %s | %s | %d | %d | %d | e\n", page, model, margin, gh + 3, margin); fclose(l); }
    char vox[PATH_MAX]; snprintf(vox, sizeof vox, "/tmp/museum_vox_%d", (int)getpid()); mkdir(vox, 0775);
    const char *need[] = { "rules.pdl", "terrain.heightmap", "vehicle_tiles.pdl", "tex_car_body.rgba", "tex_car_top.rgba" };
    for (int i = 0; i < 5; i++) { snprintf(p, sizeof p, "%s/vox/%s", rmmc, need[i]); snprintf(q, sizeof q, "%s/%s", vox, need[i]); if (copyf(p, q)) { fprintf(stderr, "museum_op: cannot copy %s\n", p); return 4; } }
    snprintf(q, sizeof q, "%s/building.gen.pdl", vox); { FILE *g = fopen(q, "w"); if (!g) return 4; fputs("# no building: only switches the tile layer on (museum_op)\n", g); fclose(g); }
    char out[PATH_MAX], led[PATH_MAX], proj[PATH_MAX], pose[PATH_MAX], hm[PATH_MAX]; snprintf(out, sizeof out, "%s/museum-pchq/pieces/system/maps/museum/%s", book, page);
    mkdirs(out);
    snprintf(led, sizeof led, "%s/ledgers/%s.txt", book, page); snprintf(proj, sizeof proj, "%s/ops/+x/rmmc_project_op.+x", rmmc); snprintf(pose, sizeof pose, "%s/pose.pdl", rmmc); snprintf(hm, sizeof hm, "%s/terrain.heightmap", vox);
    char *av[] = { proj, "project", sd, out, led, pose, hm, NULL }; int rc = run(av);
    for (int i = 0; i < 6; i++) { const char *f[] = { "rules.pdl", "terrain.heightmap", "vehicle_tiles.pdl", "tex_car_body.rgba", "tex_car_top.rgba", "building.gen.pdl" }; snprintf(q, sizeof q, "%s/%s", vox, f[i]); remove(q); } rmdir(vox);
    if (rc) { fprintf(stderr, "museum_op: projector refused (%d)\n", rc); return 5; }
    int cells = 0; snprintf(p, sizeof p, "%s/voxedit.txt", out); { FILE *v = fopen(p, "r"); char l[128]; if (v) { while (fgets(l, sizeof l, v)) cells++; fclose(v); } }
    printf("page=%s w=%d d=%d h=%d cells=%d\n", page, w, d, gh, cells); return 0; }
int main(int argc, char **argv) {
    if (argc < 4 || strcmp(argv[1], "build")) { fprintf(stderr, "usage: museum_op build <book dir> <rmmc dir> [page]\n"); return 2; }
    const char *book = argv[2], *rmmc = argv[3], *only = argc > 4 ? argv[4] : NULL; char p[PATH_MAX]; snprintf(p, sizeof p, "%s/exhibits.pdl", book); FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "museum_op: no exhibits.pdl\n"); return 4; }
    char l[1024], *x[8]; int built = 0, rc = 0; while (fgets(l, sizeof l, f)) { if (strncmp(l, "EXHIBIT", 7)) continue; int n = split(l, x, 8); if (n < 5) { fprintf(stderr, "museum_op: bad EXHIBIT row\n"); rc = 2; break; }
        if (only && strcmp(only, x[1])) continue; rc = build_page(book, rmmc, x[1], x[2], atoi(x[3]), atoi(x[4])); if (rc) break; built++; }
    fclose(f); if (!rc && !built) { fprintf(stderr, "museum_op: no such page\n"); return 2; } return rc; }
