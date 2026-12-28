/* dsr_core.h - the one reading of the market game's ledger, shared by dsr_op (which appends rows) and dsr_manager (which shows them).
 * The ledger (state/ledger.txt) is the only authority: cash, debt, holdings, prices, the month, the picked company and the last message are replayed from it.
 * Rows: NEW, PICK|TICKER, BUY|TICKER|qty|cents, SELL|TICKER|qty|cents, BORROW|cents, REPAY|cents, TICK|month, REFUSED|why.
 * CLOCK|on or off is the ticker, SPEED|1..100 how fast it runs, DAY|month|day one passing day (1..29; the thirtieth is the TICK).
 * REPORT|kind shows that report in the news box; the same button again closes it.
 * MGT|TICKER|ceo, div, prod or growth|value changes how a company you control is run.
 * NEW|count starts a game with the first count companies; SIZE|count is the choice waiting for the next NEW.
 * A row the rules cannot accept is skipped (a BUY or SELL must carry the price of its own month). Companies and every rule number are companies.pdl.
 * Prices are whole-number arithmetic from SEED and the month, so the same ledger gives the same game on every machine. */
#ifndef DSR_CORE_H
#define DSR_CORE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define DSR_MAX 40
#define DSR_HIST 96
#define DSR_NOPT 24
#include "../../../&.widgits/_shared-lib/world_balance.c"      /* the Supply and demand economy */
#define DSR_NFLT 14       /* database search tests: 0-7 came first; 8 value at most, 9 management, 10 analyst, 11 hide not traded, 12 next quarter, 13 supply/demand improving. Ledger rows FILT|n keep their numbers */
#define DSR_NESO 24       /* your executive stock options */
#define DSR_NCOPT 32      /* options companies have sold */
#define DSR_NFUT 5       /* the commodities: crude, gold, silver, wheat, corn (the first five goods) */
/* Select Law Firm, cheap, average, expensive: what a suit costs (percent of the usual) and the damage it does. Our numbers. */
static const int dsr_lawfee[3] = {50, 100, 200}, dsr_lawwin[3] = {30, 100, 300};
#define DSR_BOTS 2      /* computer players */
enum { SET_LAW, SET_NOPOP, SET_NOEARN, SET_AUTOSAVE, SET_EXOPT, SET_MAKEDEL, SET_TAKEDEL, SET_BIGCHART, SET_AUTOADD, SET_AUTOPILOT, DSR_NSET };
typedef struct { char tick[12], name[48]; long long price, book, price0, book0, price_start, book_start, last_price, held, paid, hp[DSR_HIST], hb[DSR_HIST]; int nh, watched, ceo, div, prod, growth; long long lent; int lby, frozen; int kind, kind0; char ind[20]; long long bq, ofq, aof; int pilot; char tick0[12], name0[48];      /* settings, offers for sale, autopilot (0 follows the global switch, 1 on, 2 off), names at game start */ long long shorted, sbasis, smark, cash, cash0, taxloss, taxloss0, own[DSR_MAX], corp, omark, sales, sales0, sued, adv; long long loan[4], dep, since, bpaid, bsince, bonds, coupon, mybonds, asset_month, reserve, shares, born, offered, bot[DSR_BOTS]; long long eff; long long swn, swfix; int swk, swlong, swleft; int afee, disq; char adviser[12], adviser0[12], follows[20]; long long ceosince; } DsrCo;      /* a fund: fee in tenths of a percent a year, who is paid, the industry it follows (empty = all) */      /* div: dividend in cents per share per year; prod: spending level 0..3; growth: target growth percent */
/* Goods you can trade besides shares: five commodities and two government bonds. Prices are cents for one unit; lot is what one press trades; coupon is percent a year (bonds only). */
#define DSR_NA 7
typedef struct { const char *name; long long base, lot; int coupon; } DsrKind;
static const DsrKind dsr_kind[DSR_NA] = { {"Crude Oil", 8000, 10, 0}, {"Gold", 120000, 1, 0}, {"Silver", 1800, 50, 0}, {"Wheat", 500, 100, 0}, {"Corn", 400, 100, 0}, {"Long Bond", 100000, 1, 7}, {"Short Bond", 100000, 1, 5} };
typedef struct {
    struct { int co, put, on; long long strike, qty, exp, cost; } opt[DSR_NOPT];
    struct { int co, on; long long strike, qty, exp, vest; } eso[DSR_NESO];
    struct { int by, co, put, on; long long strike, qty, exp, mark; } copt[DSR_NCOPT];      /* qty is what the company sold; mark is the debt already counted in its net worth */      /* put and call options held; a negative qty is one you sold short, and its cost is minus what you were paid */
    long long fu[DSR_NFUT];      /* futures contracts per commodity: + long, - short */
    long long ap[DSR_NA], ah[DSR_NA], shares, paid_out, started, st2, st3, rum_at, bcash[DSR_BOTS], turns, moves, max_moves, nbots; int pending; char held_note[128];
    DsrCo co[DSR_MAX]; int n, all, next_n, pick; int look; int prev, rumors; long long rate0, tax, tax0, gcash, gcash0, gdp, rev, rev0, spend, spend0, gdebt, gdebt0, cpi_was, book_was, infl, growth, paid_tax, wealth_pct, shtax_pct; char gov[24]; long long st, lt, qdiv, intr, wage, closs, deduct, losscap, niit_at, niit, ord_upto[8], cg_upto[4], gcost[DSR_NA], gsince[DSR_NA]; int ord_pct[8], cg_pct[4], n_ord, n_cg; int out, lender, flt[DSR_NFLT]; long long living, prepaid, month, cash, debt, start, lot, fee, rate, limit, step, near, revert, noise, grow, bump, seed; char last[128], news[6][128]; int n_news, mid, on, speed, day; char report[12];
    int econ_next, pop_next, res_next; char uni_next[16]; WbWorld w; int amt, su_bots, su_years, su_level, years, level; long long su_cash, nbots0; long long pmh[4][DSR_NFUT];      /* the economy chosen for the next new game, and this game's world (off = classic) */
    int sweep, set[DSR_NSET];      /* the Settings switches, kept across New Game like the look */
} Dsr;

static void dsr_trim(char *s) { size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = 0; }
static unsigned long long dsr_mix(unsigned long long x);
static int dsr_find(const Dsr *d, const char *tick) { for (int i = 0; i < d->n; i++) if (!strcmp(d->co[i].tick, tick)) return i; return -1; }
static long long dsr_cost(const Dsr *d, long long qty, long long cents) { return qty * cents + qty * cents * d->fee / 1000; }
static long long dsr_proceeds(const Dsr *d, long long qty, long long cents) { return qty * cents - qty * cents * d->fee / 1000; }
static int dsr_direct(const DsrCo *c, long long mine);
static int dsr_control(const Dsr *d, const DsrCo *c) {      /* your stock plus what companies you control hold */
    long long mine = c->held; int j = (int)(c - d->co);
    for (int i = 0; i < d->n; i++) if (i != j && d->co[i].own[j] && dsr_direct(&d->co[i], d->co[i].held)) mine += d->co[i].own[j];
    return dsr_direct(c, mine); }
static int dsr_direct(const DsrCo *c, long long mine) { if (c->kind == 3 || c->shares <= 0 || mine * 100 < c->shares * 20) return 0;      /* the game help: 20% controls, unless another holds as much */
    for (int b = 0; b < (int)(sizeof(c->bot) / sizeof(c->bot[0])); b++) if (c->bot[b] >= mine) return 0;      /* against all you control, direct or through companies */
    return 1; }
/* what the Set buttons step through */
static int dsr_step(int now, const int *v, int n) { int k = 0; while (k < n && v[k] <= now) k++; return v[k < n ? k : 0]; }
static int dsr_cheap(const Dsr *d, const DsrCo *c) { return c->shares > 0 && c->price * 100 <= c->book * d->near; }
/* a sale's gain or loss: held more than a year is long term, else short term */
static void dsr_gain(Dsr *d, long long gain, long long since) { if (d->month - since > 12) d->lt += gain; else d->st += gain; }
static long long dsr_opts(const Dsr *d);
static long long dsr_bondval(const Dsr *d);
static long long dsr_goods(const Dsr *d) { long long v = 0; for (int k = 0; k < DSR_NA; k++) v += d->ah[k] * d->ap[k]; return v; }
static long long dsr_worth(const Dsr *d) { long long w = d->cash - d->debt + dsr_goods(d) + dsr_opts(d) + dsr_bondval(d); for (int i = 0; i < d->n; i++) w += d->co[i].held * d->co[i].price + d->co[i].adv; return w; }
static long long dsr_room(const Dsr *d) { long long r = dsr_worth(d) * d->limit / 100 - d->debt; return r > 0 ? r : 0; }

/* ---- options and futures (rules watched in the real game 2026-12-25; see the 16.game rules doc) ---- */
/* asked premium per share, in hundredths of a percent of the share price, by months to run. Read off one real quote
 * list at a strike equal to the price (1, 3, 6, 12 months); months between are filled in. */
static long long dsr_tv(long long price, long long months) {
    static const int bp[13] = {0, 208, 358, 488, 586, 690, 784, 880, 960, 1030, 1080, 1130, 1174};
    return months <= 0 ? 0 : price * bp[months > 12 ? 12 : months] / 10000;
}
static long long dsr_intrinsic(const Dsr *d, int i) { long long v = d->opt[i].put ? d->opt[i].strike - d->co[d->opt[i].co].price : d->co[d->opt[i].co].price - d->opt[i].strike; return v > 0 ? v : 0; }
/* what an option fetches if sold back now: its intrinsic value plus the time still left, the further from the money the less */
static long long dsr_optval(const Dsr *d, int i) {
    long long p = d->co[d->opt[i].co].price, gap = p > d->opt[i].strike ? p - d->opt[i].strike : d->opt[i].strike - p, tv = dsr_tv(p, d->opt[i].exp - d->month);
    tv = gap * 4 >= p ? 0 : tv * (p - gap * 4) / (p ? p : 1);
    return (dsr_intrinsic(d, i) + tv) * d->opt[i].qty;
}
static void dsr_say(Dsr *d, const char *msg);
static void dsr_cocash(DsrCo *c, long long v);
static const char *dsr_rating(const DsrCo *c);
/* ---- options sold by companies (2026-12-27). From the reference help: any corporation may sell options; banks and insurers only calls on stock they own;
 * others need a BBB rating and uncovered options under a quarter of net worth, and must buy back past half. A company you control takes only covered calls
 * against stock the seller holds itself. You and your companies may not be short calls on more than all of a company's shares. No options under 5.00 or over
 * 1000.00. OURS: today's price is the strike, one contract is 1% of the shares, a tenth of the shares at most, and money settles in cash (no stock is called
 * away). The debt is counted in the company's net worth as it changes. */
static long long dsr_coval(const Dsr *d, int i) {
    long long p = d->co[d->copt[i].co].price, k = d->copt[i].strike, in = d->copt[i].put ? k - p : p - k, gap = p > k ? p - k : k - p, tv = dsr_tv(p, d->copt[i].exp - d->month);
    tv = gap * 4 >= p ? 0 : tv * (p - gap * 4) / (p ? p : 1);
    return ((in > 0 ? in : 0) + tv) * d->copt[i].qty;
}
static long long dsr_ccalls(const Dsr *d, int a, int b) { long long q = 0; for (int i = 0; i < DSR_NCOPT; i++) if (d->copt[i].on && !d->copt[i].put && d->copt[i].by == a && d->copt[i].co == b) q += d->copt[i].qty; return q; }
/* what the options it has not covered would cost to buy back */
static long long dsr_cnaked(const Dsr *d, int a) {
    long long left[DSR_MAX], v = 0; for (int i = 0; i < d->n; i++) left[i] = d->co[a].own[i];
    for (int i = 0; i < DSR_NCOPT; i++) { if (!d->copt[i].on || d->copt[i].by != a || d->copt[i].qty <= 0) continue;
        long long val = dsr_coval(d, i), q = d->copt[i].qty, cov = 0; int b = d->copt[i].co;
        if (!d->copt[i].put) { cov = left[b] < q ? left[b] : q; left[b] -= cov; }
        v += val * (q - cov) / q; }
    return v;
}
static const char *dsr_cwritewhy(const Dsr *d, int a, int b, int put, int m, long long pr) {
    if (a < 0) return "Select a company you control first, then the one to write on.";
    const DsrCo *A = &d->co[a], *B = &d->co[b]; long long q = B->shares / 100 > 0 ? B->shares / 100 : 1, have = 0, mine = 0; int free_ = 0;
    if (m < 1 || m > 12 || !A->shares || !B->shares || pr <= 0) return "No options are offered.";
    if (B->price < 500 || B->price > 100000) return "Options are not written on stock under 5.00 or over 1000.00.";
    for (int i = 0; i < DSR_NCOPT; i++) { if (!d->copt[i].on) free_ = 1; else if (d->copt[i].co == b) { if (d->copt[i].by == a && d->copt[i].put == put) have += d->copt[i].qty; if (!d->copt[i].put) mine += d->copt[i].qty; } }
    for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on && d->opt[i].co == b && !d->opt[i].put && d->opt[i].qty < 0) mine -= d->opt[i].qty;
    if (have + q > B->shares / 10) return "Options are limited to a tenth of the shares.";
    if (!free_) return "Companies already have too many options open.";
    if (!put && mine + q > B->shares) return "You and your companies cannot be short calls on more than all its shares.";
    int covered = !put && A->own[b] >= dsr_ccalls(d, a, b) + q;
    if (covered) return 0;
    if (A->kind) return "Banks and insurers may only sell calls on stock they own.";
    if (!put && dsr_control(d, B)) return "You control it: only calls against stock the seller owns itself.";
    if (!strcmp(dsr_rating(A), "BB")) return "It needs a BBB credit rating to sell uncovered options.";
    if ((dsr_cnaked(d, a) + q * pr) * 4 > A->book * A->shares) return "Its uncovered options would pass a quarter of its net worth.";
    return 0;
}
static void dsr_cwrite(Dsr *d, int a, int b, int put, int m, long long strike, long long pr, long long q) {
    int s = 0; while (s < DSR_NCOPT && d->copt[s].on) s++; if (s >= DSR_NCOPT) return;
    DsrCo *A = &d->co[a]; long long fee = q * pr * d->fee / 1000;
    dsr_cocash(A, q * pr - fee); A->book -= fee / A->shares; if (A->book < 1) A->book = 1;
    d->copt[s].on = 1; d->copt[s].by = a; d->copt[s].co = b; d->copt[s].put = put; d->copt[s].strike = strike; d->copt[s].qty = q; d->copt[s].exp = d->month + m; d->copt[s].mark = q * pr;
}
/* bring the seller's net worth to what the option costs now, a whole cent a share at a time */
static void dsr_cmark(Dsr *d, int i, long long val) {
    DsrCo *A = &d->co[d->copt[i].by]; if (!A->shares) return;
    long long step = (val - d->copt[i].mark) / A->shares; A->book -= step; if (A->book < 1) A->book = 1; d->copt[i].mark += step * A->shares;
}
static void dsr_cclose(Dsr *d, int i, long long val) { dsr_cmark(d, i, val); dsr_cocash(&d->co[d->copt[i].by], -val); d->copt[i].on = 0; }
/* the oldest option company a sold on b, or -1 */
static int dsr_coldest(const Dsr *d, int a, int b) { int n = -1; for (int i = 0; i < DSR_NCOPT; i++) if (d->copt[i].on && d->copt[i].by == a && (b < 0 || d->copt[i].co == b) && (n < 0 || d->copt[i].exp < d->copt[n].exp)) n = i; return n; }
static const char *dsr_cbackwhy(const Dsr *d, int a, int b) {
    if (a < 0) return "Select a company you control first, then the one it wrote on.";
    int n = dsr_coldest(d, a, b); if (n < 0) return "It has sold no options on this company.";
    long long v = dsr_coval(d, n); if (d->co[a].cash < v + v * d->fee / 1000) return "The company has not the cash to buy it back.";
    return 0;
}
static void dsr_cback(Dsr *d, int a, int b) {
    int n = dsr_coldest(d, a, b); if (n < 0) return;
    long long v = dsr_coval(d, n), fee = v * d->fee / 1000; dsr_cclose(d, n, v); dsr_cocash(&d->co[a], -fee); d->co[a].book -= fee / d->co[a].shares;
}
/* expiry, the monthly mark, and the forced buyback past half of net worth */
static void dsr_coptions(Dsr *d) {
    char msg[128];
    for (int i = 0; i < DSR_NCOPT; i++) { if (!d->copt[i].on) continue;
        DsrCo *A = &d->co[d->copt[i].by], *B = &d->co[d->copt[i].co];
        if (!A->shares) { d->copt[i].on = 0; continue; }
        if (!B->shares || d->month > d->copt[i].exp || (d->month == d->copt[i].exp && d->day >= 14)) {
            long long p = B->price, k = d->copt[i].strike, in = d->copt[i].put ? k - p : p - k, v = (in > 0 ? in : 0) * d->copt[i].qty;
            dsr_cclose(d, i, v);
            if (v) snprintf(msg, sizeof(msg), "%s pays %lld.%02lld on the option it sold on %s.", A->tick, v / 100, v % 100, B->tick);
            else snprintf(msg, sizeof(msg), "The option %s sold on %s expired worthless.", A->tick, B->tick);
            dsr_say(d, msg); continue; }
        dsr_cmark(d, i, dsr_coval(d, i));
    }
    for (int a = 0; a < d->n; a++) for (int i = dsr_coldest(d, a, -1), k = 0; i >= 0 && k < DSR_NCOPT && dsr_cnaked(d, a) * 2 > d->co[a].book * d->co[a].shares; i = dsr_coldest(d, a, -1), k++) {
        dsr_cclose(d, i, dsr_coval(d, i)); snprintf(msg, sizeof(msg), "%s buys back options: uncovered ones passed half its net worth.", d->co[a].tick); dsr_say(d, msg); }
}
/* a bond's price in percent of par: what its coupon is worth at today's loan rate (rate is in hundredths of a percent) */
static long long dsr_bondpx(const Dsr *d, const DsrCo *c) { long long p = d->rate > 0 ? c->coupon * 100 / d->rate : 100; return p < 60 ? 60 : p > 120 ? 120 : p; }
static long long dsr_bondval(const Dsr *d) { long long v = 0; for (int i = 0; i < d->n; i++) v += d->co[i].mybonds * dsr_bondpx(d, &d->co[i]) / 100; return v; }
/* the offered block of business assets this month: a tenth of one company's book, sold at 95 percent */
static int dsr_seller(const Dsr *d) { for (int k = 0; k < d->n; k++) { int i = (int)((d->month + k) % d->n); if (d->co[i].shares > 0 && !dsr_control(d, &d->co[i])) return i; } return -1; }
/* Options sold short (reference help): their total may not pass twice your adjusted net worth, and if that worth falls
   under a third of it they are bought back for you. Adjusted worth counts your own options at intrinsic value only. */
static long long dsr_shortopts(const Dsr *d) { long long v = 0; for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on && d->opt[i].qty < 0) v -= dsr_optval(d, i); return v; }
static long long dsr_adjworth(const Dsr *d);
static long long dsr_opts(const Dsr *d) { long long v = 0; for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on) v += dsr_optval(d, i);
    for (int i = 0; i < DSR_NESO; i++) if (d->eso[i].on) { long long in = d->co[d->eso[i].co].price - d->eso[i].strike; if (in > 0) v += in * d->eso[i].qty; } return v; }      /* executive options count at what they are in the money */
/* options end in the middle of their month: in the money they pay the difference, otherwise nothing */
static long long dsr_botheld(const DsrCo *c);
/* selling a big block pushes the price down, more for bigger blocks (the reference's help); the size is OURS */
static long long dsr_sellpx(const DsrCo *c, long long qty) {
    long long pct = c->shares > 0 ? qty * 100 / c->shares : 0, over = pct <= 5 ? 0 : (pct - 5) * 2; if (over > 150) over = 150;
    long long p = c->price - c->price * over / 1000; return p > 0 ? p : 1; }
