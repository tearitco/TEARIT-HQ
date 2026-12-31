/* review_op - the learner above the plain weights (2026-12-31): hidden layer, attention over the moves, a value estimate.
 *   review_op irl  <demo> <start.pdl> <game dir> <name> <passes>                          copy another player's choices
 *   review_op play <player op> <game dir> <work> <start.pdl> <name> <epochs> <games> [temp] [rate]    learn from its own games
 * play: each epoch it plays <games> games exploring (a move is drawn with odds exp(score/temp)). Each choice is reviewed: how net worth grew over
 * the next 36 choices, minus what the value estimate expected from that position. That moves every number (softmax gradient, Adam).
 * Every fifth epoch the straight player plays 24 games it never learns from; the best of those is kept. Writes <name>.pdl, .net, .value.
 * The player op is "league <dir> <work> <log> <seed> <games> <months> <money> <name>". */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../net_core.c"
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
typedef struct { short f[40]; float v[40]; int n; } Cand;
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
static void read_file(const char *p, int game) {
    char ln[600], pick[600] = ""; double worth = 0; FILE *f = fopen(p, "r"); if (!f) { fprintf(stderr, "cannot open %s\n", p); exit(3); }
    while (fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0;
        if (!strncmp(ln, "WORTH|", 6)) { worth = atof(ln + 6); continue; }
        if (!strncmp(ln, "PICK|", 5)) { if (nd == capd) { capd = capd * 2 + 2048; d = realloc(d, capd * sizeof *d); } d[nd] = (Dec){ nc, 0, -1, game, worth }; nd++; snprintf(pick, sizeof pick, "%s", ln + 5); continue; }
        if (strncmp(ln, "ACT ", 4) || !nd) continue;
        if (nc == capc) { capc = capc * 2 + 16384; c = realloc(c, capc * sizeof *c); }
        Cand *a = &c[nc++]; a->n = 0; char *s = strstr(ln, " ; "); if (s) *s = 0;
        if (!strcmp(ln + 4, pick) && d[nd - 1].pick < 0) d[nd - 1].pick = d[nd - 1].n;
        for (char *q = s ? strtok(s + 3, ";") : 0; q && a->n < 40; q = strtok(0, ";")) { char k[32]; double v; if (sscanf(q, " %31[^= ] = %lf", k, &v) == 2) { int i = feat(k); a->f[a->n] = (short)i; a->v[a->n++] = (float)v; if (fabs(v) > scale[i]) scale[i] = fabs(v); } }
        d[nd - 1].n++; }
    fclose(f); }
static double score(const Cand *a) { double s = 0; for (int i = 0; i < a->n; i++) s += w[a->f[i]] * a->v[i]; return s; }
static double median(double *v, int n) { double t[64]; memcpy(t, v, n * sizeof *v); for (int i = 1; i < n; i++) for (int k = i; k && t[k] < t[k - 1]; k--) { double x = t[k]; t[k] = t[k - 1]; t[k - 1] = x; } return (t[(n - 1) / 2] + t[n / 2]) / 2; }
static double growth(double cents) { return 100 * (pow(cents / 1e6, 1.0 / 3) - 1); }      /* 36 months from $10,000, percent a year */
/* what followed a choice: the growth of net worth over the next AHEAD choices of the same game (about half a year) */
#define AHEAD 36
static double after(int k) { int j = k; while (j + 1 < nd && j - k < AHEAD && d[j + 1].game == d[k].game) j++; return log((d[j].worth > 1 ? d[j].worth : 1) / (d[k].worth > 1 ? d[k].worth : 1)); }

/* ---- the learner: plain weights, hidden layer and attention, all moved by Adam on the softmax over the moves that were on offer ---- */
static Net net;      /* its fact list is ours: fact i here is fact i there */
static double th[NF], mth[NF], vth[NF], mnet[sizeof(NetP) / 8], vnet[sizeof(NetP) / 8], val[NF + 1], temp = 20000, rate = 0.02;
static long steps;
static void adam(double *p, const double *g, double *m, double *v, size_t n) {
    for (size_t i = 0; i < n; i++) { m[i] = 0.9 * m[i] + 0.1 * g[i]; v[i] = 0.999 * v[i] + 0.001 * g[i] * g[i];
        p[i] += rate * (m[i] / (1 - pow(0.9, steps))) / (sqrt(v[i] / (1 - pow(0.999, steps))) + 1e-8); } }
static void facts_ready(void) {      /* once: every fact seen gets its scale, and the net starts listening at random but saying nothing */
    static int done; if (done) return; done = 1;
    for (int i = 0; i < nn; i++) { nt_fact(&net, names[i]); net.scale[i] = scale[i]; } net.unit = temp; }
