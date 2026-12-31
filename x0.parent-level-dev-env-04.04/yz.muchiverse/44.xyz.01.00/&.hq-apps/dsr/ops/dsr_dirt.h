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
 *   From rule 12: at level 2 and up, a computer player with 1 or 2 bad karma of its own starts a rumor about someone four times poorer who has at least four
 *   fifths of it all in stock and is worth 300 million or less. At level 3 and up, one that controls a company with 700 million in cash sues the company behind
 *   the biggest holding of an indebted player worth 1,100 million or less, when it is two and a half times richer and that holding is three quarters of the assets.
 *   OURS there too: it moves against people only, once a month; its law firm is average; your credit rating is not looked at.
 * OURS: 100 million is d->step here; the hurt to the management is 36 (then 50) of our scale of 720; the other side always has an average law firm; the answer comes with the
 *   month's end. */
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
/* what a computer player is worth: its cash and its stock */
static long long dirt_botworth(const Dsr *d, int b) { long long w = d->bcash[b]; for (int i = 0; i < d->n; i++) w += d->co[i].bot[b] * d->co[i].price; return w; }
/* your biggest holding that a rumor or a suit can reach, or -1 */
static int dirt_biggest(const Dsr *d) { int big = -1; for (int j = 0; j < d->n; j++) { const DsrCo *c = &d->co[j]; if (c->held > 0 && c->shares && c->kind != 3 && !dsr_halted(d, j) && (big < 0 || c->held * c->price > d->co[big].held * d->co[big].price)) big = j; } return big; }
/* the computer player controls it: a fifth of the stock or more, and more than any person or any other computer player */
static int dirt_botruns(const Dsr *d, int i, int b) { const DsrCo *c = &d->co[i]; long long mine = c->bot[b] + (d->bco[b] && d->bco[b] - 1 != i ? d->co[d->bco[b] - 1].own[i] : 0);
    if (d->bco[b] - 1 == i) return c->bot[b] * 5 >= c->shares && c->bot[b] > c->held;
    if (d->hum > 1 ? dsr_whose(d, c) >= 0 : dsr_control(d, c)) return 0;
    if (c->kind == 3 || c->shares <= 0 || mine * 100 < c->shares * 20 || c->held >= mine) return 0;
    for (int o = 0; o < d->nbots && o < DSR_NPC; o++) if (o != b && c->bot[o] + (d->bco[o] ? d->co[d->bco[o] - 1].own[i] : 0) >= mine) return 0;
    return 1; }
/* rule 12: what a computer player starts by itself against the person at the desk, at the month's end. It picks one of the other players at random, as the reference does. */
static void dirt_rivals(Dsr *d) {
    if (d->rules < 12 || d->level < 2 || d->out || d->nbots < 1) return;
    for (int b = 0; b < d->nbots && b < DSR_NPC; b++) {
        int players = d->nbots + (d->hum > 1 ? d->hum : 1), t = dirt_biggest(d), by = -1; char msg[128];
        long long mine = dsr_worth(d), assets = mine + d->debt, its = dirt_botworth(d, b), stock = 0;
        if (t < 0 || assets <= 0 || dirt_dice(d, b, 11 + (unsigned long long)d->seat * 8, (unsigned)(players - 1))) continue;
        const DsrCo *T = &d->co[t];
        /* a harassing suit, from level 3: a small, indebted player with nearly everything in one stock */
        if (d->level >= 3 && d->bkarma[b] <= 5 && dirt_suits(d, -1) < 10 && !dirt_suits(d, t) && !dirt_botruns(d, t, b)
            && mine <= 11 * d->step && its * 2 >= mine * 5 && T->held * T->price * 4 >= assets * 3 && dsr_room(d) * 4 <= assets
            && ((T->book * T->shares <= 13 * d->step && dsr_assets(T) <= 40 * d->step) || its >= mine * 6))
            for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (i != t && !dsr_halted(d, i) && dirt_botruns(d, i, b) && c->cash >= 7 * d->step && !c9bb(c) && (by < 0 || c->book * c->shares > d->co[by].book * d->co[by].shares)) by = i; }
        if (by >= 0) {
            DsrCo *P = &d->co[by], *D = &d->co[t]; long long fee = 5 * d->step, theirs = fee + fee * dirt_step(d) / 10; int m = d->bkarma[b] + 4 - (1 - dirt_step(d)); if (m < 3) m = 3;
            dsr_cocash(P, -fee); P->book -= fee / P->shares; if (P->book < 1) P->book = 1; dsr_cocash(D, -theirs); D->book -= theirs / D->shares; if (D->book < 1) D->book = 1;
            d->suit_till[by + 1][t] = (short)(d->month + m); d->bkarma[b]++;
            snprintf(msg, sizeof msg, "%s files a nuisance suit against %s, which must spend %lld.%02lld to defend it.", P->tick, D->tick, theirs / 100, theirs % 100); dsr_say(d, msg); }
        /* a rumor of its own: only a computer player that has started to play dirty, and only against someone four times poorer */
        if (d->bkarma[b] < 1 || d->bkarma[b] > 2 || mine > 3 * d->step || its < mine * 4) continue;
        for (int i = 0; i < d->n; i++) stock += d->co[i].held * d->co[i].price;
        if (stock * 5 < assets * 4) continue;
        dirt_fall(d, t, 850, 36); d->bkarma[b]++; snprintf(msg, sizeof msg, "A rival starts rumors about your %s: down 15%%.", d->co[t].tick); dsr_say(d, msg); } }
