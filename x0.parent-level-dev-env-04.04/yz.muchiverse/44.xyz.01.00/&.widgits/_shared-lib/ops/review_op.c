/* review_op - learn from whole games, after they are played (policy gradient, 2026-12-31).
 *   review_op <player op> <game dir> <work dir> <start weights.pdl> <name> <epochs> <games an epoch> [temp] [rate]
 * One epoch: for each training game, play it twice with the same seed: once exploring (a move is drawn with odds exp(score/temp)), once
 * straight. Each decision is then reviewed: how net worth grew over the next 36 choices, minus the same stretch of the straight run. It moves the weights:
 *   w += rate * review * (facts of the move taken - facts expected over all moves on offer)      one softmax layer, so this is its backpropagation
 * Every fifth epoch the straight player plays 12 games it never trains on; the best of those is kept as <name>. Per game notes go to <work>/review.txt.
 * The player op is "league <dir> <work> <log> <seed> <games> <months> <money> <name>"; players are <dir>/players/<name>.pdl. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32   /* Windows only: starting and waiting for a game; unix below */
#include <direct.h>
#include <process.h>
#define MKDIR(p) _mkdir(p)
typedef intptr_t Job;
static Job start_job(char *const av[], const char *demo) { char e[600]; snprintf(e, sizeof e, "PL_DEMO=%s", demo); _putenv(e); return _spawnv(_P_NOWAIT, av[0], (const char *const *)av); }
static void wait_job(Job j) { int st; _cwait(&st, j, 0); }
#else
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0755)
typedef pid_t Job;
static Job start_job(char *const av[], const char *demo) { pid_t p = fork(); if (!p) { if (*demo) setenv("PL_DEMO", demo, 1); else unsetenv("PL_DEMO"); freopen("/dev/null", "w", stdout); execv(av[0], av); _exit(127); } return p; }
static void wait_job(Job j) { waitpid(j, 0, 0); }
#endif
#define NF 64
#define MAXG 40
static char names[NF][32]; static int nn; static double w[NF], scale[NF];
static char *op, *dir, *work;
typedef struct { short f[14]; float v[14]; int n; } Cand;
static Cand *c; static int nc, capc; typedef struct { int first, n, pick, game; double worth; } Dec; static Dec *d; static int nd, capd;
static int feat(const char *s) { for (int i = 0; i < nn; i++) if (!strcmp(names[i], s)) return i; if (nn == NF) exit(2); snprintf(names[nn], 32, "%s", s); scale[nn] = 1; return nn++; }
static void save(const char *name, double temp) {
    char p[700]; snprintf(p, sizeof p, "%s/players/%s.pdl", dir, name); FILE *o = fopen(p, "w"); if (!o) { fprintf(stderr, "cannot write %s\n", p); exit(2); }
    fprintf(o, "# %s - weights written by review_op\n", name);
    for (int i = 0; i < nn; i++) fprintf(o, "WEIGHT | %s | %s | %ld\n", name, names[i], lround(w[i]));
    if (temp > 0) fprintf(o, "WEIGHT | %s | temp | %ld\n", name, lround(temp)); fclose(o); }
static void load(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); } char ln[300], who[40], k[32]; long long v;
    while (fgets(ln, sizeof ln, f)) if (sscanf(ln, " WEIGHT | %39s | %31s | %lld", who, k, &v) == 3 && strcmp(k, "temp")) w[feat(k)] = (double)v * 1000; fclose(f); }
