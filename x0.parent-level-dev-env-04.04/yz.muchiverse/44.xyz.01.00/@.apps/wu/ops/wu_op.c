/* wu_op: the rules of the WU business simulation (decision D172; web copy and its design record: &.hq-apps/wu-web/design/).
 * ONE op, one VERB per rule: new decide submit, and the read-only queries status proforma score verify.
 * The ledger is the ONLY authority. The company is the FOLD of the NEW row (kind) over the RULE rows of rules.pdl
 * (their hash is in the NEW row: edit a number after a game began and verify refuses it). Every mutating verb replays the
 * ledger first, applies ONE action through the same function the replay uses, and appends the rows it made in one write;
 * a refused action writes nothing. No clock, no rand(): the model is deterministic. Doubles are used (the model has exp and pow);
 * the RESULT row stores integers so a replay compares exactly.
 *
 * Ledger rows (no spaces around the bars):
 *   NEW|kind|rules_hash16              kind = new (quarter 1, 1,500,000 cash) or q6 (the finished O-Qarbon game, quarter 7)
 *   OPT|name|value                     a game option (rules.pdl OPT rows); legal ONLY right after NEW, before the first DECIDE: a later OPT row refuses the ledger (D183)
 *   DECIDE|key|value                   one decision for the coming quarter (the last row for a key wins; with the `staged` option a key must be open: rules.pdl STAGE rows)
 *   SUBMIT|q                           runs quarter q with the current draft; then the derived row, recomputed on replay:
 *   RESULT|q|uq|ug|revenue|ni|cash|tp1e6   bikes of brand 1 and 2, revenue, net income, cash, Total Performance x 1e6 (all integers)
 * usage: wu_op <ledger> <verb> [args]      env WU_RULES overrides the rules path (a harness copy)
 * exit: 0 ok, 2 usage, 4 refused (nothing written, "refused: <why>" on stdout), 5 io / missing rule, 14 ledger refused.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/wu_op.+x wu_op.c -lm */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define LINE 512
#define MAXRULE 128
#define MAXROWS 4096

/* ---------------- rules ---------------- */
typedef struct { char k[40]; double v[8]; int n; } Rule;
typedef struct { char name[24]; double def, mn, mx, step; char label[120]; } Opt; static Opt OPTS[16]; static int NOPT; static double OPTV[16];
typedef struct { char key[24]; int from; } Stg; static Stg STG[80]; static int NSTG;
static Rule RL[MAXRULE]; static int NR;
static char rules_hash[17];

static double R(const char *k, int i) {
    for (int j = 0; j < NR; j++) if (!strcmp(RL[j].k, k)) { if (i >= RL[j].n) break; return RL[j].v[i]; }
    fprintf(stderr, "missing rule %s[%d]\n", k, i); exit(5);
}
static uint64_t fnv(const unsigned char *p, size_t n) { uint64_t h = 1469598103934665603ULL; for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ULL; } return h; }
static int load_rules(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    unsigned char *buf = malloc(1 << 17); size_t n = fread(buf, 1, (1 << 17) - 1, f); fclose(f); buf[n] = 0;
    snprintf(rules_hash, sizeof rules_hash, "%016llx", (unsigned long long)fnv(buf, n));
    char *save = NULL;
    for (char *ln = strtok_r((char *)buf, "\n", &save); ln; ln = strtok_r(NULL, "\n", &save)) {
        if (!strncmp(ln, "OPT |", 5) && NOPT < 16) { char *f[6]; int k = 0; char *p = ln + 5; while (k < 6) { f[k++] = p; char *b = strchr(p, '|'); if (!b) break; *b = 0; p = b + 1; } if (k == 6) { for (int j = 0; j < 6; j++) { while (*f[j] == ' ') f[j]++; char *e = f[j] + strlen(f[j]); while (e > f[j] && e[-1] == ' ') *--e = 0; } Opt *o = &OPTS[NOPT++]; snprintf(o->name, sizeof o->name, "%s", f[0]); o->def = atof(f[1]); o->mn = atof(f[2]); o->mx = atof(f[3]); o->step = atof(f[4]); snprintf(o->label, sizeof o->label, "%s", f[5]); } continue; }
        if (!strncmp(ln, "STAGE |", 7) && NSTG < 80) { char k[24]; int fr; if (sscanf(ln + 7, " %23[^| ] | %d", k, &fr) == 2) { snprintf(STG[NSTG].key, sizeof STG[NSTG].key, "%s", k); STG[NSTG++].from = fr; } continue; }
        if (strncmp(ln, "RULE |", 6)) continue;
        char *p = ln + 6, *sv2 = NULL; Rule r; memset(&r, 0, sizeof r);
        char *tok = strtok_r(p, "|", &sv2); int first = 1;
        while (tok) { while (*tok == ' ') tok++; char *e = tok + strlen(tok); while (e > tok && e[-1] == ' ') *--e = 0;
            if (first) { snprintf(r.k, sizeof r.k, "%s", tok); first = 0; } else if (r.n < 8) r.v[r.n++] = atof(tok);
            tok = strtok_r(NULL, "|", &sv2); }
        if (NR < MAXRULE) RL[NR++] = r;
    }
    free(buf); return 1;
}

