/* dsr_sheets.h - the reports of the DSR desk as full sheets (2026-12-29): even-width text in columns with PRINT, OK and, where a line is a company, its
 * symbol to press, as in the reference game. Included once by dsr_manager.c, after report_lines(). A sheet longer than the window comes in pages
 * (REPORT|name+2). Reports with no layout of their own here show the lines report_lines() writes. Figures come only from the replayed ledger. */
#define SH_MAX 240
static struct { char t[120], tick[12], act[32]; } sh[SH_MAX]; static int nsh, nhd, sh_buy; static char shd[4][120];
static void sh_row(const char *tick, const char *fmt, ...) {
    if (nsh >= SH_MAX) return;
    va_list a; va_start(a, fmt); vsnprintf(sh[nsh].t, sizeof sh[nsh].t, fmt, a); va_end(a); if (!sh[nsh].t[0]) strcpy(sh[nsh].t, " "); snprintf(sh[nsh].tick, sizeof sh[nsh].tick, "%s", tick); snprintf(sh[nsh].act, sizeof sh[nsh].act, "pick-%s", tick); nsh++;
}
static void sh_hd(const char *fmt, ...) { if (nhd >= 4) return; va_list a; va_start(a, fmt); vsnprintf(shd[nhd++], sizeof shd[0], fmt, a); va_end(a); }
static void sh_wrap(const char *lead, const char *fmt, ...) {      /* a sentence, broken at words */
    char s[600]; va_list a; va_start(a, fmt); vsnprintf(s, sizeof s, fmt, a); va_end(a);
    const char *p = s; int first = 1; while (*p) { int n = (int)strlen(p); if (n > 70) { n = 70; while (n > 1 && p[n] != ' ') n--; } sh_row("", "%s%.*s", first ? lead : lead[0] ? "   " : "", n, p); p += n; while (*p == ' ') p++; first = 0; }
}
static int sh_k;      /* 1 = this game's companies are small, so a sheet counts in thousands instead of millions */
static const char *shm(long long c) { return mil(sh_k ? c * 1000 : c); }
static const char *shu(void) { return sh_k ? "(thous.)" : "(millions)"; }
static const char *shpct(long long permille) { static char b[32][16]; static int k; k = (k + 1) & 31; snprintf(b[k], 16, "%s%lld.%lld%%", permille < 0 ? "-" : "", llabs(permille) / 10, llabs(permille) % 10); return b[k]; }
/* earnings a share in the quarter that ended `back` months ago; 0 = history too short */
static int sh_q(const DsrCo *c, int back, long long *e) { int i = c->nh - 1 - back; if (i - 3 < 0) return 0; *e = c->hb[i] - c->hb[i - 3] + c->div / 4; return 1; }
static const char *shq(int ok, long long v) { static char b[32][24]; static int k; k = (k + 1) & 31; snprintf(b[k], 24, "%s", ok ? money(v) : "-"); return b[k]; }
static long long sh_yield(const DsrCo *m) { return m->price ? m->div * 1000 / m->price : 0; }
static void sh_stockrow(const DsrCo *m, long long q, long long basis) { sh_row(m->tick, "%-24.24s %4lld%% %9s %6s %12s %12s", m->name, m->shares ? q * 100 / m->shares : 0, money(m->price), shpct(sh_yield(m)), shm(q * m->price), basis >= 0 ? shm(basis) : "-"); }

static void sh_box(const char *a, const char *b) {      /* the company in the middle of the diagram, centred under the line at column 38 */
    int w = (int)strlen(a), left; if ((int)strlen(b) > w) w = (int)strlen(b); if (w > 50) w = 50;
    left = 38 - (w + 4) / 2; char bar[60]; memset(bar, '-', sizeof bar); bar[w + 2] = 0;
    sh_row("", "%38s|", ""); sh_row("", "%*s+%s+", left, "", bar); sh_row("", "%*s| %-*.50s |", left, "", w, a); sh_row("", "%*s| %-*.50s |", left, "", w, b); sh_row("", "%*s+%s+", left, "", bar);
}

/* ---- the reports with the reference game's sections, columns and order (2026-12-29). A figure the game does not keep is left out, never made up. */
static void sh_go(const char *act, const char *label, const char *fmt, ...) {      /* a line whose button does something else than pick a company */
    char s[120]; va_list a; va_start(a, fmt); vsnprintf(s, sizeof s, fmt, a); va_end(a); int i = nsh; sh_row(label, "%s", s); if (i < nsh) snprintf(sh[i].act, sizeof sh[i].act, "%s", act);
}
static const char *sh_my(long long month) { static char b[32][24]; static int k; k = (k + 1) & 31; snprintf(b[k], sizeof b[k], "%lld/%lld", month % 12 + 1, 2027 + month / 12); return b[k]; }
static const char *shrate(long long hundredths) { static char b[32][24]; static int k; k = (k + 1) & 31; snprintf(b[k], sizeof b[k], "%s%%", money(hundredths)); return b[k]; }
static void sh_amt(const char *name, long long v) { sh_row("", "  %-40s %16s", name, shm(v)); }
static void sh_fig(const char *name, const char *fmt, ...) { char v[48]; va_list a; va_start(a, fmt); vsnprintf(v, sizeof v, fmt, a); va_end(a); sh_row("", "  %-40s %16s", name, v); }
static const char *sh_unit(void) { return sh_k ? "thousand" : "million"; }
/* the company that controls c by its own stock, or -1: you may control it only through that company */
static int sh_parent(const Dsr *d, const DsrCo *c) {
    int j = (int)(c - d->co), at = -1; long long top = c->held; for (int b = 0; b < DSR_BOTS; b++) if (c->bot[b] > top) top = c->bot[b];
    for (int i = 0; i < d->n; i++) if (i != j && d->co[i].shares && d->co[i].own[j] > top) { top = d->co[i].own[j]; at = i; }
    return at >= 0 && c->shares > 0 && top * 100 >= c->shares * 20 ? at : -1;
}
/* who controls it, as a code: a symbol, _P you, _H a rival player, or nothing */
static const char *sh_ctl(const Dsr *d, const DsrCo *c) { int p = sh_parent(d, c); const char *w = controller(d, c); return p >= 0 ? d->co[p].tick : !strcmp(w, "You") ? "_P" : !strncmp(w, "bot-", 4) || dsr_people(d, c) ? "_H" : ""; }
static void sh_ctlrow(const Dsr *d, const DsrCo *c, const char *lead) {
    int p = sh_parent(d, c); const char *w = controller(d, c);
    if (p >= 0) sh_row(d->co[p].tick, "%s%s (%s)", lead, d->co[p].name, d->co[p].tick); else sh_row("", "%s%s%s", lead, !strcmp(w, "-") ? "no one" : w, !strcmp(w, "You") && c->ceo ? " (you are chief executive)" : "");
}
/* earnings a share between two month ends of this game, dividends at today's rate added back; 0 = the history does not reach */
static int sh_per(const Dsr *d, const DsrCo *c, long long from, long long to, long long *e) {
    long long a = c->nh - 1 - (d->month - from), b = c->nh - 1 - (d->month - to); if (a < 0 || b <= a || b >= c->nh) return 0;
    *e = c->hb[b] - c->hb[a] + c->div * (to - from) / 12; return 1;
}
static long long sh_cooptval(const Dsr *d, int by) { long long v = 0; for (int j = 0; j < DSR_NCOPT; j++) if (d->copt[j].on && d->copt[j].by == by) v -= dsr_coval(d, j); return v; }