/* n games at once, 8 at a time; value[i] = money at the end, in cents */
static void play(const char *name, int seed0, int n, const char *tag, int record, double *value) {
    for (int at = 0; at < n; at += 8) { Job j[8]; int m = n - at < 8 ? n - at : 8;
        for (int i = 0; i < m; i++) { static char a[8][5][600]; char demo[600] = ""; snprintf(a[i][0], 600, "%s/%s%d", work, tag, at + i); MKDIR(a[i][0]);
            snprintf(a[i][1], 600, "%s.log", a[i][0]); snprintf(a[i][2], 600, "%d", seed0 + at + i); snprintf(a[i][3], 600, "%s", name);
            if (record) { snprintf(demo, sizeof demo, "%s.demo", a[i][0]); remove(demo); }
            remove(a[i][1]); char *av[] = { op, "league", dir, a[i][0], a[i][1], a[i][2], "1", "36", "10000", a[i][3], 0 }; j[i] = start_job(av, demo); }
        for (int i = 0; i < m; i++) wait_job(j[i]); }
    for (int i = 0; i < n; i++) { char p[600], ln[300]; snprintf(p, sizeof p, "%s/%s%d.log", work, tag, i); FILE *f = fopen(p, "r"); value[i] = -1;
        while (f && fgets(ln, sizeof ln, f)) if (!strncmp(ln, "GAME|", 5)) { char *e = strrchr(ln, '='); if (e) value[i] = atof(e + 1); }
        if (f) fclose(f); if (value[i] < 0) { fprintf(stderr, "game %s%d did not finish\n", tag, i); exit(3); } } }
static void read_demo(const char *tag, int game) {
    char p[600], ln[600], pick[600] = ""; double worth = 0; snprintf(p, sizeof p, "%s/%s%d.demo", work, tag, game); FILE *f = fopen(p, "r"); if (!f) exit(3);
    while (fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0;
        if (!strncmp(ln, "WORTH|", 6)) { worth = atof(ln + 6); continue; }
        if (!strncmp(ln, "PICK|", 5)) { if (nd == capd) { capd = capd * 2 + 2048; d = realloc(d, capd * sizeof *d); } d[nd] = (Dec){ nc, 0, -1, game, worth }; nd++; snprintf(pick, sizeof pick, "%s", ln + 5); continue; }
        if (strncmp(ln, "ACT ", 4) || !nd) continue;
        if (nc == capc) { capc = capc * 2 + 16384; c = realloc(c, capc * sizeof *c); }
        Cand *a = &c[nc++]; a->n = 0; char *s = strstr(ln, " ; "); if (s) *s = 0;
        if (!strcmp(ln + 4, pick) && d[nd - 1].pick < 0) d[nd - 1].pick = d[nd - 1].n;
        for (char *q = s ? strtok(s + 3, ";") : 0; q && a->n < 14; q = strtok(0, ";")) { char k[32]; double v; if (sscanf(q, " %31[^= ] = %lf", k, &v) == 2) { int i = feat(k); a->f[a->n] = (short)i; a->v[a->n++] = (float)v; if (fabs(v) > scale[i]) scale[i] = fabs(v); } }
        d[nd - 1].n++; }
    fclose(f); }
