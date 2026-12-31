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
#define DSR_MAX 230     /* companies.pdl lists 200; the rest is room for startups */
#define DSR_SET2 66     /* the list was this long until 2026-12-29: a game of up to 66 names its startups as it did then */
#define DSR_HIST 96
#define DSR_NWIRE 60    /* headlines kept, as many as the reference shows */
#define DSR_NE 11       /* figures with a chart of their own: stock index, your net worth, prime, long yield, short yield, GDP growth, then the five goods */
#define DSR_NOPT 24
#include "../../../&.widgits/_shared-lib/world_balance.c"      /* the Supply and demand economy */
#define DSR_NFLT 14       /* database search tests: 0-7 came first; 8 value at most, 9 management, 10 analyst, 11 hide not traded, 12 next quarter, 13 supply/demand improving. Ledger rows FILT|n keep their numbers */
#define DSR_NESO 24       /* your executive stock options */
#define DSR_NCOPT 32      /* options companies have sold */
#define DSR_NFUT 5       /* the commodities: crude, gold, silver, wheat, corn (the first five goods) */
/* Select Law Firm, cheap, average, expensive: what a suit costs (percent of the usual) and the damage it does. Our numbers. */
static const int dsr_lawfee[3] = {50, 100, 200}, dsr_lawwin[3] = {30, 100, 300};
#define DSR_NPC 4       /* at most this many computer players (2 to 5 players in all, the reference) */
#define DSR_NPC0 2      /* and this many unless the setup says otherwise */
#define DSR_SEATS 5     /* people at one desk, dsr_seats.h */
#define DSR_BOTS (DSR_NPC + DSR_SEATS)      /* holders with a slot of their own in each company: the computer players, then people who are not at the desk */
#define CU_NF 15      /* facts a computer player weighs in a custom game, dsr_custom.h */
enum { SET_LAW, SET_NOPOP, SET_NOEARN, SET_AUTOSAVE, SET_EXOPT, SET_MAKEDEL, SET_TAKEDEL, SET_BIGCHART, SET_AUTOADD, SET_AUTOPILOT, DSR_NSET };
typedef struct { char tick[12], name[48]; int land;      /* where it is incorporated, an index in dsr_land */ long long price, book, price0, book0, price_start, book_start, last_price, held, paid, hp[DSR_HIST], hb[DSR_HIST], hh[DSR_HIST], hl[DSR_HIST]; int nh, watched, ceo, div, prod, growth; long long lent; int lby, frozen; int kind, kind0; char ind[20]; long long bq, ofq, aofn, aof; int pilot; char tick0[12], name0[48];      /* settings, offers for sale, autopilot (0 follows the global switch, 1 on, 2 off), names at game start */ long long shorted, sbasis, smark, cash, cash0, taxloss, taxloss0, own[DSR_MAX], corp, omark, sales, sales0, sued, adv; long long loan[4], dep, since, bpaid, bsince, bonds, coupon, mybonds, asset_month, reserve, shares, born, offered, bot[DSR_BOTS]; long long eff; long long swn, swfix; int swk, swlong, swleft; long long divrest, bookq; int ceolost; int afee, disq; char adviser[12], adviser0[12], follows[20]; long long ceosince; long long pm, pm0, mood, eref, fair, e0; int er, prof, erk, luck, g9, uq, ub, kq, lossn; long long ul;      /* rule 9 (dsr_grade.h): on, its usual bank debt, other debt and cash in thousandths of net worth, months an old loss still counts, the bank debt whose interest its usual earnings carry */      /* rule 6 (dsr_earn.h): worth in thousandths of net worth, a year's earnings before any month has passed, its extra return */      /* rule 4 (dsr_prices.h): usual price to book now and at the start, how the market feels about it, its usual earnings */ long long drawn, crest; int drby;      /* a bank loan it drew itself (dsr_more.h): owed, cents not yet in book, bank + 1 */
} DsrCo;      /* a fund: fee in tenths of a percent a year, who is paid, the industry it follows (empty = all) */      /* div: dividend in cents per share per year; prod: spending level 0..3; growth: target growth percent */
/* Goods you can trade besides shares: five commodities and two government bonds. Prices are cents for one unit; lot is what one press trades; coupon is percent a year (bonds only). */
#define DSR_NIND 32
#define DSR_NA 7
typedef struct { const char *name; long long base, lot; int coupon; } DsrKind;
/* Where a company may incorporate. 0 is where every listed company is. Two things follow from it, both in the reference's help: the Corporate Shares Tax
   falls on United States companies, and companies of China and India are spared the Carbon Tax. The list itself is OURS. */
static const char *const dsr_land[] = {"United States", "Australia", "Brazil", "Canada", "Chile", "China", "France", "Germany", "India", "Japan", "Mexico", "Netherlands", "South Korea", "Switzerland", "United Kingdom"};
#define DSR_NLAND ((int)(sizeof(dsr_land) / sizeof(dsr_land[0])))
/* the word that goes before the name in a sentence */
static const char *dsr_landthe(int i) { return !strncmp(dsr_land[i], "United", 6) || !strcmp(dsr_land[i], "Netherlands") ? "the " : ""; }
static int dsr_landno(const char *s) { for (int i = 0; i < DSR_NLAND; i++) if (!strcmp(dsr_land[i], s)) return i; return -1; }
static const DsrKind dsr_kind[DSR_NA] = { {"Crude Oil", 8000, 10, 0}, {"Gold", 120000, 1, 0}, {"Silver", 1800, 50, 0}, {"Wheat", 500, 100, 0}, {"Corn", 400, 100, 0}, {"Long Bond", 100000, 1, 7}, {"Short Bond", 100000, 1, 5} };
/* world news (2026-12-28): one data row set from events.pdl. fx: prime (hundredths of %), crude, gold, silver, wheat, corn (percent of usual price),
 * growth (thousandths of book a month), government debt (hundredths of % of GDP), spending and revenue (percent change), bank loans lost (percent). */
#define DSR_NEV 12
#define DSR_NEVIND 12
enum { EF_RATE, EF_OIL, EF_GOLD, EF_SILVER, EF_WHEAT, EF_CORN, EF_GROWTH, EF_DEBT, EF_SPEND, EF_REV, EF_LOANS, DSR_NEF };
#define DSR_NCUR 7
static const struct { const char *name; } dsr_cur[DSR_NCUR] = {{"U.S. Dollars"}, {"Euros"}, {"British Pounds"}, {"Japanese Yen"}, {"Canadian Dollars"}, {"Australian Dollars"}, {"Swiss Francs"}};
typedef struct { char key[12], head[72], end[72]; int weight, months, fx[DSR_NEF], n_ind, ind_pm[DSR_NEVIND]; char ind[DSR_NEVIND][20]; } DsrEv;
typedef struct {
    struct { int co, put, on; long long strike, qty, exp, cost; } opt[DSR_NOPT];
    struct { int co, on; long long strike, qty, exp, vest; } eso[DSR_NESO];
    struct { int by, co, put, on; long long strike, qty, exp, mark, cost; } copt[DSR_NCOPT]; long long cg[DSR_MAX][DSR_NA], cgb[DSR_MAX][DSR_NA], cgr[DSR_MAX]; int n_cb; long long cb[DSR_MAX][DSR_MAX], cbb[DSR_MAX][DSR_MAX], cbm[DSR_MAX][DSR_MAX];      /* face, cost and marked value of bonds a company holds of another, dsr_cobond.h */
    long long at_due[DSR_MAX], at_sum[DSR_MAX], ad_due, ad_next, ad_sum; int at_def[DSR_MAX], at_on, ad_by, ad_co, ad_pct, ad_ask;      /* antitrust suits, dsr_suit.h */
         /* goods a company holds, their average price, cents not yet in its book (dsr_cotr.h). Below: a negative copt qty is an option the company holds itself */      /* qty is what the company sold; mark is the debt already counted in its net worth */      /* put and call options held; a negative qty is one you sold short, and its cost is minus what you were paid */
    long long fu[DSR_NFUT];      /* futures contracts per commodity: + long, - short */
    long long ixn, ixp;      /* stock index futures: contracts (+ long), the index they were last settled at */
    int ask, mcall;      /* a margin call asks before it sells (games begun with NEW|n|2); 1 = asked, waiting; 2 = goods and futures first */
    long long ap[DSR_NA], ah[DSR_NA], shares, paid_out, started, st2, st3, rum_at, bcash[DSR_BOTS], turns, moves, max_moves, nbots; int pending; char held_note[128];
    DsrCo co[DSR_MAX]; int n, all, base, named, next_n, pick; int who; /* 1 = you are the active entity (Select Player), 0 = the picked company */ int nwhy; char why[112]; /* the refusal on show and how many times in a row; nwhy 0 = none */ int look; int prev, rumors; long long rate0, tax, tax0, gcash, gcash0, gdp, rev, rev0, spend, spend0, gdebt, gdebt0, cpi_was, book_was, infl, growth, paid_tax, wealth_pct, shtax_pct, carbon_pct, hold_pct, oil_pct, care_pct; char gov[24]; long long st, lt, qdiv, intr, wage, closs, deduct, losscap, niit_at, niit, ord_upto[8], cg_upto[4], gcost[DSR_NA], gsince[DSR_NA]; int ord_pct[8], cg_pct[4], n_ord, n_cg; int out, lender, flt[DSR_NFLT]; long long living, prepaid, month, cash, debt, start, lot, fee, rate, limit, step, near, revert, noise, grow, bump, seed; char last[128], news[6][128]; int n_news, mid, on, speed, day; char report[24]; long long opens; /* how many windows have been opened */
    int econ_next, pop_next, res_next; char uni_next[16]; WbWorld w; long long typed; int amt, su_bots, su_years, su_level, years, level; long long su_cash, nbots0; long long pmh[4][DSR_NFUT];      /* the economy chosen for the next new game, and this game's world (off = classic) */
    int rules;      /* the rule number of this game: 3 since 2026-12-29, 4 with the new prices */
    int prices; long long mkmood;      /* PRICES in companies.pdl: the rule new games get, 5 = with bonds that fall due (dsr_bonds.h); the market's mood (dsr_prices.h) */
    int fon[DSR_NFLT]; long long flim[DSR_NFLT]; int cur, cur_next, nw_kind, nw_land;      /* nw_land: a company just started may still choose its country */ long long begun;      /* the cash this game began with */ char nw_ind[20]; long long nw_cap;      /* search boxes and limits; the money's name now and from the next game; the company being started */
    char askv[48], askback[24]; int tsym, swf[5], swwait[DSR_MAX]; long long fd[DSR_NFUT][3];      /* dsr_trade.h: the question on screen and the window before it, the stock a company trades + 1, the choices on the swap form, months before a swap starts, futures for the three quarters after this one */
    int su_mode, custom; long long cw[CU_NF];      /* custom mode (dsr_custom.h, never deleted): the next new game's choice, this game's, and its weights */
    int sweep, set[DSR_NSET];      /* the Settings switches, kept across New Game like the look */
    int bid_co, bid_by, bid_prem, bid_vote, bids; long long bid_due, bid_next;      /* a takeover bid for a company you control: target+1 (0 = none), bidder, premium, your vote (1 yes, 2 no), day of the vote */
    /* world news and tax policy: ev_ok = events.pdl read and not switched off; ev_on = this game's ledger carries EVENTS|1 */
    DsrEv ev[DSR_NEV]; int n_ev, ev_ok, ev_no, ev_on, ev_gap, ev_chance, ev_max, ev_left[DSR_NEV], ev_new, ev_over; long long ev_last, tax_at, cg_add;
    int rnd; long long seed0; int dem_no, dem_on, n_dem; char dem_ind[DSR_NIND][20]; long long dem[DSR_NIND], cap[DSR_NIND];      /* industry demand and capacity; dem_on = the ledger carries DEMAND|1 */
    int tp_debt, tp_deficit, tp_cdebt, tp_corp, tp_cg, tp_corpmax, tp_cgmax, tp_years;
    char indg[20];      /* the industry group picked on the desk; "" = the picked company's own */
    long long eh[DSR_NE][DSR_HIST]; int ne;      /* the figures on the desk, one value a month, for their charts */
    long long hg[DSR_MAX][DSR_NFUT], hrest[DSR_MAX], hdue[DSR_MAX], hpl[DSR_MAX]; int hauto;      /* company hedges: lots per good (+ long), cents not yet in book, cash owed on a loss, result this quarter; hauto: others hedge (a HEDGE| row) */
    /* kept for the reports only, nothing in the game reads them: average contract prices, what a company's stock in others cost it, the profit projected for this quarter and for the last one */
    long long fub[DSR_NFUT], ixb, hgb[DSR_MAX][DSR_NFUT], obas[DSR_MAX][DSR_MAX], est[DSR_MAX], estwas[DSR_MAX];
    /* dsr_more.h: headlines alone (newest first, wyou = about you); quiet, own_row, you_row, said, lastwas = working marks of the row being read */
    char wire[DSR_NWIRE][128], lastwas[128]; unsigned char wyou[DSR_NWIRE]; int n_wire, quiet, own_row, you_row, said;
    int hum, seat, guest, hold, onwas, bid_seat, ad_seat, eshift, su_hum, iced; long long called; char pname[DSR_SEATS][24], su_name[DSR_SEATS][24]; struct DsrSeat *seats;      /* people at the desk, who sits there, the notice of a new turn, and the choice for the next game (dsr_seats.h) */
    int iq_seen, hasprev, played, qdel[2], ixf; long long ixhi;      /* assessment read; a company was picked before this one; anything done since New; the last two taken off the quotes list; index splits */
    /* running companies (dsr_corp.h): months of the last extra dividend, restructuring and dismissal, reserve added in a quarter, when a company became an 80% subsidiary, bonds sold for cash, suits running, and how bad your name is */
    int bco[DSR_NPC]; long long bco_at[DSR_NPC]; /* each computer player's own holding company and 1, and the month it was founded (rule 13) */
    int bkarma[DSR_NPC]; /* each computer player's bad karma (rule 12, dsr_dirt.h) */
    int rum_pend;      /* the company of your last rumor and 1, until the month ends (dsr_dirt.h) */
    int karma, bond_new[DSR_MAX]; long long bond_due[DSR_MAX]; int er_n; char er_ind[DSR_NIND][20]; long long er_iv[DSR_NIND]; long long xdiv_at[DSR_MAX], rs_at[DSR_MAX], fire_at[DSR_MAX], fire_due[DSR_MAX], rsv_q[DSR_MAX], rsv_sum[DSR_MAX], s80[DSR_MAX], bond_at[DSR_MAX], bond_spr[DSR_MAX]; short suit_till[DSR_MAX + 1][DSR_MAX];
} Dsr;
#include "dsr_seats.h"
static long long dsr_wealth_was, dsr_was[DSR_NA], dsr_bqwas[DSR_MAX];      /* this month's rates and figures before they changed, for the people who come after the one at the desk */

/* while a bid is pending the target's stock does not trade */
static int dsr_halted(const Dsr *d, int i) { return d->bid_co == i + 1; }
static int dsr_haltrow(const Dsr *d, const char *row);
static void dsr_bid_vote(Dsr *d);
static void dsr_bid_start(Dsr *d);
static void dsr_autosplit(Dsr *d);
static void dsr_wire(Dsr *d, const char *msg);
static void dsr_ixsplit(Dsr *d);
static void dsr_drawmonth(Dsr *d);
static void dsr_drawmove(Dsr *d, int a, int b);
static int dsr_qadd(const Dsr *d, int i);
static long long dsr_value(const DsrCo *c); static void dsr_corpreset(Dsr *d); static void dsr_corpmonth(Dsr *d); static void dsr_paycheck(Dsr *d); static int dsr_corphalt(const Dsr *d, const char *row); static long long dsr_bondnet(const Dsr *d, const DsrCo *c); static int dsr_divmax(const Dsr *d, const DsrCo *c); static int dsr_isholdco(const DsrCo *c);      /* dsr_corp.h */

static void dsr_trim(char *s) { size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = 0; }
static unsigned long long dsr_mix(unsigned long long x);
/* the price history behind the charts: one entry a month, with the month's highest and lowest price. A month opens at the last month's close. */
static void dsr_histroom(DsrCo *c) {
    if (c->nh < DSR_HIST) return;
    long long *h[] = { c->hp, c->hb, c->hh, c->hl };
    for (int k = 0; k < 4; k++) memmove(h[k], h[k] + 1, sizeof(h[k][0]) * (DSR_HIST - 1));
    c->nh--;
}
static void dsr_histadd(DsrCo *c) {
    long long was = c->nh > 0 ? c->hp[c->nh - 1] : c->price;
    c->hp[c->nh] = c->price; c->hb[c->nh] = c->book;
    c->hh[c->nh] = was > c->price ? was : c->price; c->hl[c->nh] = was < c->price ? was : c->price; c->nh++;
}
static int dsr_find(const Dsr *d, const char *tick) { for (int i = 0; i < d->n; i++) if (!strcmp(d->co[i].tick, tick)) return i; return -1; }
static long long dsr_cost(const Dsr *d, long long qty, long long cents) { return qty * cents + qty * cents * d->fee / 1000; }
static long long dsr_proceeds(const Dsr *d, long long qty, long long cents) { return qty * cents - qty * cents * d->fee / 1000; }
static int dsr_direct(const DsrCo *c, long long mine);
/* rule 13: the most stock of company j that one computer player has, in its own hands and in its holding company's */
static long long dsr_botgroup(const Dsr *d, int j) { long long top = 0; if (d->rules < 13) return 0;
    for (int b = 0; b < DSR_NPC; b++) if (d->bco[b] && d->bco[b] - 1 != j) { long long v = d->co[j].bot[b] + d->co[d->bco[b] - 1].own[j]; if (v > top) top = v; }
    return top; }
static int dsr_control(const Dsr *d, const DsrCo *c) {      /* your stock plus what companies you control hold */
    if (d->hum > 1) return dsr_controls(d, (int)(c - d->co), d->seat);
    long long mine = c->held; int j = (int)(c - d->co);
    for (int i = 0; i < d->n; i++) if (i != j && d->co[i].own[j] && dsr_direct(&d->co[i], d->co[i].held) && dsr_botgroup(d, i) < d->co[i].held) mine += d->co[i].own[j];
    return dsr_direct(c, mine) && dsr_botgroup(d, j) < mine; }
static int dsr_direct(const DsrCo *c, long long mine) { if (c->kind == 3 || c->shares <= 0 || mine * 100 < c->shares * 20) return 0;      /* the game help: 20% controls, unless another holds as much */
    for (int b = 0; b < (int)(sizeof(c->bot) / sizeof(c->bot[0])); b++) if (c->bot[b] >= mine) return 0;      /* against all you control, direct or through companies */
    return 1; }
/* what the Set buttons step through */
static int dsr_step(int now, const int *v, int n) { int k = 0; while (k < n && v[k] <= now) k++; return v[k < n ? k : 0]; }
static int dsr_cheap(const Dsr *d, const DsrCo *c) { return c->shares > 0 && c->price * 100 <= c->book * d->near; }
/* a sale's gain or loss: held more than a year is long term, else short term */
static void dsr_gain(Dsr *d, long long gain, long long since) { if (d->month - since > 12) d->lt += gain; else d->st += gain; }
/* the date a holding counts from: the first purchase in an old game, the average of every purchase by quantity since rule 3 */
static void dsr_since(const Dsr *d, long long *since, long long had, long long add) { if (!had) *since = d->month; else if (d->rules >= 3 && add > 0) *since = (long long)(((__int128)*since * had + (__int128)d->month * add + (had + add) / 2) / (had + add)); }
/* a times b over c; since rule 3 the product may pass 64 bits, which turned a loss on a very large position into a taxed gain */
static long long dsr_part(const Dsr *d, long long a, long long b, long long c) { return d->rules >= 3 ? (long long)((__int128)a * b / c) : a * b / c; }
static long long dsr_opts(const Dsr *d);
static long long dsr_bondval(const Dsr *d);
static long long dsr_goods(const Dsr *d) { long long v = 0; for (int k = 0; k < DSR_NA; k++) v += d->ah[k] * d->ap[k]; return v; }
static long long dsr_worth(const Dsr *d) { long long w = d->cash - d->debt + dsr_goods(d) + dsr_opts(d) + dsr_bondval(d); for (int i = 0; i < d->n; i++) w += d->co[i].held * d->co[i].price + d->co[i].adv; return w; }
static int dsr_whose(const Dsr *d, const DsrCo *c);
static int dsr_frozen(const Dsr *d) { if (!d->iced || d->lender != d->iced - 1) return 0; int w = dsr_whose(d, &d->co[d->lender]); return w >= 0 && w != d->seat; }      /* it ends when no rival controls the bank any more */
static const char *dsr_roomwhy(const Dsr *d) { return dsr_frozen(d) ? "Your bank froze your credit. Change banks to borrow." : "The bank will not lend more against your worth."; }
static long long dsr_room(const Dsr *d) { if (dsr_frozen(d)) return 0;      /* a rival who controls your bank froze your credit */
    long long r = dsr_worth(d) * d->limit / 100 - d->debt; return r > 0 ? r : 0; }

/* ---- options and futures (rules watched in the real game 2026-12-25; see the 16.game rules doc) ---- */
/* asked premium per share, in hundredths of a percent of the share price, by months to run. Read off one real quote
 * list at a strike equal to the price (1, 3, 6, 12 months); months between are filled in. */
static long long dsr_tv(long long price, long long months) {
    static const int bp[13] = {0, 208, 358, 488, 586, 690, 784, 880, 960, 1030, 1080, 1130, 1174};
    return months <= 0 ? 0 : price * bp[months > 12 ? 12 : months] / 10000;
}
/* the same up to two years, for the options that may now run so long; what a month past the twelfth adds is OURS */
static long long dsr_tvl(long long price, long long months) { return months <= 12 ? dsr_tv(price, months) : price * (1174 + 40 * ((months > 24 ? 24 : months) - 12)) / 10000; }
static long long dsr_intrinsic(const Dsr *d, int i) { long long v = d->opt[i].put ? d->opt[i].strike - d->co[d->opt[i].co].price : d->co[d->opt[i].co].price - d->opt[i].strike; return v > 0 ? v : 0; }
/* what an option fetches if sold back now: its intrinsic value plus the time still left, the further from the money the less */
static long long dsr_optval(const Dsr *d, int i) {
    long long p = d->co[d->opt[i].co].price, gap = p > d->opt[i].strike ? p - d->opt[i].strike : d->opt[i].strike - p, tv = dsr_tvl(p, d->opt[i].exp - d->month);
    tv = gap * 4 >= p ? 0 : dsr_part(d, tv, p - gap * 4, p ? p : 1);
    return (dsr_intrinsic(d, i) + tv) * d->opt[i].qty;
}
static void dsr_say(Dsr *d, const char *msg);
static void dsr_cocash(DsrCo *c, long long v);
static const char *dsr_rating(const DsrCo *c); static int c9bb(const DsrCo *c);      /* rated below BBB */
/* ---- options sold by companies (2026-12-27). From the reference help: any corporation may sell options; banks and insurers only calls on stock they own;
 * others need a BBB rating and uncovered options under a quarter of net worth, and must buy back past half. A company you control takes only covered calls
 * against stock the seller holds itself. You and your companies may not be short calls on more than all of a company's shares. No options under 5.00 or over
 * 1000.00. OURS: today's price is the strike, one contract is 1% of the shares, a tenth of the shares at most, and money settles in cash (no stock is called
 * away). The debt is counted in the company's net worth as it changes. */
