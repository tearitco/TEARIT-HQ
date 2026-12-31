/* dsr_trade.h - trades that are explained before they are made (2026-12-29). Included once by dsr_core.h, just before dsr_load.
 * tr_plan() works out one order from its verb at today's prices: the ledger row it would write, the words of the confirm window, or why it is refused.
 * dsr_op writes ASK|<verb> for a button that asks first; the window (report okask) shows the plan; Yes works it out again and writes the row.
 * tr_row() replays the rows below. An older ledger has none of them, so it replays as it did.
 *   TBUY|SYM|shares|price     your buy: a tender offer when you and your companies would pass 5%; what cash lacks is borrowed
 *   OPTN|SYM|C or P|months|strike|premium|shares     an option bought (+) or sold short (-), up to 24 months, at a strike you chose
 *   OPTE|n|shares             option n exercised: stock changes hands          OPTS|n|shares   part of option n sold or bought back
 *   FUTM|good|contracts|price|quarters     a futures contract that ends 0 to 3 quarters after this one
 *   CTRD|A|B|shares|price     company A buys (+) or sells (-) stock of B with its own cash
 *   SWAPN|SYM|kind|receives|notional|rate|wait|months     PTAX|cents   prepaid income tax
 *   SWFORM|0 to 4             the next choice on the swap form
 *   CSYM|SYM|b or s           the stock a company is about to trade
 *   TSELL|SYM|shares|price    your sale: it lowers the price, more for more shares
 *   ASK|verb                  a question on screen */
#include <stdarg.h>
typedef struct { char title[80], ln[12][128], why[128], row[200]; int n, kind; } TrPlan;      /* kind: 0 yes or no, 1 the sweep question, 2 an offer to accept or reject */
static const char *tr_m(long long v) { static char b[32][32]; static int k; char *s = b[k = (k + 1) % 32]; snprintf(s, 32, "%s%lld.%02lld", v < 0 ? "-" : "", llabs(v) / 100, llabs(v) % 100); return s; }
static const char *tr_when(long long month) { static const char *const m[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}; static char b[32][16]; static int k; char *s = b[k = (k + 1) % 32]; snprintf(s, 16, "%s %lld", m[month % 12], 2027 + month / 12); return s; }
static void tr_l(TrPlan *p, const char *f, ...) { if (p->n >= 12) return; va_list a; va_start(a, f); vsnprintf(p->ln[p->n++], 128, f, a); va_end(a); }
static void tr_no(TrPlan *p, const char *f, ...) { va_list a; va_start(a, f); vsnprintf(p->why, sizeof p->why, f, a); va_end(a); }

static long long tr_of(long long a, long long b, long long c) { return (long long)((__int128)a * b / c); }
/* more money than the desk can count without error */
static int tr_big(long long q, long long px) { return (__int128)q * px * 20 > 9000000000000000000LL; }

/* ---- what a buy costs ---- */
/* your shares of b and those of the companies you control: the 5% of a tender offer counts all of them */
static long long tr_mine(const Dsr *d, int b) { long long v = d->co[b].held; for (int i = 0; i < d->n; i++) if (i != b && d->co[i].own[b] && dsr_control(d, &d->co[i])) v += d->co[i].own[b]; return v; }
static int tr_tender(const Dsr *d, int b, long long q) { return d->co[b].kind != 3 && (tr_mine(d, b) + q) * 100 > d->co[b].shares * 5; }
/* Every buy pushes the price up and every sale down, by 0.2% for each 1% of the company, so that trading back and forth cannot lift what you hold.
 * The reference help says only that there is a push; the size is OURS. up = 1 rounds against you. */
static long long tr_move(const DsrCo *c, long long q, int up) { __int128 v = (__int128)c->price * q, by = 5LL * (c->shares > 0 ? c->shares : 1); return (long long)((v + (up ? by - 1 : 0)) / by); }
/* Over 5% held the premium is that of dsr_offerpx, at least 5%. Up to 5% you pay the pushed price. Fund shares cost the market price and 1%, with no tender offer (reference text). */
static long long tr_buypx(const Dsr *d, int b, long long q) {
    const DsrCo *c = &d->co[b]; long long px;
    if (d->rules >= 10) return tr_tender(d, b, q) ? or_tender(d, c, 0, q) : or_open(d, c, q);
    if (c->kind == 3) return c->price + (c->price + 99) / 100;
    if (tr_tender(d, b, q)) { px = dsr_offerpx(c, q, d->level); if (px > c->price) return px; return c->price + c->price * (50 + (d->level > 1 ? (d->level - 1) * 20 : 0)) / 1000; }
    return c->price + tr_move(c, q, 1); }
static void tr_push(Dsr *d, int b, long long q, long long px) { DsrCo *c = &d->co[b]; if (c->kind == 3) return; if (d->rules >= 10) { c->price = or_half(c, or_bp(c, q), px); return; } long long up = tr_move(c, q, 0), half = (px - c->price) / 2; c->price += tr_tender(d, b, 0) && up > half ? half : up; }
/* a sale is made at the price it leaves behind, at least 80% of the market; a fund sells at its asset value */
static long long tr_sellold(const DsrCo *c, long long q);
static long long tr_sellpx(const Dsr *d, const DsrCo *c, long long q, long long *after) { long long to; if (!after) after = &to; if (d->rules >= 10) return or_sell(d, c, q, 0, after); *after = tr_sellold(c, q); return *after; }
static long long tr_sellold(const DsrCo *c, long long q) { if (c->kind == 3) return c->price; long long by = tr_move(c, q, 1), top = c->price / 5; if (by > top) by = top; return c->price - by > 0 ? c->price - by : 1; }
/* Can cost be paid from cash and credit? What the bank lends must fit the line as it is after the trade; value is what the thing bought counts for. */
static int tr_can(const Dsr *d, long long cost, long long value) { if (cost <= d->cash) return 1; long long w = dsr_worth(d) - cost + value; return w > 0 && d->debt + cost - d->cash <= w * d->limit / 100; }
static int tr_canbuy(const Dsr *d, int b, long long q) { return tr_can(d, or_cost(d, q, tr_buypx(d, b, q)), q * d->co[b].price); }
/* the most shares cash alone (credit 0) or cash and credit pays for */
static long long tr_most(const Dsr *d, int b, int credit) {
    long long lo = 0, hi = dsr_public(&d->co[b]); if (hi < 0) hi = 0;
    while (lo < hi) { long long m = (lo + hi + 1) / 2; if (credit ? tr_canbuy(d, b, m) : or_cost(d, m, tr_buypx(d, b, m)) <= d->cash) lo = m; else hi = m - 1; }
    return lo; }
static long long tr_buyqty(const Dsr *d, int b, int pct) { if (!pct) return tr_most(d, b, 0); long long q = d->co[b].shares * pct / 100, left = dsr_public(&d->co[b]); if (left < 0) left = 0; return q < left ? q : left; }
static const char *tr_borrowed(const Dsr *d, long long cost) { static char t[96]; if (cost <= d->cash) return NULL; snprintf(t, sizeof t, "Your cash is %s. You must borrow %s.", tr_m(d->cash), tr_m(cost - d->cash)); return t; }
/* what one more gain adds to this year's income tax */
static long long tr_tax(const Dsr *d, long long gain, long long since) { static Dsr t; t = *d; long long was = dsr_incometax(&t); t = *d; dsr_gain(&t, gain, since); return dsr_incometax(&t) - was; }

/* The year in a government bond's name: 30 and 10 years on, moved up every five years. OURS: the desk always trades the current issue. */
static inline int tr_bondyear(const Dsr *d, int k) { int y = 2027 + (int)(d->month / 12); return y - y % 5 + (k == 5 ? 30 : 10); }

/* ---- options ---- */
static long long tr_prem(long long price, long long strike, int put, long long m) {
    long long in = put ? strike - price : price - strike, gap = llabs(in), tv = dsr_tvl(price, m); tv = gap * 4 >= price ? 0 : tr_of(tv, price - gap * 4, price ? price : 1); return (in > 0 ? in : 0) + tv; }
