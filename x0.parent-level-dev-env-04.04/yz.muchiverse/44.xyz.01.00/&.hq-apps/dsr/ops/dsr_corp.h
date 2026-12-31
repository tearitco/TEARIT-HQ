/* dsr_corp.h - running companies: the rules added 2026-12-29 for what a company pays, owes, starts, sues and closes. Included once by dsr_core.h.
 * Every effect here has a row name of its own, so a ledger written before them replays exactly as it did. Refusals are not here: dsr_corpop.h asks the
 * "why" functions below before a row is written. Payer, buyer and plaintiff are written as "you" or a stock symbol (symbols are capitals, so never "you").
 * Rows: XDIVT|TICK|cents in all, LIQ2|TICK, TFLIQ2|TICK, SPIN2|PARENT|SUB|percent,
 * START2|payer|cents|kind|industry|SYM|name, NCAP2|cents, HOLDCO|1, CONTR2|payer|TICK|C, A, L or S|amount, OFFER2|TICK|buyer, pub or out|cents, ISSUE2|TICK|face|rate|bank debt repaid,
 * RETIRE2|TICK|C or M|percent, LOAN2|BANK|kind|cents, NLCALL|BANK|TICK|percent, NLBUY|BANK|TICK, NLFALL|BANK|1 or 0, ASSETB|BUYER|SELLER|cost, COLEND|TICK|BANK,
 * SUE2|plaintiff|TICK|cents, RESIGN|1, FIRE2|TICK, LBO2|TICK|shares, GREEN2|TICK|holder|percent, OPTSET|TICK. */
#define DSR_HOLDCO "Holding Company"
static int dsr_isholdco(const DsrCo *c) { return !strcmp(c->ind, DSR_HOLDCO); }
/* The desk's lowest rating covers every price under 80% of net worth, so the two worst states of the reference (weak, and D) are told apart by price. OURS: 60% and 40%. */
static int dsr_weak(const DsrCo *c) { if (c->g9) return cr_grade(c) <= 3; return c->price * 100 < c->book * 60 || c->book < 100; }
static int dsr_dead(const DsrCo *c) { if (c->g9) return cr_grade(c) <= 1; return c->price * 100 < c->book * 40 || c->book < 100; }
/* what a company earns in a year at its present settings, per share, after tax */
static long long dsr_yearearn(const Dsr *d, const DsrCo *c) {
    if (!c->shares || c->kind == 3) return 0;
    long long e = dsr_opearn(d, c, c->kind ? dsr_finincome(d, c, 700) : 0) - (c->book * c->prod + 5000) / 10000; return 12 * dsr_after_tax(d, e); }
/* the most it may promise a share: a fifth of the price (the reference offers 0 to 1.99 on a 9.97 company), and no more than a year's earnings and the cash it has (OURS); nothing new while its credit is weak */
static int dsr_divmax(const Dsr *d, const DsrCo *c) {
    if (!c->shares || (dsr_weak(c) && !c->div)) return 0;
    long long e = dsr_yearearn(d, c), m = (e > 0 ? e : 0) + c->cash / c->shares; if (m > c->price / 5) m = c->price / 5; return (int)(m > 1000 ? 1000 : m); }
/* before the month's payments: a dividend the cash and the month's earnings cannot cover is stopped */
static void dsr_paycheck(Dsr *d) {
    if (d->rules < 3) return;
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i]; if (!c->div || !c->shares || c->kind == 3) continue;
        long long e = dsr_yearearn(d, c) / 12; if (e < 0) e = 0;
        if ((c->div + 6) / 12 * c->shares <= c->cash + e * c->shares && (c->div + 6) / 12 < c->book) continue;
        c->div = 0; if (c->held || d->hum > 1 || dsr_control(d, c)) { char msg[128]; snprintf(msg, sizeof msg, "%s has not the cash for its dividend and stops paying it.", c->tick); dsr_say(d, msg); } }
}
/* the income tax that extra income of each kind would add to this year's bill */
static long long dsr_taxon(const Dsr *d, long long st, long long lt, long long qdiv) {
    static Dsr t; t = *d; long long was = dsr_incometax(&t); t = *d; t.st += st; t.lt += lt; t.qdiv += qdiv; long long now = dsr_incometax(&t); return now > was ? now - was : 0; }
/* how many different stocks you (a = -1) or a company hold; 15 is the reference's limit */
#define DSR_MAXSTOCKS 15
static int dsr_nstocks(const Dsr *d, int a) { int n = 0; for (int j = 0; j < d->n; j++) n += d->co[j].shares > 0 && (a < 0 ? d->co[j].held : d->co[a].own[j]) > 0; return n; }

/* ---- extraordinary dividend: a sum in all, the same for every share. At most the cash, and half of net worth (OURS); one a year (OURS). Every holder is paid. */
static long long dsr_xdivmax(const DsrCo *c) { long long m = c->book * c->shares / 2; if (c->cash < m) m = c->cash; return c->shares > 0 && m > 0 ? m / c->shares * c->shares : 0; }
static const char *dsr_xdivwhy(const Dsr *d, int i) {
    const DsrCo *c = &d->co[i];
    if (d->month < d->xdiv_at[i] + 12) return "Regulators allow one extraordinary dividend a year.";
    if (dsr_weak(c) || d->hdue[i]) return "Its finances are too weak to pay an extraordinary dividend.";
    if (dsr_xdivmax(c) <= 0) return "The company has no cash to pay out.";
    return 0; }
static void dsr_xdivpay(Dsr *d, int i, long long total) {
    DsrCo *c = &d->co[i]; long long per = total / c->shares; if (per < 1 || per >= c->book) return;
    dsr_cocash(c, -per * c->shares); c->book -= per; c->price = c->price > per ? c->price - per : 1; d->xdiv_at[i] = d->month;
    for (int j = 0; j < d->n; j++) if (j != i && d->co[j].own[i]) { dsr_cocash(&d->co[j], per * d->co[j].own[i]); d->co[j].book += per * d->co[j].own[i] / d->co[j].shares; }
    for (int b = 0; b < DSR_BOTS; b++) d->bcash[b] += per * c->bot[b];
    dsr_otherpay(d, i, per);
    d->cash += per * c->held; d->qdiv += per * c->held; d->paid_out += per * c->held;
    snprintf(d->last, sizeof(d->last), "%s pays an extra %lld.%02lld a share, %lld.%02lld to you.", c->tick, per / 100, per % 100, per * c->held / 100, per * c->held % 100); }

/* ---- closing companies */
/* every option on company i, yours and other companies', is settled at what it is in the money at price px */
static void dsr_optsettle(Dsr *d, int i, long long px) {
    for (int k = 0; k < DSR_NOPT; k++) if (d->opt[k].on && d->opt[k].co == i) {
        long long in = d->opt[k].put ? d->opt[k].strike - px : px - d->opt[k].strike, pay = (in > 0 ? in : 0) * d->opt[k].qty; dsr_cash(d, pay); dsr_gain(d, pay - d->opt[k].cost, d->month); d->opt[k].on = 0; }
    if (!d->guest) for (int k = 0; k < DSR_NCOPT; k++) if (d->copt[k].on && d->copt[k].co == i) { long long in = d->copt[k].put ? d->copt[k].strike - px : px - d->copt[k].strike; dsr_cclose(d, k, (in > 0 ? in : 0) * d->copt[k].qty); } }