static long long dsr_coval(const Dsr *d, int i) {
    long long p = d->co[d->copt[i].co].price, k = d->copt[i].strike, in = d->copt[i].put ? k - p : p - k, gap = p > k ? p - k : k - p, tv = dsr_tv(p, d->copt[i].exp - d->month);
    tv = gap * 4 >= p ? 0 : dsr_part(d, tv, p - gap * 4, p ? p : 1);
    return ((in > 0 ? in : 0) + tv) * d->copt[i].qty;
}
static long long dsr_ccalls(const Dsr *d, int a, int b) { long long q = 0; for (int i = 0; i < DSR_NCOPT; i++) if (d->copt[i].on && d->copt[i].qty > 0 && !d->copt[i].put && d->copt[i].by == a && d->copt[i].co == b) q += d->copt[i].qty; return q; }
/* what the options it has not covered would cost to buy back */
static long long dsr_cnaked(const Dsr *d, int a) {
    long long left[DSR_MAX], v = 0; for (int i = 0; i < d->n; i++) left[i] = d->co[a].own[i];
    for (int i = 0; i < DSR_NCOPT; i++) { if (!d->copt[i].on || d->copt[i].by != a || d->copt[i].qty <= 0) continue;
        long long val = dsr_coval(d, i), q = d->copt[i].qty, cov = 0; int b = d->copt[i].co;
        if (!d->copt[i].put) { cov = left[b] < q ? left[b] : q; left[b] -= cov; }
        v += val * (q - cov) / q; }
    return v;
}
static const char *dsr_cwritewhyq(const Dsr *d, int a, int b, int put, int m, long long pr, long long q) {
    if (a < 0) return "Select a company you control first, then the one to write on.";
    const DsrCo *A = &d->co[a], *B = &d->co[b]; long long have = 0, mine = 0; int free_ = 0; if (q < 1 || q > 1000000000LL) return "Type a whole number, 1 or more.";
    if (m < 1 || m > 12 || !A->shares || !B->shares || pr <= 0) return "No options are offered.";
    if (B->price < 500 || B->price > 100000) return "Options are not written on stock under 5.00 or over 1000.00.";
    for (int i = 0; i < DSR_NCOPT; i++) { if (!d->copt[i].on) free_ = 1; else if (d->copt[i].co == b && d->copt[i].qty > 0) { if (d->copt[i].by == a && d->copt[i].put == put) have += d->copt[i].qty; if (!d->copt[i].put) mine += d->copt[i].qty; } }
    for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on && d->opt[i].co == b && !d->opt[i].put && d->opt[i].qty < 0) mine -= d->opt[i].qty;
    if (have + q > B->shares / 10) return "Options are limited to a tenth of the shares.";
    if (!free_) return "Companies already have too many options open.";
    if (!put && mine + q > B->shares) return "You and your companies cannot be short calls on more than all its shares.";
    int covered = !put && A->own[b] >= dsr_ccalls(d, a, b) + q;
    if (covered) return 0;
    if (A->kind) return "Banks and insurers may only sell calls on stock they own.";
    if (!put && dsr_control(d, B)) return "You control it: only calls against stock the seller owns itself.";
    if (c9bb(A)) return "It needs a BBB credit rating to sell uncovered options.";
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
static void ct_tax(Dsr *d, int a, long long g);
static void dsr_cclose(Dsr *d, int i, long long val) { dsr_cmark(d, i, val); dsr_cocash(&d->co[d->copt[i].by], -val); d->copt[i].on = 0; if (d->copt[i].qty < 0) ct_tax(d, d->copt[i].by, -val - d->copt[i].cost); }
/* the oldest option company a sold on b, or -1 */
static int dsr_coldest(const Dsr *d, int a, int b) { int n = -1; for (int i = 0; i < DSR_NCOPT; i++) if (d->copt[i].on && d->copt[i].qty > 0 && d->copt[i].by == a && (b < 0 || d->copt[i].co == b) && (n < 0 || d->copt[i].exp < d->copt[n].exp)) n = i; return n; }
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
            if (v < 0) snprintf(msg, sizeof(msg), "%s is paid %lld.%02lld on its option on %s.", A->tick, -v / 100, -v % 100, B->tick);
            else if (d->copt[i].qty < 0) snprintf(msg, sizeof(msg), "The option %s held on %s expired worthless.", A->tick, B->tick);
            else if (v) snprintf(msg, sizeof(msg), "%s pays %lld.%02lld on the option it sold on %s.", A->tick, v / 100, v % 100, B->tick);
            else snprintf(msg, sizeof(msg), "The option %s sold on %s expired worthless.", A->tick, B->tick);
            dsr_say(d, msg); continue; }
        dsr_cmark(d, i, dsr_coval(d, i));
    }
    for (int a = 0; a < d->n; a++) for (int i = dsr_coldest(d, a, -1), k = 0; i >= 0 && k < DSR_NCOPT && dsr_cnaked(d, a) * 2 > d->co[a].book * d->co[a].shares; i = dsr_coldest(d, a, -1), k++) {
        dsr_cclose(d, i, dsr_coval(d, i)); snprintf(msg, sizeof(msg), "%s buys back options: uncovered ones passed half its net worth.", d->co[a].tick); dsr_say(d, msg); }
}
/* a bond's price in percent of par: what its coupon is worth at today's loan rate (rate is in hundredths of a percent) */
static int bo_on(const Dsr *d, int i); static long long bo_px(const Dsr *d, int i); static void bo_open(Dsr *d); static void bo_month(Dsr *d);
static long long dsr_bondpx(const Dsr *d, const DsrCo *c) { if (bo_on(d, (int)(c - d->co))) return bo_px(d, (int)(c - d->co)); if (d->bond_new[c - d->co]) { long long y = d->rate + d->bond_spr[c - d->co], q = y > 0 ? c->coupon * 100 / y : 100; return q < 60 ? 60 : q > 120 ? 120 : q; }      /* sold at par, so priced against its own first yield */
    long long p = d->rate > 0 ? c->coupon * 100 / d->rate : 100; return p < 60 ? 60 : p > 120 ? 120 : p; }
static long long dsr_bondval(const Dsr *d) { long long v = 0; for (int i = 0; i < d->n; i++) v += d->co[i].mybonds * dsr_bondpx(d, &d->co[i]) / 100; return v; }
/* the offered block of business assets this month: a tenth of one company's book, sold at 95 percent */
static int dsr_seller(const Dsr *d) { for (int k = 0; k < d->n; k++) { int i = (int)((d->month + k) % d->n); if (d->co[i].shares > 0 && !dsr_people(d, &d->co[i])) return i; } return -1; }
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
            long long basis = dsr_part(d, c->paid, n, c->held); dsr_gain(d, v + prem - basis, c->since); c->paid -= basis; c->held -= n; d->cash += v; if (!dsr_control(d, c)) c->ceo = 0;
            snprintf(d->last, sizeof(d->last), "Your call is exercised: %lld %s called away.", n, c->tick);
        } else {
            if (c->shorted || c->held + dsr_botheld(c) + n >= c->shares || v > d->cash + dsr_room(d)) return 0;
            dsr_cash(d, -v); dsr_since(d, &c->since, c->held, n); c->held += n; c->paid += v - prem;
            snprintf(d->last, sizeof(d->last), "Your put is exercised: you must buy %lld %s.", n, c->tick);
        }
        d->opt[i].on = 0; return 1;
    }
    if (!d->opt[i].put) {

        if (c->shorted || c->held + dsr_botheld(c) + q >= c->shares || k > d->cash + dsr_room(d)) return 0;
        dsr_cash(d, -k); dsr_since(d, &c->since, c->held, q); c->held += q; c->paid += k + d->opt[i].cost;
        snprintf(d->last, sizeof(d->last), "You exercise your call and buy %lld %s.", q, c->tick);
    } else {
        if (c->held < q) return 0;
        long long basis = dsr_part(d, c->paid, q, c->held); dsr_gain(d, k - d->opt[i].cost - basis, c->since); c->paid -= basis; c->held -= q; d->cash += k; if (!dsr_control(d, c)) c->ceo = 0;
        snprintf(d->last, sizeof(d->last), "You exercise your put and sell %lld %s.", q, c->tick);
    }
    d->opt[i].on = 0; return 1;
}
static void dsr_esocheck(Dsr *d);
static void dsr_expire(Dsr *d) {
    if (!d->guest) dsr_coptions(d);
    dsr_esocheck(d);
    for (int i = 0; i < DSR_NOPT; i++) {
        if (!d->opt[i].on || d->month < d->opt[i].exp || (d->month == d->opt[i].exp && d->day < 14)) continue;
        if (dsr_exercise(d, i)) continue;
        long long pay = dsr_intrinsic(d, i) * d->opt[i].qty; dsr_cash(d, pay);      /* a short one in the money costs you */ dsr_gain(d, pay - d->opt[i].cost, d->month); d->opt[i].on = 0;
        snprintf(d->last, sizeof(d->last), pay ? "Option on %s settled in the money." : "Option on %s expired worthless.", d->co[d->opt[i].co].tick);
        if (d->n_news < 6) d->n_news++; memmove(d->news[1], d->news[0], sizeof(d->news[0]) * 5); memcpy(d->news[0], d->last, sizeof(d->news[0])); dsr_wire(d, d->last);
    }
}
/* one contract is ten desk lots (the real contract sizes are scaled down to the desk's money); margin 5% of it */
#define DSR_IXMUL 5      /* ours: a stock index contract is worth 5 times the index */
static long long dsr_econ(const Dsr *d, int k);
/* stock index futures are settled in cash like the commodity ones */
static void dsr_ixmark(Dsr *d) {
    long long now = dsr_econ(d, 0), g = d->ixn * DSR_IXMUL * (now - d->ixp); d->ixp = now; if (!d->ixn) return;
    d->cash += g; d->lt += g * 60 / 100; d->st += g - g * 60 / 100;
    if (d->cash < 0) { d->debt -= d->cash; d->cash = 0; }
}
static long long dsr_contract(int k) { return dsr_kind[k].lot * 10; }
/* margin already tied up: every open contract holds its 5%, so one pile of cash cannot back any number of them */
static long long dsr_fumargin(const Dsr *d) { long long m = 0; for (int k = 0; k < DSR_NFUT; k++) m += llabs(d->fu[k]) * dsr_contract(k) * d->ap[k] / 20; return m + llabs(d->ixn) * DSR_IXMUL * d->ixp / 20; }
/* futures are marked to the market every time prices move; short of cash, the bank lends (a margin call) */
static void dsr_restmark(Dsr *d, int a, int b); static void dsr_restchart(Dsr *d, int add, int b);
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
/* ---- world news ----
 * Rare events from events.pdl, rolled from SEED and the month, so a ledger replays the same. They move no share price by themselves: they act on
 * the prime rate, the usual price of the commodities, what companies earn, bank loan books and the government's budget. All sizes are OURS. */
static void dsr_say(Dsr *d, const char *msg);
/* how strong event k is now, in thousandths: full for the first half of its life, then fading */
static long long dsr_evs(const Dsr *d, int k) { int left = d->ev_left[k], fade = d->ev[k].months - d->ev[k].months / 2; return left <= 0 ? 0 : left >= fade ? 1000 : left * 1000LL / (fade > 0 ? fade : 1); }
static long long dsr_evsum(const Dsr *d, int f) { long long v = 0; for (int k = 0; d->ev_on && k < d->n_ev; k++) v += d->ev[k].fx[f] * dsr_evs(d, k); return v / 1000; }
/* percent of the usual price commodity k (0..4) heads for */
static long long dsr_evprice(const Dsr *d, int k) {
    long long m = 100; for (int e = 0; d->ev_on && e < d->n_ev; e++) if (d->ev_left[e] > 0 && d->ev[e].fx[EF_OIL + k]) m = m * (100 + (d->ev[e].fx[EF_OIL + k] - 100) * dsr_evs(d, e) / 1000) / 100;
    return dsr_clamp(m, 40, 300); }
/* what running events add to a company's monthly earnings, in thousandths of book */
static long long dsr_evgrow(const Dsr *d, const DsrCo *c) {
    long long v = dsr_evsum(d, EF_GROWTH) * 1000;
    for (int k = 0; d->ev_on && k < d->n_ev; k++) for (int j = 0; j < d->ev[k].n_ind; j++) if (!strcmp(c->ind, d->ev[k].ind[j])) v += d->ev[k].ind_pm[j] * dsr_evs(d, k);
    return dsr_clamp(v / 1000, -12, 12); }
/* banks write off part of their mortgage loans: all of the share on subprime, a quarter of it on prime (insurers are too thin to take it) */
static void dsr_evloans(Dsr *d, int pct) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (c->kind != 1 || !c->shares) continue;
        long long sub = c->loan[3] * pct / 100, prime = c->loan[2] * pct / 400, lost = sub + prime, most = c->book * c->shares * 2 / 5;      /* never more than 40% of net worth */
        if (lost <= 0) continue;
        if (lost > most) { sub = sub * most / lost; prime = most - sub; lost = most; }
        c->loan[3] -= sub; c->loan[2] -= prime; c->book -= lost / c->shares; if (c->book < 1) c->book = 1; }
}
/* the start of a month: running events age, and now and then a new one begins */
static void dsr_events(Dsr *d) {
    d->ev_new = d->ev_over = 0; if (!d->ev_on) return;
    int running = 0, total = 0;
    for (int k = 0; k < d->n_ev; k++) { if (d->ev_left[k] > 0 && !--d->ev_left[k]) d->ev_over = k + 1; running += d->ev_left[k] > 0; }
    if (d->month - d->ev_last < d->ev_gap || running >= d->ev_max) return;
    unsigned long long r = dsr_mix((unsigned long long)d->seed * 2654435761ULL + (unsigned long long)d->month * 40503ULL);
    if ((long long)(r % 1000) >= d->ev_chance) return;
    for (int k = 0; k < d->n_ev; k++) if (!d->ev_left[k] && k + 1 != d->ev_over) total += d->ev[k].weight;
    if (total <= 0) return;
    long long at = (long long)((r >> 20) % (unsigned long long)total); int k = 0;
    for (; k < d->n_ev; k++) { if (d->ev_left[k] || k + 1 == d->ev_over) continue; if (at < d->ev[k].weight) break; at -= d->ev[k].weight; }
    if (k >= d->n_ev) return;
    d->ev_left[k] = d->ev[k].months; d->ev_last = d->month; d->ev_new = k + 1;
    if (d->ev[k].fx[EF_RATE]) d->rate = dsr_clamp(d->rate + d->ev[k].fx[EF_RATE], 325, 1500);
    d->gdebt = dsr_clamp(d->gdebt + d->ev[k].fx[EF_DEBT], 0, 30000);
    if (d->ev[k].fx[EF_LOANS] > 0) dsr_evloans(d, d->ev[k].fx[EF_LOANS]);
}
/* said at the end of the month, so the headline is near the top of the news */
static void dsr_evnews(Dsr *d) {
    char msg[128];
    if (d->ev_over) { snprintf(msg, sizeof(msg), "WORLD NEWS: %s", d->ev[d->ev_over - 1].end); dsr_say(d, msg); }
    if (d->ev_new) { snprintf(msg, sizeof(msg), "WORLD NEWS: %s", d->ev[d->ev_new - 1].head); dsr_say(d, msg); }
    d->ev_new = d->ev_over = 0;
}
/* Tax policy, once a year, only in a game with events: a deficit while debt is high raises the corporate and capital gains rates; a surplus
 * with debt low again takes the rises back. The government waits some years between changes. Thresholds and steps are OURS (events.pdl). */
static void dsr_taxpolicy(Dsr *d, long long net) {
    if (d->gdp <= 0 || (d->tax_at && d->month - d->tax_at < d->tp_years * 12LL)) return;
    long long tax = d->tax, cg = d->cg_add; char msg[128];
    if (d->gdebt > d->tp_debt && -net * 10000 > (long long)d->tp_deficit * d->gdp) { tax += d->tp_corp; cg += d->tp_cg; if (tax > d->tp_corpmax) tax = d->tp_corpmax > d->tax ? d->tp_corpmax : d->tax; if (cg > d->tp_cgmax) cg = d->tp_cgmax; }
    else if (d->gdebt < d->tp_cdebt && net > 0) { tax -= d->tp_corp; cg -= d->tp_cg; if (tax < d->tax0) tax = d->tax0 < d->tax ? d->tax0 : d->tax; if (cg < 0) cg = 0; }
    if (tax == d->tax && cg == d->cg_add) return;
    int up = tax > d->tax || cg > d->cg_add; d->tax = tax; d->cg_add = cg; d->tax_at = d->month;
    snprintf(msg, sizeof(msg), "%s tax: companies %lld%%, capital gains +%lld points.", up ? "Budget gap raises" : "Surplus cuts", d->tax, d->cg_add); dsr_say(d, msg);
}
static long long dsr_cpi(const Dsr *d) { long long v = 0; for (int k = 0; k < DSR_NFUT; k++) v += d->ap[k] * 1000 / dsr_kind[k].base; return v; }
static long long dsr_books(const Dsr *d) { long long v = 0; for (int i = 0; i < d->n; i++) v += d->co[i].book; return v; }
/* rule 3: growth is that of whole companies open at both meetings, so a split, a startup or a closing is not a boom or a slump */
static long long dsr_growth3(const Dsr *d) {
    long long now = 0, was = 0; for (int i = 0; i < d->n; i++) if (d->co[i].shares && d->co[i].bookq > 0 && (d->rules < 7 || !d->co[i].kind)) { now += d->co[i].book * d->co[i].shares; was += d->co[i].bookq; }
    return was <= 0 ? 0 : was > 1000000000000LL ? (now - was) / (was / 40000) : (now - was) * 40000 / was; }
/* rate = 2 + inflation + half of (inflation - 2) + half of (growth - 3); the prime rate is 3.25 above it */
static void dsr_fed(Dsr *d) {
    long long cpi = dsr_cpi(d), bk = dsr_books(d);
    if (d->cpi_was > 0 && d->book_was > 0) {
        d->infl = dsr_clamp((cpi - d->cpi_was) * (d->rules >= 4 ? 5000 : 40000) / d->cpi_was + (d->rules >= 4 ? 250 : 0), -200, 1000);      /* rule 4: goods swing far more than what people pay for everything */ d->growth = dsr_clamp(d->rules >= 6 ? dsr_growth3(d) - 650 /* companies keep more than the economy grows; seen: the middle month between 1.3 and 4.5% */ : d->rules >= 3 ? dsr_growth3(d) : (bk - d->book_was) * 40000 / d->book_was, -500, 1000);
        long long want = dsr_clamp(200 + d->infl + (d->infl - 200) / 2 + (d->growth - 300) / 2 + 325 + dsr_evsum(d, EF_RATE), 325, 1500), was = d->rate;
        d->rate += dsr_clamp(want - d->rate, -25, 25);
        if (d->rate != was) snprintf(d->last, sizeof(d->last), "The central bank %s the prime rate to %lld.%02lld%%.", d->rate > was ? "raises" : "cuts", d->rate / 100, d->rate % 100);
    }
    d->cpi_was = cpi; d->book_was = bk;
    for (int i = 0; i < d->n; i++) d->co[i].bookq = d->co[i].book * d->co[i].shares;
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
    int cgp[4]; for (int k = 0; k < 4; k++) cgp[k] = d->cg_pct[k] ? d->cg_pct[k] + (int)d->cg_add : 0;      /* a raised capital gains rate; the 0% step stays */
    long long tax = dsr_bracket(0, ord, d->ord_upto, d->ord_pct, d->n_ord) + dsr_bracket(ord, ord + pref, d->cg_upto, cgp, d->n_cg);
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
    long long held = 0; for (int i = 0; i < d->n; i++) if (d->co[i].held > 0 && !d->co[i].land) held += d->co[i].held * d->co[i].price;
    dsr_captax(d, held * d->shtax_pct / 400, "Corporate Shares Tax");
}
/* What an industry sells or buys (OURS): 'M' sells gold and silver, 'F' buys wheat and corn, 'B' burns crude oil, 'O' sells crude oil, 0 none of the goods */
static char dsr_indgood(const char *ind) { return !strcmp(ind, "Mining") ? 'M' : !strcmp(ind, "Food") ? 'F' : !strcmp(ind, "Shipping") || !strcmp(ind, "Utilities") || !strcmp(ind, "Airlines") ? 'B' : !strcmp(ind, "Oil and Gas") ? 'O' : 0; }
static int dsr_hasind(const Dsr *d, const char *ind) { for (int i = 0; i < d->n; i++) if (d->co[i].shares && !d->co[i].kind && !strcmp(d->co[i].ind, ind)) return 1; return 0; }
/* The oil windfall tax follows the price of crude, as the game help says: none at 80 a barrel or below, the full rate at 200. The full rate of 10% and
   whole points only are OURS. Only a game with oil companies has it, so older saved games replay as they were. */
static void dsr_oiltax(Dsr *d) {
    if (d->level != 4 || !dsr_hasind(d, "Oil and Gas")) return;
    long long p = d->ap[0], now = p <= 8000 ? 0 : p >= 20000 ? 10 : (p - 8000) * 10 / 12000, was = d->oil_pct; char msg[128]; if (now == was) return; d->oil_pct = now;
    if (!was) snprintf(msg, sizeof msg, "Government imposes a %lld%% windfall profits tax on oil companies.", now); else if (!now) snprintf(msg, sizeof msg, "Oil windfall profits tax repealed as crude sinks.");
    else snprintf(msg, sizeof msg, now > was ? "Government increases the oil windfall profits tax to %lld%%." : "Oil windfall profits tax lowered to %lld%% as crude eases.", now);
    dsr_say(d, msg);
}
/* The company taxes on capital. Rates are one watched game's, but for the oil one (OURS); paid quarterly. A bill under 100.00 is forgiven:
   the reference forgives under 10 M, and the desk's companies are about a millionth that size (the figure is OURS). */
static void dsr_cotax(Dsr *d) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->shares || c->kind) continue;
        long long capital = c->book * c->shares, carbon = 0, holding = 0, oil = dsr_indgood(c->ind) == 'O' ? capital * d->oil_pct / 400 : 0, care = !strcmp(c->ind, "Drugs") ? capital * d->care_pct / 400 : 0;
        if ((dsr_indgood(c->ind) && dsr_indgood(c->ind) != 'F') || !strcmp(c->ind, "Automobiles") || !strcmp(c->ind, "Chemicals")) if (strcmp(dsr_land[c->land], "China") && strcmp(dsr_land[c->land], "India")) carbon = capital * d->carbon_pct / 400;
        if (d->hold_pct && dsr_tophold(d, c) * 4 > c->shares) {      /* over a quarter yours directly, under a fifth of its capital in its own business */
            long long idle = c->cash; for (int j = 0; j < d->n; j++) idle += c->own[j] * d->co[j].price;
            if ((capital - idle) * 5 < capital) holding = capital * d->hold_pct / 400; }
        long long tax = (carbon >= 10000 ? carbon : 0) + (holding >= 10000 ? holding : 0) + (oil >= 10000 ? oil : 0) + (care >= 10000 ? care : 0); if (!tax) continue;
        c->book -= tax / c->shares; if (c->book < 1) c->book = 1;
        c->cash -= tax < c->cash ? tax : c->cash;
        if (c->held) { char msg[128]; snprintf(msg, sizeof(msg), "%s pays %lld.%02lld in taxes on capital.", c->tick, tax / 100, tax % 100); dsr_say(d, msg); } }
}
/* once a year
: you pay income tax, then the government holds, raises its corporate rate or cuts spending */
static void dsr_taxyear(Dsr *d) {
    long long due = dsr_incometax(d), owe = due - d->prepaid; d->paid_tax = due; d->prepaid = 0;      /* settle against the quarterly payments */
    if (owe > d->cash) { d->debt += owe - d->cash; d->cash = 0; } else d->cash -= owe;      /* a negative amount is your refund */
    if (due || owe) { char msg[128]; long long a = owe < 0 ? -owe : owe; snprintf(msg, sizeof(msg), "Year-end income tax %s of %lld.%02lld.", owe < 0 ? "refund" : "payment", a / 100, a % 100); dsr_say(d, msg); }
    if (!d->gov[0]) return;
    int capital_taxes = d->level == 4;      /* the reference imposes new taxes on capital at its hardest level only (its help) */
    long long over = dsr_worth(d) - 100000000000LL; if (over > 0) dsr_captax(d, over * (d->guest ? dsr_wealth_was : d->wealth_pct) / 100, "Wealth Tax");      /* net worth past 1 billion */
    if (d->guest) return;      /* the government's own part is done once */
    if (capital_taxes && d->gdebt > 4000 && d->wealth_pct == 2) { d->wealth_pct = 3; dsr_say(d, "Government increases the Wealth Tax rate to 3%."); }
    else if (capital_taxes && d->gdebt > 3000 && !d->wealth_pct) { d->wealth_pct = 2; dsr_say(d, "Government imposes a 2% Wealth Tax on billionaires."); }
    else if (capital_taxes && d->gdebt > 3500 && !d->shtax_pct) { d->shtax_pct = 2; dsr_say(d, "Government imposes a 2% Corporate Shares Tax."); }
    else if (capital_taxes && d->gdebt > 3250 && !d->carbon_pct) { d->carbon_pct = 5; dsr_say(d, "Government imposes a 5% Carbon Tax."); }
    else if (capital_taxes && d->gdebt > 3400 && !d->care_pct && dsr_hasind(d, "Drugs")) { d->care_pct = 5; dsr_say(d, "5% tax on health care industries enacted."); }      /* when: OURS */
    else if (capital_taxes && d->gdebt > 3750 && !d->hold_pct) { d->hold_pct = 4; dsr_say(d, "Government imposes a 4% Personal Holding Company Tax."); }
    d->rev = d->tax0 ? d->rev0 * d->tax / d->tax0 : d->rev0;
    d->rev = d->rev * (1000 + d->cg_add * 5) / 1000 * (100 + dsr_evsum(d, EF_REV)) / 100;      /* each capital gains point adds 0.5% of revenue (OURS) */
    long long net = d->rev - d->spend * (100 + dsr_evsum(d, EF_SPEND)) / 100;
    if (d->gdp > 0) d->gdebt = dsr_clamp(d->gdebt - net * 10000 / d->gdp, 0, 30000);
    if (d->gdp > 0 && net * 100 < -2 * d->gdp) { if (d->gdebt > 5000) d->spend = d->spend * 95 / 100; else if (!d->ev_on) d->tax++; }
    if (d->ev_on) dsr_taxpolicy(d, net);
}
/* a company pays the corporate rate on what it earns; a loss pays nothing */
static long long dsr_after_tax(const Dsr *d, long long earned) { return d->gov[0] && earned > 0 ? earned - earned * d->tax / 100 : earned; }

static void dsr_saleday(Dsr *d);
static void dsr_quarter(Dsr *d);
static void dsr_ceolost(Dsr *d);
static void dsr_note(Dsr *d);
static void dsr_hmark(Dsr *d, const long long *was);
static void dsr_hquarter(Dsr *d);
static void dsr_goods_move(Dsr *d, unsigned long long salt, long long span, int pull) {
    long long was[DSR_NA]; memcpy(was, d->ap, sizeof(was)); memcpy(dsr_was, was, sizeof(was));
    for (int k = 0; k < DSR_NA; k++) {
        unsigned long long r = dsr_mix((unsigned long long)d->seed * 31ULL + salt * 101ULL + (unsigned long long)k);
        long long s = dsr_kind[k].coupon ? span / 4 + 1 : span, n = (long long)(r % (unsigned long long)(2 * s + 1)) - s;
        long long to = dsr_kind[k].base; int by = 50;
        if (d->w.on && k < DSR_NFUT) { to = to * d->w.g[k].fair / 1000; by = pull; n /= 3; }      /* the world's stocks set where the price heads */
        if (k < DSR_NFUT && dsr_evprice(d, k) != 100) { to = to * dsr_evprice(d, k) / 100; by = pull == 4 ? 6 : 180; }      /* world news moves the usual price */
        if (d->rules >= 4 && k < DSR_NFUT) { by = pull == 4 ? 12 : 400; n = (long long)(r % (unsigned long long)(2 * (pull == 4 ? 170 : span) + 1)) - (pull == 4 ? 170 : span); }      /* seen: 10 to 13% a month, most of a deviation gone in a year (dsr_prices.h) */
        d->ap[k] += (to - d->ap[k]) / by + d->ap[k] * n / 1000; if (d->ap[k] < 1) d->ap[k] = 1;
    }
    dsr_govbonds(d);
    dsr_mark(d, was); dsr_others(d, dsr_restmark, 0, 0);
    dsr_hmark(d, was);
}