/* its bank loan: the standing one and what it drew under Financing */
static long long dsr_owes(const DsrCo *c) { return c->lent + c->drawn; }
static void sh_profile(const Dsr *d, const DsrCo *c, char *tt, size_t tl) {
    long long shs = c->shares > 0 ? c->shares : d->shares, eq = c->book * shs, loans = dsr_loans(c), owed = c->bonds + c->reserve + c->dep, spare = c->kind ? dsr_parked(d, c) : 0, hold = 0, opt = 0, e = 0;
    snprintf(tt, tl, "FINANCIAL PROFILE FOR %s (%s)", c->name, c->tick); sh_hd("(Amounts in %s, except per share amounts)", sh_k ? "thousands" : "millions");
    for (int j = 0; j < d->n; j++) hold += c->own[j] * d->co[j].price;
    for (int j = 0; j < DSR_NCOPT; j++) if (d->copt[j].on && &d->co[d->copt[j].by] == c) opt -= d->copt[j].mark;      /* as counted in its net worth */
    long long goods = 0; for (int k = 0; k < DSR_NA; k++) goods += d->cg[c - d->co][k] * d->ap[k]; goods += cb_value(d, (int)(c - d->co));
    sh_row("", "ASSETS:"); if (!c->kind) { long long cash = c->cash > 0 ? c->cash : 0; sh_amt("Free cash", cash); sh_amt("Business assets and equipment", owed + dsr_owes(c) + eq - cash - hold - opt - goods); if (goods) sh_amt("Goods and bonds owned", goods); }
    else { sh_amt("Free cash", c->cash > 0 ? c->cash : 0); sh_amt("Short-term investments", spare > 0 ? spare : 0); if (goods) sh_amt("Goods and bonds owned", goods); if (c->kind == 1) { sh_amt("Business loans", c->loan[0]); sh_amt("Consumer loans", c->loan[1]); sh_amt("Mortgage loans", c->loan[2]); } sh_amt("Subprime mortgages", c->loan[3]); }
    sh_amt("Stock in other companies", hold); if (!c->kind) sh_amt("Options: net value", opt); sh_row("", "  %-40s %16s", "", "----------------"); sh_amt("Total assets", owed + eq + (c->kind ? spare < 0 ? -spare : 0 : dsr_owes(c)));
    sh_row("", ""); sh_row("", "LIABILITIES AND EQUITY:");
    if (c->bonds) { char t[64]; snprintf(t, sizeof t, "Bonds at %s (price %lld) [2]", shrate(c->coupon), dsr_bondpx(d, c)); sh_amt(t, c->bonds); } else sh_amt("Bonds issued", 0);
    if (!c->kind) sh_amt("Bank loan", dsr_owes(c)); if (c->kind == 1) { sh_amt("Deposits", c->dep); } if (c->kind == 2) sh_amt("Insurance policy reserves", c->dep); if (c->kind) sh_amt("Owed to other banks", spare < 0 ? -spare : 0);
    sh_amt("Accrued income tax (paid monthly)", 0); sh_amt("Reserve for contingencies", c->reserve); if (c->adv) sh_amt("Owed to you as an advance", c->adv);
    sh_row("", "  %-40s %16s", "", "----------------"); sh_amt("Total liabilities [1]", owed + (c->kind ? 0 : dsr_owes(c)) + (c->kind && spare < 0 ? -spare : 0)); sh_amt("Net worth (equity)", eq);
    long long lo = c->price, hi = c->price; for (int i = c->nh > 12 ? c->nh - 12 : 0; i < c->nh; i++) { if (c->hl[i] < lo) lo = c->hl[i]; if (c->hh[i] > hi) hi = c->hh[i]; }
    sh_row("", ""); sh_row("", "STOCK AND EARNINGS DATA:"); sh_fig("Net worth a share", "%s", money(c->book)); sh_fig("Stock price now", "%s", money(c->price)); sh_fig("52-week high / low", "%s / %s", money(hi), money(lo)); sh_fig("Shares issued", "%lld", shs); sh_amt("Value of all shares", c->price * shs); sh_row("", "");
    long long end = d->month - d->month % 3, y = d->month / 12; int any = 0;
    for (long long k = y > 5 ? y - 5 : 0; k < y; k++) if (sh_per(d, c, k * 12, k * 12 + 12, &e)) { char t[48]; snprintf(t, sizeof t, "%lld earnings a share", 2027 + k); sh_fig(t, "%s", money(e)); any = 1; }
    if (end > y * 12 && sh_per(d, c, y * 12, end, &e)) { char t[48]; snprintf(t, sizeof t, "%lld earnings a share through quarter %lld", 2027 + y, (end - y * 12) / 3); sh_fig(t, "%s", money(e)); any = 1; }
    if (!any) sh_row("", "  No quarter has ended yet."); sh_row("", ""); sh_row("", "VARIOUS FINANCIAL RATIOS:");
    if (dsr_eps(c, 0, &e) && e > 0) sh_fig("Price to earnings, last 12 months", "%lld.%lld", c->price / e, c->price * 10 / e % 10); else sh_fig("Price to earnings, last 12 months", "-");
    sh_fig("Dividend yield", "%s", shpct(sh_yield(c))); { long long r = eq > 0 ? (owed + (c->kind ? 0 : c->lent) + c->drawn - c->reserve) * 100 / eq : 0; sh_fig("Debt to equity", "%s to 1", money(r)); } { long long r = 0; sh_fig("Return on equity", "%s", dsr_roe(c, &r) ? shpct(r) : "-"); }
    sh_row("", ""); sh_row("", "CREDIT INFO:"); sh_fig("Credit rating", "%s", dsr_rating(c)); sh_amt("Unused bank line of credit", dsr_coroom(d, c)); { char t[48]; snprintf(t, sizeof t, "Borrowing rate (prime is %s)", shrate(d->rate)); sh_fig(t, "%s", shrate(d->rate + dsr_spread(c))); }
    if (c->lby >= 0) sh_row(d->co[c->lby].tick, "  Lending bank: %s (%s)", d->co[c->lby].name, d->co[c->lby].tick);
    sh_row("", ""); sh_row("", "SETTINGS (whoever controls it can change these):"); sh_fig("Dividend a share, a year", "%s", money(c->div)); sh_fig("% of sales spent on marketing", "%d%%", c->prod); sh_fig("Growth rate (assets, sales)", "%d%%", c->growth);
    sh_row("", ""); sh_row("", "OTHER INFO:"); sh_fig("Industry group", "%s", c->ind[0] ? c->ind : "none"); sh_fig("Incorporated in", "%s", dsr_land[c->land]); sh_ctlrow(d, c, "  Controlled by: ");
    sh_fig("The public owns", "%lld%%", dsr_public(c) * 100 / shs); sh_amt("Tax losses carried forward", c->taxloss); sh_amt(c->ceo ? "Your pay as chief executive, a year" : "Pay a year, if you become its chief", c->book * c->shares * 12 / 1000);
    sh_fig("Today", "%s", longdate(d->month, d->day + 1)); sh_fig("Next earnings report", "%s", longdate((d->month / 3 + 1) * 3, 1));
    sh_row("", ""); sh_row("", "FOOTNOTES:");
    if (c->swleft) sh_wrap("[1] ", "It is in an interest rate swap on %s %s: it %s %s fixed, with %d months left.", shm(c->swn), sh_unit(), c->swlong ? "receives" : "pays", shrate(c->swfix), c->swleft); else sh_wrap("[1] ", "It is in no interest rate swap and has no debts besides these.");
    if (bo_on(d, (int)(c - d->co))) { int i = (int)(c - d->co); char when[80];      /* as in the reference: amount, due date, call price, public part, yield */
        if (bo_callable(d, i)) snprintf(when, sizeof when, "can be called now at %lld%% of face value", bo_callpx(d, i)); else snprintf(when, sizeof when, "can be called at 105%% of face value from %s", tr_when(d->bond_due[i] - 120));
        sh_wrap("[2] ", "It has issued %s bonds, face amount %s %s, due in %s. They %s. The public holds %s %s, you hold %s %s, companies hold %s %s. The price is %lld and the yield to maturity %s.", shrate(c->coupon), shm(c->bonds), sh_unit(), tr_when(d->bond_due[i]), when, shm(cb_free(d, i)), sh_unit(), shm(c->mybonds), sh_unit(), shm(cb_all(d, i)), sh_unit(), dsr_bondpx(d, c), shrate(bo_yield(d, i))); }
    else if (c->bonds) { long long px = dsr_bondpx(d, c); sh_wrap("[2] ", "Its bonds pay %s on a face amount of %s %s. The public holds %s %s, you hold %s %s, companies hold %s %s. At a price of %lld they yield %s. The company can call them in at %lld%s.", shrate(c->coupon), shm(c->bonds), sh_unit(), shm(c->bonds - c->mybonds - cb_all(d, (int)(c - d->co))), sh_unit(), shm(c->mybonds), sh_unit(), shm(cb_all(d, (int)(c - d->co))), sh_unit(), px, shrate(px ? c->coupon * 100 / px : 0), dsr_callpx(d, (int)(c - d->co)), d->bond_new[c - d->co] && d->month < d->bond_at[c - d->co] + 12 ? ", after their first year" : ""); }
}
/* your own statement: it adds up to the net worth on the desk */
static void sh_profile_you(const Dsr *d) {
    static Dsr t; long long stock = 0, adv = 0, goods = 0, gov = 0, pay = 0, sh = dsr_shortval(d), fm = dsr_fumargin(d);
    for (int i = 0; i < d->n; i++) { const DsrCo *c = &d->co[i]; stock += c->held * c->price; adv += c->adv; if (c->ceo && c->shares) pay += c->book * c->shares * 12 / 1000; }
    for (int k = 0; k < DSR_NA; k++) { if (k < 5) goods += d->ah[k] * d->ap[k]; else gov += d->ah[k] * d->ap[k]; }
    sh_hd("PERSONAL FINANCIAL STATEMENT  (Amounts in %s)", sh_k ? "thousands" : "millions");
    sh_row("", "ASSETS:"); sh_amt("Cash", d->cash); sh_amt("Stock portfolio", stock); sh_amt("Options long and short: net value", dsr_opts(d)); sh_amt("Government bonds (market value)", gov); sh_amt("Corporate bonds (market value)", dsr_bondval(d)); sh_amt("Physical commodities (spot)", goods); sh_amt("Advances to your companies", adv);
    sh_row("", "  %-40s %16s", "", "----------------"); sh_amt("Total assets", dsr_worth(d) + d->debt); sh_row("", ""); sh_row("", "LIABILITIES AND NET WORTH:"); sh_amt("Bank loan", d->debt); sh_row("", "  %-40s %16s", "", "----------------"); sh_amt("Net worth", dsr_worth(d));
    if (sh) sh_wrap("", "Your short sales are not counted above: %s %s is held in the margin account, the same as the stock you owe.", shm(sh), sh_unit()); if (fm) sh_wrap("", "Of your cash, %s %s is tied up as margin on futures.", shm(fm), sh_unit());
    sh_row("", ""); sh_row("", "CREDIT AND OTHER INFO:"); sh_amt("Unused bank line of credit", dsr_room(d)); sh_fig("Borrowing rate (prime)", "%s", shrate(d->rate)); if (d->lender >= 0) sh_row(d->co[d->lender].tick, "  Lending bank: %s (%s)", d->co[d->lender].name, d->co[d->lender].tick);
    if (d->gov[0]) { char w[48]; t = *d; long long tax = dsr_incometax(&t); sh_amt("Taxable pay and interest this year", d->wage + d->intr); sh_amt("Dividends this year", d->qdiv); sh_amt("Gains this year, short term", d->st); sh_amt("Gains this year, long term", d->lt); sh_amt("Income tax prepaid this year", d->prepaid);
        snprintf(w, sizeof w, "Income tax so far (due 1/1/%lld)", 2027 + d->month / 12 + 1); sh_amt(w, tax); }
    sh_amt("Your pay as chief executive, a year", pay); if (d->max_moves > 0) sh_fig("Transactions left this turn", "%lld", d->max_moves > d->moves ? d->max_moves - d->moves : 0); sh_fig("Today", "%s", longdate(d->month, d->day + 1));
}
static void sh_credit(const Dsr *d, const DsrCo *c, char *tt, size_t tl) {
    if (d->who) { snprintf(tt, tl, "CREDIT INFO FOR YOU"); if (d->lender >= 0) sh_row(d->co[d->lender].tick, "Your bank is %s (%s).", d->co[d->lender].name, d->co[d->lender].tick);
        sh_wrap("", "Your interest rate on bank loans is the prime rate, at present %s. You owe %s %s.", shrate(d->rate), shm(d->debt), sh_unit()); sh_row("", ""); sh_wrap("", "Your unused line of credit is %s %s.", shm(dsr_room(d)), sh_unit()); sh_row("", ""); sh_wrap("", "(The line follows your net worth: at most %lld%% of it can be borrowed.)", d->limit); return; }
    snprintf(tt, tl, "CREDIT INFO FOR %s", c->name); sh_wrap("", "%s has a credit rating of %s at present.", c->name, dsr_rating(c)); sh_row("", "");
    if (c->lby >= 0) sh_row(d->co[c->lby].tick, "Its bank is %s (%s).", d->co[c->lby].name, d->co[c->lby].tick); sh_wrap("", "Its interest rate on bank loans at present is %s. It has borrowed %s %s.", shrate(d->rate + dsr_spread(c)), shm(dsr_owes(c)), sh_unit());
    sh_row("", ""); if (c->frozen) sh_wrap("", "Its bank has frozen its line of credit."); else sh_wrap("", "Its unused line of credit is %s %s.", shm(dsr_coroom(d, c)), sh_unit()); sh_row("", ""); sh_wrap("", "(Taking on more debt may lower its credit rating.)");
}
/* homes started a year, in thousands. The reference lists the figure. OURS: how it is reckoned: 1.5 million at a 6% long rate and no growth, 120 thousand
   fewer for each point the long rate is above that, 60 thousand more for each point of growth. It is a reading only: nothing in the game acts on it. */
