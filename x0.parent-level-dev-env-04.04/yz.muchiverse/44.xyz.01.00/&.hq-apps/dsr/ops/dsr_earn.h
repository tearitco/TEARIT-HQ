/* dsr_earn.h - what companies earn, pay out and are worth, in games under rule 6 (new games since 2026-12-30; companies.pdl PRICES | 6). Older games replay as before.
 * Why: under the older rules nearly every company earned 3.6% on its net worth and none lost money, so after ten years the middle one sold for half its net worth.
 * SEEN in 12 saved games of the reference (900 to 1000 companies each):
 *   the middle company earns 5 to 16% a year on net worth, a tenth earn 14 to 31%, and 7 to 32% lose money; 13 to 56% of the spread lies between industries;
 *   a company's return is still like itself 8 months later (correlation 0.56) and hardly after three years (0.15);
 *   a price is earnings times 10 to 30, the multiple moving with the market; companies that earn little or lose money sell for 0.75 to 1.45 times net worth;
 *   80 to 95% of companies pay a dividend, 0.6 to 1.2% of the price in the middle and up to about 4%.
 * OURS: the sizes below, fitted to that; when a dividend is reviewed; that demand follows an industry's size within about four years; the lines between
 *   the credit ratings and the analysts' rating, which now ask what the company is worth on its earnings. */
#ifndef ER_MEAN
#define ER_MEAN 950      /* hundredths of a percent a year before tax, on top of what every company earns */
#endif
#ifndef ER_KEEP
#define ER_KEEP 970      /* thousandths of a lasting deviation left after a month */
#endif
#ifndef ER_CO
#define ER_CO 1100       /* how far companies lie apart for good reasons (one standard deviation) */
#endif
#ifndef ER_IND
#define ER_IND 750       /* and whole industries */
#endif
#ifndef ER_LUCK
#define ER_LUCK 800      /* and the luck of a few months, which the market does not pay for */
#endif
#ifndef ER_PE
#define ER_PE 24
#endif
#ifndef ER_HOPE
#define ER_HOPE 20       /* percent of the way back to the usual that the market already counts on: weak earners sell at higher multiples */
#endif
#ifndef ER_SOFT
#define ER_SOFT 300
#endif
#ifndef ER_FLOOR
#define ER_FLOOR 750
#endif
static int dsr_isholdco(const DsrCo *c);
static int er_on(const Dsr *d) { return d->rules >= 6; }
static long long er_draw(unsigned long long r, long long span) { return (long long)(r % (unsigned long long)(2 * span + 1)) - span; }
static unsigned long long er_mix(const Dsr *d, unsigned long long a, unsigned long long b) { return dsr_mix((unsigned long long)d->seed * 9176941ULL + a * 65537ULL + b * 769ULL + 11); }
/* where a deviation stands before the first month: about as spread as it stays later (three draws, so the middle is fuller than the ends) */
static long long er_first(const Dsr *d, unsigned long long who, long long span) { long long v = 0; for (int k = 0; k < 3; k++) v += er_draw(er_mix(d, who, 900001ULL + (unsigned long long)k), span); return v; }
/* a month's step: ER_KEEP of the old deviation and a draw that keeps the spread at sd */
static long long er_next(long long v, long long sd, unsigned long long r) { return v * ER_KEEP / 1000 + er_draw(r, sd * 421 / 1000); }
static unsigned long long er_name(const char *s) { unsigned long long h = 5381; while (*s) h = h * 33 + (unsigned char)*s++; return h % 1000003ULL + 1000; }
static int er_slot(Dsr *d, const char *ind) {
    for (int k = 0; k < d->er_n; k++) if (!strcmp(d->er_ind[k], ind)) return k;
    if (d->er_n >= DSR_NIND) return -1;
    memmove(d->er_ind[d->er_n], ind, strlen(ind) < sizeof(d->er_ind[0]) ? strlen(ind) + 1 : sizeof(d->er_ind[0])); d->er_ind[d->er_n][sizeof(d->er_ind[0]) - 1] = 0; d->er_iv[d->er_n] = er_first(d, er_name(d->er_ind[d->er_n]), ER_IND); return d->er_n++; }