static double score(const Cand *a) { double s = 0; for (int i = 0; i < a->n; i++) s += w[a->f[i]] * a->v[i]; return s; }
/* what followed a choice: the growth of net worth over the next AHEAD choices of the same game (about half a year) */
#define AHEAD 36
static double after(int k, int end) { int j = k; while (j + 1 < end && j - k < AHEAD && d[j + 1].game == d[k].game) j++; return log((d[j].worth > 1 ? d[j].worth : 1) / (d[k].worth > 1 ? d[k].worth : 1)); }
static double median(double *v, int n) { double t[64]; memcpy(t, v, n * sizeof *v); for (int i = 1; i < n; i++) for (int k = i; k && t[k] < t[k - 1]; k--) { double x = t[k]; t[k] = t[k - 1]; t[k - 1] = x; } return (t[(n - 1) / 2] + t[n / 2]) / 2; }
static double growth(double cents) { return 100 * (pow(cents / 1e6, 1.0 / 3) - 1); }      /* 36 months from $10,000, percent a year */
int main(int argc, char **argv) {
    if (argc < 8) { fprintf(stderr, "usage: review_op <player op> <game dir> <work> <start.pdl> <name> <epochs> <games> [temp] [rate]\n"); return 2; }
    op = argv[1]; dir = argv[2]; work = argv[3]; MKDIR(work); const char *name = argv[5]; int epochs = atoi(argv[6]), g = atoi(argv[7]); if (g > MAXG) g = MAXG;
    double temp = argc > 8 ? atof(argv[8]) : 20000, rate = argc > 9 ? atof(argv[9]) : 3000, bestv = -1e18; load(argv[4]);
    char notes[600]; snprintf(notes, sizeof notes, "%s/review.txt", work); FILE *rv = fopen(notes, "w");
    for (int e = 0; e <= epochs; e++) {
        if (e % 5 == 0 || e == epochs) { double v[12]; save("rv-straight", 0); play("rv-straight", 700000, 12, "v", 0, v); double m = growth(median(v, 12));
            int kept = m > bestv; if (kept) { bestv = m; save(name, 0); } printf("epoch %2d: check games median %.1f%% a year%s\n", e, m, kept ? "  <- best so far" : ""); fflush(stdout); }
        if (e == epochs) break;
        double x[MAXG], b[MAXG], adv[MAXG], mean = 0, sd = 0; save("rv-straight", 0); save("rv-explore", temp);
        play("rv-straight", 1000, g, "b", 1, b); play("rv-explore", 1000, g, "x", 1, x);
        for (int i = 0; i < g; i++) { adv[i] = growth(x[i]) - growth(b[i]); mean += adv[i] / g; }
        for (int i = 0; i < g; i++) sd += (adv[i] - mean) * (adv[i] - mean) / g; sd = sqrt(sd) + 1e-9;
        nc = nd = 0; for (int i = 0; i < g; i++) read_demo("x", i);
        int nx = nd; for (int i = 0; i < g; i++) read_demo("b", i);      /* the straight games, the baseline decision by decision */
        double *cr = calloc(nx, sizeof *cr), cm = 0, cs = 0;
        for (int k = 0; k < nx; k++) { int at = 0; while (at < k && d[k - at - 1].game == d[k].game) at++;      /* its place in its own game */
            int bk = nx; while (bk < nd && d[bk].game != d[k].game) bk++;
            cr[k] = after(k, nx) - (bk + at < nd && d[bk + at].game == d[k].game ? after(bk + at, nd) : 0); cm += cr[k] / nx; }
        for (int k = 0; k < nx; k++) cs += (cr[k] - cm) * (cr[k] - cm) / nx; cs = sqrt(cs) + 1e-9;

        double grad[NF] = {0}; int used = 0;
        for (int k = 0; k < nx; k++) { Dec *q = &d[k]; if (q->pick < 0 || q->n < 2) continue; used++;
            double top = -1e300, z = 0; for (int i = 0; i < q->n; i++) { double s = score(&c[q->first + i]) / temp; if (s > top) top = s; }
            double *pr = malloc(q->n * sizeof *pr); for (int i = 0; i < q->n; i++) { pr[i] = exp(score(&c[q->first + i]) / temp - top); z += pr[i]; }
            double r = (cr[k] - cm) / cs;
            const Cand *t = &c[q->first + q->pick]; for (int j = 0; j < t->n; j++) grad[t->f[j]] += r * t->v[j] / scale[t->f[j]];
            for (int i = 0; i < q->n; i++) { const Cand *a = &c[q->first + i]; for (int j = 0; j < a->n; j++) grad[a->f[j]] -= r * pr[i] / z * a->v[j] / scale[a->f[j]]; }
            free(pr); }
        free(cr);
        for (int i = 0; i < nn; i++) w[i] += rate * 100 * grad[i] / (used ? used : 1) / scale[i];
        fprintf(rv, "EPOCH %d: %d decisions reviewed, exploring minus straight, mean %+.1f points\n", e + 1, used, mean);
        for (int i = 0; i < g; i++) fprintf(rv, "  game %d: straight %.1f%%, exploring %.1f%% -> %s\n", 1000 + i, growth(b[i]), growth(x[i]), adv[i] > mean ? "do more of what it tried" : "do less of what it tried");
        fflush(rv); }
    printf("best check median %.1f%%, saved as players/%s.pdl\n", bestv, name); fclose(rv); return 0; }