/* ---------------- tables ---------------- */
static const char *MEDK[7] = { "media_ins", "media_leis", "media_hlth", "media_bike", "media_sprt", "media_biz", "media_nv" };
static const char *CITK[4] = { "city_ams", "city_nyc", "city_rio", "city_blr" };
enum { D_pq, D_pg, D_prq, D_prg, D_split, D_adinv, D_dq, D_dg, D_pages, D_osem, D_psem, D_social, D_sfn, D_sfpay, D_comp,
       D_c0, D_c1, D_c2, D_c3, D_segq, D_segg, D_op, D_ot, D_research, D_rdf, D_sysimp, D_buy, D_equity, D_cd, D_borrow, D_repay,
       D_m0, D_m1, D_m2, D_m3, D_m4, D_m5, D_m6, D_sf0, D_sf1, D_sf2, D_sf3, D_ncq, D_ncg, ND };
static const char *DN[ND] = { "pq", "pg", "prq", "prg", "split", "adinv", "dq", "dg", "pages", "osem", "psem", "social", "sfn", "sfpay", "comp",
       "c_ams", "c_nyc", "c_rio", "c_blr", "segq", "segg", "op", "ot", "research", "rdf", "sysimp", "buy", "equity", "cd", "borrow", "repay",
       "m_ins", "m_leis", "m_hlth", "m_bike", "m_sprt", "m_biz", "m_nv", "sfa_ams", "sfa_nyc", "sfa_rio", "sfa_blr", "ncq", "ncg" };
enum { S_q, S_cash, S_cd, S_em, S_conv, S_stock, S_shares, S_ls, S_re, S_loss, S_printers, S_gross, S_accDep, S_c0, S_c1, S_c2, S_c3, S_segq, S_segg,
       S_rep, S_awq, S_awg, S_lost, S_feat, S_sfn, S_sysC, S_adj, S_morale, S_cFut, S_cNet, S_bq, S_bg, S_auto, S_vc, NS };
static const char *SN[NS] = { "q", "cash", "cd", "em", "conv", "stock", "shares", "ls", "re", "loss", "printers", "gross", "accDep", "c_ams", "c_nyc", "c_rio", "c_blr", "segq", "segg",
       "rep", "awq", "awg", "lost", "feat", "sfn", "sysC", "adj", "morale", "cFut", "cNet", "bq", "bg", "auto", "vc" };
typedef struct { double v[NS]; } St;
typedef struct { double v[ND]; } Dr;

static int opt_i(const char *n) { for (int i = 0; i < NOPT; i++) if (!strcmp(OPTS[i].name, n)) return i; return -1; }
static double optv(const char *n) { int i = opt_i(n); return i < 0 ? 0 : OPTV[i]; }
static void opts_default(void) { for (int i = 0; i < NOPT; i++) OPTV[i] = OPTS[i].def; }
static int stage_from(const char *key) { for (int i = 0; i < NSTG; i++) if (!strcmp(STG[i].key, key)) return STG[i].from; return 1; }
static int stage_open(const char *key, int q) { return optv("staged") == 0 || q >= stage_from(key); }
static void base_draft(Dr *d) {
    memset(d, 0, sizeof *d);
    d->v[D_pq] = R("base_price", 0); d->v[D_pg] = R("base_price", 1); d->v[D_prq] = 1; d->v[D_prg] = 2; d->v[D_split] = 80;
    d->v[D_pages] = 2; d->v[D_osem] = 2000; d->v[D_psem] = 42; d->v[D_social] = 1; d->v[D_sfn] = 27; d->v[D_sfpay] = 30974; d->v[D_comp] = 1;
    for (int i = 0; i < 4; i++) d->v[D_c0 + i] = 1;
    d->v[D_segg] = 1; d->v[D_op] = 82.5; d->v[D_research] = 15000;
    for (int i = 0; i < 7; i++) d->v[D_m0 + i] = R(MEDK[i], 1);
    for (int i = 0; i < 4; i++) d->v[D_sf0 + i] = R("base_alloc", i);
    d->v[D_ncq] = -1; d->v[D_ncg] = -1;
}
static void blank_draft(Dr *d) {
    base_draft(d); d->v[D_pq] = 0; d->v[D_pg] = 0; for (int i = 0; i < 7; i++) d->v[D_m0 + i] = 0;
    d->v[D_pages] = 0; d->v[D_osem] = 0; d->v[D_psem] = 0; d->v[D_social] = 0; d->v[D_sfn] = 0;
    for (int i = 0; i < 4; i++) { d->v[D_c0 + i] = 0; }
    d->v[D_op] = 100; d->v[D_research] = 0;
}

/* ---------------- model ---------------- */
static double clampd(double x, double a, double b) { return fmax(a, fmin(b, x)); }
static double prodf(double comp) { return fmin(0.95, R("k_prod0", 0) * pow(comp, 0.6)); }
static double relf(const St *s) { return fmin(98, 55 + 18 * s->v[S_sysC] / 105000.0); }
static double payratio(double comp) { return R("k_payBase", 0) * comp / R("k_payRef", 0); }
static double rnd(double x) { return floor(x + 0.5); }

