/* dsr_bonds.h - company bonds that fall due, in games under rule 5 (new games since 2026-12-30; companies.pdl PRICES | 5). Older games replay as before.
 * SEEN in the owner's copy of the reference game, its help file and 12 of its saved games:
 *   half to two thirds of all companies have bonds out; they fall due 1 to 20 years ahead, spread evenly; coupons come in steps of 0.05 and lie around
 *   the yield; a bond yields 1.5 to 6 points more than the long government bond, 3.5 in the middle, 5 to 7 for a company in trouble; prices run from 55 to 113;
 *   no call while more than 10 years remain; the call price is 101 to 105, and 102 with 3 years 9 months left; a new issue runs 20 years; a company
 *   without the cash borrows, then sells assets; when that is not enough its bonds are past due; a bond paid off pays exactly its face value.
 * OURS: how the call price steps down between those points; the size of an issue, 8 to 40% of net worth; only ordinary companies start with bonds; a
 *   company nobody at the desk controls replaces its bonds by new ones if its credit allows, else pays from its business; how often a company
 *   without bonds issues some (one in 400 a month); assets sold for it bring 95%. */
static unsigned long long bo_mix(const Dsr *d, int i, int k) { return dsr_mix((unsigned long long)d->seed * 7368787ULL + (unsigned long long)i * 8191ULL + (unsigned long long)k * 131ULL + 5); }
static int bo_on(const Dsr *d, int i) { return d->rules >= 5 && d->bond_due[i] > 0 && d->co[i].bonds > 0; }
static int bo_left(const Dsr *d, int i) { long long m = d->bond_due[i] - d->month; return m > 1 ? (int)m : 1; }      /* months */
static long long bo_yield(const Dsr *d, int i) { long long y = dsr_longy(d) + d->bond_spr[i] + (dsr_dead(&d->co[i]) ? 300 : 0); return y > 50 ? y : 50; }
/* price for 100 of face value: the coupons and the face value to come, at today's yield */
static long long bo_px(const Dsr *d, int i) {
    long long y = bo_yield(d, i), v = 1000000000LL; for (int m = bo_left(d, i); m > 0; m--) v = v * 120000 / (120000 + y);
    return dsr_clamp((d->co[i].coupon * (1000000000LL - v) / y * 100 + v * 100 + 500000000LL) / 1000000000LL, 40, 130); }
static long long bo_callpx(const Dsr *d, int i) { return dsr_clamp(100 + (bo_left(d, i) + 23) / 24, 101, 105); }
static int bo_callable(const Dsr *d, int i) { return bo_left(d, i) <= 120; }
static long long bo_step(long long rate) { return (rate + 2) / 5 * 5; }
static void bo_new(Dsr *d, int i, long long face, long long coupon, long long spr, int months) {
    DsrCo *c = &d->co[i]; c->bonds = face; c->coupon = coupon; c->mybonds = c->bpaid = 0; d->bond_at[i] = d->month; d->bond_spr[i] = spr; d->bond_due[i] = d->month + months; }
static long long bo_size(const DsrCo *c, unsigned long long r) { long long f = c->book * c->shares / 100 * (8 + (long long)(r % 33)); return f - f % 10000; }
static long long bo_spr(unsigned long long s) { return 150 + (long long)(s % 201) + (long long)(s / 1000 % 201); }
static void bo_open(Dsr *d) {
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (c->kind || c->shares <= 0 || c->bonds) continue;
        unsigned long long r = bo_mix(d, i, 0), s = bo_mix(d, i, 1), t = bo_mix(d, i, 2); if (r % 100 >= 57) continue;
        long long face = bo_size(c, r / 100); if (face <= 0) continue;
        long long spr = bo_spr(s), cp = bo_step(dsr_longy(d) + spr + (long long)(t % 301) - 200);
        bo_new(d, i, face, cp > 200 ? cp : 200, spr, 12 + (int)(t / 1000 % 229)); } }
