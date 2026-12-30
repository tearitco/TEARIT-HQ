/* dsr_people.h - what each person at the desk goes through while somebody else plays (2026-12-29): the passing of days and months, splits, closings and
 * calls, and whose turn comes next. Included once by dsr_core.h, after all rules. Each function runs with that person at the desk and guest = 1. */
static void dsr_restmark(Dsr *d, int a, int b) { (void)a; (void)b; dsr_mark(d, dsr_was); }
static void dsr_restend(Dsr *d) { if (!d->out && (d->mcall != 1 || dsr_worth(d) < 0)) dsr_solvency(d); if (!d->out) dsr_shorts(d); dsr_sweep(d); }      /* a margin call waits for its owner to answer, unless all is lost */
static void dsr_restday(Dsr *d, int a, int b) { (void)a; (void)b; dsr_expire(d); dsr_restend(d); }
/* one step of the month; company by company (dividends, pay, coupons) it is done in dsr_mydivs and its neighbours */
static void dsr_restmonth(Dsr *d, int step, int b) {
    (void)b;
    if (step == RM_STORE) dsr_storage(d);
    else if (step == RM_INTR) dsr_myinterest(d);
    else if (step == RM_EXPIRE) { dsr_expire(d); dsr_saleday(d); }
    else if (step == RM_QUARTER) { dsr_quarter(d); if (d->shtax_pct) dsr_sharestax(d); }
    else if (step == RM_CEO) { if (d->rules >= 3) dsr_ceolost(d); dsr_esogrant(d); }
    else if (step == RM_LIVE) dsr_myliving(d);
    else if (step == RM_YEAR) { if (d->month % 12 == 0) { dsr_bonus(d); dsr_taxyear(d); } else dsr_estimate(d); }
    else { if (d->month % 12 == 0) d->karma /= 2; dsr_restend(d); } }
static void dsr_restchart(Dsr *d, int add, int b) { (void)b; if (add && d->eshift) memmove(d->eh[1], d->eh[1] + 1, sizeof(d->eh[1][0]) * (DSR_HIST - 1)); if (d->ne) d->eh[1][d->ne - 1] = dsr_econ(d, 1); }
/* the stock is gone: b < 0 closed, else folded into b or taken over by it */
static void dsr_restcover(Dsr *d, int i, int b) { (void)b; dsr_shorts(d); dsr_cover(d, &d->co[i], d->co[i].shorted); }
static void dsr_restclosed(Dsr *d, int i, int bank) {
    DsrCo *m = &d->co[i]; char msg[128]; long long all = 0;
    if (m->mybonds) { d->cash += m->mybonds; all += m->mybonds; dsr_gain(d, m->mybonds - m->bpaid, m->bsince); m->mybonds = m->bpaid = 0; }
    d->cash += m->adv; all += m->adv; m->adv = 0; if (d->lender == i) d->lender = bank;
    dsr_shorts(d); dsr_cover(d, m, m->shorted); dsr_optsettle(d, i, m->book);
    long long got = m->held * m->book; if (m->held) { dsr_gain(d, got - m->paid, m->since); d->cash += got; all += got; }
    if (all) { snprintf(msg, sizeof msg, "%s is liquidated. You received %lld.%02lld.", m->tick, all / 100, all % 100); dsr_say(d, msg); }
    m->held = m->paid = m->ofq = 0; m->ceo = m->ceolost = 0; }
static void dsr_restfolded(Dsr *d, int a, int b) {      /* b into its parent a, with no tax */
    DsrCo *A = &d->co[a], *B = &d->co[b]; dsr_optsettle(d, b, B->price); A->adv += B->adv; B->adv = 0;
    if (B->mybonds) { A->mybonds = B->mybonds; A->bpaid = B->bpaid; A->bsince = B->bsince; B->mybonds = B->bpaid = 0; }
    if (d->lender == b) d->lender = a;
    B->ceo = B->ceolost = 0; dsr_cover(d, B, B->shorted); }