typedef struct { double adsReach, ads, net, sf; } Ex;
static Ex exps(const Dr *d, const St *s) {
    Ex x; double med = 0;
    for (int i = 0; i < 7; i++) med += R(MEDK[i], 0) * d->v[D_m0 + i];
    if (med > 0) med += R("k_adBase", 0);
    x.net = d->v[D_pages] * 1000 + d->v[D_osem] + d->v[D_psem] + d->v[D_social] * 1500;
    double hire = fmax(0, d->v[D_sfn] - s->v[S_sfn]) * R("k_hire", 0), lay = fmax(0, s->v[S_sfn] - d->v[D_sfn]) * R("k_lay", 0);
    x.adsReach = med; x.ads = med + d->v[D_adinv];
    x.sf = d->v[D_sfn] * d->v[D_sfpay] / 4 * R("k_sfFactor", 0) + hire + lay; return x;
}
static double spendof(int b, const Ex *x, const Dr *d) {
    double sp = d->v[D_split] / 100.0;
    return x->adsReach * (b == 0 ? sp : 1 - sp) + R("brand_w", b) * (x->sf + R("dial_netW", 0) * x->net);
}
static double priceG(double p, int b) {
    double W = R("base_price", b) * (1 + R("dial_wtp", 0));
    return p <= W ? fmin(1.25, pow(W / p, R("dial_elD", 0))) : pow(W / p, R("dial_elU", 0));
}
static double priceF(double p, int b) { return priceG(p, b) / priceG(R("base_price", b), b); }
static void rivals(double q, double out[4]) {
    for (int i = 0; i < 4; i++) {
        double q2 = R("riv_q2", i), q3 = R("riv_q3", i), q6 = R("riv_q6", i);
        if (q <= 1) out[i] = 0; else if (q <= 2) out[i] = q2; else if (q <= 3) out[i] = q3;
        else if (q <= 5) out[i] = q3 * pow(q6 / q3, (q - 3) / 3.0); else if (q <= 6) out[i] = q6; else out[i] = q6 * pow(R("riv_growth", 0), q - 6);
    }
}
static double segtot(int sg) { double t = 0; for (int i = 0; i < 4; i++) t += R(CITK[i], 2 + sg); return t; }
static double gfac(const Dr *d, int i) {
    double a[4], ta = 0, tb = 0;
    for (int j = 0; j < 4; j++) { a[j] = fmax(0, d->v[D_sf0 + j]); ta += a[j]; tb += R("base_alloc", j); }
    if (ta <= 0) return 1;
    return clampd(pow((a[i] / ta) / (R("base_alloc", i) / tb), R("dial_allocExp", 0)), R("dial_allocMin", 0), R("dial_allocMax", 0));
}
static double adcopy(const Dr *d, int b, int sg) {
    int v = (int)d->v[b ? D_ncg : D_ncq]; if (v < 0 || v >= 24) return 1;
    char k[16]; double mx = 0, imp = 0;
    for (int i = 0; i < 24; i++) { snprintf(k, sizeof k, "need_%02d", i); double x = R(k, sg); if (x > mx) mx = x; if (i == v) imp = x; }
    return 1 - R("dial_adCopy", 0) * (1 - imp / mx);
}
static double coverage(const int op[4], int sg, const Dr *d) {
    double t = 0, u = 0;
    for (int i = 0; i < 4; i++) { t += R(CITK[i], 2 + sg); u += R(CITK[i], 2 + sg) * (op[i] ? gfac(d, i) : R("dial_web", 0)); }
    return u / t;
}
static void start_state(St *s, int kind_new) {
    memset(s, 0, sizeof *s);
    if (kind_new) { s->v[S_q] = 1; s->v[S_cash] = 1500000; s->v[S_stock] = 1500000; s->v[S_shares] = 15000; s->v[S_segg] = 1; s->v[S_rep] = 60;
        s->v[S_adj] = 60; s->v[S_morale] = 65; s->v[S_auto] = 1; return; }
    s->v[S_q] = 7; s->v[S_cash] = 786387; s->v[S_cd] = 799999; s->v[S_stock] = 5000000; s->v[S_shares] = 50000; s->v[S_ls] = 2185; s->v[S_re] = -1313614;
    s->v[S_loss] = 1313614; s->v[S_printers] = 10; s->v[S_gross] = 2400000; s->v[S_accDep] = 300000; for (int i = 0; i < 4; i++) s->v[S_c0 + i] = 1;
    s->v[S_segg] = 1; s->v[S_rep] = 55; s->v[S_sfn] = 27; s->v[S_sysC] = 105000; s->v[S_adj] = R("k_adj0", 0); s->v[S_morale] = 65;
    s->v[S_cFut] = 1088556; s->v[S_cNet] = 2866607; s->v[S_bq] = 1; s->v[S_bg] = 1; s->v[S_vc] = 2500000;
    Dr bd; base_draft(&bd); Ex x = exps(&bd, s);
    s->v[S_awq] = spendof(0, &x, &bd) / (1 - R("dial_decay", 0)); s->v[S_awg] = spendof(1, &x, &bd) / (1 - R("dial_decay", 0));
}
static void calibrate(double A[2]) {
    Dr bd; base_draft(&bd); St s; start_state(&s, 0); Ex x = exps(&bd, &s); double tgt[2] = { 434, 113 };
    for (int b = 0; b < 2; b++) { double S = spendof(b, &x, &bd) / (1 - R("dial_decay", 0)); A[b] = tgt[b] / (1 - exp(-S / R("dial_x0", 0))); }
}
typedef struct { double dem[2], S[2], tot, share, T; } Dm;
static Dm demand(const St *s, const Dr *d, const double A[2]) {
    Dm o; memset(&o, 0, sizeof o); Ex x = exps(d, s); double R4[4]; rivals(s->v[S_q], R4);
    double sr = R4[0] + R4[1] + R4[2] + R4[3], a[2], sa = sr;
    for (int b = 0; b < 2; b++) {
        double S = spendof(b, &x, d) + R("dial_decay", 0) * s->v[b ? S_awg : S_awq], reach = 1 - exp(-S / R("dial_x0", 0));
        double repF = fmin(1.6, pow(s->v[S_rep] / R("k_rep0", 0), R("dial_repExp", 0)));
        int sgi = (int)(b ? s->v[S_segg] : s->v[S_segq]), op[4];
        for (int i = 0; i < 4; i++) op[i] = (s->v[S_c0 + i] != 0 && d->v[D_c0 + i] != 0);
        double storeF = coverage(op, sgi, d) * (segtot(sgi) / segtot(b ? 1 : 0));
        double featF = 1 + R("dial_featW", 0) * fmin(6, s->v[S_feat]), adF = s->v[S_adj] / R("k_adj0", 0) * adcopy(d, b, sgi);
        double f = priceF(d->v[b ? D_pg : D_pq], b) * repF * storeF * featF * adF * (1 - s->v[S_lost] / 2);
        a[b] = (s->v[b ? S_bg : S_bq] != 0 ? 1 : 0) * A[b] * reach * f; sa += a[b]; o.S[b] = S;
    }
    double a0 = sr + 547, sg = fmax(sa, 1e-9); o.T = a0 * pow(sg / a0, R("dial_mkt", 0));
    for (int b = 0; b < 2; b++) { o.dem[b] = a[b] * o.T / sg; o.tot += o.dem[b]; }
    o.share = o.tot / o.T; return o;
}
typedef struct { double v[10], tp; } Sc;
static Sc scorecalc(double npco, double gp, double shares, double avgShare, double served, double bj, double adj, double cumFut, double cumNet, double stock, double re,
                    double compSat, double turn, double morale, double netRevInt, double assets, double rel, double used, double otPct, double debt, double rep) {
    Sc c; c.v[0] = ((npco + gp) / 2) / shares; c.v[1] = (avgShare / 100) * (served / 100); c.v[2] = (bj / 100 + adj / 100) / 2; c.v[3] = (cumFut / cumNet) * 10 + 1;
    c.v[4] = (stock + re) / stock; c.v[5] = (compSat / 100 + (100 - turn) / 100 + morale / 100) / 3; c.v[6] = netRevInt / assets;
    c.v[7] = (rel / 100) * (used / 100 - otPct / 2 / 100); c.v[8] = sqrt(fmax(0, stock + re) / fmax(1, stock + re + debt)); c.v[9] = rep / 100;
    c.tp = 1; int neg = 0; for (int i = 0; i < 10; i++) { c.tp *= c.v[i]; if (c.v[i] < 0) neg = 1; } if (neg) c.tp = 0; return c;
}
typedef struct { double uq, ug, dem, revenue, ni, cash, cd, store, rd, used, eff, excess, emNew, share; Sc sc; } Rs;
static void step(const St *s0, const Dr *d, const double A[2], St *ns, Rs *r) {
    const St *s = s0; *ns = *s0; memset(r, 0, sizeof *r);
    Ex x = exps(d, s); double comp = d->v[D_comp], pr = prodf(comp), printers = s->v[S_printers], rl = relf(s);
    double planned = printers * R("k_printerUnits", 0) * (d->v[D_op] / 100), eff0 = planned * pr;
    Dm dm = demand(s, d, A); double dt = dm.tot;
    int h = 0; if (d->v[D_ot] > 0) { int lim = (int)fmin(4, d->v[D_ot]); for (h = 0; h < lim; h++) { if (eff0 * R("otm_cap", h) >= dt) break; } }
    double eff = eff0 * R("otm_cap", h), lab = R("k_labor", 0) * comp * R("otm_cost", h);
    double dq = dm.dem[0], dg = dm.dem[1], uq, ug;
    if (dt <= eff) { uq = dq; ug = dg; } else if (d->v[D_prq] <= d->v[D_prg]) { uq = fmin(dq, eff); ug = fmin(dg, eff - uq); } else { ug = fmin(dg, eff); uq = fmin(dq, eff - ug); }
    uq = rnd(uq); ug = rnd(ug); double sold = uq + ug, shortv = fmax(0, dt - sold);
    r->uq = uq; r->ug = ug; r->dem = rnd(dt); r->eff = rnd(eff); r->share = dm.share;
    r->revenue = uq * d->v[D_pq] + ug * d->v[D_pg]; double rebates = r->revenue * R("k_rebate", 0);
    double cogs = uq * (R("mat", 0) + lab + R("k_ovh", 0)) + ug * (R("mat", 1) + lab + R("k_ovh", 0));
    int dnq = (s->v[S_bq] == 0 && d->v[D_dq] != 0), dng = (s->v[S_bg] == 0 && d->v[D_dg] != 0);
    r->rd = fmax(0, rnd(d->v[D_rdf])) * R("k_featCost", 0) + (dnq + dng) * R("k_designCost", 0);
    double quality = R("k_qual", 0) * sold * pow(R("k_prod0", 0) / pr, 2) * (73 / rl), sysimp = fmax(0, d->v[D_sysimp]);
    double storeRun = 0, storeOpen = 0;
    for (int i = 0; i < 4; i++) { int o = s->v[S_c0 + i] != 0, w = d->v[D_c0 + i] != 0; if (o && w) storeRun += R(CITK[i], 1); if (!o && w) storeOpen += R(CITK[i], 0); }
    r->store = storeRun + storeOpen;
    double shipping = R("k_ship", 0) * sold, excess = fmax(0, eff - sold) * R("k_exRate", 0) * ((lab + R("k_ovh", 0)) / (R("k_labor", 0) + R("k_ovh", 0)));
    double dep = printers * R("k_printerCost", 0) / R("k_life", 0); r->excess = excess;
    double cdMove = fmax(-s->v[S_cd], d->v[D_cd]), cdEnd = s->v[S_cd] + cdMove;
    double borrow = clampd(d->v[D_borrow], 0, fmax(0, R("dial_convMax", 0) - s->v[S_conv])), repay = clampd(d->v[D_repay], 0, s->v[S_conv]);
    double intInc = R("dial_cd", 0) * cdEnd, intChg = R("dial_em", 0) * s->v[S_em] + R("dial_conv", 0) * s->v[S_conv];
    double gp = r->revenue - rebates - cogs, expn = quality + sysimp + x.ads + x.net + x.sf + r->store + d->v[D_research] + shipping + excess + dep + r->rd;
    double pt = gp - expn + intInc - intChg, loss = s->v[S_loss], tax = 0;
    if (pt < 0) loss += -pt; else { double use = fmin(loss, pt); loss -= use; tax = R("dial_tax", 0) * (pt - use); }
    r->ni = pt - tax; double opp = gp - expn;
    double capex = fmax(0, rnd(d->v[D_buy])) * R("k_printerCost", 0);
    double autoEq = (s->v[S_auto] != 0 && (s->v[S_q] == 2 || s->v[S_q] == 3)) ? 500000 : 0, equity = (s->v[S_q] >= 4 ? fmax(0, d->v[D_equity]) : 0) + autoEq;
    double cash = s->v[S_cash] + pt + dep - tax - capex + equity + borrow - repay - s->v[S_em] - cdMove, emNew = 0; if (cash < 0) { emNew = -cash; cash = 0; }
    r->emNew = emNew; double lost = dt > 0 ? shortv / dt : 0;
    ns->v[S_q] = s->v[S_q] + 1; ns->v[S_cash] = cash; ns->v[S_cd] = cdEnd; ns->v[S_em] = emNew; ns->v[S_conv] = s->v[S_conv] + borrow - repay;
    ns->v[S_stock] = s->v[S_stock] + equity; ns->v[S_shares] = s->v[S_shares] + equity / 100; ns->v[S_ls] = s->v[S_ls] + emNew / 100; ns->v[S_re] = s->v[S_re] + r->ni; ns->v[S_loss] = loss;
    ns->v[S_printers] = printers + fmax(0, rnd(d->v[D_buy])); ns->v[S_gross] = s->v[S_gross] + capex; ns->v[S_accDep] = s->v[S_accDep] + dep;
    for (int i = 0; i < 4; i++) ns->v[S_c0 + i] = d->v[D_c0 + i] != 0 ? 1 : 0;
    if (dnq) { ns->v[S_segq] = d->v[D_segq]; }
    if (dng) { ns->v[S_segg] = d->v[D_segg]; }
    ns->v[S_bq] = (s->v[S_bq] != 0 || dnq) ? 1 : 0; ns->v[S_bg] = (s->v[S_bg] != 0 || dng) ? 1 : 0;
    ns->v[S_feat] = fmin(6, s->v[S_feat] + fmax(0, rnd(d->v[D_rdf]))); ns->v[S_sfn] = d->v[D_sfn]; ns->v[S_sysC] = s->v[S_sysC] + sysimp;
    ns->v[S_adj] = fmin(95, s->v[S_adj] + d->v[D_adinv] / 5000.0); ns->v[S_awq] = dm.S[0]; ns->v[S_awg] = dm.S[1]; ns->v[S_lost] = lost;
    double ratio = payratio(comp), mt = clampd(65 + 30 * (ratio - 0.765), 30, 95); ns->v[S_morale] = clampd(s->v[S_morale] + 0.5 * (mt - s->v[S_morale]), 30, 95);
    double target = R("k_rep0", 0) + 40 * (pr - R("k_prod0", 0)) - 30 * lost + 0.3 * (relf(ns) - 73); ns->v[S_rep] = clampd(s->v[S_rep] + 0.35 * (target - s->v[S_rep]), 20, 90);
    double nfa = ns->v[S_gross] - ns->v[S_accDep], warr = quality * R("k_warr", 0), fut = storeOpen + r->rd + (quality - warr) + sysimp + dep, netrev = r->revenue - rebates;
    ns->v[S_cFut] = s->v[S_cFut] + fut; ns->v[S_cNet] = s->v[S_cNet] + netrev;
    double wsat = clampd(70 + 21 * (ratio - 1), 30, 95), ssat = clampd(86 + 21 * (d->v[D_sfpay] / 30974.0 - 1), 30, 95), turn = clampd(33 - 21 * (ratio - 0.765), 8, 50);
    double used = eff > 0 ? sold / eff * 100 : 0; r->used = used; r->cash = cash; r->cd = cdEnd;
    r->sc = scorecalc(opp + fut, gp, ns->v[S_shares] + ns->v[S_ls], fmin(100, dm.share * 100 * R("k_shareK", 0)), dt > 0 ? (sold / dt) * 100 : 100, fmin(98, R("k_bj0", 0) + 3.5 * ns->v[S_feat]),
        ns->v[S_adj], ns->v[S_cFut], fmax(1, ns->v[S_cNet]), ns->v[S_stock], ns->v[S_re], (82 + wsat + ssat) / 3, turn, ns->v[S_morale], netrev + intInc, cash + cdEnd + nfa,
        relf(ns), used, sold > 0 ? fmax(0, sold - eff0) / sold * 100 : 0, ns->v[S_conv] + emNew, ns->v[S_rep]);
}