/* one decision: put the odds in pr, return the chosen move's log odds; when r is not 0 add r * d(log odds of the choice) into the gradients */
static double decide(const Dec *q, double r, double *gth, NetP *gnet, int *best) {
    static double x[NT_MOVES][NT_F], ans[NT_MOVES], pr[NT_MOVES], dl[NT_MOVES]; int m = q->n < NT_MOVES ? q->n : NT_MOVES;
    for (int i = 0; i < m; i++) { const Cand *a = &c[q->first + i]; memset(x[i], 0, sizeof x[i]); for (int j = 0; j < a->n; j++) x[i][a->f[j]] = a->v[j] / net.scale[a->f[j]]; }
    nt_run(&net, m, (const double (*)[NT_F])x, ans, 0, 0, 0);
    double top = -1e300, z = 0; int b = 0; for (int i = 0; i < m; i++) { pr[i] = score(&c[q->first + i]) / temp + ans[i]; if (pr[i] > top) { top = pr[i]; b = i; } }
    for (int i = 0; i < m; i++) { pr[i] = exp(pr[i] - top); z += pr[i]; }
    for (int i = 0; i < m; i++) pr[i] /= z;
    if (best) *best = b;
    if (r != 0 && q->pick < m) {
        for (int i = 0; i < m; i++) { dl[i] = r * ((i == q->pick) - pr[i]); for (int f = 0; f < net.nf; f++) gth[f] += dl[i] * x[i][f]; }
        nt_run(&net, m, (const double (*)[NT_F])x, 0, dl, gnet, 0); }
    return q->pick < m ? log(pr[q->pick] + 1e-12) : 0; }
/* learn from decisions [0, nd): r[k] says how much to want (or not want) choice k. every = hold back each fifth one */
static void learn(const double *r, int hold, int batch) {
    static double gth[NF]; static NetP gnet; int in = 0; facts_ready();
    for (int i = 0; i < nn; i++) th[i] = w[i] * net.scale[i] / temp;
    for (int k = 0; k < nd; k++) {
        if ((!hold || k % 5) && d[k].pick >= 0 && d[k].n > 1) { decide(&d[k], r[k], gth, &gnet, 0); in++; }
        if (in == batch || (k == nd - 1 && in)) { steps++; for (int i = 0; i < nn; i++) gth[i] /= in; double *g = (double *)&gnet; for (size_t i = 0; i < sizeof(NetP) / 8; i++) g[i] *= ((double *)&net.mask)[i] / in;
            adam(th, gth, mth, vth, (size_t)nn); adam((double *)&net.p, g, mnet, vnet, sizeof(NetP) / 8);
            for (int i = 0; i < nn; i++) w[i] = th[i] * temp / net.scale[i];
            memset(gth, 0, sizeof gth); memset(&gnet, 0, sizeof gnet); in = 0; } } }
static double agree(int held) { int ok = 0, all = 0; for (int k = 0; k < nd; k++) if (d[k].pick >= 0 && d[k].n > 1 && (k % 5 == 0) == held) { int b; decide(&d[k], 0, 0, 0, &b); all++; ok += b == d[k].pick; } return all ? 100.0 * ok / all : 0; }
/* the value estimate: how much net worth tends to grow from a position like this one, from the facts named s_... */
static double value_of(const Dec *q) { const Cand *a = &c[q->first]; double v = val[NF]; for (int j = 0; j < a->n; j++) if (!strncmp(names[a->f[j]], "s_", 2)) v += val[a->f[j]] * a->v[j] / scale[a->f[j]]; return v; }
static double value_learn(double *adv) {      /* adv = what followed minus what was expected; returns the mean squared miss */
    double miss = 0; for (int pass = 0; pass < 4; pass++) for (int k = 0; k < nd; k++) { if (!d[k].n) continue; double e = after(k) - value_of(&d[k]); const Cand *a = &c[d[k].first];
            val[NF] += 0.01 * e; for (int j = 0; j < a->n; j++) if (!strncmp(names[a->f[j]], "s_", 2)) val[a->f[j]] += 0.01 * e * a->v[j] / scale[a->f[j]]; }
    for (int k = 0; k < nd; k++) { adv[k] = d[k].n ? after(k) - value_of(&d[k]) : 0; miss += adv[k] * adv[k] / nd; } return miss; }
static void save_all(const char *name) {
    save(name, 0); if (!net.nf) return; char p[700]; snprintf(p, sizeof p, "%s/players/%s.net", dir, name); nt_save(&net, p, name);
    snprintf(p, sizeof p, "%s/players/%s.value", dir, name); FILE *o = fopen(p, "w"); if (!o) return; fprintf(o, "# expected growth of net worth (log) over the next %d choices\nVALUE | bias | %.5f\n", AHEAD, val[NF]);
    for (int i = 0; i < nn; i++) if (!strncmp(names[i], "s_", 2)) fprintf(o, "VALUE | %s | %.5f\n", names[i], val[i]); fclose(o); }