static void dsr_cash(Dsr *d, long long v);
/* Exercise Options on: an in-the-money call buys the stock at the strike, a put sells your stock at it. The premium joins the
   cost basis (call) or comes off the sale (put), as US tax does. Without the money or the shares it settles for cash. */
static int dsr_exercise(Dsr *d, int i) {
    DsrCo *c = &d->co[d->opt[i].co]; long long q = d->opt[i].qty, k = d->opt[i].strike * q;
    if (!d->set[SET_EXOPT] || !dsr_intrinsic(d, i)) return 0;
    if (q < 0) {      /* you sold it: the holder calls your stock away, or puts theirs to you */
        long long n = -q, v = d->opt[i].strike * n, prem = -d->opt[i].cost;
        if (!d->opt[i].put) {
            if (c->held < n) return 0;
            long long basis = c->paid * n / c->held; dsr_gain(d, v + prem - basis, c->since); c->paid -= basis; c->held -= n; d->cash += v; if (!dsr_control(d, c)) c->ceo = 0;
            snprintf(d->last, sizeof(d->last), "Your call is exercised: %lld %s called away.", n, c->tick);
        } else {
            if (c->shorted || c->held + dsr_botheld(c) + n >= c->shares || v > d->cash + dsr_room(d)) return 0;
            dsr_cash(d, -v); if (!c->held) c->since = d->month; c->held += n; c->paid += v - prem;
            snprintf(d->last, sizeof(d->last), "Your put is exercised: you must buy %lld %s.", n, c->tick);
        }
        d->opt[i].on = 0; return 1;
    }
    if (!d->opt[i].put) {

        if (c->shorted || c->held + dsr_botheld(c) + q >= c->shares || k > d->cash + dsr_room(d)) return 0;
        dsr_cash(d, -k); if (!c->held) c->since = d->month; c->held += q; c->paid += k + d->opt[i].cost;
        snprintf(d->last, sizeof(d->last), "You exercise your call and buy %lld %s.", q, c->tick);
    } else {
        if (c->held < q) return 0;
        long long basis = c->paid * q / c->held; dsr_gain(d, k - d->opt[i].cost - basis, c->since); c->paid -= basis; c->held -= q; d->cash += k; if (!dsr_control(d, c)) c->ceo = 0;
        snprintf(d->last, sizeof(d->last), "You exercise your put and sell %lld %s.", q, c->tick);
    }
    d->opt[i].on = 0; return 1;
}
static void dsr_esocheck(Dsr *d);
static void dsr_expire(Dsr *d) {
    dsr_coptions(d);
    dsr_esocheck(d);
    for (int i = 0; i < DSR_NOPT; i++) {
        if (!d->opt[i].on || d->month < d->opt[i].exp || (d->month == d->opt[i].exp && d->day < 14)) continue;
        if (dsr_exercise(d, i)) continue;
        long long pay = dsr_intrinsic(d, i) * d->opt[i].qty; dsr_cash(d, pay);      /* a short one in the money costs you */ dsr_gain(d, pay - d->opt[i].cost, d->month); d->opt[i].on = 0;
        snprintf(d->last, sizeof(d->last), pay ? "Option on %s settled in the money." : "Option on %s expired worthless.", d->co[d->opt[i].co].tick);
        if (d->n_news < 6) d->n_news++; memmove(d->news[1], d->news[0], sizeof(d->news[0]) * 5); memcpy(d->news[0], d->last, sizeof(d->news[0]));
    }
}
/* one contract is ten desk lots (the real contract sizes are scaled down to the desk's money); margin 5% of it */
static long long dsr_contract(int k) { return dsr_kind[k].lot * 10; }
/* futures are marked to the market every time prices move; short of cash, the bank lends (a margin call) */
static void dsr_mark(Dsr *d, const long long *was) {
    for (int k = 0; k < DSR_NFUT; k++) { long long g = d->fu[k] * dsr_contract(k) * (d->ap[k] - was[k]); d->cash += g; d->lt += g * 60 / 100; d->st += g - g * 60 / 100; }      /* US section 1256: marked to market, 60% long term */
    if (d->cash < 0) { d->debt -= d->cash; d->cash = 0; snprintf(d->last, sizeof(d->last), "Margin call: the bank lent you the shortfall."); }
}

static unsigned long long dsr_mix(unsigned long long x) {
    x += 0x9E3779B97F4A7C15ULL; x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL; x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL; return x ^ (x >> 31);
}

/* goods move a little each day or month and drift back toward their usual price; bonds move a quarter as much. */
/* ---- the government and its central bank ----
 * Government figures and the yearly tax follow our WSR_PAL-PREFERED port (gov pieces, gov_decide.c, tax_loop.c).
 * The central bank follows the Taylor rule in projects/lsr/!.lsr-nnex, meeting each quarter. Windows and Linux alike. */
static long long dsr_clamp(long long v, long long lo, long long hi) { return v < lo ? lo : v > hi ? hi : v; }
/* yields in hundredths of a percent: the long one is the prime rate plus a premium for government debt over 25% of GDP */
static long long dsr_longy(const Dsr *d) { return d->rate + dsr_clamp((d->gdebt - 2500) / 50, 0, 300); }
static long long dsr_shorty(const Dsr *d) { return dsr_longy(d) - 75; }
/* interest rate swap: which rate (p prime, l long government, s short government) */
static long long dsr_swrate(const Dsr *d, int k) { return k == 'l' ? dsr_longy(d) : k == 's' ? dsr_shorty(d) : d->rate; }
/* what a swap pays its owner over that many months at today's rate: long receives the fixed rate, short pays it */
static long long dsr_swpay(const Dsr *d, const DsrCo *c, int months) { long long v = (c->swfix - dsr_swrate(d, c->swk)) * c->swn / 120000 * months; return c->swlong ? v : -v; }
static void dsr_govbonds(Dsr *d) {
    d->ap[5] = dsr_clamp(dsr_kind[5].base * dsr_kind[5].coupon * 100 / (dsr_longy(d) > 0 ? dsr_longy(d) : 1), 40000, 200000);
    d->ap[6] = dsr_clamp(dsr_kind[6].base + (dsr_kind[6].coupon * 100 - dsr_shorty(d)) * 10, 80000, 120000);
}
static long long dsr_cpi(const Dsr *d) { long long v = 0; for (int k = 0; k < DSR_NFUT; k++) v += d->ap[k] * 1000 / dsr_kind[k].base; return v; }
static long long dsr_books(const Dsr *d) { long long v = 0; for (int i = 0; i < d->n; i++) v += d->co[i].book; return v; }
/* rate = 2 + inflation + half of (inflation - 2) + half of (growth - 3); the prime rate is 3.25 above it */
static void dsr_fed(Dsr *d) {
    long long cpi = dsr_cpi(d), bk = dsr_books(d);
    if (d->cpi_was > 0 && d->book_was > 0) {
        d->infl = dsr_clamp((cpi - d->cpi_was) * 40000 / d->cpi_was, -200, 1000); d->growth = dsr_clamp((bk - d->book_was) * 40000 / d->book_was, -500, 1000);
        long long want = dsr_clamp(200 + d->infl + (d->infl - 200) / 2 + (d->growth - 300) / 2 + 325, 325, 1500), was = d->rate;
        d->rate += dsr_clamp(want - d->rate, -25, 25);
        if (d->rate != was) snprintf(d->last, sizeof(d->last), "The central bank %s the prime rate to %lld.%02lld%%.", d->rate > was ? "raises" : "cuts", d->rate / 100, d->rate % 100);
    }
    d->cpi_was = cpi; d->book_was = bk;
}
/* US federal personal income tax on one year of the player's income. Brackets come from companies.pdl (2026 single filer). */
static long long dsr_bracket(long long lo, long long hi, const long long *upto, const int *pct, int n) {
    long long tax = 0, floor = 0;
    for (int i = 0; i < n; i++) { long long top = i == n - 1 || upto[i] <= 0 ? hi : upto[i], a = lo > floor ? lo : floor, b = hi < top ? hi : top; if (b > a) tax += (b - a) * pct[i] / 100; floor = top; }
    return tax;
}
static long long dsr_incometax(Dsr *d) {
    long long st = d->st, lt = d->lt, loss = 0;
    if (st > 0) { long long u = d->closs < st ? d->closs : st; st -= u; d->closs -= u; }      /* carried losses first */
    if (lt > 0) { long long u = d->closs < lt ? d->closs : lt; lt -= u; d->closs -= u; }
    if (st < 0 && lt > 0) { long long u = -st < lt ? -st : lt; lt -= u; st += u; }
    if (lt < 0 && st > 0) { long long u = -lt < st ? -lt : st; st -= u; lt += u; }
    if (st + lt < 0) { long long net = -(st + lt); loss = net < d->losscap ? net : d->losscap; d->closs += net - loss; st = lt = 0; }
    long long ord = d->wage + d->intr + st - loss; if (ord < 0) ord = 0;
    long long pref = lt + d->qdiv, ded = d->deduct, cut = ded < ord ? ded : ord; ord -= cut; ded -= cut; pref -= ded < pref ? ded : pref;
    long long tax = dsr_bracket(0, ord, d->ord_upto, d->ord_pct, d->n_ord) + dsr_bracket(ord, ord + pref, d->cg_upto, d->cg_pct, d->n_cg);
    long long inv = st + lt + d->qdiv + d->intr, over = ord + pref + cut - d->niit_at;      /* the 3.8% surtax on investment income */
    if (inv > 0 && over > 0 && d->niit_at > 0) tax += (inv < over ? inv : over) * d->niit / 1000;
    d->st = d->lt = d->qdiv = d->intr = d->wage = 0;
    return tax;
}
static void dsr_say(Dsr *d, const char *msg);
static void dsr_cocash(DsrCo *c, long long v);
static void dsr_sweep(Dsr *d);
static long long dsr_worth(const Dsr *d);
/* taxes on capital, as the reference names them: none is deductible. The 2% rates are its own; when a government imposes them is our rule. */
static void dsr_captax(Dsr *d, long long tax, const char *what) {
    if (tax <= 0) return;
    if (tax > d->cash) { d->debt += tax - d->cash; d->cash = 0; } else d->cash -= tax;
    char msg[128]; snprintf(msg, sizeof(msg), "%s: you pay %lld.%02lld.", what, tax / 100, tax % 100); dsr_say(d, msg);
}
/* a quarter of the yearly tax on the shares the player holds */
static void dsr_sharestax(Dsr *d) {
    long long held = 0; for (int i = 0; i < d->n; i++) if (d->co[i].held > 0) held += d->co[i].held * d->co[i].price;
    dsr_captax(d, held * d->shtax_pct / 400, "Corporate Shares Tax");
}
/* once a year
: you pay income tax, then the government holds, raises its corporate rate or cuts spending */
static void dsr_taxyear(Dsr *d) {
    long long due = dsr_incometax(d), owe = due - d->prepaid; d->paid_tax = due; d->prepaid = 0;      /* settle against the quarterly payments */
    if (owe > d->cash) { d->debt += owe - d->cash; d->cash = 0; } else d->cash -= owe;      /* a negative amount is your refund */
    if (due || owe) { char msg[128]; long long a = owe < 0 ? -owe : owe; snprintf(msg, sizeof(msg), "Year-end income tax %s of %lld.%02lld.", owe < 0 ? "refund" : "payment", a / 100, a % 100); dsr_say(d, msg); }
    if (!d->gov[0]) return;
    long long over = dsr_worth(d) - 100000000000LL; if (over > 0) dsr_captax(d, over * d->wealth_pct / 100, "Wealth Tax");      /* net worth past 1 billion */
    if (d->gdebt > 4000 && d->wealth_pct == 2) { d->wealth_pct = 3; dsr_say(d, "Government increases the Wealth Tax rate to 3%."); }
    else if (d->gdebt > 3000 && !d->wealth_pct) { d->wealth_pct = 2; dsr_say(d, "Government imposes a 2% Wealth Tax on billionaires."); }
    else if (d->gdebt > 3500 && !d->shtax_pct) { d->shtax_pct = 2; dsr_say(d, "Government imposes a 2% Corporate Shares Tax."); }
    d->rev = d->tax0 ? d->rev0 * d->tax / d->tax0 : d->rev0;
    long long net = d->rev - d->spend;
    if (d->gdp > 0) d->gdebt = dsr_clamp(d->gdebt - net * 10000 / d->gdp, 0, 30000);
    if (d->gdp > 0 && net * 100 < -2 * d->gdp) { if (d->gdebt > 5000) d->spend = d->spend * 95 / 100; else d->tax++; }
}
/* a company pays the corporate rate on what it earns; a loss pays nothing */
static long long dsr_after_tax(const Dsr *d, long long earned) { return d->gov[0] && earned > 0 ? earned - earned * d->tax / 100 : earned; }

static void dsr_saleday(Dsr *d);
static void dsr_quarter(Dsr *d);
static void dsr_note(Dsr *d);
static void dsr_goods_move(Dsr *d, unsigned long long salt, long long span, int pull) {
    long long was[DSR_NFUT]; memcpy(was, d->ap, sizeof(was));
    for (int k = 0; k < DSR_NA; k++) {
        unsigned long long r = dsr_mix((unsigned long long)d->seed * 31ULL + salt * 101ULL + (unsigned long long)k);
        long long s = dsr_kind[k].coupon ? span / 4 + 1 : span, n = (long long)(r % (unsigned long long)(2 * s + 1)) - s;
        long long to = dsr_kind[k].base; int by = 50;
        if (d->w.on && k < DSR_NFUT) { to = to * d->w.g[k].fair / 1000; by = pull; n /= 3; }      /* the world's stocks set where the price heads */
        d->ap[k] += (to - d->ap[k]) / by + d->ap[k] * n / 1000; if (d->ap[k] < 1) d->ap[k] = 1;
    }
    dsr_govbonds(d);
    dsr_mark(d, was);
}

static void dsr_books_open(DsrCo *c);      /* a bank or insurer starts with its loans and deposits */
static void dsr_lend_open(Dsr *d);
/* a new game with the first n companies (0 or too many = all of them). */
static void dsr_reset(Dsr *d, long long n) {
    d->n = n > 0 && n < d->all ? (int)n : d->all; memset(d->pmh, 0, sizeof(d->pmh)); memset(&d->w, 0, sizeof(d->w));
    for (int i = 0; i < d->all; i++) { DsrCo *c = &d->co[i]; if (!c->tick0[0]) { memcpy(c->tick0, c->tick, sizeof c->tick); memcpy(c->name0, c->name, sizeof c->name); } else { memcpy(c->tick, c->tick0, sizeof c->tick); memcpy(c->name, c->name0, sizeof c->name); } c->bq = c->ofq = c->aof = 0; c->pilot = 0; }
    d->st = d->lt = d->qdiv = d->intr = d->wage = d->closs = 0; memset(d->gcost, 0, sizeof(d->gcost)); memset(d->gsince, 0, sizeof(d->gsince)); d->rate = d->rate0; d->tax = d->tax0; d->gcash = d->gcash0; d->rev = d->rev0; d->spend = d->spend0; d->gdebt = d->gdebt0; d->cpi_was = d->book_was = d->infl = d->growth = d->paid_tax = d->wealth_pct = d->shtax_pct = 0;
    memset(d->opt, 0, sizeof(d->opt)); memset(d->copt, 0, sizeof(d->copt)); memset(d->eso, 0, sizeof(d->eso)); memset(d->fu, 0, sizeof(d->fu)); d->cash = d->start; d->started = d->st2 = d->st3 = -24; d->rum_at = 0; d->turns = 0; d->moves = 0; d->pending = 0; for (int b = 0; b < DSR_BOTS; b++) d->bcash[b] = d->start; d->day = 0; d->on = 0; for (int k = 0; k < DSR_NA; k++) { d->ap[k] = dsr_kind[k].base; d->ah[k] = 0; } d->debt = 0; d->month = 0; d->pick = 0; d->years = 0; d->level = 1; d->nbots = d->nbots0;
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; c->shorted = c->sbasis = c->smark = 0; memset(c->own, 0, sizeof(c->own)); c->corp = c->omark = 0; c->cash = c->cash0; c->sales = c->sales0; c->afee = 6; c->disq = 0; memcpy(c->adviser, c->adviser0, sizeof(c->adviser)); c->sued = -100; c->adv = 0; c->taxloss = c->taxloss0; c->kind = c->kind0; c->price_start = c->price0; c->book_start = c->book0; c->held = c->paid = c->since = c->bpaid = c->bsince = 0; c->watched = 0; c->ceosince = 0; c->ceo = c->div = c->prod = c->growth = 0; c->eff = 0; c->reserve = 0; c->shares = d->shares; c->born = -1000; c->bonds = c->coupon = c->mybonds = 0; c->swn = c->swfix = c->swk = c->swlong = c->swleft = 0; c->asset_month = -1; for (int b = 0; b < DSR_BOTS; b++) c->bot[b] = 0; c->offered = -12; c->price = c->last_price = c->price0; c->book = c->book0; c->nh = 1; c->hp[0] = c->price; c->hb[0] = c->book; }
    d->out = 0; memset(d->flt, 0, sizeof(d->flt)); d->prepaid = 0; d->lender = -1; for (int i = 0; i < d->n; i++) { dsr_books_open(&d->co[i]); if (d->co[i].kind == 1 && d->lender < 0) d->lender = i; }
    dsr_lend_open(d);
}

/* Choosing how much (2026-12-28). The reference asks what share of a company to buy and shows the most you can afford; past
   5% it is a public offer to all holders, 5% to 15% over the market, more for bigger blocks (its help). The exact steps are OURS. */
static long long dsr_offerpx(const DsrCo *c, long long qty, int level) {
    long long pct = c->shares > 0 ? qty * 100 / c->shares : 0, over = pct <= 5 ? 0 : 50 + (pct - 5) * 2; if (over > 150) over = 150;
    if (over && level > 1) over += (level - 1) * 20;      /* harder levels pay a bigger premium (its help); the size is OURS */
    return c->price + c->price * over / 1000; }
static long long dsr_botheld(const DsrCo *c);
/* shares a buy of pct percent of the company means; pct 0 = the most the cash pays for */
static long long dsr_buyqty(const Dsr *d, const DsrCo *c, int pct) {
    long long free_ = c->shares - c->held - dsr_botheld(c); if (free_ < 0) free_ = 0;
    if (pct) { long long q = c->shares * pct / 100; return q < free_ ? q : free_; }
    long long lo = 0, hi = free_; while (lo < hi) { long long m = (lo + hi + 1) / 2; if (dsr_cost(d, m, dsr_offerpx(c, m, d->level)) <= d->cash) lo = m; else hi = m - 1; } return lo; }
static long long dsr_botheld(const DsrCo *c) { long long v = c->corp; for (int b = 0; b < DSR_BOTS; b++) v += c->bot[b]; return v; }

/* The computer players (our own simple rule; the real game's is not known): when your turn ends each sells one lot of
   anything priced a fifth above book, then buys one lot of the lowest price-to-book company that is at or below book. */
static void dsr_bots(Dsr *d) {
    for (int b = 0; b < d->nbots && b < DSR_BOTS; b++) {
        for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (c->bot[b] >= d->lot && c->price * 100 > c->book * 120) { c->bot[b] -= d->lot; d->bcash[b] += dsr_proceeds(d, d->lot, c->price); break; } }
        int best = -1;
        for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i];
            if (!c->shares || c->price > c->book || c->held + dsr_botheld(c) + d->lot > c->shares || d->bcash[b] < dsr_cost(d, d->lot, c->price)) continue;
            if (best < 0 || c->price * d->co[best].book < d->co[best].price * c->book) best = i; }
        if (best < 0) continue;
        DsrCo *c = &d->co[best]; c->bot[b] += d->lot; d->bcash[b] -= dsr_cost(d, d->lot, c->price);
        if (d->set[SET_NOPOP]) continue;      /* Suppress Popups: no small headlines */
        snprintf(d->last, sizeof(d->last), "bot-%d bought %lld %s.", b + 1, d->lot, c->tick);
        if (d->n_news < 6) d->n_news++; memmove(d->news[1], d->news[0], sizeof(d->news[0]) * 5); memcpy(d->news[0], d->last, sizeof(d->news[0]));
    }
}