static void dsr_books_open(DsrCo *c);      /* a bank or insurer starts with its loans and deposits */
static void dsr_lend_open(Dsr *d);
/* a new game with the first n companies (0 or too many = all of them). */
static DsrCo dsr_orig[DSR_MAX];      /* the companies as their files have them: a startup can take an unused one's place */
#define DSR_NOEST (-(1LL << 60))      /* no projection was made */
/* before a NEW row: a game under rule 3 finds nothing of the game before it in the same ledger, in no company's place, open window or rumor count */
static void dsr_clean(Dsr *d, const char *row) {
    int rule = 0; d->rules = 0; if (sscanf(row, "NEW|%*d|%d", &rule) != 1 || rule < 3) return;
    memcpy(d->co, dsr_orig, sizeof(d->co)); d->rumors = 0; d->prev = 0;
    static const char *const own[] = {"broke", "margin", "bid", "newcap", "newname", "newland", "newdone"};      /* the old game opened these; a window you opened stays */
    for (int k = 0; k < (int)(sizeof(own) / sizeof(own[0])); k++) if (!strcmp(d->report, own[k])) d->report[0] = 0;
    if (d->report[0] == 'k') d->report[0] = 0;      /* a question about a company of the last game (dsr_corpmenus.h) */
}
static void dsr_reset(Dsr *d, long long n) {
    d->mkmood = 0;
    d->iced = 0; d->called = 0; d->hum = 1; d->seat = d->guest = d->hold = d->bid_seat = d->ad_seat = 0; memset(d->pname, 0, sizeof d->pname);
    d->ne = 0;
    memset(d->fub, 0, sizeof(d->fub)); d->ixb = 0; memset(d->hgb, 0, sizeof(d->hgb)); memset(d->obas, 0, sizeof(d->obas)); for (int i = 0; i < DSR_MAX; i++) d->est[i] = d->estwas[i] = DSR_NOEST;
    d->n = n > 0 && n < d->all ? (int)n : d->all; memset(d->pmh, 0, sizeof(d->pmh)); memset(&d->w, 0, sizeof(d->w));
    d->named = d->base > 0 && d->base < d->all && d->n <= d->base ? d->base : d->n <= DSR_SET2 && DSR_SET2 < d->all ? DSR_SET2 : d->all;      /* startups are named from here on */
    for (int i = 0; i < d->all; i++) if (!strcmp(d->co[i].ind, "New venture")) d->co[i] = dsr_orig[i];
    for (int i = 0; i < d->all; i++) { DsrCo *c = &d->co[i]; if (!c->tick0[0]) { memcpy(c->tick0, c->tick, sizeof c->tick); memcpy(c->name0, c->name, sizeof c->name); } else { memcpy(c->tick, c->tick0, sizeof c->tick); memcpy(c->name, c->name0, sizeof c->name); } c->bq = c->ofq = c->aof = 0; c->pilot = 0; }
    d->st = d->lt = d->qdiv = d->intr = d->wage = d->closs = 0; memset(d->gcost, 0, sizeof(d->gcost)); memset(d->gsince, 0, sizeof(d->gsince)); d->rate = d->rate0; d->tax = d->tax0; d->gcash = d->gcash0; d->rev = d->rev0; d->spend = d->spend0; d->gdebt = d->gdebt0; d->cpi_was = d->book_was = d->infl = d->growth = d->paid_tax = d->wealth_pct = d->shtax_pct = d->carbon_pct = d->hold_pct = d->oil_pct = d->care_pct = 0;
    d->dem_on = d->n_dem = 0; d->ev_on = d->ev_new = d->ev_over = 0; d->ev_last = d->tax_at = d->cg_add = 0; memset(d->ev_left, 0, sizeof(d->ev_left));
    memset(d->hg, 0, sizeof(d->hg)); memset(d->hrest, 0, sizeof(d->hrest)); memset(d->hdue, 0, sizeof(d->hdue)); memset(d->hpl, 0, sizeof(d->hpl)); d->hauto = 0;
    memset(d->opt, 0, sizeof(d->opt)); memset(d->copt, 0, sizeof(d->copt)); memset(d->eso, 0, sizeof(d->eso)); memset(d->fu, 0, sizeof(d->fu)); d->ixn = d->ixp = 0; d->ask = d->mcall = 0; d->begun = d->cash = d->start; d->nw_land = 0; d->started = d->st2 = d->st3 = -24; d->rum_at = 0; d->turns = 0; d->moves = 0; d->pending = 0; for (int b = 0; b < DSR_BOTS; b++) d->bcash[b] = d->start; d->day = 0; d->on = 0; for (int k = 0; k < DSR_NA; k++) { d->ap[k] = dsr_kind[k].base; d->ah[k] = 0; } d->debt = 0; d->month = 0; d->pick = 0; d->years = 0; d->level = 1; d->nbots = d->nbots0;
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; c->shorted = c->sbasis = c->smark = 0; memset(c->own, 0, sizeof(c->own)); c->corp = c->omark = 0; c->cash = c->cash0; c->sales = c->sales0; c->afee = 6; c->disq = 0; memcpy(c->adviser, c->adviser0, sizeof(c->adviser)); c->sued = -100; c->adv = 0; c->taxloss = c->taxloss0; c->kind = c->kind0; c->price_start = c->price0; c->book_start = c->book0; c->held = c->paid = c->since = c->bpaid = c->bsince = 0; c->watched = 0; c->ceosince = 0; c->ceo = c->div = c->prod = c->growth = 0; c->eff = 0; c->reserve = 0; c->shares = d->shares; c->born = -1000; c->bonds = c->coupon = c->mybonds = 0; c->swn = c->swfix = c->swk = c->swlong = c->swleft = 0; c->asset_month = -1; for (int b = 0; b < DSR_BOTS; b++) c->bot[b] = 0; c->offered = -12; c->price = c->last_price = c->price0; c->book = c->book0; c->nh = 1; c->hp[0] = c->hh[0] = c->hl[0] = c->price; c->hb[0] = c->book; }
    dsr_corpreset(d);
    d->bid_co = d->bid_by = d->bid_prem = d->bid_vote = 0; d->bid_due = d->bid_next = 0; d->out = 0; memset(d->flt, 0, sizeof(d->flt)); d->prepaid = 0; d->lender = -1; for (int i = 0; i < d->n; i++) { dsr_books_open(&d->co[i]); if (d->co[i].kind == 1 && d->lender < 0) d->lender = i; }
    dsr_lend_open(d);
    d->custom = 0; memset(d->cw, 0, sizeof d->cw);      /* every new game is classic until its CUSTOM row */
    d->tsym = 0; memset(d->swf, 0, sizeof(d->swf)); memset(d->fd, 0, sizeof(d->fd)); memset(d->swwait, 0, sizeof(d->swwait)); if (!strcmp(d->report, "okask")) d->report[0] = 0;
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
static long long or_sell(const Dsr *d, const DsrCo *c, long long q, int kind, long long *after);      /* dsr_orders.h */
static long long or_open(const Dsr *d, const DsrCo *c, long long q); static long long or_half(const DsrCo *c, long long bp, long long px); static long long or_bp(const DsrCo *c, long long q); static long long or_cost(const Dsr *d, long long q, long long px);
static void dsr_botco(Dsr *d, int b);      /* dsr_botco.h */
/* one press of a computer player: it sells a lot */
static void dsr_botsell(Dsr *d, int b, int i) { DsrCo *c = &d->co[i]; c->bot[b] -= d->lot; if (d->rules >= 10) { long long to, px = or_sell(d, c, d->lot, 1, &to); d->bcash[b] += d->lot * px; c->price = to; } else d->bcash[b] += dsr_proceeds(d, d->lot, c->price); }
/* and buys one */
static void dsr_botbuy(Dsr *d, int b, int best) {
    DsrCo *c = &d->co[best]; long long px = d->rules >= 10 ? or_open(d, c, d->lot) : c->price; c->bot[b] += d->lot; d->bcash[b] -= or_cost(d, d->lot, px); if (d->rules >= 10) c->price = or_half(c, or_bp(c, d->lot), px);
    if (d->set[SET_NOPOP]) return;      /* Suppress Popups: no small headlines */
    snprintf(d->last, sizeof(d->last), "bot-%d bought %lld %s.", b + 1, d->lot, c->tick);
    if (d->n_news < 6) d->n_news++; memmove(d->news[1], d->news[0], sizeof(d->news[0]) * 5); memcpy(d->news[0], d->last, sizeof(d->news[0])); dsr_wire(d, d->last);
}
static void cu_turn(Dsr *d, int b);      /* dsr_custom.h */
static void dsr_bots(Dsr *d) {
    for (int b = 0; b < d->nbots && b < DSR_BOTS; b++) {
        if (d->custom) { cu_turn(d, b); continue; }      /* custom mode chooses with brain_op; classic goes on below, unchanged */
        if (d->rules >= 13 && b < DSR_NPC) dsr_botco(d, b);
        for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!dsr_halted(d, i) && !(b < DSR_NPC && d->bco[b] == i + 1) && c->bot[b] >= d->lot && c->price * 100 > dsr_value(c) * (120 + 15 * b)) { dsr_botsell(d, b, i); break; } }
        int best = -1, taken[DSR_BOTS], nt = 0;      /* ours: each rival has its own taste (the next cheapest, and holds longer), so they are not copies */
        for (int k = 0; k <= b; k++) { best = -1;
            for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; int t = 0; while (t < nt && taken[t] != i) t++;
                if (t < nt || !c->shares || dsr_halted(d, i) || c->price > dsr_value(c) || c->held + dsr_botheld(c) + d->lot > c->shares || d->bcash[b] < or_cost(d, d->lot, d->rules >= 10 ? or_open(d, c, d->lot) : c->price)) continue;
                if (best < 0 || c->price * dsr_value(&d->co[best]) < d->co[best].price * dsr_value(c)) best = i; }
            if (best < 0 || k == b) break; taken[nt++] = best; }
        if (best < 0) continue;
        dsr_botbuy(d, b, best);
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
static long long dsr_value(const DsrCo *c) { return c->fair ? c->book * c->fair / 1000 : c->book; }      /* what it is worth: net worth, or from rule 6 on its earnings */
#include "dsr_grade.h"
#include "dsr_orders.h"
static long long dsr_credit(const DsrCo *c) { if (c->g9) return cr_grade(c) >= 10 ? 120 : cr_grade(c) == 9 ? 110 : cr_grade(c) == 8 ? 100 : cr_grade(c) == 7 ? 80 : cr_grade(c) * 10; long long p = c->book ? c->price * 100 / c->book : 0; return !c->fair ? p : p >= 180 ? 120 : p >= 130 ? 100 : p >= 90 ? 80 : p * 79 / 90; }
static const char *dsr_rating(const DsrCo *c) { if (c->g9) return cr_name[cr_grade(c)]; long long p = dsr_credit(c); return p >= 120 ? "AAA" : p >= 100 ? "A" : p >= 80 ? "BBB" : "BB"; }
static int c9bb(const DsrCo *c) { return c->g9 ? cr_grade(c) < 7 : !strcmp(dsr_rating(c), "BB"); }
static long long dsr_spread(const DsrCo *c) { if (c->g9) return cr_spr[cr_grade(c)]; long long p = dsr_credit(c); return p >= 120 ? 0 : p >= 100 ? 100 : p >= 80 ? 200 : 300; }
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
/* a company's own unused line of credit, by the rule the bank uses for you: the limit on its net worth, less its bank loan and its bonds. None for a fund,
 * or once its lender froze it. OURS. Drawn on by COBOR rows (dsr_more.h). */
static long long dsr_coroom(const Dsr *d, const DsrCo *c) { long long r = c->kind == 3 || c->frozen ? 0 : c->book * c->shares * d->limit / 100 - c->lent - c->bonds - c->drawn; return r > 0 ? r : 0; }
/* yearly interest on loan kind k, in hundredths of a percent */
static long long dsr_loanrate(const Dsr *d, int k) { return k == 0 ? d->rate : k == 1 ? d->rate + 400 : k == 2 ? dsr_longy(d) + 100 : d->rate + 500; }
/* a month of a bank's or insurer's profit before subprime busts; cost is underwriting, in hundredths of a percent (insurers) */
static long long dsr_finincome(const Dsr *d, const DsrCo *c, long long cost) {
    long long e = c->book * c->shares, y = 0;
    /* insurers charge more when rates fall, as they do in real life, or cheap money eats their net worth down to nothing (OURS; games begun with DEMAND|1) */
    if (c->kind == 2 && d->dem_on && dsr_longy(d) < 725) cost -= 725 - dsr_longy(d);
    if (c->kind == 2 && d->rules >= 7 && dsr_longy(d) > 725) cost += dsr_longy(d) - 725;      /* and compete the gain away when rates rise: the saves show no richer insurers then */
    if (c->kind == 1) {
        static const int loss[4] = {100, 300, 50, 500};
        for (int k = 0; k < 4; k++) y += c->loan[k] * (dsr_loanrate(d, k) - loss[k] * (d->growth < 0 ? 2 : 1)) / 10000;
        for (int i = 0; i < d->n; i++) if (d->co[i].lby >= 0 && &d->co[d->co[i].lby] == c) y += d->co[i].lent * dsr_spread(&d->co[i]) / (d->rules >= 9 ? 30000 : 10000);      /* rule 9: two thirds of what poor borrowers pay extra goes on the loans that fail (OURS) */

        long long spare = e + c->dep - dsr_loans(c);
        if (spare > 0) y += spare * dsr_shorty(d) / 10000;
        y -= c->dep * (dsr_shorty(d) - 150) / 10000 + dsr_interbank(c) * (d->rate - 300) / 10000 + dsr_loans(c) * 200 / 10000;
    } else {
        long long bonds = e + c->dep - c->loan[3];
        y = bonds * dsr_longy(d) / 10000 + c->loan[3] * (dsr_loanrate(d, 3) - 500) / 10000 - c->dep * cost / 10000;
    }
    y += e / 10000 * c->er;      /* rule 7: how well this one does its business (dsr_earn.h) */
    return y / 12;
}
/* one month of a bank's or insurer's profit, in cents for the whole company */
static long long dsr_finprofit(Dsr *d, DsrCo *c, unsigned long long r) {
    long long y = dsr_finincome(d, c, 700 + (long long)((r >> 8) % 801) - 400);      /* underwriting: 3 to 11 percent of reserves */
    if ((r >> 24) % 60 == 0 && c->loan[3] > 0) { long long bust = c->loan[3] / 5; c->loan[3] -= bust; y -= bust; snprintf(d->last, sizeof(d->last), "Subprime losses hit %s.", c->tick); }
    return y;
}

/* ---- database search (the reference game's General menu, from its help file) ----
 * Eight of its tests; ours have no forecasts, management or analyst ratings yet. Each button steps through these values, 0 = off.
 * Earnings are our own measure: the change in book value per share over the last year plus the dividend. */
static const int dsr_fltv[DSR_NFLT][6] = { {0,5,10,20,30}, {0,20,15,10,5}, {0,150,125,100,80}, {0,1,3,5,8}, {0,5000,10000,20000,50000}, {0,1,2,3}, {0,1,2,3}, {0,1}, {0,50000,20000,10000,5000}, {0,1,2,3}, {0,1,2,3,4,5}, {0,1}, {0,5,10,25,50}, {0,1} };
/* a test as the search screen has it: a check box (FCHK|k|1) and a limit (FLIM|k|v), as in the reference game. The older rows FILT|k step through the values above and keep their meaning */
static const int dsr_flimdef[DSR_NFLT] = {20, 10, 95, 5, 10000, 1, 1, 1, 100000, 1, 1, 1, 10, 1};
static int dsr_flimit(const Dsr *d, int k) { if (k == 6 && d->rules >= 9) return d->flim[k] > 0 && d->flim[k] < 10 ? (int)d->flim[k] : 6;      /* rule 9: 1 to 9 is C to AAA */
    return d->flim[k] > 0 ? (int)d->flim[k] : dsr_flimdef[k]; }
static int dsr_fv(const Dsr *d, int k) { if (k == 6 && d->rules >= 9 && !d->fon[k]) return dsr_fltv[k][d->flt[k]] ? 2 * dsr_fltv[k][d->flt[k]] + (dsr_fltv[k][d->flt[k]] == 1 ? 4 : dsr_fltv[k][d->flt[k]] == 2 ? 3 : 3) : 0; return d->fon[k] ? dsr_flimit(d, k) : dsr_fltv[k][d->flt[k]]; }
static int dsr_fltn(int k) { int n = 1; while (n < 6 && dsr_fltv[k][n]) n++; return n; }
/* An industry's supply and demand situation, read from the commodity prices it sells at or buys at. OURS: miners sell gold
   and silver; food companies buy wheat and corn; shippers, utilities and airlines burn oil; oil companies sell it. Other industries have no modelled goods.
   x is in thousandths: above 0 is better than usual for the industry. */
static int dsr_indx(const char *ind, const long long *pm, long long *x) {
    switch (dsr_indgood(ind)) { case 'M': *x = (pm[1] + pm[2]) / 2 - 1000; break; case 'F': *x = 1000 - (pm[3] + pm[4]) / 2; break; case 'B': *x = (1000 - pm[0]) / 2; break; case 'O': *x = (pm[0] - 1000) / 2; break; default: return 0; }
    return 1; }
/* ---- company hedging ----
 * The reference's companies whose costs or sales depend on oil, gold, silver, wheat or corn buy or sell futures, and one you control can be told to.
 * The industries and their goods are those of dsr_indx. Everything else here is OURS: a company trades in desk lots (a tenth of a contract, as the
 * companies are small); it needs 10 percent of the position in cash to open and 5 percent to keep it, or all is closed; a position is at most half its
 * net worth; the commission is the usual one; contracts end with the quarter. Gains and losses are paid into its cash and net worth as prices move, gains
 * taxed after past losses. A loss past its cash is owed and comes out of later cash, so nothing is forgiven. */
/* the goods an industry hedges and which way: -1 sells futures (it sells the good), +1 buys them (it uses it) */
static int dsr_hgoods(const DsrCo *c, int *k, int *way) {
    if (c->kind) return 0;
    switch (dsr_indgood(c->ind)) { case 'M': k[0] = 1; k[1] = 2; *way = -1; return 2; case 'F': k[0] = 3; k[1] = 4; *way = 1; return 2; case 'B': k[0] = 0; *way = 1; return 1; case 'O': k[0] = 0; *way = -1; return 1; }
    return 0; }
static long long dsr_hlot(const Dsr *d, int k) { return dsr_kind[k].lot * d->ap[k]; }      /* what one lot is worth */
static long long dsr_hvalue(const Dsr *d, int i) { long long v = 0; for (int k = 0; k < DSR_NFUT; k++) v += llabs(d->hg[i][k]) * dsr_hlot(d, k); return v; }
static void dsr_hpay(Dsr *d, int i, long long g) {
    DsrCo *c = &d->co[i]; if (!c->shares || !g) return;
    if (g < 0) c->taxloss -= g; else { long long use = c->taxloss < g ? c->taxloss : g; if (use < 0) use = 0; c->taxloss -= use; g = use + dsr_after_tax(d, g - use); }
    d->hpl[i] += g; d->hrest[i] += g;
    { long long step = d->hrest[i] / c->shares; c->book += step; d->hrest[i] -= step * c->shares; if (c->book < 1) c->book = 1; }
    if (g >= 0) { long long pay = d->hdue[i] < g ? d->hdue[i] : g; d->hdue[i] -= pay; c->cash += g - pay; }
    else if (c->cash + g < 0) { d->hdue[i] -= c->cash + g; c->cash = 0; } else c->cash += g;
}
/* what is left of a cent a share is charged if it is a loss and dropped if it is a gain */
static void dsr_hflush(Dsr *d, int i) { if (dsr_hvalue(d, i)) return; if (d->hrest[i] < 0 && d->co[i].book > 1) d->co[i].book--; d->hrest[i] = 0; }
static void dsr_hclose(Dsr *d, int i) {
    long long fee = dsr_hvalue(d, i) * d->fee / 1000; dsr_hpay(d, i, -fee); memset(d->hg[i], 0, sizeof(d->hg[i])); dsr_hflush(d, i); }
/* why q lots (signed) of good k cannot be traded for company i */
static const char *dsr_hwhy(const Dsr *d, int i, int k, long long q) {
    const DsrCo *c = &d->co[i]; int gk[2], way, n = dsr_hgoods(c, gk, &way), has = 0;
    for (int j = 0; j < n; j++) has |= gk[j] == k;
    if (!c->shares || !has) return "Its business does not depend on that good.";
    if (!q || q > 100 || q < -100) return "No such order.";
    long long was = d->hg[i][k], now = was + q; if (llabs(now) <= llabs(was)) return 0;      /* cutting a position is always allowed */
    long long value = dsr_hvalue(d, i) + (llabs(now) - llabs(was)) * dsr_hlot(d, k), fee = llabs(q) * dsr_hlot(d, k) * d->fee / 1000;
    if (d->hdue[i]) return "It still owes on an earlier hedge loss.";
    if (value * 2 > c->book * c->shares) return "A hedge may be at most half the company's net worth.";
    if (c->cash < value / 10 + fee) return "The company has not the cash for the margin.";
    return 0; }
/* the average price a futures position was opened at; closing part of it leaves the average, turning it round starts again */
static void dsr_avgpx(long long *avg, long long was, long long q, long long px) {
    long long now = was + q; if (!now) *avg = 0; else if (!was || (was > 0) != (now > 0)) *avg = px; else if ((was > 0) == (q > 0)) *avg = (*avg * llabs(was) + px * llabs(q) + llabs(now) / 2) / llabs(now); }
static void dsr_htrade(Dsr *d, int i, int k, long long q) {
    dsr_avgpx(&d->hgb[i][k], d->hg[i][k], q, d->ap[k]);
    long long fee = llabs(q) * dsr_hlot(d, k) * d->fee / 1000; d->hg[i][k] += q; dsr_hpay(d, i, -fee); dsr_hflush(d, i); }
/* prices moved: settle, then close out any company short of cash */
static void ct_book(Dsr *d, int a, long long g);
static void dsr_hmark(Dsr *d, const long long *was) {
    for (int i = 0; i < d->n; i++) for (int k = 0; k < DSR_NA; k++) if (d->cg[i][k] && d->co[i].shares) ct_book(d, i, d->cg[i][k] * (d->ap[k] - was[k]));      /* goods it holds */
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i];
        if (d->hdue[i] && c->cash > 0) { long long pay = d->hdue[i] < c->cash ? d->hdue[i] : c->cash; d->hdue[i] -= pay; c->cash -= pay; }
        if (!c->shares) { memset(d->hg[i], 0, sizeof(d->hg[i])); continue; }
        long long g = 0; int any = 0; for (int k = 0; k < DSR_NFUT; k++) if (d->hg[i][k]) { any = 1; g += d->hg[i][k] * dsr_kind[k].lot * (d->ap[k] - was[k]); }
        if (!any) continue;
        dsr_hpay(d, i, g);
        long long value = dsr_hvalue(d, i);
        if (c->cash < value / 20 || d->hdue[i] || value > c->book * c->shares) { dsr_hclose(d, i);
            if (dsr_control(d, c) || i == d->pick) { char msg[128]; snprintf(msg, sizeof(msg), "%s is short of cash: its hedges are closed out.", c->tick); dsr_say(d, msg); } }
    }
}
/* Companies you do not control hedge by themselves, only where their earnings follow the goods (a Custom economy): the usual side, about a tenth of net
 * worth for two goods' users and producers, a twentieth for oil users (in step with what the prices do to their earnings). OURS. */
static void dsr_hauto(Dsr *d) {
    if (!d->hauto || !d->w.on) return;
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; int gk[2], way, n = dsr_hgoods(c, gk, &way);
        if (!n || !c->shares || dsr_people(d, c)) continue;
        long long each = c->book * c->shares / (n == 1 ? 20 : 10) / n;
        for (int j = 0; j < n; j++) { long long q = dsr_hlot(d, gk[j]) > 0 ? (each + dsr_hlot(d, gk[j]) / 2) / dsr_hlot(d, gk[j]) : 0;      /* to the nearest lot */ if (q > 100) q = 100;
            q -= llabs(d->hg[i][gk[j]]);
            while (q > 0 && dsr_hwhy(d, i, gk[j], way * q)) q--;
            if (q > 0) dsr_htrade(d, i, gk[j], way * q); }
    }
}
/* quarter end: the contracts expire (gains are already paid), then the others take new ones */
static void dsr_hquarter(Dsr *d) {
    for (int i = 0; i < d->n; i++) { if (dsr_hvalue(d, i)) { memset(d->hg[i], 0, sizeof(d->hg[i])); dsr_hflush(d, i);
            if (dsr_people(d, &d->co[i])) { char msg[128]; snprintf(msg, sizeof(msg), "%s's hedging contracts expire.", d->co[i].tick); dsr_say(d, msg); } }
        d->hpl[i] = 0; }
    dsr_hauto(d);
}
/* lots one press trades: the Amount button, never turning a position round */
static long long dsr_horder(const Dsr *d, int i, int k, int buy) {
    if (d->amt == 5) return d->typed;      /* as typed: refused, not cut, when it is too many */
    long long pos = d->hg[i][k], n = d->amt == 1 ? 10 : 1;
    if (pos && (pos > 0) != buy) { long long most = llabs(pos); if (d->amt > 1) n = most * (d->amt == 2 ? 25 : d->amt == 3 ? 50 : 100) / 100; if (n > most) n = most; }
    else if (d->amt > 1) { long long v = dsr_hlot(d, k), one = v / 10 + v * d->fee / 1000, a = one > 0 ? d->co[i].cash / one : 0, b = v > 0 ? (d->co[i].book * d->co[i].shares / 2 - dsr_hvalue(d, i)) / v : 0;
        n = (a < b ? a : b) * (d->amt == 2 ? 25 : d->amt == 3 ? 50 : 100) / 100; }
    return n < 1 ? 1 : n > 100 ? 100 : n; }
