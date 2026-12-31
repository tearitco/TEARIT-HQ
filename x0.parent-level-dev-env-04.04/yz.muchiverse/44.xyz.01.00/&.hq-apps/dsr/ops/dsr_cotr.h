/* dsr_cotr.h - a company you control buys options, trades futures in any good and holds goods with its own cash (2026-12-29). The reference game's Buy /
 * Sell list for a company has these; its limits for them were not watched, so the limits here are OURS: options on a tenth of a company at most and for
 * up to 12 months, futures worth at most half its net worth with 10 percent of that in cash, goods for what its cash pays. Banks and insurers do not.
 * An option it holds is a copt[] entry with a negative qty, so the marks, splits and expiry of the options it sells work for both. Rows:
 * COPT|A|B|C or P|months|strike|price|qty   COPTS|slot   CHT|A|good|lots (minus sells)   CGOOD|A|good|units (minus sells) */
static const char *ct_who(const Dsr *d, int a) {
    const DsrCo *A = &d->co[a]; if (!A->shares || !dsr_control(d, A)) return "You need control: 20% and more than anyone.";
    if (A->kind) return "Banks, insurers and funds do not trade these."; return 0; }
/* tax on a gain that is already in its net worth; a loss is kept against later gains */
static void ct_book(Dsr *d, int a, long long g) { DsrCo *A = &d->co[a]; d->cgr[a] += g; long long step = d->cgr[a] / A->shares; A->book += step; d->cgr[a] -= step * A->shares; if (A->book < 1) A->book = 1; }
static void ct_tax(Dsr *d, int a, long long g) {
    DsrCo *A = &d->co[a]; if (!A->shares) return; if (g <= 0) { A->taxloss -= g; return; }
    long long use = A->taxloss < g ? A->taxloss : g; if (use < 0) use = 0; A->taxloss -= use; g -= use;
    long long t = g - dsr_after_tax(d, g); dsr_cocash(A, -t); ct_book(d, a, -t); }

/* options */
static long long ct_oprice(const Dsr *d, int b, int m) { return dsr_tv(d->co[b].price, m); }
static long long ct_opt1(const Dsr *d, int b) { long long q = d->co[b].shares / 100; return q > 0 ? q : 1; }      /* shares in a contract */
static long long ct_opay(const Dsr *d, long long q, long long px) { return q * px + q * px * d->fee / 1000; }
static const char *ct_owhy(const Dsr *d, int a, int b, int put, int m, long long px, long long q) {
    const char *w = ct_who(d, a); if (w) return w; const DsrCo *B = &d->co[b]; if (a == b) return "A company cannot trade options on its own stock.";
    if (m < 1 || m > 12 || !B->shares || px <= 0 || q <= 0) return "No options are offered.";
    if (B->price < 500 || B->price > 100000) return "Options are not written on stock under 5.00 or over 1000.00.";
    long long have = 0; int room = 0; for (int i = 0; i < DSR_NCOPT; i++) { if (!d->copt[i].on) room = 1; else if (d->copt[i].by == a && d->copt[i].co == b && d->copt[i].put == put && d->copt[i].qty < 0) have -= d->copt[i].qty; }
    if (!room) return "Companies already have too many options open."; if (have + q > (B->shares / 10 > 0 ? B->shares / 10 : 1)) return "Options are limited to a tenth of the shares.";
    if (d->co[a].cash < ct_opay(d, q, px)) return "The company has not the cash for that."; return 0; }
static long long ct_omost(const Dsr *d, int a, int b, int put, int m) { long long n = 0; while (n < 10 && !ct_owhy(d, a, b, put, m, ct_oprice(d, b, m), (n + 1) * ct_opt1(d, b))) n++; return n; }
/* closing part of an option: cut the slot down to the part, close it, then put the rest back in the same slot */
typedef struct { long long q, m, c, q0, m0, c0; } CtRest;
static CtRest ct_cut(Dsr *d, int s, long long part) {
    CtRest z; memset(&z, 0, sizeof z); z.q0 = d->copt[s].qty; z.m0 = d->copt[s].mark; z.c0 = d->copt[s].cost; long long all = llabs(z.q0); if (!part || part >= all) return z;
    long long way = z.q0 < 0 ? -1 : 1, m = dsr_part(d, llabs(z.m0), part, all) * (z.m0 < 0 ? -1 : 1), c = dsr_part(d, llabs(z.c0), part, all) * (z.c0 < 0 ? -1 : 1);
    z.q = z.q0 - way * part; z.m = z.m0 - m; z.c = z.c0 - c; d->copt[s].qty = way * part; d->copt[s].mark = m; d->copt[s].cost = c; return z; }
