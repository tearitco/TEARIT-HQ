/* race_track_op - turn a closed list of CONTROL POINTS into a drivable road board (2026-12-24, book `races`, page `kang`; reusable for every race track, the friend's routes included).
 * Usage: race_track_op <track.pdl> <out_desk_dir>
 *   track.pdl rows: `TRACK | name | text`, `GRID | width | height` (cells, 1 cell = 1 m), `ROAD | width_cells`, `CAR | rig name | rows back from the line`, `P | x | z` (control points in order; the loop closes itself), `CHECK | every_m` (checkpoint spacing, default 150), `#` comments.
 *   The centre line is a closed uniform Catmull-Rom spline through the points (smooth, passes through every point), sampled densely; every cell within half the road width of it becomes road.
 * Writes into <out_desk_dir>: map.txt (glyphs: `.` ground, `R` road, `H` start/finish line), cells.txt (header + one `tx,ty` atlas tile per cell: ground 14,0, road 13,0, line 5,0: the tiles of the Charleston atlas, copy that desk's cells.rgba),
 *   events.txt (the car on the grid, the possessed marine beside it), route.pdl (`LEN | metres`, `S | i | x | z | yaw_deg` every ~4 m along the centre line, `CP | n | s_m | x | z` checkpoints: the lap and checkpoint ops read ONLY this file, never the picture).
 * stdout: `track=<name> length_m=<n> samples=<n> checkpoints=<n> road_cells=<n>`. Exit 0 ok | 2 usage or bad file | 3 a control point outside the grid or fewer than 4 points | 6 write failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_track_op.+x ops/race_track_op.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXP 64
#define MAXS 20000
static double px[MAXP], pz[MAXP]; static int np;
static void cr(int i, double t, double *x, double *z) {   /* uniform Catmull-Rom between point i and i+1 (closed) */
    const int a = (i - 1 + np) % np, b = i % np, c = (i + 1) % np, d = (i + 2) % np; double t2 = t * t, t3 = t2 * t;
    *x = 0.5 * ((2 * px[b]) + (-px[a] + px[c]) * t + (2 * px[a] - 5 * px[b] + 4 * px[c] - px[d]) * t2 + (-px[a] + 3 * px[b] - 3 * px[c] + px[d]) * t3);
    *z = 0.5 * ((2 * pz[b]) + (-pz[a] + pz[c]) * t + (2 * pz[a] - 5 * pz[b] + 4 * pz[c] - pz[d]) * t2 + (-pz[a] + 3 * pz[b] - 3 * pz[c] + pz[d]) * t3);
}
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: race_track_op <track.pdl> <out_desk_dir>\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) { fprintf(stderr, "race_track_op: cannot read %s\n", argv[1]); return 2; }
    char line[300], name[96] = "track", rig[48] = "sedan"; int W = 0, H = 0, roadw = 12, back = 8, every = 150;
    while (fgets(line, sizeof line, f)) {
        double a, b; char s[96];
        if (sscanf(line, "TRACK | %95[^|\n]", s) == 1) { size_t l = strlen(s); while (l && s[l - 1] == ' ') s[--l] = 0; snprintf(name, sizeof name, "%s", s); }
        else if (sscanf(line, "GRID | %lf | %lf", &a, &b) == 2) { W = (int)a; H = (int)b; }
        else if (sscanf(line, "ROAD | %lf", &a) == 1) roadw = (int)a;
        else if (sscanf(line, "CAR | %47[^ |] | %lf", rig, &a) == 2) back = (int)a;
        else if (sscanf(line, "CHECK | %lf", &a) == 1) every = (int)a;
        else if (sscanf(line, "P | %lf | %lf", &a, &b) == 2 && np < MAXP) { px[np] = a; pz[np] = b; np++; }
    }
    fclose(f);
    if (W < 20 || H < 20 || W > 2000 || H > 2000 || roadw < 2 || roadw > 60 || every < 20) { fprintf(stderr, "race_track_op: bad GRID, ROAD or CHECK\n"); return 2; }
    if (np < 4) { fprintf(stderr, "race_track_op: need at least 4 control points\n"); return 3; }
    for (int i = 0; i < np; i++) if (px[i] < roadw || pz[i] < roadw || px[i] >= W - roadw || pz[i] >= H - roadw) { fprintf(stderr, "race_track_op: control point %d is outside the grid\n", i); return 3; }
    static double sx[MAXS], sz[MAXS]; int ns = 0;
    for (int i = 0; i < np; i++) for (int k = 0; k < 200 && ns < MAXS; k++) cr(i, k / 200.0, &sx[ns], &sz[ns]), ns++;
    static double cum[MAXS]; cum[0] = 0;
    for (int i = 1; i < ns; i++) cum[i] = cum[i - 1] + hypot(sx[i] - sx[i - 1], sz[i] - sz[i - 1]);
    double len = cum[ns - 1] + hypot(sx[0] - sx[ns - 1], sz[0] - sz[ns - 1]);
    char *map = malloc((size_t)W * H); if (!map) return 6; memset(map, '.', (size_t)W * H);
    double hw = roadw / 2.0; int road = 0;
    for (int i = 0; i < ns; i++) for (int dz = -(int)hw - 1; dz <= (int)hw + 1; dz++) for (int dx = -(int)hw - 1; dx <= (int)hw + 1; dx++) {
        int cx = (int)floor(sx[i]) + dx, cz = (int)floor(sz[i]) + dz; if (cx < 0 || cz < 0 || cx >= W || cz >= H) continue;
        double ddx = cx + 0.5 - sx[i], ddz = cz + 0.5 - sz[i]; if (ddx * ddx + ddz * ddz <= hw * hw) map[(size_t)cz * W + cx] = 'R'; }
    double yaw0 = atan2(sz[3] - sz[0], sx[3] - sx[0]), nx = -sin(yaw0), nz = cos(yaw0);   /* the start line: two cells thick, across the road at sample 0 */
    for (int t = 0; t < 2; t++) for (double o = -hw; o <= hw; o += 0.5) { int cx = (int)floor(sx[0] + cos(yaw0) * t + nx * o), cz = (int)floor(sz[0] + sin(yaw0) * t + nz * o); if (cx >= 0 && cz >= 0 && cx < W && cz < H && map[(size_t)cz * W + cx] == 'R') map[(size_t)cz * W + cx] = 'H'; }
    for (size_t i = 0; i < (size_t)W * H; i++) if (map[i] == 'R' || map[i] == 'H') road++;
    char p[1200]; FILE *o;
    snprintf(p, sizeof p, "%s/map.txt", argv[2]); if (!(o = fopen(p, "w"))) return 6; for (int z = 0; z < H; z++) { fwrite(map + (size_t)z * W, 1, (size_t)W, o); fputc('\n', o); } if (fclose(o)) return 6;
    snprintf(p, sizeof p, "%s/cells.txt", argv[2]); if (!(o = fopen(p, "w"))) return 6;
    fprintf(o, "width=%d\nheight=%d\ntile_px=48\natlas_cols=16\natlas_tiles=16\nauto_possess=rig:%s\ncells\n", W, H, rig);
    for (int z = 0; z < H; z++) { for (int x = 0; x < W; x++) { char g = map[(size_t)z * W + x]; fprintf(o, "%s%s", g == 'R' ? "13,0" : g == 'H' ? "5,0" : "14,0", x + 1 < W ? " " : "\n"); } } if (fclose(o)) return 6;
    snprintf(p, sizeof p, "%s/route.pdl", argv[2]); if (!(o = fopen(p, "w"))) return 6;
    fprintf(o, "# route.pdl: written by race_track_op from %s. LEN metres; S = centre-line samples (x z yaw in degrees); CP = checkpoints (distance from the line, position).\nLEN | %.0f\n", name, len);
    int rows = 0, cps = 0; double nexts = 0, nextcp = every;
    for (int i = 0; i < ns; i++) { if (cum[i] + 0.0001 >= nexts || i == 0) { double dx = sx[(i + 3) % ns] - sx[i], dz = sz[(i + 3) % ns] - sz[i]; fprintf(o, "S | %d | %.1f | %.1f | %.1f\n", rows++, sx[i], sz[i], atan2(dz, dx) * 180.0 / M_PI); nexts = cum[i] + 4; }
        if (cum[i] >= nextcp && nextcp < len - every / 2.0) { fprintf(o, "CP | %d | %.0f | %.1f | %.1f\n", ++cps, cum[i], sx[i], sz[i]); nextcp += every; } }
    if (fclose(o)) return 6;
    int sidx = (int)(back * ns / len) % ns, bi = ((ns - sidx) % ns); double cxm = sx[bi], czm = sz[bi]; double dxm = sx[(bi + 3) % ns] - sx[bi], dzm = sz[(bi + 3) % ns] - sz[bi];
    int dir = fabs(dxm) >= fabs(dzm) ? (dxm > 0 ? 6 : 4) : (dzm > 0 ? 2 : 8);
    snprintf(p, sizeof p, "%s/events.txt", argv[2]); if (!(o = fopen(p, "w"))) return 6;
    fprintf(o, "%d %d 190 40 40 rig:%s 0 %d 0\n%d %d 200 160 120 rig:eli 0 %d 20\n", (int)cxm, (int)czm, rig, dir, (int)cxm, (int)czm, dir);   /* the possessed car and its seated driver (the player IS the car) */
    if (fclose(o)) return 6;
    free(map);
    printf("track=%s length_m=%.0f samples=%d checkpoints=%d road_cells=%d\n", name, len, rows, cps, road);
    return 0;
}