static void dsr_pmnow(const Dsr *d, long long *pm) { for (int k = 0; k < DSR_NFUT; k++) pm[k] = d->ap[k] * 1000 / dsr_kind[k].base; }
/* -1 no modelled goods or not an industrial, 1 better than three months ago, 0 not */
static int dsr_improving(const Dsr *d, const DsrCo *c) {
    long long pm[DSR_NFUT], x, was; if (c->kind) return -1; dsr_pmnow(d, pm); if (!dsr_indx(c->ind, pm, &x)) return -1;
    if (d->month < 4) return 0; dsr_indx(c->ind, d->pmh[(d->month - 3) % 4], &was); return x > was; }
/* Custom economy only: what the situation adds to a month's earnings per share, a tenth of a percent of book for each 0.1x */
static long long dsr_indearn(const Dsr *d, const DsrCo *c) {
    long long pm[DSR_NFUT], x; if (!d->w.on || c->kind) return 0; dsr_pmnow(d, pm); if (!dsr_indx(c->ind, pm, &x)) return 0;
    long long v = c->book * dsr_clamp(x, -500, 500); return (v < 0 ? v - 50000 : v + 50000) / 100000; }   /* to the nearest cent */
/* Industry supply and demand (2026-12-28). Proven from the reference: capacity is the sum of an industry's business assets,
   demand is one pool per industry, the gap moves every member's yearly return by 100 x (1 - capacity/demand), -20 to +45
   points, and spare share of a crowded industry earns less. OURS: demand starts equal to capacity and grows 4% a year. */
static int dsr_demslot(const Dsr *d, const char *ind) { for (int k = 0; k < d->n_dem; k++) if (!strcmp(d->dem_ind[k], ind)) return k; return -1; }
static long long dsr_capacity(const Dsr *d, const char *ind) { long long v = 0; for (int i = 0; i < d->n; i++) if (d->co[i].shares && !d->co[i].kind && !strcmp(d->co[i].ind, ind)) v += d->co[i].book * d->co[i].shares; return v; }
static void dsr_demstep(Dsr *d) {      /* once a month, before anyone earns */
    if (!d->dem_on) return;
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (!c->shares || c->kind || !c->ind[0] || dsr_isholdco(c) || !strcmp(c->ind, "New venture") /* a startup has no market to crowd yet */ || dsr_demslot(d, c->ind) >= 0 || d->n_dem >= DSR_NIND) continue;
        snprintf(d->dem_ind[d->n_dem], sizeof(d->dem_ind[0]), "%s", c->ind); d->dem[d->n_dem++] = dsr_capacity(d, c->ind); }
    for (int k = 0; k < d->n_dem; k++) { d->dem[k] += d->dem[k] * 40 / 12000; d->cap[k] = dsr_capacity(d, d->dem_ind[k]); if (d->rules >= 6) d->dem[k] += (d->cap[k] - d->dem[k]) / 48; }
}
/* capacity as tenths of a percent of demand; 1000 when not modelled */
static long long dsr_fill(const Dsr *d, const char *ind) { int k = d->dem_on ? dsr_demslot(d, ind) : -1; if (k >= 0) return d->dem[k] > 0 ? d->cap[k] * 1000 / d->dem[k] : 1000; return 1000; }
/* what the gap adds to a month's earnings per share */
static long long dsr_demearn(const Dsr *d, const DsrCo *c) {
    if (c->kind) return 0; long long v = c->book * dsr_clamp(1000 - dsr_fill(d, c->ind), -200, 450); return (v < 0 ? v - 6000 : v + 6000) / 12000; }
/* earnings per share for the year ending `back` years ago; 0 when the history is too short to say */
static long long er_of(const DsrCo *c) { return c->er ? c->book * c->er / 120000 : 0; }      /* rule 6 (dsr_earn.h): its extra earnings this month, a share */
static int dsr_eps(const DsrCo *c, int back, long long *e) {
    int end = c->nh - 1 - 12 * back, from = end - 12; if (from < 0) { if (!back && c->nh < 2 && c->e0) { *e = c->e0; return 1; } if (back || c->nh < 2) return 0; from = 0; }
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
    long long p = c->book > 0 ? c->price * 100 / dsr_value(c) : 999; int m = dsr_mgmt(d, c);
    int v = (p < 80 ? 2 : p < 100 ? 1 : p <= 120 ? 0 : p <= 150 ? -1 : -2) + (m == 1 ? 1 : m == 3 ? -1 : 0);
    return v >= 2 ? 1 : v == 1 ? 2 : v == 0 ? 3 : v == -1 ? 4 : 5; }
static int dsr_anyflt(const Dsr *d) { for (int k = 0; k < DSR_NFLT; k++) if (dsr_fv(d, k)) return 1; return 0; }
/* "Earnings up next quarter" (2026-12-27): the reference compares the last quarter with a projection of the next. OURS: the projection is three months of
 * what the company's present settings and holdings earn, with no luck in it (no expansion failures), so it can be wrong. Banks and insurers live on
 * their books and are not projected. 0 when there is no full quarter yet. */
static int dsr_nextq(const Dsr *d, const DsrCo *c, long long *last, long long *next) {
    if (c->kind || !c->shares || c->nh < 4) return 0;
    long long earn = c->book * (d->grow + c->eff / 120 + c->growth / 5) / 1000 + dsr_indearn(d, c) + er_of(c) - cr_cost(d, c), spend = (c->book * c->prod + 5000) / 10000; if (c->frozen && earn > 0) earn /= 2;
    earn += c->book * dsr_evgrow(d, c) / 1000;
    long long m = dsr_after_tax(d, earn - spend); if (c->ceo) m -= (c->book + 500) / 1000;
    if (c->bonds) m += dsr_after_tax(d, dsr_bondnet(d, c) / c->shares);
    for (int j = 0; j < d->n; j++) if (c->own[j]) m += c->own[j] * d->co[j].div / 12 / c->shares;
    *last = c->hb[c->nh - 1] - c->hb[c->nh - 4] + 3 * ((c->div + 6) / 12); *next = 3 * m; return 1;
}
static int dsr_match(const Dsr *d, const DsrCo *c) {      /* the reference help: a search never lists funds */
    if (c->kind == 3) return 0;
    if (!c->shares) return 0;
    long long e = 0, was = 0; int have = dsr_eps(c, 0, &e), v;
    if ((v = dsr_fv(d, 0)) && (!have || c->book <= 0 || e * 100 < c->book * v)) return 0;      /* return on equity at least v% */
    if ((v = dsr_fv(d, 1)) && (!have || e <= 0 || c->price > e * v)) return 0;                  /* price to earnings at most v */
    if ((v = dsr_fv(d, 2)) && c->price * 100 > c->book * v) return 0;                          /* price at most v% of book */
    if ((v = dsr_fv(d, 3)) && c->div * 100 < c->price * v) return 0;                           /* dividend yield at least v% */
    if ((v = dsr_fv(d, 4)) && c->price * c->shares < (long long)v * 100) return 0;             /* market value at least v */
    for (int y = 0; y < dsr_fv(d, 5); y++) if (!dsr_eps(c, y, &e) || !dsr_eps(c, y + 1, &was) || e <= was) return 0;
    if ((v = dsr_fv(d, 6)) && c->g9) { if (cr_grade(c) < v + 1) return 0; } else if (v) { long long p = dsr_credit(c); if (p < (v == 1 ? 80 : v == 2 ? 100 : v == 3 ? 120 : 0)) return 0; }      /* BBB, A, AAA */
    if (dsr_fv(d, 7) && !c->bonds) return 0;
    if ((v = dsr_fv(d, 8)) && c->price * c->shares > (long long)v * 100) return 0;             /* market value at most v */
    if ((v = dsr_fv(d, 9)) && dsr_mgmt(d, c) > v) return 0;                                    /* management at least Good, Average or Poor */
    if ((v = dsr_fv(d, 10)) && dsr_analyst(d, c) != v) return 0;                              /* exactly this analyst rating */
    if (dsr_fv(d, 11) && dsr_public(c) <= 0) return 0;
    if ((v = dsr_fv(d, 12)) && (!dsr_nextq(d, c, &was, &e) || (was > 0 ? e * 100 < was * (100 + v) : e <= 0))) return 0;   /* projected up at least v% */
    if (dsr_fv(d, 13) && !c->kind && dsr_improving(d, c) != 1) return 0;      /* the reference help: only industrials are tested */
    return 1; }

/* ---- Misc menu: stock splits and prepaying income tax (rules from the reference game's help file) ----
 * n > 0 splits n for 1 (price at least 10.00 and not below 3.00 after), n < 0 is 1 for -n (not over 100.00). */
static int dsr_cansplit(const DsrCo *c, long long n) {
    if (!c->shares || n > 10 || n < -10 || (n > -2 && n < 2)) return 0;
    return n > 0 ? c->price >= 1000 && c->price / n >= 300 : c->price <= 10000 && c->shares % -n == 0 && c->held % -n == 0 && c->shorted % -n == 0; }
static void dsr_splitmine(Dsr *d, int i, long long up, long long dn) {      /* what is the player's own */
    DsrCo *c = &d->co[i]; c->smark = c->smark * dn / up; c->shorted = c->shorted * up / dn;
    for (int o = 0; o < DSR_NESO; o++) if (d->eso[o].on && d->eso[o].co == i) { d->eso[o].strike = d->eso[o].strike * dn / up; d->eso[o].qty = d->eso[o].qty * up / dn; }
    for (int o = 0; o < DSR_NOPT; o++) if (d->opt[o].on && d->opt[o].co == i) { d->opt[o].strike = d->opt[o].strike * dn / up; d->opt[o].qty = d->opt[o].qty * up / dn; } }
static void dsr_restsplit(Dsr *d, int i, int n);
static void dsr_split(Dsr *d, int i, long long n) {
    DsrCo *c = &d->co[i]; long long up = n > 0 ? n : 1, dn = n < 0 ? -n : 1;
    long long *per[] = { &c->price, &c->book, &c->last_price, &c->price_start, &c->book_start };
    for (int k = 0; k < 5; k++) { if (d->rules >= 3 && !*per[k]) continue;      /* 0 says it began after the game did: it stays out of the stock index */
        *per[k] = *per[k] * dn / up; if (*per[k] < 1) *per[k] = 1; }
    if (d->rules >= 3) { c->reserve = c->reserve * dn / up; d->rsv_sum[i] = d->rsv_sum[i] * dn / up; }      /* cents a share, so it is split too */
    for (int k = 0; k < c->nh; k++) { c->hp[k] = c->hp[k] * dn / up; c->hb[k] = c->hb[k] * dn / up; c->hh[k] = c->hh[k] * dn / up; c->hl[k] = c->hl[k] * dn / up; }
    c->omark = c->omark * dn / up; c->corp = 0; for (int h = 0; h < d->n; h++) { d->co[h].own[i] = d->co[h].own[i] * up / dn; c->corp += d->co[h].own[i]; } c->div = (int)(c->div * dn / up); c->shares = c->shares * up / dn; c->held = c->held * up / dn;
    for (int b = 0; b < DSR_BOTS; b++) c->bot[b] = c->bot[b] * up / dn;
    dsr_splitmine(d, i, up, dn);
    for (int o = 0; o < DSR_NCOPT; o++) if (d->copt[o].on && d->copt[o].co == i) { d->copt[o].strike = d->copt[o].strike * dn / up; d->copt[o].qty = d->copt[o].qty * up / dn; }
    dsr_others(d, dsr_restsplit, i, (int)n);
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
/* who is short owes the lender of the stock every dividend; it counts as part of the cost of the short */
static void dsr_shortdiv(Dsr *d, DsrCo *c, long long due) { dsr_cash(d, -due); c->sbasis -= due; }
static void dsr_mydivs(Dsr *d, const DsrCo *c) { long long divs = (c->held * c->div + 6) / 12; d->cash += divs; d->paid_out += divs; d->qdiv += divs;
    DSR_EACHAWAY(d) { DsrSeat *s = &d->seats[k]; divs = (c->bot[dsr_slot(k)] * c->div + 6) / 12; s->cash += divs; s->paid_out += divs; s->qdiv += divs; } }
static void dsr_shortpay(Dsr *d, DsrCo *c);
static void dsr_fund_month(Dsr *d, int i) {
    DsrCo *c = &d->co[i]; long long now = 0, was = 0, pay = 0;
    for (int j = 0; j < d->n; j++) { const DsrCo *m = &d->co[j]; if (m->kind || !m->shares || m->last_price <= 0 || (c->follows[0] && strcmp(m->ind, c->follows))) continue;
        now += m->price * m->shares; was += m->last_price * m->shares; pay += (long long)m->div * m->shares; }
    long long before = c->book;
    if (was > 0) c->book = (c->book * now + was / 2) / was;
    { long long own = dsr_tophold(d, c); for (int j = 0; j < d->n; j++) own += d->co[j].own[i];      /* the help: over 15% in one hand and it is no longer tax exempt */
      if (!c->disq && own * 100 > c->shares * 15) { c->disq = 1; char msg[128]; snprintf(msg, sizeof(msg), "%s is over 15%% owned: its gains are taxed from now on.", c->tick); dsr_say(d, msg); }
      if (c->disq && c->book > before) c->book = before + dsr_after_tax(d, c->book - before); }
    c->div = now > 0 ? (int)(c->book * pay / now) : 0;
    if (d->month % 3 == 0) { int a = dsr_find(d, c->adviser); long long fee = c->book * c->shares * c->afee / 4000;
        if (a >= 0 && d->co[a].shares > 0) { c->book -= (fee + c->shares / 2) / c->shares; dsr_cocash(&d->co[a], fee); d->co[a].book += dsr_after_tax(d, fee) / d->co[a].shares; } }
    if (c->book < 1) c->book = 1;
    c->price = c->book;
    dsr_mydivs(d, c);
    if (d->rules >= 3) dsr_shortpay(d, c);
    dsr_histroom(c);
    dsr_histadd(c);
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
    tv = gap * 4 >= p ? 0 : dsr_part(d, tv, p - gap * 4, p ? p : 1);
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
    dsr_cash(d, -cost); d->wage += (c->price - k) * q; dsr_since(d, &c->since, c->held, q); c->paid += c->price * q; c->held += q;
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
        if (d->rules >= 3 && !dsr_control(d, c)) continue;      /* no more grants once control is lost */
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
/* a month's earnings per share before productivity spending and tax; fin is a bank's or insurer's profit for the month */
#include "dsr_earn.h"
static long long dsr_opearn(const Dsr *d, const DsrCo *c, long long fin) {
    if (c->kind) return (fin + c->book * c->shares * (c->eff / 120 + c->growth / 5) / 1000) / c->shares;
    long long e = c->book * (d->grow + c->eff / 120 + c->growth / 5) / 1000 + dsr_indearn(d, c) + dsr_demearn(d, c) + er_of(c) - cr_cost(d, c);
    return c->frozen && e > 0 ? e / 2 : e; }      /* no new credit: it grows half as fast */
/* a figure on the desk now, in hundredths (REPORT|hist<k>). The index is all companies' value against the start, as 1000. */
static long long dsr_econ(const Dsr *d, int k) {
    if (k == 0) { long long now = 0, was = 0; for (int i = 0; i < d->n; i++) if (d->co[i].price_start > 0) { now += d->co[i].price * d->co[i].shares; was += d->co[i].price_start * d->co[i].shares; } return (was ? now * 1000 / was : 1000) * 100; }
    return k == 1 ? dsr_worth(d) : k == 2 ? d->rate : k == 3 ? dsr_longy(d) : k == 4 ? dsr_shorty(d) : k == 5 ? d->growth : k < DSR_NE ? d->ap[k - 6] : 0;
}
/* the newest entry follows the present; add = 1 also opens the next month */
static void dsr_econnote(Dsr *d, int add) {
    d->eshift = add && d->ne == DSR_HIST;
    if (add && d->ne == DSR_HIST) { for (int k = 0; k < DSR_NE; k++) memmove(d->eh[k], d->eh[k] + 1, sizeof(d->eh[k][0]) * (DSR_HIST - 1)); d->ne--; }
    if (add || !d->ne) d->ne++;
    for (int k = 0; k < DSR_NE; k++) d->eh[k][d->ne - 1] = dsr_econ(d, k);
    if (add && d->rules >= 3) dsr_ixsplit(d);
}
static void dsr_month1(Dsr *d);
/* at a quarter's end the next one is projected, so its earnings report can be held against that; whole company, so a split changes nothing */
static void dsr_estnote(Dsr *d) {
    if (d->month % 3) return;
    for (int i = 0; i < d->n; i++) { long long l = 0, x = 0; d->estwas[i] = d->est[i]; d->est[i] = dsr_nextq(d, &d->co[i], &l, &x) ? x * d->co[i].shares : DSR_NOEST; } }
static void dsr_month(Dsr *d) { dsr_econnote(d, 0); dsr_others(d, dsr_restchart, 0, 0); dsr_month1(d); dsr_econnote(d, 1); dsr_others(d, dsr_restchart, 1, 0); dsr_estnote(d); }
/* rule 3: what a month's dividend takes from each share's book. Parts of a cent are kept for later months, so small dividends are not free */
static long long dsr_divcharge(DsrCo *c) { c->divrest += c->div * c->shares / 12; long long each = c->divrest / c->shares; c->divrest -= each * c->shares; return each; }
/* rule 3: computer players get their dividends too; cents is a year's dividend a share, over is what part of the year is paid */
static void dsr_botdiv(Dsr *d, const DsrCo *c, long long cents, int over) { if (d->rules >= 3) for (int b = 0; b < DSR_BOTS; b++) d->bcash[b] += c->bot[b] * cents / over; }
/* what a company's month brings its people: whoever sits at the desk, and the others at the same moment */
static void dsr_advdue1(Dsr *d, DsrCo *c, long long *adv, long long *cash, long long *intr) {      /* an advance earns prime; unpaid interest is added to what it owes */
    if (!*adv) return;
    long long due = *adv * d->rate / 120000; if (c->cash >= due) { dsr_cocash(c, -due); c->book -= due / c->shares; *cash += due; *intr += due; } else { *adv += due; c->book -= due / c->shares; } }
static void dsr_advdue(Dsr *d, DsrCo *c) { dsr_advdue1(d, c, &c->adv, &d->cash, &d->intr); DSR_EACHAWAY(d) dsr_advdue1(d, c, &d->seats[k].c_adv[c - d->co], &d->seats[k].cash, &d->seats[k].intr); }
static void dsr_mywage(Dsr *d, DsrCo *c) {      /* the chief executive's pay comes out of the company */
    if (c->ceo) { c->book -= (c->book + 500) / 1000; d->cash += c->book * c->shares / 1000; d->wage += c->book * c->shares / 1000; }
    DSR_EACHAWAY(d) if (d->seats[k].c_ceo[c - d->co]) { c->book -= (c->book + 500) / 1000; d->seats[k].cash += c->book * c->shares / 1000; d->seats[k].wage += c->book * c->shares / 1000; } }
static void dsr_mycoupon(Dsr *d, const DsrCo *c) {
    d->cash += c->mybonds * c->coupon / 120000; d->intr += c->mybonds * c->coupon / 120000;
    DSR_EACHAWAY(d) { long long v = d->seats[k].c_mybonds[c - d->co] * c->coupon / 120000; d->seats[k].cash += v; d->seats[k].intr += v; } }
static void dsr_shortpay(Dsr *d, DsrCo *c) {      /* whoever is short pays the dividend */
    if (c->shorted) dsr_shortdiv(d, c, (c->shorted * c->div + 6) / 12);
    DSR_EACHAWAY(d) { DsrSeat *s = &d->seats[k]; long long q = s->c_shorted[c - d->co], due = (q * c->div + 6) / 12; if (q) { dsr_seatpays(s, due); s->c_sbasis[c - d->co] -= due; } } }
static void dsr_myinterest(Dsr *d) {      /* from government bonds, and on what is owed the bank */
    for (int k = 0; k < DSR_NA; k++) { long long i = d->ah[k] * dsr_kind[k].base * dsr_kind[k].coupon / 1200; d->cash += i; d->intr += i; }
    long long due = d->debt * d->rate / 120000;
    if (d->cash >= due) d->cash -= due; else { d->debt += due - d->cash; d->cash = 0; }
    if (d->lender >= 0 && d->co[d->lender].shares > 0) d->co[d->lender].book += dsr_after_tax(d, due) / d->co[d->lender].shares; }
static void dsr_myliving(Dsr *d) { if (d->living > 0) { d->cash -= d->living; if (d->cash < 0) { d->debt -= d->cash; d->cash = 0; } } }      /* not deductible; the bank lends what cash does not cover */
enum { RM_STORE, RM_INTR, RM_EXPIRE, RM_QUARTER, RM_CEO, RM_LIVE, RM_YEAR, RM_END }; static void dsr_restmonth(Dsr *d, int a, int b); static void dsr_restday(Dsr *d, int a, int b); static void dsr_restchart(Dsr *d, int add, int b);
#include "dsr_prices.h"
static void dsr_month1(Dsr *d) {
    if (d->month % 3 == 1 && d->day < 15) dsr_lose(d);      /* a whole-month step still passes the mid point */
    d->month++; d->day = 0;
    dsr_events(d);
    dsr_demstep(d);
    dsr_storage(d); dsr_others(d, dsr_restmonth, RM_STORE, 0);
    dsr_paycheck(d);
    if (d->month % 3 == 0) dsr_lose(d);
    er_step(d);
    long long market = d->rules >= 4 ? px_market(d) : 0;
    for (int i = 0; i < d->n; i++) {
        DsrCo *c = &d->co[i];
        unsigned long long r = dsr_mix((unsigned long long)d->seed * 1000003ULL + (unsigned long long)d->month * 131ULL + (unsigned long long)i);
        long long noise = (long long)(r % (unsigned long long)(2 * d->noise + 1)) - d->noise;
        if (!c->shares) continue; c->last_price = c->price;
        if (c->kind == 3) continue;      /* a fund follows the others, so it moves after them */
        /* earnings: the usual growth, plus what past productivity spending and a higher growth target bring, minus this month's spending */
        long long earn = c->kind ? 0 : dsr_opearn(d, c, 0), spend = (c->book * c->prod + 5000) / 10000, payout = (c->div + 6) / 12;      /* prices are whole cents, so round; dividends are summed before rounding */
        if (d->rules >= 3) payout = dsr_divcharge(c);
        c->eff += c->prod; if (c->eff > 720) c->eff = 720;
        if (c->kind) earn = dsr_opearn(d, c, dsr_finprofit(d, c, r));
        earn += c->book * dsr_evgrow(d, c) / 1000;      /* world news: a good or bad stretch for business */
        { long long keep = earn - spend, use = 0; if (keep > 0 && c->taxloss > 0) { use = c->taxloss / c->shares < keep ? c->taxloss / c->shares : keep; c->taxloss -= use * c->shares; }
          if (keep < 0) c->taxloss -= keep * c->shares;
          long long net = dsr_after_tax(d, keep - use) + use - payout; c->book += net; dsr_cocash(c, net * c->shares); }
        c->sales += c->sales * (c->growth > 0 ? c->growth : 4) / 1200;      /* sales grow with the growth target, else 4% a year */
        dsr_advdue(d, c);
        for (int j = 0; j < d->n; j++) if (c->own[j]) { long long got = c->own[j] * d->co[j].div / 12; dsr_cocash(c, got); c->book += got / c->shares; }
        dsr_mydivs(d, c);
        dsr_botdiv(d, c, c->div, 12);
        if (d->rules >= 3) dsr_shortpay(d, c);
        if (c->growth > 0 && (r >> 40) % 10 == 0) c->book -= c->book * c->growth / 1000;      /* an expansion that did not work out; ours: sized so a higher target pays more on average and still swings */
        dsr_mywage(d, c);
        if (c->book < 1) c->book = 1;
        if (d->rules >= 4) { if (!dsr_halted(d, i)) px_month(d, c, r, market, earn); dsr_histroom(c); dsr_histadd(c); continue; }
        long long target = c->book * 11 / 10, p = c->price;
        p += (target - p) * d->revert / 1000 + p * noise / 1000;
        if (d->bump > 0 && (r >> 20) % (unsigned long long)d->bump == 0) p += p * (long long)(100 + (r >> 32) % 500) / 1000;
        if (!dsr_halted(d, i)) c->price = p > 1 ? p : 1;
        dsr_histroom(c);
        dsr_histadd(c);      /* what the chart draws */
    }
    for (int i = 0; i < d->n; i++) if (d->co[i].kind == 3 && d->co[i].shares) { dsr_fund_month(d, i); dsr_botdiv(d, &d->co[i], d->co[i].div, 12); if (d->month % 24 == 0) dsr_fund_review(d, i); }
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i];      /* bonds: the money earns 10% a year, the coupon is paid out of the business */
        if (!c->bonds || !c->shares) continue;
        if (d->bond_new[i]) { long long net = dsr_after_tax(d, dsr_bondnet(d, c) / c->shares); dsr_cocash(c, net * c->shares); c->book += net; } else
        c->book += dsr_after_tax(d, dsr_bondnet(d, c) / c->shares); if (c->book < 1) c->book = 1;
        dsr_mycoupon(d, c); }
    bo_month(d);
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i];      /* swaps: the difference changes hands each month until the term ends */
        if (!c->swleft || !c->shares) continue;
        if (d->swwait[i] > 0) { d->swwait[i]--; continue; }      /* signed, not begun */
        c->book += dsr_after_tax(d, dsr_swpay(d, c, 1) / c->shares); if (c->book < 1) c->book = 1; c->swleft--; }
    dsr_drawmonth(d); cr_month(d);
    if (d->w.on) { long long pm[DSR_NFUT]; for (int k = 0; k < DSR_NFUT; k++) pm[k] = d->ap[k] * 1000 / dsr_kind[k].base; wb_month(&d->w, d->month, (unsigned long long)d->seed, pm); }
    dsr_goods_move(d, (unsigned long long)d->month * 40ULL, d->noise, 4);
    dsr_pmnow(d, d->pmh[d->month % 4]);
    dsr_myinterest(d); dsr_others(d, dsr_restmonth, RM_INTR, 0);
    dsr_expire(d);      /* a whole month can pass at once: options whose middle it passed still end */
    dsr_saleday(d); dsr_others(d, dsr_restmonth, RM_EXPIRE, 0);
    if (d->month % 3 == 0) { dsr_quarter(d); er_divs(d); }
    if (d->month % 3 == 0 && d->shtax_pct) dsr_sharestax(d);
    if (d->month % 3 == 0) dsr_others(d, dsr_restmonth, RM_QUARTER, 0);
    if (d->month % 3 == 0) { dsr_oiltax(d); if (d->carbon_pct || d->hold_pct || d->oil_pct || d->care_pct) dsr_cotax(d); }
    if (d->rules >= 3 && d->month % 3 == 0) dsr_ceolost(d);
    if (d->month % 3 == 0) dsr_esogrant(d);      /* after the quarter's profit is known */
    if (d->month % 3 == 0) dsr_others(d, dsr_restmonth, RM_CEO, 0);
    if (d->month % 3 == 0) dsr_fed(d);
    if (d->month % 3 == 0) { dsr_myliving(d); dsr_others(d, dsr_restmonth, RM_LIVE, 0); }
    if (d->month % 12 == 0) dsr_bonus(d);      /* before the tax year closes, so it is taxed in the year it is paid */
    dsr_wealth_was = d->wealth_pct;
    if (d->month % 12 == 0) dsr_taxyear(d);
    else if (d->month % 3 == 0) dsr_estimate(d);
    if (d->month % 3 == 0) dsr_others(d, dsr_restmonth, RM_YEAR, 0);
    if (d->month % 3 == 0) dsr_autosplit(d);
    dsr_bid_vote(d); dsr_bid_start(d);
    dsr_corpmonth(d);
    dsr_evnews(d);
    dsr_solvency(d);
    dsr_others(d, dsr_restmonth, RM_END, 0);
    if (d->rules >= 3 && d->years > 0 && d->month >= d->years * 12LL) d->on = 0;      /* the game is over: the ticker stops */
}

