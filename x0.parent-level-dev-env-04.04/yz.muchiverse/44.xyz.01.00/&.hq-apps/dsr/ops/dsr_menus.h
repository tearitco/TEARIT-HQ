/* dsr_menus.h - small windows that are nothing but a list of buttons and at most one box to type in (2026-12-29): the commodity desk, the government bond
 * desk, the four option menus, the steps of starting a company, and the notices. Included once by dsr_manager.c. The manager publishes the
 * buttons (bt_<i>_l label, bt_<i>_a verb) and popup.xhtpm draws them, so a new menu of this kind needs no new markup. */
#define MN_MAX 24
static struct { char l[64], a[32]; } mn[MN_MAX]; static int nmn, mn_box; static char mn_bl[64], mn_ba[24], mt[14][128]; static int nmt;
static void mn_b(const char *act, const char *fmt, ...) { if (nmn >= MN_MAX) return; va_list a; va_start(a, fmt); vsnprintf(mn[nmn].l, sizeof mn[0].l, fmt, a); va_end(a); snprintf(mn[nmn++].a, sizeof mn[0].a, "%s", act); }
static void mn_t(const char *fmt, ...) { if (nmt >= 14) return; va_list a; va_start(a, fmt); vsnprintf(mt[nmt++], sizeof mt[0], fmt, a); va_end(a); }
static void mn_type(const char *act, const char *label) { mn_box = 1; snprintf(mn_ba, sizeof mn_ba, "%s", act); snprintf(mn_bl, sizeof mn_bl, "%s", label); }
static const char *amt_words(const Dsr *d) { static const char *const a[5] = {"1 lot", "10 lots", "a quarter", "half", "all"}; static char t[40]; if (d->amt == 5) snprintf(t, sizeof t, "typed %lld", d->typed); else snprintf(t, sizeof t, "%s", a[d->amt >= 0 && d->amt < 5 ? d->amt : 0]); return t; }
static void mn_amount(const Dsr *d) { mn_b("amount", "Amount: %s", amt_words(d)); mn_type("typed", "How many? "); }

#include "dsr_tmenus.h"

