/* net_core.c - what sits above a player's plain weights (2026-12-31). Text-included by player_core.c (to play) and review_op.c (to learn).
 * Everything is a named row a person can read and edit:
 *   UNIT    | points                       score points that one unit of the net's answer is worth
 *   FACT    | fact | scale                 each fact is divided by its scale first
 *   CONCEPT | concept | fact | weight      what a concept is made of;   BIAS | concept | b          concept = tanh(sum weight x fact + b)
 *   EXPERT  | expert | concept | weight    how much an expert cares about a concept
 *   GATE    | expert | fact | weight       when that expert gets the say: share = softmax over experts of sum weight x fact
 *   ASK / OFFER / TELL | head | fact | w   attention: what a move asks of the others, what a move answers to, what it passes on
 *   HEAD    | head | weight                how much what was heard counts
 * score = plain weights + sum_concepts (sum_experts share x EXPERT) x concept + sum_heads HEAD x sum_j attention(i,j) TELL(j)
 * A CONCEPT, GATE, ASK, OFFER or TELL weight can be learned only if its row is in the file (write 0 to let it learn): a concept never
 * picks up facts it was not named for. With every EXPERT and HEAD weight 0 the player is exactly the plain weighted sum. */
#ifndef NET_CORE_C
#define NET_CORE_C
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define NT_F 64
#define NT_H 8
#define NT_E 3
#define NT_K 3
#define NT_MOVES 256
typedef struct { double hid[NT_H][NT_F], bias[NT_H], ex[NT_E][NT_H], gate[NT_E][NT_F], ask[NT_K][NT_F], off[NT_K][NT_F], tell[NT_K][NT_F], head[NT_K]; } NetP;
typedef struct { char name[NT_F][32], cname[NT_H][32], ename[NT_E][32], hname[NT_K][32]; double scale[NT_F]; int nf, nh, ne, nk; double unit; NetP p, mask; } Net;
static int nt_fact(Net *n, const char *name) {
    for (int i = 0; i < n->nf; i++) if (!strcmp(n->name[i], name)) return i;
    if (n->nf >= NT_F) return -1; snprintf(n->name[n->nf], 32, "%s", name); n->scale[n->nf] = 1; return n->nf++; }
static int nt_named(char (*list)[32], int *n, int max, const char *name) {
    for (int i = 0; i < *n; i++) if (!strcmp(list[i], name)) return i;
    if (*n >= max) return -1; snprintf(list[*n], 32, "%s", name); return (*n)++; }
/* x[i] = the scaled facts of move i. g, when given, is d(loss)/d(answer of move i): the gradient of every number is added into d.
 * who, when given, gets for each move and concept what that concept added */