/* q shares: + bought, - sold short. The same rules for the button and for the replayed row. */
static const char *tr_optwhy(const Dsr *d, int b, int put, long long m, long long strike, long long q) {
    const DsrCo *c = &d->co[b]; long long pr = tr_prem(c->price, strike, put, m), n = llabs(q), have = 0, tied = 0; int room = 0;
    if (!c->shares || m < 1 || m > 24 || strike <= 0 || !q) return "No options are offered.";
    if (c->price < 500 || c->price > 100000) return "Options trade only on stock from 5.00 to 1000.00.";
    if (pr <= 0) return "No options are offered at that strike price.";
    for (int i = 0; i < DSR_NOPT; i++) { if (!d->opt[i].on) { room = 1; continue; } if (d->opt[i].co != b) continue; long long k = d->opt[i].qty; if (d->opt[i].put == put && (k > 0) == (q > 0)) have += llabs(k); if (d->opt[i].put ? k > 0 : k < 0) tied += llabs(k); }
    if (have + n > c->shares / 10) return "Options are limited to a tenth of the shares.";
    if (!room) return "You already have too many options open.";
    if (dsr_control(d, c) && put == (q > 0) && tied + n > c->held) return q > 0 ? "You control it: puts only against stock you hold yourself." : "You control it: sell calls only against stock you hold yourself.";
    if (q > 0) { if (!tr_can(d, dsr_cost(d, n, pr), (put ? strike > c->price ? strike - c->price : 0 : c->price > strike ? c->price - strike : 0) * n)) return "Not enough cash or credit for those options."; }
    else if (dsr_shortopts(d) + n * pr > 2 * dsr_adjworth(d)) return "Your short options would pass twice your net worth.";
    return NULL; }
/* 1% of the shares, or what the Amount button says of the tenth that is allowed */
static long long tr_optq(const Dsr *d, int b, int put, int buy) {
    const DsrCo *c = &d->co[b]; long long q = c->shares / 100 > 0 ? c->shares / 100 : 1, left = c->shares / 10; if (d->amt == 5) return d->typed;
    for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on && d->opt[i].co == b && d->opt[i].put == put && (d->opt[i].qty > 0) == buy) left -= llabs(d->opt[i].qty);
    if (d->amt && left > q) { q = dsr_amount(d, q, left); if (q > left) q = left; } return q; }
static int tr_oldest(const Dsr *d, int b, int put, int back) { int n = -1; for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on && d->opt[i].co == b && d->opt[i].put == put && (back ? d->opt[i].qty < 0 : d->opt[i].qty > 0) && (n < 0 || d->opt[i].exp < d->opt[n].exp)) n = i; return n; }
/* The help: you may not gain control of a company if that would give you too large a part of an industry, its own or one of a company it controls. q shares of b
 * for you (a < 0) or for company a. It bars only joining two or more companies of one industry; the limit is the merger one (OURS). NULL = allowed. */
static int dsr_nstocks(const Dsr *d, int who);
static const char *dsr_trustbar(const Dsr *cd, int a, int b, long long q) {
    static char no[128]; Dsr *d = (Dsr *)cd; DsrCo *B = &d->co[b]; if (q <= 0 || dsr_control(d, B)) return NULL;
    int had[DSR_MAX]; for (int i = 0; i < d->n; i++) { had[i] = dsr_control(d, &d->co[i]) && d->co[i].shares; }
    long long *own = a < 0 ? &B->held : &d->co[a].own[b]; const char *r = NULL; *own += q;
    for (int i = 0; i < d->n && !r; i++) { const DsrCo *c = &d->co[i]; if (had[i] || c->kind || !c->shares || !dsr_control(d, c)) continue;
        long long all = 0, mine = 0, was = 0; int before = 0; for (int j = 0; j < d->n; j++) { const DsrCo *m = &d->co[j]; if (!m->shares || m->kind || strcmp(m->ind, c->ind)) continue; all += m->sales; if (had[j]) { before = 1; was += m->sales; } if (had[j] || dsr_control(d, m)) mine += m->sales; }
        if (before && all > 0 && mine * 100 / all > dsr_trustlimit(d, a, i, (int)(was * 100 / all))) { snprintf(no, sizeof no, "Antitrust: control would give you %lld%% of the %s industry.", mine * 100 / all, c->ind); r = no; } }
    *own -= q; return r; }
/* Exercise by hand: as dsr_exercise does at the end, but whatever the setting says, and for a part if you like. */
static const char *tr_exwhy(const Dsr *d, int n, long long q) {
    const DsrCo *c = &d->co[d->opt[n].co]; long long k = d->opt[n].strike;
    if (d->opt[n].qty <= 0 || q <= 0 || q > d->opt[n].qty) return "You hold no such option.";
    if (!dsr_intrinsic(d, n)) return "That option is not in the money.";
    if (d->opt[n].put) return c->held < q ? "You can sell only stock you own. You hold fewer shares than that." : NULL;
    if (c->shorted) return "Cover your short position in this stock first.";
    if (!c->held && dsr_nstocks(d, -1) >= 15) return "Nobody may hold more than 15 different stocks.";
    { const char *t = dsr_trustbar(d, -1, d->opt[n].co, q); if (t) return t; }
    if (c->held + dsr_botheld(c) + q >= c->shares) return "Too few shares are held by the public to deliver that many.";
    if (!tr_can(d, k * q, c->price * q - dsr_optval(d, n) * q / d->opt[n].qty)) return "Not enough cash or credit to pay for the stock.";
    return NULL; }
static void tr_part(Dsr *d, int n, long long q) { long long had = llabs(d->opt[n].qty), c = d->opt[n].cost * q / had; d->opt[n].cost -= c; d->opt[n].qty += d->opt[n].qty > 0 ? -q : q; if (!d->opt[n].qty) d->opt[n].on = 0; }

/* ---- futures. k is the commodity, DSR_NFUT the stock index; m is how many quarters after this one the contract ends ---- */
#define TR_FMAX 100      /* contracts in one order */
#define TR_FALL 500      /* and in all, yours and your companies': the reference allows five orders' worth */
static long long tr_later(const Dsr *d, int k) { return d->fd[k][0] + d->fd[k][1] + d->fd[k][2]; }
static long long tr_pos(const Dsr *d, int k, int m) { return k == DSR_NFUT ? d->ixn : m ? d->fd[k][m - 1] : d->fu[k] - tr_later(d, k); }
static const char *tr_fname(int k) { return k == DSR_NFUT ? "Stock Index" : dsr_kind[k].name; }
static long long tr_fval(const Dsr *d, int k) { return k == DSR_NFUT ? DSR_IXMUL * dsr_econ(d, 0) : dsr_contract(k) * d->ap[k]; }
/* How many of want contracts the cash carries: the fee, 3% more past ten contracts, and 5% margin on every one, exactly as the rows are filled. */
static long long tr_fill(const Dsr *d, int k, int m, int sign, long long want, long long *fees, long long *extra) {
    long long val = tr_fval(d, k), net = k == DSR_NFUT ? d->ixn : d->fu[k], pos = tr_pos(d, k, m), cash = d->cash, other = dsr_fumargin(d) - (llabs(net) * val) / 20, done = 0; *fees = *extra = 0;
    for (; done < want; done++) { int opening = pos * sign >= 0; long long over = opening && net * sign >= 10 ? val * 3 / 100 : 0, fee = val * d->fee / 1000 + over;
        if (cash < fee + (opening ? val / 20 + other + llabs(net) * val / 20 : 0)) break;
        cash -= fee; *fees += fee - over; *extra += over; net += sign; pos += sign; }
    return done; }
/* A credit rating for you, from your debt against your net worth. The reference shows one; these steps are OURS. */
static const char *tr_rating(const Dsr *d) { long long w = dsr_worth(d); if (d->rules >= 9) return cr_name[w <= 0 ? 1 : cr_ratio((long long)((__int128)d->debt * 1000 / w))]; return w <= 0 || d->debt * 4 > w * 3 ? "BB" : d->debt * 2 > w ? "BBB" : d->debt * 4 > w ? "A" : "AAA"; }
static int tr_low(const Dsr *d) { long long w = dsr_worth(d); return d->rules >= 9 ? w <= 0 || d->debt > w : !strcmp(tr_rating(d), "BB"); }
static long long tr_fheld(const Dsr *d, int k) { long long v = k == DSR_NFUT ? llabs(d->ixn) : llabs(d->fu[k]); if (k < DSR_NFUT) for (int i = 0; i < d->n; i++) if (d->hg[i][k] && dsr_control(d, &d->co[i])) v += llabs(d->hg[i][k]) / 10; return v; }
/* the quarter's end: contracts for later quarters stay, one quarter nearer; keep[] is given back after the others have been settled */
static void tr_fquarter(Dsr *d, long long *keep) {
    for (int k = 0; k < DSR_NFUT; k++) { keep[k] = tr_later(d, k); d->fu[k] -= keep[k]; }
    if (d->rules >= 3 && d->ixn) { dsr_ixmark(d); d->ixn = 0; snprintf(d->last, sizeof d->last, "Stock index futures expire and settle in cash."); dsr_note(d); } }
static void tr_fkeep(Dsr *d, const long long *keep) { for (int k = 0; k < DSR_NFUT; k++) { d->fu[k] = keep[k]; d->fd[k][0] = d->fd[k][1]; d->fd[k][1] = d->fd[k][2]; d->fd[k][2] = 0; } }