static int dsr_otherbank(const Dsr *d, int not1) { for (int j = 0; j < d->n; j++) if (j != not1 && d->co[j].kind == 1 && d->co[j].shares > 0) return j; return -1; }
static void dsr_repayloan(Dsr *d, int i, long long amt) { DsrCo *c = &d->co[i]; if (c->lby < 0) return; if (amt > c->lent) amt = c->lent; d->co[c->lby].loan[0] -= amt; c->lent -= amt; }
static long long dsr_stockval(const Dsr *d, int i) { long long v = 0; for (int j = 0; j < d->n; j++) v += d->co[i].own[j] * d->co[j].price; return v; }
/* business assets, the same figure as on the Financial Profile: what it owes paid for part of them */
static long long dsr_opassets(const Dsr *d, int i) { const DsrCo *c = &d->co[i]; long long v = c->book * c->shares - c->cash - dsr_stockval(d, i); if (!c->kind) v += c->bonds + c->reserve + c->dep + c->lent + c->drawn; for (int k = 0; !c->kind && k < DSR_NCOPT; k++) if (d->copt[k].on && d->copt[k].by == i) v += d->copt[k].mark; for (int k = 0; k < DSR_NA; k++) v -= d->cg[i][k] * d->ap[k]; v -= cb_value(d, i); return v > 0 ? v : 0; }
/* what a share gets in a taxable liquidation: business assets go at 10% under cost, as when they are sold a tenth at a time, and stock at the usual commission */
static long long dsr_liqshare(const Dsr *d, int i) { const DsrCo *c = &d->co[i]; if (!c->shares) return 0; return c->book + c->reserve - (dsr_opassets(d, i) / 10 + dsr_stockval(d, i) * d->fee / 1000) / c->shares; }
static void dsr_restclosed(Dsr *d, int i, int bank); static void dsr_restfolded(Dsr *d, int a, int b); static void dsr_restcalled(Dsr *d, int i, int pct);
static void dsr_liq2(Dsr *d, int i) {
    DsrCo *m = &d->co[i];
    if (m->swleft) { m->book += dsr_after_tax(d, dsr_swpay(d, m, m->swleft) / m->shares); m->swleft = 0; }
    if (dsr_hvalue(d, i)) dsr_hclose(d, i);
    dsr_ctsell(d, i); dsr_cbmove(d, i, -1);
    d->hdue[i] = d->hrest[i] = 0;
    for (int k = 0; k < DSR_NCOPT; k++) if (d->copt[k].on && d->copt[k].by == i) dsr_cclose(d, k, dsr_coval(d, k));
    m->book = dsr_liqshare(d, i); if (m->book < 1) m->book = 1; m->reserve = 0;
    for (int j = 0; j < d->n; j++) if (m->own[j]) { d->obas[i][j] = 0; d->co[j].corp -= m->own[j]; if (d->co[j].corp < 0) d->co[j].corp = 0; m->own[j] = 0; }      /* its stock is sold to the public */
    if (m->mybonds) { d->cash += m->mybonds; dsr_gain(d, m->mybonds - m->bpaid, m->bsince); }
    m->bonds = m->mybonds = m->coupon = m->bpaid = 0; d->bond_new[i] = 0;
    dsr_repayloan(d, i, m->lent); m->lby = -1; m->frozen = 0; d->cash += m->adv; m->adv = 0;
    int to = dsr_otherbank(d, i);
    if (m->kind == 1) for (int j = 0; j < d->n; j++) if (d->co[j].lby == i) { d->co[j].lby = to; if (to >= 0) d->co[to].loan[0] += d->co[j].lent; else d->co[j].lent = 0; }      /* its borrowers are taken on by another bank */
    if (d->lender == i) d->lender = to;
    memset(m->loan, 0, sizeof(m->loan)); m->dep = 0;
    m->price = m->book; dsr_shorts(d); dsr_cover(d, m, m->shorted); dsr_optsettle(d, i, m->book);
    dsr_others(d, dsr_restclosed, i, to);
    long long got = m->held * m->book; if (m->held) dsr_gain(d, got - m->paid, m->since); d->cash += got;
    for (int b = 0; b < DSR_BOTS; b++) { d->bcash[b] += m->bot[b] * m->book; m->bot[b] = 0; }
    for (int j = 0; j < d->n; j++) { DsrCo *h = &d->co[j]; if (j == i || !h->own[i] || !h->shares) continue; dsr_cocash(h, h->own[i] * m->book); h->book += (m->book - m->omark) * h->own[i] / h->shares; if (h->book < 1) h->book = 1; h->own[i] = 0; d->obas[j][i] = 0; }
    m->corp = m->omark = m->ofq = m->aof = 0; m->shares = m->held = m->paid = 0; m->price = m->last_price = m->cash = m->taxloss = 0; m->book = 1; m->ceo = m->div = 0;
    snprintf(d->last, sizeof(d->last), "%s is liquidated. You received %lld.%02lld.", m->tick, got / 100, got % 100); }
/* tax on a liquidation or an extra dividend, for the notice */
static long long corp_liqtax(const Dsr *d, int i) { const DsrCo *c = &d->co[i]; long long g = c->held * dsr_liqshare(d, i) - c->paid; return g > 0 ? d->month - c->since >= 12 ? dsr_taxon(d, 0, g, 0) : dsr_taxon(d, g, 0, 0) : 0; }
/* into the parent, with no tax: what the first version left behind goes along too (bonds, bank loan, a bank's loans and deposits, options, swap, fund contracts) */
static const char *dsr_tfwhy(const Dsr *d, int a, int b) {
    if (d->co[b].book < 100) return "Its creditors block it: the company is worth next to nothing.";
    if (dsr_weak(&d->co[a])) return "Creditors and regulators block it: the parent's credit is too weak.";
    if (d->co[a].bonds && d->co[b].bonds) return "Bondholders block it. Call in the bonds of one of the two first.";
    return 0; }
static void dsr_taxfree2(Dsr *d, int a, int b) {
    DsrCo *A = &d->co[a], *B = &d->co[b];
    if (B->swleft) { B->book += dsr_after_tax(d, dsr_swpay(d, B, B->swleft) / B->shares); if (B->book < 1) B->book = 1; B->swleft = 0; }
    if (dsr_hvalue(d, b)) dsr_hclose(d, b);
    dsr_ctmove(d, a, b); dsr_cbmove(d, b, a);
    B->book += B->reserve; B->reserve = 0; dsr_optsettle(d, b, B->price);
    dsr_others(d, dsr_restfolded, a, b);
    for (int k = 0; k < DSR_NCOPT; k++) if (d->copt[k].on && d->copt[k].by == b) d->copt[k].by = a;
    if (B->bonds) { A->bonds = B->bonds; A->coupon = B->coupon; A->mybonds = B->mybonds; A->bpaid = B->bpaid; A->bsince = B->bsince; d->bond_new[a] = d->bond_new[b]; d->bond_at[a] = d->bond_at[b]; d->bond_due[a] = d->bond_due[b]; d->bond_spr[a] = d->bond_spr[b]; B->bonds = B->mybonds = B->coupon = B->bpaid = 0; d->bond_new[b] = 0; }
    cr_merge(A, B);
    if (B->lby >= 0 && B->lent) { if (A->lby < 0) A->lby = B->lby; else if (A->lby != B->lby) { d->co[B->lby].loan[0] -= B->lent; d->co[A->lby].loan[0] += B->lent; } A->lent += B->lent; }
    B->lent = 0; B->lby = -1;
    for (int k = 0; k < 4; k++) { A->loan[k] += B->loan[k]; B->loan[k] = 0; }
    A->dep += B->dep; B->dep = 0; A->sales += B->sales;
    for (int j = 0; j < d->n; j++) { if (d->co[j].lby == b) d->co[j].lby = a; if (d->co[j].kind == 3 && !strcmp(d->co[j].adviser, B->tick)) memcpy(d->co[j].adviser, A->tick, sizeof A->tick); }
    if (d->lender == b) d->lender = a;
    B->ceo = B->div = 0; dsr_taxfree(d, a, b); }
