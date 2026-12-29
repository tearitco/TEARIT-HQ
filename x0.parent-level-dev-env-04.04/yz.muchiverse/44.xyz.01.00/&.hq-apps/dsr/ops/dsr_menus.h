/* dsr_menus.h - small windows that are nothing but a list of buttons and at most one box to type in (2026-12-29): the commodity desk, the government bond
 * desk, the four option menus, the steps of starting a company, and the notices. Included once by dsr_manager.c. The manager publishes the
 * buttons (bt_<i>_l label, bt_<i>_a verb) and popup.xhtpm draws them, so a new menu of this kind needs no new markup. */
#define MN_MAX 24
static struct { char l[64], a[32]; } mn[MN_MAX]; static int nmn, mn_box; static char mn_bl[64], mn_ba[24], mt[14][128]; static int nmt;
static void mn_b(const char *act, const char *fmt, ...) { if (nmn >= MN_MAX) return; va_list a; va_start(a, fmt); vsnprintf(mn[nmn].l, sizeof mn[0].l, fmt, a); va_end(a); snprintf(mn[nmn++].a, sizeof mn[0].a, "%s", act); }
static void mn_t(const char *fmt, ...) { if (nmt >= 14) return; va_list a; va_start(a, fmt); vsnprintf(mt[nmt++], sizeof mt[0], fmt, a); va_end(a); }
static void mn_type(const char *act, const char *label) { mn_box = 1; snprintf(mn_ba, sizeof mn_ba, "%s", act); snprintf(mn_bl, sizeof mn_bl, "%s", label); }
static const char *amt_words(const Dsr *d) { static const char *const a[5] = {"1 lot", "10 lots", "a quarter", "half", "all"}; static char t[40]; if (d->amt == 5) snprintf(t, sizeof t, "typed %lld", d->typed); else snprintf(t, sizeof t, "%s", a[d->amt >= 0 && d->amt < 5 ? d->amt : 0]); return t; }
static void mn_amount(const Dsr *d) { mn_b("amount", "Amount: %s", amt_words(d)); mn_type("typed", "Type an amount ..."); }