static void dsr_restcalled(Dsr *d, int i, int pct) { dsr_calledmine(d, i, pct); }
static void dsr_restsplit(Dsr *d, int i, int n) { dsr_splitmine(d, i, n > 0 ? n : 1, n < 0 ? -n : 1); }
static long long dsr_worthof(Dsr *d, int k) { if (d->hum < 2 || k == d->seat) return dsr_worth(d); int me = d->seat; dsr_sit(d, k); long long w = dsr_worth(d); dsr_sit(d, me); return w; }

/* the same without changing who sits, for a copy that shares the others' books: what somebody away owns, worked out from the seat itself */
static long long dsr_seatworth(Dsr *z, int k) { if (z->hum < 2 || k == z->seat) return dsr_worth(z);
    static DsrSeat keep[DSR_SEATS]; DsrSeat *own = z->seats; memcpy(keep, own, sizeof keep); z->seats = keep; long long w = dsr_worthof(z, k); z->seats = own; return w; }

/* Whose turn is next. The computer players move when the last person of the round is done; a day passes for each of them, as in a game for one, and one
 * day between two people. Whoever sits down finds a notice first (the reference: "<name>'s turn begins now..."), and the clock waits until it is read. */
static int dsr_nextseat(const Dsr *d, int from, int *wrap) { for (int k = 1; k <= d->hum; k++) if (!dsr_outof(d, (from + k) % d->hum)) { *wrap = from + k >= d->hum; return (from + k) % d->hum; } *wrap = 1; return from; }
static void dsr_passdesk(Dsr *d) {
    int from = d->seat, wrap, days, was_out = d->out; dsr_nextseat(d, from, &wrap); if (wrap) dsr_bots(d);
    days = wrap && d->nbots > 0 ? (int)d->nbots : 1;
    for (int k = 0; k < days && !dsr_gameover(d); k++) { if (d->day >= 29) dsr_month(d); else dsr_day(d); }
    d->turns++; d->moves = 0; if (dsr_gameover(d)) return;
    int to = dsr_nextseat(d, from, &wrap); dsr_sit(d, to);
    if (!d->hold && !was_out) d->onwas = d->on; d->on = 0; d->hold = 1;
    snprintf(d->last, sizeof d->last, d->out ? "All players are broke; the game is over." : "%s's turn begins now...", dsr_pname(d, to)); }