static int er_has(const DsrCo *c) { return c->shares > 0 && !c->kind && !dsr_isholdco(c); }
/* a company's extra return for the coming month, settled before anyone earns */
static void er_set(Dsr *d, int i, int step) {
    DsrCo *c = &d->co[i]; if (!er_has(c)) { c->er = c->luck = 0; return; }
    if (!c->erk) { c->erk = 1; c->prof = c->born >= 0 ? 0 : (int)er_first(d, (unsigned long long)i, ER_CO); }
    else if (step) c->prof = (int)er_next(c->prof, ER_CO, er_mix(d, (unsigned long long)i, (unsigned long long)d->month));
    c->luck = (int)(c->luck * 4 / 5 + (step ? er_draw(er_mix(d, (unsigned long long)i, 500000ULL + (unsigned long long)d->month), ER_LUCK * 104 / 100) : 0));
    int k = er_slot(d, c->ind); c->er = (int)dsr_clamp(ER_MEAN + c->prof + c->luck + (k >= 0 ? d->er_iv[k] : 0), -6000, 9000); }
static void er_step(Dsr *d) {
    if (!er_on(d)) return;
    for (int k = 0; k < d->er_n; k++) d->er_iv[k] = er_next(d->er_iv[k], ER_IND, er_mix(d, er_name(d->er_ind[k]), (unsigned long long)d->month));
    for (int i = 0; i < d->n; i++) er_set(d, i, 1); }
/* what it is worth in thousandths of net worth: its usual earnings times the usual multiple at today's interest, and never far under net worth. eref: a month's
 * earnings before tax, in hundred-thousandths of net worth */
static long long er_worth(const Dsr *d, const DsrCo *c) {
    long long rt = dsr_clamp(d->rate > 0 ? d->rate0 * 1000 / d->rate : 1500, 700, 1400), v; rt = 1000 + (rt - 1000) / 2;      /* over the saves the multiple follows interest only weakly */
    long long usual = d->grow * 100 + ER_MEAN * 10 / 12; v = (c->kind ? c->eref : c->eref + (usual - c->eref) * ER_HOPE / 100) * 12 * (100 - d->tax) * ER_PE / 10000 * rt / 1000;
    { long long h = (v - ER_FLOOR) / 2, s = h * h + ER_SOFT * ER_SOFT, q = 1; while (q * q < s) q += q < 64 ? 1 : q / 32; return (v + ER_FLOOR) / 2 + q; } }      /* no hard corner: a poor earner may do better one day, and the market pays a little for that */
/* its yearly dividend, by its own taste for paying: one in eight pays nothing; never more than half of what it earns, nothing after a loss */
static void er_div(Dsr *d, int i) {
    DsrCo *c = &d->co[i]; unsigned long long r = er_mix(d, (unsigned long long)i, 800003ULL); long long yld = r % 8 == 0 ? 0 : 20 + (long long)(r / 8 % 110) + (long long)(r / 1000 % 110); if (r / 100000 % 6 == 0) yld *= 2;      /* hundredths of a percent of the price */
    long long e = c->eref * c->book * 12 / 100000 * (100 - d->tax) / 100, v = c->price * yld / 10000; if (v > e / 2) v = e / 2; if (v < 0) v = 0;
    c->div = (int)(v > 2000000000LL ? 2000000000LL : v); }
static void er_divs(Dsr *d) {      /* once a year, each in its own quarter; whoever controls a company sets its dividend himself */
    if (!er_on(d)) return;
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->shares || c->kind == 3 || dsr_isholdco(c) || (d->hum > 1 ? dsr_whose(d, c) >= 0 : dsr_control(d, c))) continue;
        if ((d->month / 3 + i) % 4 == 0 || (c->div && c->eref < 0)) er_div(d, i); } }
static void er_open(Dsr *d) {
    d->er_n = 0; for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; c->er = c->prof = c->erk = c->luck = 0; c->fair = c->e0 = 0; }
    if (!er_on(d)) return;
    d->mkmood = 1000 + er_draw(er_mix(d, 7, 7), 250);
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->shares || c->kind == 3) continue; er_set(d, i, 0);
        c->eref = (c->kind ? 450 : d->grow * 100 + c->er * 10 / 12); c->mood = 1000 + er_draw(er_mix(d, (unsigned long long)i, 700001ULL), 300); c->pm = c->pm0 = 1000; c->fair = er_worth(d, c);
        c->price = c->book * c->fair / 1000 * c->mood / 1000 * d->mkmood / 1000; if (c->price < 1) c->price = 1;
        c->last_price = c->price_start = c->hp[0] = c->hh[0] = c->hl[0] = c->price; c->e0 = c->eref * c->book * 12 / 100000 * (100 - d->tax) / 100; er_div(d, i); } }
