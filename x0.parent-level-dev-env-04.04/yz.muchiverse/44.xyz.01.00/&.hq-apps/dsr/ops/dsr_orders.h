/* dsr_orders.h - what an order does to the price, in games under rule 10 (new games since 2026-12-30; companies.pdl PRICES | 10). Older games replay as before:
 * there every buy and sale moved the price by a fifth of the part of the company traded, and a 1% commission came on top.
 * SEEN in the reference (its buy, tender, sale, short, cover and forced sale routines; the buys and tenders agree to the cent with trades from a recorded run at level 3):
 *   Open market, up to 5% held: you pay the market and 0.15% times the level for every 1% of the company. No other commission. Then the market stands half way to what you paid.
 *   Tender offer, over 5%: a premium of 2% + 0 to 5 (by who buys what, and when) + 0.05 for each 1% bought + 0.1 for each 1% up to 25 + 5 times the part of the public's stock,
 *   at least 5%, and 18% when it comes to more than 15; the 1% fee is in the price. The market then stands half way to it.
 *   A sale goes 1% of the company at a time, each at 0.8% less than the one before, down to a floor of 80 to 90% of where it began. No other commission.
 *   Afterwards the price comes back to at least 90 to 99% of where it began.
 *   Selling short: the market less 0.43% times the level for every 1%, at most 10% less; the market then stands half way. Buying back: 0.5% more for each 1%.
 *   A sale the bank forces: 1% at a time at 99% of the market, which falls 0.5% each time, to 80% at most, and does not come back.
 *   Shares of a fund: 1% over the market to buy, 1% under to sell, and the market does not move.
 * OURS: an order for less than 1% of a company is priced as 1% and moves the market by its part; the dice are fixed by the company, the month and what is held, so that a
 *   price you are shown is the price you get; the help of the reference speaks of a 1% commission on open market trades, which its routines do not take. */
#define OR_K 1000LL
static unsigned long long or_dice(const Dsr *d, const DsrCo *c, unsigned long long k) { return er_mix(d, (unsigned long long)(c - d->co) * 64 + k, (unsigned long long)d->month * 1000003ULL + (unsigned long long)c->held * 31 + (unsigned long long)c->corp * 17 + (unsigned long long)c->price); }
static long long or_bp(const DsrCo *c, long long q) { return c->shares > 0 ? (long long)((__int128)q * 10000 / c->shares) : 0; }      /* the order in hundredths of a percent of the company */
static int or_level(const Dsr *d) { return d->level > 0 ? d->level : 1; }
static long long or_up(__int128 v, long long by) { return (long long)((v + by - 1) / by); }
/* where the market stands after a trade of bp at px: half way, or for less than 1% that part of it */
static long long or_half(const DsrCo *c, long long bp, long long px) { long long by = (px - c->price) / 2; if (bp < 100) by = by * bp / 100; long long p = c->price + by; return p > 1 ? p : 1; }
static long long or_open(const Dsr *d, const DsrCo *c, long long q) { if (c->kind == 3) return or_up((__int128)c->price * 101, 100); long long bp = or_bp(c, q); if (bp < 100) bp = 100; return or_up((__int128)c->price * (10000000 + 1500LL * or_level(d) * bp / 100 * 10), 10000000); }
/* who: 0 for the player, or the number of the company that buys and 1 */
static long long or_tender(const Dsr *d, const DsrCo *c, int who, long long q) {
    long long bp = or_bp(c, q), pub = c->shares - c->held - dsr_botheld(c), p = 200 + 100 * ((who + (c - d->co) + d->month % 12 + 1 + 2027 + d->month / 12) % 6);
    p += bp / 20 + (bp < 2500 ? bp : 2500) / 10 + (pub > 0 ? 100 * ((q * 10 + pub) / (2 * pub)) : 500); if (p < 500) p = 500; if (p > 1500) p = 1800;
    return or_up((__int128)c->price * (10000 + p) * 101, 1000000); }
/* a sale of q: the average price; *after = where the market is left. kind 0 a player's, 1 a computer player's (it does not come back), 2 forced by the bank */
static long long or_sell(const Dsr *d, const DsrCo *c, long long q, int kind, long long *after) {
    if (c->kind == 3) { *after = c->price; long long p = c->price * 99 / 100; return p > 0 ? p : 1; }
    long long bp = or_bp(c, q), start = c->price * OR_K, p = start, floor_ = kind == 2 ? start / 10 * 8 : start / 1000 * (800 + (long long)(or_dice(d, c, 1) % 101)); __int128 sum = 0;
    int cut = kind == 2 ? 995 : 992; if (bp < 1) bp = 1;
    for (long long left = bp; left > 0; left -= 100) { long long x = left < 100 ? left : 100, next = p / 1000 * cut; if (next < floor_) next = floor_; sum += (__int128)(kind == 2 ? p / 100 * 99 : next) * x; p -= (p - next) * x / 100; }
    if (!kind) { long long back = start / 1000 * (900 + (long long)(or_dice(d, c, 2) % 91)); if (p < back) p = back; }
    *after = p / OR_K > 1 ? p / OR_K : 1; long long px = (long long)(sum / bp / OR_K); return px > 1 ? px : 1; }
static long long or_short(const Dsr *d, const DsrCo *c, long long q) { long long bp = or_bp(c, q), cut = 430LL * or_level(d) * (bp < 100 ? 100 : bp); if (cut > 1000000) cut = 1000000; long long p = (long long)((__int128)c->price * (10000000 - cut) / 10000000); return p > 1 ? p : 1; }
/* buying back q shares sold short: the average price; *after = the market then */
static long long or_cover(const DsrCo *c, long long q, long long *after) {
    if (c->kind == 3) { *after = c->price; return or_up((__int128)c->price * 101, 100); }
    long long bp = or_bp(c, q), p = c->price * OR_K; __int128 sum = 0; if (bp < 1) bp = 1;
    for (long long left = bp; left > 0; left -= 100) { long long x = left < 100 ? left : 100, next = p + p / 200; sum += (__int128)next * x; p += (next - p) * x / 100; }
    *after = p / OR_K; return or_up(sum / bp, OR_K); }
/* the fee on stock trades: under rule 10 it is in the price already */
static long long or_cost(const Dsr *d, long long q, long long px) { return d->rules >= 10 ? q * px : dsr_cost(d, q, px); }
static long long or_got(const Dsr *d, long long q, long long px) { return d->rules >= 10 ? q * px : dsr_proceeds(d, q, px); }
/* the fewest of the q shares held that a forced sale must sell to raise need */
static long long or_raise(const Dsr *d, const DsrCo *c, long long need, long long have) { long long lo = 1, hi = have, to; while (lo < hi) { long long m = (lo + hi) / 2; if (m * or_sell(d, c, m, 2, &to) >= need) hi = m; else lo = m + 1; } return lo; }