/* one passing day: every price shakes a little. Book value, interest and the big moves stay monthly. */
static void dsr_day(Dsr *d) {
    if (d->rules >= 3 && d->years > 0 && d->month >= d->years * 12LL) return;      /* nothing moves after the end */
    d->day++;
    if (d->month % 3 == 1 && d->day == 15) dsr_lose(d);
    dsr_goods_move(d, (unsigned long long)d->month * 40ULL + (unsigned long long)d->day, d->noise / 5 + 1, 30);
    for (int i = 0; i < d->n; i++) {
        DsrCo *c = &d->co[i];
        unsigned long long r = dsr_mix((unsigned long long)d->seed * 7777777ULL + (unsigned long long)d->month * 977ULL + (unsigned long long)d->day * 53ULL + (unsigned long long)i);
        long long span = d->noise / 5 + 1, noise = (long long)(r % (unsigned long long)(2 * span + 1)) - span;
        if (!c->shares) continue; c->last_price = c->price;
        if (dsr_halted(d, i)) continue;
        c->price += c->price * noise / 1000; if (c->price < 1) c->price = 1;
        if (c->nh > 0) { int k = c->nh - 1; c->hp[k] = c->price; if (c->price > c->hh[k]) c->hh[k] = c->price; if (c->price < c->hl[k]) c->hl[k] = c->price; }      /* the chart's newest point follows the day */
    }
    dsr_expire(d);
    dsr_bid_vote(d);
    dsr_solvency(d);
    dsr_others(d, dsr_restday, 0, 0);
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
    if (d->out && d->nwhy) return;      /* presses refused after a bankruptcy do not push its story out of the headlines */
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
        if (c->ofq > 0 && !dsr_halted(d, i) && (int)(r % 100) < (c->price <= dsr_value(c) ? 60 : c->price * 100 <= dsr_value(c) * 120 ? 35 : 15)) {
            long long q = c->ofq, got = q * c->price * 95 / 100, basis = dsr_part(d, c->paid, q, c->held);
            dsr_gain(d, got - basis, c->since); c->paid -= basis; c->held -= q; d->cash += got; c->ofq = 0;
            if (d->nbots > 0 && d->bcash[0] >= got) { d->bcash[0] -= got; c->bot[0] += q; }
            if (!dsr_control(d, c)) c->ceo = 0;
            snprintf(d->last, sizeof(d->last), "Your offer is taken: %lld %s sold.", q, c->tick); dsr_note(d); dsr_wire(d, d->last);
        }
        if (c->aof > 0 && (d->hum < 2 || dsr_control(d, c)) && (r >> 16) % 100 < 40) {      /* a block of business assets, at 95 percent of cost */
            long long part = c->aof, loss = part / 20, opa = c->book * c->shares - c->cash; int oldrow = !c->aofn; c->aof = 0;      /* aofn: a typed amount, its own part of the sales; before that it was always a tenth */
            if (part < c->book * c->shares - c->cash && dsr_control(d, c)) {
                dsr_cocash(c, part - loss); c->book -= loss / c->shares; if (c->book < 1) c->book = 1; c->taxloss += loss; c->sales -= oldrow ? c->sales / 10 : dsr_part(d, c->sales, part, opa);
                snprintf(d->last, sizeof(d->last), "A buyer takes %s's offered assets.", c->tick); dsr_note(d); dsr_wire(d, d->last); }
        }
    }
}
/* AutoPilot: a company you control, and do not run as chief executive, sets its own dividend, productivity and growth
   each quarter. It never trades stock without you. The levels are our own. */
/* rule 3: a chief executive who lost control goes on for a while, as the help says, then is replaced. How long is OURS: the second quarter's end after it */
static void dsr_ceolost(Dsr *d) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->ceo || dsr_control(d, c)) { c->ceolost = 0; continue; }
        char msg[128]; if (++c->ceolost < 2) { snprintf(msg, sizeof(msg), "You no longer control %s. Its board looks for a new chief executive.", c->tick); dsr_say(d, msg); continue; }
        c->ceo = c->ceolost = 0; snprintf(msg, sizeof(msg), "%s has replaced you as chief executive.", c->tick); dsr_say(d, msg); }
}
static int dsr_piloted(const Dsr *d, const DsrCo *c) {      /* by whoever controls it, at the desk or not */
    int k = d->hum > 1 ? dsr_whose(d, c) : -1; if (k >= 0 && k != d->seat) return !d->seats[k].c_ceo[c - d->co] && (c->pilot ? c->pilot == 1 : d->seats[k].set[SET_AUTOPILOT]);
    return dsr_control(d, c) && !c->ceo && (c->pilot ? c->pilot == 1 : d->set[SET_AUTOPILOT]); }
static void dsr_pilotset(DsrCo *c) { c->growth = c->price > c->book ? 10 : 5; c->prod = 5; c->div = c->cash * 10 > c->book * c->shares ? 100 : 50; }
static void tr_fquarter(Dsr *d, long long *keep);
static void tr_fkeep(Dsr *d, const long long *keep);
static void dsr_quarter(Dsr *d) {
    long long keep[DSR_NFUT];
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->shares) continue;
        int aof = c->aof > 0 && (d->hum < 2 || dsr_control(d, c) || !dsr_people(d, c));      /* the assets a company offers are its owner's affair */
        if (c->ofq > 0 || aof) { c->ofq = 0; if (aof) c->aof = 0; snprintf(d->last, sizeof(d->last), "Your offer of %s lapsed unsold.", c->tick); dsr_note(d); }
        if (dsr_piloted(d, c)) dsr_pilotset(c);
        if (d->rules >= 3 && dsr_piloted(d, c) && c->div > dsr_divmax(d, c)) c->div = dsr_divmax(d, c);
        /* earnings reports pop up for companies you control; the switch keeps only the one on screen */
        if (!d->guest) dsr_bqwas[i] = c->bq;
        if (dsr_bqwas[i] && (i == d->pick || (!d->set[SET_NOEARN] && dsr_control(d, c)))) {
            long long ch = c->book - dsr_bqwas[i]; snprintf(d->last, sizeof(d->last), "EARNINGS: %s net worth %s %lld.%02lld a share.", c->tick, ch < 0 ? "down" : "up", (ch < 0 ? -ch : ch) / 100, (ch < 0 ? -ch : ch) % 100); dsr_note(d); }
        if (!d->guest) c->bq = c->book;
    }
    /* futures contracts end with the quarter. Gains are already in cash (marked daily); delivery moves the goods at today's price */
    tr_fquarter(d, keep);
    for (int k = 0; k < DSR_NFUT; k++) { long long n = d->fu[k]; if (!n) continue;
        long long q = (n < 0 ? -n : n) * dsr_contract(k);
        if (n > 0 && d->set[SET_TAKEDEL]) { long long v = q * d->ap[k]; dsr_cash(d, -v); dsr_since(d, &d->gsince[k], d->ah[k], q); d->ah[k] += q; d->gcost[k] += v; snprintf(d->last, sizeof(d->last), "Delivery taken: %lld units of %s.", q, dsr_kind[k].name); }
        else if (n < 0 && d->set[SET_MAKEDEL] && d->ah[k] > 0) { if (q > d->ah[k]) q = d->ah[k]; long long v = q * d->ap[k], basis = dsr_part(d, d->gcost[k], q, d->ah[k]); dsr_gain(d, v - basis, d->gsince[k]); d->gcost[k] -= basis; d->ah[k] -= q; d->cash += v; snprintf(d->last, sizeof(d->last), "Delivered %lld units of %s.", q, dsr_kind[k].name); }
        else snprintf(d->last, sizeof(d->last), "%s futures expire and settle in cash.", dsr_kind[k].name);
        d->fu[k] = 0; dsr_note(d);
    }
    tr_fkeep(d, keep);
    if (!d->guest) dsr_hquarter(d);
}
/* ---- the six-month industry projection (OURS). It runs a copy of the desk six months on with the month's own earnings rules:
 * company settings (and AutoPilot's quarterly changes), productivity built up, holdings, bonds, swaps and your pay. Prices of goods and
 * stock and the interest rate stay at today's. Luck (expansions that fail, subprime busts, underwriting) is taken at its average,
 * so single companies can turn out otherwise. pre3 and pre6 are pre-tax earnings for the whole company over 3 and 6 months. */
static void dsr_project(const Dsr *d, Dsr *t, long long *pre3, long long *pre6) {
    *t = *d;
    for (int i = 0; i < t->n; i++) pre3[i] = pre6[i] = 0;
    for (int m = 1; m <= 6; m++) {
        t->month++; dsr_demstep(t);
        for (int i = 0; i < t->n; i++) { DsrCo *c = &t->co[i]; if (!c->shares || c->kind == 3) continue;
            long long earn = c->kind ? 0 : dsr_opearn(t, c, 0), spend = (c->book * c->prod + 5000) / 10000, payout = (c->div + 6) / 12;
            c->eff += c->prod; if (c->eff > 720) c->eff = 720;
            if (c->kind) earn = dsr_opearn(t, c, dsr_finincome(t, c, 700) - (c->loan[3] > 0 ? c->loan[3] / 5 / 60 : 0));
            long long keep = earn - spend, got = 0, other = 0;      /* got: dividends on stock it owns; other: the rest, whole company */
            for (int j = 0; j < t->n; j++) if (c->own[j]) got += c->own[j] * t->co[j].div / 12;
            if (c->bonds) other += dsr_bondnet(t, c);
            if (c->swleft && t->swwait[i] > 0) t->swwait[i]--;
            else if (c->swleft) { other += dsr_swpay(t, c, 1); c->swleft--; }
            long long risk = c->growth > 0 ? (c->growth < 20 ? c->growth : 20) : 0, fail = (c->book * risk + 500) / 1000;      /* one month in ten, growth percent of book */
            long long wage = c->ceo ? (c->book + 500) / 1000 : 0, adv = c->adv * t->rate / 120000;
            long long pre = (keep - wage) * c->shares - c->book * c->shares * risk / 1000 + got + other - adv;
            if (m <= 3) pre3[i] += pre;
            pre6[i] += pre;
            c->book += dsr_after_tax(t, keep) - payout - fail - wage + (got + dsr_after_tax(t, other) - adv) / c->shares; if (c->book < 1) c->book = 1;
            c->sales += c->sales * (c->growth > 0 ? c->growth : 4) / 1200;
        }
        if (t->month % 3 == 0) for (int i = 0; i < t->n; i++) if (t->co[i].shares && dsr_piloted(t, &t->co[i])) dsr_pilotset(&t->co[i]);
    }
}
/* total assets, as Financial Profile 1 adds them up */
static long long dsr_assets(const DsrCo *c) { long long v = c->book * c->shares + c->bonds + c->reserve + c->dep; return c->kind && dsr_loans(c) > v ? dsr_loans(c) : v; }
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
    dsr_wire(d, d->last);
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
static long long dsr_over(const Dsr *d) { long long w = dsr_worth(d), line = w > 0 ? w * d->limit / 100 : 0; if (d->called && d->called - 1 < line) line = d->called - 1; return d->debt - line; }      /* called: what may still be owed after a rival's bank called the loan, and 1 */
static void dsr_raise(Dsr *d, long long got) { d->cash += got; long long pay = d->cash < d->debt ? d->cash : d->debt; d->debt -= pay; d->cash -= pay; }
static long long dsr_units(long long need, long long each, long long have) { long long q = each > 0 ? (need + each - 1) / each : have; return q < have ? q : have; }
static void dsr_optmargin(Dsr *d);
static void dsr_mgood(Dsr *d, int k) {      /* a forced sale of one good or government bond */
    char msg[128]; long long had = d->ah[k], q = dsr_units(dsr_over(d), d->ap[k] - d->ap[k] * d->fee / 1000, had), basis = dsr_part(d, d->gcost[k], q, had), got = dsr_proceeds(d, q, d->ap[k]);
    d->gcost[k] -= basis; dsr_gain(d, got - basis, d->gsince[k]); d->ah[k] -= q; dsr_raise(d, got);
    snprintf(msg, sizeof(msg), "Margin call: forced to sell %lld units of %s.", q, dsr_kind[k].name); dsr_say(d, msg);
}
static void dsr_solvency(Dsr *d) {
    if (!d->out) { dsr_ixmark(d); dsr_optmargin(d); }
    char msg[128];
    if (d->out) return;
    if (d->rules >= 3 && dsr_worth(d) < 0 && d->prepaid > 0) {      /* tax paid ahead is given back before anyone is called broke */
        long long back = d->prepaid; d->prepaid = 0; dsr_raise(d, back);
        snprintf(msg, sizeof(msg), "Emergency refund of prepaid income taxes: %lld.%02lld.", back / 100, back % 100); dsr_say(d, msg); }
    if (dsr_worth(d) >= 0) {
        if (dsr_over(d) <= 0) { d->mcall = 0; return; }
        if (d->prepaid > 0) {      /* as the real game does near ruin; anything still owed is billed at year end */
            long long back = d->prepaid; d->prepaid = 0; dsr_raise(d, back);
            snprintf(msg, sizeof(msg), "Emergency refund of prepaid income taxes: %lld.%02lld.", back / 100, back % 100); dsr_say(d, msg);
        }
        dsr_raise(d, 0);      /* cash first */
        int can = 0; for (int i = 0; i < d->n; i++) can |= d->co[i].held > 0 || d->co[i].mybonds > 0; for (int k = 0; k < DSR_NA; k++) can |= d->ah[k] > 0;
        if (d->ask && !d->set[SET_NOPOP] && !d->mcall && can && dsr_over(d) > 0) {      /* the player may choose what goes first; unanswered, the broker sells at the next settlement */
            d->mcall = 1; if (!d->guest) d->on = 0; dsr_say(d, "Margin call: the bank wants its overdraft covered."); snprintf(d->report, sizeof(d->report), "margin"); return; }
        long long sold = 0;
        if (d->mcall == 2) { sold = dsr_over(d); memset(d->fu, 0, sizeof(d->fu)); memset(d->fd, 0, sizeof(d->fd)); d->ixn = 0; for (int k = 0; k < DSR_NA && dsr_over(d) > 0; k++) if (d->ah[k] > 0) dsr_mgood(d, k); }
        if (d->ask) { d->mcall = 0; if (!d->set[SET_NOPOP] && can && dsr_over(d) + sold > 0) snprintf(d->report, sizeof(d->report), "margin"); }
        for (int n = 0; n < d->n && dsr_over(d) > 0; n++) {      /* largest holding first */
            int big = -1; for (int i = 0; i < d->n; i++) if (d->co[i].held > 0 && !dsr_halted(d, i) && (big < 0 || d->co[i].held * d->co[i].price > d->co[big].held * d->co[big].price)) big = i;
            if (big < 0) break;
            DsrCo *c = &d->co[big]; long long had = c->held, to = c->price, px = c->price, q = d->rules >= 10 ? or_raise(d, c, dsr_over(d), had) : dsr_units(dsr_over(d), c->price - c->price * d->fee / 1000, had), basis = dsr_part(d, c->paid, q, had); if (d->rules >= 10) px = or_sell(d, c, q, 2, &to);
            long long got = or_got(d, q, px); dsr_gain(d, got - basis, c->since); c->paid -= basis; c->held -= q; c->price = to; dsr_raise(d, got); if (!dsr_control(d, c)) c->ceo = 0;
            if (d->rules >= 10 && c->held && dsr_over(d) > 0) {      /* what is left is worth less now, so a little more must go: one headline for it all */
                long long first = had, sum = q * px; while (c->held && dsr_over(d) > 0) { long long m = or_raise(d, c, dsr_over(d), c->held), at = or_sell(d, c, m, 2, &to), cut = dsr_part(d, c->paid, m, c->held); dsr_gain(d, m * at - cut, c->since); c->paid -= cut; c->held -= m; c->price = to; sum += m * at; dsr_raise(d, m * at); }
                q = first - c->held; px = sum / q; if (!dsr_control(d, c)) c->ceo = 0; }
            snprintf(msg, sizeof(msg), "Margin call: forced to sell %lld%% of your %s at %lld.%02lld.", (q * 100 + had - 1) / had, c->tick, px / 100, px % 100); dsr_say(d, msg);
        }
        for (int k = 0; k < DSR_NA && dsr_over(d) > 0; k++) if (d->ah[k] > 0) dsr_mgood(d, k);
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
    if (d->rules >= 3) { for (int i = 0; i < d->n; i++) { loss -= d->co[i].adv; d->co[i].adv = 0; } memset(d->eso, 0, sizeof(d->eso)); }      /* the bank takes your advances (OURS) */
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i];
        if (c->ceo) { snprintf(msg, sizeof(msg), "Facing bankruptcy, you are fired as chief executive of %s.", c->tick); dsr_say(d, msg); }
        c->held = c->paid = c->mybonds = 0; c->ceo = 0; c->watched = 0; }
    memset(d->opt, 0, sizeof(d->opt)); memset(d->fu, 0, sizeof(d->fu)); memset(d->fd, 0, sizeof(d->fd)); d->ixn = 0; d->mcall = 0; memset(d->ah, 0, sizeof(d->ah)); memset(d->gcost, 0, sizeof(d->gcost));
    for (int i = 0; i < d->n; i++) d->co[i].shorted = d->co[i].sbasis = 0;
    dsr_say(d, "Unable to pay your debts, you leave the street with nothing.");
    if (loss > 0 && d->lender >= 0 && d->co[d->lender].shares > 0) {
        DsrCo *b = &d->co[d->lender]; b->book -= loss / b->shares; if (b->book < 1) b->book = 1;
        snprintf(msg, sizeof(msg), "%s takes a bad debt loss of %lld.%02lld on your loan.", b->tick, loss / 100, loss % 100); dsr_say(d, msg); }
    d->cash = d->debt = 0; d->out = 1; if (!d->guest) { d->on = 0; d->moves = 0; d->pending = 0; }
    if (d->hum > 1) { snprintf(msg, sizeof(msg), "%s is bankrupt and out of the game.", dsr_pname(d, d->seat)); dsr_tellall(d, msg); }
    snprintf(d->report, sizeof(d->report), "broke");      /* the notice; its OK opens the news story */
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
    long long mine = c->shares * 20 / 100, pub = (c->shares - c->held - dsr_botheld(c)) / 2 - dsr_othershort(d, c), m = mine < pub ? mine : pub;
    return m - c->shorted; }
static void dsr_cash(Dsr *d, long long v) { d->cash += v; if (d->cash < 0) { d->debt -= d->cash; d->cash = 0; } }
static void dsr_cover(Dsr *d, DsrCo *c, long long q) {      /* the price is already marked, so only the fee moves */
    if (q <= 0 || q > c->shorted) return;
    long long basis = dsr_part(d, c->sbasis, q, c->shorted), fee = q * c->price * d->fee / 1000;
    dsr_cash(d, -fee); d->st += basis - q * c->price - fee; c->sbasis -= basis; c->shorted -= q; }
/* a short bought back in the market: under rule 10 the buying lifts the price */
static void dsr_buyback(Dsr *d, DsrCo *c, long long q) {
    if (d->rules < 10) { dsr_cover(d, c, q); return; }
    if (q <= 0 || q > c->shorted) return;
    long long to, px = or_cover(c, q, &to), basis = dsr_part(d, c->sbasis, q, c->shorted);
    dsr_cash(d, (c->smark - px) * q); d->st += basis - q * px; c->sbasis -= basis; c->shorted -= q; dsr_cash(d, (c->smark - to) * c->shorted); c->price = c->smark = to; }
static void dsr_shorts(Dsr *d) {
    char msg[128];
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->shorted) continue;
        if (c->price != c->smark) { dsr_cash(d, (c->smark - c->price) * c->shorted); c->smark = c->price; }
        long long over = -dsr_shortroom(d, c);
        if (over > 0) { if (over > c->shorted) over = c->shorted; dsr_buyback(d, c, over);
            snprintf(msg, sizeof(msg), "Short squeeze: you had to buy back %lld %s.", over, c->tick); dsr_say(d, msg); } }
    for (int i = 0; i < d->n && !d->out; i++) { DsrCo *c = &d->co[i];
        long long step = c->shares / 100 ? c->shares / 100 : 1, done = 0;
        while (c->shorted && dsr_worth(d) * 3 < dsr_shortval(d)) { long long q = step < c->shorted ? step : c->shorted; dsr_buyback(d, c, q); done += q; }
        if (done) { snprintf(msg, sizeof(msg), "Margin call: forced to buy back %lld %s.", done, c->tick); dsr_say(d, msg); } }
}

/* LBO (reference game's help): a company you control buys its own stock from the public at 25% over market, one lot at a
 * time. Banks and insurers need an A rating. It may spend up to half its net worth in one go (our own limit). */