/* ---- banks and insurers ----
 * What they hold follows the reference game's text (business, consumer, prime and subprime mortgage loans, deposits,
 * interbank debt, insurers' policy reserves). Every size, rate spread and loss rate below is our own. */
static void dsr_books_open(DsrCo *c) {
    long long e = c->book * c->shares; memset(c->loan, 0, sizeof(c->loan)); c->dep = 0;
    if (c->kind == 1) { c->loan[0] = 3 * e; c->loan[1] = e; c->loan[2] = e + e / 2; c->loan[3] = e / 2; c->dep = 5 * e; }
    else if (c->kind == 2) { c->dep = 3 * e; c->loan[3] = e; }
}
static long long dsr_loans(const DsrCo *c) { return c->loan[0] + c->loan[1] + c->loan[2] + c->loan[3]; }
/* what a bank owes other banks: the loans its deposits and own money do not cover */
static long long dsr_interbank(const DsrCo *c) { long long v = dsr_loans(c) - c->dep - c->book * c->shares; return v > 0 ? v : 0; }
/* a bank's business loans are to named companies. Only the A rate (prime plus one) was seen in the reference game;
 * the other ratings and their spreads are our own, set by the borrower's price against its book. */
static const char *dsr_rating(const DsrCo *c) { long long p = c->book ? c->price * 100 / c->book : 0; return p >= 120 ? "AAA" : p >= 100 ? "A" : p >= 80 ? "BBB" : "BB"; }
static long long dsr_spread(const DsrCo *c) { long long p = c->book ? c->price * 100 / c->book : 0; return p >= 120 ? 0 : p >= 100 ? 100 : p >= 80 ? 200 : 300; }
/* shares out each bank's opening business loans among the ordinary companies, one lender each */
static void dsr_lend_open(Dsr *d) {
    int bank[DSR_MAX], nb = 0, cnt[DSR_MAX] = {0};
    for (int i = 0; i < d->n; i++) { d->co[i].lent = 0; d->co[i].lby = -1; d->co[i].frozen = 0; if (d->co[i].kind == 1) bank[nb++] = i; }
    for (int i = 0, t = 0; nb && i < d->n; i++) if (!d->co[i].kind) { d->co[i].lby = bank[t++ % nb]; cnt[d->co[i].lby]++; }
    for (int i = 0; i < d->n; i++) if (d->co[i].kind == 1 && !cnt[i]) d->co[i].loan[0] = 0;
    for (int i = 0; i < d->n; i++) if (d->co[i].lby >= 0) d->co[i].lent = d->co[d->co[i].lby].loan[0] / cnt[d->co[i].lby];
    for (int b = 0; b < nb; b++) { long long sum = 0; for (int i = 0; i < d->n; i++) if (d->co[i].lby == bank[b]) sum += d->co[i].lent; d->co[bank[b]].loan[0] = sum; }
}
/* what a loan not on this bank's books is offered for: 108 percent, as seen */
static long long dsr_loanprice(const DsrCo *borrower, long long amount) { (void)borrower; return amount * 108 / 100; }
/* the size of a loan on offer: what another bank holds, else what the borrower could be lent (a fifth of its book) */
static long long dsr_offered(const DsrCo *c) { return c->lent > 0 ? c->lent : c->book * c->shares / 5; }
/* yearly interest on loan kind k, in hundredths of a percent */
static long long dsr_loanrate(const Dsr *d, int k) { return k == 0 ? d->rate : k == 1 ? d->rate + 400 : k == 2 ? dsr_longy(d) + 100 : d->rate + 500; }
/* one month of a bank's or insurer's profit, in cents for the whole company */
static long long dsr_finprofit(Dsr *d, DsrCo *c, unsigned long long r) {
    long long e = c->book * c->shares, y = 0;
    if (c->kind == 1) {
        static const int loss[4] = {100, 300, 50, 500};
        for (int k = 0; k < 4; k++) y += c->loan[k] * (dsr_loanrate(d, k) - loss[k] * (d->growth < 0 ? 2 : 1)) / 10000;
        for (int i = 0; i < d->n; i++) if (d->co[i].lby >= 0 && &d->co[d->co[i].lby] == c) y += d->co[i].lent * dsr_spread(&d->co[i]) / 10000;

        long long spare = e + c->dep - dsr_loans(c);
        if (spare > 0) y += spare * dsr_shorty(d) / 10000;
        y -= c->dep * (dsr_shorty(d) - 150) / 10000 + dsr_interbank(c) * (d->rate - 300) / 10000 + dsr_loans(c) * 200 / 10000;
    } else {
        long long bonds = e + c->dep - c->loan[3], cost = 700 + (long long)((r >> 8) % 801) - 400;      /* underwriting: 3 to 11 percent of reserves */
        y = bonds * dsr_longy(d) / 10000 + c->loan[3] * (dsr_loanrate(d, 3) - 500) / 10000 - c->dep * cost / 10000;
    }
    y /= 12;
    if ((r >> 24) % 60 == 0 && c->loan[3] > 0) { long long bust = c->loan[3] / 5; c->loan[3] -= bust; y -= bust; snprintf(d->last, sizeof(d->last), "Subprime losses hit %s.", c->tick); }
    return y;
}

/* ---- database search (the reference game's General menu, from its help file) ----
 * Eight of its tests; ours have no forecasts, management or analyst ratings yet. Each button steps through these values, 0 = off.
 * Earnings are our own measure: the change in book value per share over the last year plus the dividend. */
static const int dsr_fltv[DSR_NFLT][6] = { {0,5,10,20,30}, {0,20,15,10,5}, {0,150,125,100,80}, {0,1,3,5,8}, {0,5000,10000,20000,50000}, {0,1,2,3}, {0,1,2,3}, {0,1}, {0,50000,20000,10000,5000}, {0,1,2,3}, {0,1,2,3,4,5}, {0,1}, {0,5,10,25,50}, {0,1} };
static int dsr_fltn(int k) { int n = 1; while (n < 6 && dsr_fltv[k][n]) n++; return n; }
/* An industry's supply and demand situation, read from the commodity prices it sells at or buys at. OURS: miners sell gold
   and silver; food companies buy wheat and corn; shippers and utilities burn oil. Other industries have no modelled goods.
   x is in thousandths: above 0 is better than usual for the industry. */
static int dsr_indx(const char *ind, const long long *pm, long long *x) {
    if (!strcmp(ind, "Mining")) *x = (pm[1] + pm[2]) / 2 - 1000;
    else if (!strcmp(ind, "Food")) *x = 1000 - (pm[3] + pm[4]) / 2;
    else if (!strcmp(ind, "Shipping") || !strcmp(ind, "Utilities")) *x = (1000 - pm[0]) / 2;
    else return 0;
    return 1; }
static void dsr_pmnow(const Dsr *d, long long *pm) { for (int k = 0; k < DSR_NFUT; k++) pm[k] = d->ap[k] * 1000 / dsr_kind[k].base; }
/* -1 no modelled goods or not an industrial, 1 better than three months ago, 0 not */
static int dsr_improving(const Dsr *d, const DsrCo *c) {
    long long pm[DSR_NFUT], x, was; if (c->kind) return -1; dsr_pmnow(d, pm); if (!dsr_indx(c->ind, pm, &x)) return -1;
    if (d->month < 4) return 0; dsr_indx(c->ind, d->pmh[(d->month - 3) % 4], &was); return x > was; }
/* Custom economy only: what the situation adds to a month's earnings per share, a tenth of a percent of book for each 0.1x */
static long long dsr_indearn(const Dsr *d, const DsrCo *c) {
    long long pm[DSR_NFUT], x; if (!d->w.on || c->kind) return 0; dsr_pmnow(d, pm); if (!dsr_indx(c->ind, pm, &x)) return 0;
    long long v = c->book * dsr_clamp(x, -500, 500); return (v < 0 ? v - 50000 : v + 50000) / 100000; }   /* to the nearest cent */
/* earnings per share for the year ending `back` years ago; 0 when the history is too short to say */
static int dsr_eps(const DsrCo *c, int back, long long *e) {
    int end = c->nh - 1 - 12 * back, from = end - 12; if (from < 0) { if (back || c->nh < 2) return 0; from = 0; }
    *e = (c->hb[end] - c->hb[from]) * 12 / (end - from) + c->div; return 1; }
/* The two ratings are OUR formulas (2026-12-27, the owner said to make simple ones): the reference names the ratings but not
   how it works them out. Management: return on equity against the industry average (the market average if it is alone there), a tenth either side. Analyst: price
   to book (cheaper is better) plus one step for good or poor management. A company with no shares on the market has none. */
static const char *const dsr_mgmtname[4] = {"", "Good", "Average", "Poor"}, *const dsr_analystname[6] = {"not traded", "Strong Buy", "Buy", "Hold", "Sell", "Strong Sell"};
static long long dsr_public(const DsrCo *c) { return c->shares - c->held - dsr_botheld(c); }
static int dsr_roe(const DsrCo *c, long long *r) { long long e = 0; if (!dsr_eps(c, 0, &e) || c->book <= 0) return 0; *r = e * 1000 / c->book; return 1; }      /* tenths of a percent */
static int dsr_mgmt(const Dsr *d, const DsrCo *c) {
    long long mine = 0, x = 0, sum = 0, all = 0; int n = 0, m = 0; if (!dsr_roe(c, &mine)) return 2;      /* no history yet */
    for (int i = 0; i < d->n; i++) if (d->co[i].shares && d->co[i].kind != 3 && dsr_roe(&d->co[i], &x)) { all += x; m++; if (!strcmp(d->co[i].ind, c->ind)) { sum += x; n++; } }
    long long avg = n > 1 ? sum / n : m ? all / m : mine;      /* alone in its industry: compare with the whole market */
    long long by = llabs(avg) / 10 > 0 ? llabs(avg) / 10 : 1; return mine >= avg + by ? 1 : mine <= avg - by ? 3 : 2; }
static int dsr_analyst(const Dsr *d, const DsrCo *c) {
    if (dsr_public(c) <= 0) return 0;
    long long p = c->book > 0 ? c->price * 100 / c->book : 999; int m = dsr_mgmt(d, c);
    int v = (p < 80 ? 2 : p < 100 ? 1 : p <= 120 ? 0 : p <= 150 ? -1 : -2) + (m == 1 ? 1 : m == 3 ? -1 : 0);
    return v >= 2 ? 1 : v == 1 ? 2 : v == 0 ? 3 : v == -1 ? 4 : 5; }
static int dsr_anyflt(const Dsr *d) { for (int k = 0; k < DSR_NFLT; k++) if (dsr_fltv[k][d->flt[k]]) return 1; return 0; }
/* "Earnings up next quarter" (2026-12-27): the reference compares the last quarter with a projection of the next. OURS: the projection is three months of
 * what the company's present settings and holdings earn, with no luck in it (no expansion failures), so it can be wrong. Banks and insurers live on
 * their books and are not projected. 0 when there is no full quarter yet. */
static int dsr_nextq(const Dsr *d, const DsrCo *c, long long *last, long long *next) {
    if (c->kind || !c->shares || c->nh < 4) return 0;
    long long earn = c->book * (d->grow + c->eff / 120 + c->growth / 5) / 1000 + dsr_indearn(d, c), spend = (c->book * c->prod + 5000) / 10000; if (c->frozen && earn > 0) earn /= 2;
    long long m = dsr_after_tax(d, earn - spend); if (c->ceo) m -= (c->book + 500) / 1000;
    if (c->bonds) m += dsr_after_tax(d, c->bonds * (1000 - c->coupon) / 120000 / c->shares);
    for (int j = 0; j < d->n; j++) if (c->own[j]) m += c->own[j] * d->co[j].div / 12 / c->shares;
    *last = c->hb[c->nh - 1] - c->hb[c->nh - 4] + 3 * ((c->div + 6) / 12); *next = 3 * m; return 1;
}
static int dsr_match(const Dsr *d, const DsrCo *c) {      /* the reference help: a search never lists funds */
    if (c->kind == 3) return 0;
    if (!c->shares) return 0;
    long long e = 0, was = 0; int have = dsr_eps(c, 0, &e), v;
    if ((v = dsr_fltv[0][d->flt[0]]) && (!have || c->book <= 0 || e * 100 < c->book * v)) return 0;      /* return on equity at least v% */
    if ((v = dsr_fltv[1][d->flt[1]]) && (!have || e <= 0 || c->price > e * v)) return 0;                  /* price to earnings at most v */
    if ((v = dsr_fltv[2][d->flt[2]]) && c->price * 100 > c->book * v) return 0;                          /* price at most v% of book */
    if ((v = dsr_fltv[3][d->flt[3]]) && c->div * 100 < c->price * v) return 0;                           /* dividend yield at least v% */
    if ((v = dsr_fltv[4][d->flt[4]]) && c->price * c->shares < (long long)v * 100) return 0;             /* market value at least v */
    for (int y = 0; y < dsr_fltv[5][d->flt[5]]; y++) if (!dsr_eps(c, y, &e) || !dsr_eps(c, y + 1, &was) || e <= was) return 0;
    if ((v = dsr_fltv[6][d->flt[6]])) { long long p = c->book ? c->price * 100 / c->book : 0; if (p < (v == 1 ? 80 : v == 2 ? 100 : v == 3 ? 120 : 0)) return 0; }      /* BBB, A, AAA */
    if (dsr_fltv[7][d->flt[7]] && !c->bonds) return 0;
    if ((v = dsr_fltv[8][d->flt[8]]) && c->price * c->shares > (long long)v * 100) return 0;             /* market value at most v */
    if ((v = dsr_fltv[9][d->flt[9]]) && dsr_mgmt(d, c) > v) return 0;                                    /* management at least Good, Average or Poor */
    if ((v = dsr_fltv[10][d->flt[10]]) && dsr_analyst(d, c) != v) return 0;                              /* exactly this analyst rating */
    if (dsr_fltv[11][d->flt[11]] && dsr_public(c) <= 0) return 0;
    if ((v = dsr_fltv[12][d->flt[12]]) && (!dsr_nextq(d, c, &was, &e) || (was > 0 ? e * 100 < was * (100 + v) : e <= 0))) return 0;   /* projected up at least v% */
    if (dsr_fltv[13][d->flt[13]] && !c->kind && dsr_improving(d, c) != 1) return 0;      /* the reference help: only industrials are tested */
    return 1; }

/* ---- Misc menu: stock splits and prepaying income tax (rules from the reference game's help file) ----
 * n > 0 splits n for 1 (price at least 10.00 and not below 3.00 after), n < 0 is 1 for -n (not over 100.00). */
static int dsr_cansplit(const DsrCo *c, long long n) {
    if (!c->shares || n > 10 || n < -10 || (n > -2 && n < 2)) return 0;
    return n > 0 ? c->price >= 1000 && c->price / n >= 300 : c->price <= 10000 && c->shares % -n == 0 && c->held % -n == 0 && c->shorted % -n == 0; }
static void dsr_split(Dsr *d, int i, long long n) {
    DsrCo *c = &d->co[i]; long long up = n > 0 ? n : 1, dn = n < 0 ? -n : 1;
    long long *per[] = { &c->price, &c->book, &c->last_price, &c->price_start, &c->book_start };
    for (int k = 0; k < 5; k++) { *per[k] = *per[k] * dn / up; if (*per[k] < 1) *per[k] = 1; }
    for (int k = 0; k < c->nh; k++) { c->hp[k] = c->hp[k] * dn / up; c->hb[k] = c->hb[k] * dn / up; }
    c->omark = c->omark * dn / up; c->corp = 0; for (int h = 0; h < d->n; h++) { d->co[h].own[i] = d->co[h].own[i] * up / dn; c->corp += d->co[h].own[i]; } c->smark = c->smark * dn / up; c->shorted = c->shorted * up / dn; c->div = (int)(c->div * dn / up); c->shares = c->shares * up / dn; c->held = c->held * up / dn;
    for (int b = 0; b < DSR_BOTS; b++) c->bot[b] = c->bot[b] * up / dn;
    for (int o = 0; o < DSR_NESO; o++) if (d->eso[o].on && d->eso[o].co == i) { d->eso[o].strike = d->eso[o].strike * dn / up; d->eso[o].qty = d->eso[o].qty * up / dn; }
    for (int o = 0; o < DSR_NCOPT; o++) if (d->copt[o].on && d->copt[o].co == i) { d->copt[o].strike = d->copt[o].strike * dn / up; d->copt[o].qty = d->copt[o].qty * up / dn; }
    for (int o = 0; o < DSR_NOPT; o++) if (d->opt[o].on && d->opt[o].co == i) { d->opt[o].strike = d->opt[o].strike * dn / up; d->opt[o].qty = d->opt[o].qty * up / dn; }
}
/* one press prepays a borrow-sized step, at most 20% of net worth and at most cash plus unused credit */
static long long dsr_prepayable(const Dsr *d) {
    long long w = dsr_worth(d), a = d->step, have = d->cash + dsr_room(d);
    if (a > w / 5) a = w / 5; if (a > have) a = have; return a > 0 ? a : 0; }

/* transactions also run out as time passes: one at mid quarter and one at its end (game help), so five last 2.5 quarters */
static void dsr_lose(Dsr *d) { if (d->max_moves > 0 && !d->out) d->moves++; }

/* one month: book value grows, each price moves toward a little above book, shakes, and now and then jumps; then loan interest is due. */
static void dsr_solvency(Dsr *d);
static void dsr_say(Dsr *d, const char *msg);
static void dsr_cocash(DsrCo *c, long long v);
static void dsr_estimate(Dsr *d);
/* An exchange-traded fund (2026-12-27). From the reference help: an adviser (a broker or an insurer) is paid 0.2 to 1.0 percent of the fund's assets
   a year, a quarter of it each quarter. OURS: the fund holds the operating companies it follows by market value, so its asset value per share moves
   as theirs do and it trades at that value; it pays their average dividend yield; nobody can control it. Not built: the two-yearly review, new
   shares, firing the adviser and tax are in dsr_fund_review and below. */
static void dsr_fund_month(Dsr *d, int i) {
    DsrCo *c = &d->co[i]; long long now = 0, was = 0, pay = 0;
    for (int j = 0; j < d->n; j++) { const DsrCo *m = &d->co[j]; if (m->kind || !m->shares || m->last_price <= 0 || (c->follows[0] && strcmp(m->ind, c->follows))) continue;
        now += m->price * m->shares; was += m->last_price * m->shares; pay += (long long)m->div * m->shares; }
    long long before = c->book;
    if (was > 0) c->book = (c->book * now + was / 2) / was;
    { long long own = c->held; for (int j = 0; j < d->n; j++) own += d->co[j].own[i];      /* the help: over 15% in one hand and it is no longer tax exempt */
      if (!c->disq && own * 100 > c->shares * 15) { c->disq = 1; char msg[128]; snprintf(msg, sizeof(msg), "%s is over 15%% owned: its gains are taxed from now on.", c->tick); dsr_say(d, msg); }
      if (c->disq && c->book > before) c->book = before + dsr_after_tax(d, c->book - before); }
    c->div = now > 0 ? (int)(c->book * pay / now) : 0;
    if (d->month % 3 == 0) { int a = dsr_find(d, c->adviser); long long fee = c->book * c->shares * c->afee / 4000;
        if (a >= 0 && d->co[a].shares > 0) { c->book -= (fee + c->shares / 2) / c->shares; dsr_cocash(&d->co[a], fee); d->co[a].book += dsr_after_tax(d, fee) / d->co[a].shares; } }
    if (c->book < 1) c->book = 1;
    c->price = c->book;
    { long long divs = (c->held * c->div + 6) / 12; d->cash += divs; d->paid_out += divs; d->qdiv += divs; }
    if (c->nh == DSR_HIST) { memmove(c->hp, c->hp + 1, sizeof(c->hp[0]) * (DSR_HIST - 1)); memmove(c->hb, c->hb + 1, sizeof(c->hb[0]) * (DSR_HIST - 1)); c->nh--; }
    c->hp[c->nh] = c->price; c->hb[c->nh] = c->book; c->nh++;
}
/* The two-yearly review. From the reference help: very poor results may make the fund fire its adviser and take another; good results against the market
   may bring new shares, so more assets to be paid on. OURS: the change in asset value over two years against all operating companies; 15 points behind
   fires, 5 ahead adds a tenth more shares, and the new adviser is another insurer picked by chance. */
