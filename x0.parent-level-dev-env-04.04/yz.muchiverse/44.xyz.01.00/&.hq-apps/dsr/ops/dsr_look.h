/* dsr_look.h - the lookup windows and the words of the desk (2026-12-29): Select Corp. by name, the quotes list's questions, swaps opened from a rate's
 * chart, splits, a company's loan, all headlines and My News. Included once by dsr_manager.c after dsr_menus.h, whose buttons it uses. */

/* money with commas, and the unit the desk writes amounts in. The reference counts in millions; OURS: a small fortune is written in dollars or
 * thousands, a huge one in billions, so that the figures can be read and a trade can be seen in them */
static const char *moneyc(long long v) {
    static char b[32][40]; static int k; char *o = b[k = (k + 1) & 31], w[24]; int j = 0, n = snprintf(w, sizeof w, "%lld", llabs(v) / 100); if (v < 0) o[j++] = '-';
    for (int i = 0; i < n; i++) { if (i && (n - i) % 3 == 0) o[j++] = ','; o[j++] = w[i]; }
    snprintf(o + j, 40 - (size_t)j, ".%02lld", llabs(v) % 100); return o;
}
static int unit_of(long long v) { v = llabs(v); return v < 10000000LL ? 0 : v < 10000000000LL ? 1 : v < 10000000000000LL ? 2 : 3; }
static const char *in_unit(int u, long long v) { return u == 0 ? moneyc(v) : u == 1 ? mil(v * 1000) : u == 2 ? mil(v) : mil(v / 1000); }
static const char *const unit_word[4] = {"Dollars", "Thousands", "Millions", "Billions"}, *const unit_mark[4] = {"", " K.", " M.", " B."};

/* a company named in a headline, by symbol or by its whole name, and what it is to you: 1 = your own position or control, 2 = held by a company you control */
static int names_co(const DsrCo *m, const char *s) {
    size_t len = strlen(m->tick); if (strlen(m->name) > 3 && strstr(s, m->name)) return 1;
    for (const char *p = len ? strstr(s, m->tick) : NULL; p; p = strstr(p + 1, m->tick)) if ((p == s || !(p[-1] >= 'A' && p[-1] <= 'Z')) && !(p[len] >= 'A' && p[len] <= 'Z')) return 1;
    return 0;
}
static int tie_to(const Dsr *d, int i) {
    const DsrCo *m = &d->co[i]; if (m->held > 0 || m->shorted > 0 || dsr_control(d, m)) return 1;
    for (int k = 0; k < DSR_NOPT; k++) if (d->opt[k].on && d->opt[k].co == i) return 1;
    for (int k = 0; k < DSR_NESO; k++) if (d->eso[k].on && d->eso[k].co == i) return 1;
    for (int k = 0; k < d->n; k++) if (d->co[k].own[i] > 0 && dsr_control(d, &d->co[k])) return 2;
    return 0;
}
static int news_tie(const Dsr *d, const char *s) { int best = 0; for (int i = 0; i < d->n; i++) if (names_co(&d->co[i], s)) { int t = tie_to(d, i); if (t == 1) return 1; if (t) best = 2; } return best; }

static int make_sheet_c(const Dsr *d, const char **title) {
    const char *r = d->report; int all = !strcmp(r, "allnews"); if (!all && strcmp(r, "news")) return 0;
    nsh = nhd = sh_buy = 0;
    if (all) { *title = "RECENT NEWS HEADLINES"; for (int i = 0; i < d->n_wire; i++) sh_wrap("- ", "%s", d->wire[i]); if (!nsh) sh_row("", "There is no news yet."); return 1; }
    static const char *const part[4] = {"HEADLINES REGARDING YOU", "HEADLINES ON STOCK YOU HOLD OR CONTROL", "HEADLINES ON STOCK YOU OWN ONLY THROUGH A COMPANY", "WORLD HEADLINES"};
    *title = "MY NEWS";
    for (int p = 0; p < 4; p++) { int any = 0;
        for (int i = 0; i < d->n_wire; i++) { const char *w = d->wire[i]; int world = !strncmp(w, "WORLD NEWS: ", 12), t = d->wyou[i] ? 0 : world ? 3 : news_tie(d, w); if (t != p || (!t && !d->wyou[i])) continue;
            if (!any++) sh_row("", "%s", part[p]); sh_wrap("- ", "%s", world ? w + 12 : w); }
        if (!any && p < 2) { sh_row("", "%s", part[p]); sh_row("", "  None."); any = 1; }
        if (any) sh_row("", ""); }
    return 1;
}