static long long dsr_houses(const Dsr *d) { return dsr_clamp(1500 - (dsr_longy(d) - 600) * 120 / 100 + d->growth * 60 / 100, 400, 2600); }
static void sh_econ(const Dsr *d) {
    int any = 0; sh_fig("Growth rate of the economy (GDP)", "%s", shrate(d->growth)); sh_fig("Housing starts, homes a year", "%lld,%03lld,000", dsr_houses(d) / 1000, dsr_houses(d) % 1000); sh_fig("Prime interest rate", "%s", shrate(d->rate)); sh_fig("Long government bond, price (par 100)", "%s", money(d->ap[5] * 100 / 1000)); sh_fig("Short government bond, price (par 100)", "%s", money(d->ap[6] * 100 / 1000));
    if (d->gov[0]) { sh_row("", ""); sh_row("", "TAX RATES:"); sh_fig("Company income tax", "%lld%%", d->tax);
        if (d->n_ord) sh_fig("Your income tax, by bracket", "%d%% to %d%%", d->ord_pct[0], d->ord_pct[d->n_ord - 1]); if (d->n_cg) sh_fig("Your tax on long term gains, by bracket", "%d%% to %lld%%", d->cg_pct[0], d->cg_pct[d->n_cg - 1] + d->cg_add);
        sh_row("", ""); sh_row("", "TAXES ON CAPITAL:"); const long long p[6] = {d->wealth_pct, d->shtax_pct, d->carbon_pct, d->oil_pct, d->hold_pct, d->care_pct}; static const char *const nm[6] = {"Wealth tax (over 1 billion)", "Corporate shares tax", "Carbon tax", "Oil windfall profits tax", "Personal holding company tax", "Health care industries tax"};
        for (int k = 0; k < 6; k++) { if (p[k]) sh_fig(nm[k], "%lld%%", p[k]); else sh_fig(nm[k], "none"); }
        long long debt = d->gdp * d->gdebt * 100, mine = (d->ah[5] + d->ah[6]) * 100000; sh_row("", ""); sh_row("", "GOVERNMENT DEBT %s:", shu()); sh_amt("National debt", debt); sh_fig("As a share of GDP", "%lld%%", d->gdebt / 100); sh_amt("Government bonds you hold (face)", mine); sh_amt("Held by the public (the float)", debt > mine ? debt - mine : 0); }      /* no company holds any in this game */
    sh_row("", ""); sh_fig("Crude oil, a barrel", "%s", money(d->ap[0])); sh_fig("Global stock index", "%s", money(dsr_econ(d, 0)));
    for (int k = 0; k < d->n_ev; k++) if (d->ev_left[k]) { if (!any++) { sh_row("", ""); sh_row("", "WORLD NEWS STILL AT WORK:"); } sh_wrap("- ", "%s", d->ev[k].head); }
}
static void sh_rates(const Dsr *d) {
    sh_hd("KEY INTEREST RATES"); sh_fig("Prime rate *", "%s", shrate(d->rate)); sh_fig("Long government bond, yield **", "%s", shrate(dsr_longy(d))); sh_fig("Short government bond, yield **", "%s", shrate(dsr_shorty(d))); sh_fig("Bank deposits ***", "%s", shrate(dsr_shorty(d) - 150)); sh_fig("Between banks ****", "%s", shrate(d->rate - 300));
    sh_fig("Consumer loans", "%s", shrate(dsr_loanrate(d, 1))); sh_fig("Mortgage loans", "%s", shrate(dsr_loanrate(d, 2))); sh_fig("Subprime mortgages", "%s", shrate(dsr_loanrate(d, 3))); sh_row("", ""); sh_row("", "NOTES:");
    sh_wrap("*    ", d->rules >= 9 ? "What banks charge AAA companies. Each grade below adds half a point: AA 0.5, A 1, BBB 1.5, BB 2, down to C 4; D is 5. You borrow at prime." : "What banks charge AAA companies. An A rating adds 1 point, BBB 2, BB 3. You borrow at prime."); sh_wrap("**   ", "What a bond earns at its price today. When rates rise, bond prices fall."); sh_wrap("***  ", "What banks pay on deposits. Cash you hold earns nothing here: buy bonds for income."); sh_wrap("**** ", "What a bank pays when its loans pass its deposits and its own money.");
}
static Dsr sh_later;      /* the desk six months on, for the two industry projections */
static void sh_growth(const Dsr *d) {
    char nm[NIG][20]; int num[NIG], n = dsr_inds(d, nm, num); long long pre3[DSR_MAX], pre6[DSR_MAX]; dsr_project(d, &sh_later, pre3, pre6);
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && strcmp(nm[j - 1], nm[j]) > 0; j--) { char x[20]; memcpy(x, nm[j], 20); memcpy(nm[j], nm[j - 1], 20); memcpy(nm[j - 1], x, 20); }
    sh_hd("PRESS PICK TO MAKE AN INDUSTRY THE SELECTED ONE"); sh_hd("%-22s %14s %14s %18s", "", "Growth now", "Usual growth", "Projected return"); sh_hd("%-22s %14s %14s %18s", "Industry group", "(sales)", "(demand)", "on assets, 6 mo.");
    for (int k = 0; k < n; k++) { long long sales = 0, g = 0, pre = 0, as = 0; int fin = 0; char act[32]; snprintf(act, sizeof act, "indg-%.19s", nm[k]);
        for (int i = 0; i < d->n; i++) { const DsrCo *o = &d->co[i]; if (!o->shares || strcmp(o->ind, nm[k])) continue; if (o->kind) { fin = 1; continue; } sales += o->sales; g += o->sales * (o->growth > 0 ? o->growth : 4); pre += pre6[i]; as += dsr_assets(o); }
        if (fin) sh_go(act, "PICK", "%-22s %14s %14s %18s", nm[k], "n/a", "n/a", "n/a"); else sh_go(act, "PICK", "%-22s %13lld%% %13d%% %18s", nm[k], sales ? g / sales : 4, 4, as > 0 ? shpct(pre * 2000 / as) : "-"); }
    sh_row("", ""); sh_row("", "n/a: does not apply to banks, insurers and funds.");
}
static void sh_iproj(const Dsr *d, const DsrCo *c, char *tt, size_t tl) {
    int used[DSR_MAX] = {0}, warn = 0; long long pre3[DSR_MAX], pre6[DSR_MAX], pm[DSR_NFUT], x;
    if (c->kind == 3) { snprintf(tt, tl, "FUND INVESTMENT STRATEGY"); sh_hd("%-24s %-24s %-8s %8s", "Fund", "Invests in", "Adviser", "Fee"); for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; if (m->kind == 3 && m->shares) sh_row(m->tick, "%-24.24s %-24.24s %-8s %7s", m->name, m->follows[0] ? m->follows : "all operating companies", m->adviser, shpct(m->afee)); } return; }
    snprintf(tt, tl, "6-MONTH PROJECTION FOR: %s", c->ind[0] ? c->ind : "none"); dsr_project(d, &sh_later, pre3, pre6);
    sh_hd("%-22s %9s %-6s %6s %9s %7s %8s %9s", "RANKED BY MARKET SHARE", "Price to", "Credit", "Div.", "Pre-tax", "Market", "Capacity", "Spent on"); sh_hd("%-22s %9s %-6s %6s %9s %7s %8s %9s", "Company", "net worth", "rating", "yield", "return", "share", "growth", "marketing");
    for (;;) { int b = -1; for (int i = 0; i < d->n; i++) if (!used[i] && d->co[i].shares && !strcmp(d->co[i].ind, c->ind) && (b < 0 || dsr_share(&sh_later, i) > dsr_share(&sh_later, b) || (dsr_share(&sh_later, i) == dsr_share(&sh_later, b) && sh_later.co[i].sales > sh_later.co[b].sales))) b = i;
        if (b < 0) break; used[b] = 1; const DsrCo *m = &d->co[b]; long long as = dsr_assets(m); char nm[64], s[12] = "-"; if (!m->kind) snprintf(s, sizeof s, "%d%%", dsr_share(&sh_later, b)); warn |= pre3[b] < 0; snprintf(nm, sizeof nm, "%s%s", pre3[b] < 0 ? "! " : "", m->name);
        sh_row(m->tick, "%-22.22s %8lld%% %-6s %6s %9s %7s %7d%% %8d%%", nm, m->book ? m->price * 100 / m->book : 0, dsr_rating(m), shpct(sh_yield(m)), as > 0 ? shpct(pre6[b] * 2000 / as) : "-", s, sh_later.co[b].growth ? sh_later.co[b].growth : 4, m->prod); }
    sh_row("", ""); if (warn) sh_row("", "! = a loss is projected for the next quarter.");
    if (c->kind) return; if (d->dem_on && dsr_demslot(d, c->ind) >= 0) { long long f = dsr_fill(d, c->ind); sh_row("", "Projected growth of demand: 4%% a year. Capacity now is %lld%% of demand.", (f + 5) / 10); }
    dsr_pmnow(d, pm); if (dsr_indx(c->ind, pm, &x)) { int g = dsr_indgood(c->ind), im = dsr_improving(d, c); long long at = dsr_goodsat(c->ind, x); sh_row("", "It %s, now at %lld.%02lld times the usual price: %s.", g == 'M' ? "sells gold and silver" : g == 'F' ? "buys wheat and corn" : g == 'O' ? "sells crude oil" : "burns crude oil", at / 1000, at % 1000 / 10, im == 1 ? "better than 3 months ago" : "no better than 3 months ago"); }
}
static void sh_optrow(const Dsr *d, int co, long long strike, long long exp, long long q, long long val, const char *basis) {
    const DsrCo *m = &d->co[co]; sh_row(m->tick, "%-20.20s %8s %8s %7s %3lld%% %8s %11s %11s", m->name, money(m->price), money(strike), sh_my(exp), m->shares ? llabs(q) * 100 / m->shares : 0, money(q ? val / q : 0), basis, shm(val));
}
static void sh_opts(const Dsr *d, int co) {      /* yours, or the ones the picked company has sold */
    static const char *const part[4] = {"CALLS HELD (LONG)", "CALLS SOLD SHORT", "PUTS HELD (LONG)", "PUTS SOLD SHORT"}; long long all = 0;
    sh_hd("%-20s %8s %8s %7s %4s %8s %11s %11s", "", "Stock", "Strike", "Expires", "% of", "Option", "Cost", "Value"); sh_hd("%-20s %8s %8s %7s %4s %8s %11s %11s", "Underlying stock", "price", "price", "", "co.", "price", shu(), shu());
    for (int k = 0; k < 4; k++) { int any = 0;
        if (!co) for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on && d->opt[i].put == k / 2 && (d->opt[i].qty < 0) == k % 2) { if (!any++) sh_row("", "%s", part[k]); long long v = dsr_optval(d, i); all += v; sh_optrow(d, d->opt[i].co, d->opt[i].strike, d->opt[i].exp, d->opt[i].qty, v, shm(d->opt[i].cost)); }
        if (co) for (int i = 0; i < DSR_NCOPT; i++) if (d->copt[i].on && d->copt[i].by == d->pick && d->copt[i].put == k / 2 && (d->copt[i].qty > 0) == k % 2) { if (!any++) sh_row("", "%s", part[k]); long long v = -dsr_coval(d, i); all += v; sh_optrow(d, d->copt[i].co, d->copt[i].strike, d->copt[i].exp, -d->copt[i].qty, v, k % 2 ? "-" : shm(d->copt[i].cost)); }
        if (any) sh_row("", ""); }
    if (!co) { int any = 0; for (int i = 0; i < DSR_NESO; i++) if (d->eso[i].on) { if (!any++) sh_row("", "EXECUTIVE OPTIONS"); long long v = dsr_esoval(d, i); all += v; sh_optrow(d, d->eso[i].co, d->eso[i].strike, d->eso[i].exp, d->eso[i].qty, v, "-"); } if (any) sh_row("", ""); }
    if (!nsh) { sh_row("", "You have no options."); sh_row("", ""); } else sh_row("", "%-70s %11s", "Net value of all these options", shm(all));
    if (!co) sh_row("", "Buy them under Buy / Sell; exercise under Other Trans."); else sh_row("", "What it was paid for options it sold is not kept, so those show no cost.");
}
static void sh_futrow(const char *act, const char *name, long long px, const char *when, long long n, long long units, long long now, long long *gain) {
    long long was = n * units * px, is = n * units * now; *gain += is - was; char lots[24]; snprintf(lots, sizeof lots, "%lld %s", llabs(n), n > 0 ? "long" : "short");
    if (act[0]) sh_go(act, "TRADE", "%-11s %9s %8s %10s %12s %12s %12s", name, money(px), when, lots, shm(llabs(was)), shm(llabs(is)), shm(is - was)); else sh_row("", "%-11s %9s %8s %10s %12s %12s %12s", name, money(px), when, lots, shm(llabs(was)), shm(llabs(is)), shm(is - was));
}
static void sh_futs(const Dsr *d, int co) {
    long long gain = 0, end = (d->month / 3 + 1) * 3; char act[32]; const DsrCo *c = &d->co[d->pick];
    sh_hd("%-11s %9s %8s %10s %12s %12s %12s", "", "Contract", "Ends", "Number of", "Contract", "Value now", "Gain, loss"); sh_hd("%-11s %9s %8s %10s %12s %12s %12s", "Contract", "price", "", "contracts", "value", shu(), shu());
    if (co) { for (int k = 0; k < DSR_NFUT; k++) if (d->hg[d->pick][k]) sh_futrow(dsr_control(d, c) ? "report-kzf" : "", dsr_kind[k].name, d->hgb[d->pick][k], sh_my(end), d->hg[d->pick][k], dsr_kind[k].lot, d->ap[k], &gain); }
    else { for (int f = 0; f < DSR_NFUT * 4; f++) { int k = f / 4, m = f % 4; if (!tr_pos(d, k, m)) continue; snprintf(act, sizeof act, "report-fut%dm%d", k, m); sh_futrow(act, dsr_kind[k].name, d->fub[k], sh_my(end + 3 * m), tr_pos(d, k, m), dsr_contract(k), d->ap[k], &gain); }
        if (d->ixn) sh_futrow("report-indexf", "Stock Index", d->ixb, d->rules >= 3 ? sh_my(end) : "open", d->ixn, DSR_IXMUL, dsr_econ(d, 0), &gain); }
    if (!nsh) { sh_row("", "You have no futures contracts."); sh_row("", ""); sh_row("", "Trade them under Buy / Sell. 5%% margin, 1%% fee."); return; }
    sh_row("", ""); sh_row("", "%-67s %12s", "Total gain or loss on these contracts", shm(gain)); if (!co) sh_row("", "%-67s %12s", "Cash tied up as margin", shm(dsr_fumargin(d))); sh_row("", ""); sh_row("", "Contract value is at the price agreed. Gains and losses are already"); sh_row("", "settled in cash each day; fees are not counted.");
}
static void sh_goodsheet(const Dsr *d, int co) {
    long long cost = 0, val = 0; char act[32]; sh_hd("%-10s %9s %10s %10s %13s %13s %12s", "", "", "Cost", "Price", "Total cost", "Total value", "Gain, loss"); sh_hd("%-10s %9s %10s %10s %13s %13s %12s", "Commodity", "Units", "per unit", "now", shu(), shu(), shu());
    for (int k = 0; k < 5; k++) { long long q = co ? d->cg[d->pick][k] : d->ah[k], paid = co ? q * d->cgb[d->pick][k] : d->gcost[k]; if (q <= 0) continue; long long v = q * d->ap[k]; cost += paid; val += v; snprintf(act, sizeof act, co ? "report-kzgq%d" : "report-good%d", k); sh_go(act, "TRADE", "%-10s %9lld %10s %10s %13s %13s %12s", dsr_kind[k].name, q, money(paid / q), money(d->ap[k]), shm(paid), shm(v), shm(v - paid)); }
    if (!nsh) sh_row("", "You own no physical commodities."); else { sh_row("", ""); sh_row("", "%-42s %13s %13s %12s", "Total", shm(cost), shm(val), shm(val - cost)); sh_row("", co ? "Storage is charged every month and is not in the cost." : "Cost includes the storage you have paid."); }
}
static void sh_port(const Dsr *d, int co) {
    const DsrCo *c = &d->co[d->pick]; long long v = 0, b = 0, bv = 0; int any = 0;
    sh_hd("%-24s %5s %9s %6s %12s %12s", "", "Pct.", "Share", "Div.", "Value", "Tax basis"); sh_hd("%-24s %5s %9s %6s %12s %12s", "Company", "held", "price", "yield", shu(), shu());
    for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; long long q = co ? c->own[i] : m->held, paid = co ? d->obas[d->pick][i] : m->paid; if (q && m->shares) { v += q * m->price; b += paid; sh_stockrow(m, q, paid); } }
    if (!nsh) sh_row("", "No stock is held."); else sh_row("", "%-24s %5s %9s %6s %12s %12s", "Total stock", "", "", "", shm(v), shm(b));
    if (!co) for (int i = 0; i < d->n; i++) if (d->co[i].shorted) { if (!any++) { sh_row("", ""); sh_row("", "SOLD SHORT"); } sh_row(d->co[i].tick, "%-24.24s %lld shares, owing %s", d->co[i].name, d->co[i].shorted, money(d->co[i].shorted * d->co[i].price)); }
    sh_row("", ""); sh_row("", "BOND PORTFOLIO"); any = 0;
