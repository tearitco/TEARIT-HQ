/* dsr_sheets.h - the reports of the DSR desk as full sheets (2026-12-29): even-width text in columns with PRINT, OK and, where a line is a company, its
 * symbol to press, as in the reference game. Included once by dsr_manager.c, after report_lines(). A sheet longer than the window comes in pages
 * (REPORT|name+2). Reports with no layout of their own here show the lines report_lines() writes. Figures come only from the replayed ledger. */
#define SH_MAX 160
static struct { char t[120], tick[12]; } sh[SH_MAX]; static int nsh, nhd, sh_buy; static char shd[4][120];
static void sh_row(const char *tick, const char *fmt, ...) {
    if (nsh >= SH_MAX) return;
    va_list a; va_start(a, fmt); vsnprintf(sh[nsh].t, sizeof sh[nsh].t, fmt, a); va_end(a); if (!sh[nsh].t[0]) strcpy(sh[nsh].t, " "); snprintf(sh[nsh].tick, sizeof sh[nsh].tick, "%s", tick); nsh++;
}
static void sh_hd(const char *fmt, ...) { if (nhd >= 4) return; va_list a; va_start(a, fmt); vsnprintf(shd[nhd++], sizeof shd[0], fmt, a); va_end(a); }
static void sh_wrap(const char *lead, const char *fmt, ...) {      /* a sentence, broken at words */
    char s[600]; va_list a; va_start(a, fmt); vsnprintf(s, sizeof s, fmt, a); va_end(a);
    const char *p = s; int first = 1; while (*p) { int n = (int)strlen(p); if (n > 70) { n = 70; while (n > 1 && p[n] != ' ') n--; } sh_row("", "%s%.*s", first ? lead : lead[0] ? "   " : "", n, p); p += n; while (*p == ' ') p++; first = 0; }
}
static int sh_k;      /* 1 = this game's companies are small, so a sheet counts in thousands instead of millions */
static const char *shm(long long c) { return mil(sh_k ? c * 1000 : c); }
static const char *shu(void) { return sh_k ? "(thous.)" : "(millions)"; }
static const char *shpct(long long permille) { static char b[4][16]; static int k; k = (k + 1) & 3; snprintf(b[k], 16, "%s%lld.%lld%%", permille < 0 ? "-" : "", llabs(permille) / 10, llabs(permille) % 10); return b[k]; }
/* earnings a share in the quarter that ended `back` months ago; 0 = history too short */
static int sh_q(const DsrCo *c, int back, long long *e) { int i = c->nh - 1 - back; if (i - 3 < 0) return 0; *e = c->hb[i] - c->hb[i - 3] + c->div / 4; return 1; }
static const char *shq(int ok, long long v) { static char b[4][24]; static int k; k = (k + 1) & 3; snprintf(b[k], 24, "%s", ok ? money(v) : "-"); return b[k]; }
static long long sh_yield(const DsrCo *m) { return m->price ? m->div * 1000 / m->price : 0; }
static void sh_stockrow(const DsrCo *m, long long q, long long basis) { sh_row(m->tick, "%-24.24s %4lld%% %9s %6s %12s %12s", m->name, m->shares ? q * 100 / m->shares : 0, money(m->price), shpct(sh_yield(m)), shm(q * m->price), basis >= 0 ? shm(basis) : "-"); }

static void sh_box(const char *a, const char *b) {      /* the company in the middle of the diagram, centred under the line at column 38 */
    int w = (int)strlen(a), left; if ((int)strlen(b) > w) w = (int)strlen(b); if (w > 50) w = 50;
    left = 38 - (w + 4) / 2; char bar[60]; memset(bar, '-', sizeof bar); bar[w + 2] = 0;
    sh_row("", "%38s|", ""); sh_row("", "%*s+%s+", left, "", bar); sh_row("", "%*s| %-*.50s |", left, "", w, a); sh_row("", "%*s| %-*.50s |", left, "", w, b); sh_row("", "%*s+%s+", left, "", bar);
}