/* spin-off of part of the stock held in a subsidiary. NULL = no tax; else why the holders pay tax on it as on a dividend (the reference's three tests) */
static const char *dsr_spintaxed(const Dsr *d, int p, int s, int pct) {
    const DsrCo *S = &d->co[s]; long long q = d->co[p].own[s] * pct / 100;
    if (q * 5 < S->shares * 4) return "under 80% of the subsidiary is handed out";
    if (dsr_isholdco(S)) return "a holding company is not an active business";
    if (d->s80[s] < 0 || d->month - d->s80[s] < 60) return "it has not been an 80% subsidiary for five years";
    return 0; }
static void dsr_spin2(Dsr *d, int p, int s, int pct) {
    DsrCo *P = &d->co[p], *S = &d->co[s]; const char *taxed = dsr_spintaxed(d, p, s, pct);
    long long q = P->own[s] * pct / 100, value = q * S->price, whole = P->price * P->shares, each = value / P->shares, mine = q * P->held / P->shares, moved = whole > value ? P->paid * value / whole : P->paid;
    if (mine) { if (!S->held) S->since = taxed ? d->month : P->since; S->held += mine; if (taxed) { S->paid += mine * S->price; d->qdiv += mine * S->price; } else { S->paid += moved; P->paid -= moved; } }
    dsr_otherspin(d, p, s, q, value, whole, taxed != 0);
    for (int b = 0; b < DSR_BOTS; b++) S->bot[b] += q * P->bot[b] / P->shares;
    for (int i = 0; i < d->n; i++) if (i != p && i != s && d->co[i].own[p]) { long long got = q * d->co[i].own[p] / P->shares; dsr_oadd(d, i, s, got * S->price); d->co[i].own[s] += got; S->corp += got; if (d->co[i].shares) d->co[i].book += got * S->price / d->co[i].shares; }
    dsr_ocut(d, p, s, q); P->own[s] -= q; S->corp -= q; if (S->corp < 0) S->corp = 0;
    P->book -= each; if (P->book < 1) P->book = 1;
    P->price -= each; if (P->price < 1) P->price = 1;
    snprintf(d->last, sizeof(d->last), "%s spins off %d%% of its %s stock, %s.", P->tick, pct, S->tick, taxed ? "taxed as a dividend" : "tax free"); }

/* ---- the active entity: you after Select Player, else the company on screen if you control it, else you. -1 = you */
static int dsr_payer(const Dsr *d) { return !d->who && d->co[d->pick].shares && dsr_control(d, &d->co[d->pick]) ? d->pick : -1; }
static int dsr_whois(const Dsr *d, const char *s) { return !strcmp(s, "you") ? -1 : dsr_find(d, s); }      /* -1 you or unknown: a row's writer checked it */
static const char *dsr_whoname(const Dsr *d, int a) { return a < 0 ? "you" : d->co[a].tick; }
static long long dsr_whocash(const Dsr *d, int a) { return a < 0 ? d->cash : d->co[a].cash; }
/* start-up costs: a tenth of the capital up to a limit by kind. The reference's limits are 25, 100 and 200 M against a least capital of 100 M; ours keep those proportions */
static long long dsr_startcost(const Dsr *d, long long cents, int kind, int hold) { long long cap = hold ? d->step / 2 : kind ? 4 * d->step : 2 * d->step, v = cents / 10; return v < cap ? v : cap; }
static long long dsr_startleast(const Dsr *d) { return (d->nw_kind ? 20 : 2) * d->step; }
/* the company itself; who owns it is the caller's to say */
static int dsr_newco(Dsr *d, long long cents, int kind, const char *ind, const char *sym, const char *name) {
    DsrCo *s = &d->co[d->n]; int id = d->n; memset(s, 0, sizeof(*s)); snprintf(s->ind, sizeof s->ind, "%s", ind); snprintf(s->tick, sizeof s->tick, "%s", sym); snprintf(s->name, sizeof s->name, "%s", name);
    long long cost = dsr_startcost(d, cents, kind, dsr_isholdco(s));
    s->book = (cents - cost) / d->shares; if (s->book < 1) s->book = 1; s->price = s->last_price = s->omark = s->book; s->cash = cents - cost; s->shares = d->shares; s->born = d->month; s->offered = -12; s->asset_month = -1; s->sued = -100; s->afee = 6; s->since = d->month; s->nh = 1; s->hp[0] = s->hh[0] = s->hl[0] = s->price; s->hb[0] = s->book;
    s->kind = kind == 1 || kind == 2 ? kind : 0; dsr_books_open(s); cr_start(d, s); s->loan[0] = 0; s->lby = -1; d->n++; return id; }
static void dsr_start2(Dsr *d, int p, long long cents, int kind, const char *ind, const char *sym, const char *name) {
    int id = dsr_newco(d, cents, kind, ind, sym, name); DsrCo *s = &d->co[id];
    if (p < 0) { s->held = d->shares; s->paid = cents; d->cash -= cents; } else { DsrCo *P = &d->co[p]; dsr_cocash(P, -cents); P->book -= (cents - s->price * s->shares) / P->shares; if (P->book < 1) P->book = 1; dsr_oadd(d, p, id, cents); P->own[id] = d->shares; s->corp = d->shares; }
    d->st3 = d->st2; d->st2 = d->started; d->started = d->month; d->prev = d->pick; d->pick = id; d->who = 0; d->nw_ind[0] = 0; d->nw_land = 1; d->indg[0] = 0; snprintf(d->report, sizeof(d->report), "newland");
    snprintf(d->last, sizeof(d->last), "%s (%s) is started. %s all of it.", name, sym, p < 0 ? "You own" : "Your company owns"); }
/* a wholly owned company of the payer's, the only kind that can be given capital */
static int dsr_wholly(const Dsr *d, int p, int t) { const DsrCo *T = &d->co[t]; return t != p && T->shares > 0 && T->kind != 3 && (p < 0 ? T->held : d->co[p].own[t]) >= T->shares; }
/* C cash, A business assets (companies only), L and S your government bonds, which it sells at once */
static void dsr_contr2(Dsr *d, int p, int t, char what, long long v) {
    DsrCo *T = &d->co[t]; long long units = 0; int g = what == 'L' ? 5 : 6;
    if (what == 'L' || what == 'S') { units = v; v = units * d->ap[g]; }
    long long per = v / T->shares;
    if (what == 'C') { if (p < 0) { d->cash -= v; T->paid += v; } else { dsr_cocash(&d->co[p], -v); } dsr_cocash(T, v); }
    else if (what == 'A') { DsrCo *P = &d->co[p]; long long op = dsr_opassets(d, p), mv = op > 0 ? P->sales * v / op : 0; P->sales -= mv; T->sales += mv; if (dsr_isholdco(T)) { memcpy(T->ind, P->ind, sizeof T->ind); T->kind = 0; } }
    else { long long basis = d->ah[g] ? d->gcost[g] * units / d->ah[g] : 0; d->gcost[g] -= basis; d->ah[g] -= units; T->paid += basis; dsr_cocash(T, v); }
    if (p >= 0) { d->co[p].book -= per * T->shares / d->co[p].shares; if (d->co[p].book < 1) d->co[p].book = 1; }      /* it comes back as the stock is marked up, below */
    T->book += per; T->price += per;
    snprintf(d->last, sizeof(d->last), "%s put%s %lld.%02lld into %s.", p < 0 ? "You" : d->co[p].tick, p < 0 ? "" : "s", v / 100, v % 100, T->tick); }