#define BHEAD() do { if (!any++) sh_row("", "%-24s %9s %12s %12s %8s", "Issuer", "Par=100", "Face", "Value", "Yield"); } while (0)
    { for (int k = 5; k < DSR_NA; k++) { long long q = co ? d->cg[d->pick][k] : d->ah[k], f = q * dsr_kind[k].base, w = q * d->ap[k]; if (!q) continue; bv += w; BHEAD(); sh_go(co && !dsr_control(d, c) ? "" : "report-govb", "TRADE", "%-24s %9s %12s %12s %8s", k == 5 ? "Government, long" : "Government, short", money(d->ap[k] * 10000 / dsr_kind[k].base), shm(f), shm(w), shrate(k == 5 ? dsr_longy(d) : dsr_shorty(d))); }
        if (co) for (int i = 0; i < d->n; i++) if (d->cb[d->pick][i]) { const DsrCo *m = &d->co[i]; long long p = dsr_bondpx(d, m), w = d->cbm[d->pick][i]; bv += w; BHEAD(); sh_row(m->tick, "%-24.24s %9s %12s %12s %8s", m->name, money(p * 100), shm(d->cb[d->pick][i]), shm(w), shrate(p ? m->coupon * 100 / p : 0)); }
        if (!co) for (int i = 0; i < d->n; i++) if (d->co[i].mybonds) { const DsrCo *m = &d->co[i]; long long p = dsr_bondpx(d, m), w = m->mybonds * p / 100; bv += w; BHEAD(); sh_row(m->tick, "%-24.24s %9s %12s %12s %8s", m->name, money(p * 100), shm(m->mybonds), shm(w), shrate(p ? m->coupon * 100 / p : 0)); } }