static void bo_paidmine(Dsr *d, int i, int unused) {
    (void)unused; DsrCo *c = &d->co[i]; if (!c->mybonds) return; long long got = c->mybonds; dsr_gain(d, got - c->bpaid, c->bsince); d->cash += got; c->mybonds = c->bpaid = 0;
    char msg[128]; snprintf(msg, sizeof msg, "%s pays off its bonds. You receive %lld.%02lld.", c->tick, got / 100, got % 100); dsr_say(d, msg); }
/* the day an issue falls due */
static void bo_due(Dsr *d, int i) {
    DsrCo *c = &d->co[i]; long long face = c->bonds, pay = face; char msg[128]; int own = dsr_people(d, c);
    if (own) {      /* cash, then the bank, then the business */
        long long need = face - (c->cash > 0 ? c->cash : 0), room = 0, sell = 0, op; int b = dsr_cobank(d, c);
        if (need > 0 && b >= 0 && c->kind != 1) { c->bonds = 0; room = dsr_coroom(d, c); c->bonds = face; if (room > need) room = need; need -= room; }
        op = dsr_opassets(d, i) - face; if (op < 0) op = 0;      /* what the business would be worth without the bonds' own money */
        if (need > 0) { sell = need * 100 / 95 + 1; if (c->kind || sell > op * 9 / 10) sell = c->kind ? 0 : op * 9 / 10; long long got = sell * 95 / 100; if (got > need) got = need; need -= got; }
        if (need > 0) { snprintf(msg, sizeof msg, "%s fails to pay off its bonds. They are now past due.", c->tick); if (d->month == d->bond_due[i]) { dsr_say(d, msg); dsr_tellall(d, msg); } return; }
        if (room > 0) { c->drby = b + 1; c->drawn += room; d->co[b].loan[0] += room; c->cash += room; }
        if (sell > 0) { long long all = dsr_opassets(d, i), off = sell - sell * 95 / 100; c->sales -= all > 0 ? c->sales / 1000 * (sell * 1000 / all) : 0; c->cash += sell - off; dsr_cobook(c, off); c->taxloss += off; }
        dsr_cocash(c, -pay); snprintf(msg, sizeof msg, "%s pays off its bonds, %lld.%02lld%s.", c->tick, pay / 100, pay % 100, sell > 0 ? ", and sold assets for it" : room > 0 ? ", with a bank loan" : ""); dsr_say(d, msg); dsr_tellall(d, msg); }
    int again = !own && !dsr_dead(c) && d->rate <= 1200; long long spr = d->bond_spr[i];
    bo_paidmine(d, i, 0); dsr_others(d, bo_paidmine, i, 0); c->bonds = 0; dsr_cbsync(d); c->coupon = 0; d->bond_new[i] = 0; d->bond_due[i] = 0;
    if (again && bo_size(c, bo_mix(d, i, 3 + (int)d->month)) > 0) bo_new(d, i, bo_size(c, bo_mix(d, i, 3 + (int)d->month)), bo_step(dsr_longy(d) + spr), spr, 240);
    else if (!own) dsr_cocash(c, -pay); }
static void bo_month(Dsr *d) {
    if (d->rules < 5) return;
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (c->shares <= 0) continue;
        if (!c->bonds && !c->kind && !dsr_dead(c) && d->rate <= 1200 && d->month >= c->born + 24 && !dsr_people(d, c)) {      /* now and then one that has none borrows: over 100 years the reference keeps more than half of them in bonds */
            unsigned long long r = bo_mix(d, i, 3 + (int)d->month), s = r / 100000; if (r % 400 == 0 && bo_size(c, r / 400) > 0) bo_new(d, i, bo_size(c, r / 400), bo_step(dsr_longy(d) + bo_spr(s)), bo_spr(s), 240);
            continue; }
        if (!bo_on(d, i)) continue;
        if (d->month >= d->bond_due[i]) { bo_due(d, i); continue; }
        if (d->month == d->bond_due[i] - 12 && dsr_people(d, &d->co[i])) { char msg[128]; snprintf(msg, sizeof msg, "%s must pay off its bonds in a year: %lld.%02lld.", d->co[i].tick, d->co[i].bonds / 100, d->co[i].bonds % 100); dsr_say(d, msg); dsr_tellall(d, msg); } } }