/* ---- stock and bond offerings */
/* new stock goes at the market price to you, your companies and the public, and at 95% to an outside investor (the reference's figure) */
static long long dsr_offprice(const DsrCo *c, int out) { long long p = out ? c->price * 95 / 100 : c->price; return p > 0 ? p : 1; }
/* the most one offering can raise: half the company's market value (OURS) from others, all of it from you or your companies */
static long long dsr_offmax(const DsrCo *c, int out) { return c->price * c->shares / (out ? 2 : 1); }
static const char *dsr_offwhy(const Dsr *d, int i, int pub) {
    const DsrCo *c = &d->co[i];
    if (dsr_halted(d, i)) return "Trading is halted: a takeover bid is pending.";
    if (pub && d->month < c->born + 24) return "The underwriters say the company is too new. It needs a track record.";
    if (d->month < c->offered + 12) return "It cannot do another stock offering so soon.";
    if (dsr_dead(c)) return "Nobody will buy new stock of a company so close to bankruptcy.";
    return 0; }
static void dsr_offer2(Dsr *d, int i, int buyer, int out, long long cents) {      /* buyer: -2 the public or an outside investor, -1 you, else a company */
    DsrCo *m = &d->co[i]; long long px = dsr_offprice(m, out), more = cents / px, paid = more * px; if (more < 1) return;
    m->book = (m->book * m->shares + paid) / (m->shares + more); if (m->book < 1) m->book = 1; m->shares += more; m->offered = d->month; dsr_cocash(m, paid);
    if (buyer == -1) { if (!m->held) m->since = d->month; d->cash -= paid; m->held += more; m->paid += paid; }
    else if (buyer >= 0) { if (!m->corp) m->omark = m->price; dsr_cocash(&d->co[buyer], -paid); dsr_oadd(d, buyer, i, paid); d->co[buyer].own[i] += more; m->corp += more; }
    snprintf(d->last, sizeof(d->last), "%s sells %lld new shares to %s for %lld.%02lld.", m->tick, more, buyer == -1 ? "you" : buyer >= 0 ? d->co[buyer].tick : out ? "an outside investor" : "the public", paid / 100, paid % 100); }
/* Bonds. The coupon is the prime rate plus a spread for the rating and for the size against net worth; every figure is OURS. The company gets the cash. */
static long long dsr_bondquote(const Dsr *d, const DsrCo *c, long long face) {
    const char *r = dsr_rating(c); long long nw = c->book * c->shares, sp = !strcmp(r, "AAA") ? 50 : !strcmp(r, "A") ? 100 : !strcmp(r, "BBB") ? 175 : 300; if (c->g9) { static const int s9[11] = {800, 800, 650, 550, 450, 375, 300, 175, 100, 75, 50}; sp = s9[cr_grade(c)]; } return d->rate + sp + (nw > 0 ? face * 600 / nw : 0); }
static long long dsr_bondmost(const DsrCo *c) { return c->book * c->shares / 2; }
static const char *dsr_bondwhy(const Dsr *d, int i) {
    const DsrCo *c = &d->co[i];
    if (d->month < c->born + 24) return "Too new: the underwriters cannot float bonds without an earnings history.";
    if (c->bonds) return "No more bonds until the existing issue is retired.";
    if (dsr_dead(c)) return "Its credit is too poor to float any bonds.";
    if (d->rate > 1200) return "Interest rates are too high to float bonds now.";      /* OURS: a prime rate over 12% */
    if (dsr_bondmost(c) < d->step / 2) return "The company is too small for a bond issue.";
    return 0; }
static void dsr_issue2(Dsr *d, int i, long long face, long long rate, long long repay) {
    DsrCo *c = &d->co[i]; long long fee = face * d->fee / 1000, pen = 0;
    c->bonds = face; c->coupon = rate; c->mybonds = c->bpaid = 0; d->bond_new[i] = 1; d->bond_at[i] = d->month; d->bond_spr[i] = rate - (d->rules >= 5 ? dsr_longy(d) : d->rate); d->bond_due[i] = d->rules >= 5 ? d->month + 240 : 0;
    if (repay > c->lent || c->lby < 0) repay = c->lby < 0 ? 0 : c->lent;
    if (repay) { pen = repay * 2 / 100; dsr_repayloan(d, i, repay); }      /* a 2% prepayment penalty, as in the reference */
    dsr_cocash(c, face - fee - repay - pen); c->book -= (fee + pen) / c->shares; if (c->book < 1) c->book = 1;
    snprintf(d->last, sizeof(d->last), "%s issues %lld.%02lld of %lld.%02lld%% bonds.", c->tick, face / 100, face % 100, rate / 100, rate % 100); }
/* what a bond issue does to its company in a month, before tax. An issue from before 2026-12-29 put its money to work at 10%; a new one is cash, which
   earns the short government rate while it lies there (OURS) */
static long long dsr_bondnet(const Dsr *d, const DsrCo *c) {
    if (!d->bond_new[c - d->co]) return c->bonds * (1000 - c->coupon) / 120000;
    long long idle = c->cash < c->bonds ? c->cash : c->bonds; return idle * dsr_shorty(d) / 120000 - c->bonds * c->coupon / 120000; }
/* the call price: 105% of par, a point less each year down to par. The reference says up to 105; the steps are OURS */
static long long bo_callpx(const Dsr *d, int i); static int bo_callable(const Dsr *d, int i);
static long long dsr_callpx(const Dsr *d, int i) { if (bo_on(d, i)) return bo_callpx(d, i); long long y = d->bond_new[i] ? (d->month - d->bond_at[i]) / 12 : 5; return y >= 5 ? 100 : 105 - y; }
static long long dsr_retface(const Dsr *d, int i, int call, int pct) { const DsrCo *c = &d->co[i]; long long all = call ? c->bonds : c->bonds - c->mybonds - dsr_otherbonds(d, i); return pct >= 100 ? all : all * pct / 100; }
static long long dsr_retcost(const Dsr *d, int i, int call, int pct) { long long f = dsr_retface(d, i, call, pct), v = f * (call ? dsr_callpx(d, i) : dsr_bondpx(d, &d->co[i])) / 100; return call ? v : v + v * d->fee / 1000; }
static const char *dsr_retwhy(const Dsr *d, int i, int call, int pct) {
    const DsrCo *c = &d->co[i];
    if (!c->bonds) return "This company has no bond issue outstanding.";
    if (dsr_weak(c)) return "Its credit is too weak: other creditors come before the bondholders.";
    if (call && bo_on(d, i)) { if (!bo_callable(d, i)) return "The bonds cannot be called while more than ten years remain."; } else
    if (call && d->bond_new[i] && d->month < d->bond_at[i] + 12) return "The bonds cannot be called in their first year.";      /* OURS */
    if (!call && c->bonds <= c->mybonds + dsr_otherbonds(d, i)) return "You hold the whole issue, so none is on the market.";
    if (pct && dsr_retface(d, i, call, pct) <= 0) return "That is too few bonds.";
    if (pct && dsr_retcost(d, i, call, pct) > c->cash) return "The company has not the cash for that.";
    return 0; }
static void dsr_calledmine(Dsr *d, int i, int pct) {
    DsrCo *c = &d->co[i]; if (!c->mybonds) return; long long mine = pct >= 100 ? c->mybonds : c->mybonds * pct / 100, got = mine * dsr_callpx(d, i) / 100, basis = c->bpaid * mine / c->mybonds; dsr_gain(d, got - basis, c->bsince); c->bpaid -= basis; c->mybonds -= mine; d->cash += got;
    if (d->guest) { char msg[128]; snprintf(msg, sizeof msg, "%s calls in its bonds. You receive %lld.%02lld.", c->tick, got / 100, got % 100); dsr_say(d, msg); } }