static const char *dsr_lbowhy(const Dsr *d, const DsrCo *c) {
    if (!dsr_control(d, c)) return "You need control: 20% and more than anyone.";
    if (c->kind && dsr_credit(c) < 100) return "A bank or insurer needs an A rating to buy back stock.";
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
/* rule 3: a company pays for a block what you would: over 5% is an offer to all holders, above the market */
static int tr_tender(const Dsr *d, int b, long long q);
static long long dsr_cpx(const Dsr *d, const DsrCo *B, long long q) { if (d->rules >= 10) return tr_tender(d, (int)(B - d->co), q) ? or_tender(d, B, 0, q) : or_open(d, B, q); return d->rules >= 3 ? dsr_offerpx(B, q, d->level) : B->price; }
/* the most of B, up to most, that A's cash pays for */
static long long dsr_cmost(const Dsr *d, const DsrCo *A, const DsrCo *B, long long most) {
    long long lo = 0, hi = most > 0 ? most : 0; while (lo < hi) { long long m = lo + (hi - lo + 1) / 2; if (or_cost(d, m, dsr_cpx(d, B, m)) <= A->cash) lo = m; else hi = m - 1; } return lo; }
static const char *dsr_cbuywhy(const Dsr *d, int a, int b) {
    if (a < 0) return "Select a company you control first, then the one to buy.";
    const DsrCo *A = &d->co[a], *B = &d->co[b];
    if (B->held + dsr_botheld(B) + d->lot > B->shares) return "No shares are on offer.";
    if (A->cash < or_cost(d, d->lot, dsr_cpx(d, B, d->lot))) return "The buying company has not the cash.";
    return 0; }
/* what company a paid for its stock in b. Call before own[] changes; stock that went some other way is forgotten when it buys again */
static void dsr_oadd(Dsr *d, int a, int b, long long cost) { if (!d->co[a].own[b]) d->obas[a][b] = 0; d->obas[a][b] += cost; }
static void dsr_ocut(Dsr *d, int a, int b, long long q) { if (d->co[a].own[b] > 0) d->obas[a][b] -= d->obas[a][b] * q / d->co[a].own[b]; }
static void dsr_coffer(Dsr *d, int a, int b) {      /* the premium is a loss to the buyer; the price goes half way up (OURS), and dsr_marks gives that rise to every company holding the stock */
    DsrCo *A = &d->co[a], *B = &d->co[b]; long long q = d->lot, px = dsr_cpx(d, B, q), fee = d->rules >= 10 ? 0 : q * px * d->fee / 1000;
    dsr_cocash(A, -or_cost(d, q, px)); A->book -= (fee + q * (px - B->price)) / A->shares; if (A->book < 1) A->book = 1;
    dsr_oadd(d, a, b, or_cost(d, q, px)); A->own[b] += q; B->corp += q; B->omark = B->price; if (d->rules >= 10) B->price = or_half(B, or_bp(B, q), px); else B->price += (px - B->price) / 2; }
static void dsr_cbuy(Dsr *d, int a, int b) {
    if (d->rules >= 3) { dsr_coffer(d, a, b); return; }
    DsrCo *A = &d->co[a], *B = &d->co[b]; long long fee = d->lot * B->price * d->fee / 1000;
    dsr_oadd(d, a, b, dsr_cost(d, d->lot, B->price));
    dsr_cocash(A, -dsr_cost(d, d->lot, B->price)); A->book -= fee / A->shares; A->own[b] += d->lot; B->corp += d->lot; B->omark = B->price; }
static void dsr_csell(Dsr *d, int a, int b) {
    DsrCo *A = &d->co[a], *B = &d->co[b]; long long q = A->own[b] < d->lot ? A->own[b] : d->lot, fee = q * B->price * d->fee / 1000;
    if (d->rules >= 10) { long long to, px = or_sell(d, B, q, 0, &to); dsr_ocut(d, a, b, q); dsr_cocash(A, q * px); A->book -= q * (B->price - px) / A->shares; if (A->book < 1) A->book = 1; A->own[b] -= q; B->corp -= q; B->omark = B->price; B->price = to; return; }
    dsr_ocut(d, a, b, q);
    dsr_cocash(A, q * B->price - fee); A->book -= fee / A->shares; A->own[b] -= q; B->corp -= q; }
/* greenmail: the company you control (a) buys back its own stock from a company you do not control (h), 25% over market */
static const char *dsr_greenwhy(const Dsr *d, int a, int h) {
    if (a < 0) return "Select a company you control first, then the holder.";
    const DsrCo *A = &d->co[a];
    if (dsr_control(d, &d->co[h]) || d->co[h].own[a] <= 0) return "That company holds none of its stock, or is yours.";
    if (A->kind && dsr_credit(A) < 100) return "A bank or insurer needs an A rating to buy back stock.";
    long long q = d->co[h].own[a] < d->lot ? d->co[h].own[a] : d->lot;
    if (A->shares <= q || q * A->price * 125 / 100 > A->cash) return "The company cannot afford that.";
    return 0; }
static void dsr_green(Dsr *d, int a, int h) {
    DsrCo *A = &d->co[a], *H = &d->co[h]; long long q = H->own[a] < d->lot ? H->own[a] : d->lot, pay = q * A->price * 125 / 100;
    A->book = (A->book * A->shares - pay) / (A->shares - q); if (A->book < 1) A->book = 1; A->shares -= q; dsr_cocash(A, -pay);
    dsr_ocut(d, h, a, q);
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
/* RULE 8 (new games since 2026-12-30): fees, votes and what is left afterwards as the reference works them out.
 *   fees     0.6 percent of the target's market value, or 0.3 percent of both together when the buyer is the smaller one; at most about 100 M, which is
 *            a dollar a share on its standard company, so a dollar on each of our standard number; less the part of the target the buyer holds already.
 *   votes    dsr_mergeno: how many of the public vote against. A buyer much smaller than its target, one without a year of earnings behind it, a low
 *            premium and a very poor credit rating all cost votes. A company nobody controls votes yes from a premium of 20 to 74 percent, each its own.
 *   after    a merger ordered by a player leaves the buyer's stock at 0.80 to 1.05 of its price, by chance; between other companies it stays as it was.
 * OURS: which chance falls when. Ours holds for a year, for one pair of companies, so asking again the next day is no new throw. */
static unsigned long long dsr_mergedice(const Dsr *d, int a, int b, int what) { return dsr_mix((unsigned long long)d->seed * 6700417ULL + (unsigned long long)(d->month / 12) * 1000003ULL + (unsigned long long)a * 8191ULL + (unsigned long long)b * 131071ULL + (unsigned long long)what * 524287ULL); }
static long long dsr_mergefee(const Dsr *d, int a, int b) {
    const DsrCo *A = &d->co[a], *B = &d->co[b]; long long av = A->price * A->shares, bv = B->price * B->shares; if (d->rules < 8) return bv / 100;
    long long fee = av < bv ? (av + bv) / 1000 * 3 : bv / 1000 * 6, top = d->shares * 100; if (fee > top) fee = top * (90 + (long long)(dsr_mergedice(d, a, b, 1) % 21)) / 100;
    return B->shares ? fee / 100 * (100 - A->own[b] * 100 / B->shares) : fee; }
static int dsr_weak(const DsrCo *c);
static int dsr_mergeno(const Dsr *d, int a, int b, int prem) {
    const DsrCo *A = &d->co[a], *B = &d->co[b]; long long av = A->price * A->shares, bv = B->price * B->shares; int no = 10 + (int)(dsr_mergedice(d, a, b, 2) % 30);
    if (av < bv * 45 / 100) no += 55;
    if (av < bv * 30 / 100) no += 10;
    if (av < bv * 15 / 100) no += 15;
    no = no * 8 / 10;      /* its figure for companies of the same country, at home */
    if (no < 50 && A->born >= 0 && d->month - A->born < 12) no += 30;
    if (prem < 5) no += 75; else if (prem < 25) no += 50 - prem + (int)(dsr_mergedice(d, a, b, 3) % 15); else if (prem <= 40) no += (45 - prem) / 2; else no += (int)(dsr_mergedice(d, a, b, 4) % 12);
    if (no < 5) no = 1 + (int)(dsr_mergedice(d, a, b, 5) % 5);
    if (dsr_control(d, B)) no = no * 6 / 10;
    if (dsr_weak(A)) no = 90 + (int)(dsr_mergedice(d, a, b, 6) % 7);
    return no > 99 ? 99 : no; }
/* a player's merger is done: what the market makes of it */
static void dsr_mergeafter(Dsr *d, int a, int b) { if (d->rules < 8) return; DsrCo *A = &d->co[a]; A->price = A->price * (800 + (long long)(dsr_mergedice(d, a, b, 7 + d->month % 12) % 251)) / 1000; if (A->price < 1) A->price = 1; }
static long long dsr_mergenew(const Dsr *d, int a, int b, int prem) { return (d->co[b].shares - d->co[a].own[b]) * d->co[b].price * (100 + prem) / 100 / d->co[a].price; }
/* percent of the target's shares voting for */
static int dsr_mergevote(const Dsr *d, int a, int b, int prem) {
    const DsrCo *B = &d->co[b]; if (!B->shares) return 0;
    long long pub = B->shares - B->held - dsr_botheld(B), yes = B->held; int pp = 45 + prem / 2; if (pp > 95) pp = 95; if (d->rules >= 8) pp = 100 - dsr_mergeno(d, a, b, prem);
    for (int j = 0; j < d->n; j++) { long long q = d->co[j].own[b]; if (!q) continue; yes += j == a || dsr_control(d, &d->co[j]) ? q : d->rules >= 8 ? (prem >= 20 + (int)(dsr_mergedice(d, j, b, 8) % 55) ? q : 0) : prem >= 50 ? q : prem >= 20 ? q / 2 : 0; }
    if (pub > 0) yes += pub * pp / 100;
    return (int)(yes * 100 / B->shares);
}
/* the two companies' share of their industry's sales together, 0 if they are in different industries */
/* what all the companies of the one who controls the buyer have of the industry, without the target. Under rule 8 only */
static long long dsr_mergemine(const Dsr *d, int a, int b) {
    long long mine = 0; int ours = dsr_control(d, &d->co[a]);
    for (int j = 0; j < d->n; j++) if (j != b && d->co[j].shares && !d->co[j].kind && !strcmp(d->co[j].ind, d->co[b].ind) && (j == a || (ours && dsr_control(d, &d->co[j])))) mine += d->co[j].sales;
    return mine; }
static int dsr_mergeshare(const Dsr *d, int a, int b) {
    if (strcmp(d->co[a].ind, d->co[b].ind)) return 0;
    long long all = 0; for (int j = 0; j < d->n; j++) if (d->co[j].shares && !d->co[j].kind && !strcmp(d->co[j].ind, d->co[a].ind)) all += d->co[j].sales;
    return all ? (int)(((d->rules >= 8 ? dsr_mergemine(d, a, b) : d->co[a].sales) + d->co[b].sales) * 100 / all) : 0;
}
/* the most the government allows, in percent of the industry. Rule 8, as the reference does it: 55; just under 60 while the buyer's side has under a fifth
 * without the target; and one time in eight a milder office: 68 to 72 while the buyer's side has under 38 to 43. The law firm in Settings has no part in it. */
static int dsr_trustlimit(const Dsr *d, int a, int b, int m) {      /* m: percent of the industry held before; a: who buys, -1 is you */
    if (d->rules >= 8) { if (dsr_mergedice(d, a, b, 9) % 8 == 2) return m < 38 + (int)(dsr_mergedice(d, a, b, 10) % 6) ? 67 + (int)(dsr_mergedice(d, a, b, 11) % 5) : 55; return m < 20 ? 59 : 55; }
    return d->set[SET_LAW] == 0 ? 65 : d->set[SET_LAW] == 2 ? 40 : 50; }
static int dsr_mergelimit(const Dsr *d, int a, int b) {
    long long all = 0; if (d->rules >= 8) for (int j = 0; j < d->n; j++) if (d->co[j].shares && !d->co[j].kind && !strcmp(d->co[j].ind, d->co[b].ind)) all += d->co[j].sales;
    return dsr_trustlimit(d, a, b, all ? (int)(dsr_mergemine(d, a, b) * 100 / all) : 0); }
/* why it cannot even be proposed: no fees */
static const char *dsr_mergewhy(const Dsr *d, int a, int b, int prem) {
    if (a < 0) return "Select a company you control first, then the target.";
    const DsrCo *A = &d->co[a], *B = &d->co[b];
    if (A->kind || B->kind) return "The government blocks stock mergers of banks and insurers.";
    if (A->own[b] >= B->shares) return "It already owns all of it.";
    if (A->corp && B->own[a]) return "They own stock in each other.";
    if (prem < 5 || prem > 100 || A->price <= 0) return "No such offer can be made.";
    if (dsr_control(d, B) && (prem < 20 || prem > 35)) return "You control the target: only a fair offer, near 25 or 30 percent.";
    if (A->cash < dsr_mergefee(d, a, b)) return "The buying company cannot pay the merger fees.";
    return 0; }
/* why a proposed merger fails, and what part of the fees is still paid */
static const char *dsr_mergefail(const Dsr *d, int a, int b, int prem, int *part) {
    const DsrCo *A = &d->co[a], *B = &d->co[b]; *part = 40;
    if (B->book < 100) return "your shareholders block it: the target is near bankruptcy";
    if (d->rules < 8 && A->price * 100 < A->book * 40) return "the target's shareholders will not take stock of so poor a credit";
    if (dsr_mergevote(d, a, b, prem) <= 50) return "the target's shareholders vote it down";
    *part = 60;
    if (dsr_mergeshare(d, a, b) > dsr_mergelimit(d, a, b)) return "the government stops it for antitrust";
    *part = 100; return 0; }
static void dsr_restcover(Dsr *d, int i, int b);
static void dsr_merge(Dsr *d, int a, int b, int prem) {
    DsrCo *A = &d->co[a], *B = &d->co[b]; long long rest = B->shares - A->own[b], nw = dsr_mergenew(d, a, b, prem), out = rest > 0 ? rest : 1;
    long long mine = B->held * nw / out; if (mine && !A->held) A->since = d->month;
    if (d->rules >= 3 && mine && A->held) A->since = (long long)(((__int128)A->since * A->held + (__int128)B->since * mine) / (A->held + mine));      /* stock taken in exchange keeps its age */
    dsr_othermerge(d, a, b, nw, out);
    A->held += mine; A->paid += B->paid * (B->held ? 1 : 0); B->held = B->paid = 0;
    for (int k = 0; k < DSR_BOTS; k++) { A->bot[k] += B->bot[k] * nw / out; B->bot[k] = 0; }
    for (int i = 0; i < d->n; i++) if (i != a && d->co[i].own[b]) { dsr_oadd(d, i, a, d->obas[i][b]); d->obas[i][b] = 0; }      /* the cost carries into the new stock, as yours does */
    dsr_oadd(d, a, b, rest * B->price);
    for (int i = 0; i < d->n; i++) if (i != a && d->co[i].own[b]) { long long got = d->co[i].own[b] * nw / out; d->co[i].own[a] += got; A->corp += got; d->co[i].own[b] = 0; }
    A->book = (A->book * A->shares + rest * B->price) / (A->shares + nw); if (A->book < 1) A->book = 1; A->shares += nw;
    A->own[b] = B->shares; B->corp = B->shares; B->omark = B->price; B->ceo = 0; dsr_others(d, dsr_restcover, b, 0); }
/* ---- takeover bids for a company you control (added 2026-12-28, after a play of the reference: trading halts, a premium is
 * offered in the bidder's stock, you vote about a month later, and your cost basis carries into the new stock with no tax).
 * OURS: the chance is one month in BIDS (24) for each company you control, the premium is 20 to 35 percent, the bidder is worth at
 * least as much as the target, the public votes as in a merger, a vote you do not cast counts as no, and a year between bids. */
static long long dsr_today(const Dsr *d) { return d->month * 30 + d->day; }
static int dsr_bidder(const Dsr *d, int b, int prem, unsigned long long r) {
    const DsrCo *B = &d->co[b];
    for (int k = 0; k < d->n; k++) { int a = (int)((r + (unsigned long long)k) % (unsigned long long)d->n); const DsrCo *A = &d->co[a];
        if (a == b || !A->shares || A->kind == 3 || dsr_people(d, A) || A->price * A->shares < B->price * B->shares) continue;
        if (dsr_mergewhy(d, a, b, prem) || dsr_mergeshare(d, a, b) > dsr_mergelimit(d, a, b)) continue;
        return a; }
    return -1; }
static void dsr_bid_start1(Dsr *d) {
    if (d->bid_co || d->out || d->bids <= 0 || d->month < d->bid_next) return;
    for (int b = 0; b < d->n; b++) { DsrCo *B = &d->co[b];
        if (!B->shares || B->kind || B->held <= 0 || !dsr_control(d, B)) continue;
        unsigned long long r = dsr_mix((unsigned long long)d->seed * 424243ULL + (unsigned long long)d->month * 7919ULL + (unsigned long long)b);
        if (r % (unsigned long long)d->bids) continue;
        int prem = 20 + (int)((r >> 24) % 16), a = dsr_bidder(d, b, prem, r >> 40); if (a < 0) continue;
        d->bid_co = b + 1; d->bid_by = a; d->bid_prem = prem; d->bid_vote = 0; d->bid_due = dsr_today(d) + 30;
        char msg[128]; snprintf(msg, sizeof(msg), "%s bids for %s at %d%% over, in its stock. %s trading halts.", d->co[a].tick, B->tick, prem, B->tick); dsr_say(d, msg);
        snprintf(d->report, sizeof(d->report), "bid");
        return; }
}
static void dsr_bid_start(Dsr *d) {      /* one bid at a time, whoever's company it is for */
    if (d->hum < 2) { dsr_bid_start1(d); return; } if (d->bid_co) return;
    int me = d->seat; for (int k = 0; k < d->hum && !d->bid_co; k++) { dsr_sit(d, k); dsr_bid_start1(d); if (d->bid_co) d->bid_seat = k; } dsr_sit(d, me); }
/* percent of the target voting yes; mine = how your stock, and that of companies you control, votes */
static int dsr_bidtally(const Dsr *d, int mine) {
    int b = d->bid_co - 1, a = d->bid_by; const DsrCo *B = &d->co[b]; if (b < 0 || !B->shares) return 0;
    long long yours = B->held, theirs = d->co[a].own[b]; int pp = 45 + d->bid_prem / 2;
    for (int j = 0; j < d->n; j++) if (j != a && dsr_control(d, &d->co[j])) yours += d->co[j].own[b];
    long long rest = B->shares - yours - theirs; if (rest < 0) rest = 0;
    return (int)((theirs + rest * pp / 100 + (mine == 1 ? yours : 0)) * 100 / B->shares); }
static void dsr_bid_vote1(Dsr *d) {
    if (!d->bid_co || dsr_today(d) < d->bid_due) return;
    int b = d->bid_co - 1, a = d->bid_by, prem = d->bid_prem; DsrCo *A = &d->co[a], *B = &d->co[b]; char msg[128];
    int yes = dsr_bidtally(d, d->bid_vote) > 50;
    d->bid_co = 0; d->bid_next = d->month + 12; if (!strcmp(d->report, "bid")) d->report[0] = 0;
    if (!A->shares || !B->shares || dsr_control(d, A) || dsr_mergewhy(d, a, b, prem)) { snprintf(msg, sizeof(msg), "The bid for %s lapses. Trading resumes.", B->tick); dsr_say(d, msg); return; }
    long long fee = dsr_mergefee(d, a, b) * (yes ? 100 : 40) / 100;
    dsr_cocash(A, -fee); A->book -= fee / A->shares; if (A->book < 1) A->book = 1;
    if (!yes) { snprintf(msg, sizeof(msg), "%s's bid for %s is voted down. Trading resumes.", A->tick, B->tick); dsr_say(d, msg); return; }
    long long had = A->held, got, since = B->since;      /* no sale, so no tax: cost and holding date carry over */
    dsr_merge(d, a, b, prem); got = A->held - had; if (!had && got) A->since = since;
    dsr_shorts(d); dsr_cover(d, B, B->shorted);
    snprintf(msg, sizeof(msg), "%s takes over %s. You get %lld %s shares at your old cost.", A->tick, B->tick, got, A->tick); dsr_say(d, msg);
}
static void dsr_bid_vote(Dsr *d) { if (d->hum < 2 || !d->bid_co) { dsr_bid_vote1(d); return; } int me = d->seat; dsr_sit(d, d->bid_seat); dsr_bid_vote1(d); dsr_sit(d, me); }      /* settled in the name of the one it was for */
/* rows that would trade or reshape the halted stock */
static int dsr_haltrow(const Dsr *d, const char *row) {
    static const char *const one[] = {"BUY", "SELL", "SHORT", "COVER", "OSTOCK", "OFFER", "SPLIT", "LIQUIDATE", "XDIV", "LBO", "SPIN", "TFLIQ", "OPT", "OPTW", "TBUY", "TSELL", "OPTN"}, *const two[] = {"CTRD", "CBUY", "CSELL", "GREEN", "MERGE", "CWRITE", "CBACK", "COPT"};
    if (!d->bid_co) return 0;
    if (dsr_corphalt(d, row)) return 1;
    const char *t = d->co[d->bid_co - 1].tick; char v[12] = "", x[12] = "", y[12] = ""; int n;
    if (sscanf(row, "OPTX|%d", &n) == 1 || sscanf(row, "OPTE|%d", &n) == 1 || sscanf(row, "OPTS|%d", &n) == 1) return n >= 0 && n < DSR_NOPT && d->opt[n].on && d->opt[n].co == d->bid_co - 1;
    if (sscanf(row, "ESOX|%d", &n) == 1) return n >= 0 && n < DSR_NESO && d->eso[n].on && d->eso[n].co == d->bid_co - 1;
    if (sscanf(row, "%11[A-Z]|%11[^|\r\n]|%11[^|\r\n]", v, x, y) < 2) return 0;
    for (int k = 0; k < (int)(sizeof(one) / sizeof(one[0])); k++) if (!strcmp(v, one[k])) return !strcmp(x, t);
    for (int k = 0; k < (int)(sizeof(two) / sizeof(two[0])); k++) if (!strcmp(v, two[k])) return !strcmp(x, t) || !strcmp(y, t);
    return 0; }
/* A very high price splits itself, for companies you do not run (yours you split yourself, Misc menu). OURS: from 200.00 a
 * share, checked each quarter, so that the new price is near 50.00, at most 10 for 1. */
static void dsr_autosplit(Dsr *d) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; long long n = c->price / 5000; if (n > 10) n = 10;
        if (c->price < 20000 || c->kind == 3 || dsr_halted(d, i) || dsr_people(d, c) || !dsr_cansplit(c, n)) continue;
        dsr_split(d, i, n); char msg[128]; snprintf(msg, sizeof(msg), "%s splits %lld for 1.", c->tick, n); dsr_say(d, msg); }
}
/* A trade that moves the price is quoted first. v is "buy-<pct>" or "sell-<pct>"; returns 'b', 's', or 0 when the trade is
 * at the market (or cannot be made, so that the plain move says why). "buyn-<shares>" and "selln-<shares>" are typed counts. */
static int dsr_quote(const Dsr *d, const char *v, long long *q, long long *px) {
    const DsrCo *c = &d->co[d->pick]; int pct; long long n; *q = 0; *px = c->price;
    if (dsr_halted(d, d->pick)) return 0;
    if (sscanf(v, "buyn-%lld", &n) == 1) { if (n <= 0 || n > c->shares - c->held - dsr_botheld(c)) return 0; *q = n; *px = dsr_offerpx(c, n, d->level); return *px > c->price && d->cash >= dsr_cost(d, n, *px) ? 'b' : 0; }
    if (sscanf(v, "selln-%lld", &n) == 1) { if (n <= 0 || n > c->held) return 0; *q = n; *px = dsr_sellpx(c, n); return *px < c->price ? 's' : 0; }
    if (sscanf(v, "buy-%d", &pct) == 1) { *q = dsr_buyqty(d, c, pct); *px = dsr_offerpx(c, *q, d->level); return *q > 0 && *px > c->price && d->cash >= dsr_cost(d, *q, *px) ? 'b' : 0; }
    if (sscanf(v, "sell-%d", &pct) == 1) { *q = c->held * pct / 100; *px = dsr_sellpx(c, *q); return *q > 0 && *px < c->price ? 's' : 0; }
    return 0; }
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
    dsr_otherspin(d, p, s, q, value, whole, 0);
    for (int b = 0; b < DSR_BOTS; b++) S->bot[b] += q * P->bot[b] / P->shares;
    for (int i = 0; i < d->n; i++) if (i != p && i != s && d->co[i].own[p]) { long long part = whole > value ? d->obas[i][p] * value / whole : d->obas[i][p]; dsr_oadd(d, i, s, part); d->obas[i][p] -= part; }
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
    d->hdue[a] += d->hdue[b]; d->hdue[b] = 0; dsr_drawmove(d, a, b);
    A->cash += B->cash; A->adv += B->adv; B->adv = 0; A->taxloss += B->taxloss;
    for (int j = 0; j < d->n; j++) if (j != a && B->own[j]) dsr_oadd(d, a, j, d->obas[b][j]);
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
   base is one lot (or the least allowed); whole is what a quarter, half and all are taken of.
   amt 5 is a TYPED number (d->typed): it is returned as typed, never raised or cut here, and each caller refuses one
   that passes its limit. The number is in the action's own unit: shares, units of goods, contracts, or money as the
   desk shows it (callers of money moves use dsr_sum). The 999999999 ceiling is ours. */
#define DSR_TYPED_MAX 999999999LL
static long long dsr_amount(const Dsr *d, long long base, long long whole) {
    if (d->amt == 5) return d->typed;
    if (d->amt == 0) return base; if (d->amt == 1) return base * 10;
    long long v = whole * (d->amt == 2 ? 25 : d->amt == 3 ? 50 : 100) / 100; return v > base ? v : base; }
static long long dsr_sum(const Dsr *d, long long base, long long whole) { return d->amt == 5 ? d->typed * 100 : dsr_amount(d, base, whole); }      /* money, in cents */
/* the size of a company's order in another company's stock */
static long long dsr_corder(const Dsr *d, int a, int b, int buy) {
    if (d->amt == 5) return d->typed;
    if (a < 0 || b < 0) return d->lot; const DsrCo *A = &d->co[a], *B = &d->co[b]; long long most = buy ? B->shares - B->held - dsr_botheld(B) : A->own[b];
    if (buy) { long long one = B->price + B->price * d->fee / 1000; if (one > 0 && A->cash / one < most) most = A->cash / one; }
    if (buy && d->rules >= 3) most = dsr_cmost(d, A, B, B->shares - B->held - dsr_botheld(B));
    long long q = dsr_amount(d, d->lot, most); return q > most && most >= d->lot ? most : q; }
static int dsr_gameover(const Dsr *d) { return d->years > 0 && d->month >= d->years * 12LL; }
static int dsr_stays(const char *ln) {
    static const char *const ok[] = {"NEW", "REFUSED|", "SET|", "SIZE|", "LOOK|", "SWEEP|", "VIEW|", "FILT|", "FCHK|", "FLIM|", "CUR|", "REPORT|", "SAVED|", "PRINTED|", "LOADED|", "PICK|", "INDG|", "NEWIND|", "NEWCAP|", "LAND|", "WHO|", "SPEED|", "CLOCK|off", "ECON|", "WORLD|", "WFLAT|", "WGOOD|", "SETUP|", "GAME|", "AMT|", "EVENTS|", "DEMAND|", "SEED|", "INDGX|", "HEDGE|", "TRUST|", "HUMANS|", "SEATS|", "VIEWP|", "SETMODE|", "CUSTOM|", "CWEIGHT|", "TEACH|"};
    for (int k = 0; k < (int)(sizeof(ok) / sizeof(ok[0])); k++) if (!strncmp(ln, ok[k], strlen(ok[k]))) return 1;
    return 0;
}
/* A turn is NOT a month. Time is days, moved by the ticker at the Settings speed. Ending a turn lets each computer
   player move, and a day passes for each (the real game moved a day or two while the others played). */
static void dsr_passdesk(Dsr *d);
static void dsr_turn(Dsr *d) {
    if (d->hum > 1) { dsr_passdesk(d); return; }
    dsr_bots(d);
    for (int b = 0; b < (d->nbots > 0 ? d->nbots : 1); b++) { int was = d->mcall; if (d->day >= 29) dsr_month(d); else dsr_day(d); if (d->mcall == 1 && !was) break; }      /* the game waits at a margin call */
    d->turns++; d->moves = 0;
}

/* time alone can use up the turn */
/* rule 3: the turn moved prices, so shorts and company holdings show today's figures now, not at the next press */
static void dsr_remark(Dsr *d) {
    if (d->rules < 3) return;
    char keep[sizeof(d->last)]; memcpy(keep, d->last, sizeof(keep)); dsr_esocheck(d); dsr_marks(d); if (!d->out) dsr_shorts(d); memcpy(d->last, keep, sizeof(keep)); }
static void dsr_timeout(Dsr *d) {
    if (d->max_moves > 0 && !d->out && d->moves >= d->max_moves) { dsr_note(d); dsr_turn(d); if (d->hum < 2) snprintf(d->last, sizeof(d->last), "Time ran out. Your turn is over."); dsr_remark(d); }
}