/* 1 = this report is one of these menus; title, text and buttons are filled in */
static int make_menu(const Dsr *d, const char **title) {
    static char tt[96]; const char *r = d->report; const DsrCo *c = &d->co[d->pick]; int g = -1; char v[32]; nmn = nmt = mn_box = 0;
    if (!strcmp(r, "goods")) {
        *title = "COMMODITY TRADING DESK"; mn_t("Selected: None"); mn_t(" "); for (int k = 0; k < 5; k++) mn_t("%s: %s", dsr_kind[k].name, money(d->ap[k])); mn_t(" "); mn_t("Pick a commodity to buy or sell the goods themselves.");
        for (int k = 0; k < 5; k++) { snprintf(v, sizeof v, "report-good%d", k); mn_b(v, "%s", dsr_kind[k].name); }
        mn_b("report-physical", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (sscanf(r, "good%d", &g) == 1 && g >= 0 && g < 5) {
        snprintf(tt, sizeof tt, "COMMODITY TRADING DESK: %s", dsr_kind[g].name); *title = tt;
        mn_t("Selected: %s", dsr_kind[g].name); mn_t(" "); mn_t("Price now %s.", money(d->ap[g])); mn_t("One lot is %lld units, %s.", dsr_kind[g].lot, money(dsr_kind[g].lot * d->ap[g]));
        mn_t("You own %lld units, worth %s.", d->ah[g], money(d->ah[g] * d->ap[g])); mn_t("Cash %s.", money(d->cash)); mn_t(" "); mn_t("Goods themselves cannot be sold short. Futures can.");
        snprintf(v, sizeof v, "abuy-%d", g); mn_b(v, "Buy"); snprintf(v, sizeof v, "asell-%d", g); mn_b(v, "Sell"); mn_amount(d);
        mn_b("report-goods", "Re-Select"); snprintf(v, sizeof v, "report-fut%d", g); mn_b(v, "To Futures"); mn_b("report-physical", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "fut")) {
        *title = "FUTURES TRADING DESK"; mn_t("Selected: None"); mn_t(" "); for (int k = 0; k < DSR_NFUT; k++) mn_t("%s: %s", dsr_kind[k].name, money(d->ap[k])); mn_t("Stock Index: %s", money(dsr_econ(d, 0))); mn_t(" "); mn_t("Pick what to buy or sell futures contracts in.");
        for (int k = 0; k < DSR_NFUT; k++) { snprintf(v, sizeof v, "report-fut%d", k); mn_b(v, "%s", dsr_kind[k].name); } mn_b("report-indexf", "Stock Index");
        mn_b("report-futures", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (sscanf(r, "fut%d", &g) == 1 && g >= 0 && g < DSR_NFUT) {
        long long v1 = dsr_contract(g) * d->ap[g]; snprintf(tt, sizeof tt, "FUTURES TRADING DESK: %s", dsr_kind[g].name); *title = tt;
        mn_t("Selected: %s futures", dsr_kind[g].name); mn_t(" "); mn_t("Price now %s.", money(d->ap[g])); mn_t("One contract is %lld units, %s.", dsr_contract(g), money(v1)); mn_t("Margin 5%%: %s a contract. Fee 1%%.", money(v1 / 20)); mn_t(" ");
        mn_t("You hold: %s%lld contract%s.", d->fu[g] < 0 ? "short " : d->fu[g] > 0 ? "long " : "", llabs(d->fu[g]), llabs(d->fu[g]) == 1 ? "" : "s"); mn_t("Cash %s.", money(d->cash)); mn_t(" "); mn_t("Selling with none held opens a short position. Gains and losses are settled in cash each day.");
        snprintf(v, sizeof v, "fbuy-%d", g); mn_b(v, "Buy"); snprintf(v, sizeof v, "fsell-%d", g); mn_b(v, "Sell"); mn_amount(d);
        mn_b("report-fut", "Re-Select"); snprintf(v, sizeof v, "report-good%d", g); mn_b(v, "To Physical"); mn_b("report-futures", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "govb")) {
        *title = "GOVERNMENT BONDS TRADING DESK"; mn_t("Select a government bond transaction.");
        for (int k = 5; k < 7; k++) { mn_t(" "); mn_t("%s Government Bond: price %s", k == 5 ? "Long" : "Short", money(d->ap[k])); mn_t("It yields %s%% now. You own %lld.", money(k == 5 ? dsr_longy(d) : dsr_shorty(d)), d->ah[k]); }
        mn_t(" "); mn_t("Bond prices rise when interest rates fall.");
        mn_b("abuy-5", "Buy the Long Govt. Bond"); mn_b("asell-5", "Sell the Long Govt. Bond"); mn_b("abuy-6", "Buy the Short Govt. Bond"); mn_b("asell-6", "Sell the Short Govt. Bond"); mn_amount(d); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "bcall") || !strcmp(r, "bput") || !strcmp(r, "scall") || !strcmp(r, "sput")) {
        int buy = r[0] == 'b', put = r[1] == 'p'; const char *ty = put ? "Put" : "Call"; static const int mo[4] = {1, 3, 6, 12};
        long long q = c->shares / 100 > 0 ? c->shares / 100 : 1; snprintf(tt, sizeof tt, "%s %s OPTIONS: %s", buy ? "BUY" : "SELL", put ? "PUT" : "CALL", c->tick); *title = tt;
        mn_t("%s (%s) at %s.", c->name, c->tick, money(c->price)); mn_t("One contract is %lld shares, strike %s.", q, money(c->price)); mn_t(" ");
        for (int k = 0; k < 4; k++) mn_t("%d month%s: %s a share", mo[k], mo[k] > 1 ? "s" : "", money(dsr_tv(c->price, mo[k])));
        mn_t(" "); if (buy) mn_t(put ? "A put gains when the stock falls." : "A call gains when the stock rises."); else { mn_t("Selling short pays you now; you owe it if the stock %s.", put ? "falls" : "rises"); mn_t("Short options now %s. Limit %s.", money(dsr_shortopts(d)), money(2 * dsr_adjworth(d))); }
        if (!buy) mn_b(put ? "opt-sell-put" : "opt-sell-call", "Sell a %s You Own", ty);
        for (int k = 0; k < 4; k++) { snprintf(v, sizeof v, "%s%s-%d", buy ? "" : "w", put ? "put" : "call", mo[k]); mn_b(v, "%s %s, %d month%s", buy ? "Buy" : "Sell Short", ty, mo[k], mo[k] > 1 ? "s" : ""); }
        if (!buy) mn_b(put ? "opt-cover-put" : "opt-cover-call", "Buy Back Short %s", ty);
        mn_amount(d); mn_b("report-options", "List Options"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "newco")) {
        *title = "START UP NEW COMPANY"; mn_t("You can start a new company and own all of it."); mn_t(" "); mn_t("Least capital: %s.", money(2 * d->step)); mn_t("For a bank or an insurer: %s.", money(20 * d->step)); mn_t(" ");
        mn_t("Starting up is costly: a tenth of the capital is spent on it at once, so the first quarter shows a loss."); mn_t("Three startups in any two years are allowed."); mn_t(" "); mn_t("Your cash: %s.", money(d->cash)); mn_t("Do you want to start a new company?");
        mn_b("report-newind", "Yes"); mn_b("report-off", "No"); return 1;
    }
    if (!strcmp(r, "newind")) {
        char nm[NIG][20]; int num[NIG], n = dsr_inds(d, nm, num); *title = "INDUSTRY SELECTION FOR YOUR NEW COMPANY"; mn_t("Select the industry your new company will enter.");
        for (int i = 1; i < n; i++) for (int j = i; j > 0 && strcmp(nm[j - 1], nm[j]) > 0; j--) { char x[20]; memcpy(x, nm[j], 20); memcpy(nm[j], nm[j - 1], 20); memcpy(nm[j - 1], x, 20); }
        for (int i = 0; i < n; i++) { int kind = -1; for (int j = 0; j < d->n; j++) if (d->co[j].shares && !strcmp(d->co[j].ind, nm[i]) && (kind < 0 || d->co[j].kind < kind)) kind = d->co[j].kind; if (kind == 3) continue; snprintf(v, sizeof v, "newind-%.19s", nm[i]); mn_b(v, "%s", nm[i]); }
        mn_b("report-off", "Cancel"); return 1;
    }
    if (!strcmp(r, "newcap")) {
        long long least = (d->nw_kind ? 20 : 2) * d->step; *title = "CAPITAL FOR YOUR NEW COMPANY"; mn_t("Industry: %s.", d->nw_ind); mn_t("At least %s is needed. Your cash is %s.", money(least), money(d->cash)); mn_t(" "); mn_t("How much capital do you want to put in?");
        mn_type("newcap", "Type the capital in dollars ..."); mn_b("newcap-0", "The least: %s", money(least)); for (int k = 25; k <= 100; k += k == 25 ? 25 : 50) if (d->cash * k / 100 >= least) { snprintf(v, sizeof v, "newcap-%d", k); mn_b(v, "%d%% of your cash: %s", k, money(d->cash * k / 100)); }
        mn_b("report-off", "Cancel"); return 1;
    }
    if (!strcmp(r, "newname")) {
        *title = "NAME YOUR NEW COMPANY"; mn_t("Industry: %s.", d->nw_ind); mn_t("Capital: %s.", money(d->nw_cap)); mn_t(" "); mn_t("Type a name, then a comma and a symbol of one to five letters."); mn_t("Example: River Bend Foods, RBF"); mn_type("newname", "Name, SYM ..."); mn_b("newname", "Choose a name for me"); mn_b("report-off", "Cancel"); return 1;
    }
    if (!strcmp(r, "newland")) {
        *title = "CHANGE PLACE OF INCORPORATION?"; mn_t("Your new corporation, %s, will be incorporated in %s%s.", c->name, dsr_landthe(c->land), dsr_land[c->land]); mn_t(" "); mn_t("Would you rather have it incorporate in a different country?");
        mn_b("report-newlands", "Yes"); mn_b("report-newdone", "No"); return 1;
    }
    if (!strcmp(r, "newlands")) {
        *title = "SELECT COUNTRY OF INCORPORATION"; mn_t("Where should %s be incorporated?", c->name); mn_t(" "); mn_t("This matters when there are taxes on capital."); mn_t("Corporate Shares Tax: United States companies only."); mn_t("Carbon Tax: not on companies of China or India.");
        for (int i = 0; i < DSR_NLAND; i++) { snprintf(v, sizeof v, "newland-%s", dsr_land[i]); mn_b(v, "%s", dsr_land[i]); }
        mn_b("report-newdone", "Cancel"); return 1;
    }
    if (!strcmp(r, "iq")) {      /* after the bankruptcy story, or after the final standings */
        double w = (double)dsr_worth(d), s = (double)(d->begun > 0 ? d->begun : 1); long long y = d->month / 12, mo = d->month % 12; char len[48];
        if (y && mo) snprintf(len, sizeof len, "%lld year%s and %lld month%s", y, y == 1 ? "" : "s", mo, mo == 1 ? "" : "s"); else if (y) snprintf(len, sizeof len, "%lld year%s", y, y == 1 ? "" : "s"); else snprintf(len, sizeof len, "%lld month%s", mo, mo == 1 ? "" : "s");
        *title = "INVESTMENT I.Q. ASSESSMENT"; if (!d->out && !dsr_gameover(d)) { mn_t("The game is still going. Ask again when it is over."); mn_b("report-off", "OK"); return 1; }
        if (d->out) { mn_t("The market has met many players like you, and it kept their money too."); mn_t(" "); mn_t("A share bought for more than it is worth, with money you owe, has one way to go. You found it."); mn_t(" "); mn_t("You began with %s and lost all of it in %s.", money(d->begun), len); }
        else { double rate = 0; if (w > 0 && d->month > 0) { double lo = -0.9, hi = 9; for (int i = 0; i < 80; i++) { double g = 1, at = (lo + hi) / 2; for (long long k = 0; k < d->month; k++) { g *= 1 + at; if (g > 1e30) break; } if (s * g < w) lo = at; else hi = at; } rate = 1; for (int k = 0; k < 12; k++) rate *= 1 + lo; rate = (rate - 1) * 100; }
            mn_t(w >= 10 * s ? "Outstanding. Real trading desks would like a word with you." : w >= 2 * s ? "Well played. Your fortune grew, and you kept it." : w > s * 1.05 ? "A gain is a gain, but nobody will write a book about it." : w >= s * 0.95 ? "You ended about where you began." : "You did not go bankrupt, but government bonds would have served you better."); mn_t(" ");
            mn_t("You began with %s and ended with %s, after %s.", money(d->begun), money((long long)w), len); if (w > 0 && rate < 100000) mn_t("That is %.1f%% a year, compounded.", rate); }
        mn_b("report-off", "OK"); return 1;
    }
    if (!strcmp(r, "newdone")) { *title = "NEW COMPANY STARTED"; mn_t("%s (%s) is open for business.", c->name, c->tick); mn_t("Industry: %s. You own %lld%% of it.", c->ind, c->shares ? c->held * 100 / c->shares : 0); mn_t("It has %s in cash.", money(c->cash)); mn_t("Incorporated in %s%s.", dsr_landthe(c->land), dsr_land[c->land]); mn_b("report-off", "OK"); mn_b("report-manage", "Manage It"); return 1; }
    if (!strcmp(r, "broke")) { *title = "BANKRUPTCY NOTICE"; mn_t("Your creditors have found you, and there is nothing left to pay them with."); mn_b("report-bankrupt", "OK"); return 1; }
    if (!strcmp(r, "margin") && d->mcall == 1) {      /* asked before anything is sold, like the reference game */
        *title = "BANK OVERDRAFT / MARGIN CALL"; mn_t("The bank calls in its money: you owe %s more than your credit allows.", money(dsr_over(d))); mn_t(" ");
        mn_t("Something must be sold to cover it. What should go first?"); mn_t(" "); mn_t("Cash %s. Debt %s. Net worth %s.", money(d->cash), money(d->debt), money(dsr_worth(d))); mn_t(" "); mn_t("If you do nothing, your broker sells stock at the next settlement.");
        mn_b("mcall-goods", "Commodities and Futures"); mn_b("mcall-stock", "Stock"); mn_b("report-sell", "Let Me Pick the Stock"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "margin")) { *title = "FORCED SALES"; mn_t("Your broker has sold to cover the bank's overdraft:"); mn_t(" "); for (int i = 0; i < d->n_news && i < 6; i++) if (!strncmp(d->news[i], "Margin call: ", 13) && strncmp(d->news[i] + 13, "the bank", 8)) { const char *t = d->news[i] + 13; mn_t("- %s%s", !strncmp(t, "forced to sell ", 15) ? "Sold " : "", !strncmp(t, "forced to sell ", 15) ? t + 15 : t); } mn_t(" "); mn_t("Cash %s. Debt %s. Net worth %s.", money(d->cash), money(d->debt), money(dsr_worth(d))); mn_b("report-off", "OK"); return 1; }
    if (!strcmp(r, "indexf")) {
        long long v1 = DSR_IXMUL * dsr_econ(d, 0); *title = "STOCK INDEX FUTURES"; mn_t("Global stock index now: %s", money(dsr_econ(d, 0))); mn_t(" "); mn_t("One contract is %d times the index, %s.", DSR_IXMUL, money(v1)); mn_t("Margin 5%%: %s a contract. Fee 1%%.", money(v1 / 20)); mn_t(" ");
        mn_t("You hold: %s%lld contract%s.", d->ixn < 0 ? "short " : d->ixn > 0 ? "long " : "", llabs(d->ixn), llabs(d->ixn) == 1 ? "" : "s"); mn_t("Cash %s.", money(d->cash)); mn_t(" "); mn_t("Long gains when the index rises, short when it falls. Settled in cash each day.");
        mn_b("ibuy", "Buy"); mn_b("isell", "Sell"); mn_amount(d); mn_b("report-hist0", "Chart"); mn_b("report-futures", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "setdiv") || !strcmp(r, "setprod") || !strcmp(r, "setgrow")) {
        int w = r[3]; snprintf(tt, sizeof tt, w == 'd' ? "CHANGE DIVIDEND PAYOUT: %s" : w == 'p' ? "CHANGE PRODUCTIVITY SPENDING: %s" : "CHANGE GROWTH RATE: %s", c->tick); *title = tt;
        if (!dsr_control(d, c)) mn_t("You need control of %s: 20%% and more than anyone.", c->name);
        else if (w == 'd') { mn_t("Enter the amount a share that you want %s to pay out as dividends each year.", c->name); mn_t(" "); mn_t("Range: 0 to 10.00"); mn_t(" "); mn_t("Current annual dividend: %d.%02d a share.", c->div / 100, c->div % 100); mn_type("mset-div", "Type an amount a share ..."); }
        else if (w == 'p') { mn_t("Enter the percentage of sales that you want %s to spend each year on productivity, marketing and advertising.", c->name); mn_t(" "); mn_t("Range: 0%% to 30%%"); mn_t(" "); mn_t("Current: %d%%", c->prod); mn_type("mset-prod", "Type a percentage ..."); }
        else { mn_t("Enter the growth rate you want to set for %s (growth in capital assets).", c->name); mn_t(" "); mn_t("Range: -10%% to 60%%"); mn_t(" "); mn_t("Current: %d%%", c->growth); mn_type("mset-growth", "Type a percentage ..."); }
        mn_b("report-manage", "OK"); return 1;
    }
    if (!strcmp(r, "whoowns")) {      /* the reference game asks which kind of position first; it also lists investment management contracts, which this game does not have */
        *title = "WHO OWNS WHAT?"; mn_t("Peek at corporate data."); mn_t(" "); mn_t("Select an item to list the companies with such positions."); mn_t(" "); mn_t("Reading uses no transaction.");
        mn_b("report-whofut", "Futures (Long or Short)"); mn_b("report-whophys", "Physical Commodities"); mn_b("report-whoswap", "Interest Rate Swaps"); mn_b("report-whoopt", "Options Positions"); mn_b("report-whostock", "Stocks in Other Companies"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "speed")) { *title = "CONFIGURE STOCK TICKER"; mn_t("Set the speed of the ticker, from 1 (slowest) to 100 (fastest)."); mn_t(" "); mn_t("The speed is %d now.", d->speed); mn_type("tspeed", "Type a speed, 1 to 100 ..."); mn_b("speed", "Next Speed"); mn_b("report-settings", "OK"); return 1; }
    if (!strcmp(r, "currency")) { *title = "CURRENCY (THIS GAME)"; mn_t("The currency of this game: %s.", dsr_cur[d->cur].name); mn_t(" "); mn_t("A choice holds from the next new game. It changes the name of the money, not the numbers."); for (int k = 0; k < DSR_NCUR; k++) { snprintf(v, sizeof v, "cur-%d", k); mn_b(v, "%s%s", k == d->cur_next ? "* " : "", dsr_cur[k].name); } mn_b("report-settings", "OK"); return 1; }
    return 0;
}
