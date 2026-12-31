/* dsr_cobond.h - bonds of other companies that a company you control owns (2026-12-29). They come out of the public's part of the issue. The reference
 * game's company portfolio has a bond part; its limits were not watched, so OURS: any issue but its own, for what its cash pays, and not for banks and
 * insurers. Held at market; interest is taxed as income; bonds called, retired or gone with their issuer are paid at par. Row: CCB|A|B|face|price (minus sells) */
static long long cb_all(const Dsr *d, int b) { long long v = 0; if (d->n_cb) for (int a = 0; a < d->n; a++) v += d->cb[a][b]; return v; }
static long long cb_free(const Dsr *d, int b) { return d->co[b].bonds - d->co[b].mybonds - dsr_otherbonds(d, b) - cb_all(d, b); }
static long long cb_value(const Dsr *d, int a) { long long v = 0; if (d->n_cb) for (int b = 0; b < d->n; b++) v += d->cbm[a][b]; return v; }
static void cb_mark(Dsr *d, int a, int b, long long v) { ct_book(d, a, v - d->cbm[a][b]); d->cbm[a][b] = v; }
/* face leaves at pct of par: cash, tax on the gain, cost and mark in proportion */
static void cb_out(Dsr *d, int a, int b, long long face, long long pct) {
    long long had = d->cb[a][b]; if (face > had) face = had; if (face <= 0) return;
    long long got = face * pct / 100, cost = (long long)((__int128)d->cbb[a][b] * face / had), mark = (long long)((__int128)d->cbm[a][b] * face / had);
    d->cb[a][b] -= face; d->cbb[a][b] -= cost; d->cbm[a][b] -= mark; dsr_cocash(&d->co[a], got); ct_book(d, a, got - mark); ct_tax(d, a, got - cost); if (!d->cb[a][b]) d->cbb[a][b] = d->cbm[a][b] = 0; }
static void dsr_cbsync(Dsr *d) {
    if (!d->n_cb) return; int any = 0;
    for (int b = 0; b < d->n; b++) { long long all = cb_all(d, b), over; if (!all) continue; const DsrCo *B = &d->co[b]; over = B->shares ? all - (B->bonds - B->mybonds - dsr_otherbonds(d, b)) : all; if (over > all) over = all;
        for (int a = 0; a < d->n; a++) { if (!d->cb[a][b]) continue; if (!d->co[a].shares) { d->cb[a][b] = d->cbb[a][b] = d->cbm[a][b] = 0; continue; }
            if (a == b) { cb_out(d, a, b, d->cb[a][b], 100); continue; }
            if (over > 0) cb_out(d, a, b, over == all ? d->cb[a][b] : (long long)(((__int128)over * d->cb[a][b] + all - 1) / all), 100);
            if (d->cb[a][b]) { any = 1; cb_mark(d, a, b, d->cb[a][b] * dsr_bondpx(d, B) / 100); } } }
    d->n_cb = any; }
static void dsr_cbmonth(Dsr *d) { dsr_cbsync(d); if (d->n_cb) for (int a = 0; a < d->n; a++) for (int b = 0; b < d->n; b++) if (d->cb[a][b]) { long long in = d->cb[a][b] * d->co[b].coupon / 120000; dsr_cocash(&d->co[a], in); ct_book(d, a, in); ct_tax(d, a, in); } }
/* the holder is closed (to < 0: sold at market) or taken in by another; bonds the closed company had issued go with it */
static void dsr_cbmove(Dsr *d, int from, int to) {
    if (!d->n_cb) return;
    for (int b = 0; b < d->n; b++) if (d->cb[from][b]) { if (to < 0) { long long px = dsr_bondpx(d, &d->co[b]); cb_out(d, from, b, d->cb[from][b], px); continue; }
        d->cb[to][b] += d->cb[from][b]; d->cbb[to][b] += d->cbb[from][b]; d->cbm[to][b] += d->cbm[from][b]; d->cb[from][b] = d->cbb[from][b] = d->cbm[from][b] = 0; }
    if (to >= 0) for (int a = 0; a < d->n; a++) if (d->cb[a][from]) { d->cb[a][to] += d->cb[a][from]; d->cbb[a][to] += d->cbb[a][from]; d->cbm[a][to] += d->cbm[a][from]; d->cb[a][from] = d->cbb[a][from] = d->cbm[a][from] = 0; } }
static const char *cb_why(const Dsr *d, int a, int b, long long q) {
    const char *w = ct_who(d, a); if (w) return w; if (a == b) return "Use Call Bonds for its own bonds."; if (!q || llabs(q) > 1000000000000LL) return "No such order.";
    if (q < 0) return d->cb[a][b] < -q ? "It does not hold that many." : 0;
    if (!d->co[b].bonds) return "This company has no bonds."; if (cb_free(d, b) < q) return "There are not that many on the market.";
    long long v = q * dsr_bondpx(d, &d->co[b]) / 100; return d->co[a].cash < v + v * d->fee / 1000 ? "The company has not the cash for that." : 0; }
/* the most face value it can buy, or sell */
static long long cb_most(const Dsr *d, int a, int b, int way) { if (way < 0) return d->cb[a][b]; long long lo = 0, hi = cb_free(d, b); while (lo < hi) { long long m = lo + (hi - lo + 1) / 2; if (!cb_why(d, a, b, m)) lo = m; else hi = m - 1; } return lo; }
static int cb_row(Dsr *d, const char *ln) {
    char at[12], bt[12]; long long q, px; if (sscanf(ln, "CCB|%11[^|]|%11[^|]|%lld|%lld", at, bt, &q, &px) != 4) return 0;
    int a = dsr_find(d, at), b = dsr_find(d, bt); if (a < 0 || b < 0 || cb_why(d, a, b, q) || px != dsr_bondpx(d, &d->co[b])) return 1;
    long long v = llabs(q) * px / 100, fee = v * d->fee / 1000; dsr_cocash(&d->co[a], -fee); ct_book(d, a, -fee);
    if (q > 0) { dsr_cocash(&d->co[a], -v); d->cb[a][b] += q; d->cbb[a][b] += v + fee; d->cbm[a][b] += v; d->n_cb = 1; } else { d->co[a].taxloss += fee; cb_out(d, a, b, -q, px); }
    snprintf(d->last, sizeof(d->last), "%s %s %s bonds at %lld%% of par.", at, q > 0 ? "buys" : "sells", bt, px); return 1; }