static void dsr_fund_review(Dsr *d, int i) {
    DsrCo *c = &d->co[i]; if (c->nh < 25 || c->hb[c->nh - 25] <= 0) return;
    long long now = 0, was = 0; for (int j = 0; j < d->n; j++) { const DsrCo *m = &d->co[j]; if (m->kind == 3 || !m->shares || m->nh < 25) continue; now += m->price * m->shares; was += m->hp[m->nh - 25] * m->shares; }
    if (was <= 0) return;
    long long mine = c->book * 100 / c->hb[c->nh - 25], market = now * 100 / was; char msg[128];
    if (mine + 15 < market) {
        int pool[DSR_MAX], n = 0; for (int j = 0; j < d->n; j++) if (d->co[j].kind == 2 && d->co[j].shares && strcmp(d->co[j].tick, c->adviser)) pool[n++] = j;
        if (!n) return;
        int a = pool[dsr_mix((unsigned long long)d->seed * 31ULL + (unsigned long long)d->month * 7ULL + (unsigned long long)i) % (unsigned long long)n];
        snprintf(msg, sizeof(msg), "%s fires %s as adviser; %s takes over.", c->tick, c->adviser, d->co[a].tick); snprintf(c->adviser, sizeof(c->adviser), "%s", d->co[a].tick); c->afee = 6; dsr_say(d, msg); }
    else if (mine > market + 5) { c->shares += c->shares / 10; snprintf(msg, sizeof(msg), "%s beat the market over two years and issues new shares.", c->tick); dsr_say(d, msg); }
}
/* how many funds this company advises */
static int dsr_advises(const Dsr *d, const DsrCo *c) { int n = 0; for (int i = 0; i < d->n; i++) n += d->co[i].kind == 3 && d->co[i].shares && !strcmp(d->co[i].adviser, c->tick); return n; }

/* The year-end bonus (2026-12-27). From the reference help: up to 5 times the yearly base salary when earnings are positive and up more than 15% for
   several years running, counted only while you have been chief executive; doubled with 51% of the stock; and with 51% still 1 times the base when
   earnings did not grow. OURS: the base is twelve monthly salaries, "several" is two or more, and the multiple is the number of such years. */
static void dsr_bonus(Dsr *d) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->ceo || !c->shares) continue;
        long long years = (d->month - c->ceosince) / 12, e = 0, was = 0; int streak = 0;
        while (streak < 5 && streak < years && dsr_eps(c, streak, &e) && dsr_eps(c, streak + 1, &was) && was > 0 && e * 100 > was * 115) streak++;
        int mult = streak >= 2 ? streak : 0, major = c->held * 100 >= c->shares * 51;
        if (major) mult = mult ? 2 * mult : 1;
        if (!mult) continue;
        long long pay = c->book * c->shares * 12 / 1000 * mult; char msg[128];
        c->book -= pay / c->shares; if (c->book < 1) c->book = 1; d->cash += pay; d->wage += pay;
        snprintf(msg, sizeof(msg), "Year-end bonus from %s: %lld.%02lld.", c->tick, pay / 100, pay % 100); dsr_say(d, msg); }
}
/* ---- executive stock options (2026-12-27). From the reference help: in the first month of a quarter the chief executive of a publicly traded company
 * gets 2-year call options at the higher of 5.00 or the price, if the latest quarter's profit is positive and above the year-before quarter: 1% of the
 * stock, 2% if up over 15%, 3% if you also hold over 50%. None until the calendar year after you were elected. They vest after a year; unvested ones
 * are lost if you are neither chief executive nor in control. Selling one back, or its value at expiry, is paid by the company. With Exercise Options
 * on, expiry exercises instead: OURS is that the company issues new shares. The pay is ordinary income, as US tax treats it. */
static int dsr_esofind(const Dsr *d, int co) { int n = -1; for (int i = 0; i < DSR_NESO; i++) if (d->eso[i].on && d->eso[i].co == co && (n < 0 || d->eso[i].exp < d->eso[n].exp)) n = i; return n; }
static long long dsr_esoval(const Dsr *d, int i) {
    long long p = d->co[d->eso[i].co].price, k = d->eso[i].strike, in = p > k ? p - k : 0, gap = p > k ? p - k : k - p, tv = dsr_tv(p, d->eso[i].exp - d->month);
    tv = gap * 4 >= p ? 0 : tv * (p - gap * 4) / (p ? p : 1);
    return (in + tv) * d->eso[i].qty;
}
static void dsr_esosell(Dsr *d, int i, long long v) {
    DsrCo *c = &d->co[d->eso[i].co]; char msg[128]; d->eso[i].on = 0;
    if (v <= 0 || !c->shares) { snprintf(msg, sizeof(msg), "Your executive options on %s expired worthless.", c->tick); dsr_say(d, msg); return; }
    d->cash += v; d->wage += v; dsr_cocash(c, -v); c->book -= v / c->shares; if (c->book < 1) c->book = 1;
    snprintf(msg, sizeof(msg), "%s pays you %lld.%02lld for your executive options.", c->tick, v / 100, v % 100); dsr_say(d, msg);
}
static int dsr_esoexercise(Dsr *d, int i) {
    DsrCo *c = &d->co[d->eso[i].co]; long long q = d->eso[i].qty, k = d->eso[i].strike, cost = k * q; char msg[128];
    if (!c->shares || c->price <= k || c->shorted || cost > d->cash + dsr_room(d)) return 0;
    dsr_cash(d, -cost); d->wage += (c->price - k) * q; if (!c->held) c->since = d->month; c->paid += c->price * q; c->held += q;
    c->book = (c->book * c->shares + cost) / (c->shares + q); if (c->book < 1) c->book = 1; c->shares += q; dsr_cocash(c, cost); d->eso[i].on = 0;
    snprintf(msg, sizeof(msg), "You exercise your executive options: %lld new %s.", q, c->tick); dsr_say(d, msg); return 1;
}
/* lost when you are neither chief executive nor in control before they vest; ended at the middle of the expiry month */
static void dsr_esocheck(Dsr *d) {
    for (int i = 0; i < DSR_NESO; i++) { if (!d->eso[i].on) continue;
        DsrCo *c = &d->co[d->eso[i].co]; char msg[128];
        if (!c->shares) { d->eso[i].on = 0; continue; }
        if (d->month < d->eso[i].vest && !c->ceo && !dsr_control(d, c)) { d->eso[i].on = 0; snprintf(msg, sizeof(msg), "Your unvested options on %s are revoked.", c->tick); dsr_say(d, msg); continue; }
        if (d->month < d->eso[i].exp || (d->month == d->eso[i].exp && d->day < 14)) continue;
        if (d->set[SET_EXOPT] && dsr_esoexercise(d, i)) continue;
        long long in = c->price - d->eso[i].strike; dsr_esosell(d, i, in > 0 ? in * d->eso[i].qty : 0); }
}
/* the quarterly grant */
static void dsr_esogrant(Dsr *d) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i];
        if (!c->ceo || c->held >= c->shares || c->nh < 16 || d->month / 12 <= c->ceosince / 12) continue;      /* not publicly traded, or too soon */
        long long q = c->hb[c->nh - 1] - c->hb[c->nh - 4] + c->div / 4, was = c->hb[c->nh - 13] - c->hb[c->nh - 16] + c->div / 4;
        if (q <= 0 || q <= was) continue;
        int pct = was > 0 && q * 100 > was * 115 ? (c->held * 2 > c->shares ? 3 : 2) : 1, s = 0; while (s < DSR_NESO && d->eso[s].on) s++; if (s >= DSR_NESO) continue;
        d->eso[s].on = 1; d->eso[s].co = i; d->eso[s].strike = c->price > 500 ? c->price : 500; d->eso[s].qty = c->shares * pct / 100 > 0 ? c->shares * pct / 100 : 1; d->eso[s].exp = d->month + 24; d->eso[s].vest = d->month + 12;
        char msg[128]; snprintf(msg, sizeof(msg), "%s grants you %lld stock options at %lld.%02lld.", c->tick, d->eso[s].qty, d->eso[s].strike / 100, d->eso[s].strike % 100); dsr_say(d, msg); }
}
/* Physical goods cost money to keep, at the reference's own figures: a year's storage for each unit (oil 2.50 a barrel, gold 1.00 and silver 0.25 an
   ounce, grain 0.25 a bushel) plus insurance at 3 percent of value, charged monthly. The charges go into the cost basis, as carrying charges may for US tax.
   Grain also shrinks now and then; the reference does not say how fast, so one month in six taking 2 percent is our figure. */
static const long long dsr_store[5] = {250, 100, 25, 25, 25};
static void dsr_storage(Dsr *d) {
    long long due = 0;
    for (int k = 0; k < 5; k++) { if (d->ah[k] <= 0) continue;
        long long fee = (d->ah[k] * dsr_store[k] + d->ah[k] * d->ap[k] * 3 / 100) / 12; due += fee; d->gcost[k] += fee;
        if (k >= 3 && (d->month * 7 + k + d->seed) % 6 == 0) { long long lost = d->ah[k] * 2 / 100; if (lost > 0) { d->ah[k] -= lost;
            char msg[128]; snprintf(msg, sizeof(msg), "%lld units of stored %s have spoiled.", lost, dsr_kind[k].name); dsr_say(d, msg); } } }
    if (due <= 0) return;
    if (due > d->cash) { d->debt += due - d->cash; d->cash = 0; } else d->cash -= due;
}
static void dsr_month(Dsr *d) {

    if (d->month % 3 == 1 && d->day < 15) dsr_lose(d);      /* a whole-month step still passes the mid point */
    d->month++; d->day = 0;
    dsr_storage(d);
    if (d->month % 3 == 0) dsr_lose(d);
    for (int i = 0; i < d->n; i++) {
        DsrCo *c = &d->co[i];
        unsigned long long r = dsr_mix((unsigned long long)d->seed * 1000003ULL + (unsigned long long)d->month * 131ULL + (unsigned long long)i);
        long long noise = (long long)(r % (unsigned long long)(2 * d->noise + 1)) - d->noise;
        if (!c->shares) continue; c->last_price = c->price;
        if (c->kind == 3) continue;      /* a fund follows the others, so it moves after them */
        /* earnings: the usual growth, plus what past productivity spending and a higher growth target bring, minus this month's spending */
        long long earn = c->book * (d->grow + c->eff / 120 + c->growth / 5) / 1000 + dsr_indearn(d, c), spend = (c->book * c->prod + 5000) / 10000, payout = (c->div + 6) / 12, divs = (c->held * c->div + 6) / 12;      /* prices are whole cents, so round; dividends are summed before rounding */
        c->eff += c->prod; if (c->eff > 720) c->eff = 720;
        if (c->kind) earn = (dsr_finprofit(d, c, r) + c->book * c->shares * (c->eff / 120 + c->growth / 5) / 1000) / c->shares;
        if (c->frozen && !c->kind && earn > 0) earn /= 2;      /* no new credit: it grows half as fast */
        { long long keep = earn - spend, use = 0; if (keep > 0 && c->taxloss > 0) { use = c->taxloss / c->shares < keep ? c->taxloss / c->shares : keep; c->taxloss -= use * c->shares; }
          if (keep < 0) c->taxloss -= keep * c->shares;
          long long net = dsr_after_tax(d, keep - use) + use - payout; c->book += net; dsr_cocash(c, net * c->shares); }
        c->sales += c->sales * (c->growth > 0 ? c->growth : 4) / 1200;      /* sales grow with the growth target, else 4% a year */
        if (c->adv) {      /* your advance earns prime; unpaid interest is added to what it owes */
            long long due = c->adv * d->rate / 120000; if (c->cash >= due) { dsr_cocash(c, -due); c->book -= due / c->shares; d->cash += due; d->intr += due; } else { c->adv += due; c->book -= due / c->shares; } }
        for (int j = 0; j < d->n; j++) if (c->own[j]) { long long got = c->own[j] * d->co[j].div / 12; dsr_cocash(c, got); c->book += got / c->shares; }
        d->cash += divs; d->paid_out += divs; d->qdiv += divs;      /* dividends */
        if (c->growth > 0 && (r >> 40) % 10 == 0) c->book -= c->book * (c->growth < 20 ? c->growth : 20) / 100;      /* an expansion that did not work out */
        if (c->ceo) { c->book -= (c->book + 500) / 1000; d->cash += c->book * c->shares / 1000; d->wage += c->book * c->shares / 1000; }      /* your pay comes out of the company */
        if (c->book < 1) c->book = 1;
        long long target = c->book * 11 / 10, p = c->price;
        p += (target - p) * d->revert / 1000 + p * noise / 1000;
        if (d->bump > 0 && (r >> 20) % (unsigned long long)d->bump == 0) p += p * (long long)(100 + (r >> 32) % 500) / 1000;
        c->price = p > 1 ? p : 1;
        if (c->nh == DSR_HIST) { memmove(c->hp, c->hp + 1, sizeof(c->hp[0]) * (DSR_HIST - 1)); memmove(c->hb, c->hb + 1, sizeof(c->hb[0]) * (DSR_HIST - 1)); c->nh--; }
        c->hp[c->nh] = c->price; c->hb[c->nh] = c->book; c->nh++;      /* what the chart draws */
    }
    for (int i = 0; i < d->n; i++) if (d->co[i].kind == 3 && d->co[i].shares) { dsr_fund_month(d, i); if (d->month % 24 == 0) dsr_fund_review(d, i); }
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i];      /* bonds: the money earns 10% a year, the coupon is paid out of the business */
        if (!c->bonds || !c->shares) continue;
        c->book += dsr_after_tax(d, c->bonds * (1000 - c->coupon) / 120000 / c->shares); if (c->book < 1) c->book = 1;
        d->cash += c->mybonds * c->coupon / 120000; d->intr += c->mybonds * c->coupon / 120000; }
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i];      /* swaps: the difference changes hands each month until the term ends */
        if (!c->swleft || !c->shares) continue;
        c->book += dsr_after_tax(d, dsr_swpay(d, c, 1) / c->shares); if (c->book < 1) c->book = 1; c->swleft--; }
    if (d->w.on) { long long pm[DSR_NFUT]; for (int k = 0; k < DSR_NFUT; k++) pm[k] = d->ap[k] * 1000 / dsr_kind[k].base; wb_month(&d->w, d->month, (unsigned long long)d->seed, pm); }
    dsr_goods_move(d, (unsigned long long)d->month * 40ULL, d->noise, 4);
    dsr_pmnow(d, d->pmh[d->month % 4]);
    for (int k = 0; k < DSR_NA; k++) { long long i = d->ah[k] * dsr_kind[k].base * dsr_kind[k].coupon / 1200; d->cash += i; d->intr += i; }      /* bond interest */
    long long due = d->debt * d->rate / 120000;
    if (d->cash >= due) d->cash -= due; else { d->debt += due - d->cash; d->cash = 0; }
    if (d->lender >= 0 && d->co[d->lender].shares > 0) d->co[d->lender].book += dsr_after_tax(d, due) / d->co[d->lender].shares;
    dsr_expire(d);      /* a whole month can pass at once: options whose middle it passed still end */
    dsr_saleday(d);
    if (d->month % 3 == 0) dsr_quarter(d);
    if (d->month % 3 == 0 && d->shtax_pct) dsr_sharestax(d);
    if (d->month % 3 == 0) dsr_esogrant(d);      /* after the quarter's profit is known */
    if (d->month % 3 == 0) dsr_fed(d);
    if (d->month % 3 == 0 && d->living > 0) {      /* living expenses, not deductible; the bank lends what cash does not cover */
        d->cash -= d->living; if (d->cash < 0) { d->debt -= d->cash; d->cash = 0; } }
    if (d->month % 12 == 0) dsr_bonus(d);      /* before the tax year closes, so it is taxed in the year it is paid */
    if (d->month % 12 == 0) dsr_taxyear(d);
    else if (d->month % 3 == 0) dsr_estimate(d);
    dsr_solvency(d);
}

/* one passing day: every price shakes a little. Book value, interest and the big moves stay monthly. */
static void dsr_day(Dsr *d) {
    d->day++;
    if (d->month % 3 == 1 && d->day == 15) dsr_lose(d);
    dsr_goods_move(d, (unsigned long long)d->month * 40ULL + (unsigned long long)d->day, d->noise / 5 + 1, 30);
    for (int i = 0; i < d->n; i++) {
        DsrCo *c = &d->co[i];
        unsigned long long r = dsr_mix((unsigned long long)d->seed * 7777777ULL + (unsigned long long)d->month * 977ULL + (unsigned long long)d->day * 53ULL + (unsigned long long)i);
        long long span = d->noise / 5 + 1, noise = (long long)(r % (unsigned long long)(2 * span + 1)) - span;
        if (!c->shares) continue; c->last_price = c->price;
        c->price += c->price * noise / 1000; if (c->price < 1) c->price = 1;
        if (c->nh > 0) c->hp[c->nh - 1] = c->price;      /* the chart's newest point follows the day */
    }
    dsr_expire(d);
    dsr_solvency(d);
}

/* a company is a folder, companies/<ticker>/state.txt: name=, price=, book= (cents per share). */
static int dsr_company(const char *pkg, DsrCo *c) {
    char path[4096], ln[128];
    snprintf(path, sizeof(path), "%s/companies/%s/state.txt", pkg, c->tick);
    FILE *f = fopen(path, "r"); if (!f) return 0;
    while (fgets(ln, sizeof(ln), f)) {
        dsr_trim(ln);
        if (!strncmp(ln, "name=", 5)) snprintf(c->name, sizeof(c->name), "%.47s", ln + 5);
        else if (!strncmp(ln, "price=", 6)) c->price0 = atoll(ln + 6);
        else if (!strncmp(ln, "book=", 5)) c->book0 = atoll(ln + 5);
        else if (!strncmp(ln, "sales=", 6)) c->sales0 = atoll(ln + 6);
        else if (!strncmp(ln, "cash=", 5)) c->cash0 = atoll(ln + 5);
        else if (!strncmp(ln, "taxloss=", 8)) c->taxloss0 = atoll(ln + 8);
        else if (!strncmp(ln, "industry=", 9)) snprintf(c->ind, sizeof(c->ind), "%.19s", ln + 9);
        else if (!strncmp(ln, "kind=", 5)) c->kind0 = !strncmp(ln + 5, "bank", 4) ? 1 : !strncmp(ln + 5, "insur", 5) ? 2 : !strncmp(ln + 5, "fund", 4) ? 3 : 0;      /* 3: an exchange-traded fund */
        else if (!strncmp(ln, "adviser=", 8)) { snprintf(c->adviser, sizeof(c->adviser), "%.11s", ln + 8); c->adviser[strcspn(c->adviser, "\r\n")] = 0; memcpy(c->adviser0, c->adviser, sizeof(c->adviser0)); }
        else if (!strncmp(ln, "follows=", 8)) snprintf(c->follows, sizeof(c->follows), "%.19s", ln + 8);
    }
    fclose(f);
    return c->name[0] && c->price0 > 0 && c->book0 > 0;
}

