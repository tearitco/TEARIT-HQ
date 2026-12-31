/* dsr_corpop.h - the buttons behind dsr_corp.h: what each one opens, what it refuses, and the row its Yes writes. Included once by dsr_op.c.
 * A button that used to act at once now opens a window that asks for the amount, then one that says what will happen; only that one's Yes writes the row. */
#include <ctype.h>
#include "dsr_corpwin.h"
static const char *const NEEDC = "You need control: 20% and more than anyone.";
#define GO(...) do { snprintf(row, cap, "REPORT|" __VA_ARGS__); return 1; } while (0)
#define NO(...) do { snprintf(no, sizeof no, __VA_ARGS__); *why = no; return 1; } while (0)
#define ROW(...) do { size_t l_ = (size_t)snprintf(row, cap, __VA_ARGS__); if (l_ < cap) snprintf(row + l_, cap - l_, "%s\nREPORT|kdone", strcmp(d->report, "kdone") ? "" : "\nREPORT|off"); return 1; } while (0)
#define IFNO(x) do { const char *w_ = (x); if (w_) NO("%s", w_); } while (0)
#define MNY(v) (long long)((v) / 100), (long long)((v) % 100)
/* a percentage typed or on a button; 0 = not one */
/* "0.6" or "0.6%" or ".6" or "1" as tenths of a percent; 0 = not one */
static long long hm_tenths(const char *t) { char b[24], *p = b; snprintf(b, sizeof b, "%s", t); b[strcspn(b, "%\r\n")] = 0; while (*p == ' ') p++; long long v = 0; int any = 0; while (*p >= '0' && *p <= '9' && v < 1000) { v = v * 10 + (*p++ - '0'); any = 1; } v *= 10; if (*p == '.') { p++; if (*p >= '0' && *p <= '9') { v += *p++ - '0'; any = 1; } while (*p == '0') p++; } while (*p == ' ') p++; return any && !*p ? v : 0; }
static int corp_pct(const char *t, int most) { char b[24]; snprintf(b, sizeof b, "%s", t); b[strcspn(b, "%")] = 0; long long v = dsr_typedval(b); return v >= 1 && v <= most ? (int)v : 0; }
static int corp_sym(const Dsr *d, const char *t) { char s[12]; int n = 0; for (; *t && n < 11; t++) if (*t > ' ' && *t < 127) s[n++] = (char)(*t >= 'a' && *t <= 'z' ? *t - 32 : *t); s[n] = 0; int j = n ? dsr_find(d, s) : -1; return corp_co(d, j) ? j : -1; }