/* the names behind Select Corp.: report az<from><list>, from = x desk, m General, e Entity Info; list = nothing (the letters), l<letters>[page],
 * r[page] (the letters that have no button), i (industries), i<k>[p<page>] */
#define AZ_LET 19      /* letter buttons that fit the small window */
#define AZ_ROWS 17
static const Dsr *az_d; static int az_cmp(const void *a, const void *b) { return strcmp(az_d->co[*(const int *)a].name, az_d->co[*(const int *)b].name); }
static void make_az(const Dsr *d, const char **title) {
    static char tt[80]; char v[32], key[24], let[27], ind[NIG][20]; int num[NIG], from = d->report[2] ? d->report[2] : 'x', nl = 0, page = 1, hit[DSR_MAX], n = 0, k = -1; const char *q = d->report[2] ? d->report + 3 : "";
    for (int i = 0; i < d->n; i++) { char f[4]; dsr_letters(d->co[i].name, f, 2); if (!f[0] || !d->co[i].shares) continue; int j = nl; for (int x = 0; x < nl; x++) if (let[x] == f[0]) j = -1; if (j < 0) continue; while (j > 0 && let[j - 1] > f[0]) { let[j] = let[j - 1]; j--; } let[j] = f[0]; nl++; }
    *title = "SELECT CORPORATION"; snprintf(key, sizeof key, "%s", *q ? q + 1 : "");
    if (*q == 'i') { int m = dsr_inds(d, ind, num); int ord[NIG]; for (int i = 0; i < m; i++) { int j = i; ord[i] = i; while (j > 0 && strcmp(ind[ord[j - 1]], ind[ord[j]]) > 0) { int x = ord[j]; ord[j] = ord[j - 1]; ord[--j] = x; } }
        if (!key[0]) { mn_t("Choose an industry."); for (int i = 0; i < m && i < 21; i++) { snprintf(v, sizeof v, "report-az%ci%d", from, ord[i]); mn_b(v, "%s (%d)", ind[ord[i]], num[ord[i]]); } snprintf(v, sizeof v, "report-az%c", from); mn_b(v, "By Name"); mn_b("report-off", "Cancel"); return; }
        char *p = strchr(key, 'p'); if (p) { page = atoi(p + 1); *p = 0; } k = atoi(key); if (k >= m) k = 0; if (m) snprintf(tt, sizeof tt, "SELECT CORPORATION: %s", ind[k]); else tt[0] = 0; *title = tt;
        for (int i = 0; m && i < d->n; i++) if (d->co[i].shares && !strcmp(d->co[i].ind, ind[k])) hit[n++] = i;
    } else if (*q == 'l' || *q == 'r') { char *p = key; while (*p >= 'a' && *p <= 'z') p++; page = atoi(p); *p = 0; if (page < 1) page = 1;
        for (int i = 0; i < d->n; i++) { char nm[48]; dsr_letters(d->co[i].name, nm, sizeof nm); if (d->co[i].shares && (*q == 'l' ? !strncmp(nm, key, strlen(key)) : nl >= AZ_LET && nm[0] >= let[AZ_LET - 1])) hit[n++] = i; }
    } else {
        mn_t("Type the stock symbol of a company, or the first letters of its name."); mn_t(" "); mn_t("Or press the letter its name begins with."); mn_t(" "); mn_t("%d companies are listed.", d->n);
        for (int i = 0; i < nl && i < AZ_LET; i++) { int rest = i == AZ_LET - 1 && nl > AZ_LET; if (rest) snprintf(v, sizeof v, "report-az%cr", from); else snprintf(v, sizeof v, "report-az%cl%c", from, let[i]); mn_b(v, rest ? "%c to %c" : "%c", let[i] - 32, let[nl - 1] - 32); }
        snprintf(v, sizeof v, "report-az%ci", from); mn_b(v, "By Industry"); mn_b("report-off", "Cancel"); mn_type("lookup", "Symbol or first letters: "); return;
    }
    az_d = d; qsort(hit, (size_t)n, sizeof hit[0], az_cmp); int pages = (n + AZ_ROWS - 1) / AZ_ROWS; if (page > pages) page = pages; if (page < 1) page = 1;
    mn_t("Press the company you want."); mn_t(" "); mn_t("%d compan%s here.", n, n == 1 ? "y" : "ies"); if (pages > 1) mn_t("Page %d of %d.", page, pages);
    for (int i = (page - 1) * AZ_ROWS; i < n && i < page * AZ_ROWS; i++) { snprintf(v, sizeof v, "sel-%s", d->co[hit[i]].tick); mn_b(v, "%.44s (%s)", d->co[hit[i]].name, d->co[hit[i]].tick); }
    if (pages > 1) { int to = page < pages ? page + 1 : 1; if (*q == 'i') snprintf(v, sizeof v, "report-az%ci%dp%d", from, k, to); else snprintf(v, sizeof v, "report-az%c%c%.12s%d", from, *q, key, to); mn_b(v, "More Names"); }
    snprintf(v, sizeof v, "report-az%c%s", from, *q == 'i' ? "i" : ""); mn_b(v, "Back"); mn_b("report-off", "Cancel");
}

