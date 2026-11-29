/* civ_sphere_op: the SPHERE view of a civ-snes desk (decision D171, BOOK 16.game/CIV-SNES-2D-AND-3D-PLAN-2026-11-27.md).
 * A PURE function: a flat desk folder in (cells.txt, map.txt, events.txt, ascii_legend.txt, cells.rgba as `civ_op project`
 * wrote them), a ball desk folder out. No ledger, no rule, no state of the game is read or written: the view is a
 * PROJECTION (no ghost data). Only the view CHOICE (flat | sphere, the centre longitude) is a PREFERENCE file.
 *
 * The ball is the earth-moth chord ball (planet_ball_op / earth_moth_op): an N x N desk, N = 2R+1, centre (R,R), a column
 * inside the disc is a chord of the sphere (up = round(sqrt(R^2-d^2)), the hung underside the same). Orthographic: ball column
 * (cx,cy) has dx=cx-R, dy=R-cy (north is UP, grid-relative: a key never changes meaning), lat = asin(dy/R),
 * lon = lon0 + atan2(dx, sqrt(R^2-dx^2-dy^2)). Tile (x,y) of a W x H map is the patch lon (x+.5)/W*360-180, lat 90-(y+.5)/H*180;
 * x wraps (modulo W: needs no wrap rule in the sim, the seam is just where x=W-1 meets x=0).
 * Poles: STRETCHED-by-sampling = a polar ball column samples the one tile row under it, so the many tile columns of the top
 * row are squeezed into a few ball columns (measured by `poles`); no tile is invented, tiles that fall between ball columns are not drawn.
 * Pieces are upright columns on top of their ball column (the engine draws axis-aligned cubes/columns only): upright
 * toward the viewer, not along the radius; at the limb they stand beside the ball's surface (the stated limit). Pieces on the
 * far side (|lon-lon0| >= 90) are not drawn (counted by `stats`).
 * Heights are quantised into 8 bands (glyph = class x band, from the same chars in map.txt, extrusion.pdl and ascii_legend.txt;
 * the legend's last field keeps the terrain char, so the flat ASCII view of the ball desk reads as a round map).
 *
 * usage: civ_sphere_op project <in-desk> <out-desk> <lon0_deg> [R]
 *        civ_sphere_op tile2ball <W> <H> <lon0> <R> <x> <y>      -> "ball cx cy" | "far"
 *        civ_sphere_op ball2tile <W> <H> <lon0> <R> <cx> <cy>    -> "tile x y" | "empty"
 *        civ_sphere_op poles <in-desk> <lon0> [R]                 -> distinct tiles per ball row (the pole squeeze)
 *        civ_sphere_op stats <in-desk> <lon0> [R]                 -> columns, visible tiles, pieces drawn/hidden
 *        civ_sphere_op view <state-dir> show|flat|sphere|east N|west N   -> the PREFERENCE state-dir/view.txt (mode=, lon=)
 * exit: 0 ok, 2 usage, 5 io / bad input.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/civ_sphere_op.+x civ_sphere_op.c -lm */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAXW 64
#define MAXT 4096
#define NBAND 8
#define NCLASS 10
#define DEFR 20
#define PI 3.14159265358979323846

static const char CLS[NCLASS + 1] = "~.T^MABCD#";            /* the glyph classes of civ_op project */
static const int BUMP[NCLASS] = { -2, 0, 1, 2, 3, 3, 3, 3, 3, 0 };   /* water dips like earth-moth's ocean, cities stand out */
static char ALPHA[128]; static int nalpha;

static void mkalpha(void) { for (int c = 33; c < 127; c++) { if (c == '|' || c == '#' || c == '\\' || c == '"' || c == '=' ) continue; ALPHA[nalpha++] = (char)c; } }
static char code(int cls, int band) { return ALPHA[cls * NBAND + band]; }
static int cls_of(char g) { const char *p = strchr(CLS, g); return p && g ? (int)(p - CLS) : 1; }

static int wrapmod(long a, int m) { long r = a % m; return (int)(r < 0 ? r + m : r); }
static double norm180(double a) { a = fmod(a + 180.0, 360.0); if (a < 0) a += 360.0; return a - 180.0; }

/* ball column -> tile; returns 0 when outside the disc */
static int ball2tile(int W, int H, double lon0, int R, int cx, int cy, int *tx, int *ty, int *up) {
    long dx = cx - R, dy = R - cy, d2 = dx * dx + dy * dy; if (d2 > (long)R * R) return 0;
    double z = sqrt((double)((long)R * R - d2)), lat = asin((double)dy / R) * 180.0 / PI, dl = atan2((double)dx, z) * 180.0 / PI, lon = lon0 + dl;
    *tx = wrapmod((long)floor((lon + 180.0) / 360.0 * W), W);
    int y = (int)floor((90.0 - lat) / 180.0 * H); *ty = y < 0 ? 0 : y >= H ? H - 1 : y;
    if (up) { int u = (int)lround(z); *up = u < 1 ? 1 : u; }
    return 1; }