static void dsr_retire2(Dsr *d, int i, int call, int pct) {
    DsrCo *c = &d->co[i]; long long f = dsr_retface(d, i, call, pct), cost = dsr_retcost(d, i, call, pct);
    if (call) { dsr_calledmine(d, i, pct); dsr_others(d, dsr_restcalled, i, pct); }
    dsr_cocash(c, -cost); c->book -= (cost - f) / c->shares; if (c->book < 1) c->book = 1; c->bonds -= f; if (c->mybonds > c->bonds) c->mybonds = c->bonds;
    if (c->bonds <= 0) { c->bonds = c->mybonds = c->coupon = c->bpaid = 0; d->bond_new[i] = 0; }
    snprintf(d->last, sizeof(d->last), "%s %s %lld.%02lld of its bonds for %lld.%02lld.", c->tick, call ? "calls in" : "buys back", f / 100, f % 100, cost / 100, cost % 100); }

/* ---- bank loans */
/* what a business loan costs another bank, in percent of what is owed: 108 at best, 92 for the usual poor borrower, 20 in default (the reference's help); between them OURS */
static int dsr_loanpct(const DsrCo *q) { if (q->g9) { static const int p9[11] = {20, 20, 65, 80, 92, 96, 99, 102, 104, 106, 108}; return p9[cr_grade(q)]; } if (q->book < 100) return 20; if (dsr_dead(q)) return 50; const char *r = dsr_rating(q); return !strcmp(r, "AAA") ? 108 : !strcmp(r, "A") ? 102 : !strcmp(r, "BBB") ? 97 : 92; }
static long long dsr_loancap(const DsrCo *m, int k) { long long r = m->kind == 1 ? 10 * m->book * m->shares - dsr_loans(m) : k == 3 ? m->dep - m->loan[3] : 0; return r > 0 ? r : 0; }
/* why company q cannot be made to repay */
static const char *dsr_callwhy(const Dsr *d, int bank, int q) {
    const DsrCo *c = &d->co[q];
    if (c->lby != bank || c->lent <= 0) return "That company is not a borrower of this bank.";
    if (!c9bb(c)) return "A loan cannot be called while the borrower is rated BBB or better.";
    if (c->cash <= 0) return "It has no cash to repay with.";
    return 0; }

/* ---- dealing in business assets: at 95% of cost, a tenth of the seller at most, inside one industry; a holding company may enter a new one */
static long long dsr_assetmax(const Dsr *d, int s) { return dsr_opassets(d, s) / 10; }
static const char *dsr_sellwhy(const Dsr *d, int a, int s) {
    const DsrCo *A = &d->co[a], *S = &d->co[s];
    if (a == s) return "It cannot buy assets from itself.";
    if (!S->shares || S->kind || dsr_isholdco(S)) return "It has no business assets to sell.";
    if (!dsr_isholdco(A) && strcmp(A->ind, S->ind)) return "It can buy assets only from a company in its own industry.";
    if (!dsr_control(d, S) && dsr_credit(S) >= 120) return "It will not part with such profitable assets.";      /* rated AAA (OURS) */
    if (S->asset_month == d->month) return "That company has dealt in assets this month.";
    if (dsr_assetmax(d, s) < 100) return "It has too few assets to sell any.";
    return 0; }
static int dsr_asharepct(const Dsr *d, int a, int s, long long cost) {      /* the buyer's market share afterwards */
    long long op = dsr_opassets(d, s), all = 0; if (op <= 0) return 0;
    for (int j = 0; j < d->n; j++) if (d->co[j].shares && !d->co[j].kind && !strcmp(d->co[j].ind, d->co[s].ind)) all += d->co[j].sales;
    return all ? (int)((dsr_isholdco(&d->co[a]) ? 0 : dsr_share(d, a)) + d->co[s].sales * cost / op * 100 / all) : 0; }
static void dsr_assetb(Dsr *d, int a, int s, long long cost) {
    DsrCo *A = &d->co[a], *S = &d->co[s]; long long pay = cost * 95 / 100, off = cost - pay, op = dsr_opassets(d, s), mv = op > 0 ? S->sales * cost / op : 0;
    dsr_cocash(A, -pay); dsr_cocash(S, pay); A->book += off / A->shares; S->book -= off / S->shares + (off % S->shares != 0); if (S->book < 1) S->book = 1; S->taxloss += off; S->sales -= mv; A->sales += mv; A->asset_month = S->asset_month = d->month;
    if (dsr_isholdco(A)) memcpy(A->ind, S->ind, sizeof A->ind);
    snprintf(d->last, sizeof(d->last), "%s buys business assets from %s for %lld.%02lld.", A->tick, S->tick, pay / 100, pay % 100); }

/* ---- a merger allowed only if assets are sold. From the help: 80 percent of the fees are due when you refuse. OURS: it is asked for up to 15 points over the
 * merger limit (beyond that the merger is stopped), what is over the limit is sold at 95 percent of cost, and the largest other company of the industry gets its sales.
 * What assets must go, 0 = nothing is asked. */
static long long dsr_divsales(const Dsr *d, int a, int b) { long long all = 0; for (int j = 0; j < d->n; j++) if (d->co[j].shares && !d->co[j].kind && !strcmp(d->co[j].ind, d->co[a].ind)) all += d->co[j].sales; long long x = (d->rules >= 8 ? dsr_mergemine(d, a, b) : d->co[a].sales) + d->co[b].sales - all * dsr_mergelimit(d, a, b) / 100; return x > 0 ? x : 0; }
static long long dsr_divneed(const Dsr *d, int a, int b, int prem) {
    int part = 0, s = a < 0 || dsr_mergewhy(d, a, b, prem) ? 0 : dsr_mergeshare(d, a, b); if (s <= dsr_mergelimit(d, a, b) || s > dsr_mergelimit(d, a, b) + 15 || !dsr_mergefail(d, a, b, prem, &part) || part != 60) return 0;
    long long x = dsr_divsales(d, a, b), sales = d->co[b].sales, op = dsr_opassets(d, b); if (sales <= 0 || x > sales) return 0;
    return (long long)((__int128)op * x / sales); }      /* the target sells them */
static void dsr_divm(Dsr *d, int a, int b, int prem, int agree) {
    long long cost = dsr_divneed(d, a, b, prem), x = dsr_divsales(d, a, b); if (!cost) return; DsrCo *A = &d->co[a], *B = &d->co[b]; long long fee = dsr_mergefee(d, a, b) * (agree ? 100 : 80) / 100;
    dsr_cocash(A, -fee); A->book -= fee / A->shares; if (A->book < 1) A->book = 1;
    if (!agree) snprintf(d->last, sizeof d->last, "No merger: %s will not sell assets as the government asks.", A->tick);
    else { int to = -1; for (int j = 0; j < d->n; j++) if (j != a && j != b && d->co[j].shares && !d->co[j].kind && !strcmp(d->co[j].ind, A->ind) && (to < 0 || d->co[j].sales > d->co[to].sales)) to = j;
        long long off = cost - cost * 95 / 100; dsr_cocash(B, cost - off); B->book -= off / B->shares; if (B->book < 1) B->book = 1; B->taxloss += off; B->sales -= x; if (to >= 0) d->co[to].sales += x;
        dsr_merge(d, a, b, prem); dsr_mergeafter(d, a, b); dsr_shorts(d); dsr_cover(d, B, B->shorted); snprintf(d->last, sizeof d->last, "%s merges with %s, after selling assets for %lld.%02lld.", A->tick, B->tick, (cost - off) / 100, (cost - off) % 100); }
    dsr_say(d, d->last); }