#define IS(s) !strcmp(verb, s)
#define PRE(s) !strncmp(verb, s, sizeof(s) - 1)
#define ARG(s) (verb + sizeof(s) - 1)
#include "dsr_howmany.h"
#include "dsr_cotrop.h"
#include "dsr_suitop.h"
static int corp_verb(Dsr *d, const char *verb, const char *typed, char *row, size_t cap, const char **why) {
    static char no[128]; int i = d->pick, p = dsr_payer(d); DsrCo *c = &d->co[i]; int ctl = dsr_control(d, c); long long v[3], u[3];
#define ON(s) do { if (!corp_rep(d->report, s, v)) NO("There is nothing to answer here."); } while (0)
    if (ct_verb(d, verb, typed, row, cap, why) || at_verb(d, verb, typed, row, cap, why)) return 1;

    /* extraordinary dividend */
    if (IS("fin-xdiv")) { if (!ctl) NO("%s", NEEDC); IFNO(dsr_xdivwhy(d, i)); GO("kxdiv"); }
    if (PRE("kxdivn")) { if (!ctl) NO("%s", NEEDC); IFNO(dsr_xdivwhy(d, i)); long long most = dsr_xdivmax(c), a = verb[6] ? most * atoi(verb + 7) / 100 : dsr_typeddol(typed) * 100;
        if (a <= 0) NO("Type the whole sum to pay out, in dollars."); if (a > most) NO("The most it can pay out is %lld.%02lld.", MNY(most)); if (a < c->shares) NO("That is less than a cent a share."); GO("kxdivyq%lld", a / 100); }
    if (IS("kxdivy")) { ON("kxdivy"); if (!ctl) NO("%s", NEEDC); IFNO(dsr_xdivwhy(d, i)); if (v[0] < 1 || v[0] * 100 > dsr_xdivmax(c)) NO("The company no longer has that much to pay out."); ROW("XDIVT|%s|%lld", c->tick, v[0] * 100 / c->shares * c->shares); }

    /* business assets */
    if (IS("buy-assets") || PRE("kass-") || IS("kassym") || PRE("kassn") || IS("kassy")) {
        if (!ctl) NO("Pick a company you control to buy the assets."); if (c->kind) NO("Banks and insurers may not buy business assets."); if (c->asset_month == d->month) NO("That company has dealt in assets this month.");
        if (IS("buy-assets")) GO("kass");
        if (PRE("kass-") || IS("kassym")) { int j = corp_sym(d, verb[4] == '-' ? ARG("kass-") : typed); if (j < 0) NO("There is no company with that symbol."); IFNO(dsr_sellwhy(d, i, j)); GO("kassnq%d", j); }
        ON(IS("kassy") ? "kassy" : "kassn"); int j = (int)v[0]; if (!corp_co(d, j)) NO("There is nothing to answer here."); IFNO(dsr_sellwhy(d, i, j));
        long long most = dsr_assetmax(d, j) / 100, a = IS("kassy") ? v[1] : verb[5] ? most * atoi(verb + 6) / 100 : dsr_typeddol(typed);
        if (a <= 0) NO("Type the cost of the assets you want, in dollars."); if (a > most) NO("%s will sell at most %lld.00 of assets.", d->co[j].tick, most); if (a * 95 > c->cash) NO("%s has only %lld.%02lld in cash.", c->tick, MNY(c->cash));
        if (dsr_asharepct(d, i, j, a * 100) > dsr_trustlimit(d, i, j, dsr_share(d, i))) NO("The government would stop it: too much of one industry in one company.");
        if (IS("kassy")) ROW("ASSETB|%s|%s|%lld", c->tick, d->co[j].tick, a * 100); GO("kassyq%dq%lld", j, a); }

    /* closing a company */
    if (IS("fin-liquidate")) { if (!ctl) NO("%s", NEEDC); IFNO(corp_liqwhy(d, i)); ROW("LIQ2|%s|1", c->tick); }
    if (IS("fin-taxfree") || IS("ktfy")) { int a = dsr_parent(d, i); if (a < 0) NO("It must be wholly owned by a company of yours in its industry. Use Taxable Liquidation."); IFNO(dsr_tfwhy(d, a, i)); if (verb[0] == 'f') GO("ktfy"); ON("ktfy"); ROW("TFLIQ2|%s|1", c->tick); }
    if (IS("fin-spin") || PRE("kspin-") || PRE("kspinn") || IS("kspiny")) {
        if (!ctl) NO("%s", NEEDC); if (dsr_spinsub(d, i) < 0) NO("It owns no stock in a subsidiary to spin off.");
        if (IS("fin-spin")) GO("kspin");
        if (PRE("kspin-")) { int j = corp_sym(d, ARG("kspin-")); if (j < 0 || c->own[j] <= 0) NO("It holds none of that stock."); GO("kspinnq%d", j); }
        ON(IS("kspiny") ? "kspiny" : "kspinn"); int j = (int)v[0], pct = IS("kspiny") ? (int)v[1] : verb[6] ? atoi(verb + 7) : corp_pct(typed, 100);
        if (!corp_co(d, j) || c->own[j] <= 0) NO("It holds none of that stock."); if (pct < 1 || pct > 100) NO("Type a percentage from 1 to 100."); if (c->own[j] * pct / 100 < 1) NO("That is less than one share.");
        if (d->co[j].price * (c->own[j] * pct / 100) / c->shares >= c->book && c->book > 1) NO("Regulators block it: too little would be left in %s.", c->tick);
        if (IS("kspiny")) ROW("SPIN2|%s|%s|%d", c->tick, d->co[j].tick, pct); GO("kspinyq%dq%d", j, pct); }

    /* new companies, and capital for those wholly owned */
    if (PRE("newind-") || PRE("newcap") || IS("newname")) {
        IFNO(corp_startwhy(d));
        if (IS("newind-" DSR_HOLDCO)) { snprintf(row, cap, "HOLDCO|1"); return 1; }
        if (PRE("newind-")) return 0;
        if (!d->nw_ind[0]) NO("Choose an industry first.");
        long long have = dsr_whocash(d, p), least = dsr_startleast(d);
        if (PRE("newcap")) { long long a = !verb[6] ? dsr_typeddol(typed) * 100 : atoi(verb + 7) ? have * atoi(verb + 7) / 100 : least;
            if (!a) NO("Type a whole number of dollars."); if (a < least) NO("That is under the least this kind of company needs."); if (a > have) NO("Not enough cash to start a company that size."); snprintf(row, cap, "NCAP2|%lld", a); return 1; }
        char nm[48], sym[12] = ""; int n = 0, s = 0; const char *cm = strrchr(typed, ',');
        for (const char *q = typed; *q && q != cm && n < 47; q++) if (*q >= ' ' && *q < 127 && *q != '|' && *q != '$' && *q != '`' && (n || *q != ' ')) nm[n++] = *q;
        while (n && nm[n - 1] == ' ') n--;
        nm[n] = 0;
        if (cm) { for (const char *q = cm + 1; *q && s <= 5; q++) if (isalpha((unsigned char)*q)) sym[s++] = (char)toupper((unsigned char)*q); else if (*q != ' ') s = 6; if (s <= 5) sym[s] = 0; }
        if (!n) { corp_newname(d, sym, sizeof sym, nm, sizeof nm); s = 1; }
        if (!d->nw_cap) NO("Choose an industry and the capital first."); if (d->nw_cap > have) NO("You no longer have that much cash."); if (s < 1 || s > 5) NO("Add a comma and a symbol of one to five letters."); if (dsr_find(d, sym) >= 0) NO("Another company has that symbol.");
        snprintf(row, cap, "START2|%s|%lld|%d|%s|%s|%s", dsr_whoname(d, p), d->nw_cap, d->nw_kind, d->nw_ind, sym, nm); return 1; }
    if (IS("fin-contrib") || PRE("kcon-") || PRE("kconw-") || PRE("kconn") || IS("kcony")) {
        if (IS("fin-contrib")) { int any = 0; for (int j = 0; j < d->n; j++) any |= dsr_wholly(d, p, j); if (!any) NO(p < 0 ? "You own no company outright. Capital goes only into a company that is all yours." : "%s owns no company outright. To put in your own money, press Select Player first.", dsr_whoname(d, p)); GO("kcon"); }
        if (PRE("kcon-")) { int j = corp_sym(d, ARG("kcon-")); if (j < 0 || !dsr_wholly(d, p, j)) NO("Capital goes only into a company that is wholly owned."); GO("kconnq%dq1", j); }
        ON(IS("kcony") ? "kcony" : "kconn"); int j = (int)v[0]; long long w = v[1]; if (!corp_co(d, j) || !dsr_wholly(d, p, j)) NO("Capital goes only into a company that is wholly owned.");
        if (PRE("kconw-")) w = atoi(ARG("kconw-"));
        if (w == 2 && (p < 0 || d->co[p].kind || d->co[j].kind || (!dsr_isholdco(&d->co[j]) && strcmp(d->co[p].ind, d->co[j].ind)))) NO("Business assets go only from a company to a subsidiary in the same industry.");
        if (w < 1 || w > 4 || (w > 2 && p >= 0)) NO("That cannot be given."); long long most = corp_conmost(d, p, w); if (most < 1) NO("There is none of that to give.");
        if (PRE("kconw-")) GO("kconnq%dq%lld", j, w);
        long long a = IS("kcony") ? v[2] : verb[5] ? most * atoi(verb + 6) / 100 : dsr_typeddol(typed); if (a < 1) NO("Type a whole number."); if (a > most) NO("At most %lld can be given.", most);
        if ((w > 2 ? a * d->ap[w + 2] : a * 100) < d->co[j].shares) NO("That is less than a cent a share.");
        if (IS("kcony")) ROW("CONTR2|%s|%s|%c|%lld", dsr_whoname(d, p), d->co[j].tick, " CALS"[w], w > 2 ? a : a * 100); GO("kconyq%dq%lldq%lld", j, w, a); }

    /* stock offerings */
    if (PRE("offer-") || PRE("kofc-") || PRE("koffn") || IS("koffy")) {
        if (!ctl) NO("%s", NEEDC); long long b = IS("offer-ipo") ? 1 : IS("offer-you") ? 2 : IS("offer-out") ? 3 : 0;
        if (PRE("kofc-")) { int j = corp_sym(d, ARG("kofc-")); b = j < 0 ? 0 : j + 10; }
        if (PRE("koff")) { ON(IS("koffy") ? "koffy" : "koffn"); b = v[0]; }
        int w = corp_buyer(d, b); if (w == -9) NO("The buyer must be you or an ordinary company you control."); IFNO(dsr_offwhy(d, i, b == 1));
        long long most = corp_offmost(d, b), px = dsr_offprice(c, b == 3); if (most * 100 < px) NO("There is no money for even one share.");
        if (!PRE("koff")) GO("koffnq%lld", b);
        long long a = IS("koffy") ? v[1] : verb[5] ? most * atoi(verb + 6) / 100 : dsr_typeddol(typed); if (a < 1) NO("Type the sum to raise, in dollars."); if (a > most) NO("An offering of that size cannot be done. The most is %lld.00.", most); if (a * 100 < px) NO("One share costs more than the offering.");
        if (IS("koffy")) ROW("OFFER2|%s|%s|%lld", c->tick, b == 1 ? "pub" : b == 3 ? "out" : dsr_whoname(d, w), a * 100); GO("koffyq%lldq%lld", b, a); }

    /* bonds */
    if (IS("fin-bonds") || IS("fin-bonds-big") || PRE("kbonn") || PRE("kbony")) {
        if (!ctl) NO("%s", NEEDC); IFNO(dsr_bondwhy(d, i)); if (verb[0] == 'f') GO("kbonn");
        long long most = dsr_bondmost(c) / 100, least = d->step / 200;
        if (PRE("kbonn")) { long long a = !verb[5] ? dsr_typeddol(typed) : atoi(verb + 6) ? most * atoi(verb + 6) / 100 : least; if (a < 1) NO("Type the size of the issue, in dollars."); if (a < least) NO("The brokers will not handle an issue under %lld.00.", least); if (a > most) NO("The most it can borrow this way is %lld.00.", most); GO("kbonyq%lld", a); }
        ON("kbony"); if (v[0] < least || v[0] > most) NO("The terms have changed. Start again."); long long face = v[0] * 100, room = (face - face * d->fee / 1000) * 100 / 102, rep = c->lby < 0 ? 0 : (c->lent < room ? c->lent : room) * atoi(ARG("kbony-")) / 100;
        ROW("ISSUE2|%s|%lld|%lld|%lld", c->tick, face, dsr_bondquote(d, c, face), rep); }
    if (IS("fin-bondcall") || IS("kretc") || IS("kretm") || PRE("kretn") || IS("krety")) {
        if (!ctl) NO("%s", NEEDC); if (!c->bonds) NO("This company has no bond issue outstanding.");
        if (IS("fin-bondcall")) { const char *w1 = dsr_retwhy(d, i, 1, 0), *w2 = dsr_retwhy(d, i, 0, 0); if (w1 && w2) NO("%s", w1); GO("kret"); }
        if (IS("kretc") || IS("kretm")) { IFNO(dsr_retwhy(d, i, verb[4] == 'c', 0)); GO("kretnq%d", verb[4] == 'c'); }
        ON(IS("krety") ? "krety" : "kretn"); int pct = IS("krety") ? (int)v[1] : verb[5] ? atoi(verb + 6) : corp_pct(typed, 100); if (pct < 1 || pct > 100) NO("Type a percentage from 1 to 100."); IFNO(dsr_retwhy(d, i, v[0] == 1, pct));
        if (IS("krety")) ROW("RETIRE2|%s|%c|%d", c->tick, v[0] == 1 ? 'C' : 'M', pct); GO("kretyq%lldq%d", v[0], pct); }

    /* another player: his or her loan from a bank of yours, and the advance to a company you took over */
    if (PRE("pl-C-") || PRE("pl-F-")) { int k = atoi(verb + 5) - 1; if (c->kind != 1 || !ctl) NO("You need to control a bank."); if (!dsr_borrows(d, i, k)) NO("That player does not borrow from this bank."); if (verb[3] == 'C') GO("kpcallq%d", k + 1);
        ROW("PFRZ|%s|%d|%d", c->tick, k + 1, !dsr_isiced(d, i, k)); }
    if (PRE("kpcall")) { ON("kpcall"); int k = (int)v[0] - 1, all = PRE("kpcallall"), pct = all ? 50 : verb[6] ? atoi(verb + 7) : corp_pct(typed, 50); if (c->kind != 1 || !ctl) NO("You need to control a bank."); if (!dsr_borrows(d, i, k)) NO("That player does not borrow from this bank."); if (pct < 1 || pct > 50) NO("Type a percentage from 1 to 50."); ROW("PCALL|%s|%d|%d|%d", c->tick, k + 1, pct, all); }
    if (IS("report-hmq3") && ctl && !c->adv && dsr_advfrom(d, i) >= 0) GO("kpadvq%d", dsr_advfrom(d, i) + 1);
    if (PRE("kpadv")) { ON("kpadv"); int k = (int)v[0] - 1; if (!ctl) NO("%s", NEEDC); if (k < 0 || k >= d->hum || k == d->seat || d->seats[k].c_adv[i] <= 0) NO("It owes that player nothing."); long long owes = d->seats[k].c_adv[i], most = owes < c->cash ? owes : c->cash, a = verb[5] ? most * atoi(verb + 6) / 100 : dsr_typeddol(typed) * 100;
        if (most <= 0) NO("It has no cash to repay with."); if (a < 1) NO("Type the amount in dollars."); if (a > most) NO("At most %lld.%02lld can be repaid now.", most / 100, most % 100); ROW("PADV|%s|%d|%lld", c->tick, k + 1, a); }

    /* banks */
    if (PRE("nl-") && verb[3] && verb[4] == '-') { int j = dsr_find(d, verb + 5); if (c->kind != 1 || !ctl) NO("You need to control a bank."); if (!corp_co(d, j) || d->co[j].kind) NO("There is no such borrower."); DsrCo *q = &d->co[j];
        if (verb[3] == 'B') { long long a = dsr_offered(q); if (q->lby == i) NO("The bank has that loan already."); if (a <= 0 || a > dsr_loancap(c, 0)) NO("The bank's loans can total ten times its own money at most."); snprintf(row, cap, "NLBUY|%s|%s", c->tick, q->tick); return 1; }
        if (q->lby != i) NO("That company is not a borrower of this bank.");
        if (verb[3] == 'C') { IFNO(dsr_callwhy(d, i, j)); GO("kcallnq%d", j); }
        return 0; }
    if (PRE("kcalln")) { ON("kcalln"); if (c->kind != 1 || !ctl) NO("You need to control a bank."); int j = (int)v[0], pct = verb[6] ? atoi(verb + 7) : corp_pct(typed, 50); if (!corp_co(d, j)) NO("There is no such borrower."); IFNO(dsr_callwhy(d, i, j)); if (pct < 1 || pct > 50) NO("Type a percentage from 1 to 50."); ROW("NLCALL|%s|%s|%d", c->tick, d->co[j].tick, pct); }
    if (IS("lfrz-1") || IS("lfrz-0")) { if (c->kind != 1 || !ctl) NO("You need to control a bank."); int n = 0; for (int j = 0; j < d->n; j++) n += d->co[j].lby == i && d->co[j].shares && !dsr_control(d, &d->co[j]) && d->co[j].frozen != (verb[5] == '1'); for (int k = 0; k < d->hum; k++) n += dsr_borrows(d, i, k) && dsr_isiced(d, i, k) != (verb[5] == '1'); if (!n) NO(verb[5] == '1' ? "No competing company has a loan here to freeze." : "No competing company's loan is frozen here."); ROW("NLFALL|%s|%c", c->tick, verb[5]); }
    if (PRE("loan-") && (verb[5] == 'b' || verb[5] == 's') && verb[6] == '-') { int k = atoi(verb + 7), buy = verb[5] == 'b'; if (!c->kind || c->kind == 3 || k < 1 || k > 3 || (c->kind == 2 && k != 3)) NO("That company does not hold loans of that kind."); if (!ctl) NO("%s", NEEDC);
        if (buy && dsr_loancap(c, k) < 100) NO(c->kind == 1 ? "The bank's loans can total ten times its own money at most." : "It can invest only its policy reserves, and they are all in use."); if (!buy && c->loan[k] < 100) NO("It has none of those loans to sell."); GO("kloanq%dq%d", k, buy); }
    if (PRE("kloann")) { ON("kloan"); int k = (int)v[0]; if (!c->kind || !ctl) NO("You need to control a bank."); if (k < 1 || k > 3 || (c->kind == 2 && k != 3)) NO("That company does not hold loans of that kind."); long long most = (v[1] ? dsr_loancap(c, k) : c->loan[k]) / 100, a = verb[6] ? most * atoi(verb + 7) / 100 : dsr_typeddol(typed);
        if (a < 1) NO("Type the amount in dollars."); if (a > most) NO("At most %lld.00 can be %s.", most, v[1] ? "bought" : "sold"); ROW("LOAN2|%s|%d|%s%lld", c->tick, k, v[1] ? "" : "-", a * 100); }
    if (IS("change-bank")) { int any = 0, own = p < 0 ? d->lender : d->co[p].lby; for (int j = 0; j < d->n; j++) any |= d->co[j].kind == 1 && d->co[j].shares > 0 && j != own; if (p >= 0 && own < 0) NO("%s has no bank loan, so it has no bank to change.", d->co[p].tick); if (!any) NO("There is no other bank to move to."); GO("kbank"); }
    if (PRE("bank-")) { int j = corp_sym(d, ARG("bank-")); if (j < 0 || d->co[j].kind != 1) NO("There is no such bank."); if (j == (p < 0 ? d->lender : d->co[p].lby)) NO("That is the bank it uses now.");
        if (p < 0) ROW("LENDER|%s", d->co[j].tick);
        if (d->co[p].lby < 0) NO("%s has no bank loan, so it has no bank to change.", d->co[p].tick); if (dsr_weak(&d->co[p])) NO("%s turns it down as too great a risk. It stays where it is.", d->co[j].tick); if (dsr_loancap(&d->co[j], 0) < d->co[p].lent) NO("%s has not the room for a loan that size. It stays where it is.", d->co[j].tick);
        ROW("COLEND|%s|%s", d->co[p].tick, d->co[j].tick); }

    /* suits and rumors: about any company, by symbol */
    if (IS("ot-lawsuit")) GO("ksuit");
    if (PRE("ksuit-") || IS("ksuitsym") || PRE("ksuitn") || IS("ksuity")) {
        int j; if (PRE("ksuit-") || IS("ksuitsym")) { j = corp_sym(d, verb[5] == '-' ? ARG("ksuit-") : typed); if (j < 0) NO("There is no company with that symbol."); } else { ON(IS("ksuity") ? "ksuity" : "ksuitn"); j = (int)v[0]; if (!corp_co(d, j)) NO("There is nothing to answer here."); }
        if (j == p) NO("A company cannot sue itself."); if (d->co[j].kind == 3) NO("A fund cannot be sued."); if (dsr_suitpending(d, p, j)) NO("%s against %s is still in court.", p < 0 ? "Your suit" : "Its suit", d->co[j].tick);
        if (d->rules >= 11 && dirt_suits(d, j)) NO("The judge dismisses it: another suit against %s is already in court.", d->co[j].tick); if (d->rules >= 11 && dirt_suits(d, -1) >= 10) NO("The judge dismisses it as being without merit: ten suits are running.");
        long long unit = corp_suitunit(d), have = dsr_whocash(d, p); if (PRE("ksuit-") || IS("ksuitsym")) GO("ksuitnq%d", j);
        long long a = IS("ksuity") ? v[1] * 100 : verb[6] ? unit * atoi(verb + 7) : dsr_typeddol(typed) * 100; if (a < unit || a > 5 * unit) NO("Type a fee from one to five times the smallest one."); if (a > have) NO("Not enough cash for the legal fees.");
        if (IS("ksuity")) ROW("SUE2|%s|%s|%lld", dsr_whoname(d, p), d->co[j].tick, a); GO("ksuityq%dq%lld", j, a / 100); }
    if (IS("rumor") || PRE("krum-") || IS("krumsym") || IS("krumy")) {
        if (d->rum_pend) NO("Too many ugly rumors lately. The media are not buying it."); if (d->rules < 11 && d->rum_at == d->month + 1) NO("Too many rumors lately. The media are not buying it."); if (d->years > 0 && d->month >= (d->years - 1) * 12LL) NO("Nobody listens to rumors in the last year of the game."); if (d->rules >= 11 ? d->karma > 9 : d->karma >= 6) NO("Your name is too bad on the Street. No reporter will take your call.");      /* over nine in the reference; six was OURS */
        if (IS("rumor")) GO("krum");
        int j; if (IS("krumy")) { ON("krumy"); j = (int)v[0]; } else j = corp_sym(d, verb[4] == '-' ? ARG("krum-") : typed); if (!corp_co(d, j)) NO("There is no company with that symbol."); if (d->co[j].kind == 3) NO("A rumor would do nothing to a fund.");
        if (!IS("krumy") && (dsr_control(d, &d->co[j]) || d->co[j].held)) GO("krumyq%d", j); ROW("RUMOR|%s", d->co[j].tick); }

    /* management */
    if (IS("mgt-resign") || IS("kresy")) { int j = 0; while (j < d->n && !d->co[j].ceo) j++; if (j == d->n) NO("You are not the chief executive of any company."); if (verb[0] == 'm') GO("kresy"); ON("kresy"); ROW("RESIGN|1"); }
    if (IS("mgt-elect") || IS("kely")) { if (!ctl) NO("The board turns you down. %s", NEEDC); if (c->ceo) NO("You are already the chief executive of %s.", c->tick); int j = 0; while (j < d->n && !d->co[j].ceo) j++; if (j < d->n && verb[0] == 'm') GO("kely"); if (verb[0] == 'k') { ON("kely"); ROW("MGT|%s|ceo|1", c->tick); } return 0; }
    /* the "how much?" windows: bonds, advances, stock offered (dsr_howmany.h) */
    if (IS("hmn") || PRE("hmp-") || IS("hmyes")) { int k = -1; long long n = 0; char t = 0; int sure = IS("hmyes"); if (!(sure ? sscanf(d->report, "hmc%dq%lld%c", &k, &n, &t) == 2 : sscanf(d->report, "hmq%d%c", &k, &t) == 1) || k < 0 || k > 7) NO("There is nothing to answer here.");
        IFNO(hm_why(d, k)); long long most = hm_most(d, k), least = hm_least(d, k); if (!sure) { n = verb[3] == '-' ? hm_pct(d, k, atoi(verb + 4)) : k == 7 ? hm_tenths(typed) : k == 4 ? dsr_typedval(typed) : dsr_typeddol(typed) * 100; if (k == 7 && (n < 2 || n > 10)) NO("Type a percentage from 0.2 to 1.0."); if (n < 1) NO("Type a whole number, 1 or more."); }
        if (most < least) NO("There is not enough cash for that now."); if (n > most) { if (k == 4) NO("The most now is %lld shares.", most); NO("The most now is %lld.%02lld.", MNY(most)); } if (n < least) NO("The least is %lld.%02lld.", MNY(least)); if (k == 7) ROW("AFEE|%s|%lld", c->tick, n); if (!sure) GO("hmc%dq%lld", k, n);
        if (k == 5) ROW("CASSET|%s|%lld", d->co[hm_actor(d)].tick, n); if (k == 6) ROW("OASSET|%s|%lld", c->tick, n);
        if (k < 2) ROW("CBOND|%s|%lld|%lld", c->tick, k ? -n : n, dsr_bondpx(d, c)); if (k == 4) ROW("OSTOCK|%s|%lld", c->tick, n); ROW("%s|%s|%lld", k == 2 ? "ADV" : "RECALL", c->tick, n); }
    if (IS("mgt-fire") || IS("kfirey")) { if (!ctl) NO("%s", NEEDC); IFNO(corp_firewhy(d, i)); if (verb[0] == 'm') GO("kfirey"); ON("kfirey"); ROW("FIRE2|%s|1", c->tick); }
    if (IS("mgt-restruct") || PRE("kresn") || IS("kresty")) { if (!ctl) NO("%s", NEEDC); IFNO(corp_reswhy(d, i)); if (verb[0] == 'm') GO("kresn"); if (PRE("kresn")) { int pct = corp_pct(typed, 50); if (!pct) NO("Type a percentage from 1 to 50."); GO("krestyq%d", pct); } ON("kresty"); if (v[0] < 1 || v[0] > 50) NO("Type a percentage from 1 to 50."); ROW("RESTRUCT|%s|%lld", c->tick, v[0]); }
    if (IS("ot-less") || IS("ot-more") || PRE("krsvn")) { if (!ctl) NO("%s", NEEDC); int more = IS("ot-more"); if (PRE("krsvn")) { ON("krsvn"); more = v[0] == 1; }
        long long most = more ? c->reserve : dsr_reserveroom(d, i); if (most <= 0) NO(more ? "There is no reserve to draw down." : "No more can be put aside this quarter."); if (!PRE("krsvn")) GO("krsvnq%d", more);
        long long a = verb[5] ? most * atoi(verb + 6) / 100 : dsr_typeddol(typed) * 100 / c->shares; if (a < 1) NO("That is less than a cent a share: type at least %lld.%02lld.", MNY(c->shares + 99)); if (a > most) NO("The most is %lld.%02lld.", MNY(most * c->shares)); ROW("RESERVE|%s|%s%lld", c->tick, more ? "-" : "", a); }

    /* buy-backs and mergers */
    if (IS("lbo") || PRE("klbon") || IS("klboy")) { if (!ctl) NO("%s", NEEDC); IFNO(dsr_lbo2why(d, i, 0)); long long most = corp_lbomost(d, i); if (most < 1) NO("The company cannot afford that."); if (IS("lbo")) GO("klbon"); if (IS("klboy")) ON("klboy");
        long long q = IS("klboy") ? v[0] : verb[5] ? most * atoi(verb + 6) / 100 : dsr_typedval(typed); if (q < 1) NO("Type a number of shares."); IFNO(dsr_lbo2why(d, i, q)); if (IS("klboy")) ROW("LBO2|%s|%lld", c->tick, q); GO("klboyq%lld", q); }
    if (IS("green") || PRE("kgrn-") || PRE("kgrnn") || IS("kgrny")) { int a = corp_greenco(d); if (a < 0) NO("Select a company you control first, then the other one.");
        if (IS("green")) { int any = 0; for (int h = 0; h < d->n + DSR_BOTS; h++) any |= dsr_greenhas(d, a, h) > 0; if (!any) NO("No rival holds stock of %s that it could buy back.", d->co[a].tick); GO("kgrnq%d", a); }
        if (PRE("kgrn-")) { ON("kgrn"); a = (int)v[0]; int h = atoi(ARG("kgrn-")); if (!corp_co(d, a) || !dsr_control(d, &d->co[a])) NO("%s", NEEDC); IFNO(dsr_green2why(d, a, h, 0)); GO("kgrnnq%dq%d", a, h); }
        ON(IS("kgrny") ? "kgrny" : "kgrnn"); a = (int)v[0]; int h = (int)v[1], pct = IS("kgrny") ? (int)v[2] : verb[5] ? atoi(verb + 6) : corp_pct(typed, 100); if (!corp_co(d, a) || !dsr_control(d, &d->co[a])) NO("%s", NEEDC); if (pct < 1 || pct > 100) NO("Type a percentage from 1 to 100."); IFNO(dsr_green2why(d, a, h, pct));
        if (IS("kgrny")) ROW("GREEN2|%s|%s|%d", d->co[a].tick, dsr_greenname(d, h), pct); GO("kgrnyq%dq%dq%d", a, h, pct); }
    if (IS("mergesym")) { int j = corp_sym(d, typed), a = strcmp(d->report, "kmnew") ? dsr_actor(d) : -1; if (a < 0 && dsr_control(d, &d->co[d->pick])) a = d->pick; if (a < 0) NO("Select a company you control first."); if (j < 0) NO("There is no company with that symbol."); if (j == a) NO("A company cannot merge with itself.");
        if (a == d->pick) snprintf(row, cap, "PICK|%s\nREPORT|off\nREPORT|merge", d->co[j].tick); else snprintf(row, cap, "PICK|%s\nPICK|%s\nREPORT|off\nREPORT|merge", d->co[a].tick, d->co[j].tick); return 1; }
    if (IS("kmdivy") || IS("kmdivn")) { ON("kmdiv"); int a = dsr_actor(d); if (a < 0 || !dsr_divneed(d, a, i, (int)v[0])) NO("There is nothing to answer here."); if (IS("kmdivn")) ROW("DIVM|%s|%s|%d|0", d->co[a].tick, c->tick, (int)v[0]); ROW("DIVM|%s|%s|%d|1\nOPTSET|%s", d->co[a].tick, c->tick, (int)v[0], c->tick); }
    if (PRE("merge-") || IS("mergetyp") || IS("kmergey")) { int a = dsr_actor(d); if (a < 0) NO("Select a company you control first, then the other one."); if (IS("kmergey")) ON("kmergey"); int pr = IS("kmergey") ? (int)v[0] : verb[5] == '-' ? atoi(verb + 6) : corp_pct(typed, 100);
        if (pr < 5 || pr > 100) NO("Type a premium from 5 to 100 percent."); IFNO(dsr_mergewhy(d, a, i, pr)); if (!IS("kmergey")) GO("kmergeyq%d", pr); if (dsr_divneed(d, a, i, pr)) GO("kmdivq%d", pr); ROW("MERGE|%s|%s|%d\nOPTSET|%s", d->co[a].tick, c->tick, pr, c->tick); }
    (void)u; return 0;
}