/* ---- a company trading stock with its own cash ---- */
static const char *tr_cowhy(const Dsr *d, int a, int b, long long q) {      /* q: + buys, - sells */
    const DsrCo *A = &d->co[a], *B = &d->co[b]; static char t[120];
    if (a == b) return "A company cannot buy its own stock here. LBO and Greenmail do that.";
    if (!A->shares || !B->shares || !dsr_control(d, A)) return "You need control of the company that trades.";
    if (q < 0) { if (A->own[b] <= 0) return "It holds none of that stock."; if (-q > A->own[b]) { snprintf(t, sizeof t, "It holds only %lld shares.", A->own[b]); return t; } return NULL; }
    if (!q) return "Not enough cash in the company for one share.";
    if (q > dsr_public(B)) { snprintf(t, sizeof t, "Only %lld shares are on offer.", dsr_public(B) > 0 ? dsr_public(B) : 0); return t; }
    if (A->cash < or_cost(d, q, tr_buypx(d, b, q))) return "The buying company has not the cash.";
    if (A->kind) { long long v = q * B->price; for (int i = 0; i < d->n; i++) v += A->own[i] * d->co[i].price; if (v * 2 > A->book * A->shares) return "A bank or insurer may keep at most half its net worth in stocks."; }
    return NULL; }
static long long tr_comost(const Dsr *d, int a, int b) { long long lo = 0, hi = dsr_public(&d->co[b]); if (hi < 0) hi = 0; while (lo < hi) { long long m = (lo + hi + 1) / 2; if (or_cost(d, m, tr_buypx(d, b, m)) <= d->co[a].cash) lo = m; else hi = m - 1; } return lo; }
static void tr_coplan(const Dsr *d, int a, int b, long long q, TrPlan *p) {
    const char *no = tr_cowhy(d, a, b, q); if (no) { tr_no(p, "%s", no); return; }
    const DsrCo *A = &d->co[a], *B = &d->co[b]; long long n = llabs(q), px = q > 0 ? tr_buypx(d, b, n) : tr_sellpx(d, B, n, NULL), total = q > 0 ? or_cost(d, n, px) : or_got(d, n, px);
    snprintf(p->title, sizeof p->title, "%s %s %s: CONFIRM", A->tick, q > 0 ? "BUYS" : "SELLS", B->tick);
    tr_l(p, "%s %s %lld shares of %s.", A->name, q > 0 ? "buys" : "sells", n, B->name);
    if (q > 0 && tr_tender(d, b, n)) tr_l(p, "You and your companies would pass 5%%: a public tender offer.");
    tr_l(p, "Market %s. Its price %s.", tr_m(B->price), tr_m(px)); if (d->rules >= 10) tr_l(p, "%s %s in all.", q > 0 ? "It pays" : "It receives", tr_m(total)); else tr_l(p, "Commission %s. %s %s.", tr_m(llabs(total - n * px)), q > 0 ? "It pays" : "It receives", tr_m(total));
    tr_l(p, "%s has %s in cash.", A->tick, tr_m(A->cash)); tr_l(p, "Go ahead?");
    snprintf(p->row, sizeof p->row, "CTRD|%s|%s|%lld|%lld", A->tick, B->tick, q, px); }

/* ---- interest rate swaps on terms you choose ---- */
static const int tr_swpct[8] = {25, 50, 100, 200, 500, 1000, 2500, 10000};      /* notional as a percent of the company's net worth */
static const char *tr_swname(int k) { return k == 'l' ? "Long Bond Rate" : k == 's' ? "Short Bond Rate" : "Prime Rate"; }
static long long tr_swsize(const Dsr *d, const DsrCo *c, int n) { long long w = c->book * c->shares; return n >= 8 ? d->typed * 100 : w * tr_swpct[n] / 100; }
static int tr_swwait(const Dsr *d, int a) { return (int)(3 - d->month % 3 + 3 * (a - 1)); }      /* month ends to let pass before the first payment */

static long long tr_taxcap(const Dsr *d) { long long w = dsr_worth(d) / 5, h = d->cash + dsr_room(d), a = w < h ? w : h; return a > 0 ? a : 0; }      /* reference help: cash and credit, or a fifth of net worth */
static long long tr_shortmost(const Dsr *d, const DsrCo *c) { long long m = dsr_shortroom(d, c), by = c->price > 0 ? (dsr_worth(d) * 2 - dsr_shortval(d)) / c->price : 0; if (by < m) m = by; return m > 0 ? m : 0; }

