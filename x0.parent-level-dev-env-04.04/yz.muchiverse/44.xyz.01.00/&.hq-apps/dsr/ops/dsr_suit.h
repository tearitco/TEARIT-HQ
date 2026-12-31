/* dsr_suit.h - antitrust suits with an offer to settle and a trial (2026-12-29). From the reference help: a firm with over half of an industry may be
 * sued by another in it; there is a good chance over 50 percent and near certainty at 75; the better law firm helps and costs more; before the trial
 * the side you run names a sum to settle for, which the other may take; the ruling is announced later; and a firm you let grow past half is sued too.
 * OURS, never watched: the claim is a tenth of the defendant's net worth and at most what the plaintiff itself is worth, business assets are sold for what cash does not cover, the trial comes three months after filing, a firm over
 * half is sued with a chance of one in twelve a month, not again for two years, and an offer no one answers goes to trial. A suit before 2026-12-29
 * (ATRUST) was decided at once; those rows replay as they did. Rows: TRUST|1 (others sue)   AT2|A|offer (0 = trial)   ATA|offer (0 = trial) */
static int at_odds(const Dsr *d, int share, int mine) { int law = d->set[SET_LAW] == 0 ? -15 : d->set[SET_LAW] == 2 ? 15 : 0, o = 2 * share - 60 + (mine ? law : -law); return o > 95 ? 95 : o < 5 ? 5 : o; }
static long long at_claim(const Dsr *d, int a, int b) { const DsrCo *A = &d->co[a], *B = &d->co[b]; long long v = B->book * B->shares / 10, w = A->book * A->shares, h = B->cash + dsr_opassets(d, b) / 2; if (w < v) v = w; return v < h ? v : h; }
static long long at_fee(const Dsr *d) { return d->step * dsr_lawfee[d->set[SET_LAW]] / 100; }
/* what the companies you control sell of an industry, in percent, and the largest of them */
static int at_group(const Dsr *d, const char *ind, int *big) {
    long long all = 0, mine = 0, top = -1; *big = -1;
    for (int j = 0; j < d->n; j++) { const DsrCo *m = &d->co[j]; if (!m->shares || m->kind || strcmp(m->ind, ind)) continue; all += m->sales; if (dsr_control(d, m)) { mine += m->sales; if (m->sales > top) { top = m->sales; *big = j; } } }
    return all ? (int)(mine * 100 / all) : 0; }
static const char *at_why(const Dsr *d, int a) {
    const char *w = dsr_trustwhy(d, a); if (w) return w; if (d->at_due[a]) return "Its suit is still in court.";
    if (at_claim(d, a, dsr_defendant(d, a)) < 100) return "There is nothing to win."; return 0; }
/* a sum moves from the loser to the winner: income for one, a cost for the other */
static void at_pay(Dsr *d, int from, int to, long long v) {
    DsrCo *F = &d->co[from]; if (v <= 0) return; long long rest = v - F->cash, op = dsr_opassets(d, from); if (rest > 0 && op > 0) F->sales -= (long long)((__int128)F->sales * (rest < op ? rest : op) / op);      /* sold to pay: it sells that much less */
   
    dsr_cocash(F, -v); ct_book(d, from, -v); F->taxloss += v; dsr_cocash(&d->co[to], v); ct_book(d, to, v); ct_tax(d, to, v); }
static void at_lawyer(Dsr *d, int a) { long long f = at_fee(d); if (f > d->co[a].cash) f = d->co[a].cash; dsr_cocash(&d->co[a], -f); ct_book(d, a, -f); }
static unsigned long long at_mix(const Dsr *d, int a, unsigned long long salt) { return dsr_mix((unsigned long long)d->seed * 31337ULL + (unsigned long long)d->month * 977ULL + (unsigned long long)a * 131ULL + salt); }
/* the least the plaintiff takes, or the most the defendant pays, against the claim: about what the odds make it worth */
static long long at_worth(const Dsr *d, int a, long long claim, int odds) { return (long long)((__int128)claim * odds / 100 * (70 + (long long)(at_mix(d, a, 5) % 41)) / 100); }

static void at_file(Dsr *d, int a, long long offer) {
    int b = dsr_defendant(d, a); long long claim = at_claim(d, a, b); d->co[a].sued = d->month; at_lawyer(d, a);
    if (offer > 0 && offer <= at_worth(d, a, claim, at_odds(d, dsr_share(d, b), 1))) { at_pay(d, b, a, offer);
        snprintf(d->last, sizeof(d->last), "%s settles: it pays %s %lld.%02lld.", d->co[b].tick, d->co[a].tick, offer / 100, offer % 100); return; }
    d->at_due[a] = d->month + 3; d->at_def[a] = b; d->at_sum[a] = claim;
    snprintf(d->last, sizeof(d->last), "%s%s sues %s for antitrust. Trial in 3 months.", offer > 0 ? "No settlement. " : "", d->co[a].tick, d->co[b].tick); }
