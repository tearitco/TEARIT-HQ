/* dsr_corpwin.h - what the windows of dsr_corp.h share between the desk (which draws them) and the op (which checks them): the window's name in a REPORT
 * row is a word and up to three numbers, "kconq12q1q5000", so the ledger alone says what is being confirmed. Money in a name is in whole dollars. */
static int corp_rep(const char *r, const char *code, long long v[3]) {      /* 0 not this window, else 1 + how many numbers it carries */
    size_t n = strlen(code); v[0] = v[1] = v[2] = 0; if (strncmp(r, code, n) || (r[n] && (r[n] != 'q' || r[n + 1] < '0' || r[n + 1] > '9'))) return 0;
    int k = 0; for (const char *p = r + n; *p == 'q' && k < 3; k++) { char *e; v[k] = strtoll(p + 1, &e, 10); p = e; }
    return 1 + k; }
static int corp_co(const Dsr *d, long long j) { return j >= 0 && j < d->n && d->co[j].shares > 0; }
/* who buys in a stock offering, by number: 1 the public, 2 you, 3 an outside investor, 10 and up a company you control (never a bank or insurer) */
static int corp_buyer(const Dsr *d, long long b) { return b == 1 || b == 3 ? -2 : b == 2 ? -1 : b >= 10 && corp_co(d, b - 10) && b - 10 != d->pick && !d->co[b - 10].kind && dsr_control(d, &d->co[b - 10]) ? (int)b - 10 : -9; }
static long long corp_offmost(const Dsr *d, long long b) {      /* whole dollars */
    long long m = dsr_offmax(&d->co[d->pick], b == 1 || b == 3); int w = corp_buyer(d, b); if (w >= -1 && dsr_whocash(d, w) < m) m = dsr_whocash(d, w); return m > 0 ? m / 100 : 0; }
static long long corp_lbomost(const Dsr *d, int i) { const DsrCo *c = &d->co[i]; long long pub = dsr_public(c), have = c->cash + (c->lby >= 0 ? dsr_coroom(d, c) : 0), half = c->book * c->shares / 2, one = dsr_lbopay(c, 1); if (half < have) have = half; if (one < 1) one = 1; have /= one; if (have >= c->shares) have = c->shares - 1; if (pub < have) have = pub; return have > 0 ? have : 0; }
static long long corp_suitunit(const Dsr *d) { return d->rules >= 11 ? d->step : d->step * dsr_lawfee[d->set[SET_LAW]] / 100; }
/* capital given: 1 cash, 2 business assets, 3 long and 4 short government bonds (counted in bonds). The most there is, in dollars or bonds */
static long long corp_conmost(const Dsr *d, int p, long long w) { return w == 1 ? dsr_whocash(d, p) / 100 : w == 2 ? p >= 0 ? dsr_opassets(d, p) / 200 : 0 : p < 0 && (w == 3 || w == 4) ? d->ah[w + 2] : 0; }      /* assets: half of them at a time (OURS), so the giver stays a business */
static const char *corp_conwhat(long long w) { return w == 1 ? "cash" : w == 2 ? "business assets" : w == 3 ? "long government bonds" : "short government bonds"; }
/* the company whose stock greenmail buys back: the active one if the company on screen holds some, else the company on screen */
static int corp_greenco(const Dsr *d) { int a = dsr_actor(d); if (a >= 0 && dsr_greenhas(d, a, d->pick + DSR_BOTS) > 0) return a; return dsr_control(d, &d->co[d->pick]) ? d->pick : a; }
/* a name and symbol for a new company, until the player types another */
static void corp_newname(const Dsr *d, char *sym, size_t sl, char *nm, size_t nl) { int k = 1; do snprintf(sym, sl, "NEW%d", k++); while (dsr_find(d, sym) >= 0); snprintf(nm, nl, "New %.20s %s %d", d->nw_ind, !strcmp(d->nw_ind, DSR_HOLDCO) ? "" : "Company", k - 1); }
/* the wording a refusal needs in both places */
static const char *corp_startwhy(const Dsr *d) {
    int p = dsr_payer(d);
    if (d->n >= DSR_MAX) return "No room for another company.";
    if (d->month < d->st3 + 24) return "Only three startups in any two years.";
    if (p >= 0 && d->co[p].kind) return "Banks and insurers may not start companies. Press Select Player to start one yourself.";
    if (dsr_nstocks(d, p) >= DSR_MAXSTOCKS) return "Nobody may hold more than 15 different stocks.";
    return 0; }
static const char *corp_liqwhy(const Dsr *d, int i) {
    if (dsr_liqshare(d, i) < 1) return "It owes more than its assets would fetch, so its creditors block it.";
    return 0; }
static const char *corp_firewhy(const Dsr *d, int i) {
    if (d->month < d->fire_at[i] + 12) return "The managers were changed within the last year. Give the new ones time.";
    if (d->co[i].cash < dsr_severance(&d->co[i])) return "The company has not the cash for the severance pay.";
    return 0; }
static const char *corp_reswhy(const Dsr *d, int i) {
    const DsrCo *c = &d->co[i];
    if (c->kind) return "Banks and insurers have no business assets to write off.";
    if (d->month < d->rs_at[i] + 12) return "The board refuses: it restructured within the last year.";
    if (dsr_opassets(d, i) < d->step / 10) return "Its business assets are too small to restructure.";
    return 0; }
