/* dsr_tmenus.h - the windows of dsr_trade.h: the question before a trade, short selling, the option steps, a company's own trades, swaps and prepaid tax
 * (2026-12-29). Included once by dsr_menus.h, whose mn_ helpers it uses; make_menu asks here first. */
static int tr_menu(const Dsr *d, const char **title) {
    static TrPlan p; static char tt[96]; const char *r = d->report; const DsrCo *c = &d->co[d->pick]; char v[48], w, t, u; int n, m, x, y, z; *title = tt;
    if (!strcmp(r, "okask")) {
        int ok = tr_plan(d, d->askv, &p); snprintf(tt, sizeof tt, "%s", ok && p.title[0] ? p.title : "PLEASE CONFIRM");
        if (!ok || p.why[0]) { mn_t("This can no longer be done."); mn_t("%s", ok ? p.why : "The order is not known."); mn_b("ask-no", "OK"); return 1; }
        for (int i = 0; i < p.n; i++) mn_t("%s", p.ln[i]);
        if (p.kind == 1) { mn_b("ask-off", "Turn Sweep Off, Borrow"); mn_b("ask-yes", "Borrow Anyway"); mn_b("ask-no", "Cancel"); }
        else { mn_b("ask-yes", p.kind == 2 ? "Accept the Offer" : "Yes"); mn_b("ask-no", p.kind == 2 ? "Reject the Offer" : "No"); }
        return 1; }
    if (!strcmp(r, "short")) {
        long long most = tr_shortmost(d, c); snprintf(tt, sizeof tt, "SELL STOCK SHORT: %s", c->tick); mn_t("%s (%s) at %s.", c->name, c->tick, money(c->price)); mn_t(" ");
        mn_t("You borrow shares, sell them now and must buy them back later."); mn_t("You gain if the price falls and lose if it rises."); mn_t(" ");
        mn_t("The most you can sell short now: %lld shares.", most); mn_t("You are short %lld shares now.", c->shorted); mn_t("All your shorts: %s. Net worth: %s.", money(dsr_shortval(d)), money(dsr_worth(d)));
        for (int k = 25; k <= 100; k *= 2) { snprintf(v, sizeof v, "ask-short-%d", k); mn_b(v, "%d%%: %lld shares", k, most * k / 100); } mn_type("tshort", "How many shares? Type a number: "); mn_b("report-cover", "Cover Short Position"); mn_b("report-off", "Close"); return 1; }
    if (!strcmp(r, "cover")) {
        snprintf(tt, sizeof tt, "COVER SHORT POSITION: %s", c->tick); mn_t("%s (%s) at %s.", c->name, c->tick, money(c->price)); mn_t(" "); if (!c->shorted) mn_t("You are not short this company."); else { mn_t("You are short %lld shares.", c->shorted); mn_t("Buying them all back costs %s.", money(c->shorted * c->price)); mn_t("How many do you want to buy back?");
            for (int k = 25; k <= 100; k *= 2) { snprintf(v, sizeof v, "ask-cover-%d", k); mn_b(v, "%d%%: %lld shares", k, c->shorted * k / 100); } mn_type("tcover", "How many shares? Type a number: "); }
        for (int i = 0, k = 0; i < d->n && k < 4; i++) if (d->co[i].shorted && i != d->pick) { mn_t("You are also short %lld %s.", d->co[i].shorted, d->co[i].tick); k++; }
        mn_b("report-short", "Sell Stock Short"); mn_b("report-off", "Close"); return 1; }
    /* options: obc12 is buy calls, 12 months: the strike comes next */
    if (sscanf(r, "o%c%c%d%c", &w, &t, &m, &u) == 3 && (w == 'b' || w == 's') && (t == 'c' || t == 'p')) {
        int put = t == 'p', buy = w == 'b'; static const int at[5] = {80, 90, 100, 110, 120}; snprintf(tt, sizeof tt, "%s %s ON %s: STRIKE PRICE", buy ? "BUY" : "SELL SHORT", put ? "PUTS" : "CALLS", c->tick);
        mn_t("%s at %s. Ends in the middle of %s.", c->tick, money(c->price), tr_when(d->month + m)); mn_t(" "); mn_t("Pick the strike price. The premium is for one share."); mn_t(put ? "A put gives the right to sell at the strike price." : "A call gives the right to buy at the strike price."); mn_t(" ");
        mn_t("This order: %lld shares. Change it with Amount.", tr_optq(d, d->pick, put, buy)); mn_t("The most in all is a tenth of the shares, %lld.", c->shares / 10); if (!buy) mn_t("Short options now %s. Limit %s.", money(dsr_shortopts(d)), money(2 * dsr_adjworth(d))); else mn_t("Cash %s, credit %s.", money(d->cash), money(dsr_room(d)));
        for (int k = 0; k < 5; k++) { long long st = c->price * at[k] / 100; snprintf(v, sizeof v, "ask-on-%c%c-%d-%lld", w, t, m, st); mn_b(v, "Strike %s: premium %s", money(st), money(tr_prem(c->price, st, put, m))); }
        mn_amount(d); mn_type("typed", "How many shares? Type a number: "); snprintf(v, sizeof v, "report-%c%s", w, put ? "put" : "call"); mn_b(v, "Another Month"); mn_b("report-off", "Close"); return 1; }
    /* olsc lists the calls you can sell, ole. those to exercise, olb. the short ones to buy back; oqs3 asks how much of option 3 */
    if (sscanf(r, "ol%c%c%c", &w, &t, &u) == 2 && strchr("seb", w) && (t == 'c' || t == 'p')) {
        int put = t == 'p', any = 0; snprintf(tt, sizeof tt, "%s: %s", w == 'e' ? put ? "EXERCISE A PUT OPTION" : "EXERCISE A CALL OPTION" : w == 'b' ? put ? "BUY BACK A SHORT PUT" : "BUY BACK A SHORT CALL" : put ? "SELL A PUT YOU OWN" : "SELL A CALL YOU OWN", c->tick);
        mn_t("%s at %s. Pick the position.", c->tick, money(c->price)); mn_t(" ");
        for (int i = 0; i < DSR_NOPT && nmn < 18; i++) if (d->opt[i].on && d->opt[i].co == d->pick && d->opt[i].put == put && (d->opt[i].qty < 0) == (w == 'b')) { any = 1; snprintf(v, sizeof v, "report-oq%c%d", w, i); mn_b(v, "%lld at %s, %s: %s", llabs(d->opt[i].qty), money(d->opt[i].strike), tr_when(d->opt[i].exp), money(w == 'e' ? dsr_intrinsic(d, i) * d->opt[i].qty : llabs(dsr_optval(d, i)))); }
        for (int i = 0; i < DSR_NESO && !put && w != 'b' && nmn < 21; i++) if (d->eso[i].on && d->eso[i].co == d->pick) { any = 1; snprintf(v, sizeof v, "report-or%c%d", w, i); mn_b(v, "Executive: %lld at %s", d->eso[i].qty, money(d->eso[i].strike)); }
        mn_t(any ? "Each line gives the shares, the strike price, the month it ends and %s." : "There are none on this company.", w == 'e' ? "what exercising it gains" : "what it is worth"); mn_t("List Options shows those on other companies."); mn_b("report-options", "List Options"); mn_b("report-off", "Close"); return 1; }
    if (sscanf(r, "or%c%d%c", &w, &n, &u) == 2 && strchr("se", w) && n >= 0 && n < DSR_NESO) {
        if (!d->eso[n].on) { *title = "EXECUTIVE OPTIONS"; mn_t("That option is no longer open."); mn_b("report-off", "OK"); return 1; }
        const DsrCo *o = &d->co[d->eso[n].co]; long long all = d->eso[n].qty; snprintf(tt, sizeof tt, "HOW MANY? %s EXECUTIVE OPTIONS", o->tick); mn_t("Your options on %lld shares of %s, strike %s.", all, o->tick, money(d->eso[n].strike)); mn_t("The stock is at %s.", money(o->price)); if (d->month < d->eso[n].vest) mn_t("They have not vested: a year after the grant."); mn_t(" ");
        mn_t(w == 'e' ? "Exercising buys new shares at the strike price." : "The company pays you what they are worth."); for (int k = 25; k <= 100; k *= 2) if (all * k / 100 > 0) { snprintf(v, sizeof v, "ask-esn-%c-%d-%lld", w, n, all * k / 100); mn_b(v, "%d%%: %lld shares", k, all * k / 100); }
        mn_type("tox", "How many shares? Type a number: "); mn_b("report-off", "Close"); return 1; }
    if (sscanf(r, "oq%c%d%c", &w, &n, &u) == 2 && strchr("seb", w) && n >= 0 && n < DSR_NOPT) {
        const DsrCo *o = &d->co[d->opt[n].co]; long long all = llabs(d->opt[n].qty); int put = d->opt[n].put; snprintf(tt, sizeof tt, "HOW MANY? %s %s", o->tick, put ? "PUTS" : "CALLS"); if (!d->opt[n].on) { mn_t("That option is no longer open."); mn_b("report-off", "OK"); return 1; }
        mn_t("%s on %lld shares of %s, strike %s.", put ? "Puts" : "Calls", all, o->tick, money(d->opt[n].strike)); mn_t("The stock is at %s. It ends in the middle of %s.", money(o->price), tr_when(d->opt[n].exp)); mn_t(" ");
        if (w == 'e') { mn_t(put ? "Exercising sells stock you own at the strike price." : "Exercising buys the stock at the strike price."); if (put) mn_t("You own %lld shares.", o->held); else mn_t("Cash %s, credit %s.", money(d->cash), money(dsr_room(d))); }
        for (int k = 25; k <= 100; k *= 2) if (all * k / 100 > 0) { snprintf(v, sizeof v, "ask-ox-%c-%d-%lld", w, n, all * k / 100); mn_b(v, "%d%%: %lld shares", k, all * k / 100); }
        mn_type("tox", "How many shares? Type a number: "); mn_b("report-off", "Close"); return 1; }
    /* a company you control buys and sells stock for itself */
    if (!strcmp(r, "cobuy") || !strcmp(r, "cosell")) {
        int buy = r[2] == 'b'; snprintf(tt, sizeof tt, "%s %s STOCK", c->tick, buy ? "BUYS" : "SELLS"); if (!dsr_control(d, c)) { mn_t("You do not control %s.", c->name); mn_b("report-off", "OK"); return 1; }
        mn_t("%s is the active entity, so it trades with its own cash.", c->name); mn_t("It has %s in cash.", money(c->cash)); mn_t(" ");
        if (buy) { mn_t("Type the stock symbol of the company %s is to buy.", c->tick); mn_type("csym", "Stock symbol: "); if (d->prev >= 0 && d->prev < d->n && d->prev != d->pick && d->co[d->prev].shares) { snprintf(v, sizeof v, "csym-%s", d->co[d->prev].tick); mn_b(v, "%s", d->co[d->prev].name); } mn_b("buy-self", "Buy %s for Yourself", c->tick); }
        else { int any = 0; for (int j = 0; j < d->n && nmn < 20; j++) if (c->own[j] && d->co[j].shares) { any = 1; snprintf(v, sizeof v, "csel-%s", d->co[j].tick); mn_b(v, "%s: %lld shares, %s", d->co[j].tick, c->own[j], money(c->own[j] * d->co[j].price)); } mn_t(any ? "Which stock should it sell?" : "It owns no stock."); mn_b("sell-self", "Sell Your Own Stock"); }
        mn_b("report-off", "Close"); return 1; }
    if (!strcmp(r, "cobuy2") || !strcmp(r, "cosell2")) {
        int buy = r[2] == 'b', b = d->tsym - 1; static const int pc[6] = {1, 5, 10, 25, 50, 0}; if (b < 0 || b >= d->n || !dsr_control(d, c)) { snprintf(tt, sizeof tt, "STOCK TRADE"); mn_t("Select a company you control first."); mn_b("report-off", "OK"); return 1; }
        const DsrCo *B = &d->co[b]; snprintf(tt, sizeof tt, "%s %s %s", c->tick, buy ? "BUYS" : "SELLS", B->tick); mn_t("%s (%s) at %s.", B->name, B->tick, money(B->price)); mn_t("%s holds %lld of its %lld shares.", c->tick, c->own[b], B->shares); mn_t("%s has %s in cash.", c->tick, money(c->cash)); mn_t(" ");
        if (buy) { mn_t("Its cash buys at most %lld shares.", tr_comost(d, d->pick, b)); mn_t("Over 5%%, with yours counted, is a public offer above the price.");
            for (int k = 0; k < 6; k++) { long long q = pc[k] ? B->shares * pc[k] / 100 : tr_comost(d, d->pick, b), left = dsr_public(B); if (q > left) q = left > 0 ? left : 0; snprintf(v, sizeof v, "ask-cob-%d", pc[k]); if (pc[k]) mn_b(v, "%d%%: %lld for %s", pc[k], q, money(dsr_cost(d, q, tr_buypx(d, b, q)))); else mn_b(v, "All its cash: %lld for %s", q, money(q ? dsr_cost(d, q, tr_buypx(d, b, q)) : 0)); }
            mn_type("tcobuy", "How many shares? Type a number: "); mn_b("report-cobuy", "Another Stock"); }
        else { for (int k = 25; k <= 100; k *= 2) { snprintf(v, sizeof v, "ask-cos-%d", k); mn_b(v, "%d%%: %lld shares", k, c->own[b] * k / 100); } mn_type("tcosell", "How many shares? Type a number: "); mn_b("report-cosell", "Another Stock"); }
        mn_b("report-off", "Close"); return 1; }
    /* the swap form: each button steps one choice (row SWFORM), which the game keeps */
    if (!strcmp(r, "swform")) { w = "pls"[d->swf[0]]; t = d->swf[1] ? 'p' : 'r'; x = (d->swf[2] + 2) % 9; y = 1 + d->swf[3]; z = 1 + d->swf[4];
        long long size = tr_swsize(d, c, x), rate = dsr_swrate(d, w); snprintf(tt, sizeof tt, "INTEREST RATE SWAP: %s", c->tick); if (!dsr_control(d, c)) mn_t("You need control of %s: 20%% and more than anyone.", c->name);
        mn_t("%s would %s a fixed rate and %s the %s.", c->tick, t == 'r' ? "receive" : "pay", t == 'r' ? "pay" : "receive", tr_swname(w)); mn_t("The rate now: %lld.%02lld%%.", rate / 100, rate % 100); mn_t("Amount: %s. Its net worth is %s.", money(size), money(c->book * c->shares)); mn_t("Starts %s, runs %d year%s.", tr_when(d->month + tr_swwait(d, y)), z, z == 1 ? "" : "s"); mn_t(" ");
        mn_t("The amount itself never changes hands, only the difference in interest."); mn_t("At most 100 times the company's net worth."); if (x == 8 && d->amt != 5) mn_t("Type the amount in the box first.");
        mn_b("swf-0", "Rate: %s", tr_swname(w)); mn_b("swf-1", "Fixed Rate: %s", t == 'r' ? "Receive" : "Pay"); if (x < 8) mn_b("swf-2", "Amount: %d%% of net worth", tr_swpct[x]); else mn_b("swf-2", "Amount: as typed");
        mn_b("swf-3", "Starts: %s", tr_when(d->month + tr_swwait(d, y))); mn_b("swf-4", "Length: %d year%s", z, z == 1 ? "" : "s"); snprintf(v, sizeof v, "ask-swn-%c-%c-%d-%d-%d", w, t, x, y, z); mn_b(v, "OFFER"); mn_type("swamt", "How many dollars? Type a number: "); mn_b("report-swaps", "Close"); return 1; }
    if (!strcmp(r, "ptax")) {
        long long cap = tr_taxcap(d); snprintf(tt, sizeof tt, "PREPAY INCOME TAX"); mn_t("Pay some of this year's income tax early."); mn_t("Already prepaid: %s.", money(d->prepaid)); mn_t(" "); mn_t("You can prepay up to %s now:", money(cap)); mn_t("a fifth of your net worth, or your cash and credit if that is less."); mn_t("Too much comes back at the end of the year."); mn_t(" "); mn_t("Cash %s.", money(d->cash));
        for (int k = 25; k <= 100; k *= 2) { snprintf(v, sizeof v, "ptax-%d", k); mn_b(v, "%d%%: %s", k, money(cap * k / 100)); } mn_type("tptax", "How many dollars to prepay? "); mn_b("report-misc", "Close"); return 1; }
    return 0; }