/* a net brings its facts first, so that fact i is the same in both lists */
static void net_first(Net got) { double keep[NF]; char old[NF][32]; int n = nn; memcpy(keep, w, sizeof w); memcpy(old, names, sizeof names); nn = 0; memset(w, 0, sizeof w);
    for (int i = 0; i < got.nf; i++) { int f = feat(got.name[i]); scale[f] = got.scale[i]; }
    for (int i = 0; i < n; i++) { int f = feat(old[i]); w[f] = keep[i]; } }
static void load_start(const char *path) {      /* weights, and the net beside them if there is one */
    load(path); char p[700]; snprintf(p, sizeof p, "%s", path); char *dot = strrchr(p, '.'); if (dot) snprintf(dot, sizeof p - (size_t)(dot - p), ".net");
    static Net got; if (!nt_load(&got, p)) { snprintf(p, sizeof p, "%s/hai/concepts.pdl", dir); if (!nt_load(&got, p)) { fprintf(stderr, "no concept bank at %s\n", p); exit(2); } }
    net = got; net_first(got); }      /* before any game is read, so that fact i is the same everywhere */
int main(int argc, char **argv) {
    if (argc >= 7 && !strcmp(argv[1], "irl")) {      /* irl <demo> <start.pdl> <game dir> <name> <passes> */
        dir = argv[4]; load_start(argv[3]); read_file(argv[2], 0); facts_ready(); double *r = malloc(nd * sizeof *r); for (int k = 0; k < nd; k++) r[k] = 1;
        printf("decisions %d (every fifth held back), facts %d\n", nd, nn);
        for (int e = 0; e <= atoi(argv[6]); e++) { if (e) learn(r, 1, 32); if (e % 4 == 0) { printf("pass %2d: picks the teacher's move %.1f%% on learned, %.1f%% on held back\n", e, agree(0), agree(1)); fflush(stdout); } }
        save_all(argv[5]); return 0; }
    if (argc < 9 || strcmp(argv[1], "play")) { fprintf(stderr, "usage: review_op irl <demo> <start.pdl> <game dir> <name> <passes>\n       review_op play <player op> <game dir> <work> <start.pdl> <name> <epochs> <games> [temp] [rate]\n"); return 2; }
    op = argv[2]; dir = argv[3]; work = argv[4]; MKDIR(work); const char *name = argv[6]; int epochs = atoi(argv[7]), g = atoi(argv[8]); if (g > MAXG) g = MAXG;
    if (argc > 9) temp = atof(argv[9]);
    rate = argc > 10 ? atof(argv[10]) : 0.01; double bestv = -1e18; load_start(argv[5]); if (net.nf) net.unit = temp;
    char notes[600]; snprintf(notes, sizeof notes, "%s/review.txt", work); FILE *rv = fopen(notes, "w");
    for (int e = 0; e <= epochs; e++) {
        if (e % 5 == 0 || e == epochs) { double v[24]; save_all("rv-straight"); play("rv-straight", 700000, 24, "v", 0, v); double m = growth(median(v, 24));
            int kept = m > bestv; if (kept) { bestv = m; save_all(name); } printf("epoch %2d: check games median %.1f%% a year%s\n", e, m, kept ? "  <- best so far" : ""); fflush(stdout); }
        if (e == epochs) break;
        double x[MAXG]; save("rv-explore", temp); if (net.nf) { char p[700]; snprintf(p, sizeof p, "%s/players/rv-explore.net", dir); nt_save(&net, p, "rv-explore"); }
        play("rv-explore", 1000 + (e % 4) * 100, g, "x", 1, x);
        nc = nd = 0; for (int i = 0; i < g; i++) { char p[600]; snprintf(p, sizeof p, "%s/x%d.demo", work, i); read_file(p, i); }
        double *adv = malloc(nd * sizeof *adv), m = 0, sd = 0, miss = value_learn(adv);
        for (int k = 0; k < nd; k++) m += adv[k] / nd;
        for (int k = 0; k < nd; k++) sd += (adv[k] - m) * (adv[k] - m) / nd;
        sd = sqrt(sd) + 1e-9;
        for (int k = 0; k < nd; k++) adv[k] = (adv[k] - m) / sd;
        learn(adv, 0, 256); free(adv);
        fprintf(rv, "EPOCH %d: %d decisions reviewed, the value estimate misses by %.3f (mean square)\n", e + 1, nd, miss);
        for (int i = 0; i < g; i++) fprintf(rv, "  game %d: %.1f%% a year\n", 1000 + (e % 4) * 100 + i, growth(x[i]));
        fflush(rv); }
    printf("best check median %.1f%%, saved as players/%s.pdl and .net\n", bestv, name); fclose(rv); return 0; }
