/* dsr_botco.h - a computer player's own holding company, in games under rule 13 (new games since 2026-12-30; companies.pdl PRICES | 13). Older games replay as before:
 * there the computer players only buy and sell a lot of stock at a time.
 * SEEN in the reference: at its turn a computer player founded a holding company of its own, took control of it and made itself chief executive.
 * OURS: it does so at its first turn with four fifths of its cash (the reference's amount is not known), again after two years if the company is gone, and
 * the company then buys and sells by the same simple rule as its owner, staying with one stock until it has a fifth of it. */
static int dsr_newco(Dsr *d, long long cents, int kind, const char *ind, const char *sym, const char *name);      /* dsr_corp.h */
static void dsr_csell(Dsr *d, int a, int b); static void dsr_cbuy(Dsr *d, int a, int b);
static long long dsr_startleast(const Dsr *d);
/* the computer player's company now, -1 = none */
static int dsr_botco_has(Dsr *d, int b) {
    int a = d->bco[b] - 1;
    if (a >= 0 && (a >= d->n || d->co[a].shares <= 0 || d->co[a].bot[b] * 5 < d->co[a].shares || d->co[a].held >= d->co[a].bot[b])) { d->bco[b] = 0; a = -1; }      /* liquidated, or no longer its to run */
    return a; }
static int dsr_botcan(const Dsr *d, int b, long long cents) { return !(d->n >= DSR_MAX || d->shares <= 0 || cents < dsr_startleast(d) || (d->bco_at[b] && d->month < d->bco_at[b] + 24)); }
static void dsr_botfound(Dsr *d, int b, long long cents) {
        char tick[12], name[48]; int a;
        snprintf(tick, sizeof tick, "BOT%d", b + 1); for (int k = 2; dsr_find(d, tick) >= 0 && k < 100; k++) snprintf(tick, sizeof tick, "BOT%d%c", b + 1, 'A' + k % 26);
        snprintf(name, sizeof name, "Bot-%d Holding Company", b + 1);
        a = dsr_newco(d, cents, 0, DSR_HOLDCO, tick, name); d->co[a].bot[b] = d->shares; d->bcash[b] -= cents; d->bco[b] = a + 1; d->bco_at[b] = d->month ? d->month : 1;
        char msg[128]; snprintf(msg, sizeof msg, "bot-%d starts %s (%s) and is its chief executive.", b + 1, name, tick); dsr_say(d, msg); }
static void dsr_botcobuy(Dsr *d, int b, int a, int best) {
    int before = dirt_botruns(d, best, b); dsr_cbuy(d, a, best);
    if (!before && dirt_botruns(d, best, b)) { char msg[128]; snprintf(msg, sizeof msg, "%s now controls %s.", d->co[a].tick, d->co[best].tick); dsr_say(d, msg); }
}
static void dsr_botco(Dsr *d, int b) {
    int a = dsr_botco_has(d, b);
    if (a < 0) { long long cents = d->bcash[b] * 4 / 5; if (dsr_botcan(d, b, cents)) dsr_botfound(d, b, cents); return; }
    DsrCo *A = &d->co[a];
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (i != a && A->own[i] > 0 && c->shares && !dsr_halted(d, i) && c->price * 100 > dsr_value(c) * (120 + 15 * b)) { dsr_csell(d, a, i); break; } }
    int best = -1, have = 0;
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; long long mine = A->own[i] + c->bot[b];
        if (i == a || !c->shares || c->kind == 3 || dsr_isholdco(c) || dsr_halted(d, i) || c->price > dsr_value(c) || c->held + dsr_botheld(c) + d->lot > c->shares || A->cash < or_cost(d, d->lot, or_open(d, c, d->lot))) continue;
        int h = A->own[i] > 0 && mine * 100 < c->shares * 25;      /* one it has begun on, until it is well in control */
        if (best < 0 || h > have || (h == have && c->price * dsr_value(&d->co[best]) < d->co[best].price * dsr_value(c))) { best = i; have = h; } }
    if (best >= 0) dsr_botcobuy(d, b, a, best);
}