#undef BHEAD
    if (!any) sh_row("", "No bonds are held."); else sh_row("", "%-24s %9s %12s %12s", "Total bonds", "", "", shm(bv));
    sh_row("", ""); sh_row("", "%-47s %12s", "Options, net value of all positions", shm(co ? sh_cooptval(d, d->pick) : dsr_opts(d)));
}
static void sh_earnings(const Dsr *d, const DsrCo *c, char *tt, size_t tl) {
    static const char *const qn[4] = {"fourth", "first", "second", "third"};
    long long q = 0, py = 0, pq = 0, l = 0, x = 0, yt = 0, yp = 0; int off = (int)(d->month % 3), i = (int)(c - d->co); long long end = d->month - off, ys = (end - 1) / 12 * 12; snprintf(tt, tl, "LATEST EARNINGS REPORT OF %s (%s)", c->name, c->tick);
    if (!sh_per(d, c, end - 3, end, &q)) { sh_row("", "No quarter has ended yet. The next earnings are released on"); sh_row("", "%s.", longdate((d->month / 3 + 1) * 3, 1)); return; }
    int b = sh_per(d, c, end - 15, end - 12, &py), g = sh_per(d, c, end - 6, end - 3, &pq), a = end - ys > 3 && sh_per(d, c, ys, end, &yt), p = a && sh_per(d, c, ys - 12, end - 12, &yp), qi = (int)(end / 3 % 4);
    sh_hd("FINANCIAL NEWS REPORT"); sh_hd("QUARTERLY EARNINGS FOR %.40s ANNOUNCED", c->name);
    if (b) sh_wrap("", "%s issued a press release, reporting a %s for the %s quarter of %lld. Quarterly income a share was %s against %s in the same quarter a year before.", c->name, q < 0 ? "loss" : "profit", qn[qi], 2027 + (end - 1) / 12, money(q), money(py)); else sh_wrap("", "%s issued a press release, reporting a %s for the %s quarter of %lld. Quarterly income a share was %s.", c->name, q < 0 ? "loss" : "profit", qn[qi], 2027 + (end - 1) / 12, money(q));
    sh_wrap("", "Net %s for the quarter was %s %s.", q < 0 ? "loss" : "income", shm(llabs(q * c->shares)), sh_unit());
    if (p) sh_wrap("", "Year to date it has earned %s a share, against %s a year before.", money(yt), money(yp)); else if (a) sh_wrap("", "Year to date it has earned %s a share.", money(yt));
    sh_row("", ""); if (g) sh_wrap("", "Earnings were %s from %s a share the quarter before.", q > pq ? "up" : q < pq ? "down" : "unchanged", money(pq));
    if (d->estwas[i] != DSR_NOEST && c->shares) { long long es = d->estwas[i] / c->shares, by = llabs(es) / 50; sh_wrap("", "That is %s the %s a share that was projected for it.", q > es + by ? "better than" : q < es - by ? "worse than" : "in line with", money(es)); }      /* within a fiftieth counts as in line: OURS */
    if (g || d->estwas[i] != DSR_NOEST) sh_row("", ""); sh_wrap("", "These results are the change in net worth with dividends added back, so money put in, write-offs and new shares are in them."); sh_row("", "");
    if (!c->kind && c->sales > 0 && llabs(q * c->shares * 4) <= c->sales) { sh_wrap("", "Its profit after tax was %s of sales. Sales are growing at %d%% a year.", shpct(q * c->shares * 4000 / c->sales), c->growth > 0 ? c->growth : 4); sh_row("", ""); }
    if (!c->kind && c->lby >= 0 && dsr_owes(c)) sh_wrap("", "It now has cash of %s %s and owes %s %s to its bank, %s (%s).", shm(c->cash), sh_unit(), shm(dsr_owes(c)), sh_unit(), d->co[c->lby].name, d->co[c->lby].tick); else if (!c->kind) sh_wrap("", "It now has cash of %s %s and no bank loan.", shm(c->cash), sh_unit());
    if (c->div) sh_wrap("", "It pays a regular dividend of %s a share a year.", money(c->div)); if (dsr_nextq(d, c, &l, &x)) sh_wrap("", "For the next quarter about %s a share is projected.", money(x));
}
static void sh_holders(const Dsr *d, const DsrCo *c, char *tt, size_t tl) {
    long long sum = c->shares ? c->shares : 1, pub = c->shares - c->held - dsr_botheld(c); snprintf(tt, tl, "STOCKHOLDER RECORDS FOR %s (%s)", c->name, c->tick); sh_hd("Incorporated in: %s", dsr_land[c->land]); sh_hd("%-32s %16s %8s", "Shareholder", "Shares", "Percent");
    if (c->held) sh_row("", "%-32s %16lld %7lld%%", "You", c->held, c->held * 100 / sum);
    for (int i = 0; i < d->n; i++) if (d->co[i].own[d->pick]) sh_row(d->co[i].tick, "%-32.32s %16lld %7lld%%", d->co[i].name, d->co[i].own[d->pick], d->co[i].own[d->pick] * 100 / sum);
    for (int b = 0; b < DSR_BOTS; b++) if (c->bot[b]) sh_row("", "%-32s %16lld %7lld%%", dsr_slotname(d, b), c->bot[b], c->bot[b] * 100 / sum);
    sh_row("", "%-32s %16lld %7lld%%", "Public", pub, pub * 100 / sum); sh_row("", "%-32s %16lld", "Shares in all", c->shares); sh_row("", ""); sh_ctlrow(d, c, "CONTROLLED BY: ");
}
/* what the database search found. Companies as our own columns; with "Has Bonds" checked the reference's list of bond issues, best credit first */
static int sh_cred(const DsrCo *m) { if (m->g9) return 10 - cr_grade(m); const char *r = dsr_rating(m); return !strcmp(r, "AAA") ? 0 : !strcmp(r, "A") ? 1 : !strcmp(r, "BBB") ? 2 : 3; }
static void sh_results(const Dsr *d, char *tt, size_t sz) {
    int ord[DSR_MAX], n = 0, bonds = dsr_fv(d, 7) != 0;
    for (int i = 0; i < d->n; i++) if (dsr_match(d, &d->co[i])) { int j = n++; ord[j] = i; while (j > 0) { const DsrCo *a = &d->co[ord[j - 1]], *b = &d->co[ord[j]]; int x = bonds ? sh_cred(a) - sh_cred(b) : 0; if (!x) x = strcmp(a->name, b->name); if (x <= 0) break; x = ord[j]; ord[j] = ord[j - 1]; ord[--j] = x; } }
    if (bonds) { snprintf(tt, sz, "CORPORATE BOND ISSUES, SORTED BY CREDIT RATING"); sh_hd("%-20s %6s %4s %6s %6s %5s %11s %11s", "", "", "Year", "Yield", "Credit", "", "Issued", "The public"); sh_hd("%-20s %6s %4s %6s %6s %5s %11s %11s", "Company", "Coupon", "due", "to mat", "rating", "Price", shu(), shu()); }
    else { snprintf(tt, sz, "DATABASE SEARCH RESULTS"); sh_hd("%-24s %10s %10s %7s %7s %6s", "", "", "Net worth", "Price %", "", "Credit"); sh_hd("%-24s %10s %10s %7s %7s %6s", "Company", "Price", "a share", "of it", "Yield", "rating"); }
    for (int k = 0; k < n; k++) { int i = ord[k]; const DsrCo *m = &d->co[i];
        if (bonds) { long long p = dsr_bondpx(d, m), y = bo_on(d, i) ? bo_yield(d, i) : p ? m->coupon * 100 / p : 0; char due[12]; snprintf(due, sizeof due, "%lld", 2027 + d->bond_due[i] / 12); sh_row(m->tick, "%-20.20s %6s %4s %6s %6s %5lld %11s %11s", m->name, money(m->coupon), bo_on(d, i) ? due : "-", money(y), dsr_rating(m), p, shm(m->bonds), shm(cb_free(d, i))); }
        else sh_row(m->tick, "%-24.24s %10s %10s %6lld%% %7s %6s", m->name, money(m->price), money(m->book), m->book ? m->price * 100 / m->book : 0, shpct(sh_yield(m)), dsr_rating(m)); }
    if (!n) sh_row("", "No companies meet all your search parameters."); else { sh_row("", ""); sh_row("", "%d of %d companies pass. Press a symbol to select it.", n, d->n); } }