/* refusals that hold however a row came about: asked beside the halt, after every verb */
static const char *corp_bar(const Dsr *d, const char *row) {
    static char no[128]; char v[12] = "", a[12] = "", b[24] = ""; long long n = 0; if (sscanf(row, "%11[A-Z0-9]|%11[^|\r\n]|%23[^|\r\n]", v, a, b) < 2) return 0;
    int i = dsr_find(d, a), j = dsr_find(d, b); static const char *const many = "Nobody may hold more than 15 different stocks.";
    if ((!strcmp(v, "BUY") || !strcmp(v, "TBUY") || !strcmp(v, "STARTUP")) && (v[0] == 'S' || (i >= 0 && !d->co[i].held)) && dsr_nstocks(d, -1) >= DSR_MAXSTOCKS) return many;
    long long cq = 0; sscanf(row, "CTRD|%*[^|]|%*[^|]|%lld", &cq);
    if ((!strcmp(v, "CBUY") || cq > 0) && i >= 0 && j >= 0 && !d->co[i].own[j] && dsr_nstocks(d, i) >= DSR_MAXSTOCKS) return many;
    if (!strcmp(v, "OFFER2") && i >= 0 && strcmp(b, "pub") && strcmp(b, "out") && (j < 0 ? !d->co[i].held : !d->co[j].own[i]) && dsr_nstocks(d, j) >= DSR_MAXSTOCKS) return many;
    if ((!strcmp(v, "BUY") || !strcmp(v, "TBUY")) && i >= 0) { const char *t = dsr_trustbar(d, -1, i, atoll(b)); if (t) return t; }
    if (cq > 0 && i >= 0 && j >= 0) { const char *t = dsr_trustbar(d, i, j, cq); if (t) return t; }
    if (!strcmp(v, "SHORT") && i >= 0 && dsr_control(d, &d->co[i])) return "Insiders may not sell short: you control this company.";
    { int s = !strcmp(v, "SELL") || !strcmp(v, "TSELL") || !strcmp(v, "OSTOCK") ? i : !strcmp(v, "CSELL") || cq < 0 ? j : (!strcmp(v, "REPORT") && !strncmp(a, "asks", 4)) || (!strcmp(v, "ASK") && !strncmp(a, "sell", 4)) ? d->pick : -1;
      if (s >= 0 && d->co[s].born >= 0 && d->co[s].kind != 3 && dsr_public(&d->co[s]) <= 0) { snprintf(no, sizeof no, "%s is not publicly traded: a new company with no record. Try a private offering.", d->co[s].tick); return no; } }
    if (!strcmp(v, "PILOT") && i >= 0 && d->co[i].ceo) return "AutoPilot cannot run the company you head as chief executive.";
    if (sscanf(row, "MGT|%*[^|]|div|%lld", &n) == 1 && i >= 0 && n > d->co[i].div && n > dsr_divmax(d, &d->co[i])) {
        if (dsr_weak(&d->co[i]) && !d->co[i].div) return "Its credit is too poor to begin paying dividends.";
        int m = dsr_divmax(d, &d->co[i]); snprintf(no, sizeof no, "It can pay at most %d.%02d a share a year.", m / 100, m % 100); return no; }
    return 0; }
#undef GO
#undef NO
#undef ROW
#undef IFNO
#undef IS
#undef PRE
#undef ARG
#undef ON