/* keep the last six messages, newest first, for the news box. */
static void dsr_note(Dsr *d) {
    if (!d->last[0] || (d->n_news && !strcmp(d->news[0], d->last))) return;
    memmove(d->news[1], d->news[0], sizeof(d->news[0]) * 5);
    memcpy(d->news[0], d->last, sizeof(d->news[0]));
    if (d->n_news < 6) d->n_news++;
}
/* Offers To Sell, as the reference's help describes them: 5 percent under the market, no commission, gone at the end of the
   quarter, likelier taken the better the stock looks. The odds are our own (price to book stands in for its rating). */
static void dsr_saleday(Dsr *d) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->shares) continue;
        unsigned long long r = dsr_mix((unsigned long long)d->seed * 31337ULL + (unsigned long long)d->month * 101ULL + (unsigned long long)i);
        if (c->ofq > c->held) c->ofq = c->held;
        if (c->ofq > 0 && (int)(r % 100) < (c->price <= c->book ? 60 : c->price * 100 <= c->book * 120 ? 35 : 15)) {
            long long q = c->ofq, got = q * c->price * 95 / 100, basis = c->paid * q / c->held;
            dsr_gain(d, got - basis, c->since); c->paid -= basis; c->held -= q; d->cash += got; c->ofq = 0;
            if (d->nbots > 0 && d->bcash[0] >= got) { d->bcash[0] -= got; c->bot[0] += q; }
            if (!dsr_control(d, c)) c->ceo = 0;
            snprintf(d->last, sizeof(d->last), "Your offer is taken: %lld %s sold.", q, c->tick); dsr_note(d);
        }
        if (c->aof > 0 && (r >> 16) % 100 < 40) {      /* a block of business assets, at 95 percent of cost */
            long long part = c->aof, loss = part / 20; c->aof = 0;
            if (part < c->book * c->shares - c->cash && dsr_control(d, c)) {
                dsr_cocash(c, part - loss); c->book -= loss / c->shares; if (c->book < 1) c->book = 1; c->taxloss += loss; c->sales -= c->sales / 10;
                snprintf(d->last, sizeof(d->last), "A buyer takes %s's offered assets.", c->tick); dsr_note(d); }
        }
    }
}
/* AutoPilot: a company you control, and do not run as chief executive, sets its own dividend, productivity and growth
   each quarter. It never trades stock without you. The levels are our own. */
static int dsr_piloted(const Dsr *d, const DsrCo *c) { return dsr_control(d, c) && !c->ceo && (c->pilot ? c->pilot == 1 : d->set[SET_AUTOPILOT]); }
static void dsr_quarter(Dsr *d) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->shares) continue;
        if (c->ofq > 0 || c->aof > 0) { c->ofq = c->aof = 0; snprintf(d->last, sizeof(d->last), "Your offer of %s lapsed unsold.", c->tick); dsr_note(d); }
        if (dsr_piloted(d, c)) { c->growth = c->price > c->book ? 10 : 5; c->prod = 5; c->div = c->cash * 10 > c->book * c->shares ? 100 : 50; }
        /* earnings reports pop up for companies you control; the switch keeps only the one on screen */
        if (c->bq && (i == d->pick || (!d->set[SET_NOEARN] && dsr_control(d, c)))) {
            long long ch = c->book - c->bq; snprintf(d->last, sizeof(d->last), "EARNINGS: %s net worth %s %lld.%02lld a share.", c->tick, ch < 0 ? "down" : "up", (ch < 0 ? -ch : ch) / 100, (ch < 0 ? -ch : ch) % 100); dsr_note(d); }
        c->bq = c->book;
    }
    /* futures contracts end with the quarter. Gains are already in cash (marked daily); delivery moves the goods at today's price */
    for (int k = 0; k < DSR_NFUT; k++) { long long n = d->fu[k]; if (!n) continue;
        long long q = (n < 0 ? -n : n) * dsr_contract(k);
        if (n > 0 && d->set[SET_TAKEDEL]) { long long v = q * d->ap[k]; dsr_cash(d, -v); if (!d->ah[k]) d->gsince[k] = d->month; d->ah[k] += q; d->gcost[k] += v; snprintf(d->last, sizeof(d->last), "Delivery taken: %lld units of %s.", q, dsr_kind[k].name); }
        else if (n < 0 && d->set[SET_MAKEDEL] && d->ah[k] > 0) { if (q > d->ah[k]) q = d->ah[k]; long long v = q * d->ap[k], basis = d->gcost[k] * q / d->ah[k]; dsr_gain(d, v - basis, d->gsince[k]); d->gcost[k] -= basis; d->ah[k] -= q; d->cash += v; snprintf(d->last, sizeof(d->last), "Delivered %lld units of %s.", q, dsr_kind[k].name); }
        else snprintf(d->last, sizeof(d->last), "%s futures expire and settle in cash.", dsr_kind[k].name);
        d->fu[k] = 0; dsr_note(d);
    }
}
/* Autosave: at each quarter's end the ledger is copied to the current game number. No number yet: the first empty one, so
   no earlier game is written over. */
static int dsr_freeslot(const char *pkg) {
    char p[4200]; int k = 0; snprintf(p, sizeof p, "%s/state/saves/current", pkg);
    FILE *f = fopen(p, "r"); if (f) { if (fscanf(f, "%d", &k) != 1) k = 0; fclose(f); }
    if (k >= 1 && k <= 50) return k;
    for (k = 1; k <= 50; k++) { snprintf(p, sizeof p, "%s/state/saves/game%d.txt", pkg, k); f = fopen(p, "r"); if (!f) return k; fclose(f); }
    return 0;
}

/* Insolvency (watched in the real game 2026-12-27, see the 16.game rules doc). Short past the credit line, holdings are
 * sold to cover it. Net worth below zero ends the game: everything goes and the bank writes off what is left.
 * The order of the forced sales here (shares, goods, bonds, options) is our own; the real game asks which first. */
static void dsr_say(Dsr *d, const char *msg) {
    snprintf(d->last, sizeof(d->last), "%.127s", msg);
    memmove(d->news[1], d->news[0], sizeof(d->news[0]) * 5); memcpy(d->news[0], d->last, sizeof(d->news[0]));
    if (d->n_news < 6) d->n_news++;
}
/* Quarterly estimated tax: the tax on the year so far, less what is already paid in. Short of cash, the quarter is
 * skipped and the year-end bill takes it. Paying too much comes back at year end. */
static void dsr_estimate(Dsr *d) {
    long long keep[6] = {d->closs, d->st, d->lt, d->qdiv, d->intr, d->wage}, pay = dsr_incometax(d) * 90 / 100 - d->prepaid; char msg[128];      /* the game help: estimates bring payments to 90% of the tax to date */
    d->closs = keep[0]; d->st = keep[1]; d->lt = keep[2]; d->qdiv = keep[3]; d->intr = keep[4]; d->wage = keep[5];      /* only an estimate */
    if (pay <= 0) return;
    if (pay > d->cash) { dsr_say(d, "Unable to pay, you skip the quarterly tax payment."); return; }
    d->cash -= pay; d->prepaid += pay;
    snprintf(msg, sizeof(msg), "Quarterly estimated tax paid: %lld.%02lld.", pay / 100, pay % 100); dsr_say(d, msg);
}
static long long dsr_over(const Dsr *d) { long long w = dsr_worth(d), line = w > 0 ? w * d->limit / 100 : 0; return d->debt - line; }
static void dsr_raise(Dsr *d, long long got) { d->cash += got; long long pay = d->cash < d->debt ? d->cash : d->debt; d->debt -= pay; d->cash -= pay; }
static long long dsr_units(long long need, long long each, long long have) { long long q = each > 0 ? (need + each - 1) / each : have; return q < have ? q : have; }
static void dsr_optmargin(Dsr *d);
static void dsr_solvency(Dsr *d) {
    if (!d->out) dsr_optmargin(d);
    char msg[128];
    if (d->out) return;
    if (dsr_worth(d) >= 0) {
        if (dsr_over(d) <= 0) return;
        if (d->prepaid > 0) {      /* as the real game does near ruin; anything still owed is billed at year end */
            long long back = d->prepaid; d->prepaid = 0; dsr_raise(d, back);
            snprintf(msg, sizeof(msg), "Emergency refund of prepaid income taxes: %lld.%02lld.", back / 100, back % 100); dsr_say(d, msg);
        }
        dsr_raise(d, 0);      /* cash first */
        for (int n = 0; n < d->n && dsr_over(d) > 0; n++) {      /* largest holding first */
            int big = -1; for (int i = 0; i < d->n; i++) if (d->co[i].held > 0 && (big < 0 || d->co[i].held * d->co[i].price > d->co[big].held * d->co[big].price)) big = i;
            if (big < 0) break;
            DsrCo *c = &d->co[big]; long long had = c->held, q = dsr_units(dsr_over(d), c->price - c->price * d->fee / 1000, had), basis = c->paid * q / had, got = dsr_proceeds(d, q, c->price);
            dsr_gain(d, got - basis, c->since); c->paid -= basis; c->held -= q; dsr_raise(d, got); if (!dsr_control(d, c)) c->ceo = 0;
            snprintf(msg, sizeof(msg), "Margin call: forced to sell %lld%% of your %s at %lld.%02lld.", (q * 100 + had - 1) / had, c->tick, c->price / 100, c->price % 100); dsr_say(d, msg);
        }
        for (int k = 0; k < DSR_NA && dsr_over(d) > 0; k++) {
            if (d->ah[k] <= 0) continue;
            long long had = d->ah[k], q = dsr_units(dsr_over(d), d->ap[k] - d->ap[k] * d->fee / 1000, had), basis = d->gcost[k] * q / had, got = dsr_proceeds(d, q, d->ap[k]);
            d->gcost[k] -= basis; dsr_gain(d, got - basis, d->gsince[k]); d->ah[k] -= q; dsr_raise(d, got);
            snprintf(msg, sizeof(msg), "Margin call: forced to sell %lld units of %s.", q, dsr_kind[k].name); dsr_say(d, msg);
        }
        for (int i = 0; i < d->n && dsr_over(d) > 0; i++) {
            DsrCo *c = &d->co[i]; if (c->mybonds <= 0) continue;
            long long got = c->mybonds * dsr_bondpx(d, c) / 100; c->mybonds = 0; dsr_raise(d, got);
            snprintf(msg, sizeof(msg), "Margin call: your %s bonds were sold.", c->tick); dsr_say(d, msg);
        }
        for (int i = 0; i < DSR_NOPT && dsr_over(d) > 0; i++) {
            if (!d->opt[i].on || d->opt[i].qty < 0) continue;
            long long got = dsr_optval(d, i); dsr_gain(d, got - d->opt[i].cost, d->month); d->opt[i].on = 0; dsr_raise(d, got);
            dsr_say(d, "Margin call: an option of yours was closed.");
        }
        if (dsr_worth(d) >= 0) return;
    }
    long long loss = d->debt - d->cash - dsr_goods(d) - dsr_opts(d) - dsr_bondval(d);
    for (int i = 0; i < d->n; i++) loss -= d->co[i].held * d->co[i].price;
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i];
        if (c->ceo) { snprintf(msg, sizeof(msg), "Facing bankruptcy, you are fired as chief executive of %s.", c->tick); dsr_say(d, msg); }
        c->held = c->paid = c->mybonds = 0; c->ceo = 0; c->watched = 0; }
    memset(d->opt, 0, sizeof(d->opt)); memset(d->fu, 0, sizeof(d->fu)); memset(d->ah, 0, sizeof(d->ah)); memset(d->gcost, 0, sizeof(d->gcost));
    for (int i = 0; i < d->n; i++) d->co[i].shorted = d->co[i].sbasis = 0;
    dsr_say(d, "Unable to pay your debts, you leave the street with nothing.");
    if (loss > 0 && d->lender >= 0 && d->co[d->lender].shares > 0) {
        DsrCo *b = &d->co[d->lender]; b->book -= loss / b->shares; if (b->book < 1) b->book = 1;
        snprintf(msg, sizeof(msg), "%s takes a bad debt loss of %lld.%02lld on your loan.", b->tick, loss / 100, loss % 100); dsr_say(d, msg); }
    d->cash = d->debt = 0; d->out = 1; d->on = 0; d->moves = 0; d->pending = 0;
    snprintf(d->report, sizeof(d->report), "bankrupt");
}
static long long dsr_adjworth(const Dsr *d) {
    long long w = dsr_worth(d); for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on && d->opt[i].qty > 0) w -= dsr_optval(d, i) - dsr_intrinsic(d, i) * d->opt[i].qty; return w; }
static void dsr_optmargin(Dsr *d) {
    for (int i = 0; i < DSR_NOPT && dsr_shortopts(d) > 0 && dsr_adjworth(d) * 3 < dsr_shortopts(d); i++) {
        if (!d->opt[i].on || d->opt[i].qty >= 0) continue;
        long long got = dsr_optval(d, i); dsr_gain(d, got - d->opt[i].cost, d->month); dsr_cash(d, got); d->opt[i].on = 0;
        dsr_say(d, "Margin call: an option you sold short was bought back.");
    }
}
/* ---- short selling (rules from the reference game's help file; players only) ----
 * The sale money sits in a margin account that always equals what the shorted stock is worth, so only price changes move
 * cash. Limits: you 20% of a company, all shorts half of the public's shares; net worth half the shorts to open one and a
 * third to keep them. */
static long long dsr_shortval(const Dsr *d) { long long v = 0; for (int i = 0; i < d->n; i++) v += d->co[i].shorted * d->co[i].price; return v; }
static long long dsr_shortroom(const Dsr *d, const DsrCo *c) {
    long long mine = c->shares * 20 / 100, pub = (c->shares - c->held - dsr_botheld(c)) / 2, m = mine < pub ? mine : pub;
    (void)d; return m - c->shorted; }
static void dsr_cash(Dsr *d, long long v) { d->cash += v; if (d->cash < 0) { d->debt -= d->cash; d->cash = 0; } }
static void dsr_cover(Dsr *d, DsrCo *c, long long q) {      /* the price is already marked, so only the fee moves */
    if (q <= 0 || q > c->shorted) return;
    long long basis = c->sbasis * q / c->shorted, fee = q * c->price * d->fee / 1000;
    dsr_cash(d, -fee); d->st += basis - q * c->price - fee; c->sbasis -= basis; c->shorted -= q; }
static void dsr_shorts(Dsr *d) {
    char msg[128];
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->shorted) continue;
        if (c->price != c->smark) { dsr_cash(d, (c->smark - c->price) * c->shorted); c->smark = c->price; }
        long long over = -dsr_shortroom(d, c);
        if (over > 0) { if (over > c->shorted) over = c->shorted; dsr_cover(d, c, over);
            snprintf(msg, sizeof(msg), "Short squeeze: you had to buy back %lld %s.", over, c->tick); dsr_say(d, msg); } }
    for (int i = 0; i < d->n && !d->out; i++) { DsrCo *c = &d->co[i];
        long long step = c->shares / 100 ? c->shares / 100 : 1, done = 0;
        while (c->shorted && dsr_worth(d) * 3 < dsr_shortval(d)) { long long q = step < c->shorted ? step : c->shorted; dsr_cover(d, c, q); done += q; }
        if (done) { snprintf(msg, sizeof(msg), "Margin call: forced to buy back %lld %s.", done, c->tick); dsr_say(d, msg); } }
}

/* LBO (reference game's help): a company you control buys its own stock from the public at 25% over market, one lot at a
 * time. Banks and insurers need an A rating. It may spend up to half its net worth in one go (our own limit). */
static const char *dsr_lbowhy(const Dsr *d, const DsrCo *c) {
    if (!dsr_control(d, c)) return "You need control: 20% and more than anyone.";
    if (c->kind && c->price * 100 < c->book * 100) return "A bank or insurer needs an A rating to buy back stock.";
    if (c->shares - c->held - dsr_botheld(c) < d->lot || c->shares <= d->lot) return "The public has too few shares left.";
    if (d->lot * c->price * 125 / 100 * 2 > c->book * c->shares) return "The company cannot afford that.";
    return 0; }
static void dsr_lbo(Dsr *d, DsrCo *c) {
    c->book = (c->book * c->shares - d->lot * c->price * 125 / 100) / (c->shares - d->lot); c->shares -= d->lot; if (c->book < 1) c->book = 1; }

/* ---- company cash and company-owned shares (reference game: a company you control buys, sells, merges, buys itself back)
 * The company that acts is the one you had selected just before (the help file does the same for its Merger button). */
static void dsr_cocash(DsrCo *c, long long v) { c->cash += v; if (c->cash < 0) c->cash = 0; }
static void dsr_sweep(Dsr *d) { if (!d->sweep || d->cash <= 0 || d->debt <= 0) return; long long q = d->cash < d->debt ? d->cash : d->debt; d->cash -= q; d->debt -= q; }
static int dsr_actor(const Dsr *d) { int a = d->prev; return a >= 0 && a < d->n && a != d->pick && d->co[a].shares > 0 && d->co[d->pick].shares > 0 && dsr_control(d, &d->co[a]) ? a : -1; }
static const char *dsr_cbuywhy(const Dsr *d, int a, int b) {
    if (a < 0) return "Select a company you control first, then the one to buy.";
    const DsrCo *A = &d->co[a], *B = &d->co[b];
    if (B->held + dsr_botheld(B) + d->lot > B->shares) return "No shares are on offer.";
    if (A->cash < dsr_cost(d, d->lot, B->price)) return "The buying company has not the cash.";
    return 0; }
static void dsr_cbuy(Dsr *d, int a, int b) {
    DsrCo *A = &d->co[a], *B = &d->co[b]; long long fee = d->lot * B->price * d->fee / 1000;
    dsr_cocash(A, -dsr_cost(d, d->lot, B->price)); A->book -= fee / A->shares; A->own[b] += d->lot; B->corp += d->lot; B->omark = B->price; }
static void dsr_csell(Dsr *d, int a, int b) {
    DsrCo *A = &d->co[a], *B = &d->co[b]; long long q = A->own[b] < d->lot ? A->own[b] : d->lot, fee = q * B->price * d->fee / 1000;
    dsr_cocash(A, q * B->price - fee); A->book -= fee / A->shares; A->own[b] -= q; B->corp -= q; }
/* greenmail: the company you control (a) buys back its own stock from a company you do not control (h), 25% over market */
static const char *dsr_greenwhy(const Dsr *d, int a, int h) {
    if (a < 0) return "Select a company you control first, then the holder.";
    const DsrCo *A = &d->co[a];
    if (dsr_control(d, &d->co[h]) || d->co[h].own[a] <= 0) return "That company holds none of its stock, or is yours.";
    if (A->kind && A->price * 100 < A->book * 100) return "A bank or insurer needs an A rating to buy back stock.";
    long long q = d->co[h].own[a] < d->lot ? d->co[h].own[a] : d->lot;
    if (A->shares <= q || q * A->price * 125 / 100 > A->cash) return "The company cannot afford that.";
    return 0; }
static void dsr_green(Dsr *d, int a, int h) {
    DsrCo *A = &d->co[a], *H = &d->co[h]; long long q = H->own[a] < d->lot ? H->own[a] : d->lot, pay = q * A->price * 125 / 100;
    A->book = (A->book * A->shares - pay) / (A->shares - q); if (A->book < 1) A->book = 1; A->shares -= q; dsr_cocash(A, -pay);
    H->own[a] -= q; A->corp -= q; dsr_cocash(H, pay); H->book += (pay - q * A->price) / H->shares; }
/* merger: a gives new stock for all of b it does not hold, at 30% over market; b stays a company, wholly owned by a.
 * The reference game's vote: your stock is for, other players' against. How the public votes is our own figure (60%). */