/* fills the sheet for the report in d; 0 when this report is not shown as a sheet */
static int make_sheet(const Dsr *d, const char **title) {
    static const char *const plain[] = {"econ", "rates", "highscore", "credit", "growth", "basis", "advances", "enotes", "pnotes", "coopt", "cofut", "cophys", "world", "about", 0};
    static char tt[96]; const char *r = d->report; const DsrCo *c = &d->co[!strcmp(r, "iproj") || !strcmp(r, "isum") ? ind_rep(d) : d->pick]; nsh = nhd = sh_buy = 0; { long long top = 0; for (int i = 0; i < d->n; i++) if (d->co[i].price * d->co[i].shares > top) top = d->co[i].price * d->co[i].shares; sh_k = top < 10000000000LL; }
    if (!strcmp(r, "corps")) {
        *title = "MY CORPORATIONS"; sh_hd("CLICK ON A SYMBOL TO SELECT THE ACTIVE ENTITY"); sh_hd("%-24s %8s %8s %8s  %-6s %-11s %5s", "", "Prior yr", "Last", "Next", "Credit", "Analyst's", "You"); sh_hd("%-24s %8s %8s %8s  %-6s %-11s %5s", "Company", "quarter", "quarter", "(proj.)", "rating", "rating", "hold");
        for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; if (!dsr_control(d, m)) continue; long long p = 0, l = 0, x = 0; int a = sh_q(m, 12, &p), b = dsr_nextq(d, m, &l, &x);
            sh_row(m->tick, "%-24.24s %8s %8s %8s  %-6s %-11s %4lld%%", m->name, shq(a, p), shq(b, l), shq(b, x), dsr_rating(m), dsr_analystname[dsr_analyst(d, m)], m->shares ? m->held * 100 / m->shares : 0); }
        if (!nsh) sh_row("", "You control no company yet. Buy 20%% of one."); else { sh_row("", ""); sh_row("", "Dividends received so far: %s", money(d->paid_out)); }
    } else if (!strcmp(r, "portfolio") || !strcmp(r, "coport")) {
        int co = r[0] == 'c'; long long v = 0, b = 0; snprintf(tt, sizeof tt, "STOCK AND BOND PORTFOLIO FOR %s", co ? c->name : "YOU"); *title = tt;
        sh_hd("%-24s %5s %9s %6s %12s %12s", "", "Pct.", "Share", "Div.", "Value", "Tax basis"); sh_hd("%-24s %5s %9s %6s %12s %12s", "Company", "held", "price", "yield", shu(), shu());
        for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; long long q = co ? c->own[i] : m->held; if (q) { v += q * m->price; b += co ? 0 : m->paid; sh_stockrow(m, q, co ? -1 : m->paid); } }
        if (!nsh) sh_row("", "No stock is held."); else { sh_row("", "%-24s %5s %9s %6s %12s %12s", "Total stock", "", "", "", shm(v), co ? "" : shm(b)); }
        if (!co) { int any = 0;
            for (int i = 0; i < d->n; i++) if (d->co[i].shorted) { if (!any++) { sh_row("", ""); sh_row("", "SOLD SHORT"); } sh_row(d->co[i].tick, "%-24.24s %lld shares, owing %s", d->co[i].name, d->co[i].shorted, money(d->co[i].shorted * d->co[i].price)); }
            any = 0; for (int i = 0; i < d->n; i++) if (d->co[i].mybonds) { if (!any++) { sh_row("", ""); sh_row("", "BONDS"); } sh_row(d->co[i].tick, "%-24.24s %d.%02d%%  face %s, priced at %lld%%", d->co[i].name, (int)(d->co[i].coupon / 100), (int)(d->co[i].coupon % 100), money(d->co[i].mybonds), dsr_bondpx(d, &d->co[i])); }
            for (int k = 5; k < DSR_NA; k++) if (d->ah[k]) { if (!any++) { sh_row("", ""); sh_row("", "BONDS"); } sh_row("", "%-24s %lld at %s", dsr_kind[k].name, d->ah[k], money(d->ap[k])); } }
    } else if (!strcmp(r, "options")) {
        *title = "PUT AND CALL OPTIONS HELD"; sh_hd("%-20s %-10s %9s %9s %9s %11s %11s", "", "", "Stock", "Strike", "Months", "Basis", "Value"); sh_hd("%-20s %-10s %9s %9s %9s %11s %11s", "Underlying stock", "Type", "price", "price", "left", shu(), shu());
        for (int i = 0; i < DSR_NOPT; i++) if (d->opt[i].on) { const DsrCo *m = &d->co[d->opt[i].co]; char ty[16]; snprintf(ty, sizeof ty, "%s%s", d->opt[i].qty < 0 ? "short " : "", d->opt[i].put ? "put" : "call");
            sh_row(m->tick, "%-20.20s %-10s %9s %9s %9lld %11s %11s", m->name, ty, money(m->price), money(d->opt[i].strike), d->opt[i].exp - d->month, shm(d->opt[i].cost), shm(dsr_optval(d, i))); }
        for (int i = 0; i < DSR_NESO; i++) if (d->eso[i].on) { const DsrCo *m = &d->co[d->eso[i].co]; sh_row(m->tick, "%-20.20s %-10s %9s %9s %9lld %11s %11s", m->name, "executive", money(m->price), money(d->eso[i].strike), d->eso[i].exp - d->month, "-", shm(dsr_esoval(d, i))); }
        if (!nsh) sh_row("", "You have no options."); sh_row("", ""); sh_row("", "Buy them under Buy / Sell; exercise under Other Trans.");
    } else if (!strcmp(r, "futures")) {
        *title = "FUTURES CONTRACTS HELD"; sh_hd("%-20s %-8s %10s %12s %14s", "Commodity", "Side", "Contracts", "Price now", sh_k ? "Value (thou.)" : "Value (mil.)");
        for (int f = 0; f < DSR_NFUT; f++) if (d->fu[f]) sh_row("", "%-20s %-8s %10lld %12s %14s", dsr_kind[f].name, d->fu[f] > 0 ? "long" : "short", llabs(d->fu[f]), money(d->ap[f]), shm(llabs(d->fu[f]) * dsr_contract(f) * d->ap[f]));
        if (d->ixn) sh_row("", "%-20s %-8s %10lld %12s %14s", "Stock Index", d->ixn > 0 ? "long" : "short", llabs(d->ixn), money(dsr_econ(d, 0)), shm(llabs(d->ixn) * DSR_IXMUL * dsr_econ(d, 0)));
        if (!nsh) sh_row("", "You have no futures contracts."); sh_row("", ""); sh_row("", "Trade them under Buy / Sell. 5%% margin, 1%% fee.");
    } else if (!strcmp(r, "physical")) {
        *title = "PHYSICAL COMMODITIES OWNED"; sh_hd("%-20s %12s %12s %14s %14s", "Commodity", "Units", "Price now", sh_k ? "Value (thou.)" : "Value (mil.)", sh_k ? "Cost (thou.)" : "Cost (mil.)");
        for (int k = 0; k < 5; k++) if (d->ah[k]) sh_row("", "%-20s %12lld %12s %14s %14s", dsr_kind[k].name, d->ah[k], money(d->ap[k]), shm(d->ah[k] * d->ap[k]), shm(d->gcost[k]));
        if (!nsh) sh_row("", "You own no physical commodities.");
    } else if (!strcmp(r, "holders")) {
        long long sum = c->shares ? c->shares : 1, pub = c->shares - c->held - dsr_botheld(c); snprintf(tt, sizeof tt, "STOCKHOLDER RECORDS FOR %s (%s)", c->name, c->tick); *title = tt; sh_hd("%-32s %16s %8s", "Shareholder", "Shares", "Percent");
        if (c->held) sh_row("", "%-32s %16lld %7lld%%", "You", c->held, c->held * 100 / sum);
        for (int i = 0; i < d->n; i++) if (d->co[i].own[d->pick]) sh_row(d->co[i].tick, "%-32.32s %16lld %7lld%%", d->co[i].name, d->co[i].own[d->pick], d->co[i].own[d->pick] * 100 / sum);
        for (int b = 0; b < DSR_BOTS; b++) if (c->bot[b]) sh_row("", "bot-%-28d %16lld %7lld%%", b + 1, c->bot[b], c->bot[b] * 100 / sum);
        sh_row("", "%-32s %16lld %7lld%%", "Public", pub, pub * 100 / sum); sh_row("", "%-32s %16lld", "Shares in all", c->shares); sh_row("", "");
        if (c->bonds) sh_row("", "Bonds: %d.%02d%%, %s issued, priced %lld%% of par, you hold %s", (int)(c->coupon / 100), (int)(c->coupon % 100), money(c->bonds), dsr_bondpx(d, c), money(c->mybonds));
        sh_row("", "CONTROLLED BY: %s%s", controller(d, c), c->ceo ? " (you are chief executive)" : "");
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
        sh_hd("%-24s %-16s %14s %-7s %12s", "Company", "Industry", w == 3 ? "Share" : w == 1 ? sh_k ? "Cash (thou.)" : "Cash (mil.)" : w == 2 ? sh_k ? "Losses (thou.)" : "Losses (mil.)" : sh_k ? "Value (thou.)" : "Value (mil.)", " Credit", "Price");
        for (int k = 0; k < 40; k++) { int best = -1; long long top = 0;
            for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; long long v = w == 1 ? m->cash : w == 2 ? m->taxloss : w == 3 ? (dsr_share(d, i) >= 20 ? dsr_share(d, i) : 0) : m->price * m->shares; if (!used[i] && m->shares && v > 0 && (best < 0 || v > top)) { best = i; top = v; } }
            if (best < 0) break; used[best] = 1; const DsrCo *m = &d->co[best]; char v[32]; if (w == 3) snprintf(v, sizeof v, "%lld%%", top); else snprintf(v, sizeof v, "%s", shm(top));
            sh_row(m->tick, "%-24.24s %-16.16s %14s  %-6s %12s", m->name, m->ind, v, dsr_rating(m), money(m->price)); }
        if (!nsh) sh_row("", "None.");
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
            for (int j = 0; j < DSR_NCOPT; j++) if (d->copt[j].on) { const DsrCo *m = &d->co[d->copt[j].by]; sh_row(m->tick, "%-24.24s %-24.24s %-11s %9s %6lld", m->name, d->co[d->copt[j].co].name, d->copt[j].put ? "short put" : "short call", money(d->copt[j].strike), d->copt[j].exp - d->month); }
            if (!nsh) sh_row("", "No company has an options position at present.");
        } else {
            *title = "COMPANIES THAT OWN STOCK IN OTHERS"; sh_hd("%-24s %-24s %8s %14s", "Holder", "Holds", "Percent", sh_k ? "Value (thou.)" : "Value (mil.)");
            for (int i = 0; i < d->n; i++) { const DsrCo *m = &d->co[i]; for (int j = 0; j < d->n; j++) if (m->own[j] && d->co[j].shares) sh_row(m->tick, "%-24.24s %-24.24s %7lld%% %14s", m->name, d->co[j].name, m->own[j] * 100 / d->co[j].shares, shm(m->own[j] * d->co[j].price)); }
            if (!nsh) sh_row("", "No company owns stock in another at present.");
        }
    } else if (!strcmp(r, "ahead")) {
        *title = dsr_gameover(d) ? "GAME OVER: FINAL STANDINGS" : "WHO'S AHEAD?"; sh_hd("%-24s %18s", "Player", sh_k ? "Net worth (thou.)" : "Net worth (mil.)"); long long w[DSR_BOTS + 1]; int used[DSR_BOTS + 1] = {0}, nb = (int)d->nbots < DSR_BOTS ? (int)d->nbots : DSR_BOTS; w[0] = dsr_worth(d);
        for (int b = 0; b < nb; b++) { w[b + 1] = d->bcash[b]; for (int i = 0; i < d->n; i++) w[b + 1] += d->co[i].bot[b] * d->co[i].price; }
        for (int k = 0; k <= nb; k++) { int best = -1; for (int i = 0; i <= nb; i++) if (!used[i] && (best < 0 || w[i] > w[best])) best = i; used[best] = 1; char nm[24]; if (best) snprintf(nm, sizeof nm, "bot-%d", best); else strcpy(nm, "You"); sh_row("", "%d. %-21s %18s", k + 1, nm, shm(w[best])); }
    } else if (!strcmp(r, "bankrupt")) {      /* our own words, in the place where the reference game prints its story */
        *title = "BUSINESS AND WORLD NEWS UPDATE"; sh_row("", ""); sh_row("", "%20s>>>  BREAKING FINANCIAL NEWS  <<<", ""); sh_row("", ""); sh_wrap("", "YOU HAVE GONE BANKRUPT. Every share, bond and commodity you owned was sold to pay what you owed, and you are out of the game."); sh_row("", "");
        sh_wrap("", "Traders say the warning signs were there: borrowed money, big positions and no cash put by for a bad month."); sh_row("", ""); sh_row("", "WHAT HAPPENED"); for (int i = 0; i < d->n_news && i < 8; i++) sh_wrap("- ", "%s", d->news[i]); sh_row("", ""); sh_row("", "File, then Restart or Open Saved Game, to play again.");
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
    } else if (!strcmp(r, "earnings")) {
        long long q = 0, py = 0, pq = 0, l = 0, x = 0; int off = (int)(d->month % 3), a = sh_q(c, off, &q), b = sh_q(c, off + 12, &py), g = sh_q(c, off + 3, &pq); snprintf(tt, sizeof tt, "LATEST EARNINGS REPORT OF %s (%s)", c->name, c->tick); *title = tt;
        if (!a) { sh_row("", "No quarter has ended yet. The next earnings are released on"); sh_row("", "%s.", longdate((d->month / 3 + 1) * 3, 1)); }
        else { static const char *const qn[4] = {"fourth", "first", "second", "third"}; long long end = d->month - off;
            sh_hd("FINANCIAL NEWS REPORT"); sh_hd("QUARTERLY EARNINGS FOR %.40s ANNOUNCED", c->name);
            sh_wrap("", "%s issued a press release, reporting a %s for the %s quarter of %lld. Quarterly income a share was %s%s%s.", c->name, q < 0 ? "loss" : "profit", qn[end / 3 % 4], 2027 + (end - 1) / 12, money(q), b ? " against " : "", b ? shq(1, py) : ""); if (b) sh_row("", "The second figure is for the same quarter a year earlier.");
            sh_row("", ""); sh_wrap("", "Net %s for the quarter was %s %s.", q < 0 ? "loss" : "income", shm(llabs(q * c->shares)), sh_k ? "thousand" : "million"); if (g) sh_wrap("", "Earnings were %s from %s a share the quarter before.", q > pq ? "up" : q < pq ? "down" : "unchanged", money(pq));
            if (dsr_nextq(d, c, &l, &x)) sh_wrap("", "For the next quarter about %s a share is projected.", money(x));
            sh_row("", ""); sh_row("", "%-24s %12s", "Month", "Net worth"); for (int i = c->nh - 1, k = 0; i >= 0 && k < 12; i--, k++) { char when[24]; snprintf(when, sizeof when, "%s", longdate(d->month - (c->nh - 1 - i), 1)); sh_row("", "%-24s %12s", when, money(c->hb[i])); } }
    } else if (!strncmp(r, "profile", 7) && c->kind != 3) {
        long long shs = c->shares > 0 ? c->shares : d->shares, eq = c->book * shs, loans = dsr_loans(c), owed = c->bonds + c->reserve + c->dep, spare = owed + eq - loans, hold = 0; snprintf(tt, sizeof tt, "FINANCIAL PROFILE FOR %s (%s)", c->name, c->tick); *title = tt; sh_hd("(Amounts in %s, except per share amounts)", sh_k ? "thousands" : "millions");
#define AMT(name, v) sh_row("", "  %-40s %16s", name, shm(v))
        for (int j = 0; j < d->n; j++) hold += c->own[j] * d->co[j].price;
        sh_row("", "ASSETS:"); if (!c->kind) { if (c->cash > 0) AMT("Free cash", c->cash); AMT("Business assets and equipment", owed + c->lent + eq - (c->cash > 0 ? c->cash : 0) - hold); }
        else { AMT("Free cash", spare > 0 ? spare : 0); if (c->kind == 1) { AMT("Business loans", c->loan[0]); AMT("Consumer loans", c->loan[1]); AMT("Mortgage loans", c->loan[2]); } AMT("Subprime mortgages", c->loan[3]); }
        AMT("Stock in other companies", hold); sh_row("", "  %-40s %16s", "", "----------------"); AMT("Total assets", c->kind && spare > 0 ? loans + spare : c->kind ? loans : owed + c->lent + eq);
        sh_row("", ""); sh_row("", "LIABILITIES AND EQUITY:"); if (c->bonds) { char t[48]; snprintf(t, sizeof t, "Bonds issued at %lld.%02lld%%", c->coupon / 100, c->coupon % 100); AMT(t, c->bonds); } else AMT("Bonds issued", 0);
        if (c->lent && !c->kind) AMT("Bank loan", c->lent); if (c->kind == 1) { AMT("Deposits", c->dep); AMT("Owed to other banks", spare < 0 ? -spare : 0); } if (c->kind == 2) AMT("Insurance policy reserves", c->dep);
        AMT("Reserve for contingencies", c->reserve); if (c->adv) AMT("Owed to you as an advance", c->adv); AMT("Total liabilities", owed + (c->kind ? 0 : c->lent) + (c->kind && spare < 0 ? -spare : 0)); AMT("Net worth (equity)", eq);
        long long lo = c->hp[0], hi = c->hp[0]; for (int i = 1; i < c->nh; i++) { if (c->hp[i] < lo) lo = c->hp[i]; if (c->hp[i] > hi) hi = c->hp[i]; }
#define FIG(name, ...) do { char v[40]; snprintf(v, sizeof v, __VA_ARGS__); sh_row("", "  %-40s %16s", name, v); } while (0)
        sh_row("", ""); sh_row("", "PER SHARE AND RATIOS:"); FIG("Stock price", "%s", money(c->price)); FIG("Net worth a share", "%s", money(c->book)); FIG("Net worth a share at the start", "%s", money(c->book_start)); FIG("Lowest month-end price", "%s", money(lo)); FIG("Highest month-end price", "%s", money(hi)); FIG("Shares issued", "%lld", shs);
        { long long e = 0; if (dsr_eps(c, 0, &e)) FIG("Earnings a share, last 12 months", "%s", money(e)); } FIG("Dividend a share", "%s", money(c->div)); FIG("Dividend yield", "%s", shpct(sh_yield(c))); FIG("Price to net worth", "%lld%%", c->book ? c->price * 100 / c->book : 0); FIG("Debt to equity", "%lld%%", eq ? (owed + (c->kind ? 0 : c->lent) - c->reserve) * 100 / eq : 0); FIG(sh_k ? "Value of all shares (thousands)" : "Value of all shares (millions)", "%s", shm(c->price * shs)); FIG("Credit rating", "%s", dsr_rating(c));
#undef FIG
#undef AMT
    } else if (!strcmp(r, "diagram")) {
        long long s = c->shares ? c->shares : 1; char p[24]; snprintf(tt, sizeof tt, "DIAGRAM OF HOLDINGS: %s", c->name); *title = tt;
        sh_row("", "OWNERS"); int left = 2;
#define OWN(who, q) do { snprintf(p, sizeof p, "%lld%%", (q) * 100 / s); sh_row("", "%*s[ %-24.24s %5s ]--+", left, "", who, p); } while (0)
        if (c->held) OWN("You", c->held);
        for (int b = 0; b < DSR_BOTS; b++) if (c->bot[b]) { char w[16]; snprintf(w, sizeof w, "bot-%d", b + 1); OWN(w, c->bot[b]); }
        for (int i = 0; i < d->n; i++) if (d->co[i].own[d->pick]) OWN(d->co[i].name, d->co[i].own[d->pick]);
        OWN("Public", c->shares - c->held - dsr_botheld(c));
        sh_box(c->name, c->tick); int any = 0;
        for (int j = 0; j < d->n; j++) if (c->own[j] && d->co[j].shares) { if (!any++) { sh_row("", "%38s|", ""); sh_row("", "HOLDINGS"); } snprintf(p, sizeof p, "%lld%%", c->own[j] * 100 / d->co[j].shares); sh_row(d->co[j].tick, "%38s+--[ %-24.24s %5s ]", "", d->co[j].name, p); }
        if (!any) sh_row("", "It holds no stock in other companies.");
#undef OWN
    } else {
        int hit = !strcmp(r, "research") || !strncmp(r, "profile", 7) || !strcmp(r, "iproj"); for (int i = 0; plain[i]; i++) hit |= !strcmp(r, plain[i]);
        if (!hit) return 0;
        static char o[8][128]; int n = report_lines(d, o, title); for (int i = 0; i < n; i++) sh_wrap("", "%s", o[i]);
    }
    return 1;
}
static void sheet_file(const char *pkg, const char *title) { char sp[PB]; snprintf(sp, sizeof sp, "%s/state/sheet.txt", pkg); FILE *sf = fopen(sp, "w"); if (sf) { fprintf(sf, "%s\n\n", title); for (int i = 0; i < nhd; i++) fprintf(sf, "%s\n", shd[i]); for (int i = 0; i < nsh; i++) fprintf(sf, "%-6s %s\n", sh[i].tick, sh[i].t); fclose(sf); } }
