/* race_track_op - turn a list of CONTROL POINTS into a drivable road board (2026-12-24, book `races`; reusable for every race track, the friend's routes included).
 * Usage: race_track_op <track.pdl> <out_desk_dir>
 *   track.pdl rows: `TRACK | name | text`, `GRID | width | height` (cells, 1 cell = 1 m), `ROAD | width_cells`, `CAR | rig name | rows back from the line`, `LOOP | 1 or 0` (default 1), `P | x | z` (control points in order), `CHECK | every_m` (checkpoint spacing, default 150).
 *   LOOP 1: the centre line is a CLOSED uniform Catmull-Rom spline through the points (it closes itself; the start line is at point 0). LOOP 0: an OPEN point-to-point route (the ends are clamped); the start line is at point 0, the car starts `back` metres BEFORE it on a straight lead-in, and the finish is the LAST sample.
 *   Every cell within half the road width of the centre line becomes road.
 * Writes into <out_desk_dir>: map.txt (glyphs: `.` ground, `R` road, `H` start line), cells.txt (header + one `tx,ty` atlas tile per cell: ground 14,0, road 13,0, line 5,0: the tiles of the Charleston atlas, copy that desk's cells.rgba),
 *   events.txt (the car on the grid, the possessed driver), route.pdl (`LEN | metres`, `LOOP | 0 or 1`, `S | i | x | z | yaw_deg` samples at equal spacing along the centre line (closed: sample i at i x LEN / n; open: sample i at i x LEN / (n - 1), the last one is the finish), `CP | n | s_m | x | z` checkpoints: the lap, checkpoint and rival ops read ONLY this file, never the picture)
 * stdout: `track=<name> length_m=<n> samples=<n> checkpoints=<n> road_cells=<n> loop=<0|1>`. Exit 0 ok | 2 usage or bad file | 3 a control point outside the grid or too few points | 6 write failed.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_track_op.+x ops/race_track_op.c -lm */
