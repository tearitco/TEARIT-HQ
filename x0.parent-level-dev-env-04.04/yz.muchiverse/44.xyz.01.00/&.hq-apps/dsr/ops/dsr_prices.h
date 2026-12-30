/* dsr_prices.h - how prices move in games under rule 4 (new games since 2026-12-29; companies.pdl PRICES | 4). Older games replay under the old rule.
 * Why: a robot player that sold dear stock short earned 67% a year. The old rule (8% a month toward 1.1 times book) was an invention, and it made nearly
 * every cheap stock rise about half in a year. SEEN in the owner's copy of the reference game and in its saved games:
 *   prices follow earnings and interest rates, not book; below about 0.87 of book something holds them; cheap stocks stay cheap (41% of those under 0.8 of
 *   book were higher 8 months later); a step closes 0 to 10% of the gap, more when results are out, and one in five goes the wrong way; company news is
 *   1 to 18% either way; a month spreads 10 to 14% for a company and 4 to 8% for the whole market; the last month's move carries on a little (+0.1).
 *   Goods spread 10 to 13% a month and lose most of a deviation in a year.
 * OURS: a usual price-to-book for each company (its own at the start) stands in for the reference's price-to-earnings, because our companies earn less on
 *   their book than theirs; the market gets used to a new price within the month; all sizes not listed above. */
#ifndef PX_USED
#define PX_USED 1      /* divides how much of a new price the market gets used to each month: 1 is all of it, so a price has no memory of an old one */
#endif
#ifndef PX_LIFT
#define PX_LIFT 8      /* swings of this size pull the typical price down about 1% a month; this gives it back */
#endif
#ifndef PX_FLOOR
#define PX_FLOOR 2
#endif
#ifndef PX_LEVEL
#define PX_LEVEL 1800
#endif
#ifndef PX_LOW
#define PX_LOW 500
#endif
#ifndef PX_HOME
#define PX_HOME 2000
#endif
static long long px_draw(unsigned long long *r, long long span) { *r = dsr_mix(*r + 0x9e37ULL); return (long long)(*r % (unsigned long long)(2 * span + 1)) - span; }      /* -span to +span */
/* the whole market's month, in thousandths; the same for every company */
static long long px_market(Dsr *d) {
    if (er_on(d)) { unsigned long long q = dsr_mix((unsigned long long)d->seed * 6700417ULL + (unsigned long long)d->month * 257ULL);      /* the market's mood swings wide and slowly: a multiple of 10 to 30 over the saves */
        if (!d->mkmood) d->mkmood = 1000; d->mkmood = dsr_clamp(d->mkmood + px_draw(&q, 85) + (1000 - d->mkmood) / 30, 650, 1650); return px_draw(&q, 95); }
    unsigned long long r = dsr_mix((unsigned long long)d->seed * 6700417ULL + (unsigned long long)d->month * 257ULL);
    if (!d->mkmood) d->mkmood = 1000;
    d->mkmood = dsr_clamp(d->mkmood + px_draw(&r, 40) + (1000 - d->mkmood) / 12, 700, 1400); long long a = 0; int n = 0; for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (c->shares && c->kind != 3 && c->book > 0) { a += dsr_clamp(c->price * 1000 / c->book, 0, 4000); n++; } }
    return px_draw(&r, 95) + (n ? dsr_clamp((PX_LEVEL - a / n) / 80, -12, 12) : 0); }      /* seen: the middle company between 1.4 and 3.9 times book over eight saves */
#ifndef PX6_USED
#define PX6_USED 95
#endif
#ifndef PX6_PART
#define PX6_PART 121
#endif
#ifndef PX6_BACK
#define PX6_BACK 72
#endif
/* rule 6: toward what its earnings are worth. What the market pays above or below that is a habit (mood) that takes in the chance part of each move and fades
 * over years; news about earnings goes on working for months. That gives the slow trends seen in eight saved games: over 12 months prices spread 1.4 to 2
 * times what unconnected months would give (ours 1.45), last year's losers do no better than its winners, and a cheap stock is not a sure gift. */
