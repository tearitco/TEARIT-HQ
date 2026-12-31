/* dsr_opmore.h - moves added 2026-12-29: the quotes list windows, Select Corp. by name, typed new-game values, typed splits, a company's own loan,
 * saving over a used number, and the high score. Included once by dsr_op.c. */

/* a typed box that is another verb with a number in it */
static const char *dsr_typedmove(const char *verb, const char *text) {
    static char out[40]; long long v;
    if (strcmp(verb, "tsplit") && strcmp(verb, "trsplit")) return verb;
    v = dsr_typedval(text); if (v < 2 || v > 10) return "badsplit";
    snprintf(out, sizeof out, "%s-%lld", verb[1] == 's' ? "split" : "rsplit", v); return out;
}
/* after a company is chosen in Select Corp.: back to the menu it was opened from (azm General, aze Entity Info), else the window closes */
static void dsr_selrow(const Dsr *d, int i, char *row, size_t sz) {
    const char *back = strncmp(d->report, "az", 2) ? "" : d->report[2] == 'm' ? "\nREPORT|market" : d->report[2] == 'e' ? "\nREPORT|entity" : "\nREPORT|off";
    snprintf(row, sz, "PICK|%s%s", d->co[i].tick, back);
}

/* the names of the players as row fields, |name|name...; at > 0 puts another name there */
static void dsr_seatwords(const Dsr *d, int at, const char *name, char *out, size_t sz) { size_t l = 0; out[0] = 0; for (int k = 0; k < DSR_SEATS; k++) { char own[24]; snprintf(own, sizeof own, "%s", d->su_name[k]); if (!own[0]) snprintf(own, sizeof own, "Player %d", k + 1); l += (size_t)snprintf(out + l, sz - l, "|%s", at == k + 1 ? name : own); } }
/* 1 = the verb was one of these: the row is filled in, or *why says no. An empty row with no reason means the press does nothing. */
static int dsr_moremove(const Dsr *d, const char *verb, const char *text, char *row, size_t sz, const char **why) {
    const DsrCo *c = &d->co[d->pick]; int over = d->out || dsr_gameover(d), n = dsr_qcount(d); static char say[96];
    if (!strcmp(verb, "flim-4") && strchr(text, '-')) {      /* Min/Max Market Value: "200-1000" */
        char lo[24]; long long a, b; snprintf(lo, sizeof lo, "%.*s", (int)strcspn(text, "-"), text); a = dsr_typedval(lo); b = dsr_typedval(strchr(text, '-') + 1);
        if (!a || !b || b < a) *why = "Type the least and the most, such as 200-1000."; else snprintf(row, sz, "FLIM|4|%lld\nFLIM|8|%lld", a, b); return 1; }
    if (!strcmp(verb, "no-last")) { *why = "No other company has been selected yet."; return 1; }
    if (!strcmp(verb, "badsplit")) { *why = "Type a whole number from 2 to 10."; return 1; }
    if (!strcmp(verb, "player")) { snprintf(row, sz, "WHO|you%s", d->report[0] ? "\nREPORT|off" : ""); return 1; }      /* Select Player on the desk closes any window */
    if (!strcmp(verb, "player-menu") && d->who && strcmp(d->report, "entity")) { *why = "You are already trading for yourself."; return 1; }      /* pressed twice it used to do nothing you could see */
    if (!strcmp(verb, "player-menu")) { snprintf(row, sz, "WHO|you%s", !strcmp(d->report, "entity") ? "\nREPORT|player" : ""); return 1; }      /* Player under a menu: the same menu, for you */
    if (!strcmp(verb, "report-chart") && d->who) { row[0] = 0; return 1; }      /* you have no stock price */
    if (!strncmp(verb, "report-az", 9)) { snprintf(row, sz, "REPORT|%.23s", verb + 7); return 1; }
    /* File, Open Saved Game: greyed in the reference while a game is on; Restart asks first and then offers it */
    if (!strcmp(verb, "file-open")) { if (d->played && !over) *why = "A game is under way. Press Restart first, then Open Saved Game."; else snprintf(row, sz, "REPORT|opengame"); return 1; }
    if (over && (!strcmp(verb, "save") || !strncmp(verb, "saveas", 6) || !strncmp(verb, "report-saveas", 13))) { *why = "The game is over. It is too late to save it."; return 1; }
    /* the quotes list */
    if (!strcmp(verb, "watch")) { if (!c->watched && n >= DSR_QMAX) snprintf(row, sz, "REPORT|qdel"); else snprintf(row, sz, "WATCH|%s", c->tick); return 1; }
    if (!strncmp(verb, "qswap-", 6)) { int i = dsr_find(d, verb + 6); if (i < 0 || !d->co[i].watched) *why = "That stock is not on the list."; else if (c->watched) *why = "The selected stock is already on the list."; else snprintf(row, sz, "WATCH|%s\nWATCH|%s\nREPORT|off", d->co[i].tick, c->tick); return 1; }
    if (!strcmp(verb, "watched")) { if (!n) *why = "The quotes list is empty."; else snprintf(row, sz, "REPORT|qsel"); return 1; }
    if (!strncmp(verb, "qpick-", 6)) { int i = dsr_find(d, verb + 6); if (i < 0) *why = "No such company."; else snprintf(row, sz, "PICK|%s\nREPORT|off", d->co[i].tick); return 1; }
    if (!strcmp(verb, "fill")) { snprintf(row, sz, "QFILL|all"); return 1; }
    if (!strcmp(verb, "unwatch") && n >= 5) { snprintf(row, sz, "REPORT|qclear"); return 1; }
    if (!strcmp(verb, "unwatch-yes")) { snprintf(row, sz, "UNWATCH|all\nREPORT|off"); return 1; }
    /* Select Corp.: a symbol, or the first letters of a name */
    if (!strncmp(verb, "sel-", 4)) { int i = dsr_find(d, verb + 4); if (i < 0 || !d->co[i].shares) *why = "No such company."; else dsr_selrow(d, i, row, sz); return 1; }
    if (!strcmp(verb, "lookup")) {
        char key[16], nm[48], sym[12]; int hits = 0, at = -1, k = 0; dsr_letters(text, key, sizeof key);
        for (const char *p = text; *p && k < 11; p++) if (*p > ' ' && *p < 127 && *p != '|') sym[k++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 32 : *p);
        sym[k] = 0; if (!k) { *why = "Type a symbol, or the first letters of a name."; return 1; }
        at = dsr_find(d, sym); if (at >= 0 && d->co[at].shares) { dsr_selrow(d, at, row, sz); return 1; }
        for (int i = 0; key[0] && i < d->n; i++) { dsr_letters(d->co[i].name, nm, sizeof nm); if (d->co[i].shares && !strncmp(nm, key, strlen(key))) { hits++; at = i; } }
        if (!hits) { snprintf(say, sizeof say, "No company has the symbol %s, or a name that starts so.", sym); *why = say; }
        else if (hits == 1) dsr_selrow(d, at, row, sz);
        else snprintf(row, sz, "REPORT|az%cl%s", !strncmp(d->report, "az", 2) && d->report[2] ? d->report[2] : 'x', key);
        return 1; }
    if (!strcmp(verb, "indg-SELECT INDUSTRY")) { snprintf(row, sz, "INDGX|own"); return 1; }
    /* New Game Setup, typed. OURS: 1,000 to 999,999,999 to start with, 1 to 100 years (over 35 is not listed as a high score) */
    if (!strcmp(verb, "tsucash") || !strcmp(verb, "tsuyears")) { long long v = dsr_typedval(text), m = d->su_cash; int y = d->su_years;
        if (verb[3] == 'c') { if (v < 1000) *why = "Type a starting cash from 1000 to 999999999."; else m = v * 100; } else { if (v < 1 || v > 100) *why = "Type a number of years from 1 to 100."; else y = (int)v; }
        if (!*why) snprintf(row, sz, "SETUP|%d|%lld|%d|%d", d->su_bots, m, y, d->su_level ? d->su_level : 1); return 1; }
    /* the reference: a name has at least 5 and at most 20 characters; two players of one name are OURS to refuse */
    if (!strncmp(verb, "tname", 5) && verb[5] >= '1' && verb[5] <= '0' + DSR_SEATS && !verb[6]) { char nm[24], tail[160]; int k = 0, at = verb[5] - '0'; const char *p = text; while (*p == ' ') p++;
        size_t len = strlen(p); while (len && (p[len - 1] == ' ' || p[len - 1] == '\n' || p[len - 1] == '\r')) len--;
        for (size_t i = 0; i < len && k < 21; i++) if (p[i] >= ' ' && p[i] < 127 && p[i] != '|' && p[i] != '=' && p[i] != '$' && p[i] != '"' && p[i] != '<' && p[i] != '>' && p[i] != '&' && p[i] != '\'') nm[k++] = p[i];
        nm[k] = 0; if (k < 5 || k > 20) { snprintf(say, sizeof say, "Type a name for player %d of 5 to 20 characters.", at); *why = say; return 1; }
        for (int j = 0; j < DSR_SEATS; j++) { char o[24]; snprintf(o, sizeof o, "%s", d->su_name[j]); if (!o[0]) snprintf(o, sizeof o, "Player %d", j + 1); if (j != at - 1 && !strcmp(o, nm)) { *why = "Another player has that name already."; return 1; } }
        dsr_seatwords(d, at, nm, tail, sizeof tail); snprintf(row, sz, "SEATS|%d%s", d->su_hum < 1 ? 1 : d->su_hum, tail); return 1; }
    if (!strcmp(verb, "tsuhum") || !strcmp(verb, "tsubots")) { long long v = dsr_typedval(text); int h = d->su_hum < 1 ? 1 : d->su_hum, b = d->su_bots < 0 ? DSR_NPC0 : d->su_bots; char tail[160];
        if (verb[3] == 'b') { if (!strcmp(text, "0")) v = 0; else if (v < 1) v = 99; if (v > DSR_SEATS - h) { snprintf(say, sizeof say, "At most %d: there are 5 players in all.", DSR_SEATS - h); *why = say; } else snprintf(row, sz, "SETUP|%lld|%lld|%d|%d", v, d->su_cash, d->su_years, d->su_level ? d->su_level : 1); return 1; }
        if (v < 1 || v > DSR_SEATS) { *why = "Type how many people play, from 1 to 5."; return 1; }
        dsr_seatwords(d, 0, NULL, tail, sizeof tail); int l = snprintf(row, sz, "SEATS|%lld%s", v, tail); if (b > DSR_SEATS - v) snprintf(row + l, sz - (size_t)l, "\nSETUP|%lld|%lld|%d|%d", DSR_SEATS - v, d->su_cash, d->su_years, d->su_level ? d->su_level : 1); return 1; }
    if (!strcmp(verb, "tsunum")) { long long v = dsr_typedval(text); if (v < 1 || v > d->all) { snprintf(say, sizeof say, "Type a number of companies from 1 to %d.", d->all); *why = say; } else snprintf(row, sz, "SIZE|%lld", v); return 1; }
    /* OURS: 10 to 1000 percent of the universe's own figure */
    if (!strcmp(verb, "tpeople") || !strcmp(verb, "treserves")) { char t[24]; snprintf(t, sizeof t, "%s", text); t[strcspn(t, "%")] = 0; long long v = dsr_typedval(t); if (v < 10 || v > 1000) *why = "Type a percentage from 10 to 1000.";
        else snprintf(row, sz, "ECON|%d|%s|%lld|%lld", d->econ_next, d->uni_next[0] ? d->uni_next : "Earth", verb[1] == 'p' ? v : d->pop_next, verb[1] == 'r' ? v : d->res_next); return 1; }
    /* a company you control borrows from its bank, or repays */
    if (!strncmp(verb, "cob-", 4) || !strcmp(verb, "tcob")) { long long v = verb[0] == 't' ? dsr_typeddol(text) * 100 : dsr_loanpart(d, c, 0, atoi(verb + 4));
        if (verb[0] == 't' && !v) *why = "Type a whole number from 1 to 999999999."; else if (!(*why = dsr_coborwhy(d, c, v))) snprintf(row, sz, "COBOR|%s|%lld", c->tick, v); return 1; }
    if (!strncmp(verb, "cor-", 4) || !strcmp(verb, "tcor")) { long long v = verb[0] == 't' ? dsr_typeddol(text) * 100 : dsr_loanpart(d, c, 1, atoi(verb + 4)); if (verb[0] == 't' && v > cr_canrepay(c)) v = cr_canrepay(c);      /* more than is owed pays it off */
        if (verb[0] == 't' && !v && cr_canrepay(c)) *why = "Type a whole number from 1 to 999999999."; else if (!(*why = dsr_corepwhy(d, c, v))) { if (dsr_cofee(d, c, v)) snprintf(row, sz, "REPORT|corpen%lld", v); else snprintf(row, sz, "COREP|%s|%lld", c->tick, v); } return 1; }      /* a penalty is asked about first, as in the reference game */
    if (!strncmp(verb, "corx-", 5)) { long long v = atoll(verb + 5); if (!(*why = dsr_corepwhy(d, c, v))) snprintf(row, sz, "COREP|%s|%lld\nREPORT|corepay", c->tick, v); return 1; }
    return 0;
}

/* the high score counts games played to their end: a length of 35 years or less, not bankrupt, and no less than you began with */
static void dsr_finish(const char *pkg, int was_over) {
    static Dsr e; char p[4200]; if (was_over || !dsr_load(pkg, &e) || !dsr_gameover(&e) || e.years < 1 || e.years > 35) return;
    snprintf(p, sizeof p, "%s/state/highscores.txt", pkg);
    for (int k = 0; k < e.hum; k++) { long long w = dsr_worthof(&e, k); if (dsr_outof(&e, k) || w < (k == e.seat ? e.begun : e.seats[k].begun)) continue; FILE *f = fopen(p, "a"); if (f) { fprintf(f, "END|%lld|%lld|%d\n", w, e.month, e.level); fclose(f); } }
}