/* ---------------- rescue plans (the web page strategies A-D and F, ported; G is the player's own draft and needs no verb) ---------------- */
static double autosize(const St *s, const Dr *d, const double A[2]) {
    if (s->v[S_printers] <= 0) return 100;
    double dt = demand(s, d, A).tot, pr = prodf(d->v[D_comp]);
    return clampd(ceil(1.03 * dt / pr / (s->v[S_printers] * R("k_printerUnits", 0)) * 1000) / 10, 2, 100);
}
static void scale_ads(Dr *d, double k) { for (int i = 0; i < 7; i++) d->v[D_m0 + i] = rnd(d->v[D_m0 + i] * k); }
static int plan_draft(const char *plan, const St *s, int i, const double A[2], Dr *d) {
    base_draft(d);
    if (!strcmp(plan, "hold")) return 1;
    if (!strcmp(plan, "pm")) { scale_ads(d, .5); d->v[D_sfn] = rnd(27 * .5); d->v[D_pq] = rnd(d->v[D_pq] * 1.1); d->v[D_pg] = rnd(d->v[D_pg] * 1.1); d->v[D_op] = autosize(s, d, A); return 1; }
    if (!strcmp(plan, "size")) { d->v[D_op] = autosize(s, d, A); return 1; }
    if (!strcmp(plan, "grow")) { scale_ads(d, 1.4); d->v[D_sfn] = 38; d->v[D_pages] = 3; d->v[D_op] = autosize(s, d, A); return 1; }
    if (!strcmp(plan, "big")) {
        scale_ads(d, 3); d->v[D_sfn] = 40; d->v[D_pages] = 6; d->v[D_osem] = 36000; d->v[D_psem] = 6000; d->v[D_social] = 4; d->v[D_rdf] = i < 4 ? 1 : 0;
        d->v[D_comp] = 1.3; d->v[D_pq] = rnd(d->v[D_pq] * 1.1); d->v[D_pg] = rnd(d->v[D_pg] * 1.1); d->v[D_op] = autosize(s, d, A); return 1;
    }
    return 0;
}
/* ---------------- ledger ---------------- */
typedef struct { St s; Dr d; double A[2]; int kind_new; int q; char result[LINE]; } Co;
static char ledger_path[512];
static int read_rows(char rows[][LINE]) {
    FILE *f = fopen(ledger_path, "r"); if (!f) return 0; int n = 0; char ln[LINE];
    while (n < MAXROWS && fgets(ln, sizeof ln, f)) { size_t l = strlen(ln); while (l && (ln[l - 1] == '\n' || ln[l - 1] == '\r')) ln[--l] = 0; if (l) snprintf(rows[n++], LINE, "%s", ln); }
    fclose(f); return n;
}
static int dkey(const char *k) { for (int i = 0; i < ND; i++) if (!strcmp(DN[i], k)) return i; return -1; }
static void result_row(char *out, size_t cap, int q, const Rs *r) {
    snprintf(out, cap, "RESULT|%d|%.0f|%.0f|%.0f|%.0f|%.0f|%.0f", q, r->uq, r->ug, r->revenue, rnd(r->ni), rnd(r->cash), rnd(r->sc.tp * 1e6));
}
static const char *blockers(const St *s, const Dr *d, const Rs *r) {
    static char msg[160];
    int dq = s->v[S_bq] != 0 || d->v[D_dq] != 0, dg = s->v[S_bg] != 0 || d->v[D_dg] != 0;
    if (!dq && !dg) return "design at least one brand (30,000 each) before you can sell anything";
    if (s->v[S_q] >= 2 && s->v[S_auto] != 0) { if (dq && !(d->v[D_pq] > 0)) return "set a price for brand 1 (O-Queen)"; if (dg && !(d->v[D_pg] > 0)) return "set a price for brand 2 (O-Qing)"; }
    if (optv("cashfloor") != 0 && s->v[S_auto] != 0 && s->v[S_q] <= 2 && r->cash + r->cd < R("k_cashMin", 0)) { snprintf(msg, sizeof msg, "cash + CD would be %.0f: keep at least %.0f", r->cash + r->cd, R("k_cashMin", 0)); return msg; }
    return NULL;
}
/* fold the whole ledger; returns 0 ok, else 14. If check_only==0 the caller wants the final company in co. */
static int fold(Co *co, char rows[][LINE], int n, char *why, size_t wl) {
    memset(co, 0, sizeof *co); calibrate(co->A); int started = 0; opts_default();
    for (int i = 0; i < n; i++) {
        char *r = rows[i];
        if (!strncmp(r, "NEW|", 4)) {
            if (i != 0) { snprintf(why, wl, "row %d: NEW is only the first row", i + 1); return 14; }
            char kind[16], hash[40]; if (sscanf(r, "NEW|%15[^|]|%39s", kind, hash) != 2) { snprintf(why, wl, "row 1: bad NEW"); return 14; }
            if (strcmp(hash, rules_hash)) { snprintf(why, wl, "the rules changed since this game began (hash %s, now %s)", hash, rules_hash); return 14; }
            co->kind_new = !strcmp(kind, "new"); opts_default(); start_state(&co->s, co->kind_new); if (co->kind_new) blank_draft(&co->d); else base_draft(&co->d); co->q = (int)co->s.v[S_q];
        } else if (i == 0) { snprintf(why, wl, "the first row must be NEW"); return 14; }
        else if (!strncmp(r, "OPT|", 4)) {
            char k[24]; double v; if (started) { snprintf(why, wl, "row %d: an option after the first decision (the game's rules are fixed once it begins)", i + 1); return 14; }
            if (sscanf(r, "OPT|%23[^|]|%lf", k, &v) != 2 || opt_i(k) < 0 || v < OPTS[opt_i(k)].mn || v > OPTS[opt_i(k)].mx) { snprintf(why, wl, "row %d: bad option", i + 1); return 14; }
            OPTV[opt_i(k)] = v; if (!strcmp(k, "autostock") && co->kind_new) co->s.v[S_auto] = v;
        }
        else if (!strncmp(r, "DECIDE|", 7)) {
            started = 1;
            char k[40]; double v; if (sscanf(r, "DECIDE|%39[^|]|%lf", k, &v) != 2 || dkey(k) < 0) { snprintf(why, wl, "row %d: bad DECIDE", i + 1); return 14; }
            if (!stage_open(k, (int)co->s.v[S_q])) { snprintf(why, wl, "row %d: %s is not open until quarter %d (the stage option is on)", i + 1, k, stage_from(k)); return 14; }
            co->d.v[dkey(k)] = v;
        } else if (!strncmp(r, "SUBMIT|", 7)) {
            started = 1; int q = atoi(r + 7); if (q != (int)co->s.v[S_q]) { snprintf(why, wl, "row %d: SUBMIT %d but the company is in quarter %d", i + 1, q, (int)co->s.v[S_q]); return 14; }
            St ns; Rs rs; step(&co->s, &co->d, co->A, &ns, &rs); char want[LINE]; result_row(want, sizeof want, q, &rs);
            if (i + 1 >= n || strcmp(rows[i + 1], want)) { snprintf(why, wl, "row %d: SUBMIT %d must be followed by %.150s", i + 1, q, want); return 14; }
            snprintf(co->result, sizeof co->result, "%s", want); co->s = ns;
            static const int one_shot[] = { D_buy, D_equity, D_cd, D_borrow, D_repay, D_rdf, D_sysimp, D_adinv, D_dq, D_dg }; for (unsigned j = 0; j < sizeof one_shot / sizeof *one_shot; j++) co->d.v[one_shot[j]] = 0;
        } else if (!strncmp(r, "RESULT|", 7)) { /* checked by its SUBMIT */ }
        else { snprintf(why, wl, "row %d: unknown row", i + 1); return 14; }
    }
    return 0;
}
static int append_rows(const char *text) { FILE *f = fopen(ledger_path, "a"); if (!f) return 5; fputs(text, f); fclose(f); return 0; }
static void print_result(const Rs *r) {
    static const char *nm[10] = { "financial", "market", "marketing", "future", "wealth", "hr", "asset", "mfg", "risk", "reputation" };
    printf("uq=%.0f ug=%.0f demand=%.0f revenue=%.0f ni=%.0f cash=%.0f cd=%.0f store=%.0f rd=%.0f used=%.1f excess=%.0f emergency=%.0f share=%.4f\n",
           r->uq, r->ug, r->dem, r->revenue, rnd(r->ni), rnd(r->cash), rnd(r->cd), r->store, r->rd, r->used, rnd(r->excess), rnd(r->emNew), r->share);
    printf("tp=%.6f", r->sc.tp); for (int i = 0; i < 10; i++) printf(" %s=%.4f", nm[i], r->sc.v[i]); printf("\n");
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: wu_op <ledger> <verb> [args]  (verbs: new decide submit status proforma score verify)\n"); return 2; }
    snprintf(ledger_path, sizeof ledger_path, "%s", argv[1]); const char *verb = argv[2];
    const char *rp = getenv("WU_RULES"); char def[600];
    if (!rp) { char self[512]; ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1); if (n < 0) return 5; self[n] = 0; char *sl = strrchr(self, '/'); if (sl) *sl = 0; /* .../ops/+x */
        snprintf(def, sizeof def, "%s/../../rules.pdl", self); rp = def; }
    if (!load_rules(rp)) { fprintf(stderr, "cannot read rules %s\n", rp); return 5; }
    static char rows[MAXROWS][LINE]; int n = read_rows(rows); Co co; char why[300] = "";
    if (!strcmp(verb, "new")) {
        if (argc < 4 || (strcmp(argv[3], "new") && strcmp(argv[3], "q6"))) { printf("refused: kind must be new or q6\n"); return 4; }
        if (n > 0) { printf("refused: the ledger already has a game\n"); return 4; }
        char out[LINE * 8]; int ol = snprintf(out, sizeof out, "NEW|%s|%s\n", argv[3], rules_hash);
        for (int a = 4; a < argc; a++) { char *eq = strchr(argv[a], '='); if (!eq) { printf("refused: an option is name=value, not %s\n", argv[a]); return 4; } char nm[24]; snprintf(nm, sizeof nm, "%.*s", (int)(eq - argv[a]), argv[a]); int oi = opt_i(nm); char *e; double v = strtod(eq + 1, &e);
            if (oi < 0) { printf("refused: unknown option %s\n", nm); return 4; } if (*e || v < OPTS[oi].mn || v > OPTS[oi].mx) { printf("refused: option %s must be a number from %g to %g\n", nm, OPTS[oi].mn, OPTS[oi].mx); return 4; }
            if (v != OPTS[oi].def && ol + 60 < (int)sizeof out) ol += snprintf(out + ol, sizeof out - ol, "OPT|%s|%.10g\n", nm, v); }
        return append_rows(out) ? 5 : 0;
    }
    if (!strcmp(verb, "options")) {   /* name|default|current|min|max|step|label: from the ledger when there is a game, else the defaults (a setup screen before the start) */
        if (n > 0) { int r0 = fold(&co, rows, n, why, sizeof why); if (r0) { printf("ledger refused: %s\n", why); return 14; } } else opts_default();
        for (int i = 0; i < NOPT; i++) printf("%s|%g|%g|%g|%g|%g|%s\n", OPTS[i].name, OPTS[i].def, OPTV[i], OPTS[i].mn, OPTS[i].mx, OPTS[i].step, OPTS[i].label);
        return 0;
    }
    if (n == 0) { printf("refused: no game yet (new)\n"); return 4; }
    int rc = fold(&co, rows, n, why, sizeof why); if (rc) { printf("ledger refused: %s\n", why); return 14; }
    if (!strcmp(verb, "stage")) { int q = (int)co.s.v[S_q]; for (int i = 0; i < ND; i++) if (stage_open(DN[i], q)) printf("%s\n", DN[i]); return 0; }
    if (!strcmp(verb, "verify")) { printf("ok: %d rows replay, quarter %d, rules %s\n", n, (int)co.s.v[S_q], rules_hash); return 0; }
    if (!strcmp(verb, "status")) {
        printf("kind=%s quarter=%d rules=%s\n", co.kind_new ? "new" : "q6", (int)co.s.v[S_q], rules_hash);
        for (int i = 0; i < NOPT; i++) printf("opt.%s=%g%s", OPTS[i].name, OPTV[i], i == NOPT - 1 ? "\n" : " ");
        for (int i = 0; i < NS; i++) { printf("%s=%.4f%s", SN[i], co.s.v[i], (i % 6 == 5) ? "\n" : " "); }
        printf("\n");
        for (int i = 0; i < ND; i++) { printf("d.%s=%g%s", DN[i], co.d.v[i], (i % 8 == 7) ? "\n" : " "); }
        printf("\n");
        if (co.result[0]) { printf("last %s\n", co.result); }
        return 0;
    }
    if (!strcmp(verb, "proforma") || !strcmp(verb, "score")) { St ns; Rs rs; step(&co.s, &co.d, co.A, &ns, &rs); print_result(&rs); const char *b = blockers(&co.s, &co.d, &rs); if (b) printf("must fix: %s\n", b); return 0; }
    if (!strcmp(verb, "decide")) {
        if (argc < 5) { fprintf(stderr, "usage: wu_op <ledger> decide <key> <value>\n"); return 2; }
        if (dkey(argv[3]) < 0) { printf("refused: unknown decision %s\n", argv[3]); return 4; }
        char *e; double v = strtod(argv[4], &e); if (*e || !isfinite(v)) { printf("refused: %s is not a number\n", argv[4]); return 4; }
        if (!stage_open(argv[3], (int)co.s.v[S_q])) { printf("refused: %s is not open until quarter %d (the stage option is on; start a game with staged=0 to open everything)\n", argv[3], stage_from(argv[3])); return 4; }
        if (co.s.v[S_q] > optv("quarters")) { printf("refused: the game is over\n"); return 4; }
        char row[LINE]; snprintf(row, sizeof row, "DECIDE|%s|%s\n", argv[3], argv[4]); return append_rows(row) ? 5 : 0;
    }
    if (!strcmp(verb, "submit")) {
        if (co.s.v[S_q] > optv("quarters")) { printf("refused: the game is over\n"); return 4; }
        St ns; Rs rs; step(&co.s, &co.d, co.A, &ns, &rs); const char *b = blockers(&co.s, &co.d, &rs); if (b) { printf("refused: %s\n", b); return 4; }
        char res[LINE], out[2 * LINE]; result_row(res, sizeof res, (int)co.s.v[S_q], &rs); snprintf(out, sizeof out, "SUBMIT|%d\n%s\n", (int)co.s.v[S_q], res);
        if (append_rows(out)) { return 5; }
        printf("%s\n", res);
        return 0;
    }
    if (!strcmp(verb, "rescue")) {
        if (argc < 5) { fprintf(stderr, "usage: wu_op <ledger> rescue <hold|pm|size|grow|big> <quarters>\n"); return 2; }
        if (co.kind_new) { printf("refused: the rescue lab is for the finished company (start one with new q6)\n"); return 4; }
        int nq = atoi(argv[4]); Dr probe;
        if (nq < 1 || nq > 16 || !plan_draft(argv[3], &co.s, 0, co.A, &probe)) { printf("refused: plan must be hold, pm, size, grow or big and quarters 1 to 16\n"); return 4; }
        static char out[16384]; size_t ol = 0; St s = co.s; Dr cur = co.d; int done = 0;
        static const int one_shot[] = { D_buy, D_equity, D_cd, D_borrow, D_repay, D_rdf, D_sysimp, D_adinv, D_dq, D_dg };
        for (int i = 0; i < nq && s.v[S_q] <= optv("quarters"); i++) {
            Dr want; plan_draft(argv[3], &s, i, co.A, &want);
            for (int k = 0; k < ND; k++) { if (want.v[k] != cur.v[k]) { ol += (size_t)snprintf(out + ol, sizeof out - ol, "DECIDE|%s|%.10g\n", DN[k], want.v[k]); } }
            St ns; Rs rs; step(&s, &want, co.A, &ns, &rs); const char *b = blockers(&s, &want, &rs);
            if (b) { if (!done) { printf("refused: %s\n", b); return 4; } break; }
            char res[LINE]; result_row(res, sizeof res, (int)s.v[S_q], &rs);
            ol += (size_t)snprintf(out + ol, sizeof out - ol, "SUBMIT|%d\n%s\n", (int)s.v[S_q], res); printf("%s\n", res);
            cur = want; for (unsigned j = 0; j < sizeof one_shot / sizeof *one_shot; j++) { cur.v[one_shot[j]] = 0; }
            s = ns; done++;
        }
        if (append_rows(out)) { return 5; }
        return 0;
    }
    fprintf(stderr, "unknown verb %s\n", verb); return 2;
}