#include "dsr_corpmenus.h"
/* 1 = this report is one of these menus; title, text and buttons are filled in */
static int make_menu(const Dsr *d, const char **title) {
    static char tt[96]; const char *r = d->report; const DsrCo *c = &d->co[d->pick]; int g = -1; char v[32]; if (corp_menu(d, title)) return 1; nmn = nmt = mn_box = 0;
    if (tr_menu(d, title)) return 1;
    { int k = -1; long long n = 0; char t = 0, tail = 0;
      if (sscanf(r, "hmq%d%c", &k, &t) == 1 && k >= 0 && k < 8) { long long most = hm_most(d, k), px = dsr_bondpx(d, c), q = 0; const char *no = hm_why(d, k); if (k == 5 && !no) c = &d->co[hm_actor(d)]; snprintf(tt, sizeof tt, "%s: %s", hm_name[k], c->tick); *title = tt; mn_t("%s (%s).", c->name, c->tick);
        if (no) { mn_t("%s", no); mn_b("report-off", "Close"); return 1; }
        if (k == 7) { int was = 6; for (int i = 0; i < d->n; i++) if (d->co[i].kind == 3 && !strcmp(d->co[i].adviser, c->tick)) { was = d->co[i].afee; break; }
            mn_t("The funds it advises pay it %d.%d%% a year.", was / 10, was % 10); mn_t(" "); mn_t("From 0.2%% to 1.0%%. It is the same for every fund it advises."); mn_type("hmn", "How many percent? "); for (int p = 2; p <= 10; p += 2) { snprintf(v, sizeof v, "hmp-%d", p * 10); mn_b(v, "%d.%d%%", p / 10, p % 10); } mn_b("report-off", "Close"); return 1; }
        if (k > 4) { mn_t("It has business assets of %s.", money(hm_assets(c))); mn_t("Its cash %s.", money(c->cash)); mn_t(k == 5 ? "Sold now they bring 90%% of cost, once a month." : "A buyer may come within weeks and pay 95%% of cost."); mn_t("Sales fall by the same part."); mn_t(" "); mn_t("The most now: %s.", money(most)); mn_type("hmn", "How many dollars? ");
            for (int p = 10; p <= 100; p = p == 10 ? 25 : p * 2) { q = hm_pct(d, k, p); if (q < 1) continue; snprintf(v, sizeof v, "hmp-%d", p); if (p == 100) mn_b(v, "The most: %s", money(q)); else mn_b(v, "%d%%: %s", p, money(q)); } mn_b("report-off", "Close"); return 1; }
        if (k < 2) { mn_t("They pay %s%% and cost %lld for 100 of par.", money(c->coupon), px); if (bo_on(d, d->pick)) mn_t("Due in %s. Yield to maturity %s%%, credit %s.", tr_when(d->bond_due[d->pick]), money(bo_yield(d, d->pick)), dsr_rating(c)); mn_t("You hold %s of face value.", money(c->mybonds)); } else if (k == 4) { mn_t("You hold %lld shares; %lld are offered.", c->held, c->ofq); mn_t("They are offered at 5%% under the market."); } else mn_t("It owes you %s and has %s in cash.", money(c->adv), money(c->cash));
        mn_t("Your cash %s.", money(d->cash)); mn_t(" "); if (k == 4) mn_t("The most now: %lld shares.", most); else mn_t("The most now: %s.", money(most));
        if (most >= hm_least(d, k) && most > 0) { mn_type("hmn", k == 4 ? "How many shares? " : k < 2 ? "Face value: " : "How many dollars? "); for (int p = 25; p <= 100; p *= 2) { q = most * p / 100; if (q < hm_least(d, k)) continue; snprintf(v, sizeof v, "hmp-%d", p); if (k == 4) mn_b(v, "%d%%: %lld shares", p, q); else mn_b(v, "%d%%: %s", p, money(q)); } } else mn_t("There is not enough cash for that now.");
        mn_b("report-off", "Close"); return 1; }
      if (sscanf(r, "hmc%d%c%lld%c", &k, &t, &n, &tail) == 3 && t == 'q' && k >= 0 && k < 7) { if (k == 5 && hm_actor(d) >= 0) c = &d->co[hm_actor(d)]; long long px = dsr_bondpx(d, c), x = k < 2 ? n * px / 100 : 0; snprintf(tt, sizeof tt, "%s: SURE? %s", hm_name[k], c->tick); *title = tt;
        if (k > 4) { mn_t(k == 5 ? "%s sells business assets of %s now." : "%s offers business assets of %s.", c->tick, money(n)); mn_t(k == 5 ? "It gets %s for them." : "It gets %s if a buyer comes.", money(k == 5 ? n - n / 10 : n - n / 20)); } else if (k < 2) { mn_t("%s %s of face value at %lld: %s.", k ? "Sell" : "Buy", money(n), px, money(x)); mn_t("Fee %s.", money(x * d->fee / 1000)); } else if (k == 4) { mn_t("Offer %lld shares at 5%% under the market.", n); mn_t("The market price is %s.", money(c->price)); } else mn_t(k == 2 ? "You lend %s to %s." : "Take back %s from %s.", money(n), c->tick);
        mn_t("Go ahead?"); mn_b("hmyes", "Yes"); mn_b("report-off", "No"); return 1; } }
    if (!strcmp(r, "goods")) {
        *title = "COMMODITY TRADING DESK"; mn_t("Selected: None"); mn_t(" "); for (int k = 0; k < 5; k++) mn_t("%s: %s", dsr_kind[k].name, money(d->ap[k])); mn_t(" "); mn_t("Pick a commodity to buy or sell the goods themselves.");
        for (int k = 0; k < 5; k++) { snprintf(v, sizeof v, "report-good%d", k); mn_b(v, "%s", dsr_kind[k].name); }
        mn_b("report-physical", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (sscanf(r, "good%d", &g) == 1 && g >= 0 && g < 5) {
        snprintf(tt, sizeof tt, "COMMODITY TRADING DESK: %s", dsr_kind[g].name); *title = tt;
        mn_t("Selected: %s", dsr_kind[g].name); mn_t(" "); mn_t("Price now %s.", money(d->ap[g])); mn_t("One lot is %lld units, %s.", dsr_kind[g].lot, money(dsr_kind[g].lot * d->ap[g]));
        mn_t("You own %lld units, worth %s.", d->ah[g], money(d->ah[g] * d->ap[g])); mn_t("Cash %s.", money(d->cash)); mn_t(" "); mn_t("Goods themselves cannot be sold short. Futures can.");
        snprintf(v, sizeof v, "ask-abuy-%d", g); mn_b(v, "Buy"); snprintf(v, sizeof v, "ask-asell-%d", g); mn_b(v, "Sell"); mn_b("nophys", "Cover Short (futures only)"); mn_b("nophys", "Sell Short (futures only)"); mn_amount(d); mn_type("typed", "How many units? ");
        mn_b("report-goods", "Re-Select"); snprintf(v, sizeof v, "report-fut%d", g); mn_b(v, "To Futures"); mn_b("report-physical", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "fut")) {
        *title = "FUTURES TRADING DESK"; mn_t("Selected: None"); mn_t(" "); for (int k = 0; k < DSR_NFUT; k++) mn_t("%s: %s", dsr_kind[k].name, money(d->ap[k])); mn_t("Stock Index: %s", money(dsr_econ(d, 0))); if (d->ixf) mn_t("(%s on the desk, after its splits)", money(dsr_ixpub(d, dsr_econ(d, 0)))); mn_t(" "); mn_t("Pick what to buy or sell futures contracts in.");
        for (int k = 0; k < DSR_NFUT; k++) { snprintf(v, sizeof v, "report-fut%d", k); mn_b(v, "%s", dsr_kind[k].name); } mn_b("report-indexf", "Stock Index");
        mn_b("report-futures", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (sscanf(r, "fut%d", &g) == 1 && g >= 0 && g < DSR_NFUT) {
        long long v1 = dsr_contract(g) * d->ap[g], pos; int q0 = 0; if (sscanf(r, "fut%*dm%d", &q0) != 1 || q0 < 0 || q0 > 3) q0 = 0;      /* fut2m1: the contract that ends one quarter later */
        pos = tr_pos(d, g, q0); snprintf(tt, sizeof tt, "FUTURES TRADING DESK: %s", dsr_kind[g].name); *title = tt;
        mn_t("Selected: %s futures", dsr_kind[g].name); mn_t(" "); mn_t("Price now %s.", money(d->ap[g])); mn_t("One contract is %lld units, %s.", dsr_contract(g), money(v1)); mn_t("Margin 5%%: %s a contract. Fee 1%%.", money(v1 / 20)); mn_t(" ");
        mn_t("Contract month: %s.", tr_when(d->month / 3 * 3 + 2 + 3 * q0)); mn_t("You hold: %s%lld contract%s.", pos < 0 ? "short " : pos > 0 ? "long " : "", llabs(pos), llabs(pos) == 1 ? "" : "s"); if (pos != d->fu[g]) mn_t("All months together: %lld.", d->fu[g]); mn_t("Cash %s.", money(d->cash)); mn_t("Buy and Sell are for contracts you own; Sell Short opens a short and Cover Short closes it. Settled in cash each day.");
        for (int k = 0; k < 4; k++) { snprintf(v, sizeof v, "ask-fd-%c-%d-%d", "lxcs"[k], g, q0); mn_b(v, "%s", k == 0 ? "Buy" : k == 1 ? "Sell" : k == 2 ? "Cover Short" : "Sell Short"); }
        snprintf(v, sizeof v, "report-fut%dm%d", g, (q0 + 1) % 4); mn_b(v, "Month: %s", tr_when(d->month / 3 * 3 + 2 + 3 * q0)); mn_amount(d); mn_type("typed", "How many contracts? ");
        mn_b("report-fut", "Re-Select"); snprintf(v, sizeof v, "report-good%d", g); mn_b(v, "To Physical"); mn_b("report-futures", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "govb")) {
        *title = "GOVERNMENT BONDS TRADING DESK"; mn_t("Select a government bond transaction.");
        for (int k = 5; k < 7; k++) { mn_t(" "); mn_t("%s Government Bond of %d: %s for 100 of par", k == 5 ? "Long" : "Short", tr_bondyear(d, k), money(d->ap[k] / 10)); mn_t("It yields %s%% now. You own %lld.", money(k == 5 ? dsr_longy(d) : dsr_shorty(d)), d->ah[k]); }
        mn_t(" "); mn_t("One bond is 1000.00 of par: %s and %s now.", money(d->ap[5]), money(d->ap[6])); mn_t("Bond prices rise when interest rates fall.");
        for (int k = 5; k < 7; k++) { const char *nm = k == 5 ? "Long" : "Short"; snprintf(v, sizeof v, "ask-abuy-%d", k); mn_b(v, "Buy the %s Bond of %d", nm, tr_bondyear(d, k)); snprintf(v, sizeof v, "ask-asell-%d", k); mn_b(v, "Sell the %s Bond of %d", nm, tr_bondyear(d, k)); } mn_amount(d); mn_type("typed", "How many bonds? "); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "bcall") || !strcmp(r, "bput") || !strcmp(r, "scall") || !strcmp(r, "sput")) {
        int buy = r[0] == 'b', put = r[1] == 'p'; const char *ty = put ? "Put" : "Call"; static const int mo[6] = {1, 3, 6, 12, 18, 24};
        long long q = c->shares / 100 > 0 ? c->shares / 100 : 1; snprintf(tt, sizeof tt, "%s %s OPTIONS: %s", buy ? "BUY" : "SELL", put ? "PUT" : "CALL", c->tick); *title = tt;
        mn_t("%s (%s) at %s.", c->name, c->tick, money(c->price)); mn_t("One contract is %lld shares. Strike %s costs, a share:", q, money(c->price));
        for (int k = 0; k < 6; k++) mn_t("%d month%s: %s", mo[k], mo[k] > 1 ? "s" : "", money(dsr_tvl(c->price, mo[k])));
        mn_t(" "); if (buy) mn_t(put ? "A put gains when the stock falls." : "A call gains when the stock rises."); else { mn_t("Selling short pays you now; you owe it if the stock %s.", put ? "falls" : "rises"); mn_t("Short options now %s. Limit %s.", money(dsr_shortopts(d)), money(2 * dsr_adjworth(d))); }
        if (!buy) mn_b(put ? "report-olsp" : "report-olsc", "Sell a %s You Own", ty);
        for (int k = 0; k < 6; k++) { snprintf(v, sizeof v, "report-o%c%c%d", buy ? 'b' : 's', put ? 'p' : 'c', mo[k]); mn_b(v, "%s %s, %d month%s", buy ? "Buy" : "Sell Short", ty, mo[k], mo[k] > 1 ? "s" : ""); }
        if (!buy) mn_b(put ? "report-olbp" : "report-olbc", "Buy Back Short %s", ty);
        mn_amount(d); mn_type("typed", "How many shares? "); mn_b("report-options", "List Options"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "newco")) {
        *title = "START UP NEW COMPANY"; int pay = dsr_payer(d); if (pay < 0) mn_t("You can start a new company and own all of it."); else mn_t("%s can start a new company and own all of it.", d->co[pay].tick); mn_t(" "); mn_t("Least capital: %s.", money(2 * d->step)); mn_t("For a bank or an insurer: %s.", money(20 * d->step)); mn_t(" ");
        mn_t("Starting up is costly: a tenth of the capital, but at most %s, or %s for a bank or insurer.", money(2 * d->step), money(4 * d->step)); mn_t("Three startups in any two years are allowed."); mn_t(" "); mn_t("%s cash: %s.", pay < 0 ? "Your" : "Its", money(dsr_whocash(d, pay))); if (pay >= 0) mn_t("To use your own money, press Select Player first."); { const char *no = corp_startwhy(d); if (no) mn_t("%s", no); } mn_t("Do you want to start a new company?");
        mn_b("report-newind", "Yes"); mn_b("report-off", "No"); return 1;
    }
    if (!strcmp(r, "newind")) {
        char nm[NIG][20]; int num[NIG], n = dsr_inds(d, nm, num); *title = "INDUSTRY SELECTION FOR YOUR NEW COMPANY"; mn_t("Select the industry your new company will enter.");
        for (int i = 1; i < n; i++) for (int j = i; j > 0 && strcmp(nm[j - 1], nm[j]) > 0; j--) { char x[20]; memcpy(x, nm[j], 20); memcpy(nm[j], nm[j - 1], 20); memcpy(nm[j - 1], x, 20); }
        for (int i = 0; i < n; i++) { int kind = -1; for (int j = 0; j < d->n; j++) if (d->co[j].shares && !strcmp(d->co[j].ind, nm[i]) && (kind < 0 || d->co[j].kind < kind)) kind = d->co[j].kind; if (kind == 3) continue; snprintf(v, sizeof v, "newind-%.19s", nm[i]); mn_b(v, "%s", nm[i]); }
        mn_b("newind-" DSR_HOLDCO, DSR_HOLDCO); mn_b("report-off", "Cancel"); return 1;
    }
    if (!strcmp(r, "newcap")) {
        long long least = dsr_startleast(d), cash = dsr_whocash(d, dsr_payer(d)); *title = "CAPITAL FOR YOUR NEW COMPANY"; mn_t("Industry: %s.", d->nw_ind); mn_t("At least %s is needed. %s cash is %s.", money(least), dsr_payer(d) < 0 ? "Your" : "Its", money(cash)); mn_t(" "); mn_t("How much capital do you want to put in?");
        mn_type("newcap", "How many dollars? "); mn_b("newcap-0", "The least: %s", money(least)); for (int k = 25; k <= 100; k += k == 25 ? 25 : 50) if (cash * k / 100 >= least) { snprintf(v, sizeof v, "newcap-%d", k); mn_b(v, "%d%% of %s cash: %s", k, dsr_payer(d) < 0 ? "your" : "its", money(cash * k / 100)); }
        mn_b("report-off", "Cancel"); return 1;
    }
    if (!strcmp(r, "newedit")) {
        *title = "NAME YOUR NEW COMPANY"; mn_t("Industry: %s.", d->nw_ind); mn_t("Capital: %s.", money(d->nw_cap)); mn_t(" "); mn_t("Type a name, then a comma and a symbol of one to five letters."); mn_t("Example: River Bend Foods, RBF"); mn_type("newname", "Name, SYM: "); mn_b("newname", "Choose a name for me"); mn_b("report-off", "Cancel"); return 1;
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
    if (!strcmp(r, "turnof")) {      /* several people at one desk: whoever sits down presses OK, and then the clock runs */
        snprintf(tt, sizeof tt, "PLAYER %d OF %d", d->seat + 1, d->hum); *title = tt; mn_t("%s's turn begins now...", dsr_pname(d, d->seat)); mn_t(" "); mn_t("The clock waits until you press OK."); mn_t("The others should look away: this desk shows your books."); if (d->bid_co && d->bid_seat == d->seat) { mn_t(" "); mn_t("A takeover bid is waiting for a vote."); }
        mn_b("report-off", "OK"); return 1; }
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
    if (!strcmp(r, "newdone")) { *title = "NEW COMPANY STARTED"; mn_t("%s (%s) is open for business.", c->name, c->tick); mn_t("Industry: %s. %s %lld%% of it.", c->ind, c->held || !c->corp ? "You own" : "Your company owns", c->shares ? (c->held ? c->held : c->corp) * 100 / c->shares : 0); mn_t("It has %s in cash.", money(c->cash)); mn_t("Incorporated in %s%s.", dsr_landthe(c->land), dsr_land[c->land]); mn_b("report-off", "OK"); mn_b("report-manage", "Manage It"); return 1; }
    if (!strcmp(r, "broke")) { *title = "BANKRUPTCY NOTICE"; mn_t("Your creditors have found you, and there is nothing left to pay them with."); mn_b("report-bankrupt", "OK"); return 1; }
    if (!strcmp(r, "margin") && d->mcall == 1) {      /* asked before anything is sold, like the reference game */
        *title = "BANK OVERDRAFT / MARGIN CALL"; mn_t("The bank calls in its money: you owe %s more than your credit allows.", money(dsr_over(d))); mn_t(" ");
        mn_t("Something must be sold to cover it. What should go first?"); mn_t(" "); mn_t("Cash %s. Debt %s. Net worth %s.", money(d->cash), money(d->debt), money(dsr_worth(d))); mn_t(" "); mn_t("If you do nothing, your broker sells stock at the next settlement.");
        mn_b("mcall-goods", "Commodities and Futures"); mn_b("mcall-stock", "Stock"); mn_b("report-sell", "Let Me Pick the Stock"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "margin")) { *title = "FORCED SALES"; mn_t("Your broker has sold to cover the bank's overdraft:"); mn_t(" "); for (int i = 0; i < d->n_news && i < 6; i++) if (!strncmp(d->news[i], "Margin call: ", 13) && strncmp(d->news[i] + 13, "the bank", 8)) { const char *t = d->news[i] + 13; mn_t("- %s%s", !strncmp(t, "forced to sell ", 15) ? "Sold " : "", !strncmp(t, "forced to sell ", 15) ? t + 15 : t); } mn_t(" "); mn_t("Cash %s. Debt %s. Net worth %s.", money(d->cash), money(d->debt), money(dsr_worth(d))); mn_b("report-off", "OK"); return 1; }
    if (!strcmp(r, "indexf")) {
        long long v1 = DSR_IXMUL * dsr_econ(d, 0); *title = "STOCK INDEX FUTURES"; mn_t("Global stock index now: %s", money(dsr_econ(d, 0))); if (d->ixf) mn_t("Contracts use the index before its splits. The desk shows %s.", money(dsr_ixpub(d, dsr_econ(d, 0)))); mn_t(" "); mn_t("One contract is %d times the index, %s.", DSR_IXMUL, money(v1)); mn_t("Margin 5%%: %s a contract. Fee 1%%.", money(v1 / 20)); mn_t(" ");
        mn_t("You hold: %s%lld contract%s.", d->ixn < 0 ? "short " : d->ixn > 0 ? "long " : "", llabs(d->ixn), llabs(d->ixn) == 1 ? "" : "s"); mn_t("Cash %s.", money(d->cash)); mn_t(" "); mn_t("Long gains when the index rises, short when it falls. Settled in cash each day.");
        for (int k = 0; k < 4; k++) { snprintf(v, sizeof v, "ask-fd-%c-%d-0", "lxcs"[k], DSR_NFUT); mn_b(v, "%s", k == 0 ? "Buy" : k == 1 ? "Sell" : k == 2 ? "Cover Short" : "Sell Short"); } mn_amount(d); mn_type("typed", "How many contracts? "); mn_b("report-hist0", "Chart"); mn_b("report-futures", "Positions"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "setdiv") || !strcmp(r, "setprod") || !strcmp(r, "setgrow")) {
        int w = r[3]; snprintf(tt, sizeof tt, w == 'd' ? "CHANGE DIVIDEND PAYOUT: %s" : w == 'p' ? "CHANGE PRODUCTIVITY SPENDING: %s" : "CHANGE GROWTH RATE: %s", c->tick); *title = tt;
        if (!dsr_control(d, c)) mn_t("You need control of %s: 20%% and more than anyone.", c->name);
        else if (w == 'd') { mn_t("Enter the amount a share that you want %s to pay out as dividends each year.", c->name); int mx = dsr_divmax(d, c); mn_t(" "); if (!mx && !c->div) mn_t("Its credit is too poor, or its earnings too low, to begin paying dividends."); mn_t("Range: 0 to %d.%02d", mx / 100, mx % 100); mn_t(" "); mn_t("Current annual dividend: %d.%02d a share.", c->div / 100, c->div % 100); mn_type("mset-div", "Type an amount a share: "); }
        else if (w == 'p') { mn_t("Enter the percentage of sales that you want %s to spend each year on productivity, marketing and advertising.", c->name); mn_t(corp_prodnote(c)); mn_t(" "); mn_t("Range: 0%% to 30%%"); mn_t(" "); mn_t("Current: %d%%", c->prod); mn_type("mset-prod", "Type a percentage: "); }
        else { mn_t("Enter the growth rate you want to set for %s (growth in capital assets).", c->name); mn_t(" "); mn_t("Range: -10%% to 60%%"); mn_t(" "); mn_t("Current: %d%%", c->growth); mn_type("mset-growth", "Type a percentage: "); }
        mn_b("report-manage", "OK"); return 1;
    }
    if (!strcmp(r, "whoowns")) {      /* the reference game asks which kind of position first; it also lists investment management contracts, which this game does not have */
        *title = "WHO OWNS WHAT?"; mn_t("Peek at corporate data."); mn_t(" "); mn_t("Select an item to list the companies with such positions."); mn_t(" "); mn_t("Reading uses no transaction.");
        mn_b("report-whofut", "Futures (Long or Short)"); mn_b("report-whophys", "Physical Commodities"); mn_b("report-whoswap", "Interest Rate Swaps"); mn_b("report-whoopt", "Options Positions"); mn_b("report-whostock", "Stocks in Other Companies"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "coopt") || !strcmp(r, "cofut") || !strcmp(r, "cophys")) {      /* nothing to list for the company: offer yours instead, as the reference game does */
        int any = 0, mine = 0, w = r[2]; if (w == 'o') { mine = 1; for (int i = 0; i < DSR_NCOPT; i++) any |= d->copt[i].on && d->copt[i].by == d->pick; }
        else if (w == 'f') { for (int k = 0; k < DSR_NFUT; k++) { any |= d->hg[d->pick][k] != 0; mine |= d->fu[k] != 0; } mine |= d->ixn != 0; } else for (int k = 0; k < 5; k++) { mine |= d->ah[k] != 0; any |= d->cg[d->pick][k] > 0; }
        if (!any) { *title = w == 'o' ? "NO OPTION POSITIONS FOUND" : w == 'f' ? "NO FUTURES CONTRACTS FOUND" : "NO COMMODITIES FOUND"; mn_t("%s (%s)", c->name, c->tick); mn_t(w == 'o' ? "It has no options." : w == 'f' ? "It has no futures contracts." : "It owns no physical commodities."); mn_t(" ");
            if (mine) { mn_t("Do you want to see yours instead?"); mn_b(w == 'o' ? "report-options" : w == 'f' ? "report-futures" : "report-physical", "Yes"); mn_b("report-off", "No"); } else { mn_t("You have none either."); mn_b("report-off", "OK"); } return 1; }
    }
    if (!strcmp(r, "futures")) {
        int any = d->ixn != 0, goods = 0; for (int k = 0; k < 5; k++) { any |= d->fu[k] != 0; goods |= d->ah[k] != 0; }
        if (!any && goods) { *title = "NO FUTURES CONTRACTS FOUND"; mn_t("You have no futures contracts."); mn_t(" "); mn_t("Do you want to see your physical commodities instead?"); mn_b("report-physical", "Yes"); mn_b("report-off", "No"); return 1; }
    }
    if (!strcmp(r, "speed")) { *title = "CONFIGURE STOCK TICKER"; mn_t("Set the speed of the ticker, from 1 (slowest) to 100 (fastest)."); mn_t(" "); mn_t("The speed is %d now.", d->speed); mn_type("tspeed", "Type a speed, 1 to 100: "); mn_b("speed", "Next Speed"); mn_b("report-off", "OK"); return 1; }
    if (!strcmp(r, "currency")) { *title = "CURRENCY (THIS GAME)"; mn_t("The currency of this game: %s.", dsr_cur[d->cur].name); mn_t(" "); mn_t("A choice holds from the next new game. It changes the name of the money, not the numbers."); for (int k = 0; k < DSR_NCUR; k++) { snprintf(v, sizeof v, "cur-%d", k); mn_b(v, "%s%s", k == d->cur_next ? "* " : "", dsr_cur[k].name); } mn_b("report-off", "OK"); return 1; }
    return 0;
}
