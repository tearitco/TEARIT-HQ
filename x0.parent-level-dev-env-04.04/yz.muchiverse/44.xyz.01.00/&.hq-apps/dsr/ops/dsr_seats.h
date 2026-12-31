/* dsr_seats.h - several people at one desk (2026-12-29). From the reference help and its text: 2 to 5 players in all, any number of them people, who
 * take turns at the same screen; everybody starts with the same money; each has settings, a quotes list, taxes and holdings of their own, and the
 * others see only what stock you hold. Included once by dsr_core.h, right after the desk's data.
 * HOW IT WORKS: the desk's own fields always belong to the person whose turn it is, so every rule written for one player still holds. Everybody else's
 * are put away in a DsrSeat, and their stock lies in a holder's slot of each company (bot[]), beside the computer players', so control, the public's
 * share, splits and mergers count it. dsr_sit() changes who sits at the desk. A game with one person never comes here.
 * Rows: HUMANS|people|name|name... (after NEW), SEATS|people|name|name... (the choice for the next game), VIEWP|n (whose books to show, after the end). */
#define DSR_MINE(X) X(opt) X(eso) X(fu) X(fub) X(fd) X(ixn) X(ixp) X(ixb) X(mcall) X(ah) X(paid_out) X(started) X(st2) X(st3) X(rum_at) \
    X(pick) X(prev) X(who) X(nwhy) X(why) X(rumors) X(paid_tax) X(st) X(lt) X(qdiv) X(intr) X(wage) X(closs) X(gcost) X(gsince) X(out) X(lender) \
    X(flt) X(fon) X(flim) X(prepaid) X(cash) X(debt) X(begun) X(last) X(news) X(n_news) X(report) X(typed) X(amt) X(askv) X(askback) X(tsym) X(swf) \
    X(nw_kind) X(nw_land) X(nw_ind) X(nw_cap) X(sweep) X(set) X(indg) X(wire) X(wyou) X(n_wire) X(iq_seen) X(hasprev) X(qdel) X(karma) X(rum_pend) X(iced)
#define DSR_COMINE(X) X(paid) X(since) X(shorted) X(sbasis) X(smark) X(adv) X(ceo) X(ceolost) X(ceosince) X(watched) X(mybonds) X(bpaid) X(bsince) X(ofq)
typedef struct DsrSeat {
#define X(f) __typeof__(((Dsr *)0)->f) f;
    DSR_MINE(X)
#undef X
#define X(f) __typeof__(((DsrCo *)0)->f) c_##f[DSR_MAX];
    DSR_COMINE(X)
#undef X
    long long worth_was[DSR_HIST]; short suit_mine[DSR_MAX];
} DsrSeat;
static int dsr_slot(int k) { return DSR_NPC + k; }      /* where person k's stock lies while somebody else sits at the desk */
static void dsr_seatkeep(Dsr *d, int k) {
    DsrSeat *s = &d->seats[k];
#define X(f) memcpy(&s->f, &d->f, sizeof d->f);
    DSR_MINE(X)
#undef X
    for (int i = 0; i < DSR_MAX; i++) { const DsrCo *c = &d->co[i];
#define X(f) s->c_##f[i] = c->f;
        DSR_COMINE(X)
#undef X
    }
    memcpy(s->worth_was, d->eh[1], sizeof s->worth_was); memcpy(s->suit_mine, d->suit_till[0], sizeof s->suit_mine); }
static void dsr_sit(Dsr *d, int k) {
    if (d->hum < 2 || k == d->seat || k < 0 || k >= d->hum) return;
    dsr_seatkeep(d, d->seat); const DsrSeat *s = &d->seats[k]; int was = dsr_slot(d->seat), now = dsr_slot(k);
#define X(f) memcpy(&d->f, &s->f, sizeof d->f);
    DSR_MINE(X)
#undef X
    for (int i = 0; i < DSR_MAX; i++) { DsrCo *c = &d->co[i]; c->bot[was] = c->held; c->held = c->bot[now]; c->bot[now] = 0;
#define X(f) c->f = s->c_##f[i];
        DSR_COMINE(X)
#undef X
    }
    memcpy(d->eh[1], s->worth_was, sizeof s->worth_was); memcpy(d->suit_till[0], s->suit_mine, sizeof s->suit_mine); d->seat = k; }
/* the others, one after another, at the desk for a piece of work that is their own; guest = the companies' and the government's part is done already */
static void dsr_others(Dsr *d, void (*work)(Dsr *, int, int), int a, int b) {
    if (d->hum < 2 || d->guest) return; int me = d->seat; d->guest = 1;
    for (int k = 0; k < d->hum; k++) if (k != me) { dsr_sit(d, k); if (!d->out) work(d, a, b); }
    dsr_sit(d, me); d->guest = 0; }
