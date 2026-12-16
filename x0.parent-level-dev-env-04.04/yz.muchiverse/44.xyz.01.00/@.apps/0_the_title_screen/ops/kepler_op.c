/* kepler_op (2026-12-15): MONVERSE orbit physics. Where every body is, as a PURE function of its orbital elements and the clock; nothing is stored, nothing teleports.
 *   kepler_op check <bodies.pdl>                       every body with a parent: Kepler's third law period from a and GM (parent + body) against the period_s the row lists; FAIL when off by more than its tol_pct (exit 5)
 *   kepler_op pos   <bodies.pdl> <id> <t_s>            position of the body in its PARENT's frame, metres: "X x y z" and the distance "R r"
 *   kepler_op abs   <bodies.pdl> <id> <t_s>            position in the ROOT frame (the parent chain summed): "X x y z"
 *   kepler_op list  <bodies.pdl>                       id | parent | kind, one per line
 * Rows (CONFIG, '#' comments, ' | ' separators):
 *   BODY | id | name | parent | a_m | e | incl_deg | node_deg | argp_deg | M0_deg | gm_m3s2 | radius_m | period_s | tol_pct | kind
 *   parent - = the root (a body with no orbit, such as the galaxy centre frame). period_s 0 = not checked. kind: star, planet, moon, station, blackhole, belt ...
 * Model: two-body Kepler orbit, mean anomaly M = M0 + n t with n = sqrt((GM_parent + GM_body) / a^3), Kepler's equation solved by Newton iteration, then the standard 3-1-3 rotation by argp, incl, node. A GAME CONVENTION: no perturbations, no n-body (a body orbits ONE parent).
 * Exit 0 ok, 2 usage, 3 file, 4 bad row, 5 a check failed or no such body.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/kepler_op.+x ops/kepler_op.c -lm */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define PI_ 3.14159265358979323846
#define MAXB 256
typedef struct { char id[40], name[80], parent[40], kind[24]; double a, e, inc, node, argp, m0, gm, rad, per, tol; } Body;
static Body B[MAXB]; static int nb;

static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int num(const char *s, double *v) { char *e; *v = strtod(s, &e); return e != s && *e == 0; }
static int find(const char *id) { for (int i = 0; i < nb; i++) if (!strcmp(B[i].id, id)) return i; return -1; }

static int load(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) return 3;
    char ln[1200];
    while (fgets(ln, sizeof ln, f)) {
        char *g[16]; int k = 0; char *c = ln;
        while (k < 16) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; }
        for (int i = 0; i < k; i++) trim(g[i]);
        if (g[0][0] == '#' || strcmp(g[0], "BODY")) continue;
        if (k < 15 || nb >= MAXB) { fclose(f); return 4; }
        Body *b = &B[nb];
        snprintf(b->id, 40, "%s", g[1]); snprintf(b->name, 80, "%s", g[2]); snprintf(b->parent, 40, "%s", g[3]); snprintf(b->kind, 24, "%s", g[14]);
        if (!num(g[4], &b->a) || !num(g[5], &b->e) || !num(g[6], &b->inc) || !num(g[7], &b->node) || !num(g[8], &b->argp) || !num(g[9], &b->m0) || !num(g[10], &b->gm) || !num(g[11], &b->rad) || !num(g[12], &b->per) || !num(g[13], &b->tol)) { fclose(f); return 4; }
        if (b->e < 0 || b->e >= 1) { fclose(f); return 4; }
        nb++;
    }
    fclose(f); return 0; }

/* the body's position in its parent's frame at time t (seconds): x y z in metres */
static int rel(int i, double t, double *x, double *y, double *z, double *r) {
    Body *b = &B[i]; if (!strcmp(b->parent, "-")) { *x = *y = *z = *r = 0; return 0; }
    int p = find(b->parent); if (p < 0) return -1;
    double mu = B[p].gm + b->gm, n = sqrt(mu / (b->a * b->a * b->a));
    double M = fmod(b->m0 * PI_ / 180.0 + n * t, 2 * PI_); if (M < 0) M += 2 * PI_;
    double E = b->e < 0.8 ? M : PI_;
    for (int k = 0; k < 60; k++) { double d = (E - b->e * sin(E) - M) / (1 - b->e * cos(E)); E -= d; if (fabs(d) < 1e-14) break; }
    double xo = b->a * (cos(E) - b->e), yo = b->a * sqrt(1 - b->e * b->e) * sin(E);
    double w = b->argp * PI_ / 180.0, I = b->inc * PI_ / 180.0, O = b->node * PI_ / 180.0;
    double x1 = xo * cos(w) - yo * sin(w), y1 = xo * sin(w) + yo * cos(w);
    double x2 = x1, y2 = y1 * cos(I), z2 = y1 * sin(I);
    *x = x2 * cos(O) - y2 * sin(O); *y = x2 * sin(O) + y2 * cos(O); *z = z2; *r = sqrt(xo * xo + yo * yo); return 0; }

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: kepler_op check|list <bodies> | pos|abs <bodies> <id> <t_s>\n"); return 2; }
    int rc = load(argv[2]); if (rc) { fprintf(stderr, "kepler_op: cannot load %s (%d)\n", argv[2], rc); return rc; }
    const char *v = argv[1];
    if (!strcmp(v, "list")) { for (int i = 0; i < nb; i++) printf("%s | %s | %s\n", B[i].id, B[i].parent, B[i].kind); return 0; }
    if (!strcmp(v, "check")) {
        int bad = 0, n = 0;
        for (int i = 0; i < nb; i++) {
            Body *b = &B[i]; if (!strcmp(b->parent, "-") || b->per <= 0) continue;
            int p = find(b->parent); if (p < 0) { printf("FAIL %s: no parent %s\n", b->id, b->parent); bad++; continue; }
            double T = 2 * PI_ * sqrt(b->a * b->a * b->a / (B[p].gm + b->gm)), err = 100.0 * fabs(T - b->per) / b->per;
            n++; printf("%s %s T_kepler=%.6e T_listed=%.6e err=%.3f%% tol=%.2f%%\n", err > b->tol ? "FAIL" : "ok  ", b->id, T, b->per, err, b->tol); if (err > b->tol) bad++; }
        printf("checked %d, failed %d\n", n, bad); return bad ? 5 : 0; }
    if ((!strcmp(v, "pos") || !strcmp(v, "abs")) && argc >= 5) {
        double t; if (!num(argv[4], &t)) return 2;
        int i = find(argv[3]); if (i < 0) { fprintf(stderr, "kepler_op: no such body\n"); return 5; }
        double X = 0, Y = 0, Z = 0, r = 0, x, y, z, rr;
        if (!strcmp(v, "pos")) { if (rel(i, t, &X, &Y, &Z, &r)) return 5; printf("X %.6e %.6e %.6e\nR %.6e\n", X, Y, Z, r); return 0; }
        int cur = i; for (int d = 0; d < 16 && cur >= 0; d++) { if (rel(cur, t, &x, &y, &z, &rr)) return 5; X += x; Y += y; Z += z; if (!strcmp(B[cur].parent, "-")) break; cur = find(B[cur].parent); }
        printf("X %.6e %.6e %.6e\n", X, Y, Z); return 0; }
    return 2; }
