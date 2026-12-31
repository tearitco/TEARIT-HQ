/* irl_op - learn a chooser's WEIGHT rows from a teacher's own choices (inverse reinforcement learning, one decision at a time; 2026-12-31).
 *   irl_op <demo file> <name> <out weights.pdl> [passes]
 * Demo file: "PICK|<move>" then the "ACT <move> ; feature=value ; ..." lines that were on offer, one block per decision.
 * Method: averaged structured perceptron. If the weights would not pick the teacher's move, w += facts(teacher) - facts(ours).
 * Every fifth decision is held back and never learned from; its agreement is the score to believe. No library, no network, no floats in the output. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define NF 64
typedef struct { short f[14]; double v[14]; int n; } Cand;
static char names[NF][32]; static int nn;
static Cand *c; static int nc, capc;
typedef struct { int first, n, pick; } Dec; static Dec *d; static int nd, capd;
static int feat(const char *s) { for (int i = 0; i < nn; i++) if (!strcmp(names[i], s)) return i; if (nn == NF) exit(2); snprintf(names[nn], 32, "%s", s); return nn++; }
static double dot(const double *w, const Cand *a) { double s = 0; for (int i = 0; i < a->n; i++) s += w[a->f[i]] * a->v[i]; return s; }
static int best(const double *w, const Dec *x) { int b = 0; double bs = 0; for (int i = 0; i < x->n; i++) { double s = dot(w, &c[x->first + i]); if (!i || s > bs) { b = i; bs = s; } } return b; }
static double agree(const double *w, int held) { int ok = 0, all = 0; for (int k = 0; k < nd; k++) if ((k % 5 == 0) == held) { all++; ok += best(w, &d[k]) == d[k].pick; } return all ? 100.0 * ok / all : 0; }
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: irl_op <demo> <name> <out.pdl> [passes]\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) return 2; char ln[600], pick[600] = "";
    while (fgets(ln, sizeof ln, f)) { ln[strcspn(ln, "\r\n")] = 0;
        if (!strncmp(ln, "PICK|", 5)) { if (nd == capd) { capd = capd * 2 + 1024; d = realloc(d, capd * sizeof *d); } d[nd].first = nc; d[nd].n = 0; d[nd].pick = -1; nd++; snprintf(pick, sizeof pick, "%s", ln + 5); continue; }
        if (strncmp(ln, "ACT ", 4) || !nd) continue;
        if (nc == capc) { capc = capc * 2 + 8192; c = realloc(c, capc * sizeof *c); }
        Cand *a = &c[nc++]; a->n = 0; char *s = strstr(ln, " ; "); if (s) *s = 0;
        if (!strcmp(ln + 4, pick) && d[nd - 1].pick < 0) d[nd - 1].pick = d[nd - 1].n;
        for (char *p = s ? strtok(s + 3, ";") : 0; p && a->n < 14; p = strtok(0, ";")) { char k[32]; double v; if (sscanf(p, " %31[^= ] = %lf", k, &v) == 2) { a->f[a->n] = (short)feat(k); a->v[a->n++] = v; } }
        d[nd - 1].n++; }
    fclose(f);
    int m = 0; for (int k = 0; k < nd; k++) if (d[k].pick >= 0 && d[k].n > 0) d[m++] = d[k]; nd = m; if (!nd) return 3;
    double scale[NF]; for (int i = 0; i < NF; i++) scale[i] = 1;      /* each fact is divided by its largest size, or big-numbered facts drown the yes/no ones */
    for (int k = 0; k < nc; k++) for (int i = 0; i < c[k].n; i++) if (fabs(c[k].v[i]) > scale[c[k].f[i]]) scale[c[k].f[i]] = fabs(c[k].v[i]);
    for (int k = 0; k < nc; k++) for (int i = 0; i < c[k].n; i++) c[k].v[i] /= scale[c[k].f[i]];
    double w[NF] = {0}, sum[NF] = {0}, avg[NF] = {0}; long steps = 0; int passes = argc > 4 ? atoi(argv[4]) : 10;
    printf("decisions %d (every fifth held back), moves on offer %d, facts %d\n", nd, nc, nn);
    for (int e = 1; e <= passes; e++) {
        for (int k = 0; k < nd; k++) { if (k % 5 == 0) continue; int b = best(w, &d[k]);
            if (b != d[k].pick) { const Cand *t = &c[d[k].first + d[k].pick], *o = &c[d[k].first + b];
                for (int i = 0; i < t->n; i++) w[t->f[i]] += t->v[i];
                for (int i = 0; i < o->n; i++) w[o->f[i]] -= o->v[i]; }
            for (int i = 0; i < nn; i++) sum[i] += w[i];
            steps++; }
        for (int i = 0; i < nn; i++) avg[i] = sum[i] / steps;
        printf("pass %2d: picks the teacher's move %.1f%% on learned decisions, %.1f%% on held-back ones\n", e, agree(avg, 0), agree(avg, 1)); }
    for (int i = 0; i < nn; i++) avg[i] /= scale[i];
    double top = 1e-9; for (int i = 0; i < nn; i++) if (fabs(avg[i]) > top) top = fabs(avg[i]);
    FILE *o = fopen(argv[3], "w"); if (!o) return 2; fprintf(o, "# %s - learned by irl_op from a teacher's choices\n", argv[2]);
    for (int i = 0; i < nn; i++) fprintf(o, "WEIGHT | %s | %s | %ld\n", argv[2], names[i], lround(avg[i] / top * 1000000));
    fclose(o); return 0; }