/* 1 = the report is one of these */
static int sh_reports(const Dsr *d, const char *r, const DsrCo *c, const char **title) {
    static char tt[96]; tt[0] = 0; *title = tt;
    if (!strncmp(r, "profile", 7) && d->who) { snprintf(tt, sizeof tt, "FINANCIAL PROFILE FOR YOU"); sh_profile_you(d); return 1; }
    if (!strncmp(r, "profile", 7) && c->kind != 3) { sh_profile(d, c, tt, sizeof tt); return 1; }
    if (dsr_paged(r, "results") >= 0) { sh_results(d, tt, sizeof tt); return 1; }
    if (!strcmp(r, "credit")) { sh_credit(d, c, tt, sizeof tt); return 1; }
    if (!strcmp(r, "econ")) { snprintf(tt, sizeof tt, "ECONOMIC STATISTICS"); sh_econ(d); return 1; }
    if (!strcmp(r, "rates")) { snprintf(tt, sizeof tt, "INTEREST RATES"); sh_rates(d); return 1; }
    if (!strcmp(r, "growth")) { snprintf(tt, sizeof tt, "INDUSTRIAL GROWTH RATES"); sh_growth(d); return 1; }
    if (!strcmp(r, "iproj")) { sh_iproj(d, c, tt, sizeof tt); return 1; }
    if (!strcmp(r, "options")) { snprintf(tt, sizeof tt, "OPTIONS PORTFOLIO FOR YOU AS OF %s", sh_my(d->month)); sh_opts(d, 0); return 1; }
    if (!strcmp(r, "coopt")) { snprintf(tt, sizeof tt, "OPTIONS PORTFOLIO FOR %s AS OF %s", c->name, sh_my(d->month)); sh_opts(d, 1); return 1; }
    if (!strcmp(r, "futures")) { snprintf(tt, sizeof tt, "FUTURES CONTRACTS OF YOURS"); sh_futs(d, 0); return 1; }
    if (!strcmp(r, "cofut")) { snprintf(tt, sizeof tt, "FUTURES CONTRACTS OF %s", c->name); sh_futs(d, 1); return 1; }
    if (!strcmp(r, "physical")) { snprintf(tt, sizeof tt, "PHYSICAL COMMODITIES OWNED"); sh_goodsheet(d, 0); return 1; }
    if (!strcmp(r, "cophys")) { snprintf(tt, sizeof tt, "PHYSICAL COMMODITIES OF %s", c->name); sh_goodsheet(d, 1); return 1; }
    if (!strcmp(r, "portfolio")) { snprintf(tt, sizeof tt, "STOCK AND BOND PORTFOLIO FOR YOU"); sh_port(d, 0); return 1; }
    if (!strcmp(r, "coport")) { snprintf(tt, sizeof tt, "STOCK AND BOND PORTFOLIO FOR %s (%s)", c->name, c->tick); sh_port(d, 1); return 1; }
    if (!strcmp(r, "earnings")) { sh_earnings(d, c, tt, sizeof tt); return 1; }
    if (!strcmp(r, "holders")) { sh_holders(d, c, tt, sizeof tt); return 1; }
    return 0;
}

