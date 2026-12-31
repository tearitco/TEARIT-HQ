/* dsr_dirt.h - rumors, harassing lawsuits and bad karma, in games under rule 11 (new games since 2026-12-30; companies.pdl PRICES | 11). Older games replay as before:
 * there a rumor took 5 to 12% off, one in four was traced to you for a twentieth of your cash, a suit was sometimes thrown out, and bad karma halved every year.
 * SEEN in the reference (its rumor, suit and month routines; one rumor watched took 6% off):
 *   A rumor takes 3 to 15% off the price and hurts the management. Bad karma goes up 1, and 1 more while it is under 6. Over 9 nobody listens any more.
 *   Over 6 the company sues you for slander. At the end of the month, with a karma of 8 or more, the court gives it 20 to 30% of all you are worth;
 *   under 8 the rumor hurts the management once more and your karma goes up 1. Until then no second rumor is believed.
 *   The computer player answers with a rumor about your biggest holding: 15% off.
 *   A suit costs you 100 to 500 million, and the other side as much, less a tenth for each step your law firm is better (more if it is worse). A company that sues
 *   loses 1.00 of its share price for each 100 million. Karma goes up 2. It runs 4 months and your karma, less the step, at least 3; one suit at a time against a company, ten in all.
 *   Karma does not fade.
 * OURS: 100 million is d->step here; the hurt to the management is 36 (then 50) of our scale of 720; the other side always has an average law firm; the answer comes with the
 *   month's end. NOT HERE YET: rumors and suits a computer player starts by itself, which the reference has from level 2 and 3 on, against small players. */
static unsigned dirt_dice(const Dsr *d, int i, unsigned long long k, unsigned n) { return (unsigned)(er_mix(d, 52000ULL + (unsigned long long)i, (unsigned long long)dsr_today(d) * 64 + (unsigned long long)d->rumors * 7 + k) % n); }
static int dirt_step(const Dsr *d) { return d->set[SET_LAW] - 1; }      /* your law firm against an average one: -1, 0, 1 */
static int dirt_months(const Dsr *d) { int m = d->karma + 2 + 4 - dirt_step(d); return m < 3 ? 3 : m; }
static int dirt_suits(const Dsr *d, int t) { int n = 0; for (int p = 0; p <= d->n; p++) for (int j = 0; j < d->n; j++) if ((t < 0 || j == t) && d->month < d->suit_till[p][j]) n++; return n; }
static void dirt_fall(Dsr *d, int i, int keep, int mgmt) { DsrCo *c = &d->co[i]; c->price = c->price * keep / 1000; if (c->price < 1) c->price = 1; if (!c->kind) { c->eff -= mgmt; if (c->eff < -720) c->eff = -720; } }
static void dirt_rumor(Dsr *d, int i) {
    if (i < 0 || !d->co[i].shares || d->co[i].kind == 3 || d->rum_pend || d->karma > 9) return;
    int keep = 850 + (int)dirt_dice(d, i, 1, 121); d->rumors++; d->rum_at = d->month + 1; d->rum_pend = i + 1;
    dirt_fall(d, i, keep, 36); d->karma++; if (d->karma < 6) d->karma++;
    snprintf(d->last, sizeof d->last, "%s falls %d.%d%% on Street rumors.%s", d->co[i].tick, (1000 - keep) / 10, (1000 - keep) % 10, d->karma > 6 ? " It sues you for slander." : ""); }
static void dirt_month(Dsr *d) {
    if (d->rules < 11) { if (d->month % 12 == 0) d->karma /= 2; return; }      /* the Street forgets slowly (OURS, older games) */
    int i = d->rum_pend - 1; char msg[128]; if (i < 0) return; d->rum_pend = 0; if (d->out) return;
    if (i < d->n && d->co[i].shares) { DsrCo *c = &d->co[i];
        if (d->karma >= 8) { long long w = dsr_worth(d), sum = w > 0 ? w / 1000 * (200 + (long long)dirt_dice(d, i, 2, 101)) : 0;
            dsr_cash(d, -sum); dsr_cocash(c, sum); c->book += sum / c->shares; snprintf(msg, sizeof msg, "Court: you must pay %s %lld.%02lld for spreading false rumors.", c->tick, sum / 100, sum % 100); dsr_say(d, msg); }
        else { if (!c->kind) { c->eff -= 50; if (c->eff < -720) c->eff = -720; } d->karma++; snprintf(msg, sizeof msg, "%s says false rumors are hurting its business.", c->tick); dsr_say(d, msg); } }
    if (d->nbots > 0) { int big = -1; for (int j = 0; j < d->n; j++) { const DsrCo *c = &d->co[j]; if (c->held > 0 && c->shares && c->kind != 3 && !dsr_halted(d, j) && (big < 0 || c->held * c->price > d->co[big].held * d->co[big].price)) big = j; }
        if (big >= 0) { dirt_fall(d, big, 850, 36); snprintf(msg, sizeof msg, "A rival answers with rumors about your %s: down 15%%.", d->co[big].tick); dsr_say(d, msg); } } }
static void dirt_sue(Dsr *d, int p, int t, long long cents) {
    DsrCo *T = &d->co[t]; long long theirs = cents - cents * dirt_step(d) / 10; int m = dirt_months(d);
    if (p < 0) dsr_cash(d, -cents); else { DsrCo *P = &d->co[p]; dsr_cocash(P, -cents); P->book -= cents / P->shares; if (P->book < 1) P->book = 1; long long cut = cents * 100 / (d->step > 0 ? d->step : 1), to = P->price - cut, least = P->price < 50 ? P->price : 50; P->price = to > least ? to : least; }
    d->suit_till[p + 1][t] = (short)(d->month + m); d->karma += 2;
    dsr_cocash(T, -theirs); T->book -= theirs / T->shares; if (T->book < 1) T->book = 1;
    snprintf(d->last, sizeof d->last, "%s file%s a nuisance suit. %s must spend %lld.%02lld to defend it.", p < 0 ? "You" : d->co[p].tick, p < 0 ? "" : "s", T->tick, theirs / 100, theirs % 100); }