static int dsr_outof(const Dsr *d, int k) { return k == d->seat ? d->out : d->seats[k].out; }
static int dsr_alive(const Dsr *d) { if (d->hum < 2) return !d->out; int n = 0; for (int k = 0; k < d->hum; k++) n += !dsr_outof(d, k); return n; }
static const char *dsr_pname(const Dsr *d, int k) { return d->pname[k][0] ? d->pname[k] : "You"; }
/* a holder's slot: a computer player, or somebody who is not at the desk */
static const char *dsr_slotname(const Dsr *d, int b) { static char t[16][12]; static int n; if (b >= DSR_NPC) return dsr_pname(d, b - DSR_NPC); n = (n + 1) % 16; snprintf(t[n], sizeof t[n], "bot-%d", b + 1); return t[n]; }

static long long dsr_botgroup(const Dsr *d, int j);      /* dsr_core.h */

/* ---- control among several people: each one's stock and that of the companies each holds directly, one against the other */
static long long dsr_holds(const Dsr *d, const DsrCo *c, int k) { return k == d->seat ? c->held : c->bot[dsr_slot(k)]; }
static int dsr_firsthand(const Dsr *d, const DsrCo *c, int k) {
    long long mine = dsr_holds(d, c, k); if (c->kind == 3 || c->shares <= 0 || mine * 100 < c->shares * 20) return 0;
    for (int b = 0; b < DSR_NPC; b++) if (c->bot[b] >= mine) return 0;
    if (dsr_botgroup(d, (int)(c - d->co)) >= mine) return 0;
    for (int j = 0; j < d->hum; j++) if (j != k && dsr_holds(d, c, j) >= mine) return 0;
    return 1; }
static long long dsr_reach(const Dsr *d, int j, int k) {
    long long v = dsr_holds(d, &d->co[j], k); if (d->co[j].corp <= 0) return v;
    for (int i = 0; i < d->n; i++) if (i != j && d->co[i].own[j] && dsr_firsthand(d, &d->co[i], k)) v += d->co[i].own[j];
    return v; }
static int dsr_controls(const Dsr *d, int j, int k) {
    const DsrCo *c = &d->co[j]; if (c->kind == 3 || c->shares <= 0) return 0;
    long long mine = dsr_reach(d, j, k); if (mine * 100 < c->shares * 20) return 0;
    for (int b = 0; b < DSR_NPC; b++) if (c->bot[b] >= mine) return 0;
    if (dsr_botgroup(d, j) >= mine) return 0;
    for (int o = 0; o < d->hum; o++) if (o != k && dsr_reach(d, j, o) >= mine) return 0;
    return 1; }
static int dsr_control(const Dsr *d, const DsrCo *c);
/* which person controls it, or -1 */
static int dsr_whose(const Dsr *d, const DsrCo *c) {
    if (d->hum < 2) return dsr_control(d, c) ? 0 : -1;
    for (int k = 0; k < d->hum; k++) if (dsr_controls(d, (int)(c - d->co), k)) return k;
    return -1; }
static int dsr_people(const Dsr *d, const DsrCo *c) { return dsr_whose(d, c) >= 0; }

/* the most stock of c in one person's own hands */
static long long dsr_tophold(const Dsr *d, const DsrCo *c) { long long v = c->held; if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (dsr_holds(d, c, k) > v) v = dsr_holds(d, c, k); return v; }
static void dsr_seatpays(DsrSeat *s, long long v) { s->cash -= v; if (s->cash < 0) { s->debt -= s->cash; s->cash = 0; } }
/* the others' part in a company's month, at the moment it is paid */
#define DSR_EACHAWAY(d) if ((d)->hum > 1) for (int k = 0; k < (d)->hum; k++) if (k != (d)->seat && !(d)->seats[k].out)

/* ---- between players (the reference help, Call In Bank Loan, Freeze/Unfreeze Loans, and its question about repaying another player's advance) */
static int dsr_borrows(const Dsr *d, int bank, int k) { return d->hum > 1 && k >= 0 && k < d->hum && k != d->seat && !d->seats[k].out && d->seats[k].lender == bank && d->seats[k].debt > 0; }
static int dsr_isiced(const Dsr *d, int bank, int k) { return d->seats[k].iced == bank + 1; }
static int dsr_advfrom(const Dsr *d, int i) { if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (k != d->seat && d->seats[k].c_adv[i] > 0) return k; return -1; }

