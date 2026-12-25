/* race_ai.c - the friend's RIVAL DRIVER as PURE functions (2026-12-24, book races, M3). Text-include: races_driver.c (live) and race_ai_op.c (CLI for the harness).
 * READ in Riva.html (Grok R1, RIVA-ANATOMY.md line 44; the friend's code lines 1555 to 1558, checked by Claude): a rival is NOT the car physics. Its target speed is clamp(pace + 2.55 x index - curvature x 23 + sin(d x 0.013) x 2.1, 14, 41), where the curvature is the angle between the route heading here and 42 m ahead (radians), d the distance driven; the speed eases toward the target (at most +8 m/s2 up, -12 m/s2 down); the rival keeps its own lane. No collisions: rivals are ghosts (honest: the player cannot bump them yet).
 * Numbers are RULE rows (rules.pdl); the route is route.pdl (race_track_op): `S | i | x | z | yaw_deg` samples of a CLOSED centre line, sample i at distance i x LEN / n. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define AI_MAXS 8192
typedef struct { int n, loop; double x[AI_MAXS], z[AI_MAXS], yaw[AI_MAXS], len; } AiRoute;   /* yaw in radians; loop 0 = an open route: sample i at i x len / (n - 1), d is clamped to 0..len (before 0 it runs back along the first heading) */
typedef struct { double d, v, lane; } AiRival;
typedef struct { double add, vmin, vmax, look, gain, up, down; } AiPar;
static double ai_rule(const char *file, const char *name, int *miss) {
    FILE *f = fopen(file, "r"); char b[256]; if (!f) { *miss = 1; return 0; }
    while (fgets(b, sizeof b, f)) { char nm[96]; long long v; if (sscanf(b, "RULE | %95[^ ] | %lld", nm, &v) == 2 && !strcmp(nm, name)) { fclose(f); return (double)v; } }
    fclose(f); *miss = 1; return 0;
}
static int ai_par_load(const char *rules, AiPar *p) {
    int m = 0; p->add = ai_rule(rules, "rival_index_add_x100", &m) / 100.0; p->vmin = ai_rule(rules, "rival_speed_min", &m); p->vmax = ai_rule(rules, "rival_speed_max", &m); p->look = ai_rule(rules, "rival_lookahead_m", &m);
    p->gain = ai_rule(rules, "rival_curve_gain", &m); p->up = ai_rule(rules, "rival_accel_x10", &m) / 10.0; p->down = ai_rule(rules, "rival_brake_x10", &m) / 10.0; return m ? 9 : 0;
}
static int ai_route_load(const char *route, AiRoute *r) {
    memset(r, 0, sizeof *r); r->loop = 1; FILE *f = fopen(route, "r"); if (!f) return 3; char b[256];
    while (fgets(b, sizeof b, f)) { int i; double x, z, y, l; if (sscanf(b, "S | %d | %lf | %lf | %lf", &i, &x, &z, &y) == 4 && i == r->n) { if (r->n >= AI_MAXS) { fclose(f); return 9; }   /* a route longer than the table is REFUSED, never cut */  r->x[i] = x; r->z[i] = z; r->yaw[i] = y * M_PI / 180.0; r->n++; } else if (sscanf(b, "LEN | %lf", &l) == 1) r->len = l; else if (sscanf(b, "LOOP | %lf", &l) == 1) r->loop = l != 0; }
    fclose(f); return (r->n >= 8 && r->len > 10) ? 0 : 9;
}
static double ai_wrap(double a) { return atan2(sin(a), cos(a)); }
/* the centre line at distance d (a closed loop): position and heading */
static void ai_at(const AiRoute *r, double d, double *x, double *z, double *yaw) {
    if (!r->loop) {   /* an open route: before the start it runs back along the first heading (the grid), after the end it stays on the last sample */
        if (d <= 0) { *yaw = r->yaw[0]; *x = r->x[0] + cos(r->yaw[0]) * d; *z = r->z[0] + sin(r->yaw[0]) * d; return; }
        if (d >= r->len) { *x = r->x[r->n - 1]; *z = r->z[r->n - 1]; *yaw = r->yaw[r->n - 1]; return; }
        double fo = d / r->len * (r->n - 1); int io = (int)fo; if (io > r->n - 2) io = r->n - 2; double wo = fo - io;
        *x = r->x[io] + (r->x[io + 1] - r->x[io]) * wo; *z = r->z[io] + (r->z[io + 1] - r->z[io]) * wo; *yaw = r->yaw[io] + ai_wrap(r->yaw[io + 1] - r->yaw[io]) * wo; return;
    }
    double u = fmod(d, r->len); if (u < 0) u += r->len; double fi = u / r->len * r->n; int i = (int)fi % r->n, j = (i + 1) % r->n; double w = fi - floor(fi);
    *x = r->x[i] + (r->x[j] - r->x[i]) * w; *z = r->z[i] + (r->z[j] - r->z[i]) * w; *yaw = r->yaw[i] + ai_wrap(r->yaw[j] - r->yaw[i]) * w;
}
static double ai_curv(const AiRoute *r, double d, double look) { double x, z, y0, y1; ai_at(r, d, &x, &z, &y0); ai_at(r, d + look, &x, &z, &y1); return fabs(ai_wrap(y0 - y1)); }
static double ai_target(const AiPar *p, double pace, int index, double curv, double d) {
    double t = pace + p->add * index - curv * p->gain + sin(d * 0.013) * 2.1; return t < p->vmin ? p->vmin : t > p->vmax ? p->vmax : t;
}
static double ai_ease(const AiPar *p, double v, double target, double dt) { double dv = target - v, up = p->up * dt, dn = p->down * dt; if (dv > up) dv = up; if (dv < -dn) dv = -dn; return v + dv; }
static void ai_step(AiRival *a, const AiRoute *r, const AiPar *p, double pace, int index, double base_lane, double dt) {
    a->v = ai_ease(p, a->v, ai_target(p, pace, index, ai_curv(r, a->d, p->look), a->d), dt); a->d += a->v * dt; a->lane += (base_lane - a->lane) * (1.0 - exp(-3.0 * dt));
}