static void px_month6(Dsr *d, DsrCo *c, unsigned long long r, long long market, long long earn) {
    long long p = c->price, eb = earn * 100000 / c->book - c->luck * 10 / 12; if (!c->mood) c->mood = 1000; if (!c->fair && !c->e0) c->eref = eb;      /* new here */
    c->eref += (eb - c->eref) / 4; c->fair = er_worth(d, c);
    long long t = c->fair * c->mood / 1000 * d->mkmood / 1000, gap = c->book * t / 1000 - p, part = d->month % 3 == 0 ? PX6_PART * 5 / 4 : (long long)(dsr_mix(r + 1) % PX6_PART), calm = dsr_clamp(p * 1000 / c->book, 500, 1000); if (dsr_mix(r + 2) % 5 == 0) part = -part / 2;
    long long by = dsr_clamp(gap * part / 1000, -p / 5, p / 5);
    if (c->nh > 1 && c->hp[c->nh - 2] > 0) by += dsr_clamp(p - c->hp[c->nh - 2], -p / 4, p / 4) / 10;
    long long nz = px_draw(&r, 200) + market; if (dsr_mix(r + 3) % 20 == 0) nz += px_draw(&r, 180); by += p * (nz * calm / 1000 + PX_LIFT * calm / 1000 * calm / 1000) / 1000;
    if (by < 0 && p * 1000 / c->book < 550) by /= PX_FLOOR;
    p += by; c->price = p < 1 ? 1 : p;
c->mood = dsr_clamp(c->mood + c->mood * (nz - market) * calm / 1000 * PX6_USED / 100000 + (1000 - c->mood) / PX6_BACK, 300, 3000); }      /* only the chance part becomes habit; news about earnings goes on working for months, which gives the slow trends seen in the saved games */
static void px_month(Dsr *d, DsrCo *c, unsigned long long r, long long market, long long earn) {
    if (er_on(d)) { px_month6(d, c, r, market, earn); return; }
    long long p = c->price, eb = earn * 100000 / c->book, pb = p * 1000 / c->book;      /* eb: a month's earnings on book, 400 is usual */
    if (!c->pm) { c->pm = c->pm0 = c->born >= 0 ? 1100 : dsr_clamp(pb, 350, 6000); c->mood = 1000; c->eref = eb; }
    c->mood = dsr_clamp(c->mood + px_draw(&r, 60) + (1000 - c->mood) / 12, 600, 1500);
    long long f = 1000 + dsr_clamp((eb - c->eref) * 3 / 4, -350, 350), rt = dsr_clamp(d->rate > 0 ? d->rate0 * 1000 / d->rate : 1500, 700, 1400);
    c->eref += (eb - c->eref) / 24;      /* what was good news becomes the usual */
    long long t = c->pm * f / 1000 * c->mood / 1000 * d->mkmood / 1000 * rt / 1000, low = c->pm0 < PX_LOW ? c->pm0 : PX_LOW;
    long long gap = c->book * t / 1000 - p, part = d->month % 3 == 0 ? 250 : (long long)(dsr_mix(r + 1) % 201); if (p > 1200 && dsr_mix(r + 2) % 5 == 0) part = -part / 2;
    long long by = gap * part / 1000; if (llabs(by) * 5 > p) by /= 5;
    if (c->nh > 1 && c->hp[c->nh - 2] > 0) by += dsr_clamp(p - c->hp[c->nh - 2], -p / 4, p / 4) / 10;
    by += p * (px_draw(&r, 190) + market + PX_LIFT) / 1000; if (dsr_mix(r + 3) % 20 == 0) by += p * px_draw(&r, 180) / 1000;
    if (by < 0 && pb < low) by /= PX_FLOOR;      /* held up near there, not carried back */
    if (pb > 4000) by -= p * dsr_clamp((pb - 4000) / 100, 0, 60) / 1000;      /* OURS: far above any usual price buyers get scarce. Seen: one company in ten stands above 3 to 8 times book */
    p += by; if (p < 1) p = 1; c->price = p; pb = p * 1000 / c->book;
    { long long now = pb * 1000 / c->mood * 1000 / d->mkmood; c->pm = dsr_clamp(c->pm + (now - c->pm) / PX_USED + (c->pm0 - c->pm) / PX_HOME, 250, 9000); } }