/* ---- news: what is about nobody in person goes to everybody */
static void dsr_tell(Dsr *d, int k, const char *msg, int you) {      /* somebody who is not at the desk */
    DsrSeat *s = &d->seats[k]; if (s->n_wire && !strcmp(s->wire[0], msg)) return;
    memmove(s->wire[1], s->wire[0], sizeof s->wire[0] * (DSR_NWIRE - 1)); memmove(s->wyou + 1, s->wyou, DSR_NWIRE - 1); snprintf(s->wire[0], sizeof s->wire[0], "%s", msg); s->wyou[0] = (unsigned char)you; if (s->n_wire < DSR_NWIRE) s->n_wire++;
    memmove(s->news[1], s->news[0], sizeof s->news[0] * 5); snprintf(s->news[0], sizeof s->news[0], "%s", msg); if (s->n_news < 6) s->n_news++; }
static void dsr_tellall(Dsr *d, const char *msg) { if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (k != d->seat) dsr_tell(d, k, msg, 0); }
static long long dsr_othershort(const Dsr *d, const DsrCo *c) { long long v = 0; if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (k != d->seat) v += d->seats[k].c_shorted[c - d->co]; return v; }
static long long dsr_otherbonds(const Dsr *d, int b) { long long v = 0; if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (k != d->seat) v += d->seats[k].c_mybonds[b]; return v; }
/* the reference: a split backwards must leave everybody whole shares */
static int dsr_evenall(const Dsr *d, const DsrCo *c, long long by) { if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (k != d->seat && (c->bot[dsr_slot(k)] % by || d->seats[k].c_shorted[c - d->co] % by)) return 0; return 1; }
/* new stock for old: the cost and the holding date go along. Called before the slots change */
static void dsr_othermerge(Dsr *d, int a, int b, long long nw, long long out) {
    if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (k != d->seat) { DsrSeat *s = &d->seats[k]; long long had = d->co[a].bot[dsr_slot(k)], mine = d->co[b].bot[dsr_slot(k)] * nw / out;
        if (mine) s->c_since[a] = (long long)(((__int128)s->c_since[a] * had + (__int128)s->c_since[b] * mine) / (had + mine));
        if (d->co[b].bot[dsr_slot(k)]) s->c_paid[a] += s->c_paid[b];
        s->c_paid[b] = 0; if (s->c_ceo[b]) { s->c_ceo[b] = 0; } s->c_ofq[b] = 0; } }
/* stock of s handed to the holders of p: whole and value as in dsr_spin2; taxed = it counts as a dividend */
static void dsr_otherspin(Dsr *d, int p, int s, long long q, long long value, long long whole, int taxed) {
    if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (k != d->seat) { DsrSeat *t = &d->seats[k]; int b = dsr_slot(k); long long mine = q * d->co[p].bot[b] / d->co[p].shares, moved = whole > value ? t->c_paid[p] * value / whole : t->c_paid[p];
        if (!mine) continue;
        if (!d->co[s].bot[b]) t->c_since[s] = taxed ? d->month : t->c_since[p];
        if (taxed) { t->c_paid[s] += mine * d->co[s].price; t->qdiv += mine * d->co[s].price; } else { t->c_paid[s] += moved; t->c_paid[p] -= moved; } } }
static void dsr_otherpay(Dsr *d, int i, long long per) {      /* an extra dividend, per share; whoever is short pays it */
    DSR_EACHAWAY(d) if (d->seats[k].c_shorted[i]) { dsr_seatpays(&d->seats[k], per * d->seats[k].c_shorted[i]); d->seats[k].c_sbasis[i] -= per * d->seats[k].c_shorted[i]; }
    if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (k != d->seat && d->co[i].bot[dsr_slot(k)]) { DsrSeat *s = &d->seats[k]; long long v = per * d->co[i].bot[dsr_slot(k)]; s->cash += v; s->qdiv += v; s->paid_out += v;
        char msg[128]; snprintf(msg, sizeof msg, "%s pays an extra %lld.%02lld a share, %lld.%02lld to you.", d->co[i].tick, per / 100, per % 100, v / 100, v % 100); dsr_tell(d, k, msg, 1); } }
/* somebody is elected: whoever ran it before is out */
static void dsr_otherceo(Dsr *d, int i) {
    if (d->hum > 1) for (int k = 0; k < d->hum; k++) if (k != d->seat && d->seats[k].c_ceo[i]) { d->seats[k].c_ceo[i] = 0; d->seats[k].c_ceolost[i] = 0; char msg[128]; snprintf(msg, sizeof msg, "%s has replaced you as chief executive of %s.", dsr_pname(d, d->seat), d->co[i].tick); dsr_tell(d, k, msg, 1); } }