/* tile -> ball column; returns 0 when on the far side */
static int tile2ball(int W, int H, double lon0, int R, int x, int y, int *cx, int *cy) {
    double lon = (x + 0.5) / W * 360.0 - 180.0, lat = 90.0 - (y + 0.5) / H * 180.0, dl = norm180(lon - lon0);
    if (fabs(dl) >= 90.0) return 0;
    double la = lat * PI / 180.0, dr = dl * PI / 180.0;
    *cx = R + (int)lround(R * cos(la) * sin(dr)); *cy = R - (int)lround(R * sin(la));
    while ((long)(*cx - R) * (*cx - R) + (long)(*cy - R) * (*cy - R) > (long)R * R) { /* rounding put a limb piece outside the disc: pull it one step inward along the longer axis */
        if (labs(*cx - R) >= labs(*cy - R)) *cx += (*cx > R) ? -1 : 1; else *cy += (*cy > R) ? -1 : 1; }
    return 1; }

typedef struct { int W, H, nat; int tile[MAXT]; char glyph[MAXT]; char head[512]; } Flat;
static char *slurp(const char *p, size_t *n) { FILE *f = fopen(p, "rb"); if (!f) return NULL; fseek(f, 0, SEEK_END); long s = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc((size_t)s + 1); if (!b) { fclose(f); return NULL; } size_t r = fread(b, 1, (size_t)s, f); b[r] = 0; fclose(f); if (n) *n = r; return b; }
static int put(const char *p, const char *b, size_t n) { char tmp[PATH_MAX + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", p); FILE *f = fopen(tmp, "wb"); if (!f) return 5;
    if (fwrite(b, 1, n, f) != n) { fclose(f); return 5; } fclose(f); return rename(tmp, p) ? 5 : 0; }

static int load_flat(const char *dir, Flat *F) {
    char p[PATH_MAX + 32]; size_t n; snprintf(p, sizeof p, "%s/cells.txt", dir); char *c = slurp(p, &n); if (!c) return 5;
    F->W = F->H = F->nat = 0; char *cur = c; int incells = 0, y = 0;
    while (cur && *cur) { char *nl = strchr(cur, '\n'); if (nl) *nl = 0;
        if (!incells) { if (!strncmp(cur, "width=", 6)) F->W = atoi(cur + 6); else if (!strncmp(cur, "height=", 7)) F->H = atoi(cur + 7); else if (!strncmp(cur, "atlas_tiles=", 12)) F->nat = atoi(cur + 12); else if (!strcmp(cur, "cells")) incells = 1; }
        else if (y < F->H && F->W > 0 && F->W <= MAXW && F->H <= MAXW) { char *s = cur; for (int x = 0; x < F->W; x++) { F->tile[y * F->W + x] = atoi(s); s = strchr(s, ' '); if (!s) { if (x + 1 < F->W) { free(c); return 5; } break; } s++; } y++; }
        cur = nl ? nl + 1 : NULL; }
    free(c); if (F->W < 2 || F->H < 2 || F->W > MAXW || F->H > MAXW || y != F->H) return 5;
    snprintf(p, sizeof p, "%s/map.txt", dir); char *m = slurp(p, &n); if (!m) return 5;
    for (int r = 0; r < F->H; r++) { char *l = r ? strchr(m, 0) : NULL; (void)l; }
    { char *cur2 = m; for (int r = 0; r < F->H; r++) { for (int x = 0; x < F->W; x++) { if (!cur2[0] || cur2[0] == '\n') { free(m); return 5; } F->glyph[r * F->W + x] = *cur2++; } if (*cur2 == '\n') cur2++; } }
    free(m); return 0; }

static int rband(int up, int R) { int b = (up - 1) * NBAND / R; return b < 0 ? 0 : b >= NBAND ? NBAND - 1 : b; }
static int bandh(int b, int R) { return (b + 1) * R / NBAND; }

static int cmd_project(const char *in, const char *out, double lon0, int R) {
    Flat F; static char cells[MAXT * 24], mapt[MAXT * 2]; size_t nc = 0, nm = 0; char p[PATH_MAX + 32];
    if (load_flat(in, &F)) { fprintf(stderr, "bad input desk\n"); return 5; }
    int N = 2 * R + 1; if (N > 64 || R < 4) { fprintf(stderr, "R out of range\n"); return 2; }
    nc += (size_t)snprintf(cells + nc, sizeof cells - nc, "width=%d\nheight=%d\ntile_px=16\natlas_cols=1\natlas_tiles=%d\nevent_lift=1\ncells\n", N, N, F.nat ? F.nat : 10);
    for (int cy = 0; cy < N; cy++) { for (int cx = 0; cx < N; cx++) { int tx, ty, up;
            if (!ball2tile(F.W, F.H, lon0, R, cx, cy, &tx, &ty, &up)) { nc += (size_t)snprintf(cells + nc, sizeof cells - nc, "%s0,0", cx ? " " : ""); mapt[nm++] = '.'; continue; }
            int t = F.tile[ty * F.W + tx], cls = cls_of(F.glyph[ty * F.W + tx]), b = rband(up, R);
            nc += (size_t)snprintf(cells + nc, sizeof cells - nc, "%s%d,%d,%d", cx ? " " : "", t, t, up); mapt[nm++] = code(cls, b); }
        cells[nc++] = '\n'; mapt[nm++] = '\n'; }
    mkdir(out, 0755);
    char ext[NCLASS * NBAND * 24 + 64]; size_t ne = 0; char lg[NCLASS * NBAND * 80 + 64]; size_t nl = 0;
    ne += (size_t)snprintf(ext + ne, sizeof ext - ne, "EXTRUDE | . | 1\n");
    char *leg; { snprintf(p, sizeof p, "%s/ascii_legend.txt", in); leg = slurp(p, NULL); }
    for (int cls = 0; cls < NCLASS; cls++) { int r = 90, g = 90, bl = 90; char name[32] = "tile";
        if (leg) { char *cur = leg; while (cur && *cur) { char *nx = strchr(cur, '\n'); if (cur[0] == CLS[cls] && cur[1] == '|') { int h2; sscanf(cur + 2, "%d|%d|%d|%d|-|%31[^|]", &h2, &r, &g, &bl, name); break; } cur = nx ? nx + 1 : NULL; } }
        for (int b = 0; b < NBAND; b++) { int h = bandh(b, R) + BUMP[cls]; if (h < 1) h = 1;
            ne += (size_t)snprintf(ext + ne, sizeof ext - ne, "EXTRUDE | %c | %d\n", code(cls, b), h);
            nl += (size_t)snprintf(lg + nl, sizeof lg - nl, "%c|%d|%d|%d|%d|-|%s|%c\n", code(cls, b), h, r, g, bl, name, CLS[cls]); } }
    free(leg);
    char *ev = malloc(MAXT * 90); size_t nev = 0; int drawn = 0, hid = 0; snprintf(p, sizeof p, "%s/events.txt", in); size_t en; char *src = slurp(p, &en);
    if (src) { char *cur = src; while (cur && *cur) { char *nx = strchr(cur, '\n'); if (nx) *nx = 0; int x, y, used;
            if (sscanf(cur, "%d %d %n", &x, &y, &used) == 2) { int cx, cy; if (x >= 0 && x < F.W && y >= 0 && y < F.H && tile2ball(F.W, F.H, lon0, R, x, y, &cx, &cy)) { nev += (size_t)snprintf(ev + nev, MAXT * 90 - nev, "%d %d %s\n", cx, cy, cur + used); drawn++; } else hid++; }
            cur = nx ? nx + 1 : NULL; } free(src); }
    int rc = 0;
    snprintf(p, sizeof p, "%s/cells.txt", out); rc |= put(p, cells, nc);
    snprintf(p, sizeof p, "%s/map.txt", out); rc |= put(p, mapt, nm);
    snprintf(p, sizeof p, "%s/events.txt", out); rc |= put(p, ev, nev);
    snprintf(p, sizeof p, "%s/extrusion.pdl", out); rc |= put(p, ext, ne);
    snprintf(p, sizeof p, "%s/ascii_legend.txt", out); rc |= put(p, lg, nl);
    { snprintf(p, sizeof p, "%s/cells.rgba", in); size_t an; char *a = slurp(p, &an); if (a) { snprintf(p, sizeof p, "%s/cells.rgba", out); rc |= put(p, a, an); free(a); } else rc |= 5; }
    { struct stat st; snprintf(p, sizeof p, "%s/cells.marker", out); int restart = stat(p, &st) == 0 && st.st_size >= 4096; FILE *m = fopen(p, restart ? "w" : "a"); if (m) { fputc('1', m); fclose(m); } else rc |= 5; }
    free(ev); printf("sphere N=%d R=%d lon0=%g pieces drawn=%d hidden=%d\n", N, R, lon0, drawn, hid); return rc ? 5 : 0; }

static int cmd_poles(const char *in, double lon0, int R) {
    Flat F; if (load_flat(in, &F)) return 5; int N = 2 * R + 1;
    for (int cy = 0; cy < N; cy++) { unsigned char seen[MAXW] = { 0 }; int cols = 0, distinct = 0, ty0 = -1;
        for (int cx = 0; cx < N; cx++) { int tx, ty, up; if (!ball2tile(F.W, F.H, lon0, R, cx, cy, &tx, &ty, &up)) continue; cols++; ty0 = ty; if (!seen[tx]) { seen[tx] = 1; distinct++; } }
        if (cols) printf("row %d tile_row=%d ball_columns=%d distinct_tile_columns=%d\n", cy, ty0, cols, distinct); }
    return 0; }

static int cmd_stats(const char *in, double lon0, int R) {
    Flat F; if (load_flat(in, &F)) return 5; int N = 2 * R + 1, cols = 0, vis = 0, exact = 0; unsigned char hit[MAXT] = { 0 };
    for (int cy = 0; cy < N; cy++) for (int cx = 0; cx < N; cx++) { int tx, ty, up; if (ball2tile(F.W, F.H, lon0, R, cx, cy, &tx, &ty, &up)) { cols++; hit[ty * F.W + tx] = 1; } }
    for (int i = 0; i < F.W * F.H; i++) vis += hit[i];
    for (int y = 0; y < F.H; y++) for (int x = 0; x < F.W; x++) { int cx, cy, tx, ty; if (tile2ball(F.W, F.H, lon0, R, x, y, &cx, &cy) && ball2tile(F.W, F.H, lon0, R, cx, cy, &tx, &ty, NULL) && tx == x && ty == y) exact++; }
    printf("columns=%d tiles_reached=%d of %d round_trip_exact=%d\n", cols, vis, F.W * F.H, exact); return 0; }

static int cmd_view(const char *dir, int argc, char **argv) {
    char p[PATH_MAX + 16]; snprintf(p, sizeof p, "%s/view.txt", dir); char mode[16] = "flat"; double lon = 0; FILE *f = fopen(p, "r");
    if (f) { char ln[64]; while (fgets(ln, sizeof ln, f)) { if (!strncmp(ln, "mode=", 5)) { char m[16]; if (sscanf(ln + 5, "%15s", m) == 1 && (!strcmp(m, "flat") || !strcmp(m, "sphere"))) strcpy(mode, m); } else if (!strncmp(ln, "lon=", 4)) lon = atof(ln + 4); } fclose(f); }
    if (argc < 1) return 2;
    const char *a = argv[0];
    if (!strcmp(a, "flat") || !strcmp(a, "sphere")) strcpy(mode, a);
    else if (!strcmp(a, "east") || !strcmp(a, "west")) { if (argc < 2) return 2; double d = atof(argv[1]); lon = norm180(lon + (a[0] == 'e' ? d : -d)); }
    else if (strcmp(a, "show")) return 2;
    if (strcmp(a, "show")) { char b[64]; int n = snprintf(b, sizeof b, "mode=%s\nlon=%g\n", mode, lon); if (put(p, b, (size_t)n)) return 5; }
    printf("mode=%s lon=%g\n", mode, lon); return 0; }

int main(int argc, char **argv) {
    mkalpha();
    if (argc >= 5 && !strcmp(argv[1], "project")) return cmd_project(argv[2], argv[3], atof(argv[4]), argc > 5 ? atoi(argv[5]) : DEFR);
    if (argc == 8 && !strcmp(argv[1], "tile2ball")) { int cx, cy; if (tile2ball(atoi(argv[2]), atoi(argv[3]), atof(argv[4]), atoi(argv[5]), atoi(argv[6]), atoi(argv[7]), &cx, &cy)) printf("ball %d %d\n", cx, cy); else printf("far\n"); return 0; }
    if (argc == 8 && !strcmp(argv[1], "ball2tile")) { int tx, ty; if (ball2tile(atoi(argv[2]), atoi(argv[3]), atof(argv[4]), atoi(argv[5]), atoi(argv[6]), atoi(argv[7]), &tx, &ty, NULL)) printf("tile %d %d\n", tx, ty); else printf("empty\n"); return 0; }
    if (argc >= 4 && !strcmp(argv[1], "poles")) return cmd_poles(argv[2], atof(argv[3]), argc > 4 ? atoi(argv[4]) : DEFR);
    if (argc >= 4 && !strcmp(argv[1], "stats")) return cmd_stats(argv[2], atof(argv[3]), argc > 4 ? atoi(argv[4]) : DEFR);
    if (argc >= 4 && !strcmp(argv[1], "view")) return cmd_view(argv[2], argc - 3, argv + 3);
    fprintf(stderr, "usage: see the header of civ_sphere_op.c\n"); return 2; }