#include <math.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "race_relief.c"
#define MAXP 256
#define MAXS 80000
static double px[MAXP], pz[MAXP]; static int np, loop = 1, lapsrow = 0, groundtile = 14, relief_on = 0, rl_flat = 22, rl_ramp = 100; static double rl_amp = 0, rl_scale = 70; static unsigned rl_seed = 1;
static void cr(int i, double t, double *x, double *z) {   /* uniform Catmull-Rom between point i and i+1: closed (modulo) or open (ends clamped) */
    int a, b, c, d;
    if (loop) { a = (i - 1 + np) % np; b = i % np; c = (i + 1) % np; d = (i + 2) % np; }
    else { a = i - 1 < 0 ? 0 : i - 1; b = i; c = i + 1 > np - 1 ? np - 1 : i + 1; d = i + 2 > np - 1 ? np - 1 : i + 2; }
    double t2 = t * t, t3 = t2 * t;
    *x = 0.5 * ((2 * px[b]) + (-px[a] + px[c]) * t + (2 * px[a] - 5 * px[b] + 4 * px[c] - px[d]) * t2 + (-px[a] + 3 * px[b] - 3 * px[c] + px[d]) * t3);
    *z = 0.5 * ((2 * pz[b]) + (-pz[a] + pz[c]) * t + (2 * pz[a] - 5 * pz[b] + 4 * pz[c] - pz[d]) * t2 + (-pz[a] + 3 * pz[b] - 3 * pz[c] + pz[d]) * t3);
}
/* ATOMIC WRITES (2026-12-24): the page hook reruns this op on EVERY page open, and a big board takes seconds; the engine reads these files while it opens the page, and a half-written cells.txt made it load nothing (an all-sky window). Write <name>.tmp, then rename over the real file (same directory, atomic): a reader sees the old complete file or the new one, never a part. */
static FILE *wopen(const char *final_path, char *tmp) { snprintf(tmp, 1210, "%s.tmp", final_path); return fopen(tmp, "w"); }
#define BOARD_VER 1   /* bump when map/cells generation changes */
static char stamp_want[96];
static int wdone(FILE *o, const char *tmp, const char *final_path) { if (fclose(o)) { return 1; } return rename(tmp, final_path) != 0; }
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: race_track_op <track.pdl> <out_desk_dir>\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) { fprintf(stderr, "race_track_op: cannot read %s\n", argv[1]); return 2; }
    char line[300], name[96] = "track", rig[48] = "sedan"; int W = 0, H = 0, roadw = 12, back = 8, every = 150;
    while (fgets(line, sizeof line, f)) {
        double a, b, c5, d5, e5; char s[96];
        if (sscanf(line, "TRACK | %95[^|\n]", s) == 1) { size_t l = strlen(s); while (l && s[l - 1] == ' ') s[--l] = 0; snprintf(name, sizeof name, "%s", s); }
        else if (sscanf(line, "GRID | %lf | %lf", &a, &b) == 2) { W = (int)a; H = (int)b; }
        else if (sscanf(line, "ROAD | %lf", &a) == 1) roadw = (int)a;
        else if (sscanf(line, "CAR | %47[^ |] | %lf", rig, &a) == 2) back = (int)a;
        else if (sscanf(line, "CHECK | %lf", &a) == 1) every = (int)a;
        else if (sscanf(line, "LOOP | %lf", &a) == 1) loop = a != 0;
        else if (sscanf(line, "LAPS | %lf", &a) == 1) lapsrow = (int)a;
        else if (sscanf(line, "GROUND | %lf", &a) == 1) { groundtile = (int)a; if (groundtile < 0 || groundtile > 15) groundtile = 14; }   /* the floor tile of the plain (default 14); a page with relief uses a grass tile */
        else if (sscanf(line, "RELIEF | %lf | %lf | %lf | %lf | %lf", &a, &b, &c5, &d5, &e5) == 5) { rl_amp = a; rl_flat = (int)b; rl_ramp = (int)c5; rl_seed = (unsigned)d5; rl_scale = e5; relief_on = a > 0 && a <= RL_MAXLV; }   /* RELIEF | amp levels | flat cells | ramp cells | seed | scale cells */
        else if (sscanf(line, "P | %lf | %lf", &a, &b) == 2) { if (np >= MAXP) { fprintf(stderr, "race_track_op: more than %d control points (raise MAXP)\n", MAXP); return 2; } px[np] = a; pz[np] = b; np++; }   /* a point past the table is REFUSED, never dropped */
    }
    fclose(f);
    if (W < 20 || H < 20 || W > 4096 || H > 4096 || roadw < 2 || roadw > 60 || every < 20) { fprintf(stderr, "race_track_op: bad GRID, ROAD or CHECK\n"); return 2; }
    if (np < (loop ? 4 : 3)) { fprintf(stderr, "race_track_op: need at least %d control points\n", loop ? 4 : 3); return 3; }
    for (int i = 0; i < np; i++) if (px[i] < roadw || pz[i] < roadw || px[i] >= W - roadw || pz[i] >= H - roadw) { fprintf(stderr, "race_track_op: control point %d is outside the grid\n", i); return 3; }
    static double sx[MAXS], sz[MAXS]; int ns = 0;
    for (int i = 0; i < (loop ? np : np - 1); i++) for (int k = 0; k < 200 && ns < MAXS; k++) cr(i, k / 200.0, &sx[ns], &sz[ns]), ns++;
    if (!loop && ns < MAXS) { sx[ns] = px[np - 1]; sz[ns] = pz[np - 1]; ns++; }   /* the open route ends exactly on its last control point */
    static double cum[MAXS]; cum[0] = 0;
    for (int i = 1; i < ns; i++) cum[i] = cum[i - 1] + hypot(sx[i] - sx[i - 1], sz[i] - sz[i - 1]);
    double len = cum[ns - 1] + (loop ? hypot(sx[0] - sx[ns - 1], sz[0] - sz[ns - 1]) : 0.0);
    double yaw0 = atan2(sz[3 < ns ? 3 : ns - 1] - sz[0], sx[3 < ns ? 3 : ns - 1] - sx[0]), tx0 = cos(yaw0), tz0 = sin(yaw0);
    /* BOARD CACHE (2026-12-24, owner: "cpu is so high lately"): the page hook runs this op on EVERY page open to refresh the start grid, and on a big road the board (road marking, relief noise, 5 M cells to write) is seconds of full-core CPU for files that did not change. board.stamp holds a hash of the track file plus a code version: when it matches and map.txt and cells.txt exist, the board is NOT rebuilt (route.pdl and events.txt still are). Bump BOARD_VER when the generation code changes. */
    char p[1200], tp[1210]; FILE *o; char *map = NULL; int road = 0, nhill = 0, maxlev = 0, skip_board = 0;
    {   unsigned long long fh = 1469598103934665603ULL; FILE *tf = fopen(argv[1], "rb"); int ch; while (tf && (ch = fgetc(tf)) != EOF) { fh ^= (unsigned char)ch; fh *= 1099511628211ULL; } if (tf) { fclose(tf); }
        snprintf(stamp_want, sizeof stamp_want, "fnv=%016llx v=%d", fh, BOARD_VER);
        snprintf(p, sizeof p, "%s/board.stamp", argv[2]); FILE *sf = fopen(p, "r"); char have[96] = ""; if (sf) { if (fgets(have, sizeof have, sf)) { have[strcspn(have, "\r\n")] = 0; } fclose(sf); }
        char q1[1200], q2[1200]; snprintf(q1, sizeof q1, "%s/map.txt", argv[2]); snprintf(q2, sizeof q2, "%s/cells.txt", argv[2]);
        skip_board = !strcmp(have, stamp_want) && access(q1, R_OK) == 0 && access(q2, R_OK) == 0; }
    if (!skip_board) {
    map = malloc((size_t)W * H); if (!map) return 6; memset(map, '.', (size_t)W * H);
    double hw = roadw / 2.0; road = 0;
    int lead = loop ? 0 : back + 6;   /* an open route has a straight lead-in before point 0 for the grid */
    for (int i = -lead; i < ns; i++) { double qx = i < 0 ? sx[0] + tx0 * i : sx[i], qz = i < 0 ? sz[0] + tz0 * i : sz[i];
        for (int dz = -(int)hw - 1; dz <= (int)hw + 1; dz++) for (int dx = -(int)hw - 1; dx <= (int)hw + 1; dx++) {
            int cx = (int)floor(qx) + dx, cz = (int)floor(qz) + dz; if (cx < 0 || cz < 0 || cx >= W || cz >= H) continue;
            double ddx = cx + 0.5 - qx, ddz = cz + 0.5 - qz; if (ddx * ddx + ddz * ddz <= hw * hw) map[(size_t)cz * W + cx] = 'R'; } }
    double nx = -tz0, nz = tx0;   /* the start line: two cells thick, across the road at sample 0 */
    for (int t = 0; t < 2; t++) for (double o = -hw; o <= hw; o += 0.5) { int cx = (int)floor(sx[0] + tx0 * t + nx * o), cz = (int)floor(sz[0] + tz0 * t + nz * o); if (cx >= 0 && cz >= 0 && cx < W && cz < H && map[(size_t)cz * W + cx] == 'R') map[(size_t)cz * W + cx] = 'H'; }
    for (size_t i = 0; i < (size_t)W * H; i++) if (map[i] == 'R' || map[i] == 'H') road++;
    nhill = 0; maxlev = 0;
    if (relief_on) { unsigned char *lev = (unsigned char *)malloc((size_t)W * H); if (!lev) return 6; if (rl_levels(lev, map, W, H, rl_amp, rl_flat, rl_ramp, rl_seed, rl_scale)) { free(lev); return 6; }
        for (size_t i = 0; i < (size_t)W * H; i++) {
            if (lev[i]) { map[i] = RL_LETTERS[lev[i] - 1]; nhill++; if (lev[i] > maxlev) { maxlev = lev[i]; } } }
        free(lev); }   /* the road stays level 0; hills are glyphs whose EXTRUDE rows are in the desk extrusion.pdl */
    snprintf(p, sizeof p, "%s/map.txt", argv[2]); if (!(o = wopen(p, tp))) return 6; for (int z = 0; z < H; z++) { fwrite(map + (size_t)z * W, 1, (size_t)W, o); fputc('\n', o); } if (wdone(o, tp, p)) return 6;
    snprintf(p, sizeof p, "%s/cells.txt", argv[2]); if (!(o = wopen(p, tp))) return 6;
    fprintf(o, "width=%d\nheight=%d\ntile_px=48\natlas_cols=16\natlas_tiles=16\nauto_possess=rig:%s\ncells\n", W, H, rig);
    char gs[16], hs[16]; snprintf(gs, sizeof gs, "%d,0", groundtile); snprintf(hs, sizeof hs, "%d,%d", groundtile, groundtile);   /* a hill column wears the ground tile on top AND on its side */
    for (int z = 0; z < H; z++) { for (int x = 0; x < W; x++) { char g = map[(size_t)z * W + x]; fprintf(o, "%s%s", g == (char)0x52 ? "13,0" : g == (char)0x48 ? "5,0" : rl_level_of(g) ? hs : gs, x + 1 < W ? " " : "\n"); } } if (wdone(o, tp, p)) return 6;
    snprintf(p, sizeof p, "%s/board.stamp", argv[2]); if (!(o = wopen(p, tp))) return 6; fprintf(o, "%s\n", stamp_want); if (wdone(o, tp, p)) return 6;
    }   /* end of the board build (skipped when board.stamp matches) */
    snprintf(p, sizeof p, "%s/route.pdl", argv[2]); if (!(o = wopen(p, tp))) return 6;
    fprintf(o, "# route.pdl: written by race_track_op from %s. LEN metres; LOOP 1 closed, 0 open (point to point); S = centre-line samples at equal spacing (x z yaw in degrees); CP = checkpoints (distance from the start, position).\nLEN | %.0f\nLOOP | %d\n", name, len, loop);
    if (lapsrow > 0) fprintf(o, "LAPS | %d\n", lapsrow);   /* a track's own lap count (a closed 9 km road is one lap); race_rules reads it for closed routes */
    int nrows = (int)ceil(len / 4.2); if (nrows < 8) nrows = 8; int cps = 0; double nextcp = every; int ci = 0;
    for (int k = 0; k < (loop ? nrows : nrows + 1); k++) {
        double target = loop ? k * len / nrows : (k == nrows ? cum[ns - 1] : k * cum[ns - 1] / nrows); while (ci < ns - 1 && cum[ci + 1] <= target) ci++;
        int j = ci + 3 < ns ? ci + 3 : (loop ? (ci + 3) % ns : ns - 1), j0 = (!loop && ci + 3 >= ns) ? (ns - 4 > 0 ? ns - 4 : 0) : ci;
        double dx = sx[j] - sx[j0], dz = sz[j] - sz[j0]; fprintf(o, "S | %d | %.1f | %.1f | %.1f\n", k, sx[ci], sz[ci], atan2(dz, dx) * 180.0 / M_PI);
        if (cum[ci] >= nextcp && nextcp < len - every / 2.0) { if (cps >= 64) { fclose(o); fprintf(stderr, "race_track_op: more than 64 checkpoints (raise CHECK)\n"); return 2; } fprintf(o, "CP | %d | %.0f | %.1f | %.1f\n", ++cps, cum[ci], sx[ci], sz[ci]); nextcp += every; } }
    if (wdone(o, tp, p)) return 6;
    double cxm, czm; int dir;
    if (loop) { int sidx = (int)(back * ns / len) % ns, bi = ((ns - sidx) % ns); cxm = sx[bi]; czm = sz[bi]; double dxm = sx[(bi + 3) % ns] - sx[bi], dzm = sz[(bi + 3) % ns] - sz[bi]; dir = fabs(dxm) >= fabs(dzm) ? (dxm > 0 ? 6 : 4) : (dzm > 0 ? 2 : 8); }
    else { cxm = sx[0] - tx0 * back; czm = sz[0] - tz0 * back; dir = fabs(tx0) >= fabs(tz0) ? (tx0 > 0 ? 6 : 4) : (tz0 > 0 ? 2 : 8); }
    snprintf(p, sizeof p, "%s/events.txt", argv[2]); if (!(o = wopen(p, tp))) return 6;
    fprintf(o, "%d %d 190 40 40 rig:%s 0 %d 0\n%d %d 200 160 120 rig:eli 0 %d 20\n", (int)cxm, (int)czm, rig, dir, (int)cxm, (int)czm, dir);   /* the possessed car and its seated driver (the player IS the car) */
    if (wdone(o, tp, p)) return 6;
    free(map);
    printf("track=%s length_m=%.0f samples=%d checkpoints=%d road_cells=%d loop=%d hill_cells=%d max_level=%d board=%s\n", name, len, loop ? nrows : nrows + 1, cps, road, loop, nhill, maxlev, skip_board ? "cached" : "built");
    return 0;
}
