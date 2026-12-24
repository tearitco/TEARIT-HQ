/* race_rules.c - the RACE as PURE functions (2026-12-24, book races, milestone M2): countdown, checkpoints in order, laps, lap times, best lap, finish. Text-include (house rule): races_driver.c (live) and race_rules_op.c (the CLI the harness case calls).
 * Source of the rules: the friend's game (countdown 3.25 s before GO, checkpoints crossed in order, laps) as RULE rows of rules.pdl (`laps`, `checkpoint_radius_m` are GAME CONVENTION numbers: his checkpoint window is in his own track units and was not ported 1:1; `countdown_start_ms` is READ).
 * The track is route.pdl (race_track_op writes it): `S | 0 | x | z | yaw` is the start line, `CP | n | s | x | z` the checkpoints in order. A target is REACHED the first time the car is within the radius of it. Order: CP1 .. CPn, then the line = one lap.
 * State lives in a RaceRun that is a cache of the ledger rows the driver writes (GO, CP, LAP, FINISH); this module holds no file and no clock: the caller passes the elapsed milliseconds. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define RR_MAXCP 64   /* was 16: a 17th checkpoint was ignored without a word and the race could never finish; race_track_op now REFUSES a track that would need more than this */
typedef struct { int n_cp, laps, loop; double cx[RR_MAXCP], cz[RR_MAXCP], lx, lz, radius; long countdown_ms; double len; } RaceTrack;   /* loop 0 = an open point-to-point route: one lap, the line is the LAST sample */
typedef struct { int state, cp_next, lap; long t_ms, lap_start_ms, last_lap_ms, best_ms, lap_ms[32], finish_ms; } RaceRun;   /* state 0 countdown, 1 racing, 2 finished */
enum { RR_NONE = 0, RR_GO = 1, RR_CP = 2, RR_LAP = 3, RR_FINISH = 4 };
static long rr_rule(const char *file, const char *name, int *miss) {
    FILE *f = fopen(file, "r"); char b[256]; if (!f) { *miss = 1; return 0; }
    while (fgets(b, sizeof b, f)) { char n[96]; long long v; if (sscanf(b, "RULE | %95[^ ] | %lld", n, &v) == 2 && !strcmp(n, name)) { fclose(f); return (long)v; } }
    fclose(f); *miss = 1; return 0;
}
/* 0 ok | 3 no route | 9 a rule missing or the route has no line or no checkpoint */
static int rr_load(const char *rules, const char *route, RaceTrack *t) {
    int m = 0; memset(t, 0, sizeof *t); t->laps = (int)rr_rule(rules, "laps", &m); t->radius = (double)rr_rule(rules, "checkpoint_radius_m", &m); t->countdown_ms = rr_rule(rules, "countdown_start_ms", &m);
    if (m) return 9;
    FILE *f = fopen(route, "r"); if (!f) return 3;
    char b[256]; int line = 0, lapsrow = 0; double ex = 0, ez = 0; t->loop = 1;
    while (fgets(b, sizeof b, f)) { int i, n; double s, x, z, y;
        if (sscanf(b, "S | %d | %lf | %lf | %lf", &i, &x, &z, &y) == 4) { if (i == 0) { t->lx = x; t->lz = z; line = 1; } ex = x; ez = z; }
        else if (sscanf(b, "LOOP | %lf", &s) == 1) t->loop = s != 0;
        else if (sscanf(b, "CP | %d | %lf | %lf | %lf", &n, &s, &x, &z) == 4 && n >= 1 && n <= RR_MAXCP && n > t->n_cp) { t->cx[n - 1] = x; t->cz[n - 1] = z; t->n_cp = n; }
        else if (sscanf(b, "LAPS | %lf", &s) == 1) { if (s >= 1 && s <= 30) lapsrow = (int)s; }   /* a track may set its own laps (a 9 km loop is one lap) */
        else if (sscanf(b, "LEN | %lf", &s) == 1) t->len = s; }
    fclose(f); if (t->loop && lapsrow) t->laps = lapsrow; if (!t->loop) { t->lx = ex; t->lz = ez; t->laps = 1; }   /* open route: the finish is the last sample, one lap */
    return (line && t->n_cp > 0 && t->laps > 0 && t->laps <= 30) ? 0 : 9;
}
static void rr_init(RaceRun *r) { memset(r, 0, sizeof *r); r->cp_next = 1; r->best_ms = -1; r->last_lap_ms = -1; }
/* advance dt_ms, the car at (x, z); returns the event of this step (RR_*), and *which = the checkpoint number or the lap number */
static int rr_step(RaceRun *r, const RaceTrack *t, double x, double z, long dt_ms, int *which) {
    *which = 0; if (r->state == 2) return RR_NONE; r->t_ms += dt_ms;
    if (r->state == 0) { if (r->t_ms >= t->countdown_ms) { r->state = 1; r->t_ms = 0; r->lap_start_ms = 0; *which = 0; return RR_GO; } return RR_NONE; }
    int to_line = r->cp_next > t->n_cp; double tx = to_line ? t->lx : t->cx[r->cp_next - 1], tz = to_line ? t->lz : t->cz[r->cp_next - 1];
    if (hypot(x - tx, z - tz) > t->radius) return RR_NONE;
    if (!to_line) { *which = r->cp_next; r->cp_next++; return RR_CP; }
    long lap_ms = r->t_ms - r->lap_start_ms; r->lap_ms[r->lap] = lap_ms; r->last_lap_ms = lap_ms; if (r->best_ms < 0 || lap_ms < r->best_ms) r->best_ms = lap_ms;
    r->lap++; *which = r->lap; r->lap_start_ms = r->t_ms; r->cp_next = 1;
    if (r->lap >= t->laps) { r->state = 2; r->finish_ms = r->t_ms; return RR_FINISH; }
    return RR_LAP;
}