/* a move you made uses one transaction; the last one ends your turn. A refused row leaves no message and costs nothing. */
static void dsr_settle(Dsr *d) {
    dsr_esocheck(d);      /* a resignation or a sale can end unvested options at once */
    dsr_marks(d); if (!d->out) dsr_shorts(d);
    if (!d->pending) return;
    d->pending = 0;
    if (!d->last[0]) { memcpy(d->last, d->held_note, sizeof(d->last)); return; }
    if (d->max_moves > 0 && ++d->moves >= d->max_moves) { dsr_note(d); dsr_turn(d); if (d->hum < 2) snprintf(d->last, sizeof(d->last), "No transactions left. Your turn is over."); dsr_remark(d); }
}


static void dsr_ctsell(Dsr *d, int a);
static void dsr_ctmove(Dsr *d, int a, int b);
static void dsr_ctmonth(Dsr *d);
static void dsr_cbsync(Dsr *d);
static void dsr_cbmonth(Dsr *d);
static void dsr_cbmove(Dsr *d, int from, int to);
static long long cb_all(const Dsr *d, int b);
static long long cb_value(const Dsr *d, int a);
static void at_month(Dsr *d);
static void at_reset(Dsr *d);
#include "dsr_corp.h"
#include "dsr_cotr.h"
#include "dsr_suit.h"
#include "dsr_cobond.h"
/* events.pdl: the world news rows. No file, or EVENTS | 0 in companies.pdl: no events and the old tax rules. */
static void dsr_evload(const char *pkg, Dsr *d) {
    static const char *const fxname[DSR_NEF] = {"rate", "oil", "gold", "silver", "wheat", "corn", "growth", "debt", "spend", "revenue", "loans"};
    char path[4096], ln[256], key[12], what[20]; int a, b;
    snprintf(path, sizeof(path), "%s/events.pdl", pkg); FILE *f = d->ev_no ? NULL : fopen(path, "r"); if (!f) return;
    while (fgets(ln, sizeof(ln), f)) {
        dsr_trim(ln);
        if (sscanf(ln, "TIMING | %d | %d | %d", &d->ev_gap, &d->ev_chance, &d->ev_max) == 3) continue;
        if (sscanf(ln, "TAXRAISE | %d | %d | %d | %d | %d | %d | %d", &d->tp_debt, &d->tp_deficit, &d->tp_corp, &d->tp_cg, &d->tp_corpmax, &d->tp_cgmax, &d->tp_years) == 7) continue;
        if (sscanf(ln, "TAXCUT | %d", &d->tp_cdebt) == 1) continue;
        if (d->n_ev < DSR_NEV) { DsrEv *e = &d->ev[d->n_ev];
            if (sscanf(ln, "EVENT | %11[^ |] | %d | %d | %71[^|]| %71[^|]", e->key, &e->weight, &e->months, e->head, e->end) == 5) { dsr_trim(e->head); for (int k = EF_OIL; k <= EF_CORN; k++) e->fx[k] = 100; if (e->weight >= 0 && e->months > 0) d->n_ev++; continue; } }
        int fx = sscanf(ln, "FX | %11[^ |] | %19[^ |] | %d", key, what, &a) == 3, ind = !fx && sscanf(ln, "IND | %11[^ |] | %19[^|]| %d", key, what, &b) == 3;
        if (!fx && !ind) continue;
        dsr_trim(what);
        for (int i = 0; i < d->n_ev; i++) { DsrEv *e = &d->ev[i]; if (strcmp(e->key, key)) continue;
            if (ind && e->n_ind < DSR_NEVIND) { snprintf(e->ind[e->n_ind], sizeof(e->ind[0]), "%s", what); e->ind_pm[e->n_ind++] = b; }
            if (fx) for (int k = 0; k < DSR_NEF; k++) if (!strcmp(what, fxname[k])) e->fx[k] = a; }
    }
    fclose(f);
    d->ev_ok = d->n_ev > 0;
}

/* What a bank or insurer has left beside its cash, loans, stock, goods and bonds, so its sheet adds up: above zero it is parked short term (it earns the short
   rate, see dsr_earn), below zero it is owed to other banks. Free cash is the same c->cash that Most Cash lists and that it can spend. */
static long long dsr_parked(const Dsr *d, const DsrCo *c) {
    int a = (int)(c - d->co); long long v = c->bonds + c->reserve + c->dep + c->book * (c->shares > 0 ? c->shares : d->shares) - dsr_loans(c) - (c->cash > 0 ? c->cash : 0) - cb_value(d, a);
    for (int j = 0; j < d->n; j++) v -= c->own[j] * d->co[j].price;
    for (int k = 0; k < DSR_NA; k++) v -= d->cg[a][k] * d->ap[k];
    return v; }
#include "dsr_more.h"
#include "dsr_bonds.h"
#include "dsr_trade.h"
#include "dsr_people.h"
#include "dsr_custom.h"      /* custom mode: the computer players choose with brain_op. Never deleted (owner's rule) */
#ifdef DSR_RESUME      /* only the test players (dsr_player_op.c): go on from the rows read last time, not from the first. They compare it with a full reading */
#include "dsr_resume.h"
#endif
static int dsr_load(const char *pkg, Dsr *d) {
    char path[4096], ln[256], verb[8], tick[12]; long long qty, cents;
    static DsrSeat *room[4]; static int turn; turn = (turn + 1) % 4; if (!room[turn]) room[turn] = malloc(sizeof(DsrSeat) * DSR_SEATS); if (!room[turn]) return 0;      /* four desks can be read at once in one program */
#ifdef DSR_RESUME
    long done = dsr_resume(pkg, d, room[turn]); FILE *f; if (done > 0) { snprintf(path, sizeof(path), "%s/state/ledger.txt", pkg); f = fopen(path, "rb"); if (!f) return 0; fseek(f, done, SEEK_SET); goto rows; }
#endif
    memset(room[turn], 0, sizeof(DsrSeat) * DSR_SEATS); memset(d, 0, sizeof(*d)); d->seats = room[turn]; d->hum = 1; d->lot = 100; d->step = 100000; d->near = 100; d->limit = 100; d->speed = 50; d->mid = 1; d->look = 1; d->set[SET_LAW] = 1; d->shares = 1000; d->max_moves = 5; d->nbots = d->nbots0 = DSR_NPC0; d->su_bots = -1; d->level = 1; d->bids = 24;
    snprintf(path, sizeof(path), "%s/companies.pdl", pkg);
#ifdef DSR_RESUME
    f = fopen(path, "r"); if (!f) return 0;
#else
    FILE *f = fopen(path, "r"); if (!f) return 0;
#endif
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
        if (sscanf(ln, "BIDS | %d", &d->bids) == 1) continue;
        if (sscanf(ln, "PRICES | %d", &d->prices) == 1) continue;
        if (sscanf(ln, "EVENTS | %lld", &qty) == 1) { d->ev_no = !qty; continue; }
        if (sscanf(ln, "DEMAND | %lld", &qty) == 1) { d->dem_no = !qty; continue; }
        if (sscanf(ln, "MOVES | %lld", &d->max_moves) == 1 || sscanf(ln, "BOTS | %lld", &d->nbots) == 1) { d->nbots0 = d->nbots; continue; }
        if (sscanf(ln, "CASH | %lld", &d->start) == 1 || sscanf(ln, "LOT | %lld", &d->lot) == 1 || sscanf(ln, "FEE | %lld", &d->fee) == 1 || sscanf(ln, "SHARES | %lld", &d->shares) == 1) continue;
        if (sscanf(ln, "RATE | %lld", &d->rate0) == 1 || sscanf(ln, "LIMIT | %lld", &d->limit) == 1 || sscanf(ln, "STEP | %lld", &d->step) == 1) continue;
        if (sscanf(ln, "NEAR | %lld", &d->near) == 1 || sscanf(ln, "REVERT | %lld", &d->revert) == 1 || sscanf(ln, "NOISE | %lld", &d->noise) == 1) continue;
        if (sscanf(ln, "GROW | %lld", &d->grow) == 1 || sscanf(ln, "BUMP | %lld", &d->bump) == 1 || sscanf(ln, "SEED | %lld", &d->seed) == 1) { d->seed0 = d->seed; continue; }
        if (sscanf(ln, "RANDOM | %lld", &qty) == 1) { d->rnd = qty != 0; continue; }      /* each new game rolls its own history */
        if (sscanf(ln, "BASE | %d", &d->base) == 1) continue;
        if (d->all < DSR_MAX && sscanf(ln, "COMPANY | %11s", c.tick) == 1 && dsr_company(pkg, &c)) { dsr_orig[d->all] = c; d->co[d->all++] = c; }
    }
    fclose(f);
    dsr_evload(pkg, d);
    /* a game with rows but no NEW row was begun with the first BASE companies; an empty one takes them all (dsr_op records that) */
    snprintf(path, sizeof(path), "%s/state/ledger.txt", pkg);
    { FILE *l = fopen(path, "r"); int begun = l && fgetc(l) != EOF; if (l) fclose(l); dsr_reset(d, begun ? d->base : 0); }
    d->next_n = d->n; snprintf(d->last, sizeof(d->last), "New game. Research a company, buy, then end your turn.");
    snprintf(path, sizeof(path), "%s/state/ledger.txt", pkg);
    f = fopen(path, "r"); if (!f) return d->n > 0;
