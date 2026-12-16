/* swarm_op (2026-12-14): DERIVED animal swarms (fish schools in a lake, wanderers in a forest): every position is a pure function of (row, fish index, t_ms), nothing stored. Written by claude by hand (the Mac worker was not run).
 *   swarm_op pos  <file.pdl> <t_ms>                    "FISH | school | k | x | y | dir" (3 decimals)
 *   swarm_op rows <file.pdl> <t_ms>                    events rows "X Y r g b name 0 dir 0" (cells rounded)
 *   swarm_op check <file.pdl> <t0> <t1> <step> x0 y0 x1 y1   every fish of every school inside the rect at every sample, else exit 1
 * FILE rows: SCHOOL | id | name | cx,cy | hw,hh | n | speed | spread | r,g,b | phase_deg
 *   region = rect centre cx,cy half sizes hw,hh. ax = hw-spread, ay = hh-spread (both must be >= 0, else exit 3).
 *   centre(t) = (cx + ax*sin(th + phase), cy + ay*sin(0.7*thy + phase)), th = speed*t/1000/ax, thy = speed*t/1000/ay (ax or ay 0: that axis fixed at c).
 *   fish k offset = spread*(0.5*sin(p1+w1*s) + 0.5*sin(p2+w2*s)) per axis, s = t/1000, with phases p and rates w = (0.5..1.5)*speed/max(spread,1e-9)... from FNV-1a of "<id>#<k>#<axis><j>"; spread 0 = every fish exactly on the centre. |offset| <= spread so the fish stays inside the rect.
 *   dir = heading from position(t+100ms)-position(t): 6 east 4 west 2 south(+y) 8 north; no motion = 2.
 * Exit 0 ok, 1 check failed, 2 usage, 3 bad file. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/swarm_op.+x ops/swarm_op.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { char id[48], name[48]; double cx, cy, hw, hh, speed, spread, ph; int n, r, g, b; } S;
static S sc[32]; static int ns;
static double hv(const char *id, int k, const char *tag) { char b[160]; snprintf(b, sizeof b, "%s#%d#%s", id, k, tag); unsigned long long h = 1469598103934665603ULL; for (char *p = b; *p; p++) { h ^= (unsigned char)*p; h *= 1099511628211ULL; } return (double)(h >> 11) / 9007199254740992.0; }
static int load(const char *f) { FILE *p = fopen(f, "r"); char l[1000]; if (!p) return 0;
    while (fgets(l, sizeof l, p)) { char *h = strchr(l, '#'); if (h) *h = 0; S s; memset(&s, 0, sizeof s);
        if (sscanf(l, " SCHOOL | %47[^| ] | %47[^| ] | %lf,%lf | %lf,%lf | %d | %lf | %lf | %d,%d,%d | %lf", s.id, s.name, &s.cx, &s.cy, &s.hw, &s.hh, &s.n, &s.speed, &s.spread, &s.r, &s.g, &s.b, &s.ph) == 13) {
            if (ns >= 32 || s.n < 1 || s.n > 64 || s.spread < 0 || s.hw - s.spread < 0 || s.hh - s.spread < 0) { fclose(p); return 0; } sc[ns++] = s; } }
    fclose(p); return ns > 0; }
static void at(const S *s, int k, double t, double *x, double *y) { double u = t / 1000.0, ax = s->hw - s->spread, ay = s->hh - s->spread, ph = s->ph * M_PI / 180.0, cx = s->cx, cy = s->cy;
    if (ax > 0) { cx += ax * sin(s->speed * u / ax + ph); }
    if (ay > 0) { cy += ay * sin(0.7 * s->speed * u / ay + ph); }
    double ox = 0, oy = 0;
    if (s->spread > 0) { double sp = s->spread; const char *tg[4] = { "x1", "x2", "y1", "y2" }, *wt[4] = { "wx1", "wx2", "wy1", "wy2" }; double v[4];
        for (int j = 0; j < 4; j++) { double p = 2 * M_PI * hv(s->id, k, tg[j]), r = (0.5 + hv(s->id, k, wt[j])) * s->speed / sp; v[j] = sin(p + r * u); }
        ox = sp * (0.5 * v[0] + 0.5 * v[1]); oy = sp * (0.5 * v[2] + 0.5 * v[3]); }
    *x = cx + ox; *y = cy + oy; }
static int dirof(const S *s, int k, double t) { double x0, y0, x1, y1; at(s, k, t, &x0, &y0); at(s, k, t + 100, &x1, &y1); double dx = x1 - x0, dy = y1 - y0; if (fabs(dx) < 1e-9 && fabs(dy) < 1e-9) return 2; if (fabs(dx) >= fabs(dy)) return dx > 0 ? 6 : 4; return dy > 0 ? 2 : 8; }
int main(int c, char **v) {
    if (c < 4) { fprintf(stderr, "usage: swarm_op pos|rows <file> <t_ms> | check <file> t0 t1 step x0 y0 x1 y1\n"); return 2; }
    if (!load(v[2])) { fprintf(stderr, "swarm_op: bad or unreadable file\n"); return 3; }
    double x, y;
    if (!strcmp(v[1], "pos") || !strcmp(v[1], "rows")) { double t = atof(v[3]); int rows = v[1][0] == 'r';
        for (int i = 0; i < ns; i++) for (int k = 0; k < sc[i].n; k++) { at(&sc[i], k, t, &x, &y); int d = dirof(&sc[i], k, t);
            if (rows) printf("%d %d %d %d %d %s 0 %d 0\n", (int)floor(x + 0.5), (int)floor(y + 0.5), sc[i].r, sc[i].g, sc[i].b, sc[i].name, d); else printf("FISH | %s | %d | %.3f | %.3f | %d\n", sc[i].id, k, x, y, d); }
        return 0; }
    if (!strcmp(v[1], "check") && c == 10) { double t0 = atof(v[3]), t1 = atof(v[4]), st = atof(v[5]), X0 = atof(v[6]), Y0 = atof(v[7]), X1 = atof(v[8]), Y1 = atof(v[9]); long n = 0; if (st <= 0) return 2;
        for (double t = t0; t <= t1; t += st, n++) for (int i = 0; i < ns; i++) for (int k = 0; k < sc[i].n; k++) { at(&sc[i], k, t, &x, &y); if (x < X0 || x > X1 || y < Y0 || y > Y1) { printf("OUTSIDE | %s | %d | t=%.0f | %.3f | %.3f\n", sc[i].id, k, t, x, y); return 1; } }
        printf("OK | samples %ld\n", n); return 0; }
    return 2; }