static void dirt_month(Dsr *d) {
    if (d->rules < 11) { if (d->month % 12 == 0) d->karma /= 2; return; }      /* the Street forgets slowly (OURS, older games) */
    dirt_rivals(d); int i = d->rum_pend - 1; char msg[128]; if (i < 0) return; d->rum_pend = 0; if (d->out) return;
    if (i < d->n && d->co[i].shares) { DsrCo *c = &d->co[i];
        if (d->karma >= 8) { long long w = dsr_worth(d), sum = w > 0 ? w / 1000 * (200 + (long long)dirt_dice(d, i, 2, 101)) : 0;
            dsr_cash(d, -sum); dsr_cocash(c, sum); c->book += sum / c->shares; snprintf(msg, sizeof msg, "Court: you must pay %s %lld.%02lld for spreading false rumors.", c->tick, sum / 100, sum % 100); dsr_say(d, msg); }
        else { if (!c->kind) { c->eff -= 50; if (c->eff < -720) c->eff = -720; } d->karma++; snprintf(msg, sizeof msg, "%s says false rumors are hurting its business.", c->tick); dsr_say(d, msg); } }
    if (d->nbots > 0) { int big = dirt_biggest(d);
        if (big >= 0) { int who = 0; for (int b = 1; b < d->nbots && b < DSR_NPC; b++) if (dirt_botworth(d, b) > dirt_botworth(d, who)) who = b; if (d->rules >= 12) d->bkarma[who]++; dirt_fall(d, big, 850, 36); snprintf(msg, sizeof msg, "A rival answers with rumors about your %s: down 15%%.", d->co[big].tick); dsr_say(d, msg); } } }
static void dirt_sue(Dsr *d, int p, int t, long long cents) {
    DsrCo *T = &d->co[t]; long long theirs = cents - cents * dirt_step(d) / 10; int m = dirt_months(d);
    if (p < 0) dsr_cash(d, -cents); else { DsrCo *P = &d->co[p]; dsr_cocash(P, -cents); P->book -= cents / P->shares; if (P->book < 1) P->book = 1; long long cut = cents * 100 / (d->step > 0 ? d->step : 1), to = P->price - cut, least = P->price < 50 ? P->price : 50; P->price = to > least ? to : least; }
    d->suit_till[p + 1][t] = (short)(d->month + m); d->karma += 2;
    dsr_cocash(T, -theirs); T->book -= theirs / T->shares; if (T->book < 1) T->book = 1;
    snprintf(d->last, sizeof d->last, "%s file%s a nuisance suit. %s must spend %lld.%02lld to defend it.", p < 0 ? "You" : d->co[p].tick, p < 0 ? "" : "s", T->tick, theirs / 100, theirs % 100); }
