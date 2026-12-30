/* dsr_corpmenus.h - the windows behind the buttons of dsr_corpop.h: what will be paid, to whom, and at what rate, before Yes. Included once by
 * dsr_menus.h, whose mn_ calls it uses. The names of the windows are explained in dsr_corpwin.h. */
#include "dsr_corpwin.h"
static void corp_pcts(const char *verb, const char *what, int a, int b, int c) { char v[32]; int k[3] = {a, b, c}; for (int i = 0; i < 3; i++) if (k[i]) { snprintf(v, sizeof v, "%s-%d", verb, k[i]); if (k[i] == 100) mn_b(v, "All: %s", what); else mn_b(v, "%d%% of %s", k[i], what); } }
/* what the money buys depends on the business */
static const char *corp_prodnote(const DsrCo *c) {
    if (c->kind) return "For a bank or insurer it goes to offices and salesmen, and pays back less.";
    if (dsr_isholdco(c)) return "A holding company has no sales of its own, so it does little here.";
    int g[2], way = 0; return dsr_hgoods(c, g, &way) > 0 ? "It sells what others sell too, so lower costs matter more than advertising." : "Better products and more advertising bring in customers."; }
/* one button for each company a test accepts; the box takes any other symbol */
static void corp_yes(const char *verb, const char *yes) { mn_b(verb, "%s", yes); mn_b("report-off", "No"); }
static void corp_taxline(long long v) { if (v > 0) mn_t("It would add about %s to your income tax.", money(v)); else mn_t("By today's figures it adds no income tax."); }
#define W(s) corp_rep(r, s, v)
#define T(...) do { snprintf(tt, sizeof tt, __VA_ARGS__); *title = tt; } while (0)
#define CANCEL() do { mn_b("report-off", "Cancel"); return 1; } while (0)
#include "dsr_howmany.h"
#include "dsr_cotrmenus.h"
#include "dsr_suitmenus.h"
#undef W
#undef T
#undef CANCEL
static int corp_menu(const Dsr *d, const char **title) {
    if (ct_menu(d, title) || at_menu(d, title)) return 1;
    static char tt[96]; const char *r = d->report; int i = d->pick, p = dsr_payer(d); const DsrCo *c = &d->co[i]; long long v[3]; char w[32]; const char *who = p < 0 ? "You" : d->co[p].tick; nmn = nmt = mn_box = 0;
#define W(s) corp_rep(r, s, v)
#define T(...) do { snprintf(tt, sizeof tt, __VA_ARGS__); *title = tt; } while (0)
#define CANCEL() do { mn_b("report-off", "Cancel"); return 1; } while (0)
    if (!strcmp(r, "kdone")) { *title = "DONE"; mn_t("%s", d->last[0] ? d->last : "It is done."); mn_t(" "); mn_t("Your cash %s. %s has %s.", money(d->cash), c->tick, money(c->cash)); mn_b("report-off", "OK"); return 1; }
    if (!strcmp(r, "newname")) {
        char sym[12], nm[48]; corp_newname(d, sym, sizeof sym, nm, sizeof nm); *title = "NAME YOUR NEW COMPANY"; mn_t("Industry: %s.", d->nw_ind); mn_t("Capital: %s, paid by %s.", money(d->nw_cap), p < 0 ? "you" : who); mn_t("Costs of starting: %s.", money(dsr_startcost(d, d->nw_cap, d->nw_kind, !strcmp(d->nw_ind, DSR_HOLDCO)))); mn_t(" ");
        mn_t("It will be called %s, symbol %s.", nm, sym); mn_t("Do you want to give it another name?"); mn_b("report-newedit", "Yes"); mn_b("newname", "No, Start It"); CANCEL(); }

    /* extraordinary dividend */
    if (W("kxdiv")) { T("EXTRAORDINARY DIVIDEND: %s", c->tick); mn_t("How much should %s pay out in all? Every holder gets the same for each share.", c->name); mn_t(" "); mn_t("The most: %s, from its cash.", money(dsr_xdivmax(c))); mn_t("There are %lld shares. You hold %lld.", c->shares, c->held); mn_t(" "); mn_t("One such dividend a year is allowed."); mn_type("kxdivn", "Whole sum, dollars: "); corp_pcts("kxdivn", "the most", 25, 50, 100); CANCEL(); }
    if (W("kxdivy")) { long long per = v[0] * 100 / (c->shares ? c->shares : 1); T("PAY THE DIVIDEND? %s", c->tick); mn_t("%s pays %s a share, %s in all.", c->tick, money(per), money(per * c->shares)); mn_t("Your part: %s.", money(per * c->held)); corp_taxline(dsr_taxon(d, 0, 0, per * c->held)); mn_t(" "); mn_t("The stock falls by what is paid out."); corp_yes("kxdivy", "Yes, Pay It"); return 1; }

    /* business assets */
    if (W("kass")) { T("BUY BUSINESS ASSETS: %s", c->tick); mn_t(dsr_isholdco(c) ? "A holding company may buy from any industry, and joins the one it buys into." : "%s buys from companies in its own industry: %s.", c->tick, c->ind); mn_t("They sell at 95%% of cost, a tenth of their assets at most."); mn_t("%s has %s in cash.", c->tick, money(c->cash)); mn_t(" "); mn_t("Pick the seller, or type its symbol.");
        for (int j = 0, k = 0; j < d->n && k < 18; j++) if (!dsr_sellwhy(d, i, j)) { snprintf(w, sizeof w, "kass-%s", d->co[j].tick); mn_b(w, "%s: up to %s", d->co[j].tick, money(dsr_assetmax(d, j))); k++; }
        if (!nmn) mn_t("No company is willing to sell now."); mn_type("kassym", "Stock symbol: "); CANCEL(); }
    if (W("kassn") && corp_co(d, v[0])) { int j = (int)v[0]; T("%s BUYS ASSETS FROM %s", c->tick, d->co[j].tick); mn_t("Assets costing how much? The price is 95%% of that."); mn_t(" "); mn_t("The most %s will sell: %s.", d->co[j].tick, money(dsr_assetmax(d, j))); mn_t("%s has %s in cash.", c->tick, money(c->cash)); mn_type("kassn", "How many dollars? "); corp_pcts("kassn", "the most", 25, 50, 100); CANCEL(); }
    if (W("kassy") && corp_co(d, v[0])) { int j = (int)v[0]; T("BUY THESE ASSETS?"); mn_t("%s pays %s %s for assets that cost %s.", c->tick, d->co[j].tick, money(v[1] * 95), money(v[1] * 100)); mn_t("Their sales come with them. %s books the loss.", d->co[j].tick); corp_yes("kassy", "Yes, Buy Them"); return 1; }

    if (W("ktfy")) { int a = dsr_parent(d, i); T("TAX-FREE LIQUIDATION: %s", c->tick); mn_t("%s goes into %s with everything it has and owes, and is gone.", c->name, a < 0 ? "its parent" : d->co[a].tick); mn_t("No tax is due."); if (c->bonds) mn_t("Its bonds, %s, become debts of the parent.", money(c->bonds)); mn_t(" "); mn_t("Are you sure?"); corp_yes("ktfy", "Yes, Fold It In"); return 1; }
    if (W("kspin")) { T("SPIN-OFF: %s", c->tick); mn_t("%s hands stock it owns to its own shareholders.", c->name); mn_t(" "); mn_t("It is free of tax only if 80%% of a company goes out, and it has been a subsidiary for five years."); mn_t(" "); mn_t("Pick the stock to hand out.");
        for (int j = 0, k = 0; j < d->n && k < 20; j++) if (c->own[j] > 0 && d->co[j].shares) { snprintf(w, sizeof w, "kspin-%s", d->co[j].tick); mn_b(w, "%s: holds %lld%%", d->co[j].tick, c->own[j] * 100 / d->co[j].shares); k++; }
        CANCEL(); }
    if (W("kspinn") && corp_co(d, v[0])) { int j = (int)v[0]; T("SPIN-OFF: %s HANDS OUT %s", c->tick, d->co[j].tick); mn_t("%s holds %lld shares of %s, %lld%% of it.", c->tick, c->own[j], d->co[j].tick, c->own[j] * 100 / d->co[j].shares); mn_t("What percentage of them should go out?"); mn_type("kspinn", "Type a percentage: "); corp_pcts("kspinn", "its shares", 50, 80, 100); CANCEL(); }
    if (W("kspiny") && corp_co(d, v[0])) { int j = (int)v[0]; const DsrCo *s = &d->co[j]; const char *tx = dsr_spintaxed(d, i, j, (int)v[1]); long long mine = c->shares ? c->own[j] * v[1] / 100 * c->held / c->shares : 0; T("SPIN OFF THIS STOCK?"); mn_t("%s hands out %lld shares of %s.", c->tick, c->own[j] * v[1] / 100, s->tick); mn_t("You get %lld of them, worth %s.", mine, money(mine * s->price)); if (tx) { mn_t("It is taxed as a dividend: %s.", tx); corp_taxline(dsr_taxon(d, 0, 0, mine * s->price)); } else mn_t("It is free of tax."); corp_yes("kspiny", "Yes, Spin It Off"); return 1; }

    /* capital */
    if (W("kcon")) { *title = "CAPITAL CONTRIBUTION"; mn_t(p < 0 ? "You can add capital to a company that is wholly yours." : "%s can add capital to a subsidiary that is wholly its own.", who); mn_t(" "); mn_t("Which company gets it?"); for (int j = 0, k = 0; j < d->n && k < 20; j++) if (dsr_wholly(d, p, j)) { snprintf(w, sizeof w, "kcon-%s", d->co[j].tick); mn_b(w, "%s", d->co[j].tick); k++; } CANCEL(); }
    if (W("kconn") && corp_co(d, v[0])) { long long most = corp_conmost(d, p, v[1]); T("CAPITAL FOR %s", d->co[v[0]].tick); mn_t("%s give%s %s.", who, p < 0 ? "" : "s", corp_conwhat(v[1])); if (v[1] > 2) mn_t("%lld to give, at %s each.", most, money(d->ap[v[1] + 2])); else mn_t("The most: %s.", money(most * 100));
        mn_type("kconn", v[1] > 2 ? "How many bonds? " : "How many dollars? "); corp_pcts("kconn", "the most", 25, 50, 100); if (v[1] != 1) mn_b("kconw-1", "Give Cash Instead"); if (p >= 0) { if (v[1] != 2) mn_b("kconw-2", "Give Business Assets Instead"); } else { if (v[1] != 3) mn_b("kconw-3", "Give Long Govt. Bonds Instead"); if (v[1] != 4) mn_b("kconw-4", "Give Short Govt. Bonds Instead"); } CANCEL(); }
    if (W("kcony") && corp_co(d, v[0])) { *title = "MAKE THE CONTRIBUTION?"; if (v[1] > 2) mn_t("%s give%s %s %lld %s, worth %s.", who, p < 0 ? "" : "s", d->co[v[0]].tick, v[2], corp_conwhat(v[1]), money(v[2] * d->ap[v[1] + 2])); else mn_t("%s give%s %s %s in %s.", who, p < 0 ? "" : "s", d->co[v[0]].tick, money(v[2] * 100), corp_conwhat(v[1])); corp_yes("kcony", "Yes"); return 1; }

    /* offerings */
    if (W("koffn")) { int b = corp_buyer(d, v[0]); T("%s STOCK OFFERING: %s", v[0] == 1 ? "PUBLIC" : "PRIVATE", c->tick); mn_t("New shares of %s are sold to %s at %s each.", c->tick, b == -1 ? "you" : b >= 0 ? d->co[b].tick : v[0] == 3 ? "an outside investor" : "the public", money(dsr_offprice(c, v[0] == 3))); if (v[0] == 3) mn_t("An outside investor pays 95%% of the market price."); mn_t(" "); mn_t("How much should it raise? The most: %s.", money(corp_offmost(d, v[0]) * 100)); mn_t("One offering a year is allowed.");
        mn_type("koffn", "How many dollars? "); corp_pcts("koffn", "the most", 25, 50, 100); if (v[0] > 1) for (int j = 0, k = 0; j < d->n && k < 12; j++) if (j != b && corp_buyer(d, j + 10) == j) { snprintf(w, sizeof w, "kofc-%s", d->co[j].tick); mn_b(w, "Let %s Buy Them", d->co[j].tick); k++; } CANCEL(); }
    if (W("koffy")) { int b = corp_buyer(d, v[0]); long long px = dsr_offprice(c, v[0] == 3), q = v[1] * 100 / px, mine = c->held + (b == -1 ? q : 0); *title = "COMPLETE THE OFFERING?"; mn_t("%s sells %lld new shares at %s, %s in all.", c->tick, q, money(px), money(q * px)); mn_t("Buyer: %s.", b == -1 ? "you" : b >= 0 ? d->co[b].tick : v[0] == 3 ? "an outside investor" : "the public"); mn_t("You held %lld%% of the company. You will hold %lld%%.", c->shares ? c->held * 100 / c->shares : 0, mine * 100 / (c->shares + q)); corp_yes("koffy", "Yes, Sell Them"); return 1; }

    /* bonds */
    if (W("kbonn")) { long long most = dsr_bondmost(c); T("ISSUE BONDS: %s", c->tick); mn_t("%s is rated %s. The prime rate is %s%%.", c->name, dsr_rating(c), money(d->rate)); mn_t(" "); mn_t("A smaller issue gets a better rate:"); for (int k = 25; k <= 100; k += k == 25 ? 25 : 50) mn_t("%s at %s%%", money(most * k / 100), money(dsr_bondquote(d, c, most * k / 100))); mn_t(" "); mn_t("The most: %s. The fee is %lld.%lld%%.", money(most), d->fee / 10, d->fee % 10);
        mn_type("kbonn", "How many dollars? "); mn_b("kbonn-0", "The least: %s", money(d->step / 2)); corp_pcts("kbonn", "the most", 25, 50, 100); CANCEL(); }
    if (W("kbony")) { long long face = v[0] * 100, q = dsr_bondquote(d, c, face); T("ISSUE THESE BONDS? %s", c->tick); mn_t("%s of bonds at %s%%. Interest: %s a year.", money(face), money(q), money(face * q / 10000)); mn_t("Fee: %s. The rest goes to %s in cash.", money(face * d->fee / 1000), c->tick);
        if (c->lby >= 0 && c->lent > 0) { mn_t(" "); mn_t("It owes %s to %s. Should the money repay it? The bank takes a 2%% penalty.", money(c->lent), d->co[c->lby].tick); mn_b("kbony-0", "Yes, Repay Nothing"); mn_b("kbony-50", "Yes, Repay Half"); mn_b("kbony-100", "Yes, Repay All It Can"); } else mn_b("kbony-0", "Yes, Issue Them"); mn_b("report-off", "No"); return 1; }
    if (W("kret")) { T("RETIRE BONDS: %s", c->tick); mn_t("%s has %s of bonds out, at %s%%.", c->name, money(c->bonds), money(c->coupon)); mn_t("They can be called in at %lld%% of face value,", dsr_callpx(d, i)); mn_t("or bought on the market at %lld%% and a fee.", dsr_bondpx(d, c)); mn_t("%s has %s in cash.", c->tick, money(c->cash)); mn_b("kretc", "Call Them In"); mn_b("kretm", "Buy on the Market"); CANCEL(); }
    if (W("kretn")) { T("%s: %s", v[0] ? "CALL BONDS IN" : "BUY BONDS BACK", c->tick); mn_t("What percentage of the bonds?"); mn_t("All of them would cost %s.", money(dsr_retcost(d, i, v[0] == 1, 100))); mn_t("%s has %s in cash.", c->tick, money(c->cash)); mn_type("kretn", "Type a percentage: "); corp_pcts("kretn", "the bonds", 25, 50, 100); CANCEL(); }
    if (W("krety")) { T("RETIRE THESE BONDS? %s", c->tick); mn_t("%s %s %s of its bonds for %s.", c->tick, v[0] ? "calls in" : "buys back", money(dsr_retface(d, i, v[0] == 1, (int)v[1])), money(dsr_retcost(d, i, v[0] == 1, (int)v[1]))); corp_yes("krety", "Yes"); return 1; }

    /* banks */
    if (W("kcalln") && corp_co(d, v[0])) { const DsrCo *q = &d->co[v[0]]; T("CALL IN THE LOAN TO %s", q->tick); mn_t("%s owes %s, and has %s in cash.", q->name, money(q->lent), money(q->cash)); mn_t("Its rating is %s.", dsr_rating(q)); mn_t(" "); mn_t("Call in what percentage of it? 1 to 50."); mn_type("kcalln", "Type a percentage: "); corp_pcts("kcalln", "the loan", 10, 25, 50); CANCEL(); }
    if (W("kloan")) { static const char *const nm[4] = {"BUSINESS", "CONSUMER", "MORTGAGE", "SUBPRIME"}; long long most = v[1] ? dsr_loancap(c, (int)v[0]) : c->loan[v[0] & 3]; T("%s %s LOANS: %s", v[1] ? "BUY" : "SELL", nm[v[0] & 3], c->tick); mn_t("%s holds %s of them.", c->name, money(c->loan[v[0] & 3])); mn_t(v[1] ? "It has room for %s more." : "It can sell %s.", money(most)); mn_type("kloann", "How many dollars? "); corp_pcts("kloann", v[1] ? "the room" : "them", 25, 50, 100); CANCEL(); }
    if (W("kbank")) { int own = p < 0 ? d->lender : d->co[p].lby; T("CHANGE BANK: %s", p < 0 ? "YOU" : who); if (own >= 0) mn_t("The bank now: %s, %s.", d->co[own].tick, d->co[own].name); mn_t("%s %s.", p < 0 ? "You owe" : "Its loan is", money(p < 0 ? d->debt : d->co[p].lent)); mn_t(" "); mn_t("Which bank instead?"); for (int j = 0, k = 0; j < d->n && k < 20; j++) if (d->co[j].kind == 1 && d->co[j].shares && j != own) { snprintf(w, sizeof w, "bank-%s", d->co[j].tick); mn_b(w, "%s, %.24s", d->co[j].tick, d->co[j].name); k++; } CANCEL(); }

    /* suits and rumors */
    if (W("ksuit")) { *title = "HARASSING LAWSUIT"; mn_t("%s will sue. Win or lose, the other side must spend as much to defend itself.", who); mn_t(" "); mn_t("Whom to sue? Pick one, or type a symbol."); int n = 0; if (i != p && c->kind != 3 && c->shares) { snprintf(w, sizeof w, "ksuit-%s", c->tick); mn_b(w, "%s, %.30s", c->tick, c->name); n++; }
        for (int j = 0; j < d->n && n < 8; j++) if (j != i && d->co[j].shares && d->co[j].kind != 3 && !strcmp(d->co[j].ind, c->ind)) { snprintf(w, sizeof w, "ksuit-%s", d->co[j].tick); mn_b(w, "%s, %.30s", d->co[j].tick, d->co[j].name); n++; }
        mn_type("ksuitsym", "Stock symbol: "); CANCEL(); }
    if (W("ksuitn") && corp_co(d, v[0])) { const DsrCo *t = &d->co[v[0]]; long long u = corp_suitunit(d); T("LAWSUIT AGAINST %s", t->tick); if (dsr_control(d, t)) { mn_t("You control %s yourself. Are you sure?", t->name); mn_t(" "); } mn_t("How much should be spent on it? From %s to %s.", money(u), money(5 * u)); mn_t("%s ha%s %s in cash.", who, p < 0 ? "ve" : "s", money(dsr_whocash(d, p))); mn_type("ksuitn", "How many dollars? "); for (int k = 1; k <= 5; k += 2) { snprintf(w, sizeof w, "ksuitn-%d", k); mn_b(w, "%s", money(k * u)); } CANCEL(); }
    if (W("ksuity") && corp_co(d, v[0])) { T("SUE %s?", d->co[v[0]].tick); mn_t("%s pay%s %s to the law firm. It is spent whatever the judge says.", who, p < 0 ? "" : "s", money(v[1] * 100)); mn_t("The suit runs three months. Until then no second one against the same company."); corp_yes("ksuity", "Yes, File It"); return 1; }
    if (W("krum")) { *title = "SPREAD RUMORS"; mn_t("About which company? Pick the one on the desk, or type a symbol."); mn_t(" "); mn_t("A rumor that is traced to you costs a fine, and too many ruin your name."); if (c->shares && c->kind != 3) { snprintf(w, sizeof w, "krum-%s", c->tick); mn_b(w, "%s, %.30s", c->tick, c->name); } mn_type("krumsym", "Stock symbol: "); CANCEL(); }
    if (W("krumy") && corp_co(d, v[0])) { T("A RUMOR ABOUT %s?", d->co[v[0]].tick); mn_t("You %s %s yourself. Its price would fall. Are you sure?", dsr_control(d, &d->co[v[0]]) ? "control" : "hold stock in", d->co[v[0]].name); corp_yes("krumy", "Yes, Spread It"); return 1; }

    /* management */
    if (W("kresy") || W("kely")) { int j = 0; while (j < d->n && !d->co[j].ceo) j++; int k = j < d->n ? j : i; T(r[1] == 'r' ? "RESIGN AS CEO OF %s?" : "LEAVE %s FOR %s?", d->co[k].tick, c->tick); mn_t("You lead %s now, for %s a year.", d->co[k].name, money(d->co[k].book * d->co[k].shares * 12 / 1000)); if (r[1] == 'e') mn_t("%s would pay you %s a year.", c->name, money(c->book * c->shares * 12 / 1000)); mn_t(" "); mn_t("Your years there count for bonuses and stock options. They are lost if you go."); corp_yes(r[1] == 'r' ? "kresy" : "kely", "Yes"); return 1; }
    if (W("kfirey")) { T("CHANGE THE MANAGERS OF %s?", c->tick); mn_t("The managers have contracts. Severance pay will cost the company %s.", money(dsr_severance(c))); mn_t("Nobody knows for half a year whether the new ones are better."); corp_yes("kfirey", "Yes, Change Them"); return 1; }
    if (W("kresn")) { T("RESTRUCTURE: %s", c->tick); mn_t("How much of its business should %s write off?", c->name); mn_t("Its business assets are %s.", money(dsr_opassets(d, i))); mn_t(" "); mn_t("Range: 1%% to 50%%. The board allows it once a year."); mn_type("kresn", "Type a percentage: "); CANCEL(); }
    if (W("kresty")) { T("RESTRUCTURE %s?", c->tick); mn_t("%lld%% of the business is written off. Book value falls from %s to %s a share.", v[0], money(c->book), money(c->book - c->book * v[0] / 100)); corp_yes("kresty", "Yes, Write It Off"); return 1; }
    if (W("krsvn")) { long long most = v[0] == 1 ? c->reserve : dsr_reserveroom(d, i); T(v[0] == 1 ? "INCREASE EARNINGS: %s" : "DECREASE EARNINGS: %s", c->tick); mn_t(v[0] == 1 ? "Money put aside in good quarters is added to this quarter's earnings." : "Some of this quarter's earnings are put aside for a bad quarter later."); mn_t(" "); mn_t("Put aside so far: %s.", money(c->reserve * c->shares)); mn_t("The most now: %s.", money(most * c->shares)); mn_type("krsvn", "How many dollars? "); corp_pcts("krsvn", "the most", 25, 50, 100); CANCEL(); }

    /* buy-backs and mergers */
    if (W("klbon")) { long long most = corp_lbomost(d, i); T("BUY BACK STOCK (LBO): %s", c->tick); mn_t("%s buys its own shares from the public at 25%% over the market: %s each.", c->tick, money(dsr_lbopay(c, 1))); mn_t("It has %s in cash. The rest is a bank loan.", money(c->cash)); mn_t(" "); mn_t("The most: %lld shares.", most); mn_type("klbon", "How many shares? "); corp_pcts("klbon", "the most", 25, 50, 100); CANCEL(); }
    if (W("klboy")) { long long pay = dsr_lbopay(c, v[0]), left = c->shares - v[0]; T("BUY BACK THESE SHARES? %s", c->tick); mn_t("%lld shares for %s, of which %s is borrowed.", v[0], money(pay), money(pay > c->cash ? pay - c->cash : 0)); if (left > 0) mn_t("You hold %lld%%. You will hold %lld%%.", c->held * 100 / c->shares, c->held * 100 / left); corp_yes("klboy", "Yes, Buy Them"); return 1; }
    if (W("kgrn") && corp_co(d, v[0])) { int a = (int)v[0]; T("GREENMAIL: %s", d->co[a].tick); mn_t("%s buys its own stock back from a rival at 25%% over the market: %s a share.", d->co[a].tick, money(dsr_lbopay(&d->co[a], 1))); mn_t("It has %s in cash.", money(d->co[a].cash)); mn_t(" "); mn_t("From whom?"); for (int h = 0, k = 0; h < d->n + DSR_BOTS && k < 20; h++) { long long q = dsr_greenhas(d, a, h); if (q > 0) { snprintf(w, sizeof w, "kgrn-%d", h); mn_b(w, "%s: %lld shares", dsr_greenname(d, h), q); k++; } } CANCEL(); }
    if (W("kgrnn") && corp_co(d, v[0])) { T("GREENMAIL: %s", d->co[v[0]].tick); mn_t("%s holds %lld shares.", dsr_greenname(d, (int)v[1]), dsr_greenhas(d, (int)v[0], (int)v[1])); mn_t("What percentage of them should be bought back?"); mn_type("kgrnn", "Type a percentage: "); corp_pcts("kgrnn", "the shares", 25, 50, 100); CANCEL(); }
    if (W("kgrny") && corp_co(d, v[0])) { int a = (int)v[0]; long long q = dsr_greenhas(d, a, (int)v[1]) * v[2] / 100; T("PAY GREENMAIL?"); mn_t("%s pays %s %s for %lld shares.", d->co[a].tick, dsr_greenname(d, (int)v[1]), money(dsr_lbopay(&d->co[a], q)), q); corp_yes("kgrny", "Yes, Pay"); return 1; }
    if (!strcmp(r, "merge") || !strcmp(r, "kmsym") || !strcmp(r, "kmnew")) { int a = strcmp(r, "kmnew") ? dsr_actor(d) : -1;      /* kmnew: from the menu of the company on the desk, which makes the offer itself */
        if (a < 0 || r[0] == 'k') { int by = a >= 0 ? a : i; *title = "MERGER"; if (!dsr_control(d, &d->co[by])) mn_t("Select a company you control first. It makes the offer."); else { mn_t("%s makes the offer.", d->co[by].name); mn_t("Which company should it take over? Type its symbol."); mn_type("mergesym", "Stock symbol: "); } mn_b("report-corps", "My Corporations"); CANCEL(); }
        T("MERGER REVIEW: %s TAKES %s", d->co[a].tick, c->tick); const char *bar = dsr_mergewhy(d, a, i, 30); int s = dsr_mergeshare(d, a, i); mn_t("Fees: %s, part due even if it fails.", money(dsr_mergefee(d, i))); mn_t(" ");
        if (bar) mn_t("%s", bar); else { mn_t("Yes votes expected, by premium:"); static const int pr[4] = {10, 25, 50, 100}; for (int k = 0; k < 4; k++) mn_t("   %d%%: %d%%", pr[k], dsr_mergevote(d, a, i, pr[k])); mn_t(" ");
            if (dsr_divneed(d, a, i, 100)) mn_t("Antitrust: %d%% of the %s industry. Assets may have to be sold.", s, c->ind); else if (s > dsr_mergelimit(d)) mn_t("Antitrust: %d%% of the %s industry is too much.", s, c->ind); else mn_t("Antitrust: no objection expected.");
            mn_b("merge-10", "Offer 10%% Premium"); mn_b("merge-25", "Offer 25%% Premium"); mn_b("merge-50", "Offer 50%% Premium"); mn_b("merge-100", "Offer 100%% Premium"); mn_type("mergetyp", "Type a premium, 5 to 100: "); }
        mn_b("report-kmsym", "Another Target"); CANCEL(); }
    if (W("kmdiv")) { int a = dsr_actor(d); if (a < 0) return 0; T("GOVERNMENT RULING: %s AND %s", d->co[a].tick, c->tick); mn_t("The holders have said yes. Together the two would have %d%% of the %s industry.", dsr_mergeshare(d, a, i), c->ind); mn_t("The government allows %d%%. It approves only if the part above that is sold.", dsr_mergelimit(d)); mn_t(" "); mn_t("To be sold: business assets of %s, at 95%% of cost.", money(dsr_divneed(d, a, i, (int)v[0]))); mn_t("If you refuse, there is no merger, and 80%% of the fees are due: %s.", money(dsr_mergefee(d, i) * 80 / 100)); mn_b("kmdivy", "Agree, and Merge"); mn_b("kmdivn", "Refuse"); return 1; }
    if (W("kmergey")) { int a = dsr_actor(d); if (a < 0) return 0; T("MAKE THE OFFER? %s TAKES %s", d->co[a].tick, c->tick); mn_t("%s offers holders of %s a premium of %lld%% over %s.", d->co[a].tick, c->tick, v[0], money(c->price)); mn_t("Fees: %s, part due even if it fails.", money(dsr_mergefee(d, i))); mn_t("Yes votes expected: %d%%. More than half are needed.", dsr_mergevote(d, a, i, (int)v[0])); if (dsr_divneed(d, a, i, (int)v[0])) mn_t("The government may ask for a sale of assets: %d%% of the industry.", dsr_mergeshare(d, a, i)); else if (dsr_mergeshare(d, a, i) > dsr_mergelimit(d)) mn_t("The government is likely to stop it: %d%% of the industry.", dsr_mergeshare(d, a, i));
        for (int k = 0; k < DSR_NOPT; k++) if (d->opt[k].on && d->opt[k].co == i) { mn_t("Your options on %s are settled in cash if it goes through.", c->tick); break; } corp_yes("kmergey", "Yes, Offer It"); return 1; }
    return 0;
#undef W
#undef T
#undef CANCEL
}
/* what the Management window says about this company, or about your own post when you are the active entity */
static int corp_notes(const Dsr *d, char out[8][128]) {
    const DsrCo *c = &d->co[d->pick]; int n = 0, ceo = -1, best = -1; for (int j = 0; j < d->n; j++) { const DsrCo *m = &d->co[j]; if (m->ceo) ceo = j; if (m->shares && dsr_control(d, m) && (best < 0 || m->book * m->shares > d->co[best].book * d->co[best].shares)) best = j; }
#define PAY(j) money(d->co[j].book * d->co[j].shares * 12 / 1000)
#define N(...) do { if (n < 8) snprintf(out[n++], 128, __VA_ARGS__); } while (0)
    if (!d->who && !dsr_control(d, c)) N("%s is not controlled by you. It takes 20%% and more than anyone.", c->tick);
    if (ceo >= 0) N("You are chief executive of %s, for %s a year.", d->co[ceo].tick, PAY(ceo)); else N("You are not the chief executive of any company.");
    if (best >= 0 && best != ceo) N("Of the companies you control, %s would pay you most: %s a year.", d->co[best].tick, PAY(best));
    if (ceo >= 0 && dsr_public(&d->co[ceo]) <= 0) N("%s is not listed, so it can grant you no stock options.", d->co[ceo].tick);
    if (ceo >= 0) N("Your pay is taxed as ordinary income.");
    if (!d->who && dsr_control(d, c) && c->kind != 3) { int m = dsr_divmax(d, c); N("It can afford a dividend of up to %d.%02d a share.", m / 100, m % 100); if (dsr_weak(c)) N("Its credit is weak. That limits dividends, bonds and buy-backs."); if (d->month < d->rs_at[d->pick] + 12) N("It restructured within the last year."); }
#undef PAY
#undef N
    return n; }