static void ct_rest(Dsr *d, int s, const CtRest *z) { if (!z->q) return; d->copt[s].on = 1; d->copt[s].qty = z->q; d->copt[s].mark = z->m; d->copt[s].cost = z->c; }
static int ct_oheld(const Dsr *d, int a, long long s) { return s >= 0 && s < DSR_NCOPT && d->copt[s].on && d->copt[s].by == a && d->copt[s].qty < 0; }

/* futures: the desk lots of the hedges, without their rule on industries */
static const char *ct_fwhy(const Dsr *d, int a, int k, long long q) {
    const char *w = ct_who(d, a); if (w) return w; const DsrCo *A = &d->co[a]; if (k < 0 || k >= DSR_NFUT || !q || llabs(q) > 1000000) return "No such order.";
    long long was = d->hg[a][k], now = was + q; if (llabs(now) <= llabs(was) && (now >= 0) == (was >= 0)) return 0;      /* cutting a position is always allowed */
    long long value = dsr_hvalue(d, a) + (llabs(now) - llabs(was)) * dsr_hlot(d, k), fee = llabs(q) * dsr_hlot(d, k) * d->fee / 1000;
    if (d->hdue[a]) return "It still owes on an earlier loss."; if (value * 2 > A->book * A->shares) return "Its futures may be worth at most half its net worth.";
    if (A->cash < value / 10 + fee) return "The company has not the cash for the margin."; return 0; }
/* goods in store, and government bonds (5 long, 6 short; one is 1000.00 of par) */
static const char *ct_gwhy(const Dsr *d, int a, int k, long long q) {
    const char *w = ct_who(d, a); if (w) return w; if (k < 0 || k >= DSR_NA || !q || llabs(q) > 1000000000LL) return "No such order.";
    if (q < 0) return d->cg[a][k] < -q ? "It does not hold that much." : 0;
    return d->co[a].cash < dsr_cost(d, q, d->ap[k]) ? "The company has not the cash for that." : 0; }
/* the largest order that passes; way 1 buys, -1 sells */
static long long ct_most(const Dsr *d, int a, int fut, int k, int way) {
    if (!fut && way < 0) return d->cg[a][k]; long long lo = 0, hi = fut ? 1000000 : 1000000000LL;
    while (lo < hi) { long long m = lo + (hi - lo + 1) / 2; if (fut ? !ct_fwhy(d, a, k, way * m) : !ct_gwhy(d, a, k, m)) lo = m; else hi = m - 1; } return lo; }
static void ct_gtrade(Dsr *d, int a, int k, long long q) {
    DsrCo *A = &d->co[a]; long long px = d->ap[k], fee = llabs(q) * px * d->fee / 1000;
    if (q > 0) { fee = dsr_cost(d, q, px) - q * px; dsr_avgpx(&d->cgb[a][k], d->cg[a][k], q, px); d->cg[a][k] += q; dsr_cocash(A, -q * px - fee); ct_book(d, a, -fee); return; }
    long long gain = -q * (px - d->cgb[a][k]) - fee; d->cg[a][k] += q; dsr_cocash(A, -q * px - fee); ct_book(d, a, -fee); ct_tax(d, a, gain); if (!d->cg[a][k]) d->cgb[a][k] = 0; }
/* before a company is closed: everything is sold */
static void dsr_ctsell(Dsr *d, int a) { for (int k = 0; k < DSR_NA; k++) if (d->cg[a][k] > 0) ct_gtrade(d, a, k, -d->cg[a][k]); }
/* into another company, at what it is worth: the net worth goes along with the rest */
static void dsr_ctmove(Dsr *d, int a, int b) { for (int k = 0; k < DSR_NA; k++) if (d->cg[b][k] > 0) { dsr_avgpx(&d->cgb[a][k], d->cg[a][k], d->cg[b][k], d->cgb[b][k]); d->cg[a][k] += d->cg[b][k]; d->cg[b][k] = d->cgb[b][k] = 0; } }
/* the monthly bill for goods in store, and spoiled grain, at your own rates */
static void dsr_ctmonth(Dsr *d) {
    for (int a = 0; a < d->n; a++) { DsrCo *A = &d->co[a]; if (!A->shares) { memset(d->cg[a], 0, sizeof d->cg[a]); continue; }
        for (int k = 5; k < DSR_NA; k++) if (d->cg[a][k] > 0) { long long in = d->cg[a][k] * dsr_kind[k].base * dsr_kind[k].coupon / 1200; dsr_cocash(A, in); ct_book(d, a, in); ct_tax(d, a, in); }      /* interest, taxed as income */
        for (int k = 0; k < 5; k++) { if (d->cg[a][k] <= 0) continue;
            long long fee = (d->cg[a][k] * dsr_store[k] + d->cg[a][k] * d->ap[k] * 3 / 100) / 12;
            if (A->cash < fee) { char msg[128]; snprintf(msg, sizeof msg, "%s cannot pay for storage and sells its %s.", A->tick, dsr_kind[k].name); ct_gtrade(d, a, k, -d->cg[a][k]); dsr_say(d, msg); continue; }
            dsr_cocash(A, -fee); ct_book(d, a, -fee); A->taxloss += fee;
            if (k >= 3 && (d->month * 7 + k + d->seed) % 6 == 0) { long long lost = d->cg[a][k] * 2 / 100; if (lost > 0) { d->cg[a][k] -= lost; ct_book(d, a, -lost * d->ap[k]); A->taxloss += lost * d->cgb[a][k]; } } } } }

