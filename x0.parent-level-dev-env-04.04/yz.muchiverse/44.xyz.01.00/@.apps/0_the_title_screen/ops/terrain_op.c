/* terrain_op (2026-12-14): TERRAIN with z levels for a title-screen page: mountains, lakes, a terraced pit, flat fills, forest reserves, and carved tunnels, as ROWS.
 *   terrain_op <terrain.pdl> <page> <desk_dir>        apply every row of <page> to the desk that room_op built (map.txt, cells.txt); write step_up.txt, blocked_glyphs.txt, forest_spots.txt; rewrite voxedit.txt
 *   terrain_op check <desk_dir> [x0 y0 x1 y1]         count 4-neighbour pairs of walkable cells whose height differs by MORE than step_up.txt (a cliff, or a TRAP: you can step down but never back up);
 *                                                     prints  cells=<n> pairs=<n> cliffs=<n> maxdiff=<n>  (inside the rectangle when given)
 * HEIGHT is the glyph of map.txt (the walking rule of ops/title_step.c): 0-9 then A=10 .. Z=35. You may climb at most step_up levels per move (step_up.txt); stepping down is free.
 * DATA terrain.pdl (' | ' separated, '#' comments; every row is  KIND | page | fields; only rows of <page> are used; rows apply in file order, a later row wins):
 *   RULE  | page | step_up | N                         write step_up.txt (N 1..35)
 *   RULE  | page | blocked | chars                     write blocked_glyphs.txt (e.g. 1 = the water level: a move INTO such a cell is refused)
 *   FILL  | page | x0 | y0 | x1 | y1 | glyph | top | side   set a rectangle (inclusive) to a height and tile slots (top = the cell's floor tile, side = the wall tile)
 *   CONE  | page | cx | cy | flat | slope | peak | r | top | side   a mountain: h = peak - floor(max(0, d - flat) / slope) with d = floor(distance to the centre); only RAISES, only where d <= r.
 *                                                    slope is whole cells per level (>= 1) so neighbours differ by at most 1 and step_up 1 climbs it
 *   LAKE  | page | cx | cy | rx | ry | shore_top | water_top | deep_top   ellipse n = sqrt((dx/rx)^2 + (dy/ry)^2): n <= 1 water glyph 1 (n <= 0.55 deep tile), 1 < n <= 1.25 a shore glyph 2 (only where the land was higher)
 *   PIT   | page | cx | cy | r | w | bottom | top | side   a terraced pit: inside d < r, h = bottom + floor(d / w); only LOWERS (so it cuts a mesa made by CONE)
 *   SNOW  | page | glyph | slot                      after all rows: every cell at or above this glyph gets this top tile
 *   FOREST| page | name | x0 | y0 | x1 | y1 | top    reserve a rectangle for trees: the land keeps its height, floor tile becomes top; the rectangle is listed in forest_spots.txt (name x0 y0 x1 y1)
 * Exit: 0 ok, 2 usage or bad row (nothing written), 3 a file is missing. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/terrain_op.+x ops/terrain_op.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define M 512
static int W, H, ta[M][M], tb[M][M], gl[M][M], inited[M][M];
static char hdr[200][512]; static int nhdr;
static int hl(int c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'A' && c <= 'Z' ? 10 + c - 'A' : 0); }
static int gc(int h) { return h < 10 ? '0' + h : 'A' + h - 10; }
static int bad(const char *m, int ln) { fprintf(stderr, "terrain_op: line %d: %s\n", ln, m); return 2; }
static int split(char *l, char **f, int mx) { int n = 0; char *c = l; while (n < mx) { while (*c == ' ') c++; f[n++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
    for (int i = 0; i < n; i++) { char *e = f[i] + strlen(f[i]); while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; } return n; }
static int load(const char *desk) {
    char p[4200], ln[65536]; snprintf(p, sizeof p, "%s/cells.txt", desk); FILE *f = fopen(p, "r"); if (!f) return 3;
    int in = 0, y = 0; nhdr = 0;
    while (fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0;
        if (!in) { if (nhdr < 200) snprintf(hdr[nhdr++], 512, "%.500s", ln); if (!strncmp(ln, "width=", 6)) W = atoi(ln + 6); if (!strncmp(ln, "height=", 7)) H = atoi(ln + 7); char *t = ln; while (*t == ' ') t++; if (!strcmp(t, "cells")) in = 1; continue; }
        if (y >= M) break;
        int x = 0; char *s = ln; while (*s && x < M) { int a, b, c; char g; if (sscanf(s, "%d,%d,%c", &a, &b, &g) == 3) { (void)c; ta[y][x] = a; tb[y][x] = b; gl[y][x] = g; inited[y][x] = 1; x++; } char *sp = strchr(s, ' '); if (!sp) break; s = sp + 1; }
        y++; }
    fclose(f); if (W <= 0 || H <= 0 || W > M || H > M) return 3; return 0; }
static int writef(const char *desk, const char *name, const char *body) { char p[4200]; snprintf(p, sizeof p, "%s/%s", desk, name); FILE *f = fopen(p, "w"); if (!f) return 3; fputs(body, f); return fclose(f) ? 3 : 0; }
static int in(int x, int y) { return x >= 0 && y >= 0 && x < W && y < H; }
static int apply(const char *tp, const char *page, const char *desk) {
    FILE *f = fopen(tp, "r"); if (!f) return 3; char ln[4000], *g[16]; int lineno = 0, rc = 0, stepup = 0, snow_g = -1, snow_s = 0; char blocked[64] = ""; char forest[20000] = ""; int haveb = 0;
    while (fgets(ln, sizeof ln, f)) { lineno++; if (ln[0] == '#' || ln[0] == '\n') continue; int n = split(ln, g, 16); if (n < 3 || strcmp(g[1], page)) continue; const char *k = g[0];
        if (!strcmp(k, "RULE") && n >= 4) { if (!strcmp(g[2], "step_up")) { stepup = atoi(g[3]); if (stepup < 1 || stepup > 35) { rc = bad("step_up must be 1..35", lineno); break; } } else if (!strcmp(g[2], "blocked")) { snprintf(blocked, sizeof blocked, "%s", g[3]); haveb = 1; } else { rc = bad("unknown RULE", lineno); break; } }
        else if (!strcmp(k, "FILL") && n >= 9) { int x0 = atoi(g[2]), y0 = atoi(g[3]), x1 = atoi(g[4]), y1 = atoi(g[5]); if (strlen(g[6]) != 1 || x0 > x1 || y0 > y1 || !in(x0, y0) || !in(x1, y1)) { rc = bad("bad FILL", lineno); break; }
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { gl[y][x] = g[6][0]; if (!(ta[y][x] == 19 && tb[y][x] == 18)) { ta[y][x] = atoi(g[7]); tb[y][x] = atoi(g[8]); } } }
        else if (!strcmp(k, "CONE") && n >= 10) { int cx = atoi(g[2]), cy = atoi(g[3]), flat = atoi(g[4]), slope = atoi(g[5]), peak = atoi(g[6]), r = atoi(g[7]); if (slope < 1 || peak < 1 || peak > 35 || r < 1) { rc = bad("bad CONE", lineno); break; }
            for (int y = cy - r; y <= cy + r; y++) for (int x = cx - r; x <= cx + r; x++) { if (!in(x, y)) continue; int d = (int)floor(sqrt((double)((x - cx) * (x - cx) + (y - cy) * (y - cy)))); if (d > r) continue; int dd = d - flat; if (dd < 0) dd = 0; int h = peak - dd / slope; if (h > hl(gl[y][x])) { gl[y][x] = gc(h); if (!(ta[y][x] == 19 && tb[y][x] == 18)) { ta[y][x] = atoi(g[8]); tb[y][x] = atoi(g[9]); } } } }
        else if (!strcmp(k, "LAKE") && n >= 9) { int cx = atoi(g[2]), cy = atoi(g[3]); double rx = atof(g[4]), ry = atof(g[5]); if (rx < 1 || ry < 1) { rc = bad("bad LAKE", lineno); break; }
            for (int y = cy - (int)(ry * 1.3) - 1; y <= cy + (int)(ry * 1.3) + 1; y++) for (int x = cx - (int)(rx * 1.3) - 1; x <= cx + (int)(rx * 1.3) + 1; x++) { if (!in(x, y)) continue; double dx = (x - cx) / rx, dy = (y - cy) / ry, nn = sqrt(dx * dx + dy * dy);
                if (nn <= 1.0) { gl[y][x] = 0x31; if (!(ta[y][x] == 19 && tb[y][x] == 18)) ta[y][x] = atoi(nn <= 0.55 ? g[8] : g[7]); } else if (nn <= 1.25 && hl(gl[y][x]) > 2) { gl[y][x] = 0x32; if (!(ta[y][x] == 19 && tb[y][x] == 18)) ta[y][x] = atoi(g[6]); } } }
        else if (!strcmp(k, "PIT") && n >= 9) { int cx = atoi(g[2]), cy = atoi(g[3]), r = atoi(g[4]), w = atoi(g[5]), bot = atoi(g[6]); if (r < 1 || w < 1 || bot < 0 || bot > 35) { rc = bad("bad PIT", lineno); break; }
            for (int y = cy - r; y <= cy + r; y++) for (int x = cx - r; x <= cx + r; x++) { if (!in(x, y)) continue; int d = (int)floor(sqrt((double)((x - cx) * (x - cx) + (y - cy) * (y - cy)))); if (d >= r) continue; int h = bot + d / w; if (h < hl(gl[y][x])) { gl[y][x] = gc(h); if (!(ta[y][x] == 19 && tb[y][x] == 18)) { ta[y][x] = atoi(g[7]); tb[y][x] = atoi(g[8]); } } } }
        else if (!strcmp(k, "SNOW") && n >= 4) { snow_g = hl(g[2][0]); snow_s = atoi(g[3]); }
        else if (!strcmp(k, "FOREST") && n >= 8) { int x0 = atoi(g[3]), y0 = atoi(g[4]), x1 = atoi(g[5]), y1 = atoi(g[6]); if (x0 > x1 || y0 > y1 || !in(x0, y0) || !in(x1, y1)) { rc = bad("bad FOREST", lineno); break; }
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (!(ta[y][x] == 19 && tb[y][x] == 18) && gl[y][x] == '3') ta[y][x] = atoi(g[7]);
            char row[200]; snprintf(row, sizeof row, "%s %d %d %d %d\n", g[2], x0, y0, x1, y1); if (strlen(forest) + strlen(row) < sizeof forest) strcat(forest, row); }
        else { rc = bad("unknown or short row", lineno); break; } }
    fclose(f); if (rc) return rc;
    if (snow_g >= 0) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (hl(gl[y][x]) >= snow_g && !(ta[y][x] == 19 && tb[y][x] == 18)) ta[y][x] = snow_s;
    /* write everything (only now: a bad row above wrote nothing) */
    char p[4200]; snprintf(p, sizeof p, "%s/map.txt", desk); FILE *o = fopen(p, "w"); if (!o) return 3; for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) fputc(gl[y][x], o); fputc('\n', o); } if (fclose(o)) return 3;
    snprintf(p, sizeof p, "%s/cells.txt", desk); o = fopen(p, "w"); if (!o) return 3; for (int i = 0; i < nhdr; i++) fprintf(o, "%s\n", hdr[i]);
    for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) fprintf(o, "%s%d,%d,%c", x ? " " : "", ta[y][x], tb[y][x], gl[y][x]); fputc('\n', o); } if (fclose(o)) return 3;
    snprintf(p, sizeof p, "%s/voxedit.txt", desk); o = fopen(p, "w"); if (!o) return 3; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (ta[y][x] == 19 && tb[y][x] == 18) { int h = hl(gl[y][x]); fprintf(o, "%d %d %d 18\n%d %d %d 18\n", x, y, h, x, y, h + 1); } if (fclose(o)) return 3;
    if (stepup) { char b[16]; snprintf(b, sizeof b, "%d\n", stepup); if (writef(desk, "step_up.txt", b)) return 3; }
    if (haveb) { char b[80]; snprintf(b, sizeof b, "%s\n", blocked); if (writef(desk, "blocked_glyphs.txt", b)) return 3; }
    if (forest[0] && writef(desk, "forest_spots.txt", forest)) return 3;
    long nl = 0; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (gl[y][x] != '3') nl++;
    printf("terrain page=%s w=%d h=%d non3=%ld step_up=%d\n", page, W, H, nl, stepup); return 0; }