/* ---- mergers (review added 2026-12-27). From the reference help: you offer a premium of 5 to 100 percent in stock; the target's shareholders vote (your
 * stock for, rival players' against, the public partly by the premium, other companies against under 20 percent); a very poor credit rating or a target
 * near bankruptcy sinks it; then the government may stop it for antitrust; fees are paid even when it fails, 40 percent on a lost vote and 60 on
 * antitrust. Where you control the target only a fair premium is allowed. OURS: fees are 1 percent of the target's market value, public yes-vote is
 * 45 percent plus half the premium, "very poor" is a price under 40 percent of net worth, "near bankruptcy" is net worth under 1.00 a share, the fair
 * range is 20 to 35, and the antitrust limit on combined industry sales is 65, 50 or 40 percent by the law setting. */
static int dsr_share(const Dsr *d, int i);
static long long dsr_mergefee(const Dsr *d, int b) { return d->co[b].price * d->co[b].shares / 100; }
static long long dsr_mergenew(const Dsr *d, int a, int b, int prem) { return (d->co[b].shares - d->co[a].own[b]) * d->co[b].price * (100 + prem) / 100 / d->co[a].price; }
/* percent of the target's shares voting for */
static int dsr_mergevote(const Dsr *d, int a, int b, int prem) {
    const DsrCo *B = &d->co[b]; if (!B->shares) return 0;
    long long pub = B->shares - B->held - dsr_botheld(B), yes = B->held; int pp = 45 + prem / 2; if (pp > 95) pp = 95;
    for (int j = 0; j < d->n; j++) { long long q = d->co[j].own[b]; if (!q) continue; yes += j == a || dsr_control(d, &d->co[j]) ? q : prem >= 50 ? q : prem >= 20 ? q / 2 : 0; }
    if (pub > 0) yes += pub * pp / 100;
    return (int)(yes * 100 / B->shares);
}
/* the two companies' share of their industry's sales together, 0 if they are in different industries */
static int dsr_mergeshare(const Dsr *d, int a, int b) {
    if (strcmp(d->co[a].ind, d->co[b].ind)) return 0;
    long long all = 0; for (int j = 0; j < d->n; j++) if (d->co[j].shares && !d->co[j].kind && !strcmp(d->co[j].ind, d->co[a].ind)) all += d->co[j].sales;
    return all ? (int)((d->co[a].sales + d->co[b].sales) * 100 / all) : 0;
}
static int dsr_mergelimit(const Dsr *d) { return d->set[SET_LAW] == 0 ? 65 : d->set[SET_LAW] == 2 ? 40 : 50; }
/* why it cannot even be proposed: no fees */
static const char *dsr_mergewhy(const Dsr *d, int a, int b, int prem) {
    if (a < 0) return "Select a company you control first, then the target.";
    const DsrCo *A = &d->co[a], *B = &d->co[b];
    if (A->kind || B->kind) return "The government blocks stock mergers of banks and insurers.";
    if (A->own[b] >= B->shares) return "It already owns all of it.";
    if (A->corp && B->own[a]) return "They own stock in each other.";
    if (prem < 5 || prem > 100 || A->price <= 0) return "No such offer can be made.";
    if (dsr_control(d, B) && (prem < 20 || prem > 35)) return "You control the target: only a fair offer, near 25 or 30 percent.";
    if (A->cash < dsr_mergefee(d, b)) return "The buying company cannot pay the merger fees.";
    return 0; }
/* why a proposed merger fails, and what part of the fees is still paid */
static const char *dsr_mergefail(const Dsr *d, int a, int b, int prem, int *part) {
    const DsrCo *A = &d->co[a], *B = &d->co[b]; *part = 40;
    if (B->book < 100) return "your shareholders block it: the target is near bankruptcy";
    if (A->price * 100 < A->book * 40) return "the target's shareholders will not take stock of so poor a credit";
    if (dsr_mergevote(d, a, b, prem) <= 50) return "the target's shareholders vote it down";
    *part = 60;
    if (dsr_mergeshare(d, a, b) > dsr_mergelimit(d)) return "the government stops it for antitrust";
    *part = 100; return 0; }
static void dsr_merge(Dsr *d, int a, int b, int prem) {
    DsrCo *A = &d->co[a], *B = &d->co[b]; long long rest = B->shares - A->own[b], nw = dsr_mergenew(d, a, b, prem), out = rest > 0 ? rest : 1;
    long long mine = B->held * nw / out; if (mine && !A->held) A->since = d->month;
    A->held += mine; A->paid += B->paid * (B->held ? 1 : 0); B->held = B->paid = 0;
    for (int k = 0; k < DSR_BOTS; k++) { A->bot[k] += B->bot[k] * nw / out; B->bot[k] = 0; }
    for (int i = 0; i < d->n; i++) if (i != a && d->co[i].own[b]) { long long got = d->co[i].own[b] * nw / out; d->co[i].own[a] += got; A->corp += got; d->co[i].own[b] = 0; }
    A->book = (A->book * A->shares + rest * B->price) / (A->shares + nw); if (A->book < 1) A->book = 1; A->shares += nw;
    A->own[b] = B->shares; B->corp = B->shares; B->omark = B->price; B->ceo = 0; }
/* a company's stock holdings move its own net worth with the market */
static void dsr_marks(Dsr *d) {
    for (int j = 0; j < d->n; j++) { DsrCo *B = &d->co[j]; if (!B->corp || B->price == B->omark) { B->omark = B->price; continue; }
        for (int i = 0; i < d->n; i++) { DsrCo *A = &d->co[i]; if (!A->own[j] || !A->shares) continue; A->book += (B->price - B->omark) * A->own[j] / A->shares; if (A->book < 1) A->book = 1; }
        B->omark = B->price; }
}

/* spin-off: company p hands the stock it holds in s to its own shareholders, pro rata, with no tax; your cost moves with the value */
static int dsr_spinsub(const Dsr *d, int p) { for (int j = 0; j < d->n; j++) if (d->co[p].own[j] > 0 && d->co[j].shares > 0) return j; return -1; }
static void dsr_spin(Dsr *d, int p, int s) {
    DsrCo *P = &d->co[p], *S = &d->co[s]; long long q = P->own[s], value = q * S->price, whole = P->price * P->shares, each = value / P->shares;
    long long mine = q * P->held / P->shares, moved = whole > value ? P->paid * value / whole : P->paid;
    S->held += mine; if (mine) { S->paid += moved; P->paid -= moved; }
    for (int b = 0; b < DSR_BOTS; b++) S->bot[b] += q * P->bot[b] / P->shares;
    for (int i = 0; i < d->n; i++) if (i != p && i != s && d->co[i].own[p]) { long long got = q * d->co[i].own[p] / P->shares; d->co[i].own[s] += got; S->corp += got; }
    P->own[s] = 0; S->corp -= q; if (S->corp < 0) S->corp = 0;
    P->book -= each; if (P->book < 1) P->book = 1;
    P->price -= each; if (P->price < 1) P->price = 1;
}

/* tax-free liquidation (reference game's help): a company wholly owned by another in the same industry hands it everything,
 * with no tax. Returns the owner, or -1. */
static int dsr_parent(const Dsr *d, int b) {
    const DsrCo *B = &d->co[b];
    for (int a = 0; a < d->n; a++) if (a != b && B->shares > 0 && d->co[a].own[b] >= B->shares && dsr_control(d, &d->co[a]) && !strcmp(d->co[a].ind, B->ind)) return a;
    return -1; }
static void dsr_taxfree(Dsr *d, int a, int b) {
    DsrCo *A = &d->co[a], *B = &d->co[b];
    A->book += (B->book - B->price) * A->own[b] / A->shares; if (A->book < 1) A->book = 1;      /* it carried the stock at market */
    A->cash += B->cash; A->adv += B->adv; B->adv = 0; A->taxloss += B->taxloss;
    for (int j = 0; j < d->n; j++) if (j != a && B->own[j]) { A->own[j] += B->own[j]; B->own[j] = 0; }
    A->own[b] = 0; B->corp = 0; B->shares = 0; B->cash = B->taxloss = 0; }

/* market share (help file: sales against the industry's, counting companies it controls; none for banks, insurers) */
static int dsr_share(const Dsr *d, int i) {
    const DsrCo *c = &d->co[i]; long long all = 0, mine = 0; if (c->kind || !c->shares) return 0;
    for (int j = 0; j < d->n; j++) { const DsrCo *m = &d->co[j]; if (!m->shares || m->kind || strcmp(m->ind, c->ind)) continue;
        all += m->sales; if (j == i || (c->shares && c->own[j] * 5 >= m->shares)) mine += m->sales; }
    return all ? (int)(mine * 100 / all) : 0; }
/* antitrust suit: a company you control sues the company with over half its industry. Fee and odds are our own figures
 * (the help says over 50% is a good chance and 75% nearly certain): a step for an average firm; chance 2 x share - 60. */
static int dsr_defendant(const Dsr *d, int a) {
    for (int j = 0; j < d->n; j++) if (j != a && !strcmp(d->co[j].ind, d->co[a].ind) && !dsr_control(d, &d->co[j]) && d->co[a].own[j] == 0 && dsr_share(d, j) > 50) return j;
    return -1; }
static const char *dsr_trustwhy(const Dsr *d, int a) {
    const DsrCo *A = &d->co[a];
    if (!dsr_control(d, A)) return "You need control: 20% and more than anyone.";
    if (A->kind) return "Banks and insurers have no market share to sue over.";
    if (dsr_defendant(d, a) < 0) return "Nobody else has over half of this industry.";
    if (d->month < A->sued + 12) return "One antitrust suit a year.";
    if (A->cash < d->step) return "The company has not the cash for lawyers.";
    return 0; }
static void dsr_trust(Dsr *d, int a) {
    int j = dsr_defendant(d, a), sh = dsr_share(d, j), odds = 2 * sh - 60; odds += d->set[SET_LAW] == 0 ? -15 : d->set[SET_LAW] == 2 ? 15 : 0; DsrCo *A = &d->co[a], *B = &d->co[j]; if (odds > 95) odds = 95;
    A->sued = d->month; { long long fee = d->step * dsr_lawfee[d->set[SET_LAW]] / 100; dsr_cocash(A, -fee); A->book -= fee / A->shares; }
    if ((int)(dsr_mix((unsigned long long)d->seed + (unsigned long long)d->month * 977ULL + (unsigned long long)a) % 100) < odds) {
        long long win = B->book * B->shares / 10; dsr_cocash(A, win); A->book += win / A->shares; B->book -= win / B->shares; dsr_cocash(B, -win); B->price = B->price * 92 / 100;
        snprintf(d->last, sizeof(d->last), "%s wins its antitrust suit against %s.", A->tick, B->tick); }
    else snprintf(d->last, sizeof(d->last), "%s loses its antitrust suit against %s.", A->tick, B->tick);
    if (A->book < 1) A->book = 1; if (B->book < 1) B->book = 1; if (B->price < 1) B->price = 1; }

/* once you are out, only looking, saving, opening and a new game still work */
/* how much a commodity order, a contribution or a startup is: the Amount button steps 1 lot, 10 lots, a quarter, half, all.
   base is one lot (or the least allowed); whole is what a quarter, half and all are taken of. */
static long long dsr_amount(const Dsr *d, long long base, long long whole) {
    if (d->amt == 0) return base; if (d->amt == 1) return base * 10;
    long long v = whole * (d->amt == 2 ? 25 : d->amt == 3 ? 50 : 100) / 100; return v > base ? v : base; }
/* the size of a company's order in another company's stock */
static long long dsr_corder(const Dsr *d, int a, int b, int buy) {
    if (a < 0 || b < 0) return d->lot; const DsrCo *A = &d->co[a], *B = &d->co[b]; long long most = buy ? B->shares - B->held - dsr_botheld(B) : A->own[b];
    if (buy) { long long one = B->price + B->price * d->fee / 1000; if (one > 0 && A->cash / one < most) most = A->cash / one; }
    long long q = dsr_amount(d, d->lot, most); return q > most && most >= d->lot ? most : q; }
static int dsr_gameover(const Dsr *d) { return d->years > 0 && d->month >= d->years * 12LL; }
static int dsr_stays(const char *ln) {
    static const char *const ok[] = {"NEW", "REFUSED|", "SET|", "SIZE|", "LOOK|", "SWEEP|", "VIEW|", "FILT|", "REPORT|", "SAVED|", "LOADED|", "PICK|", "SPEED|", "CLOCK|off", "ECON|", "WORLD|", "WFLAT|", "WGOOD|", "SETUP|", "GAME|", "AMT|"};
    for (int k = 0; k < (int)(sizeof(ok) / sizeof(ok[0])); k++) if (!strncmp(ln, ok[k], strlen(ok[k]))) return 1;
    return 0;
}
/* A turn is NOT a month. Time is days, moved by the ticker at the Settings speed. Ending a turn lets each computer
   player move, and a day passes for each (the real game moved a day or two while the others played). */
static void dsr_turn(Dsr *d) {
    dsr_bots(d);
    for (int b = 0; b < (d->nbots > 0 ? d->nbots : 1); b++) if (d->day >= 29) dsr_month(d); else dsr_day(d);
    d->turns++; d->moves = 0;
}

/* time alone can use up the turn */
static void dsr_timeout(Dsr *d) {
    if (d->max_moves > 0 && !d->out && d->moves >= d->max_moves) { dsr_note(d); dsr_turn(d); snprintf(d->last, sizeof(d->last), "Time ran out. Your turn is over."); }
}

/* a move you made uses one transaction; the last one ends your turn. A refused row leaves no message and costs nothing. */
static void dsr_settle(Dsr *d) {
    dsr_esocheck(d);      /* a resignation or a sale can end unvested options at once */
    dsr_marks(d); if (!d->out) dsr_shorts(d);
    if (!d->pending) return;
    d->pending = 0;
    if (!d->last[0]) { memcpy(d->last, d->held_note, sizeof(d->last)); return; }
    if (d->max_moves > 0 && ++d->moves >= d->max_moves) { dsr_note(d); dsr_turn(d); snprintf(d->last, sizeof(d->last), "No transactions left. Your turn is over."); }
}