static int ct_row(Dsr *d, const char *ln) {
    char at[12], bt[12], ty; long long m, st, px, q; int s, k;
    if (sscanf(ln, "COPT|%11[^|]|%11[^|]|%c|%lld|%lld|%lld|%lld", at, bt, &ty, &m, &st, &px, &q) == 7) {
        int a = dsr_find(d, at), b = dsr_find(d, bt); if (a < 0 || b < 0 || st <= 0 || ct_owhy(d, a, b, ty == 'P', (int)m, px, q)) return 1;
        s = 0; while (d->copt[s].on) s++; long long fee = q * px * d->fee / 1000; dsr_cocash(&d->co[a], -q * px - fee); ct_book(d, a, -fee);
        d->copt[s].on = 1; d->copt[s].by = a; d->copt[s].co = b; d->copt[s].put = ty == 'P'; d->copt[s].strike = st; d->copt[s].qty = -q; d->copt[s].exp = d->month + m; d->copt[s].mark = -q * px; d->copt[s].cost = q * px + fee;
        snprintf(d->last, sizeof(d->last), "%s buys %s options on %s.", at, ty == 'P' ? "put" : "call", bt); return 1; }
    if (q = 0, sscanf(ln, "COPTS|%d|%lld", &s, &q) >= 1) {
        int a = s >= 0 && s < DSR_NCOPT ? d->copt[s].by : -1; if (a < 0 || !ct_oheld(d, a, s) || ct_who(d, a) || q < 0 || q > -d->copt[s].qty) return 1;
        CtRest z = ct_cut(d, s, q); long long v = -dsr_coval(d, s), fee = v * d->fee / 1000; int b = d->copt[s].co; dsr_cclose(d, s, -v); ct_rest(d, s, &z); dsr_cocash(&d->co[a], -fee); ct_book(d, a, -fee);
        snprintf(d->last, sizeof(d->last), "%s sells its options on %s for %lld.%02lld.", d->co[a].tick, d->co[b].tick, v / 100, v % 100); return 1; }
    if (q = 0, sscanf(ln, "CBKS|%d|%lld", &s, &q) >= 1) {      /* buys back an option it sold: that slot, not the oldest */
        int a = s >= 0 && s < DSR_NCOPT ? d->copt[s].by : -1; if (a < 0 || !d->copt[s].on || d->copt[s].qty <= 0 || !d->co[a].shares || !dsr_control(d, &d->co[a]) || q < 0 || q > d->copt[s].qty) return 1;
        CtRest z = ct_cut(d, s, q); long long v = dsr_coval(d, s), fee = v * d->fee / 1000; if (d->co[a].cash < v + fee) { if (z.q) { d->copt[s].qty = z.q0; d->copt[s].mark = z.m0; d->copt[s].cost = z.c0; } return 1; } int b = d->copt[s].co; dsr_cclose(d, s, v); ct_rest(d, s, &z); dsr_cocash(&d->co[a], -fee); ct_book(d, a, -fee);
        snprintf(d->last, sizeof(d->last), "%s buys back its options on %s for %lld.%02lld.", d->co[a].tick, d->co[b].tick, v / 100, v % 100); return 1; }
    if (sscanf(ln, "CHT|%11[^|]|%d|%lld", at, &k, &q) == 3) { int a = dsr_find(d, at); if (a < 0 || ct_fwhy(d, a, k, q)) return 1; dsr_htrade(d, a, k, q);
        snprintf(d->last, sizeof(d->last), "%s %s %lld lot(s) of %s futures.", at, q > 0 ? "buys" : "sells", llabs(q), dsr_kind[k].name); return 1; }
    if (sscanf(ln, "CGOOD|%11[^|]|%d|%lld", at, &k, &q) == 3) { int a = dsr_find(d, at); if (a < 0 || ct_gwhy(d, a, k, q)) return 1; ct_gtrade(d, a, k, q);
        snprintf(d->last, sizeof(d->last), "%s %s %lld %s %s.", at, q > 0 ? "buys" : "sells", llabs(q), k > 4 ? "of the" : "units of", dsr_kind[k].name); return 1; }
    return 0; }
