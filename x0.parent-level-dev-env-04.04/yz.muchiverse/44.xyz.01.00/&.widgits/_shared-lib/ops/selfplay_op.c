/* selfplay_op - the SELF-PLAY harness (design: BOOK 17.ai/SELF-PLAY-FILM-AND-LEARN-HARNESS-DESIGN-2026-11-29.md, D184). Plays a game many times by itself through the game's RULES OP (fork/exec, the rules op stays the only authority),
 * random but smart: a seeded set of candidate decisions per quarter, each scored by a PERSONALITY (weights over concept-bank master concepts) applied to the candidate's projected quarter (`<op> proforma`); the best-scoring candidate is played through the verbs.
 * The game is DATA in the concept bank: &.widgits/concept-bank/data/games/<game>/ {game.pdl decisions.pdl activations.pdl loss.pdl personalities (one file each) masters/ spokes/}. Nothing here is specific to one game.
 * Usage: selfplay_op <house> <game> session <batch_dir> <personality|random> <seed> [name=value ...]     one session; appends a SESSION row (+ QTR rows) to the batch, its ledger to ledgers/
 *        selfplay_op <house> <game> batch <batch_dir> <personality> <epochs> <sessions> <seed0>        EPOCHS: each epoch plays <sessions> sessions on fixed seeds, then hill-climbs the personality weights (a seeded perturbation is kept only if the mean loss rises);
 *                                                                                                      writes epochs.txt, weights/<p>.eN.pdl and a PROPOSAL (never the live bank: promotion is manual, auto-promotion is never built)
 *        selfplay_op <house> <game> report <batch_dir>                                                  report.md and report.html from the rows (every number read from the rows)
 *        selfplay_op <house> <game> regen <batch_dir> <session id>                                      replays a session from its SESSION row and checks the final RESULT row equals the stored one (exit 3 if not)
 * Rows (pipe): SESSION|id|epoch|seed|personality|weights|options|lossblend|result|loss|refusals|quarters|status ; QTR|id|q|top_concept|revenue|ni|cash|spent_candidates ; EPOCH|n|mean|best|worst|weights
 * No ghost data: sessions.txt / the session ledgers are the authority; weights, epochs, reports, proposals are projections. Exit 0 ok, 2 usage/refusal, 3 regen mismatch.
 * Build: gcc -std=gnu11 -Wall -O2 -o +x/selfplay_op.+x selfplay_op.c -lm  (run it niced, one job at a time) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define P 4096
#define MAXC 24
#define MAXD 40
#define MAXA 40
#define MAXL 12
typedef struct { char key[24]; double mn, mx, step, init, sigma; char spoke[32]; } Dec;
typedef struct { char concept[24]; char field[24]; double scale, sign; } Act;
typedef struct { char term[16]; double scale, weight; } Loss;
typedef struct { char name[24]; double w; } Wt;
static char HOUSE[P], GAME[64], GD[P], OP[P], BATCH[P], RULES[P];
static Dec DEC[MAXD]; static int ND; static Act ACT[MAXA]; static int NA; static Loss LS[MAXL]; static int NL;
static int CANDS = 14, RETRIES = 3; static unsigned long long RNG;
static double urand(void) { RNG = RNG * 6364136223846793005ULL + 1442695040888963407ULL; return (double)(RNG >> 11) / 9007199254740992.0; }
static unsigned long long LRNG;   /* the LEARNER's own generator: a session reseeds RNG, so the perturbations must not share it (bug seen 2026-11-29: epochs 5-6 repeated epoch 4's trial) */
static double lrand(void) { LRNG = LRNG * 6364136223846793005ULL + 1442695040888963407ULL; return (double)(LRNG >> 11) / 9007199254740992.0; }
static double gauss(void) { return urand() + urand() + urand() - 1.5; }
static int run(char *const av[], char *out, size_t cap) {
    int pf[2]; if (pipe(pf)) return -1; pid_t pid = fork(); if (pid < 0) return -1;
    if (!pid) { dup2(pf[1], 1); dup2(pf[1], 2); close(pf[0]); close(pf[1]); execv(av[0], av); _exit(127); }
    close(pf[1]); size_t n = 0; ssize_t r; while ((r = read(pf[0], out + n, cap - 1 - n)) > 0) { n += (size_t)r; if (n >= cap - 1) break; } out[n] = 0; close(pf[0]);
    int st; waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int wu(const char *ledger, const char *verb, const char *a, const char *b, char *out, size_t cap) {
    char *av[8]; int k = 0; av[k++] = OP; av[k++] = (char *)ledger; av[k++] = (char *)verb; if (a) av[k++] = (char *)a; if (b) av[k++] = (char *)b; av[k] = NULL; return run(av, out, cap);
}
static int split(char *ln, char **f, int max) { int n = 0; char *s = ln; while (n < max) { f[n++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; } for (int i = 0; i < n; i++) { while (*f[i] == ' ') f[i]++; char *e = f[i] + strlen(f[i]); while (e > f[i] && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; } return n; }
static unsigned long fnv(const char *path) { FILE *f = fopen(path, "rb"); unsigned long h = 1469598103934665603UL; int c; while (f && (c = fgetc(f)) != EOF) h = (h ^ (unsigned)c) * 1099511628211UL; if (f) fclose(f); return h & 0xffffffffUL; }
static int load_game(void) {
    char f[P], ln[512], *x[10]; snprintf(f, sizeof f, "%s/&.widgits/concept-bank/data/games/%s/game.pdl", HOUSE, GAME); FILE *r = fopen(f, "r"); if (!r) { fprintf(stderr, "no game %s\n", GAME); return 0; }
    while (fgets(ln, sizeof ln, r)) { if (strncmp(ln, "GAME |", 6)) continue; int n = split(ln, x, 3); if (n < 3) continue; if (!strcmp(x[1], "op")) snprintf(OP, sizeof OP, "%s/%s", HOUSE, x[2]); else if (!strcmp(x[1], "rules")) snprintf(RULES, sizeof RULES, "%s/%s", HOUSE, x[2]); else if (!strcmp(x[1], "candidates")) CANDS = atoi(x[2]) < MAXC ? atoi(x[2]) : MAXC; else if (!strcmp(x[1], "max_retries")) RETRIES = atoi(x[2]); } fclose(r);
    snprintf(f, sizeof f, "%s/decisions.pdl", GD); r = fopen(f, "r"); while (r && fgets(ln, sizeof ln, r)) { if (strncmp(ln, "DEC |", 5) || ND >= MAXD) continue; if (split(ln, x, 9) < 8) continue; Dec *d = &DEC[ND++]; snprintf(d->key, sizeof d->key, "%s", x[1]); d->mn = atof(x[2]); d->mx = atof(x[3]); d->step = atof(x[4]); d->init = atof(x[5]); d->sigma = atof(x[6]); snprintf(d->spoke, sizeof d->spoke, "%s", x[7]); } if (r) fclose(r);
    snprintf(f, sizeof f, "%s/activations.pdl", GD); r = fopen(f, "r"); while (r && fgets(ln, sizeof ln, r)) { if (strncmp(ln, "ACT |", 5) || NA >= MAXA) continue; if (split(ln, x, 5) < 5) continue; Act *a = &ACT[NA++]; snprintf(a->concept, sizeof a->concept, "%s", x[1]); snprintf(a->field, sizeof a->field, "%s", x[2]); a->scale = atof(x[3]); a->sign = atof(x[4]); } if (r) fclose(r);
    snprintf(f, sizeof f, "%s/loss.pdl", GD); r = fopen(f, "r"); while (r && fgets(ln, sizeof ln, r)) { if (strncmp(ln, "LOSS |", 6) || NL >= MAXL) continue; if (split(ln, x, 4) < 4) continue; Loss *l = &LS[NL++]; snprintf(l->term, sizeof l->term, "%s", x[1]); l->scale = atof(x[2]); l->weight = atof(x[3]); } if (r) fclose(r);
    return ND > 0 && NA > 0 && NL > 0 && OP[0];
}
static int load_pers(const char *path, Wt *w, int max) { char ln[300], *x[6]; FILE *r = fopen(path, "r"); int n = 0; if (!r) return -1; while (fgets(ln, sizeof ln, r)) { if (strncmp(ln, "SLOT |", 6) || n >= max) continue; int k = split(ln, x, 4); if (k < 4) continue; char *p = strstr(x[2], "POINTS_TO="), *q = strstr(x[3], "WEIGHT="); if (!p || !q) continue; snprintf(w[n].name, sizeof w[n].name, "%s", p + 10); w[n].w = atof(q + 7); n++; } fclose(r); return n; }
static void save_pers(const char *path, const char *name, const Wt *w, int n) { FILE *f = fopen(path, "w"); if (!f) return; fprintf(f, "# PERSONALITY - %s (self-play): a PROJECTION of the session rows, a candidate only; the live bank changes by manual promotion\nNODE | %s\nKIND | personality\nN_SLOTS | %d\n", name, name, n); for (int i = 0; i < n; i++) fprintf(f, "SLOT | %d | POINTS_TO=%s | WEIGHT=%.4f\n", i, w[i].name, w[i].w); fclose(f); }
static double wget(const Wt *w, int n, const char *c) { for (int i = 0; i < n; i++) if (!strcmp(w[i].name, c)) return w[i].w; return 0; }
/* `name=value` tokens of a rules-op output into a small table */
typedef struct { char k[28]; double v; } KV; static KV KVS[160]; static int NKV;
static void parse_kv(char *out) { NKV = 0; for (char *t = strtok(out, " \n"); t && NKV < 160; t = strtok(NULL, " \n")) { char *e = strchr(t, '='); if (!e || e == t) continue; *e = 0; snprintf(KVS[NKV].k, sizeof KVS[NKV].k, "%s", t); KVS[NKV].v = atof(e + 1); NKV++; } }
static double kv(const char *k, double dflt) { for (int i = 0; i < NKV; i++) if (!strcmp(KVS[i].k, k)) return KVS[i].v; return dflt; }
static int copy_file(const char *a, const char *b) { FILE *i = fopen(a, "rb"), *o = fopen(b, "wb"); if (!i || !o) { if (i) fclose(i); if (o) fclose(o); return -1; } char buf[8192]; size_t n; while ((n = fread(buf, 1, sizeof buf, i)) > 0) fwrite(buf, 1, n, o); fclose(i); fclose(o); return 0; }
static void append(const char *file, const char *text) { FILE *f = fopen(file, "a"); if (f) { fputs(text, f); fclose(f); } }
typedef struct { char key[24]; double v; } Move;
/* one quarter: choose a candidate, play it through the verbs. Returns 0 played+submitted, 1 stuck */
static int play_quarter(const char *ledger, const char *scratch, const Wt *w, int nw, int random_ctl, int q, char *top, size_t topcap, int *refusals, double *spent_out) {
    static char out[16384], so[16384]; if (wu(ledger, "stage", NULL, NULL, so, sizeof so) != 0) return 1;
    char open[4096]; snprintf(open, sizeof open, "\n%s", so);
    if (wu(ledger, "status", NULL, NULL, out, sizeof out) != 0) return 1; char stc[16384]; snprintf(stc, sizeof stc, "%s", out); parse_kv(stc);
    double prev[MAXD]; for (int i = 0; i < ND; i++) { char k[40]; snprintf(k, sizeof k, "d.%s", DEC[i].key); prev[i] = kv(k, DEC[i].init); if (q == 1) prev[i] = DEC[i].init; }
    for (int attempt = 0; attempt <= RETRIES; attempt++) {
        double bestscore = -1e18; Move best[MAXD]; int nb = 0; char bestTop[24] = ""; double spent = 0; int ncand = CANDS;
        for (int c = 0; c < ncand; c++) {
            Move m[MAXD]; int nm = 0;
            for (int i = 0; i < ND; i++) { char pat[40]; snprintf(pat, sizeof pat, "\n%s\n", DEC[i].key); if (!strstr(open, pat)) continue; double v;
                if (DEC[i].sigma == 0) { double flip = q == 1 ? 0.5 : 0.1; v = urand() < flip ? 1 - prev[i] : prev[i]; if (q > 1 && (!strcmp(DEC[i].key, "dq") || !strcmp(DEC[i].key, "dg"))) v = 0; }
                else { v = prev[i] + DEC[i].step * floor(gauss() * DEC[i].sigma * 2 + 0.5); if (urand() < 0.15) v = DEC[i].mn + DEC[i].step * floor(urand() * (DEC[i].mx - DEC[i].mn) / DEC[i].step); }
                if (v < DEC[i].mn) v = DEC[i].mn; if (v > DEC[i].mx) v = DEC[i].mx; snprintf(m[nm].key, sizeof m[nm].key, "%s", DEC[i].key); m[nm++].v = v; }
            copy_file(ledger, scratch); { FILE *f = fopen(scratch, "a"); for (int i = 0; i < nm; i++) fprintf(f, "DECIDE|%s|%.10g\n", m[i].key, m[i].v); fclose(f); }
            if (wu(scratch, "proforma", NULL, NULL, out, sizeof out) != 0) continue; int blocked = strstr(out, "must fix:") != NULL; char po[16384]; snprintf(po, sizeof po, "%s", out); parse_kv(po);
            double sc = 0, topv = -1e18; char topc[24] = ""; for (int a = 0; a < NA; a++) { double act = ACT[a].sign * kv(ACT[a].field, 0) / ACT[a].scale, contrib = wget(w, nw, ACT[a].concept) * act; sc += contrib; if (contrib > topv) { topv = contrib; snprintf(topc, sizeof topc, "%s", ACT[a].concept); } }
            if (blocked) sc -= 1e6; if (random_ctl) sc = urand() - (blocked ? 0 : 0);   /* the control ignores the projection: a random candidate, blocked or not */
            if (sc > bestscore) { bestscore = sc; nb = nm; memcpy(best, m, sizeof(Move) * (size_t)nm); snprintf(bestTop, sizeof bestTop, "%s", topc); }
            spent += 1;
        }
        if (!nb) return 1;
        for (int i = 0; i < nb; i++) { char vs[40]; snprintf(vs, sizeof vs, "%.10g", best[i].v); if (wu(ledger, "decide", best[i].key, vs, out, sizeof out) != 0) (*refusals)++; }
        int rc = wu(ledger, "submit", NULL, NULL, out, sizeof out); if (rc == 0) { snprintf(top, topcap, "%s", bestTop); *spent_out = spent; return 0; }
        (*refusals)++;
    }
    return 1;
}
static double loss_of(const char *result_row, int refusals, int quarters) {
    char r[300]; snprintf(r, sizeof r, "%s", result_row); char *x[10]; int n = split(r, x, 10); double v[16] = {0}; if (n >= 8) { v[0] = atof(x[7]) / 1e6; v[1] = atof(x[6]); v[2] = atof(x[5]); v[3] = atof(x[4]); }
    double L = 0; for (int i = 0; i < NL; i++) { double val = !strcmp(LS[i].term, "tp") ? v[0] : !strcmp(LS[i].term, "cash") ? v[1] : !strcmp(LS[i].term, "ni") ? v[2] : !strcmp(LS[i].term, "rev") ? v[3] : !strcmp(LS[i].term, "refusals") ? refusals : !strcmp(LS[i].term, "quarters") ? quarters : 0; L += LS[i].weight * val / LS[i].scale; }
    return L;
}
static void wstr(const Wt *w, int n, char *o, size_t cap) { o[0] = 0; for (int i = 0; i < n; i++) { char t[48]; snprintf(t, sizeof t, "%s%s:%.3f", i ? "," : "", w[i].name, w[i].w); if (strlen(o) + strlen(t) < cap) strcat(o, t); } }
/* one session: returns the loss; appends rows */
static double session(const char *id, int epoch, unsigned long long seed, const char *pname, const Wt *w, int nw, int random_ctl, char **opts, int nopts, int write_rows) {
    char ldir[P], ledger[P], scratch[P]; snprintf(ldir, sizeof ldir, "%s/ledgers", BATCH); mkdir(ldir, 0755); snprintf(ledger, sizeof ledger, "%s/%s.txt", ldir, id); snprintf(scratch, sizeof scratch, "%s/scratch.txt", BATCH); unlink(ledger);
    RNG = seed * 2654435761ULL + 12345; char out[8192]; char *av[24]; int k = 0; av[k++] = OP; av[k++] = ledger; av[k++] = "new"; av[k++] = "new"; for (int i = 0; i < nopts && k < 22; i++) av[k++] = opts[i]; av[k] = NULL;
    if (run(av, out, sizeof out) != 0) { fprintf(stderr, "cannot start: %s\n", out); return -1e9; }
    char st[16384]; wu(ledger, "status", NULL, NULL, st, sizeof st); parse_kv(st); int quarters = (int)kv("opt.quarters", 16); int refusals = 0, done = 0; char qrows[8192] = ""; char stuck = 0;
    for (int q = 1; q <= quarters; q++) { char top[24] = ""; double spent = 0; if (play_quarter(ledger, scratch, w, nw, random_ctl, q, top, sizeof top, &refusals, &spent)) { stuck = 1; break; } done++;
        char rr[16384]; wu(ledger, "status", NULL, NULL, rr, sizeof rr); char *lp = strstr(rr, "last RESULT|"); double rev = 0, ni = 0, cash = 0; if (lp) { char t[300]; snprintf(t, sizeof t, "%s", lp + 5); char *x[10]; split(t, x, 10); rev = atof(x[4]); ni = atof(x[5]); cash = atof(x[6]); }
        char row[300]; snprintf(row, sizeof row, "QTR|%s|%d|%s|%.0f|%.0f|%.0f|%.0f\n", id, q, top, rev, ni, cash, spent); if (strlen(qrows) + strlen(row) < sizeof qrows) strcat(qrows, row); }
    char last[300] = ""; { FILE *f = fopen(ledger, "r"); char ln[300]; while (f && fgets(ln, sizeof ln, f)) if (!strncmp(ln, "RESULT|", 7)) snprintf(last, sizeof last, "%s", ln); if (f) fclose(f); } last[strcspn(last, "\n")] = 0;
    double L = loss_of(last, refusals, done); char lastc[300]; snprintf(lastc, sizeof lastc, "%s", last); for (char *p = lastc; *p; p++) if (*p == '|') *p = ','; char lossp[P]; snprintf(lossp, sizeof lossp, "%s/loss.pdl", GD); char ws[600], ol[200] = ""; wstr(w, nw, ws, sizeof ws); for (int i = 0; i < nopts; i++) { strcat(ol, i ? "," : ""); strcat(ol, opts[i]); } if (!ol[0]) strcpy(ol, "-");
    if (write_rows) { char f[P], row[1400]; snprintf(f, sizeof f, "%s/sessions.txt", BATCH); snprintf(row, sizeof row, "SESSION|%s|%d|%llu|%s|%s|%s|%08lx|%s|%.4f|%d|%d|%s\n", id, epoch, seed, pname, ws, ol, fnv(lossp), last[0] ? lastc : "-", L, refusals, done, stuck ? "stuck" : "ok"); append(f, row);
        snprintf(f, sizeof f, "%s/steps.txt", BATCH); append(f, qrows); }
    unlink(scratch); return L;
}
static int cmd_session(int argc, char **argv) {
    if (argc < 7) return 2; snprintf(BATCH, sizeof BATCH, "%s", argv[4]); mkdir(BATCH, 0755); Wt w[16]; int nw; int rc = !strcmp(argv[5], "random");
    if (rc) { char nf[P]; snprintf(nf, sizeof nf, "%s/personalities/neutral.pdl", GD); nw = load_pers(nf, w, 16); } else { char f[P]; snprintf(f, sizeof f, "%s/personalities/%s.pdl", GD, argv[5]); nw = load_pers(f, w, 16); if (nw < 0) { snprintf(f, sizeof f, "%s", argv[5]); nw = load_pers(f, w, 16); } }
    if (nw <= 0) { fprintf(stderr, "no personality %s\n", argv[5]); return 2; } char pn[40]; { const char *b = strrchr(argv[5], '/'); snprintf(pn, sizeof pn, "%s", rc ? "random" : (b ? b + 1 : argv[5])); char *d = strstr(pn, ".pdl"); if (d) *d = 0; }   /* a personality FILE is named by its base name */
    char id[64]; snprintf(id, sizeof id, "%s-%s", pn, argv[6]);
    double L = session(id, 0, strtoull(argv[6], NULL, 10), pn, w, nw, rc, argv + 7, argc - 7, 1); printf("session %s loss %.4f\n", id, L); return 0;
}
static int cmd_batch(int argc, char **argv) {
    if (argc < 9) return 2; snprintf(BATCH, sizeof BATCH, "%s", argv[4]); mkdir(BATCH, 0755); char wd[P]; snprintf(wd, sizeof wd, "%s/weights", BATCH); mkdir(wd, 0755);
    char f[P]; snprintf(f, sizeof f, "%s/personalities/%s.pdl", GD, argv[5]); Wt cur[16], tri[16]; int nw = load_pers(f, cur, 16); if (nw <= 0) { fprintf(stderr, "no personality %s\n", argv[5]); return 2; }
    int epochs = atoi(argv[6]), per = atoi(argv[7]); unsigned long long seed0 = strtoull(argv[8], NULL, 10); LRNG = seed0 * 7919ULL + 99; double curmean = -1e18;
    for (int e = 1; e <= epochs; e++) {
        double sum = 0, best = -1e18, worst = 1e18; char id[64]; for (int s = 0; s < per; s++) { snprintf(id, sizeof id, "%s-e%d-s%d", argv[5], e, s); double L = session(id, e, seed0 + (unsigned)s, argv[5], cur, nw, 0, argv + 9, argc - 9, 1); sum += L; if (L > best) best = L; if (L < worst) worst = L; }
        double mean = sum / per; char ws[600]; wstr(cur, nw, ws, sizeof ws); snprintf(f, sizeof f, "%s/epochs.txt", BATCH); char row[900]; snprintf(row, sizeof row, "EPOCH|%d|%.4f|%.4f|%.4f|%s\n", e, mean, best, worst, ws); append(f, row);
        snprintf(f, sizeof f, "%s/%s.e%d.pdl", wd, argv[5], e); save_pers(f, argv[5], cur, nw); curmean = mean;
        if (e == epochs) break;
        /* hill-climb: perturb every weight by a seeded step, evaluate on the SAME seeds (not written), keep it only if the mean loss rises */
        memcpy(tri, cur, sizeof cur); for (int i = 0; i < nw; i++) { tri[i].w += (lrand() - 0.5) * 0.4; if (tri[i].w < 0) tri[i].w = 0; if (tri[i].w > 1) tri[i].w = 1; }
        double ts = 0; for (int s = 0; s < per; s++) { snprintf(id, sizeof id, "trial-e%d-s%d", e, s); ts += session(id, e, seed0 + (unsigned)s, argv[5], tri, nw, 0, argv + 9, argc - 9, 0); } double tmean = ts / per;
        char tr[900]; wstr(tri, nw, ws, sizeof ws); snprintf(tr, sizeof tr, "TRIAL|%d|%.4f|%s|%s\n", e, tmean, tmean > curmean ? "kept" : "dropped", ws); snprintf(f, sizeof f, "%s/epochs.txt", BATCH); append(f, tr); if (tmean > curmean) memcpy(cur, tri, sizeof cur);
    }
    char pf[P]; snprintf(pf, sizeof pf, "%s/&.widgits/concept-bank/proposals/self-play", HOUSE); mkdir(pf, 0755); snprintf(pf, sizeof pf, "%s/&.widgits/concept-bank/proposals/self-play/%s", HOUSE, GAME); mkdir(pf, 0755);
    const char *bn = strrchr(BATCH, '/'); bn = bn ? bn + 1 : BATCH; snprintf(pf, sizeof pf, "%s/&.widgits/concept-bank/proposals/self-play/%s/%s-%s.pdl", HOUSE, GAME, bn, argv[5]); save_pers(pf, argv[5], cur, nw); printf("batch done: %d epochs, last mean %.4f, proposal %s\n", epochs, curmean, pf); return 0;
}
static int cmd_report(int argc, char **argv) {
    if (argc < 5) return 2; snprintf(BATCH, sizeof BATCH, "%s", argv[4]); char f[P], ln[1600]; snprintf(f, sizeof f, "%s/sessions.txt", BATCH); FILE *r = fopen(f, "r"); if (!r) { fprintf(stderr, "no sessions in %s\n", BATCH); return 2; }
    typedef struct { char id[64], pers[24], status[12]; int epoch, refusals, quarters; double loss; char res[200]; } S; static S SS[4000]; int ns = 0; char *x[16];
    while (fgets(ln, sizeof ln, r) && ns < 4000) { if (strncmp(ln, "SESSION|", 8)) continue; if (split(ln, x, 14) < 13) continue; S *s = &SS[ns++]; snprintf(s->id, sizeof s->id, "%s", x[1]); s->epoch = atoi(x[2]); snprintf(s->pers, sizeof s->pers, "%s", x[4]); snprintf(s->res, sizeof s->res, "%s", x[8]); s->loss = atof(x[9]); s->refusals = atoi(x[10]); s->quarters = atoi(x[11]); snprintf(s->status, sizeof s->status, "%s", x[12]); } fclose(r);
    if (!ns) { fprintf(stderr, "empty\n"); return 2; } int bi = 0, wi = 0; double tot = 0; for (int i = 0; i < ns; i++) { tot += SS[i].loss; if (SS[i].loss > SS[bi].loss) bi = i; if (SS[i].loss < SS[wi].loss) wi = i; }
    char mp[P], hp[P]; snprintf(mp, sizeof mp, "%s/report.md", BATCH); snprintf(hp, sizeof hp, "%s/report.html", BATCH); FILE *m = fopen(mp, "w"), *h = fopen(hp, "w"); if (!m || !h) return 2;
    fprintf(m, "# Self-play meta report: %s (game %s)\n\nEvery number below is read from `sessions.txt` and `epochs.txt` in this batch. Sessions: %d. Mean loss (higher is better): %.3f.\n\n", BATCH, GAME, ns, tot / ns);
    fprintf(h, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Self-play meta report</title><style>body{font-family:sans-serif;max-width:62em;margin:2em auto;padding:0 1em}table{border-collapse:collapse}td,th{border:1px solid #888;padding:3px 8px}code{background:#eee}</style></head><body><h1>Self-play meta report: %s (game %s)</h1><p>Every number is read from the batch rows. Sessions: %d. Mean loss (higher is better): %.3f.</p>\n", BATCH, GAME, ns, tot / ns);
    fprintf(m, "## Best and worst session\n- best: `%s` loss %.3f, quarters %d, refusals %d, result `%s`\n- worst: `%s` loss %.3f, quarters %d, refusals %d, result `%s`\n\n", SS[bi].id, SS[bi].loss, SS[bi].quarters, SS[bi].refusals, SS[bi].res, SS[wi].id, SS[wi].loss, SS[wi].quarters, SS[wi].refusals, SS[wi].res);
    fprintf(h, "<h2>Best and worst session</h2><ul><li>best: <code>%s</code> loss %.3f, quarters %d, refusals %d, result <code>%s</code></li><li>worst: <code>%s</code> loss %.3f, quarters %d, refusals %d, result <code>%s</code></li></ul>\n", SS[bi].id, SS[bi].loss, SS[bi].quarters, SS[bi].refusals, SS[bi].res, SS[wi].id, SS[wi].loss, SS[wi].quarters, SS[wi].refusals, SS[wi].res);
    snprintf(f, sizeof f, "%s/epochs.txt", BATCH); r = fopen(f, "r"); double em[200], eb[200], ew[200]; int ne = 0; fprintf(m, "## Learning curve (per epoch)\n\n| epoch | mean | best | worst | weights |\n|---|---|---|---|---|\n"); fprintf(h, "<h2>Learning curve (per epoch)</h2><table><tr><th>epoch</th><th>mean</th><th>best</th><th>worst</th><th>weights</th></tr>\n");
    while (r && fgets(ln, sizeof ln, r)) { if (strncmp(ln, "EPOCH|", 6) || ne >= 200) continue; if (split(ln, x, 6) < 6) continue; em[ne] = atof(x[2]); eb[ne] = atof(x[3]); ew[ne] = atof(x[4]); ne++; fprintf(m, "| %s | %s | %s | %s | `%s` |\n", x[1], x[2], x[3], x[4], x[5]); fprintf(h, "<tr><td>%s</td><td>%s</td><td>%s</td><td>%s</td><td><code>%s</code></td></tr>\n", x[1], x[2], x[3], x[4], x[5]); } if (r) fclose(r); fprintf(h, "</table>\n");
    if (ne > 1) { double lo = 1e18, hi = -1e18; for (int i = 0; i < ne; i++) { if (em[i] < lo) lo = em[i]; if (em[i] > hi) hi = em[i]; if (eb[i] > hi) hi = eb[i]; if (ew[i] < lo) lo = ew[i]; } if (hi - lo < 1e-9) hi = lo + 1; fprintf(h, "<svg width=\"600\" height=\"220\" style=\"border:1px solid #888\"><polyline fill=\"none\" stroke=\"#06c\" stroke-width=\"2\" points=\""); for (int i = 0; i < ne; i++) fprintf(h, "%.1f,%.1f ", 20 + 560.0 * i / (ne - 1), 200 - 180 * (em[i] - lo) / (hi - lo)); fprintf(h, "\"/><polyline fill=\"none\" stroke=\"#2a2\" stroke-dasharray=\"4\" points=\""); for (int i = 0; i < ne; i++) fprintf(h, "%.1f,%.1f ", 20 + 560.0 * i / (ne - 1), 200 - 180 * (eb[i] - lo) / (hi - lo)); fprintf(h, "\"/><text x=\"24\" y=\"14\" font-size=\"12\">blue: mean loss per epoch, green dashed: best (range %.2f to %.2f)</text></svg>\n", lo, hi); }
    fprintf(m, "\n## By personality\n\n| personality | sessions | mean loss | mean refusals |\n|---|---|---|---|\n"); fprintf(h, "<h2>By personality</h2><table><tr><th>personality</th><th>sessions</th><th>mean loss</th><th>mean refusals</th></tr>\n");
    for (int i = 0; i < ns; i++) { int first = 1; for (int j = 0; j < i; j++) if (!strcmp(SS[j].pers, SS[i].pers)) first = 0; if (!first) continue; int c = 0; double sl = 0, sr = 0; for (int j = 0; j < ns; j++) if (!strcmp(SS[j].pers, SS[i].pers)) { c++; sl += SS[j].loss; sr += SS[j].refusals; } fprintf(m, "| %s | %d | %.3f | %.2f |\n", SS[i].pers, c, sl / c, sr / c); fprintf(h, "<tr><td>%s</td><td>%d</td><td>%.3f</td><td>%.2f</td></tr>\n", SS[i].pers, c, sl / c, sr / c); }
    fprintf(h, "</table>"); fprintf(m, "\n## All sessions\n\n| id | epoch | personality | loss | quarters | refusals | status |\n|---|---|---|---|---|---|---|\n"); fprintf(h, "<h2>All sessions</h2><table><tr><th>id</th><th>epoch</th><th>personality</th><th>loss</th><th>quarters</th><th>refusals</th><th>status</th></tr>\n");
    for (int i = 0; i < ns; i++) { fprintf(m, "| %s | %d | %s | %.3f | %d | %d | %s |\n", SS[i].id, SS[i].epoch, SS[i].pers, SS[i].loss, SS[i].quarters, SS[i].refusals, SS[i].status); fprintf(h, "<tr><td>%s</td><td>%d</td><td>%s</td><td>%.3f</td><td>%d</td><td>%d</td><td>%s</td></tr>\n", SS[i].id, SS[i].epoch, SS[i].pers, SS[i].loss, SS[i].quarters, SS[i].refusals, SS[i].status); }
    fprintf(h, "</table></body></html>\n"); fprintf(m, "\nNot covered: films (none made by this op), per-decision importance, anything outside this batch.\n"); fclose(m); fclose(h); printf("report written: %s\n", mp); return 0;
}
static int cmd_regen(int argc, char **argv) {
    if (argc < 6) return 2; snprintf(BATCH, sizeof BATCH, "%s", argv[4]); char f[P], ln[1600], *x[16]; snprintf(f, sizeof f, "%s/sessions.txt", BATCH); FILE *r = fopen(f, "r"); if (!r) return 2; char stored[300] = "", pers[24] = "", wsr[600] = "", opt[200] = ""; unsigned long long seed = 0; int found = 0;
    while (fgets(ln, sizeof ln, r)) { if (strncmp(ln, "SESSION|", 8)) continue; if (split(ln, x, 14) < 13) continue; if (strcmp(x[1], argv[5])) continue; found = 1; seed = strtoull(x[3], NULL, 10); snprintf(pers, sizeof pers, "%s", x[4]); snprintf(wsr, sizeof wsr, "%s", x[5]); snprintf(opt, sizeof opt, "%s", x[6]); snprintf(stored, sizeof stored, "%s", x[8]); } fclose(r); if (!found) { fprintf(stderr, "no session %s\n", argv[5]); return 2; }
    Wt w[16]; int nw = 0; for (char *t = strtok(wsr, ","); t && nw < 16; t = strtok(NULL, ",")) { char *c = strchr(t, ':'); if (!c) continue; *c = 0; snprintf(w[nw].name, sizeof w[nw].name, "%s", t); w[nw++].w = atof(c + 1); }
    char *ov[8]; int no = 0; if (strcmp(opt, "-")) for (char *t = strtok(opt, ","); t && no < 8; t = strtok(NULL, ",")) ov[no++] = t;
    char reb[P]; snprintf(reb, sizeof reb, "%s/regen", BATCH); mkdir(reb, 0755); char save[P]; snprintf(save, sizeof save, "%s", BATCH); snprintf(BATCH, sizeof BATCH, "%s", reb); char id[80]; snprintf(id, sizeof id, "regen-%s", argv[5]);
    session(id, 0, seed, pers, w, nw, !strcmp(pers, "random"), ov, no, 0); char lp[P], last[300] = ""; snprintf(lp, sizeof lp, "%s/ledgers/%s.txt", reb, id); FILE *l = fopen(lp, "r"); while (l && fgets(ln, sizeof ln, l)) if (!strncmp(ln, "RESULT|", 7)) snprintf(last, sizeof last, "%s", ln); if (l) fclose(l); last[strcspn(last, "\n")] = 0; for (char *p = last; *p; p++) if (*p == '|') *p = ',';
    printf("stored  %s\nregen   %s\n%s\n", stored, last, strcmp(stored, last) ? "MISMATCH" : "MATCH"); return strcmp(stored, last) ? 3 : 0;
}
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: selfplay_op <house> <game> session|batch|report|regen ...\n"); return 2; }
    snprintf(HOUSE, sizeof HOUSE, "%s", argv[1]); snprintf(GAME, sizeof GAME, "%s", argv[2]); snprintf(GD, sizeof GD, "%s/&.widgits/concept-bank/data/games/%s", HOUSE, GAME);
    if (!load_game()) { fprintf(stderr, "game %s is not readable\n", GAME); return 2; }
    if (!strcmp(argv[3], "session")) return cmd_session(argc, argv); if (!strcmp(argv[3], "batch")) return cmd_batch(argc, argv); if (!strcmp(argv[3], "report")) return cmd_report(argc, argv); if (!strcmp(argv[3], "regen")) return cmd_regen(argc, argv);
    fprintf(stderr, "unknown verb %s\n", argv[3]); return 2;
}