static int make_menu_c(const Dsr *d, const char **title) {
    static char tt[96]; const char *r = d->report; const DsrCo *c = &d->co[d->pick]; char v[32]; int g; nmn = nmt = mn_box = 0;
    if (!strncmp(r, "az", 2)) { make_az(d, title); return 1; }
    if (!strcmp(r, "swp") || !strcmp(r, "swl") || !strcmp(r, "sws")) {      /* TRADE on the chart of the prime, long or short rate */
        int k = r[2]; long long rate = dsr_swrate(d, k); const char *nm = k == 'l' ? "Long Bond" : k == 's' ? "Short Bond" : "Prime"; snprintf(tt, sizeof tt, "INTEREST RATE SWAP: %s RATE", k == 'l' ? "LONG" : k == 's' ? "SHORT" : "PRIME"); *title = tt;
        mn_t("The %s rate is %lld.%02lld%% now.", nm, rate / 100, rate % 100); mn_t(" ");
        if (d->who || !dsr_control(d, c)) { mn_t("Only a company you control can make a swap."); if (d->who) mn_t("Select one of your companies first."); else mn_t("You do not control %s.", c->name); mn_b("report-corps", "My Corporations"); mn_b("report-off", "Close"); return 1; }
        mn_t("%s swaps today's rate for the rate of each month to come, on %s, for a year.", c->name, money(c->book * c->shares)); mn_t(" ");
        if (c->swleft) { long long w = dsr_swpay(d, c, 1); mn_t("It has a swap now: it %s %lld.%02lld%% fixed on the %s rate, %d month%s left.", c->swlong ? "gets" : "pays", c->swfix / 100, c->swfix % 100, c->swk == 'l' ? "long" : c->swk == 's' ? "short" : "prime", c->swleft, c->swleft == 1 ? "" : "s"); mn_t("At today's rate it %s %s a month.", w < 0 ? "pays" : "gets", money(llabs(w))); mn_b("swapx", "End the Swap"); }
        else { mn_t("Getting the fixed rate gains when rates fall. Paying it gains when they rise."); snprintf(v, sizeof v, "swap-%c-r", k); mn_b(v, "Get Fixed %lld.%02lld%%, Pay the Changing Rate", rate / 100, rate % 100); snprintf(v, sizeof v, "swap-%c-p", k); mn_b(v, "Pay Fixed %lld.%02lld%%, Get the Changing Rate", rate / 100, rate % 100); }
        mn_b("report-swaps", "All Rates"); mn_b("report-off", "Close"); return 1;
    }
    if (!strcmp(r, "dosplit") || !strcmp(r, "dorsplit")) {
        int rev = r[2] == 'r', f[4] = {2, rev ? 5 : 3, rev ? 8 : 4, 10}; snprintf(tt, sizeof tt, "%s: %s", rev ? "REVERSE SPLIT" : "STOCK SPLIT", c->tick); *title = tt;
        if (d->who || !dsr_control(d, c)) { mn_t("Only a company you control can split its stock."); mn_b("report-corps", "My Corporations"); mn_b("report-off", "Close"); return 1; }
        mn_t("%s trades at %s, with %lld shares.", c->name, money(c->price), c->shares); mn_t(" ");
        if (rev) { mn_t("How many old shares make one new share? Any number from 2 to 10."); mn_t(" "); mn_t("The price must be under 100.00."); } else { mn_t("How many new shares for each old one? Any number from 2 to 10."); mn_t(" "); mn_t("The price must be 10.00 or more, and at least 3.00 after the split."); }
        mn_t(" "); mn_t("What your holding is worth does not change.");
        for (int i = 0; i < 4; i++) { snprintf(v, sizeof v, "%ssplit-%d", rev ? "r" : "", f[i]); mn_b(v, rev ? "1 for %d" : "%d for 1", f[i]); }
        mn_type(rev ? "trsplit" : "tsplit", "Type a number, 2 to 10: "); mn_b("report-misc", "Cancel"); return 1;
    }
    if (!strcmp(r, "coborrow") || !strcmp(r, "corepay")) {
        int pay = r[2] == 'r', b = dsr_cobank(d, c); long long rate = dsr_corate(d, c), room = dsr_coroom(d, c); snprintf(tt, sizeof tt, "%s: %s", pay ? "REPAY LOAN" : "BORROW MONEY", c->tick); *title = tt;
        if (d->who || !dsr_control(d, c) || c->kind == 1) { mn_t("Select a company you control first. A bank borrows and repays by itself."); mn_b("report-corps", "My Corporations"); mn_b("report-off", "Close"); return 1; }
        mn_t("%s has %s in cash.", c->name, money(c->cash)); if (b >= 0) mn_t("Its bank is %s.", d->co[b].name); mn_t("Rate: %lld.%02lld%% a year.", rate / 100, rate % 100); mn_t(" ");
        if (c->g9) mn_t("It owes %s and is rated %s.", money(cr_canrepay(c)), dsr_rating(c)); else mn_t("It has drawn %s.", money(c->drawn)); mn_t("Unused line of credit: %s.", money(room));
        if (pay && dsr_cofee(d, c, 5000)) { mn_t(" "); mn_t("Paying early costs 2%% of the sum repaid, because you do not control its bank."); }
        for (int k = 25; k <= 100; k *= 2) { snprintf(v, sizeof v, "%s-%d", pay ? "cor" : "cob", k); mn_b(v, "%d%%: %s", k, money(dsr_loanpart(d, c, pay, k))); }
        mn_type(pay ? "tcor" : "tcob", "How many dollars? "); mn_b(pay ? "report-coborrow" : "report-corepay", pay ? "To Borrow" : "To Repay"); mn_b("report-off", "Close"); return 1;
    }
    if (!strncmp(r, "corpen", 6)) {      /* the warning before a company pays its loan back early at levels 3 and 4 */
        long long q = atoll(r + 6), fee = dsr_cofee(d, c, q); int b = dsr_cobank(d, c); *title = "WARNING: PREPAYMENT PENALTY";
        mn_t("Because this is an early repayment of a corporate loan, %s will incur a 2%% prepayment penalty.", c->name); mn_t(" "); mn_t("Repayment: %s.", money(q)); mn_t("Penalty: %s.", money(fee)); if (b >= 0) mn_t("There is no penalty when you control the lending bank, %s.", d->co[b].name); mn_t(" ");
        mn_t("Do you wish to make the repayment and incur the penalty?"); snprintf(v, sizeof v, "corx-%lld", q); mn_b(v, "Yes"); mn_b("report-corepay", "No"); return 1; }
    if (sscanf(r, "over%d", &g) == 1) { *title = "REPLACE SAVED GAME?"; mn_t("Game %d already holds a saved game.", g); mn_t(" "); mn_t("Do you want to save this game over it?"); snprintf(v, sizeof v, "saveasy-%d", g); mn_b(v, "Yes, Replace It"); mn_b("report-saveas", "No"); return 1; }
    if (!strcmp(r, "qsel") || !strcmp(r, "qdel")) {
        int del = r[1] == 'd'; *title = del ? "THE QUOTES LIST IS FULL" : "SELECT FROM THE QUOTES LIST"; if (del) { mn_t("The list holds %d stocks.", DSR_QMAX); mn_t(" "); mn_t("Which one should %s take the place of?", c->name); } else mn_t("Which company do you want to select?");
        for (int i = 0, n = 0; i < d->n && n < DSR_QMAX; i++) if (d->co[i].watched) { n++; snprintf(v, sizeof v, "%s-%s", del ? "qswap" : "qpick", d->co[i].tick); mn_b(v, "%.44s (%s)", d->co[i].name, d->co[i].tick); }
        mn_b("report-off", "Cancel"); return 1;
    }
    if (!strcmp(r, "qclear")) { *title = "CLEAR THE QUOTES LIST?"; mn_t("The list holds %d stocks.", dsr_qcount(d)); mn_t(" "); mn_t("Take them all off?"); mn_b("unwatch-yes", "Yes"); mn_b("report-off", "No"); return 1; }
    return 0;
}

