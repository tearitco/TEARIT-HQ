/* dsr_rules_check.h - what must be true of the game after every move, whoever made it (2026-12-29). dsr_check() returns 0, or a rule number with the words in out.
 * The numbers are those of the random tester that found the first hundred faults; add a rule here when a fault gets past the players. */
static int dsr_bad(char *out, size_t n, int id, const char *f, ...) { va_list a; va_start(a, f); int k = snprintf(out, n, "#%d ", id); vsnprintf(out + k, n - (size_t)k, f, a); va_end(a); return id; }
static int dsr_check(const Dsr *d, char *out, size_t z) {
#define CK(id, c, ...) do { if (!(c)) return dsr_bad(out, z, id, __VA_ARGS__); } while (0)
    CK(1, d->cash >= 0, "cash %lld", d->cash); CK(2, d->debt >= 0, "debt %lld", d->debt); CK(3, d->prepaid >= 0, "prepaid tax %lld", d->prepaid);
    for (int b = 0; b < DSR_BOTS; b++) CK(4, d->bcash[b] >= 0, "computer player %d has cash %lld", b, d->bcash[b]);
    for (int k = 0; k < DSR_NA; k++) CK(5, d->ah[k] >= 0 && d->gcost[k] >= 0, "goods %d: %lld held, cost %lld", k, d->ah[k], d->gcost[k]);
    for (int i = 0; i < d->n; i++) {
        const DsrCo *c = &d->co[i]; long long corp = 0, bots = 0;
        for (int j = 0; j < d->n; j++) { CK(6, d->co[j].own[i] >= 0, "%s holds less than no %s", d->co[j].tick, c->tick); corp += d->co[j].own[i]; }
        for (int b = 0; b < DSR_BOTS; b++) { bots += c->bot[b]; CK(50, c->bot[b] >= 0, "%s: holder %d has %lld", c->tick, b, c->bot[b]); }
        if (d->hum > 1) { int who = 0, ceo = c->ceo != 0; for (int k = 0; k < d->hum; k++) { who += dsr_controls(d, i, k); if (k != d->seat) ceo += d->seats[k].c_ceo[i] != 0; } CK(52, who <= 1, "%s has %d controllers", c->tick, who); CK(53, ceo <= 1, "%s has %d chief executives", c->tick, ceo); }
        CK(7, c->held >= 0 && c->shorted >= 0 && c->paid >= 0, "%s held %lld short %lld paid %lld", c->tick, c->held, c->shorted, c->paid);
        CK(8, corp == c->corp, "%s: companies hold %lld, the books say %lld", c->tick, corp, c->corp);
        CK(9, c->held + bots + corp <= c->shares, "%s: %lld + %lld + %lld shares held of %lld", c->tick, c->held, bots, corp, c->shares);
        CK(10, c->cash >= 0 && c->taxloss >= 0 && c->reserve >= 0 && c->adv >= 0, "%s cash %lld reserve %lld", c->tick, c->cash, c->reserve);
        CK(11, c->mybonds <= c->bonds && c->mybonds >= 0, "%s bonds %lld of %lld", c->tick, c->mybonds, c->bonds);
        if (c->shares) CK(12, c->price >= 1 && c->book >= 1, "%s price %lld book %lld", c->tick, c->price, c->book);
        else { long long o = 0; for (int j = 0; j < d->n; j++) if (d->co[j].shares) o += c->own[j]; CK(13, !o, "%s is closed and still holds %lld shares", c->tick, o); CK(14, !c->bonds, "%s is closed with bonds out", c->tick); }
        for (int j = 0; j < i; j++) CK(17, strcmp(c->tick, d->co[j].tick), "two companies are %s", c->tick);
        for (int k = 0; k < 4; k++) CK(19, c->loan[k] >= 0, "%s loan %d below nothing", c->tick, k); }
    if (d->hum > 1) { static Dsr w; w = *d; for (int k = 0; k < d->hum; k++) if (k != d->seat) { const DsrSeat *s = &d->seats[k]; CK(55, s->cash >= 0 && s->debt >= 0 && s->prepaid >= 0, "player %d cash %lld debt %lld", k + 1, s->cash, s->debt); if (s->out) CK(56, dsr_seatworth(&w, k) == 0, "player %d is bankrupt and worth %lld", k + 1, dsr_seatworth(&w, k)); } }
    if (d->out) CK(20, dsr_worth(d) == 0, "bankrupt and worth %lld", dsr_worth(d));
#undef CK
    return 0; }
/* one number for the whole game, to compare two readings of the same ledger */
static unsigned long long dsr_digest(const Dsr *d) {
    unsigned long long h = 1; for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; h = dsr_mix(h ^ (unsigned long long)(c->price * 31 + c->book * 37 + c->held * 41 + c->paid * 3 + c->cash * 43 + c->shares * 47 + c->corp * 53 + c->shorted * 59 + c->adv * 7 + c->reserve + c->bonds + c->ceo)); for (int b = 0; b < DSR_BOTS; b++) h = dsr_mix(h ^ (unsigned long long)(c->bot[b] + b)); }
    for (int k = 0; k < DSR_NA; k++) h = dsr_mix(h ^ (unsigned long long)(d->ap[k] * 3 + d->ah[k]));
    h = dsr_mix(h ^ (unsigned long long)(d->cash * 5 + d->debt * 7 + d->month * 11 + d->day + d->seat * 13 + d->moves * 17 + d->st + d->lt + d->prepaid));
    if (d->hum > 1) { static Dsr w; w = *d; for (int k = 0; k < d->hum; k++) h = dsr_mix(h ^ (unsigned long long)dsr_seatworth(&w, k)); }
    return h; }