/* ---- suits */
static int dsr_suitpending(const Dsr *d, int p, int t) { return d->month < d->suit_till[p + 1][t]; }
static long long dsr_worth(const Dsr *d); static int dsr_halted(const Dsr *d, int i);
#include "dsr_dirt.h"
#include "dsr_botco.h"
static void dsr_sue2(Dsr *d, int p, int t, long long cents) {
    if (d->rules >= 11) { dirt_sue(d, p, t, cents); return; }
    DsrCo *T = &d->co[t]; static const int out[3] = {35, 25, 15};      /* percent of cases a judge throws out at once, by law firm (OURS) */
    unsigned long long r = dsr_mix((unsigned long long)d->seed * 613ULL + (unsigned long long)dsr_today(d) * 8191ULL + (unsigned long long)(p + 1) * 257ULL + (unsigned long long)t);
    if (p < 0) d->cash -= cents; else { DsrCo *P = &d->co[p]; dsr_cocash(P, -cents); P->book -= cents / P->shares; if (P->book < 1) P->book = 1; }
    d->suit_till[p + 1][t] = (short)(d->month + 3); d->karma++;      /* a suit runs three months (OURS) */
    if ((int)(r % 100) < out[d->set[SET_LAW]]) { snprintf(d->last, sizeof(d->last), "The judge throws out the suit against %s. The fee is lost.", T->tick); return; }
    dsr_cocash(T, -cents); T->book -= cents / T->shares + cents * dsr_lawwin[d->set[SET_LAW]] / dsr_lawfee[d->set[SET_LAW]] / T->shares; if (T->book < 1) T->book = 1;
    snprintf(d->last, sizeof(d->last), "%s file%s a nuisance suit. %s must spend as much to defend it.", p < 0 ? "You" : d->co[p].tick, p < 0 ? "" : "s", T->tick); }

/* ---- buy-backs */
/* LBO: any number of shares at 25% over the market, from its cash and then its bank's money */
static long long dsr_lbopay(const DsrCo *c, long long q) { return q * c->price * 125 / 100; }
static const char *dsr_lbo2why(const Dsr *d, int i, long long q) {
    const DsrCo *c = &d->co[i]; long long pub = dsr_public(c), have = c->cash + (c->lby >= 0 ? dsr_coroom(d, c) : 0);
    if (c->kind && (c->fair ? dsr_credit(c) < 100 : c->price < c->book)) return "A bank or insurer needs an A rating to buy back stock.";
    if (dsr_weak(c)) return "A company this weak cannot buy back its stock.";
    if (pub <= 0 || c->shares <= 1) return "The public holds no shares of it.";
    if (q > pub) return "The public has fewer shares than that.";
    if (q >= c->shares || dsr_lbopay(c, q) > have || dsr_lbopay(c, q) * 2 > c->book * c->shares) return "The company cannot afford that.";
    return 0; }
static void dsr_lbo2(Dsr *d, int i, long long q) {
    DsrCo *c = &d->co[i]; long long pay = dsr_lbopay(c, q), loan = pay > c->cash ? pay - c->cash : 0; if (loan) { c->lent += loan; d->co[c->lby].loan[0] += loan; }
    dsr_cocash(c, loan - pay); c->book = (c->book * c->shares - pay) / (c->shares - q); if (c->book < 1) c->book = 1; c->shares -= q;
    snprintf(d->last, sizeof(d->last), "%s buys back %lld of its shares for %lld.%02lld.", c->tick, q, pay / 100, pay % 100); }
/* greenmail from any holder you do not control: a computer player (code 0, 1) or a company (2 and up) */
static long long dsr_greenhas(const Dsr *d, int a, int h) { return h < 0 ? 0 : h < DSR_BOTS ? d->co[a].bot[h] : h - DSR_BOTS < d->n && h - DSR_BOTS != a && !dsr_control(d, &d->co[h - DSR_BOTS]) ? d->co[h - DSR_BOTS].own[a] : 0; }
static const char *dsr_greenname(const Dsr *d, int h) { static char t[32][12]; static int k; if (h >= DSR_BOTS) return d->co[h - DSR_BOTS].tick; k = (k + 1) % 32; snprintf(t[k], sizeof t[k], "%.11s", dsr_slotname(d, h)); return t[k]; }
static const char *dsr_green2why(const Dsr *d, int a, int h, int pct) {
    const DsrCo *A = &d->co[a]; long long has = dsr_greenhas(d, a, h), q = has * pct / 100;
    if (has <= 0) return "It holds none of that stock.";
    if (h >= DSR_NPC && h < DSR_BOTS) { static char t[96]; snprintf(t, sizeof t, "%s, a (human) player, cannot be forced to sell stock.", dsr_slotname(d, h)); return t; }      /* the reference */
    if (A->kind && (A->fair ? dsr_credit(A) < 100 : A->price < A->book)) return "A bank or insurer needs an A rating to buy back stock.";
    if (dsr_weak(A)) return "A company this weak cannot buy back its stock.";
    if (pct && q < 1) return "That is less than one share.";
    if (pct && (q >= A->shares || dsr_lbopay(A, q) > A->cash)) return "The company cannot afford that.";
    return 0; }
static void dsr_green2(Dsr *d, int a, int h, int pct) {
    DsrCo *A = &d->co[a]; long long q = dsr_greenhas(d, a, h) * pct / 100, pay = dsr_lbopay(A, q), mkt = q * A->price;
    A->book = (A->book * A->shares - pay) / (A->shares - q); if (A->book < 1) A->book = 1; A->shares -= q; dsr_cocash(A, -pay);
    if (h < DSR_BOTS) { A->bot[h] -= q; d->bcash[h] += pay; } else { DsrCo *H = &d->co[h - DSR_BOTS]; dsr_ocut(d, h - DSR_BOTS, a, q); H->own[a] -= q; A->corp -= q; dsr_cocash(H, pay); H->book += (pay - mkt) / H->shares; }
    snprintf(d->last, sizeof(d->last), "%s buys back %lld of its shares from %s for %lld.%02lld.", A->tick, q, dsr_greenname(d, h), pay / 100, pay % 100); }

/* ---- managers. Letting them go costs half a percent of net worth in severance (OURS); two quarters later the new ones prove better or worse */
static long long dsr_severance(const DsrCo *c) { return c->book * c->shares / 200; }

/* the quarter's room for adding to the reserve: a tenth of the quarter's earnings, less what was added in it already; cents a share */
static long long dsr_reservestep(const Dsr *d, const DsrCo *c) { long long q = c->book * d->grow * 3 / 1000; return q / 10 > 0 ? q / 10 : 1; }
static long long dsr_reserveroom(const Dsr *d, int i) { long long r = dsr_reservestep(d, &d->co[i]) - (d->rsv_q[i] == d->month / 3 + 1 ? d->rsv_sum[i] : 0); return r > 0 ? r : 0; }

static void dsr_corpreset(Dsr *d) {
    at_reset(d); d->n_cb = 0; memset(d->cb, 0, sizeof d->cb); memset(d->cbb, 0, sizeof d->cbb); memset(d->cbm, 0, sizeof d->cbm); memset(d->cg, 0, sizeof d->cg); memset(d->cgb, 0, sizeof d->cgb); memset(d->cgr, 0, sizeof d->cgr);
    d->karma = d->rum_pend = 0; memset(d->bco, 0, sizeof d->bco); memset(d->bco_at, 0, sizeof d->bco_at); memset(d->bkarma, 0, sizeof d->bkarma); memset(d->bond_new, 0, sizeof d->bond_new); memset(d->bond_due, 0, sizeof d->bond_due); memset(d->suit_till, 0, sizeof d->suit_till); memset(d->rsv_q, 0, sizeof d->rsv_q); memset(d->rsv_sum, 0, sizeof d->rsv_sum); memset(d->fire_due, 0, sizeof d->fire_due); memset(d->bond_at, 0, sizeof d->bond_at); memset(d->bond_spr, 0, sizeof d->bond_spr);
    for (int i = 0; i < DSR_MAX; i++) d->xdiv_at[i] = d->rs_at[i] = d->fire_at[i] = -100, d->s80[i] = -1; }
