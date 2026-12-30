/* dsr_player_legal.h - what a robot sees and what it may do (2026-12-29). Only what a person can read on the desk goes in: prices, charts, ratings, its own books.
 * Numbers are percents unless said. The words before the first ; are the chain and its arguments, players.pdl.
 *   under  price below book        good  analyst, +2 strong buy to -2        roe   return on equity       mom  price against a year ago
 *   over, bad, run  = under, good and mom with the sign a seller needs        fresh 1 = bought this very month
 *   gain   against what was paid   low   price below its own average         long  held more than a year (the lower tax)
 *   spare  cash against net worth  lever debt against net worth              rate  what the loan costs, the prime rate in tenths
 *   ctl    1 = this buy gives control, this sale loses it                    need  1 = no cash and a loan to feed */
static long long lg_pc(long long a, long long b) { if (b <= 0) return 0; __int128 v = (__int128)a * 100 / b; return v > 300 ? 300 : v < -300 ? -300 : (long long)v; }
static long long lg_mom(const DsrCo *c) { if (c->nh < 4) return 0; int k = c->nh > 12 ? c->nh - 13 : 0; return lg_pc(c->price - c->hp[k], c->hp[k]); }
/* price of a good, or a bond's yield, against its average on the desk's chart */
static long long lg_low(const Dsr *d, int k) {
    int row = k < 5 ? 6 + k : k == 5 ? 3 : 4, n = d->ne; if (n < 6) return 0; long long s = 0; for (int i = 0; i < n; i++) s += d->eh[row][i]; s /= n; if (s <= 0) return 0;
    return k < 5 ? lg_pc(s - d->ap[k], s) : lg_pc(d->eh[row][n - 1] - s, s); }