/* fills the sheet for the report in d; 0 when this report is not shown as a sheet */
static int make_sheet(const Dsr *d, const char **title) {
    static const char *const plain[] = {"highscore", "basis", "advances", "enotes", "pnotes", "world", "about", 0};
    static char tt[96]; const char *r = d->report; const DsrCo *c = &d->co[!strcmp(r, "iproj") || !strcmp(r, "isum") ? ind_rep(d) : d->pick]; nsh = nhd = sh_buy = 0; { long long top = 0; for (int i = 0; i < d->n; i++) if (d->co[i].price * d->co[i].shares > top) top = d->co[i].price * d->co[i].shares; sh_k = top < 10000000000LL; }
    if (sh_reports(d, r, c, title)) return 1;
    if (!strcmp(r, "corps")) {
        *title = "MY CORPORATIONS"; sh_hd("CLICK ON A SYMBOL TO SELECT THE ACTIVE ENTITY"); sh_hd("%-24s %8s %8s %8s  %-6s %-11s %5s", "", "Prior yr", "Last", "Next", "Credit", "Analyst's", "You"); sh_hd("%-24s %8s %8s %8s  %-6s %-11s %5s", "Company", "quarter", "quarter", "(proj.)", "rating", "rating", "hold");
        int ord[DSR_MAX]; for (int i = 0; i < d->n; i++) { int j = i; ord[i] = i; while (j > 0 && strcmp(d->co[ord[j - 1]].name, d->co[ord[j]].name) > 0) { int x = ord[j]; ord[j] = ord[j - 1]; ord[--j] = x; } }      /* by name */
        for (int at = 0; at < d->n; at++) { const DsrCo *m = &d->co[ord[at]]; if (!dsr_control(d, m)) continue; long long p = 0, l = 0, x = 0; int a = sh_q(m, 12, &p), b = dsr_nextq(d, m, &l, &x);
            sh_row(m->tick, "%-24.24s %8s %8s %8s  %-6s %-11s %4lld%%", m->name, shq(a, p), shq(b, l), shq(b, x), dsr_rating(m), dsr_analystname[dsr_analyst(d, m)], m->shares ? m->held * 100 / m->shares : 0); }
        if (!nsh) sh_row("", "You control no company yet. Buy 20%% of one."); else { sh_row("", ""); sh_row("", "Dividends received so far: %s", money(d->paid_out)); }
    } else if (!strcmp(r, "isum")) {
        int used[DSR_MAX] = {0}; snprintf(tt, sizeof tt, "%s: RANKED BY RETURN ON EQUITY", c->ind[0] ? c->ind : "none"); *title = tt;
        sh_hd("%-24s %9s %-6s %6s %8s %6s  %-10s", "", "Price to", "Credit", "P/E", "Return", "Div.", "Analyst's"); sh_hd("%-24s %9s %-6s %6s %8s %6s  %-10s", "Company", "net worth", "rating", "ratio", "on eq.", "yield", "rating");
        for (int k = 0; k < d->n; k++) { int i = -1; long long top = 0;
            for (int j = 0; j < d->n; j++) { const DsrCo *o = &d->co[j]; long long x = 0; if (used[j] || !o->shares || strcmp(o->ind, c->ind)) continue; long long v = dsr_eps(o, 0, &x) && o->book > 0 ? x * 10000 / o->book : -1000000; if (i < 0 || v > top) { i = j; top = v; } }
            if (i < 0) break; used[i] = 1; const DsrCo *m = &d->co[i]; long long e = 0; int have = dsr_eps(m, 0, &e); char pe[16] = "-", ro[16] = "-";
            if (have && e > 0) snprintf(pe, sizeof pe, "%lld.%lld", m->price / e, m->price * 10 / e % 10); if (have && m->book > 0) snprintf(ro, sizeof ro, "%s", shpct(e * 1000 / m->book));
            sh_row(m->tick, "%-24.24s %8lld%% %-6s %6s %8s %6s  %-10s", m->name, m->book ? m->price * 100 / m->book : 0, dsr_rating(m), pe, ro, shpct(sh_yield(m)), dsr_analystname[dsr_analyst(d, m)]); }
    } else if (!strcmp(r, "mcap") || !strcmp(r, "cash") || !strcmp(r, "losses") || !strcmp(r, "mshare")) {
        int used[DSR_MAX] = {0}, w = r[0] == 'c' ? 1 : r[0] == 'l' ? 2 : r[1] == 's' ? 3 : 0; static const char *const nm[4] = {"LARGEST MARKET CAP", "MOST CASH", "LARGEST TAX LOSSES", "MARKET SHARE (20% AND UP)"}; *title = nm[w];
        if (w == 3) sh_hd("%-24s %-16s %14s %-7s %12s", "Company", "Industry", "Share", " Credit", "Price");
        else sh_hd("%-24s %16s %-7s %16s", "Company", w == 1 ? sh_k ? "Cash (thou.)" : "Cash (mil.)" : w == 2 ? sh_k ? "Losses (thou.)" : "Losses (mil.)" : sh_k ? "Value (thou.)" : "Value (mil.)", " Credit", !w ? "Controlled by" : sh_k ? "Mkt. cap (thou.)" : "Mkt. cap (mil.)");
        for (int k = 0; k < 100; k++) { int best = -1; long long top = 0;
            for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; long long v = w == 1 ? m->cash : w == 2 ? m->taxloss : w == 3 ? (dsr_share(d, i) >= 20 ? dsr_share(d, i) : 0) : m->price * m->shares; if (!used[i] && m->shares && v > 0 && (best < 0 || v > top)) { best = i; top = v; } }
            if (best < 0) break; used[best] = 1; const DsrCo *m = &d->co[best]; char v[32]; if (w == 3) snprintf(v, sizeof v, "%lld%%", top); else snprintf(v, sizeof v, "%s", shm(top));
            if (w < 3) { sh_row(m->tick, "%-24.24s %16s  %-6s %16s", m->name, v, dsr_rating(m), w ? shm(m->price * m->shares) : sh_ctl(d, m)); continue; }
            sh_row(m->tick, "%-24.24s %-16.16s %14s  %-6s %12s", m->name, m->ind, v, dsr_rating(m), money(m->price)); }
        if (!nsh) sh_row("", "None."); else if (!w) { sh_row("", ""); sh_row("", "_P = controlled by you, _H = by a rival player, a symbol = by that company."); }
    } else if (!strncmp(r, "who", 3)) {
        char w = r[3];
        if (w == 'f') {
            *title = "COMPANIES WITH FUTURES POSITIONS"; sh_hd("%-24s %-12s %-6s %10s %12s", "Company", "Commodity", "Side", "Lots", "Price now");
            for (int i = 0; i < d->n; i++) for (int k = 0; k < DSR_NFUT; k++) if (d->co[i].shares && d->hg[i][k]) sh_row(d->co[i].tick, "%-24.24s %-12s %-6s %10lld %12s", d->co[i].name, dsr_kind[k].name, d->hg[i][k] > 0 ? "long" : "short", llabs(d->hg[i][k]), money(d->ap[k]));
            if (!nsh) sh_row("", "No company has a futures contract at present.");
        } else if (w == 'p') { *title = "COMPANIES THAT OWN PHYSICAL COMMODITIES"; sh_row("", "No company owns any physical commodities at present.");
        } else if (w == 's' && r[4] == 'w') {
            *title = "ENTITIES WITH INTEREST RATE SWAPS"; sh_hd("%-24s %12s", "Company", "Months left"); for (int i = 0; i < d->n; i++) if (d->co[i].shares && d->co[i].swleft) sh_row(d->co[i].tick, "%-24.24s %12d", d->co[i].name, d->co[i].swleft);
            if (!nsh) sh_row("", "No company has a swap at present.");
        } else if (w == 'o') {
            *title = "COMPANIES WITH OPTIONS POSITIONS"; sh_hd("%-24s %-24s %-11s %9s %6s", "Company", "On the stock of", "Type", "Strike", "Months");
            for (int j = 0; j < DSR_NCOPT; j++) if (d->copt[j].on) { const DsrCo *m = &d->co[d->copt[j].by]; sh_row(m->tick, "%-24.24s %-24.24s %-11s %9s %6lld", m->name, d->co[d->copt[j].co].name, d->copt[j].qty < 0 ? d->copt[j].put ? "long put" : "long call" : d->copt[j].put ? "short put" : "short call", money(d->copt[j].strike), d->copt[j].exp - d->month); }
            if (!nsh) sh_row("", "No company has an options position at present.");
        } else {
            *title = "COMPANIES THAT OWN STOCK IN OTHERS"; sh_hd("%-24s %-24s %8s %14s", "Holder", "Holds", "Percent", sh_k ? "Value (thou.)" : "Value (mil.)");
            for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; for (int j = 0; j < d->n; j++) if (m->own[j] && d->co[j].shares) sh_row(m->tick, "%-24.24s %-24.24s %7lld%% %14s", m->name, d->co[j].name, m->own[j] * 100 / d->co[j].shares, shm(m->own[j] * d->co[j].price)); }
            if (!nsh) sh_row("", "No company owns stock in another at present.");
        }
    } else if (!strcmp(r, "ahead")) {
        *title = dsr_gameover(d) ? "GAME OVER: FINAL STANDINGS" : "WHO'S AHEAD?"; sh_hd("%-24s %18s", "Player", sh_k ? "Net worth (thou.)" : "Net worth (mil.)"); static Dsr z; z = *d; long long w[DSR_BOTS + 1]; int used[DSR_BOTS + 1] = {0}, nb = (int)d->nbots < DSR_NPC ? (int)d->nbots : DSR_NPC, all = d->hum + nb;
        for (int k = 0; k < d->hum; k++) w[k] = dsr_seatworth(&z, k);
        for (int b = 0; b < nb; b++) { w[d->hum + b] = d->bcash[b]; for (int i = 0; i < d->n; i++) w[d->hum + b] += d->co[i].bot[b] * d->co[i].price; }
        for (int k = 0; k < all; k++) { int best = -1; for (int i = 0; i < all; i++) if (!used[i] && (best < 0 || w[i] > w[best])) best = i; used[best] = 1; char nm[24]; if (best >= d->hum) snprintf(nm, sizeof nm, "bot-%d", best - d->hum + 1); else snprintf(nm, sizeof nm, "%s", dsr_pname(d, best)); int gone = best < d->hum && d->hum > 1 && dsr_outof(d, best); sh_row("", "%d. %-21s %18s%s", k + 1, nm, shm(w[best]), gone ? " *" : ""); }
        if (d->hum > 1) { int gone = 0; for (int k = 0; k < d->hum; k++) gone |= dsr_outof(d, k); if (gone) { sh_row("", ""); sh_row("", "* Bankrupt, and out of the game"); } if (dsr_gameover(d) || !dsr_alive(d)) { sh_row("", ""); sh_wrap("", "Type a player's number, 1 to %d, in the symbol box and press Go to see how that player ended.", d->hum); } }
    } else if (!strcmp(r, "bankrupt")) {      /* our own words, in the place where the reference game prints its story */
        *title = "BUSINESS AND WORLD NEWS UPDATE"; sh_row("", ""); sh_row("", "%20s>>>  BREAKING FINANCIAL NEWS  <<<", ""); sh_row("", ""); sh_wrap("", "YOU HAVE GONE BANKRUPT. Every share, bond and commodity you owned was sold to pay what you owed, and you are out of the game."); sh_row("", "");
        sh_wrap("", "Traders say the warning signs were there: borrowed money, big positions and no cash put by for a bad month."); sh_row("", ""); sh_row("", "WHAT HAPPENED"); for (int i = 0; i < d->n_wire && i < 6; i++) sh_wrap("- ", "%s", d->wire[i]); sh_row("", ""); sh_row("", "File, then Restart or Open Saved Game, to play again.");
    } else if (!strcmp(r, "news")) {
        *title = "MY NEWS"; int used[64] = {0}, any = 0;
        sh_row("", "HEADLINES REGARDING YOU"); for (int i = 0; i < d->n_news && i < 64; i++) if (dsr_aboutyou(d->news[i])) { sh_wrap("- ", "%s", d->news[i]); used[i] = any = 1; } if (!any) sh_row("", "  None."); sh_row("", "");
        any = 0; sh_row("", "HEADLINES ON STOCK YOU HOLD"); for (int i = 0; i < d->n_news && i < 64; i++) if (!used[i] && dsr_abouthold(d, d->news[i])) { sh_wrap("- ", "%s", d->news[i]); used[i] = any = 1; } if (!any) sh_row("", "  None."); sh_row("", "");
        any = 0; for (int i = 0; i < d->n_news && i < 64; i++) if (!used[i] && !strncmp(d->news[i], "WORLD NEWS: ", 12)) { if (!any++) sh_row("", "WORLD HEADLINES"); sh_wrap("- ", "%s", d->news[i] + 12); }
    } else if (!strcmp(r, "research") && c->kind != 3) {
        long long e = 0, l = 0, x = 0; snprintf(tt, sizeof tt, "RESEARCH REPORT ON %s", c->name); *title = tt; sh_buy = 1; sh_hd("BACKGROUND INFO:  (SYMBOL: %s)   STOCK PRICE: %s", c->tick, money(c->price));
        if (dsr_eps(c, 0, &e)) sh_wrap("<< ", "%s earned %s a share over the last twelve months.", c->tick, money(e)); else sh_wrap("<< ", "%s has not been followed for a full year yet.", c->tick);
        if (dsr_nextq(d, c, &l, &x)) { sh_wrap("<< ", "Last quarter it earned %s a share.", money(l)); sh_wrap("<< ", "Next quarter is projected at about %s a share.", money(x)); }
        if (c->nh >= 5 && c->hp[c->nh - 5] > 0) { long long p = (c->price - c->hp[c->nh - 5]) * 1000 / c->hp[c->nh - 5]; sh_wrap("<< ", "The stock has %s %s over the last four months.", p > 0 ? "risen" : p < 0 ? "fallen" : "moved", shpct(llabs(p))); }
        sh_wrap("<< ", "It trades at %lld%% of its net worth of %s a share, %s.", c->book ? c->price * 100 / c->book : 0, money(c->book), dsr_cheap(d, c) ? "at or below book value" : "above book value");
        sh_wrap("<< ", "%s is in the %s industry and is incorporated in %s%s.", c->tick, c->ind[0] ? c->ind : "no", dsr_landthe(c->land), dsr_land[c->land]);
        if (!c->kind) { int im = dsr_improving(d, c), big = -1; sh_wrap("<< ", "The supply and demand situation of the industry is %s.", im == 1 ? "improving" : im == -1 ? "getting worse" : "about the same"); sh_wrap("<< ", "%s has a market share of %d%% in its industry.", c->tick, dsr_share(d, d->pick));
            for (int i = 0; i < d->n; i++) if (d->co[i].shares && !strcmp(d->co[i].ind, c->ind) && (big < 0 || dsr_share(d, i) > dsr_share(d, big))) big = i;
            if (big == d->pick) sh_wrap("<< ", "It is the largest company in the industry."); else if (big >= 0) sh_wrap("<< ", "%s is the largest company in the industry, with a %d%% share.", d->co[big].name, dsr_share(d, big)); }
        sh_wrap("<< ", "Its credit rating is %s. It pays %s a share a year in dividends.", dsr_rating(c), money(c->div));
        sh_wrap("<< ", "Management is rated %s.", dsr_mgmtname[dsr_mgmt(d, c)]);
        if (c->held) sh_wrap("<< ", "You hold %lld shares, worth %s.", c->held, money(c->held * c->price));
        sh_row("", ""); sh_row("", "ANALYST'S RATING: %s   (ours)", dsr_analystname[dsr_analyst(d, c)]);
    } else if (!strcmp(r, "diagram")) {
        long long s = c->shares ? c->shares : 1; char p[24]; snprintf(tt, sizeof tt, "DIAGRAM OF HOLDINGS: %s", c->name); *title = tt;
        sh_row("", "OWNERS"); int left = 2;
#define OWN(who, q) do { snprintf(p, sizeof p, "%lld%%", (q) * 100 / s); sh_row("", "%*s[ %-24.24s %5s ]--+", left, "", who, p); } while (0)
        if (c->held) OWN("You", c->held);
        for (int b = 0; b < DSR_BOTS; b++) if (c->bot[b]) { OWN(dsr_slotname(d, b), c->bot[b]); }
        for (int i = 0; i < d->n; i++) if (d->co[i].own[d->pick]) OWN(d->co[i].name, d->co[i].own[d->pick]);
        OWN("Public", c->shares - c->held - dsr_botheld(c));
        sh_box(c->name, c->tick); int any = 0;
        for (int j = 0; j < d->n; j++) if (c->own[j] && d->co[j].shares) { if (!any++) { sh_row("", "%38s|", ""); sh_row("", "HOLDINGS"); } snprintf(p, sizeof p, "%lld%%", c->own[j] * 100 / d->co[j].shares); sh_row(d->co[j].tick, "%38s+--[ %-24.24s %5s ]", "", d->co[j].name, p); }
        if (!any) sh_row("", "It holds no stock in other companies.");
#undef OWN
    } else {
        int hit = !strcmp(r, "research") || !strncmp(r, "profile", 7); for (int i = 0; plain[i]; i++) hit |= !strcmp(r, plain[i]);
        if (!hit) return 0;
        static char o[8][128]; int n = report_lines(d, o, title); for (int i = 0; i < n; i++) sh_wrap("", "%s", o[i]);
    }
    return 1;
}
static void sheet_file(const char *pkg, const char *title) { char sp[PB]; snprintf(sp, sizeof sp, "%s/state/sheet.txt", pkg); FILE *sf = fopen(sp, "w"); if (sf) { fprintf(sf, "%s\n\n", title); for (int i = 0; i < nhd; i++) fprintf(sf, "%s\n", shd[i]); for (int i = 0; i < nsh; i++) fprintf(sf, "%-6s %s\n", sh[i].tick, sh[i].t); fclose(sf); } }