/* once a month, after everybody has earned. Nothing here touches a game that has none of the rows above */
static void dsr_corpmonth(Dsr *d) {
    dsr_ctmonth(d); dsr_cbmonth(d); at_month(d);
    char msg[128];
    dirt_month(d);
    for (int i = 0; i < d->n; i++) { DsrCo *c = &d->co[i];
        if (!c->shares || c->corp * 5 < c->shares * 4) d->s80[i] = -1; else if (d->s80[i] < 0) d->s80[i] = d->month;
        if (!d->fire_due[i] || d->month < d->fire_due[i]) continue;
        d->fire_due[i] = 0; if (!c->shares) continue;
        int good = dsr_mix((unsigned long long)d->seed * 977ULL + (unsigned long long)d->month * 53ULL + (unsigned long long)i) % 100 < 55; c->eff += good ? 120 : -60;      /* OURS: a point of growth a year up, half a point down */
        if (c->held || d->hum > 1 || dsr_control(d, c)) { snprintf(msg, sizeof msg, good ? "The new managers of %s are doing well." : "The new managers of %s are a disappointment.", c->tick); dsr_say(d, msg); } } }

/* rows above that trade or reshape a halted stock */
static int dsr_corphalt(const Dsr *d, const char *row) {
    static const char *const nm[] = {"XDIVT", "LIQ2", "TFLIQ2", "SPIN2", "OFFER2", "LBO2", "GREEN2", "DIVM"}; const char *t = d->co[d->bid_co - 1].tick; char v[12] = "", x[12] = "", y[12] = "";
    if (sscanf(row, "%11[A-Z0-9]|%11[^|\r\n]|%11[^|\r\n]", v, x, y) < 2) return 0;
    for (unsigned k = 0; k < sizeof nm / sizeof *nm; k++) if (!strcmp(v, nm[k])) return !strcmp(x, t) || !strcmp(y, t);
    return 0; }
/* rows above that use one transaction */
static int dsr_corpcost(const Dsr *d, const char *ln) {
    static const char *const nm[] = {"XDIVT|", "LIQ2|", "TFLIQ2|", "SPIN2|", "START2|", "CONTR2|", "OFFER2|", "ISSUE2|", "RETIRE2|", "LOAN2|", "NLCALL|", "NLBUY|", "NLFALL|", "ASSETB|", "FIRE2|", "LBO2|", "GREEN2|", "SUE2|", "DIVM|", "PCALL|", "PFRZ|"};
    if (d->rules >= 3 && !strncmp(ln, "CASSET|", 7)) return 1;      /* buying assets always cost one, selling them was forgotten */
    for (unsigned k = 0; k < sizeof nm / sizeof *nm; k++) if (!strncmp(ln, nm[k], strlen(nm[k]))) return 1;
    return 0; }