static void at_answer(Dsr *d, long long offer) {
    int b = d->ad_co, a = d->ad_by; d->ad_ask = 0; if (offer > d->ad_sum) offer = d->ad_sum;
    if (offer > 0 && offer >= at_worth(d, a, d->ad_sum, at_odds(d, d->ad_pct, 0))) { at_pay(d, b, a, offer); d->ad_due = 0;
        snprintf(d->last, sizeof(d->last), "%s takes %lld.%02lld and drops its antitrust suit.", d->co[a].tick, offer / 100, offer % 100); return; }
    at_lawyer(d, b); snprintf(d->last, sizeof(d->last), "%s%s goes to trial against %s.", offer > 0 ? "It refuses. " : "", d->co[b].tick, d->co[a].tick); }
static void at_rule(Dsr *d, int a, int b, long long sum, int odds) {
    char msg[128]; if (!d->co[a].shares || !d->co[b].shares) { snprintf(msg, sizeof msg, "The antitrust suit of %s and %s lapses.", d->co[a].tick, d->co[b].tick); dsr_say(d, msg); return; }
    if ((int)(at_mix(d, a, 9) % 100) >= odds) { snprintf(msg, sizeof msg, "%s loses its antitrust suit against %s.", d->co[a].tick, d->co[b].tick); dsr_say(d, msg); return; }
    { long long h = d->co[b].cash + dsr_opassets(d, b) / 2; if (sum > h) sum = h; } at_pay(d, b, a, sum); if (!dsr_halted(d, b)) { DsrCo *B = &d->co[b]; B->price = B->price * 92 / 100; if (B->price < 1) B->price = 1; }
    snprintf(msg, sizeof msg, "%s wins its antitrust suit: %s must pay %lld.%02lld.", d->co[a].tick, d->co[b].tick, sum / 100, sum % 100); dsr_say(d, msg); }
static void at_mine(Dsr *d);
static void at_month(Dsr *d) {
    for (int a = 0; a < d->n; a++) if (d->at_due[a] && d->month >= d->at_due[a]) { int b = d->at_def[a], s = dsr_share(d, b); d->at_due[a] = 0; at_rule(d, a, b, d->at_sum[a], at_odds(d, s, 1)); }
    if (d->hum < 2) { at_mine(d); return; }
    int me = d->seat; if (d->ad_due) { dsr_sit(d, d->ad_seat); at_mine(d); }      /* the one it was brought against answers for it */
    for (int k = 0; k < d->hum && !d->ad_due; k++) { dsr_sit(d, k); at_mine(d); if (d->ad_due) d->ad_seat = k; }
    dsr_sit(d, me); }
static void at_mine(Dsr *d) {
    if (d->ad_due && !dsr_control(d, &d->co[d->ad_co])) { d->ad_due = 0; d->ad_ask = 0; if (!strcmp(d->report, "kad")) d->report[0] = 0; }      /* no longer yours to answer for */
    if (d->ad_due && d->month >= d->ad_due) { if (d->ad_ask) at_answer(d, 0); d->ad_due = 0; if (!strncmp(d->report, "kad", 3)) d->report[0] = 0; at_rule(d, d->ad_by, d->ad_co, d->ad_sum, at_odds(d, d->ad_pct, 0)); }
    if (!d->at_on || d->ad_due || d->out || d->month < d->ad_next) return;
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; int big; if (!c->shares || c->kind || !dsr_control(d, c)) continue;
        int pct = at_group(d, c->ind, &big); if (big != i || pct <= 50 || at_mix(d, i, 3) % 12) continue;
        int by = -1; long long top = 0;
        for (int j = 0; j < d->n; j++) { const DsrCo *m = &d->co[j]; if (!m->shares || m->kind || dsr_people(d, m) || strcmp(m->ind, c->ind) || c->own[j] || m->cash < at_fee(d) || m->sales <= top) continue; top = m->sales; by = j; }
        if (by < 0 || at_claim(d, by, i) < at_fee(d)) continue;
        at_lawyer(d, by); d->ad_by = by; d->ad_co = i; d->ad_pct = pct; d->ad_sum = at_claim(d, by, i); d->ad_due = d->month + 3; d->ad_next = d->month + 24; d->ad_ask = 1; snprintf(d->report, sizeof d->report, "kad");
        char msg[128]; snprintf(msg, sizeof msg, "%s sues %s for antitrust: %d%% of %s.", d->co[by].tick, c->tick, pct, c->ind); dsr_say(d, msg); return; } }
static void at_reset(Dsr *d) { memset(d->at_due, 0, sizeof d->at_due); memset(d->at_def, 0, sizeof d->at_def); memset(d->at_sum, 0, sizeof d->at_sum); d->at_on = d->ad_by = d->ad_co = d->ad_pct = d->ad_ask = 0; d->ad_due = d->ad_next = 0; d->ad_sum = 0; }
static int at_row(Dsr *d, const char *ln) {
    char at[12]; long long v; if (sscanf(ln, "TRUST|%lld", &v) == 1) { d->at_on = v == 1; return 1; }
    if (sscanf(ln, "AT2|%11[^|]|%lld", at, &v) == 2) { int a = dsr_find(d, at); if (a >= 0 && v >= 0 && !at_why(d, a)) at_file(d, a, v); return 1; }
    if (sscanf(ln, "ATA|%lld", &v) == 1) { if (d->ad_ask && d->ad_due && v >= 0) at_answer(d, v); return 1; }
    return 0; }
