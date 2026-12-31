/* dsr_cotrop.h - the buttons of dsr_cotrmenus.h. Included by dsr_corpop.h, whose macros it uses. */
static int ct_verb(Dsr *d, const char *verb, const char *typed, char *row, size_t cap, const char **why) {
    static char no[128]; int i = d->pick; DsrCo *c = &d->co[i]; long long v[3]; const char *r = d->report;
    if (strncmp(verb, "kz", 2)) return 0;
    if (!strcmp(r, "bcall") || !strcmp(r, "bput")) r = r[1] == 'p' ? "kzaq1" : "kzaq0"; else if (!strcmp(r, "scall") || !strcmp(r, "sput")) r = r[1] == 'p' ? "kzsq1" : "kzsq0";
#define AT(s) do { if (!corp_rep(r, s, v)) NO("There is nothing to answer here."); } while (0)
    if (PRE("kzwsym")) { int j = corp_sym(d, typed); if (!dsr_control(d, c)) NO("%s", NEEDC); if (j < 0) NO("There is no company with that symbol."); if (j == i) NO("A company cannot trade options on its own stock."); snprintf(row, cap, "PICK|%s\nREPORT|off\nREPORT|cwrite", d->co[j].tick); return 1; }
    { const char *w = ct_who(d, i); if (w && !PRE("kzx-") && !PRE("kzk-") && !PRE("kzen") && !(IS("kzyes") && (corp_rep(r, "kzy", v) || corp_rep(r, "kzk", v)))) NO("%s", w); }
    if (PRE("kzsym")) { AT("kza"); int j = corp_sym(d, verb[5] == '-' ? ARG("kzsym-") : typed); if (j < 0) NO("There is no company with that symbol."); if (j == i) NO("A company cannot trade options on its own stock."); IFNO(ct_owhy(d, i, j, (int)v[0], 1, 1, 1)); GO("kzbq%dq%d", v[0] ? 1 : 0, j); }
    if (PRE("kzm-")) { AT("kzb"); int m = atoi(verb + 4); if (!corp_co(d, v[1]) || (m != 1 && m != 3 && m != 6 && m != 12)) NO("There is nothing to answer here."); GO("kzcq%dq%dq%d", v[0] ? 1 : 0, (int)v[1], m); }
    if (PRE("kzn")) { AT("kzc"); if (!corp_co(d, v[1])) NO("There is nothing to answer here."); int b = (int)v[1], m = (int)v[2]; long long n = verb[3] == '-' ? atoll(verb + 4) : dsr_typedval(typed); if (n < 1) NO("Type a whole number of contracts."); if (n > 10) NO("Options are limited to a tenth of the shares."); IFNO(ct_owhy(d, i, b, (int)v[0], m, ct_oprice(d, b, m), n * ct_opt1(d, b))); GO("kzdq%dq%dq%lld", v[0] ? 1 : 0, b, m * 100 + n); }
    if (PRE("kzx-")) { long long s = atoll(verb + 4); if (!ct_oheld(d, i, s)) NO("It does not hold those options."); GO("kzeq%lld", s); }
    if (PRE("kzen")) { int back = corp_rep(r, "kzh", v); if (!back) AT("kze"); long long s = v[0]; if (back ? s < 0 || s >= DSR_NCOPT || !d->copt[s].on || d->copt[s].by != i || d->copt[s].qty <= 0 : !ct_oheld(d, i, s)) NO(back ? "It has not sold those options." : "It does not hold those options.");
        long long all = llabs(d->copt[s].qty), n = verb[4] == '-' ? all * atoi(verb + 5) / 100 : dsr_typedval(typed); if (n < 1) NO("Type a whole number of shares."); if (n > all) NO("They are on only %lld shares.", all); GO("kz%cq%lldq%lld", back ? 'k' : 'y', s, n); }
    if (PRE("kzq")) { int f = !strncmp(r, "kzfn", 4); AT(f ? "kzfn" : "kzgn"); if (v[0] > (f ? 4 : DSR_NA - 1)) NO("There is nothing to answer here."); int way = v[1] ? 1 : -1; long long most = ct_most(d, i, f, (int)v[0], way), n = verb[3] == '-' ? most * atoi(verb + 4) / 100 : dsr_typedval(typed);
        if (n < 1 && verb[3] == '-' && most > 0) n = 1;
        if (n < 1) NO("Type a whole number, 1 or more."); if (n > most) NO("The most now is %lld.", most); GO("kz%cyq%lldq%dq%lld", f ? 'f' : 'g', v[0], v[1] ? 1 : 0, n); }
    if (PRE("kzvs")) { AT("kzv"); int j = corp_sym(d, verb[4] == '-' ? ARG("kzvs-") : typed); if (j < 0) NO("There is no company with that symbol."); if (j == i) NO("Use Call Bonds for its own bonds."); if (!d->co[j].bonds && !d->cb[i][j]) NO("This company has no bonds."); GO("kzvbq%d", j); }
    if (PRE("kzvy-") || IS("kzvbuy") || IS("kzvsell")) { AT(!strncmp(r, "kzvd", 4) ? "kzvd" : "kzvb");  if (!corp_co(d, v[0])) NO("There is nothing to answer here."); int way = !IS("kzvsell"), pct = 0; if (verb[4] == '-') { if (sscanf(verb, "kzvy-%d-%d", &way, &pct) != 2) NO("There is nothing to answer here."); } long long most = cb_most(d, i, (int)v[0], way ? 1 : -1), n = IS("kzvbuy") || IS("kzvsell") ? dsr_typeddol(typed) * 100 : pct == 100 ? most : most * pct / 100;
        if (n < 100) NO("Type a face value of 1.00 or more."); if (n > most) NO("The most now is %lld.%02lld.", MNY(most)); GO("kzvyq%dq%dq%lld", (int)v[0], way ? 1 : 0, n); }
    if (PRE("kzk-")) { long long s = atoll(verb + 4); if (s < 0 || s >= DSR_NCOPT || !d->copt[s].on || d->copt[s].by != i || d->copt[s].qty <= 0) NO("It has not sold those options."); GO("kzhq%lld", s); }
    if (IS("kzyes")) {
        if (corp_rep(r, "kzk", v)) { long long s = v[0]; if (s < 0 || s >= DSR_NCOPT || !d->copt[s].on || d->copt[s].by != i || d->copt[s].qty <= 0 || !dsr_control(d, c)) NO("It has not sold those options."); long long all = d->copt[s].qty, q = v[1] ? v[1] : all; if (q < 1 || q > all) NO("They are on only %lld shares.", all); long long x = dsr_coval(d, (int)s) / all * q; if (c->cash < x + x * d->fee / 1000) NO("The company has not the cash to buy it back."); if (q == all) ROW("CBKS|%lld", s); ROW("CBKS|%lld|%lld", s, q); }
        if (corp_rep(r, "kzvy", v) && corp_co(d, v[0])) { long long q = v[1] ? v[2] : -v[2]; IFNO(cb_why(d, i, (int)v[0], q)); ROW("CCB|%s|%s|%lld|%lld", c->tick, d->co[v[0]].tick, q, dsr_bondpx(d, &d->co[v[0]])); }
        if (corp_rep(r, "kzd", v) && corp_co(d, v[1])) { int b = (int)v[1], m = (int)(v[2] / 100); long long q = v[2] % 100 * ct_opt1(d, b), px = ct_oprice(d, b, m); IFNO(ct_owhy(d, i, b, (int)v[0], m, px, q)); ROW("COPT|%s|%s|%c|%d|%lld|%lld|%lld", c->tick, d->co[b].tick, v[0] ? 'P' : 'C', m, d->co[b].price, px, q); }
        if (corp_rep(r, "kzy", v)) { if (!ct_oheld(d, i, v[0]) || !dsr_control(d, c)) NO("It does not hold those options."); long long all = -d->copt[v[0]].qty; if (v[1] < 0 || v[1] > all) NO("They are on only %lld shares.", all); if (!v[1] || v[1] == all) ROW("COPTS|%lld", v[0]); ROW("COPTS|%lld|%lld", v[0], v[1]); }
        for (int f = 0; f < 2; f++) if (corp_rep(r, f ? "kzfy" : "kzgy", v)) { long long q = v[1] ? v[2] : -v[2]; IFNO(f ? ct_fwhy(d, i, (int)v[0], q) : ct_gwhy(d, i, (int)v[0], q)); ROW("%s|%s|%lld|%lld", f ? "CHT" : "CGOOD", c->tick, v[0], q); }
        NO("There is nothing to answer here."); }
    return 0;
#undef AT
}