#ifdef DSR_RESUME
rows:
#endif
    while (fgets(ln, sizeof(ln), f)) {
        dsr_wirerow(d);
        dsr_settle(d);
        dsr_note(d);
        if (strncmp(ln, "REFUSED|", 8)) d->nwhy = 0;
        { static const char *const costs[] = {"AFEE|", "BUY|", "SELL|", "ABUY|", "ASELL|", "STARTUP|", "FIRE|", "RESTRUCT|", "OFFER|", "CONTRIB|", "XDIV|", "LIQUIDATE|", "OPT|", "OPTX|", "OPTW|", "FUT|", "IXF|", "HFUT|", "HCLOSE|", "ISSUE|", "RETIRE|", "CBOND|", "LOAN|", "NLOAN|", "RUMOR|", "SWAP|", "SWAPX|", "SHORT|", "COVER|", "CBUY|", "CSELL|", "CWRITE|", "CBACK|", "ESOX|", "GREEN|", "MERGE|", "TFLIQ|", "ATRUST|", "SPIN|", "LBO|",  "ASSET|", "TBUY|", "TSELL|", "OPTN|", "OPTE|", "OPTS|", "FUTM|", "CTRD|", "SWAPN|", "COPT|", "COPTS|", "CHT|", "CGOOD|", "AT2|", "ATA|", "CCB|", "CBKS|"};
          for (int k = 0; k < (int)(sizeof(costs) / sizeof(costs[0])); k++) if (!strncmp(ln, costs[k], strlen(costs[k]))) { memcpy(d->held_note, d->last, sizeof(d->last)); d->last[0] = 0; d->pending = 1; break; } }
        if (dsr_corpcost(d, ln)) { memcpy(d->held_note, d->last, sizeof(d->last)); d->last[0] = 0; d->pending = 1; }
        dsr_sweep(d);      /* after the row before this one */
        dsr_cbsync(d);
        dsr_rowstart(d, ln);
        if (dsr_seatrow(d, ln)) continue;
        if (cu_row(d, ln)) continue;
        if (dsr_haltrow(d, ln)) continue;
        if (dsr_rowmore(d, ln)) continue;
        if (tr_row(d, ln)) continue;
        if (ct_row(d, ln)) continue;
        if (at_row(d, ln)) continue;
        if (cb_row(d, ln)) continue;
        { int v; if (sscanf(ln, "BVOTE|%d", &v) == 1) { if (d->bid_co && (v == 1 || v == 2)) { d->bid_vote = v; snprintf(d->last, sizeof(d->last), "You vote %s on the bid.", v == 1 ? "yes" : "no"); } continue; } }
        { char at[12], bt[12], ty; long long m, st, pr, q; if (sscanf(ln, "CWRITE|%11[^|]|%11[^|]|%c|%lld|%lld|%lld|%lld", at, bt, &ty, &m, &st, &pr, &q) == 7) { int a = dsr_find(d, at), b = dsr_find(d, bt);
            if (a >= 0 && b >= 0 && a != b && st > 0 && q > 0 && dsr_control(d, &d->co[a]) && !dsr_cwritewhyq(d, a, b, ty == 'P', (int)m, pr, q)) { dsr_cwrite(d, a, b, ty == 'P', (int)m, st, pr, q); snprintf(d->last, sizeof(d->last), "%s sells %s options on %s.", at, ty == 'P' ? "put" : "call", bt); }
            continue; }
          if (sscanf(ln, "CBACK|%11[^|]|%11[^|\r\n]", at, bt) == 2) { int a = dsr_find(d, at), b = dsr_find(d, bt);
            if (a >= 0 && b >= 0 && dsr_control(d, &d->co[a]) && !dsr_cbackwhy(d, a, b)) { dsr_cback(d, a, b); snprintf(d->last, sizeof(d->last), "%s buys back an option on %s.", at, bt); }
            continue; } }
        { char ty; long long m, st, pr, q; if (sscanf(ln, "OPTW|%11[^|]|%c|%lld|%lld|%lld|%lld", tick, &ty, &m, &st, &pr, &q) == 6) { int i = dsr_find(d, tick), s = 0; while (s < DSR_NOPT && d->opt[s].on) s++;
            if (i >= 0 && s < DSR_NOPT && q > 0 && m >= 1 && m <= 12 && st > 0 && pr > 0) { long long got = q * pr - q * pr * d->fee / 1000; d->cash += got;
                d->opt[s].on = 1; d->opt[s].co = i; d->opt[s].put = ty == 'P'; d->opt[s].strike = st; d->opt[s].cost = -got; d->opt[s].qty = -q; d->opt[s].exp = d->month + m;
                snprintf(d->last, sizeof(d->last), "You sell a %s on %s short for %lld.%02lld.", ty == 'P' ? "put" : "call", tick, got / 100, got % 100); }
            continue; } }
        if (sscanf(ln, "SET|%lld|%lld", &qty, &cents) == 2) { if (qty >= 0 && qty < DSR_NSET && cents >= 0 && cents < 3) { d->set[qty] = (int)cents; if (qty == SET_AUTOPILOT) for (int i = 0; i < d->n; i++) if (d->hum < 2 || dsr_control(d, &d->co[i])) d->co[i].pilot = 0; snprintf(d->last, sizeof(d->last), "Setting changed."); } continue; }
        if (sscanf(ln, "PILOT|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && dsr_control(d, &d->co[i])) { DsrCo *m = &d->co[i]; int on = m->pilot ? m->pilot == 1 : d->set[SET_AUTOPILOT]; m->pilot = on ? 2 : 1; snprintf(d->last, sizeof(d->last), "AutoPilot %s for %s.", on ? "off" : "on", m->tick); } continue; }
        if (sscanf(ln, "OSTOCK|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && qty > 0 && d->co[i].ofq + qty <= d->co[i].held) { d->co[i].ofq += qty; snprintf(d->last, sizeof(d->last), "You offer %lld %s at 5%% under the market.", d->co[i].ofq, tick); } continue; }
        if (cents = 0, sscanf(ln, "OASSET|%11[^|\r\n]|%lld", tick, &cents) >= 1) { int i = dsr_find(d, tick); if (i >= 0 && dsr_control(d, &d->co[i]) && !d->co[i].kind && !d->co[i].aof) { DsrCo *m = &d->co[i]; long long op = m->book * m->shares - m->cash; if (op >= 10 && cents >= 0 && cents < op) { m->aof = cents ? cents : op / 10; m->aofn = cents > 0; snprintf(d->last, sizeof(d->last), cents ? "%s offers business assets for sale." : "%s offers a tenth of its assets for sale.", tick); } } continue; }
        if (!strncmp(ln, "OCANCEL|", 8)) { for (int i = 0; i < d->n; i++) d->co[i].ofq = d->co[i].aof = 0; snprintf(d->last, sizeof(d->last), "Your offers are withdrawn."); continue; }
        { char at[12], sym[12], nm[48]; if (sscanf(ln, "RENAME|%11[^|]|%11[^|]|%47[^|\r\n]", at, sym, nm) == 3) { int i = dsr_find(d, at), j = dsr_find(d, sym); if (i >= 0 && (j < 0 || j == i) && dsr_control(d, &d->co[i])) {
            if (d->rules >= 3) for (int k = 0; k < d->n; k++) if (d->co[k].kind == 3 && !strcmp(d->co[k].adviser, at)) snprintf(d->co[k].adviser, sizeof d->co[k].adviser, "%s", sym);      /* the funds it advises know it by its symbol */
            snprintf(d->co[i].tick, sizeof d->co[i].tick, "%s", sym); snprintf(d->co[i].name, sizeof d->co[i].name, "%s", nm); snprintf(d->last, sizeof(d->last), "%s is now %s (%s).", at, nm, sym); } continue; } }
        if (sscanf(ln, "SWEEP|%lld", &qty) == 1) { d->sweep = qty != 0; snprintf(d->last, sizeof(d->last), "Sweep cash to repay loan: %s.", d->sweep ? "Yes" : "No"); continue; }
        if (sscanf(ln, "SIZE|%lld", &qty) == 1) { d->next_n = qty > 0 && qty < d->all ? (int)qty : d->all; snprintf(d->last, sizeof(d->last), "Next new game starts with %d.", d->next_n); continue; }
        if (sscanf(ln, "EVENTS|%lld", &qty) == 1) { d->ev_on = qty == 1 && d->ev_ok; continue; }
        if (sscanf(ln, "DEMAND|%lld", &qty) == 1) { d->dem_on = qty == 1 && !d->dem_no; continue; }
        if (sscanf(ln, "SEED|%lld", &d->seed) == 1) continue;
        { int k, on; long long v; if (sscanf(ln, "FCHK|%d|%d", &k, &on) == 2) { if (k >= 0 && k < DSR_NFLT) { d->flt[k] = 0; d->fon[k] = on == 1; if (k == 4) { d->flt[8] = 0; d->fon[8] = on == 1; } } continue; }      /* one box for the least and the most market value */
          if (sscanf(ln, "FLIM|%d|%lld", &k, &v) == 2) { if (k >= 0 && k < DSR_NFLT && v >= 1 && v <= 1000000000LL) d->flim[k] = v; continue; } }
        if (sscanf(ln, "CUR|%lld", &qty) == 1) { if (qty >= 0 && qty < DSR_NCUR) d->cur_next = (int)qty; continue; }      /* the name of the money, from the next new game on */
        { char ni[20]; if (sscanf(ln, "NEWIND|%19[^|\r\n]", ni) == 1) { int kind = -1; for (int j = 0; j < d->n; j++) if (d->co[j].shares && !strcmp(d->co[j].ind, ni) && (kind < 0 || d->co[j].kind < kind)) kind = d->co[j].kind; if (kind >= 0 && kind < 3) { memcpy(d->nw_ind, ni, sizeof ni); d->nw_kind = kind; d->nw_cap = 0; snprintf(d->report, sizeof(d->report), "newcap"); } continue; }
          if (sscanf(ln, "NEWCAP|%lld", &qty) == 1) { if (d->nw_ind[0] && qty >= (d->nw_kind ? 20 : 2) * d->step && qty <= d->cash) { d->nw_cap = qty; snprintf(d->report, sizeof(d->report), "newname"); } continue; } }
        if (!strncmp(ln, "NEW|", 4)) { dsr_clean(d, ln); if (cu_why) cu_why = freopen(cu_whypath, "wb", cu_why); }      /* a new game: its explanations start over */
        if (!strncmp(ln, "NEW", 3)) { d->cur = d->cur_next; d->nw_ind[0] = 0; d->indg[0] = 0; d->seed = d->seed0; d->n_news = 0; memset(d->news, 0, sizeof(d->news));      /* a new game starts with no old headlines */ qty = 0; sscanf(ln, "NEW|%lld", &qty); int look = d->look, mid = d->mid, sweep = d->sweep; dsr_reset(d, qty > 0 ? qty : d->base); { int rule = 0; if (sscanf(ln, "NEW|%*d|%d", &rule) == 1) d->ask = rule >= 2; d->rules = rule; er_open(d); if (rule >= 5) bo_open(d); cr_open(d); }      /* the chosen economy is kept too */ d->look = look; d->mid = mid; d->sweep = sweep; d->next_n = d->n; snprintf(d->last, sizeof(d->last), "New game started."); continue; }
        { char un[16]; int em, pp = 0, rp = 0; if (sscanf(ln, "ECON|%d|%15[^|\r\n]|%d|%d", &em, un, &pp, &rp) >= 2) { d->econ_next = em == 1; d->pop_next = pp; d->res_next = rp; snprintf(d->uni_next, sizeof(d->uni_next), "%s", un); snprintf(d->last, sizeof(d->last), "Next new game: %s.", d->econ_next ? "Custom" : "Classic"); continue; } }
        if (sscanf(ln, "MCALL|%lld", &qty) == 1) { if (d->mcall && (qty == 1 || qty == 2)) { d->mcall = (int)qty; dsr_solvency(d); } continue; }      /* the answer to a margin call: 1 stock first, 2 futures and goods first */
        if (sscanf(ln, "IXF|%lld|%lld", &qty, &cents) == 2) {      /* stock index futures: contracts, the index */
            dsr_ixmark(d); if (!qty || qty > 100 || qty < -100 || cents != d->ixp) continue;
            long long one = qty > 0 ? 1 : -1, n = llabs(qty), done = 0, val = DSR_IXMUL * cents;
            for (; done < n; done++) { int opening = d->ixn * one >= 0; long long fee = val * d->fee / 1000 + (opening && llabs(d->ixn) >= 10 ? val * 3 / 100 : 0);
                if (d->cash < fee + (opening ? val / 20 + dsr_fumargin(d) : 0)) break;
                d->cash -= fee; d->ixn += one; }
            dsr_avgpx(&d->ixb, d->ixn - one * done, one * done, cents);
            if (done) snprintf(d->last, sizeof(d->last), "%s %lld stock index contract(s).", one > 0 ? "Bought" : "Sold", done);
            continue; }
        if (!strncmp(ln, "HEDGE|", 6)) { d->hauto = ln[6] == '1'; dsr_hauto(d); continue; }      /* written by New Game; older ledgers have none and replay as they did */
        if (wb_row(&d->w, ln)) continue;
        if (sscanf(ln, "FILT|%lld", &qty) == 1) { if (qty < 0) { memset(d->flt, 0, sizeof(d->flt)); memset(d->fon, 0, sizeof(d->fon)); } else if (qty < DSR_NFLT) d->fon[qty] = 0, d->flt[qty] = (d->flt[qty] + 1) % dsr_fltn((int)qty); continue; }
        if (sscanf(ln, "LOOK|%lld", &qty) == 1) { if (qty >= 0 && qty < 4) d->look = (int)qty; continue; }      /* colours only */
        if (!strncmp(ln, "VIEW|", 5)) { d->mid = ln[5] == 'm'; continue; }
        if (!strncmp(ln, "CLOCK|on", 8)) { d->on = 1; snprintf(d->last, sizeof(d->last), "Ticker on."); continue; }
        if (!strncmp(ln, "CLOCK|off", 9)) { d->on = 0; snprintf(d->last, sizeof(d->last), "Ticker off."); continue; }
        /* New game setup (2026-12-28): SETUP is kept like the economy, GAME is written after NEW and applies to that game */
        { int b, y, lv; long long m; if (sscanf(ln, "SETUP|%d|%lld|%d|%d", &b, &m, &y, &lv) == 4) { d->su_bots = b; d->su_cash = m; d->su_years = y; d->su_level = lv; snprintf(d->last, sizeof(d->last), "Next new game setup changed."); continue; }
          if (sscanf(ln, "GAME|%d|%lld|%d|%d", &b, &m, &y, &lv) == 4) { if (b >= 0 && b <= DSR_NPC) d->nbots = b; if (m > 0) { d->begun = d->cash = m; for (int k = 0; k < DSR_BOTS; k++) d->bcash[k] = m; } if (y > 0) d->years = y;
              if (lv >= 1 && lv <= 4) { d->level = lv; d->rate += (lv - 1) * 100; } continue; } }      /* harder levels lend dearer (its help); 1% a level is OURS */
        { long long tq = 0; int got = sscanf(ln, "AMT|%lld|%lld", &qty, &tq); if (got >= 1) { if ((qty >= 0 && qty < 5) || (qty == 5 && got == 2 && tq > 0 && tq <= DSR_TYPED_MAX)) { d->amt = (int)qty; d->typed = qty == 5 ? tq : 0; snprintf(d->last, sizeof(d->last), "Amount changed."); } continue; } }
        if (sscanf(ln, "SPEED|%lld", &qty) == 1) { if (qty >= 1 && qty <= 100) { d->speed = (int)qty; snprintf(d->last, sizeof(d->last), "Ticker speed %d.", d->speed); } continue; }
        if (sscanf(ln, "DAY|%lld|%lld", &qty, &cents) == 2) { if (qty == d->month && cents == d->day + 1 && cents < 30) { dsr_day(d); dsr_timeout(d); } continue; }
        char rp[24]; if (sscanf(ln, "REPORT|%23[a-z0-9+]", rp) == 1) { if (!strcmp(d->report, rp) || !strcmp(rp, "off")) d->report[0] = 0; else { snprintf(d->report, sizeof(d->report), "%s", rp); d->opens++; } continue; }
        char key[8];
        if (sscanf(ln, "SHORT|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0) { DsrCo *c = &d->co[i]; if (qty > 0 && qty <= dsr_shortroom(d, c) && dsr_worth(d) * 2 >= dsr_shortval(d) + qty * c->price) { if (d->rules >= 10) { long long px = or_short(d, c, qty), to = or_half(c, or_bp(c, qty), px); if (c->shorted) dsr_cash(d, (c->smark - to) * c->shorted); dsr_cash(d, (px - to) * qty); c->shorted += qty; c->sbasis += qty * px; c->price = c->smark = to; } else { long long fee = qty * c->price * d->fee / 1000; dsr_cash(d, -fee); c->shorted += qty; c->sbasis += qty * c->price - fee; c->smark = c->price; } snprintf(d->last, sizeof(d->last), "You sell %lld %s short.", qty, c->tick); } } continue; }
        if (sscanf(ln, "COVER|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && qty > 0 && qty <= d->co[i].shorted) { dsr_buyback(d, &d->co[i], qty); snprintf(d->last, sizeof(d->last), "You buy back %lld %s.", qty, tick); } continue; }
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
                const char *bad = dsr_mergefail(d, a, b, prem, &part); long long fee = dsr_mergefee(d, a, b) * part / 100;
                dsr_cocash(&d->co[a], -fee); d->co[a].book -= fee / d->co[a].shares; if (d->co[a].book < 1) d->co[a].book = 1;
                if (bad) snprintf(d->last, sizeof(d->last), "Merger fails: %s.", bad);
                else { dsr_merge(d, a, b, prem); dsr_mergeafter(d, a, b); dsr_shorts(d); dsr_cover(d, &d->co[b], d->co[b].shorted); snprintf(d->last, sizeof(d->last), "%s merges with %s and owns all of it.", at, bt); }
                dsr_say(d, d->last); }
            continue; }
        if (sscanf(ln, "TFLIQ|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick), a = i < 0 ? -1 : dsr_parent(d, i); if (a >= 0) { dsr_taxfree(d, a, i); snprintf(d->last, sizeof(d->last), "%s is folded into %s, tax free.", tick, d->co[a].tick); } continue; }
        if (sscanf(ln, "SPIN|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick), s = i < 0 ? -1 : dsr_spinsub(d, i); if (s >= 0 && dsr_control(d, &d->co[i])) { snprintf(d->last, sizeof(d->last), "%s spins off its %s stock to its shareholders.", d->co[i].tick, d->co[s].tick); dsr_spin(d, i, s); } continue; }
        if (sscanf(ln, "AFEE|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && dsr_control(d, &d->co[i]) && dsr_advises(d, &d->co[i]) && qty >= 2 && qty <= 10) { for (int k = 0; k < d->n; k++) if (d->co[k].kind == 3 && !strcmp(d->co[k].adviser, tick)) d->co[k].afee = (int)qty; snprintf(d->last, sizeof(d->last), "%s now charges its funds %lld.%lld%% a year.", tick, qty / 10, qty % 10); } continue; }
        if (sscanf(ln, "ATRUST|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && !dsr_trustwhy(d, i)) dsr_trust(d, i); continue; }
        if (sscanf(ln, "ADV|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && qty > 0 && qty <= d->cash && d->co[i].shares && dsr_control(d, &d->co[i])) { d->cash -= qty; d->co[i].adv += qty; dsr_cocash(&d->co[i], qty); snprintf(d->last, sizeof(d->last), "You advance %lld.%02lld to %s.", qty / 100, qty % 100, tick); } continue; }
        if (sscanf(ln, "RECALL|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && qty > 0 && qty <= d->co[i].adv && qty <= d->co[i].cash) { d->cash += qty; d->co[i].adv -= qty; dsr_cocash(&d->co[i], -qty); snprintf(d->last, sizeof(d->last), "%s repays you %lld.%02lld.", tick, qty / 100, qty % 100); } continue; }
        if (sscanf(ln, "SPLIT|%11[^|]|%lld", tick, &qty) == 2) { int i = dsr_find(d, tick); if (i >= 0 && dsr_control(d, &d->co[i]) && dsr_cansplit(&d->co[i], qty) && (qty > 0 || dsr_evenall(d, &d->co[i], -qty))) { dsr_split(d, i, qty); snprintf(d->last, sizeof(d->last), "%s %s %lld for %lld.", tick, qty > 0 ? "splits" : "reverse splits", qty > 0 ? qty : 1, qty > 0 ? 1 : -qty); } continue; }
        if (sscanf(ln, "PREPAY|%lld", &qty) == 1) { if (qty > 0 && qty <= dsr_prepayable(d)) { d->cash -= qty; if (d->cash < 0) { d->debt -= d->cash; d->cash = 0; } d->prepaid += qty; snprintf(d->last, sizeof(d->last), "Prepaid income tax: %lld.%02lld.", qty / 100, qty % 100); } continue; }
        if (sscanf(ln, "MGT|%11[^|]|%7[a-z]|%lld", tick, key, &qty) == 3) {
            int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || qty < -10 || qty > 1000 || (qty < 0 && strcmp(key, "growth"))) continue;
            DsrCo *m = &d->co[i];
            if (!strcmp(key, "ceo")) { if (qty && !m->ceo) m->ceosince = d->month; if (qty) for (int j = 0; j < d->n; j++) d->co[j].ceo = 0; m->ceo = qty != 0; if (qty) dsr_otherceo(d, i); snprintf(d->last, sizeof(d->last), m->ceo ? "You are chief executive of %s." : "You resigned from %s.", m->tick); }
            else if (!strcmp(key, "div")) { m->div = (int)qty; snprintf(d->last, sizeof(d->last), "%s now pays %d.%02d a share each year.", m->tick, m->div / 100, m->div % 100); }
            else if (!strcmp(key, "prod") && qty <= 30) { m->prod = (int)qty; snprintf(d->last, sizeof(d->last), "%s now spends %d%% of sales on productivity.", m->tick, m->prod); }
            else if (!strcmp(key, "growth") && qty <= 60) { m->growth = (int)qty; snprintf(d->last, sizeof(d->last), "%s growth target %d%%.", m->tick, m->growth); }
            continue;
        }
        if (sscanf(ln, "WATCH|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0) { d->co[i].watched = !d->co[i].watched; snprintf(d->last, sizeof(d->last), "%s %s the watch list.", d->co[i].tick, d->co[i].watched ? "added to" : "taken off"); } continue; }
        if (!strncmp(ln, "PRINTED|", 8)) { dsr_trim(ln); d->nwhy = 1; snprintf(d->why, sizeof(d->why), "Printed to the file %.60s in the saved games folder.", ln + 8); continue; }      /* the report stays open and says so */
        if (!strncmp(ln, "SAVED|", 6)) { int k = atoi(ln + 6); d->report[0] = 0; snprintf(d->last, sizeof(d->last), "Saved as game %d.", k); continue; }
        if (!strncmp(ln, "LOADED|", 7)) { int k = atoi(ln + 7); d->report[0] = 0; if (k > 0) snprintf(d->last, sizeof(d->last), "Game %d opened.", k); else snprintf(d->last, sizeof(d->last), "Earlier game brought back."); continue; }
        if (!strncmp(ln, "WFILL|", 6)) { int had = 0, add = 0; for (int i = 0; i < d->n; i++) if (d->co[i].held > 0 || dsr_control(d, &d->co[i])) { had++; if (!d->co[i].watched) { d->co[i].watched = 1; add++; } }
            if (add) snprintf(d->last, sizeof(d->last), "%d of your stocks added to the watch list.", add); else snprintf(d->last, sizeof(d->last), "%s", had ? "All your stocks were already on the list." : "You do not own any stocks."); continue; }
        if (!strncmp(ln, "UNWATCH|", 8)) { for (int i = 0; i < d->n; i++) d->co[i].watched = 0; snprintf(d->last, sizeof(d->last), "Watch list cleared."); continue; }
        if (!strncmp(ln, "WHO|you", 7)) { d->who = 1; if (!strncmp(d->report, "ask", 3)) d->report[0] = 0; snprintf(d->last, sizeof(d->last), "Active entity: you."); continue; }      /* Select Player: the switch itself, no menu */
        { char ig[20]; if (sscanf(ln, "INDG|%19[^\r\n]", ig) == 1) { for (int i = 0; i < d->n; i++) if (d->co[i].shares && !strcmp(d->co[i].ind, ig)) { snprintf(d->indg, sizeof(d->indg), "%s", d->co[i].ind); break; } continue; } }
        if (sscanf(ln, "PICK|%11s", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0) { d->indg[0] = 0; d->who = 0; if (i != d->pick) { d->prev = d->pick; if (!strncmp(d->report, "ask", 3)) d->report[0] = 0; } d->pick = i; if (d->set[SET_AUTOADD] && !d->co[i].watched && dsr_qadd(d, i)) { int n = 0; for (int j = 0; j < d->n; j++) n += d->co[j].watched; if (n < 16) d->co[i].watched = 1; } snprintf(d->last, sizeof(d->last), "Looking at %s.", d->co[i].name); } continue; }
        if (dsr_gameover(d)) { long long w = dsr_worth(d); snprintf(d->last, sizeof(d->last), "The game is over. Final net worth %lld.%02lld.", w / 100, llabs(w % 100)); }
        if ((d->out || dsr_gameover(d)) && !dsr_stays(ln) && !(d->out && !dsr_gameover(d) && dsr_alive(d) && !strncmp(ln, "TURN|", 5))) continue;      /* a bankrupt player still hands the desk on */
        if (dsr_rivalrow(d, ln)) continue;
        if (dsr_corprow(d, ln)) continue;
        if (!strncmp(ln, "REFUSED|", 8)) {      /* a press that is refused again must still be seen, so it counts */
            dsr_trim(ln); int same = d->nwhy && !strncmp(d->why, ln + 8, 100); d->nwhy = same ? d->nwhy + 1 : 1; snprintf(d->why, sizeof(d->why), "%.100s", ln + 8);
            if (same) { snprintf(d->last, sizeof(d->last), "%.90s (%d times)", d->why, d->nwhy); if (d->n_news && !d->out) memcpy(d->news[0], d->last, sizeof(d->news[0])); }
            else snprintf(d->last, sizeof(d->last), "%s", d->why);
            continue; }
        if (sscanf(ln, "TURN|%lld", &qty) == 1) { if (qty == d->turns + 1) { dsr_turn(d); if (d->hum < 2) snprintf(d->last, sizeof(d->last), "Your turn begins."); } continue; }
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
            if (who) { dsr_since(d, &m->since, m->held, more); d->cash -= paid; m->held += more; m->paid += paid; }
            snprintf(d->last, sizeof(d->last), "%s sold %lld new shares to %s.", m->tick, more, who ? "you" : "an outside investor"); continue; }
        /* taxable liquidation: the book is paid out to the holders and the company is closed. No tax is charged here yet */
        if (sscanf(ln, "LIQUIDATE|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || d->hum > 1 || !dsr_control(d, &d->co[i])) continue; DsrCo *m = &d->co[i];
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
            if (d->n >= d->named) { memset(s, 0, sizeof(*s)); snprintf(s->tick, sizeof(s->tick), "NEW%d", d->n - d->named + 1); snprintf(s->name, sizeof(s->name), "Startup Company %d", d->n - d->named + 1); snprintf(s->ind, sizeof(s->ind), "New venture"); }
            s->price_start = s->book_start = 0; s->book = (cents - cents / 10) / d->shares; if (s->book < 1) s->book = 1; s->price = s->last_price = s->book; s->cash = cents - cents / 10; s->held = d->shares; s->paid = cents; s->since = d->month; s->bpaid = s->bsince = 0; s->nh = 1; s->hp[0] = s->price; s->hb[0] = s->book;
            s->reserve = 0; s->shares = d->shares; s->born = d->month; s->offered = -12; s->bonds = s->coupon = s->mybonds = 0; s->asset_month = -1; for (int b = 0; b < DSR_BOTS; b++) s->bot[b] = 0; s->watched = 0; s->ceo = s->div = s->prod = s->growth = 0; s->eff = 0;
            s->kind = kind == 1 || kind == 2 ? kind : 0; dsr_books_open(s); cr_start(d, s); s->loan[0] = 0; s->lent = 0; s->lby = -1; s->frozen = 0; d->n++; d->cash -= cents; d->st3 = d->st2; d->st2 = d->started; d->started = d->month; snprintf(d->last, sizeof(d->last), "%s is started. You own all of it.", s->tick);
            char ni[20], nt[12], nn[48]; if (sscanf(ln, "STARTUP|%*d|%*d|%19[^|]|%11[^|]|%47[^|\r\n]", ni, nt, nn) == 3) {      /* started through the steps: its own industry, symbol and name */
                memcpy(s->ind, ni, sizeof s->ind); memcpy(s->tick, nt, sizeof s->tick); memcpy(s->name, nn, sizeof s->name); d->prev = d->pick; d->pick = d->n - 1; d->who = 0; d->nw_ind[0] = 0; d->nw_land = 1; snprintf(d->report, sizeof(d->report), "newland"); snprintf(d->last, sizeof(d->last), "%s (%s) is started. You own all of it.", nn, nt); }
            continue; }
        { char at[20]; if (sscanf(ln, "LAND|%11[^|]|%19[^|\r\n]", tick, at) == 2) { int i = dsr_find(d, tick), l = dsr_landno(at); if (i < 0 || l < 0 || !d->nw_land || d->co[i].born != d->month || !dsr_control(d, &d->co[i])) continue; d->nw_land = 0; d->co[i].land = l; snprintf(d->report, sizeof(d->report), "newdone"); snprintf(d->last, sizeof(d->last), "%s is incorporated in %s%s.", tick, dsr_landthe(l), at); continue; } }
        if (sscanf(ln, "CONTRIB|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || d->co[i].shares <= 0 || !dsr_control(d, &d->co[i]) || cents <= 0 || cents > d->cash) continue; d->cash -= cents; dsr_cocash(&d->co[i], cents); d->co[i].book += cents / d->co[i].shares; snprintf(d->last, sizeof(d->last), "You put %lld.%02lld into %s.", cents / 100, cents % 100, tick); continue; }
        if (d->rules >= 3 && sscanf(ln, "XDIV|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick);      /* the other holders are paid as well */
            if (i >= 0 && dsr_control(d, &d->co[i]) && cents > 0 && cents < d->co[i].book) { dsr_botdiv(d, &d->co[i], cents, 1); dsr_otherpay(d, i, cents);
                for (int j = 0; j < d->n; j++) if (d->co[j].own[i] && d->co[j].shares) { long long got = d->co[j].own[i] * cents; dsr_cocash(&d->co[j], got); d->co[j].book += got / d->co[j].shares; } } }
        if (sscanf(ln, "XDIV|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || cents <= 0 || cents >= d->co[i].book) continue; d->co[i].book -= cents; d->co[i].price = d->co[i].price > cents ? d->co[i].price - cents : 1;      /* ex-dividend: the price drops by what was paid */ dsr_cocash(&d->co[i], -cents * d->co[i].shares); d->qdiv += cents * d->co[i].held; d->cash += cents * d->co[i].held; d->paid_out += cents * d->co[i].held; if (d->rules >= 3 && d->co[i].shorted) dsr_shortdiv(d, &d->co[i], cents * d->co[i].shorted); snprintf(d->last, sizeof(d->last), "%s paid an extra %lld.%02lld a share.", tick, cents / 100, cents % 100); continue; }
        if (!strncmp(ln, "HFUT|", 5)) { int k; long long q, pr; if (sscanf(ln, "HFUT|%11[^|]|%d|%lld|%lld", tick, &k, &q, &pr) == 4) { int i = dsr_find(d, tick);
            if (i >= 0 && k >= 0 && k < DSR_NFUT && pr == d->ap[k] && dsr_control(d, &d->co[i]) && !dsr_hwhy(d, i, k, q)) { dsr_htrade(d, i, k, q); snprintf(d->last, sizeof(d->last), "%s %s %lld lot(s) of %s futures.", tick, q > 0 ? "buys" : "sells", llabs(q), dsr_kind[k].name); } } continue; }
        if (sscanf(ln, "HCLOSE|%11[^|\r\n]", tick) == 1) { int i = dsr_find(d, tick); if (i >= 0 && dsr_control(d, &d->co[i]) && dsr_hvalue(d, i)) { dsr_hclose(d, i); snprintf(d->last, sizeof(d->last), "%s closes its hedges.", tick); } continue; }
        { char ty; long long m, st, pr, q; int n;
          if (sscanf(ln, "OPT|%11[^|]|%c|%lld|%lld|%lld|%lld", tick, &ty, &m, &st, &pr, &q) == 6) { int i = dsr_find(d, tick), s = 0; while (s < DSR_NOPT && d->opt[s].on) s++;
              if (i < 0 || s == DSR_NOPT || (ty != 'C' && ty != 'P') || m < 1 || m > 12 || st != d->co[i].price || pr != dsr_tv(st, m) || q <= 0 || q > d->co[i].shares || d->cash < dsr_cost(d, q, pr)) continue;
              d->cash -= dsr_cost(d, q, pr); d->opt[s].on = 1; d->opt[s].co = i; d->opt[s].put = ty == 'P'; d->opt[s].strike = st; d->opt[s].cost = dsr_cost(d, q, pr); d->opt[s].qty = q; d->opt[s].exp = d->month + m;
              snprintf(d->last, sizeof(d->last), "Bought %s on %s, %lld months.", ty == 'P' ? "puts" : "calls", tick, m); continue; }
          { long long part = 0; if (sscanf(ln, "ESOX|%d|%c|%lld", &n, &ty, &part) >= 2) { if (n < 0 || n >= DSR_NESO || !d->eso[n].on || d->month < d->eso[n].vest || part < 0 || part > d->eso[n].qty) continue;
              long long left = part ? d->eso[n].qty - part : 0; if (part) d->eso[n].qty = part;
              if (ty == 'E') dsr_esoexercise(d, n); else if (ty == 'S' && dsr_esoval(d, n) > 0) dsr_esosell(d, n, dsr_esoval(d, n));
              if (left) { if (d->eso[n].on) d->eso[n].qty += left; else { d->eso[n].on = 1; d->eso[n].qty = left; } }      /* the rest stays yours */
              continue; } }
          if (sscanf(ln, "OPTX|%d|%c", &n, &ty) == 2) { if (n < 0 || n >= DSR_NOPT || !d->opt[n].on || (ty != 'S' && ty != 'E')) continue;
              long long got = ty == 'E' ? dsr_intrinsic(d, n) * d->opt[n].qty : dsr_optval(d, n); if (ty == 'E' && !got) continue; got -= (got < 0 ? -got : got) * d->fee / 1000;      /* the fee hurts either way */
              dsr_gain(d, got - d->opt[n].cost, d->month); dsr_cash(d, got); d->opt[n].on = 0; snprintf(d->last, sizeof(d->last), "%s the %s option for %lld.%02lld.", ty == 'E' ? "Exercised" : got < 0 ? "Bought back" : "Sold", d->co[d->opt[n].co].tick, (got < 0 ? -got : got) / 100, (got < 0 ? -got : got) % 100); continue; }      /* "Bought back" already says which way the money went */
          if (sscanf(ln, "FUT|%d|%lld|%lld", &n, &q, &pr) == 3) { if (n < 0 || n >= DSR_NFUT || !q || q > 100 || q < -100 || pr != d->ap[n]) continue;
              long long count = q > 0 ? q : -q, done = 0; q = q > 0 ? 1 : -1;
              for (; done < count; done++) { long long val = dsr_contract(n) * pr, fee = val * d->fee / 1000; int opening = d->fu[n] * q >= 0;
              if (opening && d->fu[n] * q >= 10) fee += val * 3 / 100;      /* past ten contracts only a worse price is offered */
              if (opening && d->cash < fee + val / 20 + dsr_fumargin(d)) break;
              if (!opening && d->cash < fee) break; d->cash -= fee; d->fu[n] += q; }
              dsr_avgpx(&d->fub[n], d->fu[n] - q * done, q * done, pr);
              if (done) snprintf(d->last, sizeof(d->last), "%s %lld %s contract(s).", q > 0 ? "Bought" : "Sold", done, dsr_kind[n].name); continue; } }
        if (sscanf(ln, "ISSUE|%11[^|]|%lld|%lld", tick, &cents, &qty) == 3) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || d->co[i].bonds || cents <= 0 || qty <= 0 || d->month < d->co[i].born + 24) continue;
            d->co[i].bonds = cents; d->co[i].coupon = qty; snprintf(d->last, sizeof(d->last), "%s issues %lld.%02lld%% bonds.", tick, qty / 100, qty % 100); continue; }
        if (sscanf(ln, "RETIRE|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || !dsr_control(d, &d->co[i]) || !d->co[i].bonds) continue;
            dsr_gain(d, d->co[i].mybonds - d->co[i].bpaid, d->co[i].bsince); d->co[i].bpaid = 0; d->cash += d->co[i].mybonds; d->co[i].mybonds = d->co[i].bonds = d->co[i].coupon = 0; snprintf(d->last, sizeof(d->last), "%s calls in its bonds.", tick); continue; }
        if (sscanf(ln, "CBOND|%11[^|]|%lld|%lld", tick, &qty, &cents) == 3) { int i = dsr_find(d, tick); if (i < 0 || !d->co[i].bonds) continue; DsrCo *m = &d->co[i];
            if (cents != dsr_bondpx(d, m) || !qty) continue; long long val = (qty > 0 ? qty : -qty) * cents / 100, fee = val * d->fee / 1000;
            if (qty > 0) { if (m->mybonds + qty + cb_all(d, i) + dsr_otherbonds(d, i) > m->bonds || d->cash < val + fee) continue; d->cash -= val + fee; dsr_since(d, &m->bsince, m->mybonds, qty); m->bpaid += val + fee; } else { if (m->mybonds < -qty || !m->mybonds) continue; long long basis = dsr_part(d, m->bpaid, -qty, m->mybonds); m->bpaid -= basis; dsr_gain(d, val - fee - basis, m->bsince); d->cash += val - fee; }
            m->mybonds += qty; snprintf(d->last, sizeof(d->last), "%s %s bonds at %lld%% of par.", qty > 0 ? "Bought" : "Sold", tick, cents); continue; }
        if (sscanf(ln, "SUE|%11[^|]|%lld", tick, &cents) == 2) { int i = dsr_find(d, tick); if (i < 0 || !d->co[i].shares || dsr_control(d, &d->co[i]) || cents <= 0 || cents > d->cash) continue;
            d->cash -= cents; dsr_cocash(&d->co[i], -cents); d->co[i].book -= cents / d->co[i].shares;      /* as in the reference, the other side spends about as much */
            d->co[i].book -= cents * dsr_lawwin[d->set[SET_LAW]] / dsr_lawfee[d->set[SET_LAW]] / d->co[i].shares; if (d->co[i].book < 1) d->co[i].book = 1;
            snprintf(d->last, sizeof(d->last), "You file a nuisance suit. %s must spend as much to defend it.", tick); continue; }
        if (cents = 0, sscanf(ln, "CASSET|%11[^|\r\n]|%lld", tick, &cents) >= 1) { int i = dsr_find(d, tick); if (i < 0) continue; DsrCo *c = &d->co[i]; long long op = c->book * c->shares - c->cash; if (c->kind || op < 10 || !dsr_control(d, c) || c->asset_month == d->month || cents < 0 || cents >= op) continue;
            long long part = cents ? cents : op / 10, loss = part / 10; dsr_cocash(c, part - loss); c->book -= loss / c->shares; c->taxloss += loss; c->sales -= cents ? dsr_part(d, c->sales, part, op) : c->sales / 10; c->asset_month = d->month; snprintf(d->last, sizeof(d->last), cents ? "%s sells business assets for %lld.%02lld." : "%s sells a tenth of its business assets for %lld.%02lld.", tick, (part - loss) / 100, (part - loss) % 100); continue; }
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
            if (verb[1] == 'B' && d->cash >= dsr_cost(d, qty, cents)) { d->cash -= dsr_cost(d, qty, cents); dsr_since(d, &d->gsince[k], d->ah[k], qty); d->gcost[k] += dsr_cost(d, qty, cents); d->ah[k] += qty; snprintf(d->last, sizeof(d->last), "Bought %lld %s.", qty, dsr_kind[k].name); }
            else if (verb[1] == 'S' && d->ah[k] >= qty) { long long basis = dsr_part(d, d->gcost[k], qty, d->ah[k]); d->gcost[k] -= basis; dsr_gain(d, dsr_proceeds(d, qty, cents) - basis, d->gsince[k]); d->ah[k] -= qty; d->cash += dsr_proceeds(d, qty, cents); snprintf(d->last, sizeof(d->last), "Sold %lld %s.", qty, dsr_kind[k].name); }
            continue;
        }
        int i = dsr_find(d, tick); if (i < 0) continue;
        DsrCo *c = &d->co[i];
        {   /* a public offer is above the market and drags the price half way up; a big sale goes under it and takes the price there */
            int offer = !strcmp(verb, "BUY") && cents == dsr_offerpx(c, qty, d->level), block = !strcmp(verb, "SELL") && c->held >= qty && cents == dsr_sellpx(c, qty);
            if (cents != c->price && !offer && !block) continue;
            if (offer && d->cash >= dsr_cost(d, qty, cents) && c->held + dsr_botheld(c) + qty <= c->shares) c->price += (cents - c->price) / 2; else if (block) c->price = cents; }
        if (!strcmp(verb, "BUY") && c->held + dsr_botheld(c) + qty <= c->shares && d->cash >= dsr_cost(d, qty, cents)) { d->cash -= dsr_cost(d, qty, cents); dsr_since(d, &c->since, c->held, qty); c->held += qty; c->paid += dsr_cost(d, qty, cents); snprintf(d->last, sizeof(d->last), "Bought %lld %s.", qty, c->tick); if (!strncmp(d->report, "ask", 3)) d->report[0] = 0; }
        else if (!strcmp(verb, "SELL") && c->held >= qty) { long long basis = dsr_part(d, c->paid, qty, c->held); dsr_gain(d, dsr_proceeds(d, qty, cents) - basis, c->since); c->paid -= basis; c->held -= qty; d->cash += dsr_proceeds(d, qty, cents); if (!dsr_control(d, c)) c->ceo = 0; snprintf(d->last, sizeof(d->last), "Sold %lld %s.", qty, c->tick); if (!strncmp(d->report, "ask", 3)) d->report[0] = 0; }
    }
#ifdef DSR_RESUME
    dsr_keep(f, d);
#endif
    fclose(f);
    dsr_wirerow(d);
    if (d->rules < 3) dsr_sweep(d);      /* after the last row */
    dsr_settle(d);
    if (d->rules >= 3) dsr_sweep(d);      /* in the order the next row will do it */
    dsr_cbsync(d);
    dsr_note(d);
    return d->n > 0;
}
#endif