static void nt_run(const Net *n, int m, const double x[][NT_F], double *ans, const double *g, NetP *d, double who[][NT_H]) {
    static double q[NT_MOVES][NT_K], k[NT_MOVES][NT_K], t[NT_MOVES][NT_K], sh[NT_MOVES]; const NetP *p = &n->p;
    for (int i = 0; i < m; i++) for (int a = 0; a < NT_K; a++) { double sq = 0, sk = 0, st = 0; for (int f = 0; f < n->nf; f++) { sq += p->ask[a][f] * x[i][f]; sk += p->off[a][f] * x[i][f]; st += p->tell[a][f] * x[i][f]; } q[i][a] = sq; k[i][a] = sk; t[i][a] = st; }
    for (int i = 0; i < m; i++) {
        double s = 0, act[NT_H], out[NT_H] = {0}, sh_e[NT_E], c[NT_K] = {0}, top = -1e300, sum = 0;
        for (int e = 0; e < NT_E; e++) { double z = 0; for (int f = 0; f < n->nf; f++) z += p->gate[e][f] * x[i][f]; sh_e[e] = z; if (z > top) top = z; }
        for (int e = 0; e < NT_E; e++) { sh_e[e] = exp(sh_e[e] - top); sum += sh_e[e]; }
        for (int e = 0; e < NT_E; e++) { sh_e[e] /= sum; for (int h = 0; h < NT_H; h++) out[h] += sh_e[e] * p->ex[e][h]; }
        for (int h = 0; h < NT_H; h++) { double z = p->bias[h]; for (int f = 0; f < n->nf; f++) z += p->hid[h][f] * x[i][f]; act[h] = tanh(z); s += out[h] * act[h]; if (who) who[i][h] = out[h] * act[h]; }
        top = -1e300; sum = 0;
        for (int j = 0; j < m; j++) { double v = 0; for (int a = 0; a < NT_K; a++) v += q[i][a] * k[j][a]; sh[j] = v / 2; if (sh[j] > top) top = sh[j]; }
        for (int j = 0; j < m; j++) { sh[j] = exp(sh[j] - top); sum += sh[j]; }
        for (int j = 0; j < m; j++) { sh[j] /= sum; for (int a = 0; a < NT_K; a++) c[a] += sh[j] * t[j][a]; }
        double oc = 0; for (int a = 0; a < NT_K; a++) oc += p->head[a] * c[a];
        if (ans) ans[i] = s + oc;
        if (!g || !g[i]) continue;
        for (int e = 0; e < NT_E; e++) { double mine = 0; for (int h = 0; h < NT_H; h++) { d->ex[e][h] += g[i] * sh_e[e] * act[h]; mine += p->ex[e][h] * act[h]; }
            double dz = g[i] * sh_e[e] * (mine - s); for (int f = 0; f < n->nf; f++) d->gate[e][f] += dz * x[i][f]; }
        for (int h = 0; h < NT_H; h++) { double b = g[i] * out[h] * (1 - act[h] * act[h]); d->bias[h] += b; for (int f = 0; f < n->nf; f++) d->hid[h][f] += b * x[i][f]; }
        for (int a = 0; a < NT_K; a++) d->head[a] += g[i] * c[a];
        for (int j = 0; j < m; j++) {
            double ot = 0; for (int a = 0; a < NT_K; a++) ot += p->head[a] * t[j][a];
            double ds = g[i] * sh[j] * (ot - oc) / 2, w = g[i] * sh[j];
            for (int a = 0; a < NT_K; a++) { double dq = ds * k[j][a], dk = ds * q[i][a], dt = w * p->head[a]; for (int f = 0; f < n->nf; f++) { d->ask[a][f] += dq * x[i][f]; d->off[a][f] += dk * x[j][f]; d->tell[a][f] += dt * x[j][f]; } } } } }
static int nt_load(Net *n, const char *path) {
    FILE *f = (fopen)(path, "r"); if (!f) return 0; memset(n, 0, sizeof *n); n->unit = 1; char ln[240], tag[16], a[32], b[32]; double v;
    while (fgets(ln, sizeof ln, f)) {
        if (ln[0] == '#' || sscanf(ln, " %15[A-Z] |", tag) != 1) continue;
        if (!strcmp(tag, "UNIT")) sscanf(ln, " UNIT | %lf", &n->unit);
        else if (!strcmp(tag, "FACT")) { if (sscanf(ln, " FACT | %31s | %lf", a, &v) == 2) { int i = nt_fact(n, a); if (i >= 0) n->scale[i] = v; } }
        else if (!strcmp(tag, "BIAS")) { if (sscanf(ln, " BIAS | %31s | %lf", a, &v) == 2) { int h = nt_named(n->cname, &n->nh, NT_H, a); if (h >= 0) n->p.bias[h] = v; } }
        else if (!strcmp(tag, "HEAD")) { if (sscanf(ln, " HEAD | %31s | %lf", a, &v) == 2) { int k = nt_named(n->hname, &n->nk, NT_K, a); if (k >= 0) n->p.head[k] = v; } }
        else if (sscanf(ln, " %*s | %31s | %31s | %lf", a, b, &v) == 3) {
            if (!strcmp(tag, "CONCEPT")) { int h = nt_named(n->cname, &n->nh, NT_H, a), i = nt_fact(n, b); if (h >= 0 && i >= 0) { n->p.hid[h][i] = v; n->mask.hid[h][i] = 1; } }
            else if (!strcmp(tag, "EXPERT")) { int e = nt_named(n->ename, &n->ne, NT_E, a), h = nt_named(n->cname, &n->nh, NT_H, b); if (e >= 0 && h >= 0) n->p.ex[e][h] = v; }
            else if (!strcmp(tag, "GATE")) { int e = nt_named(n->ename, &n->ne, NT_E, a), i = nt_fact(n, b); if (e >= 0 && i >= 0) { n->p.gate[e][i] = v; n->mask.gate[e][i] = 1; } }
            else if (!strcmp(tag, "ASK") || !strcmp(tag, "OFFER") || !strcmp(tag, "TELL")) { int k = nt_named(n->hname, &n->nk, NT_K, a), i = nt_fact(n, b); if (k >= 0 && i >= 0) {
                    if (tag[0] == 'A') { n->p.ask[k][i] = v; n->mask.ask[k][i] = 1; } else if (tag[0] == 'O') { n->p.off[k][i] = v; n->mask.off[k][i] = 1; } else { n->p.tell[k][i] = v; n->mask.tell[k][i] = 1; } } } } }
    fclose(f);
    for (int h = 0; h < NT_H; h++) n->mask.bias[h] = h < n->nh;
    for (int e = 0; e < n->ne; e++) for (int h = 0; h < n->nh; h++) n->mask.ex[e][h] = 1;
    for (int k = 0; k < n->nk; k++) n->mask.head[k] = 1;
    return n->nf > 0; }