/* the line above the headlines: the answer to the last press, or why it was refused */
static const char *desk_msg(const Dsr *d) {
    if (d->nwhy > 0) return d->why;
    if (!d->quiet || !d->said || !strncmp(d->last, "Month ", 6) || !strncmp(d->last, "Your turn", 9)) return "";
    return d->last;
}
/* a name that fits the one line above the Symbol box: a longer one took a second line and ran into it. Cut at a word */
static const char *fit_name(const Dsr *d, const char *s) {
    static char o[48]; size_t most = d->mid ? 29 : 34; snprintf(o, sizeof o, "%s", s); if (strlen(o) <= most) return o;
    o[most] = 0; char *p = strrchr(o, ' '); if (p && p > o + 8) *p = 0; return o;
}
/* the ticker strip: whole entries only, and each day starts two companies further on, so that every company comes by (the reference scrolls) */
static void make_tape(const Dsr *d, char *out, size_t cap) {
    size_t t = 0, most = d->mid ? 78 : 92; int from = d->n ? (int)(dsr_today(d) * 2 % d->n) : 0; out[0] = 0;
    for (int k = 0; k < d->n; k++) { const DsrCo *m = &d->co[(from + k) % d->n]; char e[96]; long long ch = m->price - m->last_price; if (!m->shares) continue;
        int len = snprintf(e, sizeof e, "%s%s (%s) %s %s%s", t ? "  " : "", m->name, m->tick, money(m->price), ch >= 0 ? "+" : "", money(ch)); if (t + (size_t)len > most && t) break; t += (size_t)snprintf(out + t, cap - t, "%s", e); }
}