/* PCALL|bank|player|percent|all, PFRZ|bank|player|1, PADV|company|player|cents: by whoever sits here, about somebody else. 1 = it was one of them */
static int dsr_rivalrow(Dsr *d, const char *ln) {
    char a[12]; int k, pct, all; long long v; char msg[128];
    if (sscanf(ln, "PCALL|%11[^|]|%d|%d|%d", a, &k, &pct, &all) == 4) {
        int i = dsr_find(d, a), me = d->seat; k--; if (i < 0 || d->co[i].kind != 1 || !dsr_control(d, &d->co[i]) || !dsr_borrows(d, i, k) || pct < 1 || pct > 50) return 1;
        char who[24]; snprintf(who, sizeof who, "%s", dsr_pname(d, me)); static char mine[DSR_MAX]; for (int j = 0; j < d->n; j++) mine[j] = d->co[j].kind == 1 && dsr_control(d, &d->co[j]);
        dsr_sit(d, k); int was = d->guest, ask = d->ask; d->guest = 1; d->ask = 0; long long due = d->debt * pct / 100, left = d->debt - due, pay = due < d->cash ? due : d->cash;
        snprintf(msg, sizeof msg, "%s, run by %s, calls in %lld.%02lld of your loan.", a, who, due / 100, due % 100); dsr_say(d, msg);
        d->cash -= pay; d->debt -= pay; if (d->debt > left) { d->called = left + 1; dsr_solvency(d); d->called = 0; }      /* the rest is raised as in a margin call: the largest holding first */
        d->guest = was; d->ask = ask; dsr_sit(d, me); int n = 0;
        if (all) for (int j = 0; j < d->n; j++) { DsrCo *q = &d->co[j]; if (!q->shares || q->lby < 0 || !mine[q->lby] || dsr_whose(d, q) != k || dsr_callwhy(d, q->lby, j)) continue;
            long long amt = q->lent * pct / 100; if (amt > q->cash) amt = q->cash; int bk = q->lby; dsr_repayloan(d, j, amt); dsr_cocash(q, -amt); n++;
            snprintf(msg, sizeof msg, "%s calls in %lld.%02lld of its loan to %s.", d->co[bk].tick, amt / 100, amt % 100, q->tick); dsr_tell(d, k, msg, 1); }
        if (n) snprintf(d->last, sizeof d->last, "%s calls in %d%% of its loan to %s, and of %d company loan(s).", a, pct, dsr_pname(d, k), n); else snprintf(d->last, sizeof d->last, "%s calls in %d%% of its loan to %s.", a, pct, dsr_pname(d, k));
        return 1; }
    if (sscanf(ln, "PFRZ|%11[^|]|%d|%d", a, &k, &all) == 3) {
        int i = dsr_find(d, a); k--; if (i < 0 || d->co[i].kind != 1 || !dsr_control(d, &d->co[i]) || k < 0 || k >= d->hum || k == d->seat || d->seats[k].lender != i) return 1;
        d->seats[k].iced = all ? i + 1 : 0; snprintf(msg, sizeof msg, all ? "%s, run by %s, lends you no more. Change banks to borrow." : "%s, run by %s, lends to you again.", a, dsr_pname(d, d->seat)); dsr_tell(d, k, msg, 1);
        snprintf(d->last, sizeof d->last, "%s %s lending to %s.", a, all ? "freezes" : "unfreezes", dsr_pname(d, k)); return 1; }
    if (sscanf(ln, "PADV|%11[^|]|%d|%lld", a, &k, &v) == 3) {
        int i = dsr_find(d, a); k--; if (i < 0 || !dsr_control(d, &d->co[i]) || k < 0 || k >= d->hum || k == d->seat || v <= 0 || v > d->seats[k].c_adv[i] || v > d->co[i].cash) return 1;
        dsr_cocash(&d->co[i], -v); d->seats[k].c_adv[i] -= v; d->seats[k].cash += v; snprintf(msg, sizeof msg, "%s repays %lld.%02lld of your advance.", a, v / 100, v % 100); dsr_tell(d, k, msg, 1);
        snprintf(d->last, sizeof d->last, "%s repays %lld.%02lld to %s.", a, v / 100, v % 100, dsr_pname(d, k)); return 1; }
    return 0; }
/* the rows of this file; 1 = it was one of them */
static int dsr_names(const char *p, char (*to)[24]) { int n = 0; memset(to, 0, sizeof(char[24]) * DSR_SEATS); while (*p == '|' && n < DSR_SEATS) { p++; size_t l = strcspn(p, "|\r\n"); snprintf(to[n++], 24, "%.*s", (int)(l < 20 ? l : 20), p); p += l; } return n; }
static int dsr_seatrow(Dsr *d, const char *ln) {
    int n, at = 0;
    if (sscanf(ln, "SEATS|%d%n", &n, &at) == 1) { if (n >= 1 && n <= DSR_SEATS) { d->su_hum = n; dsr_names(ln + at, d->su_name); snprintf(d->last, sizeof d->last, "Next new game setup changed."); } return 1; }
    if (sscanf(ln, "HUMANS|%d%n", &n, &at) == 1) { if (n < 1 || n > DSR_SEATS || d->hum > 1 || d->month || d->turns) return 1;
        dsr_names(ln + at, d->pname); d->hum = n; d->seat = 0; if (n > 1) { for (int k = 0; k < n; k++) { if (!d->pname[k][0]) snprintf(d->pname[k], sizeof d->pname[k], "Player %d", k + 1); dsr_seatkeep(d, k); } d->hold = 1; d->onwas = d->on; d->on = 0; }
        return 1; }
    if (sscanf(ln, "VIEWP|%d", &n) == 1) { if (d->hum > 1 && (dsr_gameover(d) || !dsr_alive(d)) && n >= 1 && n <= d->hum) { char rp[24]; memcpy(rp, d->report, sizeof rp); dsr_sit(d, n - 1); memcpy(d->report, rp, sizeof rp); d->who = 1; snprintf(d->last, sizeof d->last, "These are the books of %s.", dsr_pname(d, d->seat)); } return 1; }
    if (d->hold && !strncmp(ln, "REPORT|off", 10)) { d->hold = 0; d->on = d->onwas; return 1; }      /* the notice is read; a window that waited behind it stays */
    return 0; }