/* 1 = this verb is one of ours and p is filled in: p->why if it is refused, else p->row */
static int tr_plan(const Dsr *d, const char *v, TrPlan *p) {
    const DsrCo *c = &d->co[d->pick]; int x, y, z, w, pct; long long n, m, k; char s1, s2, tail; const char *no; memset(p, 0, sizeof *p);
    /* your own stock buys */
    if (sscanf(v, "buyn-%lld%c", &n, &tail) == 1 || sscanf(v, "buy-%d%c", &pct, &tail) == 1) {
        long long left = dsr_public(c), q, px, cost; int typed = v[3] == 'n'; if (left < 0) left = 0; q = typed ? n : tr_buyqty(d, d->pick, pct);
        if (!c->shares) tr_no(p, "This company is no longer traded."); else if (c->shorted) tr_no(p, "You are short this stock. Cover the short before you buy it.");
        else if (typed && q > left) tr_no(p, "Only %lld shares are on offer.", left); else if (q <= 0) tr_no(p, left ? "Not enough cash for one share." : "No shares are on offer.");
        else if (tr_big(q, tr_buypx(d, d->pick, q))) tr_no(p, "That is too large for one order. Buy a part at a time.");
        else if (!tr_canbuy(d, d->pick, q)) { long long most = tr_most(d, d->pick, 1); if (most) tr_no(p, "Your cash and credit buy at most %lld shares.", most); else tr_no(p, "Not enough cash or credit for that buy."); }
        if (p->why[0]) return 1;
        px = tr_buypx(d, d->pick, q); cost = or_cost(d, q, px); long long gap = (px - c->price) * 1000 / c->price;
        snprintf(p->title, sizeof p->title, "BUY %s: CONFIRM", c->tick);
        if (tr_tender(d, d->pick, q)) { tr_l(p, "Public tender offer for %lld shares.", q); tr_l(p, "You and your companies would hold over 5%%."); } else tr_l(p, "Buy %lld shares on the open market.", q);
        tr_l(p, "Market %s.", tr_m(c->price)); tr_l(p, "Your price %s: %lld.%lld%% over the market.", tr_m(px), gap / 10, gap % 10);
        if (c->kind == 3) { tr_l(p, "Fund shares cost 1%% more. No tender offer is needed."); if ((tr_mine(d, d->pick) + q) * 100 > c->shares * 15) tr_l(p, "Past 15%% in one hand a fund can lose its tax exemption."); }
        if (d->rules >= 10) tr_l(p, "You pay %s in all.", tr_m(cost)); else tr_l(p, "Commission %s. You pay %s in all.", tr_m(cost - q * px), tr_m(cost)); if (tr_borrowed(d, cost)) tr_l(p, "%s", tr_borrowed(d, cost));
        tr_l(p, "Go ahead?"); snprintf(p->row, sizeof p->row, "TBUY|%s|%lld|%lld", c->tick, q, px); return 1; }
    if (sscanf(v, "selln-%lld%c", &n, &tail) == 1 || sscanf(v, "sell-%d%c", &pct, &tail) == 1) {
        long long q = v[4] == 'n' ? n : c->held * pct / 100, px, got, gain, tax; int lng;
        if (!c->held) tr_no(p, "You hold no shares of this company."); else if (q <= 0) tr_no(p, "That part of your %lld shares is less than one share.", c->held); else if (q > c->held) tr_no(p, "You hold only %lld shares.", c->held); else if (tr_big(q, c->price)) tr_no(p, "That is too large for one order. Sell a part at a time.");
        if (p->why[0]) return 1;
        px = tr_sellpx(d, c, q, NULL); got = or_got(d, q, px); gain = got - tr_of(c->paid, q, c->held); lng = d->month - c->since > 12; tax = tr_tax(d, gain, c->since); long long gap = (c->price - px) * 1000 / c->price;
        snprintf(p->title, sizeof p->title, "SELL %s: CONFIRM", c->tick); tr_l(p, "Sell %lld of your %lld shares.", q, c->held); tr_l(p, "Market %s.", tr_m(c->price));
        if (px < c->price) tr_l(p, "Your price %s: %lld.%lld%% under the market.", tr_m(px), gap / 10, gap % 10); else tr_l(p, "Your price %s.", tr_m(px));
        if (d->rules >= 10) tr_l(p, "You receive %s in all.", tr_m(got)); else tr_l(p, "Commission %s. You receive %s.", tr_m(q * px - got), tr_m(got)); tr_l(p, "%s of %s, %s term.", gain < 0 ? "A loss" : "A gain", tr_m(llabs(gain)), lng ? "long" : "short");
        if (tax > 0) tr_l(p, "Capital gains tax on it: about %s.", tr_m(tax)); else tr_l(p, "No capital gains tax is expected on it.");
        { static Dsr t; int had = dsr_control(d, c); if (had) { t = *d; t.co[d->pick].held -= q; if (!dsr_control(&t, &t.co[d->pick])) tr_l(p, "You would lose control of %s.", c->tick); } }
        tr_l(p, "Go ahead?"); snprintf(p->row, sizeof p->row, "TSELL|%s|%lld|%lld", c->tick, q, px); return 1; }
    /* short selling: short is the Amount button's size, short-25 a part of the most allowed, shortn-7 a typed count */
    if (!strcmp(v, "short") || sscanf(v, "shortn-%lld%c", &n, &tail) == 1 || sscanf(v, "short-%d%c", &pct, &tail) == 1) {
        long long most = tr_shortmost(d, c), q = v[5] == 'n' ? n : v[5] ? most * pct / 100 : d->amt == 5 ? d->typed : d->lot; if (!v[5] && d->amt && d->amt != 5 && most > q) { q = dsr_amount(d, d->lot, most); if (q > most) q = most; }
        if (!c->shares) tr_no(p, "This company is no longer traded."); else if (dsr_control(d, c)) tr_no(p, "You control this company, so you may not sell it short."); else if (c->held) tr_no(p, "You own this stock. Sell what you own before you go short.");
        else if (c->price < 500) tr_no(p, "Stock under 5.00 cannot be borrowed.");      /* the reference refuses penny stock; 5.00, its option limit, is OURS here */
        else if (dsr_shortroom(d, c) <= 0) tr_no(p, "No more of this stock can be borrowed."); else if (most <= 0) tr_no(p, "Your net worth must be half of what you short."); else if (q > most) tr_no(p, "You can sell at most %lld more shares short.", most); else if (q <= 0) tr_no(p, "That is less than one share.");
        if (p->why[0]) return 1;
        long long fee = q * c->price * d->fee / 1000; snprintf(p->title, sizeof p->title, "SELL %s SHORT: CONFIRM", c->tick); if (d->rules >= 10) tr_l(p, "Market %s.", tr_m(c->price));
        tr_l(p, "Borrow %lld shares and sell them at %s.", q, tr_m(d->rules >= 10 ? or_short(d, c, q) : c->price)); if (d->rules >= 10) tr_l(p, "Sale %s, held by your broker.", tr_m(q * or_short(d, c, q))); else tr_l(p, "Sale %s, held by your broker. Commission %s.", tr_m(q * c->price), tr_m(fee)); if (c->shorted) tr_l(p, "You are already short %lld.", c->shorted);
        tr_l(p, "You gain if the price falls and lose if it rises."); tr_l(p, "A loss on a short has no upper limit."); tr_l(p, "Are you sure?"); snprintf(p->row, sizeof p->row, "SHORT|%s|%lld", c->tick, q); return 1; }
    if (!strcmp(v, "cover") || sscanf(v, "covern-%lld%c", &n, &tail) == 1 || sscanf(v, "cover-%d%c", &pct, &tail) == 1) {
        long long q = v[5] == 'n' ? n : v[5] ? c->shorted * pct / 100 : dsr_amount(d, d->lot, c->shorted); if (!v[5] && d->amt != 5 && q > c->shorted) q = c->shorted;
        if (!c->shorted) tr_no(p, "You are not short this company."); else if (q > c->shorted) tr_no(p, "You are short only %lld shares.", c->shorted); else if (q <= 0) tr_no(p, "That is less than one share.");
        if (p->why[0]) return 1;
        long long to, at = d->rules >= 10 ? or_cover(c, q, &to) : c->price, fee = d->rules >= 10 ? 0 : q * c->price * d->fee / 1000, gain = tr_of(c->sbasis, q, c->shorted) - q * at - fee; snprintf(p->title, sizeof p->title, "COVER SHORT IN %s: CONFIRM", c->tick);
        tr_l(p, "Buy back %lld of the %lld shares you are short.", q, c->shorted); if (d->rules >= 10) tr_l(p, "Market %s.", tr_m(c->price)); tr_l(p, "Price %s, %s in all, paid by your broker's account.", tr_m(at), tr_m(q * at)); if (d->rules < 10) tr_l(p, "Commission %s.", tr_m(fee)); tr_l(p, "%s of %s on these shares.", gain < 0 ? "A loss" : "A gain", tr_m(llabs(gain))); tr_l(p, "Go ahead?");
        snprintf(p->row, sizeof p->row, "COVER|%s|%lld", c->tick, q); return 1; }
    /* options: on-bc-12-2450 buys calls, 12 months, strike 24.50; s sells short. call-12 and wcall-12 are the same at today's price */
    { int go = 0, put = 0, buy = 1; k = c->price;
      if (sscanf(v, "on-%c%c-%lld-%lld%c", &s1, &s2, &m, &k, &tail) == 4 && (s1 == 'b' || s1 == 's') && (s2 == 'c' || s2 == 'p')) { go = 1; buy = s1 == 'b'; put = s2 == 'p'; }
      else if (sscanf(v, "call-%lld%c", &m, &tail) == 1) go = 1; else if (sscanf(v, "put-%lld%c", &m, &tail) == 1) go = put = 1; else if (sscanf(v, "wcall-%lld%c", &m, &tail) == 1) go = 1, buy = 0; else if (sscanf(v, "wput-%lld%c", &m, &tail) == 1) go = put = 1, buy = 0;
      if (go) { long long q = tr_optq(d, d->pick, put, buy), pr = tr_prem(c->price, k, put, m), cost; if ((no = tr_optwhy(d, d->pick, put, m, k, buy ? q : -q))) { tr_no(p, "%s", no); return 1; }
        cost = buy ? dsr_cost(d, q, pr) : dsr_proceeds(d, q, pr); snprintf(p->title, sizeof p->title, "%s %s ON %s: CONFIRM", buy ? "BUY" : "SELL SHORT", put ? "PUTS" : "CALLS", c->tick);
        tr_l(p, "%s %s on %lld shares of %s, now at %s.", buy ? "Buy" : "Sell", put ? "puts" : "calls", q, c->tick, tr_m(c->price)); tr_l(p, "Strike price %s. They end in the middle of %s.", tr_m(k), tr_when(d->month + m)); tr_l(p, "Premium %s a share, %s.", tr_m(pr), tr_m(q * pr));
        tr_l(p, "Commission %s. You %s %s.", tr_m(llabs(cost - q * pr)), buy ? "pay" : "receive", tr_m(cost)); if (buy && tr_borrowed(d, cost)) tr_l(p, "%s", tr_borrowed(d, cost));
        tr_l(p, buy ? "If they end out of the money you lose all of it." : put ? "You must pay for any fall below the strike price." : "You must pay for any rise above the strike price."); tr_l(p, "Go ahead?");
        snprintf(p->row, sizeof p->row, "OPTN|%s|%c|%lld|%lld|%lld|%lld", c->tick, put ? 'P' : 'C', m, k, pr, buy ? q : -q); return 1; } }
    /* ox-e-3-50: exercise 50 shares of option 3; ox-s sells it, ox-b buys back a short one. opt-exercise-call and the like take the oldest, whole */
    { int go = 0, eso = -1; long long q = 0; x = -1; s1 = 0;
      if (sscanf(v, "ox-%c-%d-%lld%c", &s1, &x, &q, &tail) == 3 && strchr("esb", s1)) go = 1;
      else if (!strncmp(v, "opt-", 4) && strchr("esc", v[4]) && (strstr(v, "-call") || strstr(v, "-put"))) { int put = strstr(v, "-put") != NULL; go = 1; s1 = v[4] == 'c' ? 'b' : v[4]; x = tr_oldest(d, d->pick, put, s1 == 'b'); if (x >= 0) { q = llabs(d->opt[x].qty); if (s1 == 'e' && put && c->held && q > c->held) q = c->held; } else if (!put && s1 != 'b') eso = dsr_esofind(d, d->pick);
          if (x < 0 && eso < 0) { if (s1 == 'b') tr_no(p, "You have sold no %s options short on %s.", put ? "put" : "call", c->tick); else tr_no(p, "You own no %s options on %s.", put ? "put" : "call", c->tick); return 1; } }
      else if (sscanf(v, "eso-%c-%d%c", &s1, &eso, &tail) == 2 && (s1 == 'e' || s1 == 's')) go = 1;
      else if (sscanf(v, "esn-%c-%d-%lld%c", &s1, &eso, &q, &tail) == 3 && (s1 == 'e' || s1 == 's')) { go = 1; if (q < 1 || eso < 0 || eso >= DSR_NESO || !d->eso[eso].on || q > d->eso[eso].qty) { tr_no(p, eso >= 0 && eso < DSR_NESO && d->eso[eso].on ? "That option is on only %lld shares." : "You hold no such option.", eso >= 0 && eso < DSR_NESO ? d->eso[eso].qty : 0LL); return 1; } }
      if (go && eso >= 0) { const DsrCo *e; if (eso >= DSR_NESO || !d->eso[eso].on) { tr_no(p, "You hold no such option."); return 1; } e = &d->co[d->eso[eso].co]; long long all = d->eso[eso].qty, qty = q > 0 && q < all ? q : all, cost = d->eso[eso].strike * qty, worth = dsr_esoval(d, eso) / all * qty;
        if (d->month < d->eso[eso].vest) tr_no(p, "Your executive options have not vested: a year after the grant."); else if (s1 == 'e' && e->price <= d->eso[eso].strike) tr_no(p, "That option is not in the money.");
        else if (s1 == 'e' && e->shorted) tr_no(p, "Cover your short position in this stock first."); else if (s1 == 'e' && cost > d->cash + dsr_room(d)) tr_no(p, "Not enough cash or credit to exercise."); else if (s1 == 's' && dsr_esoval(d, eso) <= 0) tr_no(p, "They are worth nothing now.");
        if (p->why[0]) return 1;
        snprintf(p->title, sizeof p->title, "EXECUTIVE OPTIONS ON %s: CONFIRM", e->tick); if (s1 == 'e') { tr_l(p, "Buy %lld new shares at %s: %s.", qty, tr_m(d->eso[eso].strike), tr_m(cost)); if (tr_borrowed(d, cost)) tr_l(p, "%s", tr_borrowed(d, cost)); } else tr_l(p, "The company pays you %s for %lld of them.", tr_m(worth), qty);
        tr_l(p, "The gain is taxed as wages."); tr_l(p, "Go ahead?"); if (qty < all) snprintf(p->row, sizeof p->row, "ESOX|%d|%c|%lld", eso, s1 == 'e' ? 'E' : 'S', qty); else snprintf(p->row, sizeof p->row, "ESOX|%d|%c", eso, s1 == 'e' ? 'E' : 'S'); return 1; }
      if (go) { if (x < 0 || x >= DSR_NOPT || !d->opt[x].on || q <= 0 || q > llabs(d->opt[x].qty) || (s1 == 'b') != (d->opt[x].qty < 0)) { tr_no(p, x >= 0 && x < DSR_NOPT && d->opt[x].on && q > llabs(d->opt[x].qty) ? "That option is on only %lld shares." : "You hold no such option.", x >= 0 && x < DSR_NOPT ? llabs(d->opt[x].qty) : 0LL); return 1; }
        const DsrCo *o = &d->co[d->opt[x].co]; const char *ty = d->opt[x].put ? "put" : "call"; long long all = llabs(d->opt[x].qty), st = d->opt[x].strike;
        if (s1 == 'e') { if ((no = tr_exwhy(d, x, q))) { tr_no(p, "%s", no); return 1; } snprintf(p->title, sizeof p->title, "EXERCISE %s ON %s: CONFIRM", d->opt[x].put ? "PUT" : "CALL", o->tick);
            tr_l(p, d->opt[x].put ? "Sell %lld shares of %s at the strike price, %s." : "Buy %lld shares of %s at the strike price, %s.", q, o->tick, tr_m(st)); tr_l(p, "The market price is %s.", tr_m(o->price)); tr_l(p, "You %s %s. No commission is charged.", d->opt[x].put ? "receive" : "pay", tr_m(st * q)); if (!d->opt[x].put && tr_borrowed(d, st * q)) tr_l(p, "%s", tr_borrowed(d, st * q));
            if (q < all) tr_l(p, "The option on the other %lld shares stays open.", all - q); tr_l(p, "Go ahead?"); snprintf(p->row, sizeof p->row, "OPTE|%d|%lld", x, q); return 1; }
        long long val = dsr_optval(d, x) * q / all, fee = llabs(val) * d->fee / 1000, gain = val - fee - d->opt[x].cost * q / all;
        if (s1 == 'b' && !tr_can(d, fee - val, -val)) { tr_no(p, "Not enough cash or credit to buy it back."); return 1; }
        snprintf(p->title, sizeof p->title, "%s ON %s: CONFIRM", s1 == 'b' ? "BUY BACK AN OPTION" : "SELL AN OPTION", o->tick); tr_l(p, "%s a %s on %lld shares of %s.", s1 == 'b' ? "Buy back" : "Sell", ty, q, o->tick); tr_l(p, "Strike price %s, ends in %s.", tr_m(st), tr_when(d->opt[x].exp));
        tr_l(p, "Its value is %s. Commission %s.", tr_m(llabs(val)), tr_m(fee)); tr_l(p, "You %s %s.", s1 == 'b' ? "pay" : "receive", tr_m(llabs(val - fee))); tr_l(p, "%s of %s.", gain < 0 ? "A loss" : "A gain", tr_m(llabs(gain))); tr_l(p, "Go ahead?");
        if (q == all) snprintf(p->row, sizeof p->row, "OPTX|%d|S", x); else snprintf(p->row, sizeof p->row, "OPTS|%d|%lld", x, q); return 1; } }
    /* futures: fbuy-2 and fsell-2 net against what is held; fd-l buys, fd-x sells what you bought, fd-s sells short, fd-c covers: fd-l-2-1 is one quarter later */
    { int go = 0, sg = 1, q0 = 0; s1 = 0; x = -1; if (sscanf(v, "fbuy-%d%c", &x, &tail) == 1) go = 1; else if (sscanf(v, "fsell-%d%c", &x, &tail) == 1) go = 1, sg = -1; else if (!strcmp(v, "ibuy")) go = 1, x = DSR_NFUT; else if (!strcmp(v, "isell")) go = 1, x = DSR_NFUT, sg = -1;
      else if (sscanf(v, "fd-%c-%d-%d%c", &s1, &x, &q0, &tail) == 3 && strchr("lxsc", s1)) { go = 1; sg = s1 == 'l' || s1 == 'c' ? 1 : -1; if (q0 < 0 || q0 > 3 || (x == DSR_NFUT && q0)) go = 0; }
      if (go && x >= 0 && x <= DSR_NFUT) { static Dsr t; if (x == DSR_NFUT) { t = *d; dsr_ixmark(&t); d = &t; }
        long long pos = tr_pos(d, x, q0), val = tr_fval(d, x), q = 1, fees, extra, can; int opening = pos * sg >= 0; const char *nm = tr_fname(x);
        if (s1 == 'l' && pos < 0) { tr_no(p, "You are short this contract. Use Cover Short."); return 1; } if (s1 == 's' && pos > 0) { tr_no(p, "You own this contract. Use Sell."); return 1; }
        if (s1 == 'x' && pos <= 0) { tr_no(p, "You own none of this contract. To go short use Sell Short."); return 1; } if (s1 == 'c' && pos >= 0) { tr_no(p, "You are not short this contract."); return 1; }
        can = tr_fill(d, x, q0, sg, opening ? TR_FMAX : llabs(pos), &fees, &extra);
        if (d->amt == 5) q = d->typed; else if (d->amt == 1) q = 10; else if (d->amt > 1) { long long whole = opening ? can : llabs(pos); q = whole * (d->amt == 2 ? 25 : d->amt == 3 ? 50 : 100) / 100; if (q < 1) q = 1; if (q > TR_FMAX) q = TR_FMAX; }
        if (!opening && d->amt != 5 && q > llabs(pos)) q = llabs(pos);
        if (q > TR_FMAX) tr_no(p, "At most %d contracts in one order.", TR_FMAX); else if (!opening && q > llabs(pos)) tr_no(p, "You hold only %lld of these contracts.", llabs(pos));
        else if (opening && tr_low(d)) tr_no(p, "Your credit rating is %s. Futures need BBB: owe less.", tr_rating(d)); else if (opening && tr_fheld(d, x) + q > TR_FALL) tr_no(p, "At most %d contracts in one commodity, your companies' included.", TR_FALL);
        else if (can < q) { if (can) tr_no(p, "Your cash carries at most %lld contract%s, with 5%% margin.", can, can == 1 ? "" : "s"); else tr_no(p, opening ? "Not enough cash for the margin." : "Not enough cash for the commission."); }
        if (p->why[0]) return 1;
        tr_fill(d, x, q0, sg, q, &fees, &extra); snprintf(p->title, sizeof p->title, "%s FUTURES: CONFIRM", nm);
        tr_l(p, "%s %lld %s contract%s%s.", opening ? sg > 0 ? "Buy" : "Sell short" : sg > 0 ? "Cover" : "Sell", q, nm, q == 1 ? "" : "s", opening ? "" : " you hold"); if (x < DSR_NFUT || d->rules >= 3) tr_l(p, "Ends with %s.", tr_when(d->month / 3 * 3 + 2 + 3 * q0));
        tr_l(p, "One contract is worth %s now, %s in all.", tr_m(val), tr_m(val * q)); if (opening) tr_l(p, "Margin held from your cash: %s.", tr_m(val * q / 20)); tr_l(p, "Commission %s.", tr_m(fees));
        if (extra) tr_l(p, "Past 10 contracts only a worse price is offered: %s more.", tr_m(extra)); if (opening) tr_l(p, "Gains and losses are paid in cash every day."); tr_l(p, "Go ahead?");
        if (x == DSR_NFUT) snprintf(p->row, sizeof p->row, "IXF|%lld|%lld", q * sg, d->ixp); else if (q0 || tr_later(d, x) || d->fd[x][0] || d->fd[x][1] || d->fd[x][2]) snprintf(p->row, sizeof p->row, "FUTM|%d|%lld|%lld|%d", x, q * sg, d->ap[x], q0); else snprintf(p->row, sizeof p->row, "FUT|%d|%lld|%lld", x, q * sg, d->ap[x]);
        return 1; } }
    /* goods and government bonds */
    { int buy = 1; x = -1; if (sscanf(v, "abuy-%d%c", &x, &tail) != 1) { buy = 0; if (sscanf(v, "asell-%d%c", &x, &tail) != 1) x = -1; }
      if (x >= 0 && x < DSR_NA) { long long lot = dsr_kind[x].lot, q, px = d->ap[x]; const char *nm = dsr_kind[x].name, *un = x < 5 ? "units" : "bonds";
        if (buy) { q = dsr_amount(d, lot, d->cash / (px + px * d->fee / 1000 + 1)); if (d->amt != 5) q -= q % lot; } else { q = dsr_amount(d, lot, d->ah[x]); if (q > d->ah[x] && d->amt && d->amt != 5) q = d->ah[x]; }
        if (q > 1000000000LL) q = 1000000000LL - 1000000000LL % lot;      /* the row takes no more */
        if (d->amt == 5 && q % lot && (buy || q != d->ah[x])) tr_no(p, "Goods trade in whole lots: type a multiple of the lot, or all you hold to sell.");
        else if (buy && (q < lot || d->cash < dsr_cost(d, q, px))) tr_no(p, "Not enough cash for that buy."); else if (!buy && (q <= 0 || d->ah[x] < q)) tr_no(p, "You do not hold enough to sell.");
        if (p->why[0]) return 1;
        long long tot = buy ? dsr_cost(d, q, px) : dsr_proceeds(d, q, px); snprintf(p->title, sizeof p->title, "%s %s: CONFIRM", buy ? "BUY" : "SELL", nm); tr_l(p, "%s %lld %s of %s at %s.", buy ? "Buy" : "Sell", q, un, nm, tr_m(px)); tr_l(p, "Commission %s. You %s %s.", tr_m(llabs(tot - q * px)), buy ? "pay" : "receive", tr_m(tot));
        if (buy) { tr_l(p, "You hold %lld now.", d->ah[x]); if (x < 5) tr_l(p, "Stored goods cost a fee and insurance every month."); }
        else { long long gain = tot - tr_of(d->gcost[x], q, d->ah[x]), tax = tr_tax(d, gain, d->gsince[x]); tr_l(p, "%s of %s.", gain < 0 ? "A loss" : "A gain", tr_m(llabs(gain))); if (tax > 0) tr_l(p, "Capital gains tax on it: about %s.", tr_m(tax)); }
        tr_l(p, "Go ahead?"); snprintf(p->row, sizeof p->row, "%s|%d|%lld|%lld", buy ? "ABUY" : "ASELL", x, q, px); return 1; } }
    /* a company trades: cbuy and csell for the company selected before this one, cob- and cos- for the company on screen and the stock asked for */
    if (!strcmp(v, "cbuy") || !strcmp(v, "csell")) { int a = dsr_actor(d), buy = v[1] == 'b'; long long q; if (a < 0) { tr_no(p, "Select a company you control first, then the other one."); return 1; }
        q = dsr_corder(d, a, d->pick, buy); if (buy && d->amt > 1 && d->amt != 5) { long long most = tr_comost(d, a, d->pick); if (q > most) q = most; } if (!buy && d->amt != 5 && q > d->co[a].own[d->pick] && d->co[a].own[d->pick]) q = d->co[a].own[d->pick];
        if (!buy && q <= 0) q = 1; tr_coplan(d, a, d->pick, buy ? q : -q, p); return 1; }
    if (sscanf(v, "cobn-%lld%c", &n, &tail) == 1 || sscanf(v, "cob-%d%c", &pct, &tail) == 1 || sscanf(v, "cosn-%lld%c", &n, &tail) == 1 || sscanf(v, "cos-%d%c", &pct, &tail) == 1) {
        int buy = v[2] == 'b', b = d->tsym - 1; long long q; if (b < 0 || b >= d->n) { tr_no(p, "Choose the stock first."); return 1; }
        q = v[3] == 'n' ? n : buy ? pct ? d->co[b].shares * pct / 100 : tr_comost(d, d->pick, b) : c->own[b] * pct / 100; if (buy && v[3] != 'n' && q > dsr_public(&d->co[b])) q = dsr_public(&d->co[b]); if (!buy && q <= 0) q = 1;
        tr_coplan(d, d->pick, b, buy ? q : -q, p); return 1; }
    /* swn-p-r-2-1-3: on the prime rate, receiving fixed, notional choice 2, from the next quarter, for three years */
    if (sscanf(v, "swn-%c-%c-%d-%d-%d%c", &s1, &s2, &x, &y, &z, &tail) == 5) {
        long long size; w = s2 == 'r'; if (!strchr("pls", s1) || x < 0 || x > 8 || y < 1 || y > 4 || z < 1 || z > 5) { tr_no(p, "No such swap."); return 1; }
        size = tr_swsize(d, c, x); k = dsr_swrate(d, s1) + (w ? -25 : 25); if (k < 1) k = 1;      /* the other side wants a quarter of a point: OURS */
        if (!dsr_control(d, c)) tr_no(p, "You need control: 20%% and more than anyone."); else if (c->swleft) tr_no(p, "That company already has a swap."); else if (size <= 0) tr_no(p, "Type the amount first, with the Amount box."); else if (size / 100 > c->book * c->shares) tr_no(p, "A swap may be at most 100 times the company's net worth.");
        if (p->why[0]) return 1;
        p->kind = 2; snprintf(p->title, sizeof p->title, "SWAP: THE OTHER SIDE ANSWERS"); tr_l(p, "%s would %s a fixed %lld.%02lld%% on %s,", c->tick, w ? "receive" : "pay", k / 100, k % 100, tr_m(size)); tr_l(p, "and %s the %s, now %s%%.", w ? "pay" : "receive", tr_swname(s1), tr_m(dsr_swrate(d, s1)));
        tr_l(p, "From %s, for %d year%s.", tr_when(d->month + tr_swwait(d, y)), z, z == 1 ? "" : "s"); tr_l(p, "That is a quarter of a point worse than you offered."); tr_l(p, "Each point of change is worth %s a year.", tr_m(size / 100)); tr_l(p, "Do you accept?");
        snprintf(p->row, sizeof p->row, "SWAPN|%s|%c|%d|%lld|%lld|%d|%d", c->tick, s1, w, size, k, tr_swwait(d, y), z * 12); return 1; }
    if (sscanf(v, "ptaxn-%lld%c", &n, &tail) == 1 || sscanf(v, "ptax-%d%c", &pct, &tail) == 1) {
        long long cap = tr_taxcap(d), q = v[4] == 'n' ? n * 100 : cap * pct / 100; if (cap <= 0 || q <= 0) tr_no(p, "Nothing available to prepay."); else if (q > cap) tr_no(p, "You can prepay at most %s now.", tr_m(cap)); else snprintf(p->row, sizeof p->row, "PTAX|%lld", q);
        return 1; }
    /* borrowing while the sweep is on: the reference asks first, for the loan would be paid straight back */
    if (d->sweep && (sscanf(v, "borrow-%d%c", &pct, &tail) == 1 || sscanf(v, "bnum-%lld%c", &n, &tail) == 1)) {
        long long room = dsr_room(d), q = v[1] == 'n' ? n * 100 : room * pct / 100; if (room <= 0) tr_no(p, "%s", dsr_roomwhy(d)); else if (q > room) tr_no(p, "The bank will lend at most %s more.", tr_m(room)); else if (q <= 0) tr_no(p, "%s", dsr_roomwhy(d));
        if (p->why[0]) return 1;
        p->kind = 1; snprintf(p->title, sizeof p->title, "BORROW MONEY: SWEEP IS ON"); tr_l(p, "Your cash is swept to repay the loan after every move."); tr_l(p, "So the %s you borrow would go straight back to the bank.", tr_m(q)); tr_l(p, " "); tr_l(p, "Turn the sweep off first?"); snprintf(p->row, sizeof p->row, "BORROW|%lld", q); return 1; }
    return 0; }