/* one ledger row; 1 = it was one of these. Two old rows are only counted here and still do what they did */
static int dsr_corprow(Dsr *d, const char *ln) {
    char a[12] = "", b[12] = "", w; long long v = 0, x = 0, y = 0; int k = 0, i, j;
    if (sscanf(ln, "RUMOR|%11s", a) == 1) { if (d->rules >= 11) { dirt_rumor(d, dsr_find(d, a)); return 1; } if (dsr_find(d, a) >= 0 && d->rum_at != d->month + 1) d->karma++; return 0; }
    if (sscanf(ln, "RESTRUCT|%11[^|]|%lld", a, &v) == 2) { i = dsr_find(d, a); if (i >= 0 && dsr_control(d, &d->co[i])) d->rs_at[i] = d->month; return 0; }
    if (sscanf(ln, "RESERVE|%11[^|]|%lld", a, &v) == 2) { i = dsr_find(d, a); if (i >= 0 && dsr_control(d, &d->co[i])) { if (d->rsv_q[i] != d->month / 3 + 1) { d->rsv_q[i] = d->month / 3 + 1; d->rsv_sum[i] = 0; } d->rsv_sum[i] += v; } return 0; }
    if (!strncmp(ln, "HOLDCO|", 7)) { snprintf(d->nw_ind, sizeof d->nw_ind, "%s", DSR_HOLDCO); d->nw_kind = 0; d->nw_cap = 0; snprintf(d->report, sizeof d->report, "newcap"); return 1; }
    if (sscanf(ln, "NCAP2|%lld", &v) == 1) { if (d->nw_ind[0] && v >= dsr_startleast(d) && v <= dsr_whocash(d, dsr_payer(d))) { d->nw_cap = v; snprintf(d->report, sizeof d->report, "newname"); } return 1; }
    if (!strncmp(ln, "RESIGN|", 7)) { for (i = 0; i < d->n; i++) if (d->co[i].ceo) { d->co[i].ceo = 0; snprintf(d->last, sizeof d->last, "You resign as chief executive of %s.", d->co[i].tick); } return 1; }
    { char ind[20], sym[12], nm[48]; if (sscanf(ln, "START2|%11[^|]|%lld|%d|%19[^|]|%11[^|]|%47[^|\r\n]", a, &v, &k, ind, sym, nm) == 6) {
        int p = dsr_whois(d, a); if (v <= 0 || d->n >= DSR_MAX || d->month < d->st3 + 24 || v > dsr_whocash(d, p) || (p >= 0 && !dsr_control(d, &d->co[p]))) return 1; dsr_start2(d, p, v, k, ind, sym, nm); return 1; } }
    if (sscanf(ln, "CONTR2|%11[^|]|%11[^|]|%c|%lld", a, b, &w, &v) == 4) { i = dsr_whois(d, a); j = dsr_find(d, b); if (j < 0 || v <= 0 || !dsr_wholly(d, i, j) || (w == 'C' && v > dsr_whocash(d, i)) || ((w == 'L' || w == 'S') && (i >= 0 || v > d->ah[w == 'L' ? 5 : 6])) || (w == 'A' && (i < 0 || v > dsr_opassets(d, i)))) return 1; dsr_contr2(d, i, j, w, v); return 1; }
    if (sscanf(ln, "SUE2|%11[^|]|%11[^|]|%lld", a, b, &v) == 3) { i = dsr_whois(d, a); j = dsr_find(d, b); if (j < 0 || v <= 0 || i == j || !d->co[j].shares || v > dsr_whocash(d, i)) return 1; dsr_sue2(d, i, j, v); return 1; }
    if (sscanf(ln, "DIVM|%11[^|]|%11[^|]|%lld|%c", a, b, &v, &w) == 4) { i = dsr_find(d, a); j = dsr_find(d, b); if (i >= 0 && j >= 0 && i != j && v >= 5 && v <= 100 && dsr_control(d, &d->co[i])) dsr_divm(d, i, j, (int)v, w == '1'); return 1; }
    if (sscanf(ln, "OPTSET|%11[^|\r\n]", a) == 1) { i = dsr_find(d, a); if (i >= 0 && d->co[i].shares && d->co[i].corp >= d->co[i].shares) dsr_optsettle(d, i, d->co[i].price); return 1; }
    if (sscanf(ln, "NLBUY|%11[^|]|%11[^|\r\n]", a, b) == 2 || sscanf(ln, "NLCALL|%11[^|]|%11[^|]|%d", a, b, &k) == 3 || sscanf(ln, "NLFALL|%11[^|]|%11[^|\r\n]", a, b) == 2) {
        i = dsr_find(d, a); if (i < 0 || d->co[i].kind != 1 || !dsr_control(d, &d->co[i])) return 1;
        DsrCo *m = &d->co[i];
        if (ln[2] == 'F') { int n = 0; for (j = 0; j < d->n; j++) if (d->co[j].lby == i && d->co[j].shares && !dsr_control(d, &d->co[j])) { d->co[j].frozen = b[0] == '1'; n++; }
            for (int p = 0; p < d->hum; p++) if (dsr_borrows(d, i, p) && dsr_isiced(d, i, p) != (b[0] == '1')) { char msg[128]; d->seats[p].iced = b[0] == '1' ? i + 1 : 0; n++; snprintf(msg, sizeof msg, b[0] == '1' ? "%s, run by %s, lends you no more. Change banks to borrow." : "%s, run by %s, lends to you again.", m->tick, dsr_pname(d, d->seat)); dsr_tell(d, p, msg, 1); }
            snprintf(d->last, sizeof d->last, "%s %s lending to %d competing companies.", m->tick, b[0] == '1' ? "freezes" : "resumes", n); return 1; }
        j = dsr_find(d, b); if (j < 0 || d->co[j].kind || !d->co[j].shares) return 1;
        DsrCo *q = &d->co[j];
        if (ln[2] == 'B') { long long amt = dsr_offered(q), over = amt * (dsr_loanpct(q) - 100) / 100; if (q->lby == i || amt <= 0 || amt > dsr_loancap(m, 0)) return 1;
            if (q->lby >= 0) d->co[q->lby].loan[0] -= q->lent; q->lby = i; q->lent = amt; q->frozen = 0; m->loan[0] += amt; if (over > 0) m->book -= over / m->shares; if (m->book < 1) m->book = 1;      /* a discount is kept back against default, not booked as a gain (OURS) */
            snprintf(d->last, sizeof d->last, "%s buys the loan to %s.", a, b); return 1; }
        if (k < 1 || k > 50 || dsr_callwhy(d, i, j)) return 1;
        long long amt = q->lent * k / 100; int all = amt <= q->cash; if (!all) amt = q->cash; dsr_repayloan(d, j, amt); dsr_cocash(q, -amt);
        snprintf(d->last, sizeof d->last, all ? "%s calls in %lld.%02lld of its loan to %s." : "%s gets back %lld.%02lld from %s, all the cash it had.", a, amt / 100, amt % 100, b); return 1; }
    if (sscanf(ln, "COLEND|%11[^|]|%11[^|\r\n]", a, b) == 2) { i = dsr_find(d, a); j = dsr_find(d, b); if (i < 0 || j < 0 || d->co[i].lby < 0 || d->co[j].kind != 1 || !d->co[j].shares || !dsr_control(d, &d->co[i])) return 1; DsrCo *c = &d->co[i]; d->co[c->lby].loan[0] -= c->lent; d->co[j].loan[0] += c->lent; c->lby = j; c->frozen = 0; snprintf(d->last, sizeof d->last, "%s now banks with %s.", a, b); return 1; }
    if (sscanf(ln, "GREEN2|%11[^|]|%11[^|]|%d", a, b, &k) == 3) { int bot = 0; i = dsr_find(d, a); if (sscanf(b, "bot-%d", &bot) == 1) j = bot - 1; else j = dsr_find(d, b) >= 0 ? dsr_find(d, b) + DSR_BOTS : -1; if (i < 0 || k < 1 || k > 100 || !dsr_control(d, &d->co[i]) || dsr_green2why(d, i, j, k)) return 1; dsr_green2(d, i, j, k); return 1; }
    /* the rest: TICK first, and it must be yours */
    char nm[12] = ""; if (sscanf(ln, "%11[A-Z0-9]|%11[^|\r\n]", nm, a) != 2) return 0;
    static const char *const mine[] = {"XDIVT", "LIQ2", "TFLIQ2", "SPIN2", "OFFER2", "ISSUE2", "RETIRE2", "LOAN2", "ASSETB", "FIRE2", "LBO2"}; int m = 0; while (m < 11 && strcmp(nm, mine[m])) m++; if (m == 11) return 0;
    i = dsr_find(d, a); if (i < 0 || !d->co[i].shares || !dsr_control(d, &d->co[i])) return 1;
    DsrCo *c = &d->co[i]; const char *rest = strchr(ln, '|') + 1; rest = strchr(rest, '|'); rest = rest ? rest + 1 : "";
    switch (m) {
    case 0: if (sscanf(rest, "%lld", &v) == 1 && v > 0 && v <= c->cash) dsr_xdivpay(d, i, v); break;
    case 1: dsr_liq2(d, i); break;
    case 2: j = dsr_parent(d, i); if (j >= 0) { dsr_taxfree2(d, j, i); snprintf(d->last, sizeof d->last, "%s is folded into %s, tax free.", a, d->co[j].tick); } break;
    case 3: if (sscanf(rest, "%11[^|]|%d", b, &k) == 2 && (j = dsr_find(d, b)) >= 0 && k >= 1 && k <= 100 && c->own[j] * k / 100 > 0) dsr_spin2(d, i, j, k); break;
    case 4: if (sscanf(rest, "%11[^|]|%lld", b, &v) == 2 && v > 0) { int out = !strcmp(b, "out"); j = out || !strcmp(b, "pub") ? -2 : dsr_whois(d, b); if (j == i || (j >= -1 && dsr_whocash(d, j) < v)) break; dsr_offer2(d, i, j, out, v); } break;
    case 5: if (sscanf(rest, "%lld|%lld|%lld", &v, &x, &y) == 3 && v > 0 && x > 0 && y >= 0 && !c->bonds) dsr_issue2(d, i, v, x, y); break;
    case 6: if (sscanf(rest, "%c|%d", &w, &k) == 2 && k >= 1 && k <= 100 && !dsr_retwhy(d, i, w == 'C', k)) dsr_retire2(d, i, w == 'C', k); break;
    case 7: if (sscanf(rest, "%d|%lld", &k, &v) == 2 && c->kind && k >= 1 && k <= 3 && (c->kind == 1 || k == 3) && v && v <= dsr_loancap(c, k) && -v <= c->loan[k]) { c->loan[k] += v; snprintf(d->last, sizeof d->last, "%s %s %lld.%02lld of loans.", a, v > 0 ? "buys" : "sells", llabs(v) / 100, llabs(v) % 100); } break;
    case 8: if (sscanf(rest, "%11[^|]|%lld", b, &v) == 2 && (j = dsr_find(d, b)) >= 0 && v > 0 && !dsr_sellwhy(d, i, j) && v <= dsr_assetmax(d, j) && v * 95 / 100 <= c->cash) dsr_assetb(d, i, j, v); break;
    case 9: v = dsr_severance(c); if (v > c->cash) break; dsr_cocash(c, -v); c->book -= v / c->shares; if (c->book < 1) c->book = 1; d->fire_at[i] = d->month; d->fire_due[i] = d->month + 6; snprintf(d->last, sizeof d->last, "%s lets its managers go. Severance: %lld.%02lld.", a, v / 100, v % 100); break;
    case 10: if (sscanf(rest, "%lld", &v) == 1 && v > 0 && !dsr_lbo2why(d, i, v)) dsr_lbo2(d, i, v); break;
    }
    return 1; }