static int dsr_load(const char *pkg, Dsr *d) {
    char path[4096], ln[256], verb[8], tick[12]; long long qty, cents;
    memset(d, 0, sizeof(*d)); d->lot = 100; d->step = 100000; d->near = 100; d->limit = 100; d->speed = 50; d->mid = 1; d->look = 1; d->set[SET_LAW] = 1; d->shares = 1000; d->max_moves = 5; d->nbots = d->nbots0 = DSR_BOTS; d->su_bots = -1; d->level = 1;
    snprintf(path, sizeof(path), "%s/companies.pdl", pkg);
    FILE *f = fopen(path, "r"); if (!f) return 0;
    while (fgets(ln, sizeof(ln), f)) {
        DsrCo c; memset(&c, 0, sizeof(c));
        { long long a = 0, b = 0;      /* tax rows are in dollars; the desk counts cents */
          if (sscanf(ln, "ORD | %lld | %lld", &a, &b) == 2) { if (d->n_ord < 8) { d->ord_upto[d->n_ord] = a * 100; d->ord_pct[d->n_ord++] = (int)b; } continue; }
          if (sscanf(ln, "CG | %lld | %lld", &a, &b) == 2) { if (d->n_cg < 4) { d->cg_upto[d->n_cg] = a * 100; d->cg_pct[d->n_cg++] = (int)b; } continue; }
          if (sscanf(ln, "DEDUCT | %lld", &a) == 1) { d->deduct = a * 100; continue; }
          if (sscanf(ln, "LOSSCAP | %lld", &a) == 1) { d->losscap = a * 100; continue; }
          if (sscanf(ln, "NIIT | %lld | %lld", &a, &b) == 2) { d->niit_at = a * 100; d->niit = b; continue; } }
        if (sscanf(ln, "GOV | %23[^|]| %lld | %lld | %lld | %lld | %lld | %lld", d->gov, &d->gdp, &d->gcash0, &d->rev0, &d->spend0, &d->gdebt0, &d->tax0) == 7) { dsr_trim(d->gov); continue; }
        if (sscanf(ln, "LIVING | %lld", &d->living) == 1) continue;
        if (sscanf(ln, "MOVES | %lld", &d->max_moves) == 1 || sscanf(ln, "BOTS | %lld", &d->nbots) == 1) { d->nbots0 = d->nbots; continue; }
        if (sscanf(ln, "CASH | %lld", &d->start) == 1 || sscanf(ln, "LOT | %lld", &d->lot) == 1 || sscanf(ln, "FEE | %lld", &d->fee) == 1 || sscanf(ln, "SHARES | %lld", &d->shares) == 1) continue;
        if (sscanf(ln, "RATE | %lld", &d->rate0) == 1 || sscanf(ln, "LIMIT | %lld", &d->limit) == 1 || sscanf(ln, "STEP | %lld", &d->step) == 1) continue;
        if (sscanf(ln, "NEAR | %lld", &d->near) == 1 || sscanf(ln, "REVERT | %lld", &d->revert) == 1 || sscanf(ln, "NOISE | %lld", &d->noise) == 1) continue;
        if (sscanf(ln, "GROW | %lld", &d->grow) == 1 || sscanf(ln, "BUMP | %lld", &d->bump) == 1 || sscanf(ln, "SEED | %lld", &d->seed) == 1) continue;
        if (d->all < DSR_MAX && sscanf(ln, "COMPANY | %11s", c.tick) == 1 && dsr_company(pkg, &c)) d->co[d->all++] = c;
    }
    fclose(f);
    dsr_reset(d, 0); d->next_n = d->n; snprintf(d->last, sizeof(d->last), "New game. Research a company, buy, then end your turn.");
    snprintf(path, sizeof(path), "%s/state/ledger.txt", pkg);
    f = fopen(path, "r"); if (!f) return d->n > 0;
    while (fgets(ln, sizeof(ln), f)) {
        dsr_settle(d);
        dsr_note(d);
        { static const char *const costs[] = {"AFEE|", "BUY|", "SELL|", "ABUY|", "ASELL|", "STARTUP|", "FIRE|", "RESTRUCT|", "OFFER|", "CONTRIB|", "XDIV|", "LIQUIDATE|", "OPT|", "OPTX|", "OPTW|", "FUT|", "ISSUE|", "RETIRE|", "CBOND|", "LOAN|", "NLOAN|", "RUMOR|", "SWAP|", "SWAPX|", "SHORT|", "COVER|", "CBUY|", "CSELL|", "CWRITE|", "CBACK|", "ESOX|", "GREEN|", "MERGE|", "TFLIQ|", "ATRUST|", "SPIN|", "LBO|",  "ASSET|"};
          for (int k = 0; k < (int)(sizeof(costs) / sizeof(costs[0])); k++) if (!strncmp(ln, costs[k], strlen(costs[k]))) { memcpy(d->held_note, d->last, sizeof(d->last)); d->last[0] = 0; d->pending = 1; break; } }
        dsr_sweep(d);      /* after the row before this one */
        { char at[12], bt[12], ty; long long m, st, pr, q; if (sscanf(ln, "CWRITE|%11[^|]|%11[^|]|%c|%lld|%lld|%lld|%lld", at, bt, &ty, &m, &st, &pr, &q) == 7) { int a = dsr_find(d, at), b = dsr_find(d, bt);
            if (a >= 0 && b >= 0 && a != b && st > 0 && q > 0 && dsr_control(d, &d->co[a]) && !dsr_cwritewhy(d, a, b, ty == 'P', (int)m, pr)) { dsr_cwrite(d, a, b, ty == 'P', (int)m, st, pr, q); snprintf(d->last, sizeof(d->last), "%s sells %s options on %s.", at, ty == 'P' ? "put" : "call", bt); }
            continue; }
          if (sscanf(ln, "CBACK|%11[^|]|%11[^|\r\n]", at, bt) == 2) { int a = dsr_find(d, at), b = dsr_find(d, bt);
            if (a >= 0 && b >= 0 && dsr_control(d, &d->co[a]) && !dsr_cbackwhy(d, a, b)) { dsr_cback(d, a, b); snprintf(d->last, sizeof(d->last), "%s buys back an option on %s.", at, bt); }
            continue; } }
        { char ty; long long m, st, pr, q; if (sscanf(ln, "OPTW|%11[^|]|%c|%lld|%lld|%lld|%lld", tick, &ty, &m, &st, &pr, &q) == 6) { int i = dsr_find(d, tick), s = 0; while (s < DSR_NOPT && d->opt[s].on) s++;
            if (i >= 0 && s < DSR_NOPT && q > 0 && m >= 1 && m <= 12 && st > 0 && pr > 0) { long long got = q * pr - q * pr * d->fee / 1000; d->cash += got;
                d->opt[s].on = 1; d->opt[s].co = i; d->opt[s].put = ty == 'P'; d->opt[s].strike = st; d->opt[s].cost = -got; d->opt[s].qty = -q; d->opt[s].exp = d->month + m;
                snprintf(d->last, sizeof(d->last), "You sell a %s on %s short for %lld.%02lld.", ty == 'P' ? "put" : "call", tick, got / 100, got % 100); }
            continue; } }
        if (sscanf(ln, "SET|%lld|%lld", &qty, &cents) == 2) { if (qty >= 0 && qty < DSR_NSET && cents >= 0 && cents < 3) { d->set[qty] = (int)cents; if (qty == SET_AUTOPILOT) for (int i = 0; i < d->n; i++) d->co[i].pilot = 0; snprintf(d->last, sizeof(d->last), "Setting changed."); } continue; }
        if (sscanf(ln, "PILOT|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && dsr_control(d, &d->co[i])) { DsrCo *m = &d->co[i]; int on = m->pilot ? m->pilot == 1 : d->set[SET_AUTOPILOT]; m->pilot = on ? 2 : 1; snprintf(d->last, sizeof(d->last), "AutoPilot %s for %s.", on ? "off" : "on", m->tick); } continue; }
        if (sscanf(ln, "OSTOCK|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && qty > 0 && d->co[i].ofq + qty <= d->co[i].held) { d->co[i].ofq += qty; snprintf(d->last, sizeof(d->last), "You offer %lld %s at 5%% under the market.", d->co[i].ofq, tick); } continue; }
        if (sscanf(ln, "OASSET|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && dsr_control(d, &d->co[i]) && !d->co[i].kind && !d->co[i].aof) { DsrCo *m = &d->co[i]; long long op = m->book * m->shares - m->cash; if (op >= 10) { m->aof = op / 10; snprintf(d->last, sizeof(d->last), "%s offers a tenth of its assets for sale.", tick); } } continue; }
        if (!strncmp(ln, "OCANCEL|", 8)) { for (int i = 0; i < d->n; i++) d->co[i].ofq = d->co[i].aof = 0; snprintf(d->last, sizeof(d->last), "Your offers are withdrawn."); continue; }
        { char at[12], sym[12], nm[48]; if (sscanf(ln, "RENAME|%11[^|]|%11[^|]|%47[^|\r\n]", at, sym, nm) == 3) { int i = dsr_find(d, at), j = dsr_find(d, sym); if (i >= 0 && (j < 0 || j == i) && dsr_control(d, &d->co[i])) { snprintf(d->co[i].tick, sizeof d->co[i].tick, "%s", sym); snprintf(d->co[i].name, sizeof d->co[i].name, "%s", nm); snprintf(d->last, sizeof(d->last), "%s is now %s (%s).", at, nm, sym); } continue; } }
        if (sscanf(ln, "SWEEP|%lld", &qty) == 1) { d->sweep = qty != 0; snprintf(d->last, sizeof(d->last), "Sweep cash to repay loan: %s.", d->sweep ? "Yes" : "No"); continue; }
        if (sscanf(ln, "SIZE|%lld", &qty) == 1) { d->next_n = qty > 0 && qty < d->all ? (int)qty : d->all; snprintf(d->last, sizeof(d->last), "Next new game starts with %d.", d->next_n); continue; }
        if (!strncmp(ln, "NEW", 3)) { qty = 0; sscanf(ln, "NEW|%lld", &qty); int look = d->look, mid = d->mid, sweep = d->sweep; dsr_reset(d, qty);      /* the chosen economy is kept too */ d->look = look; d->mid = mid; d->sweep = sweep; d->next_n = d->n; snprintf(d->last, sizeof(d->last), "New game started."); continue; }
        { char un[16]; int em, pp = 0, rp = 0; if (sscanf(ln, "ECON|%d|%15[^|\r\n]|%d|%d", &em, un, &pp, &rp) >= 2) { d->econ_next = em == 1; d->pop_next = pp; d->res_next = rp; snprintf(d->uni_next, sizeof(d->uni_next), "%s", un); snprintf(d->last, sizeof(d->last), "Next new game: %s.", d->econ_next ? "Custom" : "Classic"); continue; } }
        if (wb_row(&d->w, ln)) continue;
        if (sscanf(ln, "FILT|%lld", &qty) == 1) { if (qty < 0) memset(d->flt, 0, sizeof(d->flt)); else if (qty < DSR_NFLT) d->flt[qty] = (d->flt[qty] + 1) % dsr_fltn((int)qty); continue; }
        if (sscanf(ln, "LOOK|%lld", &qty) == 1) { if (qty >= 0 && qty < 4) d->look = (int)qty; continue; }      /* colours only */
        if (!strncmp(ln, "VIEW|", 5)) { d->mid = ln[5] == 'm'; continue; }
        if (!strncmp(ln, "CLOCK|on", 8)) { d->on = 1; snprintf(d->last, sizeof(d->last), "Ticker on."); continue; }
        if (!strncmp(ln, "CLOCK|off", 9)) { d->on = 0; snprintf(d->last, sizeof(d->last), "Ticker off."); continue; }
        /* New game setup (2026-12-28): SETUP is kept like the economy, GAME is written after NEW and applies to that game */
        { int b, y, lv; long long m; if (sscanf(ln, "SETUP|%d|%lld|%d|%d", &b, &m, &y, &lv) == 4) { d->su_bots = b; d->su_cash = m; d->su_years = y; d->su_level = lv; snprintf(d->last, sizeof(d->last), "Next new game setup changed."); continue; }
          if (sscanf(ln, "GAME|%d|%lld|%d|%d", &b, &m, &y, &lv) == 4) { if (b >= 0 && b <= DSR_BOTS) d->nbots = b; if (m > 0) { d->cash = m; for (int k = 0; k < DSR_BOTS; k++) d->bcash[k] = m; } if (y > 0) d->years = y;
              if (lv >= 1 && lv <= 4) { d->level = lv; d->rate += (lv - 1) * 100; } continue; } }      /* harder levels lend dearer (its help); 1% a level is OURS */
        if (sscanf(ln, "AMT|%lld", &qty) == 1) { if (qty >= 0 && qty < 5) { d->amt = (int)qty; snprintf(d->last, sizeof(d->last), "Amount changed."); } continue; }
        if (sscanf(ln, "SPEED|%lld", &qty) == 1) { if (qty >= 1 && qty <= 100) { d->speed = (int)qty; snprintf(d->last, sizeof(d->last), "Ticker speed %d.", d->speed); } continue; }
        if (sscanf(ln, "DAY|%lld|%lld", &qty, &cents) == 2) { if (qty == d->month && cents == d->day + 1 && cents < 30) { dsr_day(d); dsr_timeout(d); } continue; }
        if (sscanf(ln, "REPORT|%11[a-z0-9]", tick) == 1) { if (!strcmp(d->report, tick) || !strcmp(tick, "off")) d->report[0] = 0; else snprintf(d->report, sizeof(d->report), "%s", tick); continue; }
        char key[8];
        if (sscanf(ln, "SHORT|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0) { DsrCo *c = &d->co[i]; if (qty > 0 && qty <= dsr_shortroom(d, c) && dsr_worth(d) * 2 >= dsr_shortval(d) + qty * c->price) { long long fee = qty * c->price * d->fee / 1000; dsr_cash(d, -fee); c->shorted += qty; c->sbasis += qty * c->price - fee; c->smark = c->price; snprintf(d->last, sizeof(d->last), "You sell %lld %s short.", qty, c->tick); } } continue; }
        if (sscanf(ln, "COVER|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && qty > 0 && qty <= d->co[i].shorted) { dsr_cover(d, &d->co[i], qty); snprintf(d->last, sizeof(d->last), "You buy back %lld %s.", qty, tick); } continue; }
        if (sscanf(ln, "LBO|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && !dsr_lbowhy(d, &d->co[i])) { dsr_cocash(&d->co[i], -d->lot * d->co[i].price * 125 / 100); dsr_lbo(d, &d->co[i]); snprintf(d->last, sizeof(d->last), "%s buys back %lld of its shares.", tick, d->lot); } continue; }
        if (!strncmp(ln, "CBUY|", 5) || !strncmp(ln, "CSELL|", 6) || !strncmp(ln, "GREEN|", 6) || !strncmp(ln, "MERGE|", 6)) {
            char kind[8], at[12], bt[12]; if (sscanf(ln, "%7[A-Z]|%11[^|]|%11[^|\r\n]", kind, at, bt) != 3) continue;
            int a = dsr_find(d, at), b = dsr_find(d, bt); if (a < 0 || b < 0 || a == b || !dsr_control(d, &d->co[a]) || !d->co[a].shares || !d->co[b].shares) continue;
            if (kind[0] == 'C' && (kind[1] == 'B' || kind[1] == 'S')) { long long q = 0, lot = d->lot; sscanf(ln, "%*[^|]|%*[^|]|%*[^|]|%lld", &q); if (q > 0 && q <= 1000000000LL) d->lot = q;
                if (kind[1] == 'B' && !dsr_cbuywhy(d, a, b)) { dsr_cbuy(d, a, b); snprintf(d->last, sizeof(d->last), "%s buys %lld %s.", at, d->lot, bt); }
                else if (kind[1] == 'S' && d->co[a].own[b] > 0) { dsr_csell(d, a, b); snprintf(d->last, sizeof(d->last), "%s sells %s.", at, bt); }
                d->lot = lot; }
            else if (kind[0] == 'G' && !dsr_greenwhy(d, a, b)) { dsr_green(d, a, b); snprintf(d->last, sizeof(d->last), "%s buys back its stock from %s.", at, bt); }
            else if (kind[0] == 'M') { int prem = 30, part = 0; sscanf(ln, "MERGE|%*[^|]|%*[^|]|%d", &prem);      /* an old row has no premium: 30 */
                if (dsr_mergewhy(d, a, b, prem)) continue;
                const char *bad = dsr_mergefail(d, a, b, prem, &part); long long fee = dsr_mergefee(d, b) * part / 100;
                dsr_cocash(&d->co[a], -fee); d->co[a].book -= fee / d->co[a].shares; if (d->co[a].book < 1) d->co[a].book = 1;
                if (bad) snprintf(d->last, sizeof(d->last), "Merger fails: %s.", bad);
                else { dsr_merge(d, a, b, prem); dsr_shorts(d); dsr_cover(d, &d->co[b], d->co[b].shorted); snprintf(d->last, sizeof(d->last), "%s merges with %s and owns all of it.", at, bt); }
                dsr_say(d, d->last); }
            continue; }
        if (sscanf(ln, "TFLIQ|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick), a = i < 0 ? -1 : dsr_parent(d, i); if (a >= 0) { dsr_taxfree(d, a, i); snprintf(d->last, sizeof(d->last), "%s is folded into %s, tax free.", tick, d->co[a].tick); } continue; }
        if (sscanf(ln, "SPIN|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick), s = i < 0 ? -1 : dsr_spinsub(d, i); if (s >= 0 && dsr_control(d, &d->co[i])) { snprintf(d->last, sizeof(d->last), "%s spins off its %s stock to its shareholders.", d->co[i].tick, d->co[s].tick); dsr_spin(d, i, s); } continue; }
        if (sscanf(ln, "AFEE|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && dsr_control(d, &d->co[i]) && dsr_advises(d, &d->co[i]) && qty >= 2 && qty <= 10) { for (int k = 0; k < d->n; k++) if (d->co[k].kind == 3 && !strcmp(d->co[k].adviser, tick)) d->co[k].afee = (int)qty; snprintf(d->last, sizeof(d->last), "%s now charges its funds %lld.%lld%% a year.", tick, qty / 10, qty % 10); } continue; }
        if (sscanf(ln, "ATRUST|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && !dsr_trustwhy(d, i)) dsr_trust(d, i); continue; }
        if (sscanf(ln, "ADV|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && qty > 0 && qty <= d->cash && d->co[i].shares && dsr_control(d, &d->co[i])) { d->cash -= qty; d->co[i].adv += qty; dsr_cocash(&d->co[i], qty); snprintf(d->last, sizeof(d->last), "You advance %lld.%02lld to %s.", qty / 100, qty % 100, tick); } continue; }
        if (sscanf(ln, "RECALL|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && qty > 0 && qty <= d->co[i].adv && qty <= d->co[i].cash) { d->cash += qty; d->co[i].adv -= qty; dsr_cocash(&d->co[i], -qty); snprintf(d->last, sizeof(d->last), "%s repays you %lld.%02lld.", tick, qty / 100, qty % 100); } continue; }
        if (sscanf(ln, "SPLIT|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && dsr_control(d, &d->co[i]) && dsr_cansplit(&d->co[i], qty)) { dsr_split(d, i, qty); snprintf(d->last, sizeof(d->last), "%s %s %lld for %lld.", tick, qty > 0 ? "splits" : "reverse splits", qty > 0 ? qty : 1, qty > 0 ? 1 : -qty); } continue; }
        if (sscanf(ln, "PREPAY|%lld", &qty) == 1) { if (qty > 0 && qty <= dsr_prepayable(d)) { d->cash -= qty; if (d->cash < 0) { d->debt -= d->cash; d->cash = 0; } d->prepaid += qty; snprintf(d->last, sizeof(d->last), "Prepaid income tax: %lld.%02lld.", qty / 100, qty % 100); } continue; }
        if (sscanf(ln, "MGT|%11[^|]|%7[a-z]|%lld", tick, key, &qty) == 3) {
            int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || qty < -10 || qty > 1000 || (qty < 0 && strcmp(key, "growth"))) continue;
            DsrCo *m = &d->co[i];
            if (!strcmp(key, "ceo")) { if (qty && !m->ceo) m->ceosince = d->month; if (qty) for (int j = 0; j < d->n; j++) d->co[j].ceo = 0; m->ceo = qty != 0; snprintf(d->last, sizeof(d->last), m->ceo ? "You are chief executive of %s." : "You resigned from %s.", m->tick); }
            else if (!strcmp(key, "div")) { m->div = (int)qty; snprintf(d->last, sizeof(d->last), "%s now pays %d.%02d a share each year.", m->tick, m->div / 100, m->div % 100); }
            else if (!strcmp(key, "prod") && qty <= 30) { m->prod = (int)qty; snprintf(d->last, sizeof(d->last), "%s now spends %d%% of sales on productivity.", m->tick, m->prod); }
            else if (!strcmp(key, "growth") && qty <= 60) { m->growth = (int)qty; snprintf(d->last, sizeof(d->last), "%s growth target %d%%.", m->tick, m->growth); }
            continue;
        }
        if (sscanf(ln, "WATCH|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0) { d->co[i].watched = !d->co[i].watched; snprintf(d->last, sizeof(d->last), "%s %s the watch list.", d->co[i].tick, d->co[i].watched ? "added to" : "taken off"); } continue; }
        if (!strncmp(ln, "SAVED|", 6)) { int k = atoi(ln + 6); d->report[0] = 0; snprintf(d->last, sizeof(d->last), "Saved as game %d.", k); continue; }
        if (!strncmp(ln, "LOADED|", 7)) { int k = atoi(ln + 7); d->report[0] = 0; if (k > 0) snprintf(d->last, sizeof(d->last), "Game %d opened.", k); else snprintf(d->last, sizeof(d->last), "Earlier game brought back."); continue; }
        if (!strncmp(ln, "WFILL|", 6)) { int had = 0, add = 0; for (int i = 0; i < d->n; i++) if (d->co[i].held > 0 || dsr_control(d, &d->co[i])) { had++; if (!d->co[i].watched) { d->co[i].watched = 1; add++; } }
            if (add) snprintf(d->last, sizeof(d->last), "%d of your stocks added to the watch list.", add); else snprintf(d->last, sizeof(d->last), "%s", had ? "All your stocks were already on the list." : "You do not own any stocks."); continue; }
        if (!strncmp(ln, "UNWATCH|", 8)) { for (int i = 0; i < d->n; i++) d->co[i].watched = 0; snprintf(d->last, sizeof(d->last), "Watch list cleared."); continue; }
        if (sscanf(ln, "PICK|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0) { if (i != d->pick) d->prev = d->pick; d->pick = i; if (d->set[SET_AUTOADD] && !d->co[i].watched) { int n = 0; for (int j = 0; j < d->n; j++) n += d->co[j].watched; if (n < 16) d->co[i].watched = 1; } snprintf(d->last, sizeof(d->last), "Looking at %s.", d->co[i].name); } continue; }
        if (dsr_gameover(d)) { long long w = dsr_worth(d); snprintf(d->last, sizeof(d->last), "The game is over. Final net worth %lld.%02lld.", w / 100, llabs(w % 100)); }
        if ((d->out || dsr_gameover(d)) && !dsr_stays(ln)) continue;
        if (!strncmp(ln, "REFUSED|", 8)) { dsr_trim(ln); snprintf(d->last, sizeof(d->last), "%.100s", ln + 8); continue; }
        if (sscanf(ln, "TURN|%lld", &qty) == 1) { if (qty == d->turns + 1) { dsr_turn(d); snprintf(d->last, sizeof(d->last), "Your turn begins."); } continue; }
        if (sscanf(ln, "TICK|%lld", &qty) == 1) { if (qty == d->month + 1) { dsr_month(d); snprintf(d->last, sizeof(d->last), "Month %lld.", d->month); dsr_timeout(d); } continue; }
        /* company financing, control only: your cash goes into the company's book, or it pays every holder out of book */
        /* a startup, as watched in the real game: you pay in, a tenth is lost to start-up costs, you own all of it; at most one a year */
        /* the contingency reserve, as watched: adding to it lowers what the company reports, drawing it down raises it (cents a share) */
        if (sscanf(ln, "RESERVE|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i])) continue; DsrCo *m = &d->co[i];
            if (!cents || m->reserve + cents < 0 || m->book - cents < 1) continue; m->reserve += cents; m->book -= cents;
            snprintf(d->last, sizeof(d->last), "%s reserve is now %lld.%02lld a share.", m->tick, m->reserve / 100, m->reserve % 100); continue; }
        /* new shares: who 1 is you, 0 an outside investor. The money joins the company's book; holders who do not buy are diluted */
        long long who = 0;
        if (sscanf(ln, "OFFER|%11[^|]|%lld|%lld", tick, &who, &cents) == 3) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i])) continue; DsrCo *m = &d->co[i];
            long long more = m->price > 0 ? cents / m->price : 0, paid = more * m->price;
            if (more < 1 || d->month < m->offered + 12 || (who && paid > d->cash)) continue;
            m->book = (m->book * m->shares + paid) / (m->shares + more); m->shares += more; m->offered = d->month;
            if (who) { if (!m->held) m->since = d->month; d->cash -= paid; m->held += more; m->paid += paid; }
            snprintf(d->last, sizeof(d->last), "%s sold %lld new shares to %s.", m->tick, more, who ? "you" : "an outside investor"); continue; }
        /* taxable liquidation: the book is paid out to the holders and the company is closed. No tax is charged here yet */
        if (sscanf(ln, "LIQUIDATE|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i])) continue; DsrCo *m = &d->co[i];
            if (m->lby >= 0) { d->co[m->lby].loan[0] -= m->lent; m->lby = -1; m->lent = 0; } m->price = m->book; d->cash += m->adv; m->adv = 0; dsr_shorts(d); dsr_cover(d, m, m->shorted); long long got = m->held * m->book; dsr_gain(d, got - m->paid, m->since); for (int b = 0; b < DSR_BOTS; b++) { d->bcash[b] += m->bot[b] * m->book; m->bot[b] = 0; } d->cash += got; m->shares = m->held = m->paid = 0; m->price = m->last_price = 0; m->book = 1; m->ceo = m->div = 0;
            snprintf(d->last, sizeof(d->last), "%s is liquidated. You received %lld.%02lld.", m->tick, (got < 0 ? -got : got) / 100, (got < 0 ? -got : got) % 100); continue; }
        /* management, as watched: restructuring writes off part of the business (book falls); firing the managers happens at once */
        if (sscanf(ln, "RESTRUCT|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || cents < 1 || cents > 50) continue; DsrCo *m = &d->co[i];
            m->book -= m->book * cents / 100; if (m->book < 1) m->book = 1; snprintf(d->last, sizeof(d->last), "%s writes off %lld%% of its business.", m->tick, cents); continue; }
        if (sscanf(ln, "FIRE|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i])) continue; snprintf(d->last, sizeof(d->last), "The executives of %s have been dismissed.", d->co[i].tick); continue; }
        int kind = 0;
        if (sscanf(ln, "STARTUP|%lld|%d", &cents, &kind) >= 1) {
            if (cents <= 0 || cents > d->cash || d->shares <= 0 || d->n >= DSR_MAX || d->month < d->st3 + 24) continue;
            DsrCo *s = &d->co[d->n];
            if (d->n >= d->all) { memset(s, 0, sizeof(*s)); snprintf(s->tick, sizeof(s->tick), "NEW%d", d->n - d->all + 1); snprintf(s->name, sizeof(s->name), "Startup Company %d", d->n - d->all + 1); snprintf(s->ind, sizeof(s->ind), "New venture"); }
            s->book = (cents - cents / 10) / d->shares; if (s->book < 1) s->book = 1; s->price = s->last_price = s->book; s->cash = cents - cents / 10; s->held = d->shares; s->paid = cents; s->since = d->month; s->bpaid = s->bsince = 0; s->nh = 1; s->hp[0] = s->price; s->hb[0] = s->book;
            s->reserve = 0; s->shares = d->shares; s->born = d->month; s->offered = -12; s->bonds = s->coupon = s->mybonds = 0; s->asset_month = -1; for (int b = 0; b < DSR_BOTS; b++) s->bot[b] = 0; s->watched = 0; s->ceo = s->div = s->prod = s->growth = 0; s->eff = 0;
            s->kind = kind == 1 || kind == 2 ? kind : 0; dsr_books_open(s); s->loan[0] = 0; s->lent = 0; s->lby = -1; s->frozen = 0; d->n++; d->cash -= cents; d->st3 = d->st2; d->st2 = d->started; d->started = d->month; snprintf(d->last, sizeof(d->last), "%s is started. You own all of it.", s->tick); continue; }
        if (sscanf(ln, "CONTRIB|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || d->co[i].shares <= 0 || !dsr_control(d, &d->co[i]) || cents <= 0 || cents > d->cash) continue; d->cash -= cents; dsr_cocash(&d->co[i], cents); d->co[i].book += cents / d->co[i].shares; snprintf(d->last, sizeof(d->last), "You put %lld.%02lld into %s.", cents / 100, cents % 100, tick); continue; }
        if (sscanf(ln, "XDIV|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || cents <= 0 || cents >= d->co[i].book) continue; d->co[i].book -= cents; d->co[i].price = d->co[i].price > cents ? d->co[i].price - cents : 1;      /* ex-dividend: the price drops by what was paid */ dsr_cocash(&d->co[i], -cents * d->co[i].shares); d->qdiv += cents * d->co[i].held; d->cash += cents * d->co[i].held; d->paid_out += cents * d->co[i].held; snprintf(d->last, sizeof(d->last), "%s paid an extra %lld.%02lld a share.", tick, cents / 100, cents % 100); continue; }
        { char ty; long long m, st, pr, q; int n;
          if (sscanf(ln, "OPT|%11[^|]|%c|%lld|%lld|%lld|%lld", tick, &ty, &m, &st, &pr, &q) == 6) { int i = dsr_find(d, tick), s = 0; while (s < DSR_NOPT && d->opt[s].on) s++;
              if (i < 0 || s == DSR_NOPT || (ty != 'C' && ty != 'P') || m < 1 || m > 12 || st != d->co[i].price || pr != dsr_tv(st, m) || q <= 0 || q > d->co[i].shares || d->cash < dsr_cost(d, q, pr)) continue;
              d->cash -= dsr_cost(d, q, pr); d->opt[s].on = 1; d->opt[s].co = i; d->opt[s].put = ty == 'P'; d->opt[s].strike = st; d->opt[s].cost = dsr_cost(d, q, pr); d->opt[s].qty = q; d->opt[s].exp = d->month + m;
              snprintf(d->last, sizeof(d->last), "Bought %s on %s, %lld months.", ty == 'P' ? "puts" : "calls", tick, m); continue; }
          if (sscanf(ln, "ESOX|%d|%c", &n, &ty) == 2) { if (n < 0 || n >= DSR_NESO || !d->eso[n].on || d->month < d->eso[n].vest) continue;
              if (ty == 'E') dsr_esoexercise(d, n); else if (ty == 'S' && dsr_esoval(d, n) > 0) dsr_esosell(d, n, dsr_esoval(d, n));
              continue; }
          if (sscanf(ln, "OPTX|%d|%c", &n, &ty) == 2) { if (n < 0 || n >= DSR_NOPT || !d->opt[n].on || (ty != 'S' && ty != 'E')) continue;
              long long got = ty == 'E' ? dsr_intrinsic(d, n) * d->opt[n].qty : dsr_optval(d, n); if (ty == 'E' && !got) continue; got -= (got < 0 ? -got : got) * d->fee / 1000;      /* the fee hurts either way */
              dsr_gain(d, got - d->opt[n].cost, d->month); dsr_cash(d, got); d->opt[n].on = 0; snprintf(d->last, sizeof(d->last), "%s the %s option for %lld.%02lld.", ty == 'E' ? "Exercised" : got < 0 ? "Bought back" : "Sold", d->co[d->opt[n].co].tick, (got < 0 ? -got : got) / 100, (got < 0 ? -got : got) % 100); continue; }      /* "Bought back" already says which way the money went */
          if (sscanf(ln, "FUT|%d|%lld|%lld", &n, &q, &pr) == 3) { if (n < 0 || n >= DSR_NFUT || !q || q > 100 || q < -100 || pr != d->ap[n]) continue;
              long long count = q > 0 ? q : -q, done = 0; q = q > 0 ? 1 : -1;
              for (; done < count; done++) { long long val = dsr_contract(n) * pr, fee = val * d->fee / 1000; int opening = d->fu[n] * q >= 0;
              if (opening && d->fu[n] * q >= 10) fee += val * 3 / 100;      /* past ten contracts only a worse price is offered */
              if (d->cash < fee + (opening ? val / 20 : 0)) break; d->cash -= fee; d->fu[n] += q; }
              if (done) snprintf(d->last, sizeof(d->last), "%s %lld %s contract(s).", q > 0 ? "Bought" : "Sold", done, dsr_kind[n].name); continue; } }
        if (sscanf(ln, "ISSUE|%11[^|]|%lld|%lld", tick, &cents, &qty) == 3) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || d->co[i].bonds || cents <= 0 || qty <= 0 || d->month < d->co[i].born + 24) continue;
            d->co[i].bonds = cents; d->co[i].coupon = qty; snprintf(d->last, sizeof(d->last), "%s issues %lld.%02lld%% bonds.", tick, qty / 100, qty % 100); continue; }
        if (sscanf(ln, "RETIRE|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || !d->co[i].bonds) continue;
            dsr_gain(d, d->co[i].mybonds - d->co[i].bpaid, d->co[i].bsince); d->co[i].bpaid = 0; d->cash += d->co[i].mybonds; d->co[i].mybonds = d->co[i].bonds = d->co[i].coupon = 0; snprintf(d->last, sizeof(d->last), "%s calls in its bonds.", tick); continue; }
        if (sscanf(ln, "CBOND|%11[^|]|%lld|%lld", tick, &qty, &cents) == 3) { int i = dsr_find(d, tick); if (i < 0 || !d->co[i].bonds) continue; DsrCo *m = &d->co[i];
            if (cents != dsr_bondpx(d, m) || !qty) continue; long long val = (qty > 0 ? qty : -qty) * cents / 100, fee = val * d->fee / 1000;
            if (qty > 0) { if (m->mybonds + qty > m->bonds || d->cash < val + fee) continue; d->cash -= val + fee; if (!m->mybonds) m->bsince = d->month; m->bpaid += val + fee; } else { if (m->mybonds < -qty || !m->mybonds) continue; long long basis = m->bpaid * -qty / m->mybonds; m->bpaid -= basis; dsr_gain(d, val - fee - basis, m->bsince); d->cash += val - fee; }
            m->mybonds += qty; snprintf(d->last, sizeof(d->last), "%s %s bonds at %lld%% of par.", qty > 0 ? "Bought" : "Sold", tick, cents); continue; }
        if (sscanf(ln, "SUE|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || !d->co[i].shares || dsr_control(d, &d->co[i]) || cents <= 0 || cents > d->cash) continue;
            d->cash -= cents; dsr_cocash(&d->co[i], -cents); d->co[i].book -= cents / d->co[i].shares;      /* as in the reference, the other side spends about as much */
            d->co[i].book -= cents * dsr_lawwin[d->set[SET_LAW]] / dsr_lawfee[d->set[SET_LAW]] / d->co[i].shares; if (d->co[i].book < 1) d->co[i].book = 1;
            snprintf(d->last, sizeof(d->last), "You file a nuisance suit. %s must spend as much to defend it.", tick); continue; }
        if (sscanf(ln, "CASSET|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick); if (i < 0) continue; DsrCo *c = &d->co[i]; long long op = c->book * c->shares - c->cash; if (c->kind || op < 10 || !dsr_control(d, c) || c->asset_month == d->month) continue;
            long long part = op / 10, loss = part / 10; dsr_cocash(c, part - loss); c->book -= loss / c->shares; c->taxloss += loss; c->sales -= c->sales / 10; c->asset_month = d->month; snprintf(d->last, sizeof(d->last), "%s sells a tenth of its business assets for %lld.%02lld.", tick, (part - loss) / 100, (part - loss) % 100); continue; }
        if (sscanf(ln, "ASSET|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick), s = dsr_seller(d); if (i < 0 || s < 0 || i == s || !dsr_control(d, &d->co[i]) || d->co[i].asset_month == d->month) continue;
            long long block = d->co[s].book * d->co[s].shares / 10; d->co[i].book += block * 5 / 100 / d->co[i].shares; d->co[i].asset_month = d->month;
            snprintf(d->last, sizeof(d->last), "%s buys assets from %s at 95%% of cost.", tick, d->co[s].tick); continue; }
        { int lk, step; if (sscanf(ln, "LOAN|%11[^|]|%d|%d", tick, &lk, &step) == 3) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || lk < 0 || lk > 3 || (step != 1 && step != -1)) continue; DsrCo *m = &d->co[i];
              if (!m->kind || m->kind == 3 || !lk || (m->kind == 2 && lk != 3)) continue; long long amt = m->book * m->shares / 4, cap = m->kind == 1 ? 10 * m->book * m->shares : m->dep;
              if (step > 0 && (lk == 3 && m->kind == 2 ? m->loan[3] + amt > cap : dsr_loans(m) + amt > cap)) continue; if (step < 0 && amt > m->loan[lk]) amt = m->loan[lk]; if (amt <= 0) continue;
              m->loan[lk] += step * amt; snprintf(d->last, sizeof(d->last), "%s %s loans.", tick, step > 0 ? "adds to its" : "sells some of its"); continue; } }
        { char bt[12], op; if (sscanf(ln, "NLOAN|%11[^|]|%11[^|]|%c", tick, bt, &op) == 3) {      /* Buy, Sell, Call, Freeze */
              int i = dsr_find(d, tick), j = dsr_find(d, bt); if (i < 0 || j < 0 || d->co[i].kind != 1 || d->co[j].kind || !d->co[j].shares || !dsr_control(d, &d->co[i])) continue; DsrCo *m = &d->co[i], *q = &d->co[j];
              if (op == 'B') { long long amt = dsr_offered(q), over = dsr_loanprice(q, amt) - amt; if (q->lby == i || amt <= 0 || dsr_loans(m) + amt > 10 * m->book * m->shares) continue;
                  if (q->lby >= 0) d->co[q->lby].loan[0] -= q->lent; q->lby = i; q->lent = amt; m->loan[0] += amt; m->book -= over / m->shares; if (m->book < 1) m->book = 1; snprintf(d->last, sizeof(d->last), "%s buys the loan to %s.", tick, bt); continue; }
              if (q->lby != i) continue;
              if (op == 'S') { m->loan[0] -= q->lent; q->lent = 0; q->lby = -1; q->frozen = 0; snprintf(d->last, sizeof(d->last), "%s sells the loan to %s.", tick, bt); }
              else if (op == 'C' && q->lent > 1) { long long half = q->lent / 2; q->lent -= half; m->loan[0] -= half; snprintf(d->last, sizeof(d->last), "%s calls in half its loan to %s.", tick, bt); }
              else if (op == 'F') { q->frozen = !q->frozen; snprintf(d->last, sizeof(d->last), "%s %s lending to %s.", tick, q->frozen ? "freezes" : "unfreezes", bt); }
              continue; } }
        if (!strncmp(ln, "SWAP|", 5)) { char kd = 0; int lg = 0; long long nt = 0, fx = 0; if (sscanf(ln, "SWAP|%11[^|]|%c|%d|%lld|%lld", tick, &kd, &lg, &nt, &fx) == 5) { int i = dsr_find(d, tick);
            if (i >= 0 && !d->co[i].swleft && nt > 0 && dsr_control(d, &d->co[i])) { DsrCo *m = &d->co[i]; m->swk = kd; m->swlong = lg; m->swn = nt; m->swfix = fx; m->swleft = 12; snprintf(d->last, sizeof(d->last), "%s signed a swap: it %s %lld.%02lld%% fixed for a year.", m->tick, lg ? "receives" : "pays", fx / 100, fx % 100); } } continue; }
        if (!strncmp(ln, "SWAPX|", 6)) { if (sscanf(ln, "SWAPX|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && d->co[i].swleft && d->co[i].shares && dsr_control(d, &d->co[i])) { DsrCo *m = &d->co[i];
            m->book += dsr_after_tax(d, dsr_swpay(d, m, m->swleft) / m->shares); if (m->book < 1) m->book = 1; m->swleft = 0; snprintf(d->last, sizeof(d->last), "%s ended its interest rate swap.", m->tick); } } continue; }
        if (sscanf(ln, "RUMOR|%11s", tick) == 1) {      /* drop, odds of being caught, fine and the limit are our own numbers */
            int i = dsr_find(d, tick); if (i < 0 || d->rum_at == d->month + 1) continue; d->rum_at = d->month + 1;      /* the reference refuses rumors that come too close together; a month is our own figure */ DsrCo *m = &d->co[i]; int x = d->rumors * 7 + d->month * 13 + d->day + i, drop = 5 + x % 8; d->rumors++;
            m->price -= m->price * drop / 100; if (m->price < 1) m->price = 1;
            if (x % 4 == 0) { long long fine = d->cash / 20 > 0 ? d->cash / 20 : 0; d->cash -= fine; snprintf(d->last, sizeof(d->last), "%s drops %d%%, but the rumor is traced to you. Fined %lld.%02lld.", tick, drop, fine / 100, fine % 100); }
            else snprintf(d->last, sizeof(d->last), "%s drops %d%% on Street rumors.", tick, drop);
            continue; }
        if (sscanf(ln, "LENDER|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && d->co[i].kind == 1 && d->co[i].shares > 0) { d->lender = i; snprintf(d->last, sizeof(d->last), "You now bank with %s.", d->co[i].tick); } continue; }
        if (sscanf(ln, "BORROW|%lld", &cents) == 1) { if (cents > 0 && cents <= dsr_room(d)) { d->debt += cents; d->cash += cents; snprintf(d->last, sizeof(d->last), "Borrowed %lld.%02lld.", cents / 100, cents % 100); } continue; }
        if (sscanf(ln, "REPAY|%lld", &cents) == 1) { if (cents > 0 && cents <= d->cash && cents <= d->debt) { d->debt -= cents; d->cash -= cents; snprintf(d->last, sizeof(d->last), "Repaid %lld.%02lld.", cents / 100, cents % 100); } continue; }
        if (sscanf(ln, "%7[A-Z]|%11[^|]|%lld|%lld", verb, tick, &qty, &cents) != 4 || qty <= 0 || qty > 1000000000LL) continue;
        if (!strcmp(verb, "ABUY") || !strcmp(verb, "ASELL")) {
            int k = atoi(tick); if (k < 0 || k >= DSR_NA || cents != d->ap[k]) continue;
            if (verb[1] == 'B' && d->cash >= dsr_cost(d, qty, cents)) { d->cash -= dsr_cost(d, qty, cents); if (!d->ah[k]) d->gsince[k] = d->month; d->gcost[k] += dsr_cost(d, qty, cents); d->ah[k] += qty; snprintf(d->last, sizeof(d->last), "Bought %lld %s.", qty, dsr_kind[k].name); }
            else if (verb[1] == 'S' && d->ah[k] >= qty) { long long basis = d->gcost[k] * qty / d->ah[k]; d->gcost[k] -= basis; dsr_gain(d, dsr_proceeds(d, qty, cents) - basis, d->gsince[k]); d->ah[k] -= qty; d->cash += dsr_proceeds(d, qty, cents); snprintf(d->last, sizeof(d->last), "Sold %lld %s.", qty, dsr_kind[k].name); }
            continue;
        }
        int i = dsr_find(d, tick); if (i < 0) continue;
        DsrCo *c = &d->co[i];
        {   /* a public offer is above the market and drags the price half way up; a big sale goes under it and takes the price there */
            int offer = !strcmp(verb, "BUY") && cents == dsr_offerpx(c, qty, d->level), block = !strcmp(verb, "SELL") && c->held >= qty && cents == dsr_sellpx(c, qty);
            if (cents != c->price && !offer && !block) continue;
            if (offer && d->cash >= dsr_cost(d, qty, cents) && c->held + dsr_botheld(c) + qty <= c->shares) c->price += (cents - c->price) / 2; else if (block) c->price = cents; }
        if (!strcmp(verb, "BUY") && c->held + dsr_botheld(c) + qty <= c->shares && d->cash >= dsr_cost(d, qty, cents)) { d->cash -= dsr_cost(d, qty, cents); if (!c->held) c->since = d->month; c->held += qty; c->paid += dsr_cost(d, qty, cents); snprintf(d->last, sizeof(d->last), "Bought %lld %s.", qty, c->tick); }
        else if (!strcmp(verb, "SELL") && c->held >= qty) { long long basis = c->paid * qty / c->held; dsr_gain(d, dsr_proceeds(d, qty, cents) - basis, c->since); c->paid -= basis; c->held -= qty; d->cash += dsr_proceeds(d, qty, cents); if (!dsr_control(d, c)) c->ceo = 0; snprintf(d->last, sizeof(d->last), "Sold %lld %s.", qty, c->tick); }
    }
    fclose(f);
    dsr_sweep(d);      /* after the last row */
    dsr_settle(d);
    dsr_note(d);
    return d->n > 0;
}
#endif