/* The rows. 1 = the row was one of these (carried out, or skipped because the rules do not allow it). */
static int tr_row(Dsr *d, const char *ln) {
    char t[12], u[12], ty; long long q, px, m, st, pr; int n, k, a, b, w, z;
    if (!strcmp(d->report, "okask") && (!strncmp(ln, "PICK|", 5) || !strncmp(ln, "WHO|", 4))) { d->report[0] = 0; return 0; }      /* the question was about another company */
    if (sscanf(ln, "SWAP|%11[^|]", t) == 1) { b = dsr_find(d, t); if (b >= 0 && !d->co[b].swleft) d->swwait[b] = 0; return 0; }      /* the one-year swap starts at once */
    { char v[48]; if (sscanf(ln, "ASK|%47[a-zA-Z0-9-]", v) == 1) { if (strcmp(d->report, "okask")) memcpy(d->askback, d->report, sizeof d->askback); snprintf(d->askv, sizeof d->askv, "%s", v); snprintf(d->report, sizeof d->report, "okask"); return 1; } }
    if (sscanf(ln, "CSYM|%11[^|]|%c", t, &ty) == 2) { b = dsr_find(d, t); if (b >= 0) { d->tsym = b + 1; snprintf(d->report, sizeof d->report, "%s", ty == 's' ? "cosell2" : "cobuy2"); } return 1; }
    if (d->out || dsr_gameover(d)) return !strncmp(ln, "TBUY|", 5) || !strncmp(ln, "TSELL|", 6) || !strncmp(ln, "OPTN|", 5) || !strncmp(ln, "OPTE|", 5) || !strncmp(ln, "OPTS|", 5) || !strncmp(ln, "FUTM|", 5) || !strncmp(ln, "CTRD|", 5) || !strncmp(ln, "SWAPN|", 6) || !strncmp(ln, "PTAX|", 5);
    if (sscanf(ln, "TBUY|%11[^|]|%lld|%lld", t, &q, &px) == 3) { b = dsr_find(d, t); if (b < 0) return 1; DsrCo *c = &d->co[b];
        if (!c->shares || q <= 0 || q > dsr_public(c) || c->shorted || tr_big(q, tr_buypx(d, b, q)) || px != tr_buypx(d, b, q) || !tr_canbuy(d, b, q)) return 1;
        long long cost = or_cost(d, q, px); if (d->rules >= 10) tr_push(d, b, q, px); dsr_since(d, &c->since, c->held, q); dsr_cash(d, -cost); c->held += q; c->paid += cost; if (d->rules < 10) tr_push(d, b, q, px); snprintf(d->last, sizeof d->last, "Bought %lld %s.", q, c->tick); if (!strncmp(d->report, "ask", 3)) d->report[0] = 0; return 1; }
    if (sscanf(ln, "TSELL|%11[^|]|%lld|%lld", t, &q, &px) == 3) { b = dsr_find(d, t); if (b < 0) return 1; DsrCo *c = &d->co[b]; long long to; if (q <= 0 || q > c->held || tr_big(q, c->price) || px != tr_sellpx(d, c, q, &to)) return 1;
        long long basis = tr_of(c->paid, q, c->held), got = or_got(d, q, px); dsr_gain(d, got - basis, c->since); c->paid -= basis; c->held -= q; d->cash += got; c->price = to; if (!dsr_control(d, c)) c->ceo = 0;
        snprintf(d->last, sizeof d->last, "Sold %lld %s.", q, c->tick); if (!strncmp(d->report, "ask", 3)) d->report[0] = 0; return 1; }
    if (sscanf(ln, "OPTN|%11[^|]|%c|%lld|%lld|%lld|%lld", t, &ty, &m, &st, &pr, &q) == 6) { b = dsr_find(d, t); if (b < 0 || (ty != 'C' && ty != 'P') || llabs(q) > 1000000000LL || pr != tr_prem(d->co[b].price, st, ty == 'P', m) || tr_optwhy(d, b, ty == 'P', m, st, q)) return 1;
        for (n = 0; n < DSR_NOPT && d->opt[n].on; n++) ; long long cost = q > 0 ? dsr_cost(d, q, pr) : -dsr_proceeds(d, -q, pr); dsr_cash(d, -cost);
        d->opt[n].on = 1; d->opt[n].co = b; d->opt[n].put = ty == 'P'; d->opt[n].strike = st; d->opt[n].cost = cost; d->opt[n].qty = q; d->opt[n].exp = d->month + m;
        if (q > 0) snprintf(d->last, sizeof d->last, "Bought %s on %s, %lld months.", ty == 'P' ? "puts" : "calls", t, m); else snprintf(d->last, sizeof d->last, "You sell a %s on %s short for %s.", ty == 'P' ? "put" : "call", t, tr_m(-cost)); return 1; }
    if (sscanf(ln, "OPTE|%d|%lld", &n, &q) == 2) { if (n < 0 || n >= DSR_NOPT || !d->opt[n].on || tr_exwhy(d, n, q)) return 1;
        DsrCo *c = &d->co[d->opt[n].co]; long long v = d->opt[n].strike * q, prem = d->opt[n].cost * q / d->opt[n].qty;      /* the premium joins the cost of a call's stock, or comes off a put's sale */
        if (!d->opt[n].put) { dsr_since(d, &c->since, c->held, q); dsr_cash(d, -v); c->held += q; c->paid += v + prem; snprintf(d->last, sizeof d->last, "You exercise your call and buy %lld %s.", q, c->tick); }
        else { long long basis = tr_of(c->paid, q, c->held); dsr_gain(d, v - prem - basis, c->since); c->paid -= basis; c->held -= q; d->cash += v; if (!dsr_control(d, c)) c->ceo = 0; snprintf(d->last, sizeof d->last, "You exercise your put and sell %lld %s.", q, c->tick); }
        tr_part(d, n, q); return 1; }
    if (sscanf(ln, "OPTS|%d|%lld", &n, &q) == 2) { if (n < 0 || n >= DSR_NOPT || !d->opt[n].on || q <= 0 || q > llabs(d->opt[n].qty)) return 1;
        long long all = llabs(d->opt[n].qty), got = dsr_optval(d, n) * q / all, cost = d->opt[n].cost * q / all; got -= llabs(got) * d->fee / 1000; dsr_gain(d, got - cost, d->month); dsr_cash(d, got);
        snprintf(d->last, sizeof d->last, "%s part of the %s option for %s.", got < 0 ? "Bought back" : "Sold", d->co[d->opt[n].co].tick, tr_m(llabs(got))); tr_part(d, n, q); return 1; }
    if (sscanf(ln, "FUTM|%d|%lld|%lld|%d", &k, &q, &px, &n) == 4) { long long fees, extra; if (k < 0 || k >= DSR_NFUT || n < 0 || n > 3 || !q || llabs(q) > TR_FMAX || px != d->ap[k]) return 1; int sg = q > 0 ? 1 : -1; q = llabs(q);
        if (tr_fill(d, k, n, sg, q, &fees, &extra) < q) return 1; d->cash -= fees + extra; dsr_avgpx(&d->fub[k], d->fu[k], q * sg, px); d->fu[k] += q * sg; if (n) d->fd[k][n - 1] += q * sg;
        snprintf(d->last, sizeof d->last, "%s %lld %s contract(s) for %s.", sg > 0 ? "Bought" : "Sold", q, dsr_kind[k].name, tr_when(d->month / 3 * 3 + 2 + 3 * n)); return 1; }
    if (sscanf(ln, "CTRD|%11[^|]|%11[^|]|%lld|%lld", t, u, &q, &px) == 4) { a = dsr_find(d, t); b = dsr_find(d, u); if (a < 0 || b < 0 || !q || tr_cowhy(d, a, b, q)) return 1;
        DsrCo *A = &d->co[a], *B = &d->co[b]; long long c = llabs(q), was = B->price, to = 0, fee = d->rules >= 10 ? 0 : c * px * d->fee / 1000; if (px != (q > 0 ? tr_buypx(d, b, c) : tr_sellpx(d, B, c, &to))) return 1;
        dsr_cocash(A, q > 0 ? -(c * px + fee) : c * px - fee); A->book -= (c * llabs(px - was) + fee) / A->shares; if (A->book < 1) A->book = 1;      /* stock is carried at the market price; dsr_marks then follows it */
        if (q > 0) dsr_oadd(d, a, b, c * px + fee); else dsr_ocut(d, a, b, c);      /* for its portfolio report */
        A->own[b] += q; B->corp += q; B->omark = was; if (q > 0) tr_push(d, b, c, px); else B->price = to;      /* a post as its chief executive ends later: see ceolost */
        if (B->shorted && dsr_control(d, B)) { long long s = B->shorted; dsr_cover(d, B, s); char msg[128]; snprintf(msg, sizeof msg, "You control %s now: your short of %lld is bought back.", B->tick, s); dsr_say(d, msg); }
        snprintf(d->last, sizeof d->last, "%s %s %lld %s.", t, q > 0 ? "buys" : "sells", c, u); return 1; }
    if (sscanf(ln, "SWAPN|%11[^|]|%c|%d|%lld|%lld|%d|%d", t, &ty, &w, &q, &px, &n, &z) == 7) { b = dsr_find(d, t); if (b < 0 || d->co[b].swleft || q <= 0 || q / 100 > d->co[b].book * d->co[b].shares || n < 0 || n > 12 || z < 1 || z > 60 || !dsr_control(d, &d->co[b])) return 1;
        DsrCo *c = &d->co[b]; c->swk = ty; c->swlong = w == 1; c->swn = q; c->swfix = px; c->swleft = z; d->swwait[b] = n; snprintf(d->last, sizeof d->last, "%s signs a swap: it %s %s%% fixed from %s.", t, w == 1 ? "receives" : "pays", tr_m(px), tr_when(d->month + n)); return 1; }
    if (sscanf(ln, "SWFORM|%d", &k) == 1) { static const int of[5] = {3, 2, 9, 4, 5}; if (k >= 0 && k < 5) d->swf[k] = (d->swf[k] + 1) % of[k]; return 1; }
    if (sscanf(ln, "PTAX|%lld", &q) == 1) { if (q > 0 && q <= tr_taxcap(d)) { dsr_cash(d, -q); d->prepaid += q; snprintf(d->last, sizeof d->last, "Prepaid income tax: %s.", tr_m(q)); } return 1; }
    return 0; }