static int lg_good(const Dsr *d, const DsrCo *c) { int a = dsr_analyst(d, c); return a ? 3 - a : 0; }
static long long lg_roe(const DsrCo *c) { long long r = 0; return dsr_roe(c, &r) ? (r > 1000 ? 100 : r / 10) : 0; }
#define FACTS "under=%lld ; good=%d ; roe=%lld ; mom=%lld"
#define FACT(c) lg_pc((c)->book - (c)->price, (c)->book), lg_good(d, c), lg_roe(c), lg_mom(c)
/* the same facts for whoever thinks of selling, with the other sign: over = price above book, bad = the analyst says sell */
#define SFACTS "over=%lld ; bad=%d ; rise=%lld"
#define SFACT(c) lg_pc((c)->price - (c)->book, (c)->book), -lg_good(d, c), lg_mom(c)
static int dsr_legal_moves(const Dsr *d) {
    int from = pl_nacts; long long w = dsr_worth(d) > 0 ? dsr_worth(d) : 1, spare = lg_pc(d->cash, w), lever = lg_pc(d->debt, w), rate = d->rate / 10, room = dsr_room(d);
    int best[14], nb = 0, need = d->debt > 0 && spare < 3, held = 0, mine = 0;
    pl_act("pass ; pass=1");
    /* the twelve stocks a careful reader of the lists would look at: cheapest against book, good ones first */
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (c->held) held++; if (dsr_control(d, c)) mine++;
        if (!c->shares || c->kind == 3 || dsr_halted(d, i) || dsr_public(c) <= 0) continue;
        long long v = lg_pc(c->book - c->price, c->book) + 12 * lg_good(d, c); int k = nb < 12 ? nb++ : 12; for (; k > 0; k--) { const DsrCo *o = &d->co[best[k - 1]]; if (lg_pc(o->book - o->price, o->book) + 12 * lg_good(d, o) >= v) break; if (k < 12) best[k] = best[k - 1]; } if (k < 12) best[k] = i; }
    int nst = dsr_nstocks(d, -1), optroom = 0; for (int x = 0; x < DSR_NOPT; x++) if (!d->opt[x].on) optroom++;
    for (int k = 0; k < nb; k++) { int i = best[k]; const DsrCo *c = &d->co[i]; if (c->shorted || (!c->held && nst >= DSR_MAXSTOCKS)) continue;
        static const int part[] = {10, 40}; long long was = 0;
        for (int p = 0; p < 2; p++) { long long q = d->cash * part[p] / 100 / (c->price + 1), most = dsr_public(c); if (q > most) q = most; if (q < 1 || q == was || q > 900000000) continue; was = q;
            while (q > 1 && dsr_cost(d, q, tr_buypx(d, i, q)) > d->cash) q -= q / 8 + 1;
            if (q < 1 || dsr_cost(d, q, tr_buypx(d, i, q)) > d->cash) continue;
            int ctl = !dsr_control(d, c) && (c->held + q) * 5 >= c->shares; pl_act("%s %s %lld ; buy=1 ; " FACTS " ; spare=%lld ; lever=%lld ; ctl=%d ; big=%d ; owned=%lld", dsr_control(d, c) ? "buymore" : "buy", c->tick, q, FACT(c), spare, lever, ctl, p, lg_pc(c->held * c->price, w)); }
        /* enough for control in one go, where the cash is there */
        long long q = c->shares / 4 + 1 - c->held; if (q > 0 && c->held * 5 < c->shares && q <= dsr_public(c) && q < 900000000 && dsr_cost(d, q, tr_buypx(d, i, q)) <= d->cash) pl_act("takeover %s %lld ; take=1 ; " FACTS " ; spare=%lld ; lever=%lld ; owned=%lld", c->tick, q, FACT(c), spare, lever, lg_pc(c->held * c->price, w));
        if (optroom && d->cash > w / 20 && c->price >= 1000 && dsr_public(c) > 0) pl_act("call %s 12 %lld ; opt=1 ; " FACTS " ; spare=%lld", c->tick, c->price, FACT(c), spare); }
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (!c->shares || dsr_halted(d, i)) continue; int ctl = dsr_control(d, c);
        if (c->held > 0) { if (dsr_public(c) > 0 || c->born < 0) { long long gain = lg_pc(c->price * c->held - c->paid, c->paid); int lng = d->month - c->since > 12;
                pl_act("%s %s %lld ; sell=1 ; gain=%lld ; " SFACTS " ; long=%d ; ctl=%d ; need=%d ; owned=%lld ; fresh=%d", ctl ? "sellown" : "sell", c->tick, c->held, gain, SFACT(c), lng, ctl, need, lg_pc(c->held * c->price, w), d->month <= c->since);
                if (c->held > 3) pl_act("%s %s %lld ; trim=1 ; gain=%lld ; " SFACTS " ; long=%d ; ctl=%d ; need=%d ; owned=%lld ; fresh=%d", ctl ? "sellown" : "sell", c->tick, c->held / 3, gain, SFACT(c), lng, ctl, need, lg_pc(c->held * c->price, w), d->month <= c->since); } }
        if (c->shorted) { long long gain = lg_pc(c->sbasis - c->shorted * c->price, c->sbasis); pl_act("cover %s %lld ; cover=1 ; gain=%lld ; " FACTS, c->tick, c->shorted, gain, FACT(c)); }
        if (!ctl) continue;
        long long co = c->book * c->shares, cc = lg_pc(c->cash, co);
        if (!c->ceo && !dsr_dead(c)) { int j = 0; while (j < d->n && !d->co[j].ceo) j++; if (j == d->n) pl_act("elect %s ; lead=1 ; " FACTS, c->tick, FACT(c)); }
        if (!c->kind && c->prod != 5) pl_act("spend %s 5 ; run=1 ; now=%d ; roe=%lld ; cocash=%lld", c->tick, c->prod, lg_roe(c), cc);
        if (!c->kind && c->growth != 20) pl_act("grow %s 20 ; expand=1 ; now=%d ; roe=%lld ; cocash=%lld", c->tick, c->growth, lg_roe(c), cc);
        if (!dsr_xdivwhy(d, i) && dsr_xdivmax(c) / 2 >= c->shares) pl_act("milk %s 50 ; milk=1 ; cocash=%lld ; own=%lld ; lever=%lld", c->tick, cc, lg_pc(c->held, c->shares), lever);
        if (!dsr_offwhy(d, i, 1) && corp_offmost(d, 1) >= 0) pl_act("float %s 50 ; float=1 ; " FACTS " ; own=%lld", c->tick, FACT(c), lg_pc(c->held, c->shares));
        if (!dsr_bondwhy(d, i)) pl_act("bonds %s 50 ; debt=1 ; rate=%lld ; roe=%lld ; cocash=%lld", c->tick, rate, lg_roe(c), cc);
        if (!dsr_lbo2why(d, i, 0) && corp_lbomost(d, i) > 1) pl_act("buyback %s 25 ; back=1 ; " FACTS " ; cocash=%lld ; own=%lld", c->tick, FACT(c), cc, lg_pc(c->held, c->shares));
        if (!c->kind) for (int k = 0; k < nb && k < 5; k++) { int b = best[k]; if (b == i || (!c->own[b] && dsr_nstocks(d, i) >= DSR_MAXSTOCKS)) continue; const DsrCo *o = &d->co[b]; long long most = tr_comost(d, i, b), q = most / 3; if (q > 0 && q < 900000000) pl_act("cobuy %s %s %lld ; cobuy=1 ; " FACTS " ; cocash=%lld", c->tick, o->tick, q, FACT(o), cc); }
        if (!c->kind) for (int k = 0; k < nb && k < 5; k++) { int b = best[k]; if (b != i && !dsr_mergewhy(d, i, b, 30)) pl_act("merge %s %s ; merge=1 ; " FACTS " ; own=%lld", c->tick, d->co[b].tick, FACT(&d->co[b]), lg_pc(c->held, c->shares)); }
        for (int b = 0; b < d->n; b++) if (c->own[b] > 0 && d->co[b].shares && dsr_public(&d->co[b]) > 0 && !dsr_halted(d, b)) { const DsrCo *o = &d->co[b]; pl_act("cosell %s %s %lld ; cosell=1 ; " SFACTS " ; ctl=%d", c->tick, o->tick, c->own[b], SFACT(o), dsr_control(d, o)); } }
    /* the dearest stock, to sell short */
    { int hi = -1; for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; if (!c->shares || c->kind == 3 || c->held || c->price < 500 || dsr_halted(d, i) || dsr_control(d, c)) continue; if (tr_shortmost(d, c) < 2) continue; if (hi < 0 || c->price * d->co[hi].book > d->co[hi].price * c->book) hi = i; }
      if (hi >= 0) { const DsrCo *c = &d->co[hi]; long long q = w / 10 / c->price, m = tr_shortmost(d, c); if (q > m) q = m; if (q > 0) pl_act("short %s %lld ; short=1 ; " SFACTS " ; lever=%lld", c->tick, q, SFACT(c), lever); } }
    for (int x = 0; x < DSR_NOPT; x++) if (d->opt[x].on && d->opt[x].qty > 0) { long long v = dsr_optval(d, x); int left = (int)(d->opt[x].exp - d->month); if (v > 0) pl_act("optsell %d %lld %s ; optsell=1 ; gain=%lld ; last=%d", x, d->opt[x].qty, d->co[d->opt[x].co].tick, lg_pc(v - d->opt[x].cost, d->opt[x].cost), left <= 1); }
    for (int k = 0; k < DSR_NA; k++) { long long px = d->ap[k], lot = dsr_kind[k].lot, low = lg_low(d, k), q = d->cash / 4 / (px + px / 50 + 1); q -= q % lot; const char *bond = k >= 5 ? "bond" : "good";
        if (q >= lot && q < 900000000) pl_act("%s %d %lld ; %s=1 ; low=%lld ; spare=%lld ; lever=%lld ; rate=%lld ; owned=%lld", k >= 5 ? "bondbuy" : "goodbuy", k, q, bond, low, spare, lever, rate, lg_pc(d->ah[k] * px, w));
        if (d->ah[k] > 0) pl_act("goodsell %d %lld ; goodsell=1 ; gain=%lld ; high=%lld ; long=%d ; need=%d ; fresh=%d", k, d->ah[k], lg_pc(d->ah[k] * px - d->gcost[k], d->gcost[k]), -low, d->month - d->gsince[k] > 12, need, d->month <= d->gsince[k]); }
    for (int k = 0; k < DSR_NFUT; k++) { long long low = lg_low(d, k), pos = tr_pos(d, k, 1), f, e; int n = 3;
        if (!pos && strcmp(tr_rating(d), "BB") && d->cash > w / 5 && tr_fill(d, k, 1, 1, n, &f, &e) >= n) { pl_act("future %d l %d ; fut=1 ; low=%lld ; spare=%lld ; lever=%lld", k, n, low, spare, lever); pl_act("future %d s %d ; futs=1 ; high=%lld ; spare=%lld ; lever=%lld", k, n, -low, spare, lever); }
        if (pos) pl_act("future %d %s %lld ; futend=1 ; turned=%lld", k, pos > 0 ? "x" : "c", llabs(pos), pos > 0 ? -low : low); }
    if (room > 10000 && d->rate > 0) { pl_act("borrow %lld ; borrow=1 ; lever=%lld ; rate=%lld ; spare=%lld ; under=%lld", room / 400, lever, rate, spare, nb ? lg_pc(d->co[best[0]].book - d->co[best[0]].price, d->co[best[0]].book) : 0); }
    if (d->debt > 0 && d->cash > 10000) { long long r = d->debt < d->cash ? d->debt : d->cash; pl_act("repay %lld ; repay=1 ; lever=%lld ; rate=%lld ; spare=%lld", r / 100 + 1 > d->cash / 100 ? d->cash / 100 : r / 100 + 1, lever, rate, spare); }
    if (!corp_startwhy(d) && d->n > 2 && nst < DSR_MAXSTOCKS) { long long least = 2 * d->step, a = d->cash / 3; if (a > dsr_whocash(d, dsr_payer(d))) a = dsr_whocash(d, dsr_payer(d)); if (a >= least && a / 100 < 9000000000000LL) { const char *ind = d->co[nb ? best[0] : 0].ind; if (!strchr(ind, ' ') && strlen(ind) < 19 && d->co[nb ? best[0] : 0].kind == 0) pl_act("startup %s %lld ; start=1 ; spare=%lld ; lever=%lld ; have=%d", ind, a / 100, spare, lever, mine); } }
    (void)held; return pl_nacts - from; }