static int nt_save(const Net *n, const char *path, const char *title) {
    FILE *f = (fopen)(path, "w"); if (!f) return 0; const NetP *p = &n->p;
    fprintf(f, "# %s - concept bank, experts and attention. Edit any weight; the rows are explained at the top of net_core.c\nUNIT | %.0f\n", title, n->unit);
    for (int h = 0; h < n->nh; h++) { fprintf(f, "\n# concept %s\n", n->cname[h]); for (int i = 0; i < n->nf; i++) if (n->mask.hid[h][i]) fprintf(f, "CONCEPT | %s | %s | %.3f\n", n->cname[h], n->name[i], p->hid[h][i]); fprintf(f, "BIAS | %s | %.3f\n", n->cname[h], p->bias[h]); }
    for (int e = 0; e < n->ne; e++) { fprintf(f, "\n# expert %s\n", n->ename[e]); for (int i = 0; i < n->nf; i++) if (n->mask.gate[e][i]) fprintf(f, "GATE | %s | %s | %.3f\n", n->ename[e], n->name[i], p->gate[e][i]); for (int h = 0; h < n->nh; h++) fprintf(f, "EXPERT | %s | %s | %.3f\n", n->ename[e], n->cname[h], p->ex[e][h]); }
    for (int k = 0; k < n->nk; k++) { fprintf(f, "\n# attention head %s\n", n->hname[k]); for (int i = 0; i < n->nf; i++) { if (n->mask.ask[k][i]) fprintf(f, "ASK | %s | %s | %.3f\n", n->hname[k], n->name[i], p->ask[k][i]); if (n->mask.off[k][i]) fprintf(f, "OFFER | %s | %s | %.3f\n", n->hname[k], n->name[i], p->off[k][i]); if (n->mask.tell[k][i]) fprintf(f, "TELL | %s | %s | %.3f\n", n->hname[k], n->name[i], p->tell[k][i]); } fprintf(f, "HEAD | %s | %.3f\n", n->hname[k], p->head[k]); }
    fprintf(f, "\n# scales\n"); for (int i = 0; i < n->nf; i++) fprintf(f, "FACT | %s | %g\n", n->name[i], n->scale[i]);
    fclose(f); return 1; }
/* x = the facts of one ACT line, each divided by its scale. learn = also take in facts not seen before */
static void nt_line(Net *n, const char *line, double *x, int learn) {
    memset(x, 0, NT_F * sizeof *x); const char *s = strstr(line, " ; ");
    while (s) { char k[32]; double v; s += 3; if (sscanf(s, " %31[^= ;] = %lf", k, &v) == 2) { int i = -1; for (int f = 0; f < n->nf; f++) if (!strcmp(n->name[f], k)) { i = f; break; } if (i < 0 && learn) i = nt_fact(n, k); if (i >= 0) x[i] = v / n->scale[i]; } s = strstr(s, " ; "); } }
#endif