/* why a bank or insurer cannot trade loans of this kind now; the LOAN row used to be written and do nothing */
static inline const char *tr_loanwhy(const DsrCo *c, int lk, int buy) {
    long long amt = c->book * c->shares / 4; if (lk < 1 || lk > 3) return "Business loans go to one company: use Buy or Sell Business Loans.";
    if (buy) return amt <= 0 ? "It has no net worth to lend against." : c->kind == 2 ? c->loan[3] + amt > c->dep ? "It has lent all of its reserves already." : NULL : dsr_loans(c) + amt > 10 * c->book * c->shares ? "Its loans are at the limit, ten times its net worth." : NULL;
    return c->loan[lk] <= 0 ? "It has no loans of that kind to sell." : NULL; }

/* For dsr_op. 0 = not one of these verbs, 1 = row is what to write, 2 = why says no. typed is what a text box sent, num the whole number in it (0 = none). */
static inline int tr_op(const Dsr *d, const char *verb, const char *typed, long long num, char *row, size_t sz, char *why, size_t wz) {
    static TrPlan p; char vb[64]; const DsrCo *c = &d->co[d->pick]; int ask = 0, yes = 0, off = 0; why[0] = 0;
    if (!strcmp(verb, "swamt")) { if (num < 1) { snprintf(row, sz, "%s", ""); snprintf(why, wz, "Type a whole number from 1 to 999999999."); return 2; } int l = snprintf(row, sz, "AMT|5|%lld", num); for (int i = (d->swf[2] + 2) % 9; i != 8 && l < (int)sz; i = (i + 1) % 9) l += snprintf(row + l, sz - (size_t)l, "\nSWFORM|2"); return 1; }
    if (!strncmp(verb, "swf-", 4) && verb[4] >= '0' && verb[4] < '5' && !verb[5]) { snprintf(row, sz, "SWFORM|%c", verb[4]); return 1; }
    if (!strcmp(verb, "ask-yes") || !strcmp(verb, "ask-off") || !strcmp(verb, "ask-no")) {
        const char *back = d->askback[0] ? d->askback : "off"; if (strcmp(d->report, "okask")) { snprintf(why, wz, "No question is waiting for an answer."); return 2; }
        if (!strcmp(verb, "ask-no")) { snprintf(row, sz, "REPORT|%s", back); return 1; }
        yes = 1; off = verb[5] == 'f'; snprintf(vb, sizeof vb, "%s", d->askv); if (!tr_plan(d, vb, &p)) { snprintf(why, wz, "That question no longer holds."); return 2; }
        if (p.why[0]) { snprintf(why, wz, "%s", p.why); return 2; }
        snprintf(row, sz, "%s%s\nREPORT|%s", off && p.kind == 1 ? "SWEEP|0\n" : "", p.row, back); return 1; }
    (void)yes;
    /* the text boxes */
    { static const struct { const char *box, *verb; } b[] = {{"tshort", "ask-shortn"}, {"tcover", "ask-covern"}, {"tcobuy", "ask-cobn"}, {"tcosell", "ask-cosn"}, {"tptax", "ptaxn"}, {"tox", ""}}; vb[0] = 0;
      for (int i = 0; i < (int)(sizeof b / sizeof b[0]); i++) if (!strcmp(verb, b[i].box)) { long long v = num; char w; int n; if (!v) { snprintf(why, wz, "Type a whole number from 1 to 999999999."); return 2; }
          if (b[i].verb[0]) snprintf(vb, sizeof vb, "%s-%lld", b[i].verb, v); else if (sscanf(d->report, "oq%c%d", &w, &n) == 2) snprintf(vb, sizeof vb, "ask-ox-%c-%d-%lld", w, n, v); else if (sscanf(d->report, "or%c%d", &w, &n) == 2) snprintf(vb, sizeof vb, "ask-esn-%c-%d-%lld", w, n, v); else { snprintf(why, wz, "Choose an option first."); return 2; } }
      if (vb[0]) verb = vb; }
    /* Buy Stock and Sell Stock: with a company you control on the desk, the company is the one that trades */
    if (!strcmp(verb, "report-buy") && strcmp(d->report, "buy") && !d->who && dsr_control(d, c)) { snprintf(row, sz, "REPORT|cobuy"); return 1; }
    if (!strcmp(verb, "report-sell") && strcmp(d->report, "sell") && !d->who && dsr_control(d, c)) { snprintf(row, sz, "REPORT|cosell"); return 1; }
    if (!strcmp(verb, "buy-self") || !strcmp(verb, "sell-self")) { snprintf(row, sz, "WHO|you\nREPORT|%s", verb[0] == 'b' ? "buy" : "sell"); return 1; }
    if (!strcmp(verb, "csym") || !strncmp(verb, "csym-", 5) || !strncmp(verb, "csel-", 5)) {
        char s[12]; int n = 0, b, sell = verb[2] == 'e'; const char *t = verb[4] ? verb + 5 : typed; for (; *t && n < 11; t++) if (*t > ' ' && *t < 127 && *t != '|') s[n++] = (char)(*t >= 'a' && *t <= 'z' ? *t - 32 : *t);
        s[n] = 0; b = n ? dsr_find(d, s) : -1; if (!n) snprintf(why, wz, "Type a stock symbol first."); else if (b < 0 || !d->co[b].shares) snprintf(why, wz, "No company found with stock symbol %s.", s);
        else if (d->who || !dsr_control(d, c)) snprintf(why, wz, "Select a company you control first."); else if (b == d->pick) snprintf(why, wz, "A company cannot buy its own stock here. LBO and Greenmail do that."); else if (sell && c->own[b] <= 0) snprintf(why, wz, "It holds none of that stock.");
        if (why[0]) return 2; snprintf(row, sz, "CSYM|%s|%c", s, sell ? 's' : 'b'); return 1; }
    /* the lists of options to sell, exercise or buy back say so when there is nothing to list */
    { char w, t; if (sscanf(verb, "report-ol%c%c", &w, &t) == 2 && strchr("seb", w) && (t == 'c' || t == 'p') && !verb[11] && strncmp(d->report, verb + 7, 4)) { int put = t == 'p'; if (tr_oldest(d, d->pick, put, w == 'b') < 0 && (put || w == 'b' || dsr_esofind(d, d->pick) < 0)) {
          if (w == 'b') snprintf(why, wz, "You have sold no %s options short on %s.", put ? "put" : "call", c->tick); else snprintf(why, wz, "You own no %s options on %s.", put ? "put" : "call", c->tick); return 2; } } }
    if (!strcmp(verb, "nophys")) { snprintf(why, wz, "Goods themselves cannot be sold short. Press To Futures."); return 2; }
    if (!strncmp(verb, "ask-", 4)) { ask = 1; verb += 4; }
    if (!tr_plan(d, verb, &p)) { if (!ask) return 0; snprintf(why, wz, "No such order."); return 2; }
    if (p.kind == 1) ask = 1;
    if (!p.why[0] && ask && dsr_haltrow(d, p.row)) snprintf(p.why, sizeof p.why, "Trading is halted: a takeover bid is pending.");
    if (p.why[0]) { snprintf(why, wz, "%s", p.why); return 2; }
    if (ask) snprintf(row, sz, "ASK|%s", verb); else snprintf(row, sz, "%s", p.row);
    return 1; }