static int check(const char *desk, int x0, int y0, int x1, int y1) {
    char p[4200]; snprintf(p, sizeof p, "%s/step_up.txt", desk); int su = 0; FILE *f = fopen(p, "r"); if (f) { if (fscanf(f, "%d", &su) != 1) su = 0; fclose(f); }
    char bl[80] = ""; snprintf(p, sizeof p, "%s/blocked_glyphs.txt", desk); f = fopen(p, "r"); if (f) { if (!fgets(bl, sizeof bl, f)) bl[0] = 0; bl[strcspn(bl, "\r\n")] = 0; fclose(f); }
    long cells = 0, pairs = 0, cliffs = 0; int mx = 0;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { if (!in(x, y) || strchr(bl, gl[y][x])) continue; cells++;
        for (int d = 0; d < 2; d++) { int nx = x + (d == 0), ny = y + (d == 1); if (!in(nx, ny) || nx > x1 || ny > y1 || strchr(bl, gl[ny][nx])) continue; int df = abs(hl(gl[y][x]) - hl(gl[ny][nx])); pairs++; if (df > mx) mx = df; if (df > su) cliffs++; } }
    printf("cells=%ld pairs=%ld cliffs=%ld maxdiff=%d\n", cells, pairs, cliffs, mx); return 0; }
int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "check")) { if (load(argv[2])) { fprintf(stderr, "terrain_op: cannot read cells.txt\n"); return 3; }
        int x0 = 0, y0 = 0, x1 = W - 1, y1 = H - 1; if (argc == 7) { x0 = atoi(argv[3]); y0 = atoi(argv[4]); x1 = atoi(argv[5]); y1 = atoi(argv[6]); } else if (argc != 3) { fprintf(stderr, "usage: terrain_op check <desk_dir> [x0 y0 x1 y1]\n"); return 2; }
        return check(argv[2], x0, y0, x1, y1); }
    if (argc != 4) { fprintf(stderr, "usage: terrain_op <terrain.pdl> <page> <desk_dir> | terrain_op check <desk_dir> [x0 y0 x1 y1]\n"); return 2; }
    int rc = load(argv[3]); if (rc) { fprintf(stderr, "terrain_op: cannot read cells.txt of the desk\n"); return rc; }
    rc = apply(argv[1], argv[2], argv[3]); if (rc == 3) fprintf(stderr, "terrain_op: file error\n"); return rc; }
