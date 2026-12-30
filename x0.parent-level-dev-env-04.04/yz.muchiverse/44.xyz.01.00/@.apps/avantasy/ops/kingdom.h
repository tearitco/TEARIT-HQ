/* kingdom.h - the realm's rules, part of avantasy_op (included, one replay, one authority): goods, sites, workers, unrest, officers. Numbers are rows in economy.pdl. */
enum { HIRED, BOUND, FREED, KINDS };
static int post_no(const Row *p) { int k = 0; for (int i = 0; i < nw && &W[i] != p; i++) k += is(&W[i], "POST"); if (k >= 8) { fprintf(stderr, "too many POST rows\n"); exit(2); } return k; }
static int folk_total(int kind) { int v = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "SITE")) v += S.folk[i][kind]; return v; }
static int at_site(int i) { return S.folk[i][HIRED] + S.folk[i][BOUND] + S.folk[i][FREED]; }
static int good_index(const char *id) { Row *g = find("GOOD", id); return g ? (int)(g - W) : -1; }
static int have_good(int g) { return !strcmp(W[g].a, "grain") ? S.food : S.good[g]; }
static void add_good(int g, int n) { if (!strcmp(W[g].a, "grain")) S.food += n; else S.good[g] += n; }
/* remove n workers of one kind, site by site */
static int leave_folk(int kind, int n) { int gone = 0; for (int i = 0; i < nw && n > 0; i++) if (is(&W[i], "SITE")) { int g = n < S.folk[i][kind] ? n : S.folk[i][kind]; S.folk[i][kind] -= g; n -= g; gone += g; } return gone; }
static void clamp_unrest(void) { if (S.unrest < 0) S.unrest = 0; if (S.unrest > 100) S.unrest = 100; }
static int no(int say, const char *why) { if (say) printf("REFUSED %s\n", why); return 3; }
/* the throne room */
static void petition_show(void) { if (!S.petition) { puts("No one waits before the throne."); return; } Row *p = &W[S.petition - 1]; printf("PETITION %s kneels: \"%s\" (answer yes or no)\n", p->b, p->c); }
static void petition_dawn(int say) { int day = S.t / watches() + 1, every = rule("petition_every"), count = 0; if (every < 1 || (day - 1) % every) return;
    for (int i = 0; i < nw; i++) count += is(&W[i], "PETITION");
    if (!count) return;
    int k = ((day - 1) / every - 1) % count;
    for (int i = 0; i < nw; i++) if (is(&W[i], "PETITION") && !k--) { S.petition = i + 1; if (say) petition_show(); return; } }
static int petition_answer(const char *word, int say) {
    if (!S.petition) return no(say, "no one waits before the throne");
    if (strcmp(word, "yes") && strcmp(word, "no")) return no(say, "answer yes or no");
    Row *p = &W[S.petition - 1]; int gold = 0, food = 0, unrest = 0; if (sscanf(*word == 'y' ? p->d : p->e, "%d,%d,%d", &gold, &food, &unrest) != 3) { fprintf(stderr, "bad PETITION %s\n", p->a); exit(2); }
    if (S.gold + gold < 0 || S.food + food < 0) return no(say, "you do not have it to give");
    S.gold += gold; S.food += food; S.unrest += unrest; clamp_unrest(); S.petition = 0; if (say) printf("ANSWERED %s: %s. gold %+d, food %+d, unrest %+d\n", p->a, word, gold, food, unrest); return 0; }
/* each dawn: the sites yield, the workers eat and are paid, then unrest moves; the bound may flee or rise */
static void land_dawn(int say) {
    memset(S.spent, 0, sizeof S.spent); memset(S.acts, 0, sizeof S.acts);
    petition_dawn(say);
    for (int i = 0; i < nw; i++) if (is(&W[i], "SITE") && at_site(i)) {
        int eff = S.folk[i][HIRED] * rule("hired_yield_pct") + S.folk[i][BOUND] * rule("bound_yield_pct") + S.folk[i][FREED] * rule("freed_yield_pct"), g = good_index(W[i].c), per = atoi(W[i].d);
        if (g < 0) { fprintf(stderr, "no GOOD %s\n", W[i].b); exit(2); }
        S.part[i] += eff * per; int made = S.part[i] / 1000; S.part[i] %= 1000;
        add_good(g, made); if (say && made) printf("YIELD %s +%d %s\n", W[i].a, made, W[i].c); }
    int heads = folk_total(HIRED) + folk_total(BOUND) + folk_total(FREED), need = heads * rule("folk_ration"), hungry = 0;
    if (S.food >= need) S.food -= need; else { S.food = 0; hungry = 1; if (say) puts("HUNGRY the workers have not enough"); }
    int paid = folk_total(HIRED) + folk_total(FREED), wages = (paid * rule("wage_per_10") + 9) / 10;
    if (wages && S.gold >= wages) { S.gold -= wages; if (say) printf("WAGES PAID %d gold to %d workers\n", wages, paid); }
    else if (wages) { int go = (folk_total(HIRED) * rule("unpaid_leave_pct") + 99) / 100; go = leave_folk(HIRED, go); if (say) printf("UNPAID WORKERS %d walk away\n", go); }
    int bound = folk_total(BOUND);
    if (!bound) S.unrest -= rule("unrest_decay");
    else S.unrest += (bound * rule("unrest_per_10_bound") + 9) / 10 + (hungry ? rule("hungry_unrest") : 0) - S.troops / rule("guard_per_calm");
    clamp_unrest();
    if (bound && S.unrest >= rule("revolt_at")) {
        int gone = leave_folk(BOUND, bound), lost = 0; for (int i = 0; i < nw; i++) if (standing(&W[i]) && atoi(W[i].j) > 1) { int l = (S.n[i] * rule("revolt_troop_pct") + 99) / 100; S.n[i] -= l; lost += l; } count();
        S.unrest = rule("revolt_after"); if (say) printf("REVOLT the bound rise: %d break free and are gone, %d soldiers are lost\n", gone, lost); }
    else if (bound && S.unrest >= rule("escape_at")) { int gone = leave_folk(BOUND, (bound * rule("escape_pct") + 99) / 100); if (say) printf("ESCAPED %d of the bound slip away in the night\n", gone); }
}
static void realm(void) {
    printf("REALM gold=%d", S.gold); for (int i = 0; i < nw; i++) if (is(&W[i], "GOOD")) printf(" %s=%d", W[i].a, have_good(i)); printf(" unrest=%d\n", S.unrest);
    for (int i = 0; i < nw; i++) if (is(&W[i], "SITE")) printf("SITE %s hired=%d bound=%d freed=%d of %s\n", W[i].a, S.folk[i][HIRED], S.folk[i][BOUND], S.folk[i][FREED], W[i].e);
    printf("ENLISTABLE %d freed\n", folk_total(FREED));
    for (int i = 0; i < nw; i++) if (is(&W[i], "POST")) { int k = post_no(&W[i]), u = S.officer[k]; if (!u) { printf("POST %s vacant\n", W[i].a); continue; }
        Row *o = find("OFFICE", W[u - 1].d); printf("POST %s %s (%s), budget %d a day, spent %d, acts %d of %s\n", W[i].a, W[u - 1].c, W[u - 1].b, S.budget[k], S.spent[k], S.acts[k], o ? o->c : "0"); }
}
/* the post's verb list, with the King's allow and forbid */
static int may(int p, const char *verb) { int k = post_no(&W[p]); char t[80]; snprintf(t, sizeof t, ",%s,", verb);
    if (strstr(S.ban[k], t)) return 0;
    return strstr(W[p].c, t) != NULL || strstr(S.grant[k], t) != NULL; }
/* returns -1 when the command is not one of the realm's */
static int kingdom_act(const char *cmd, const char *arg, int say) {
    char a[64] = "", b[64] = "", c[64] = ""; sscanf(arg, "%63s %63s %63s", a, b, c);
    if (!strcmp(cmd, "buy") || !strcmp(cmd, "sell")) { int g = good_index(a), lots = *b ? atoi(b) : 1; if (g < 0) return no(say, "no such good");
        if (lots < 1 || lots > 100) return no(say, "one to a hundred lots");
        int units = lots * atoi(W[g].e);
        if (*cmd == 'b') { int cost = lots * atoi(W[g].c); if (S.gold < cost) return no(say, "not enough gold"); S.gold -= cost; add_good(g, units); if (say) printf("BOUGHT %d %s for %d gold\n", units, a, cost); }
        else { if (have_good(g) < units) return no(say, "not enough to sell"); add_good(g, -units); S.gold += lots * atoi(W[g].d); if (say) printf("SOLD %d %s for %d gold\n", units, a, lots * atoi(W[g].d)); }
        return 0; }
    if (!strcmp(cmd, "hire") || !strcmp(cmd, "buyfolk") || !strcmp(cmd, "take") || !strcmp(cmd, "free")) {
        Row *s = find("SITE", a); int n = *b ? atoi(b) : 1; if (!s) return no(say, "no such site"); if (n < 1 || n > 100) return no(say, "one to a hundred"); int i = (int)(s - W); if (strcmp(cmd, "free") && find("UNLOCK", a) && locked(a, say)) return 3;
        if (!strcmp(cmd, "free")) { if (S.folk[i][BOUND] < n) return no(say, "not so many are bound there"); S.folk[i][BOUND] -= n; S.folk[i][FREED] += n; S.unrest -= n * rule("free_calm"); clamp_unrest(); if (say) printf("FREED %d at %s; they stay for pay, unrest %d\n", n, a, S.unrest);
        return 0; }
        if (at_site(i) + n > atoi(s->e)) return no(say, "there is no room for so many there");
        if (!strcmp(cmd, "take")) { if (S.troops < (folk_total(BOUND) + n) * rule("take_guard")) return no(say, "not enough soldiers to take so many"); S.folk[i][BOUND] += n; S.unrest += rule("take_unrest"); clamp_unrest(); if (say) printf("TAKEN %d people, now bound at %s, unrest %d\n", n, a, S.unrest);
        return 0; }
        int kind = *cmd == 'h' ? HIRED : BOUND, cost = n * rule(kind == HIRED ? "hire_price" : "bound_price"); if (S.gold < cost) return no(say, "not enough gold");
        S.gold -= cost; S.folk[i][kind] += n; if (kind == BOUND) { S.unrest += rule("buy_unrest"); clamp_unrest(); }
        if (say) printf("%s %d at %s for %d gold%s\n", kind == HIRED ? "HIRED" : "BOUND", n, a, cost, kind == BOUND ? ", and unrest grows" : "");
        return 0; }
    if (!strcmp(cmd, "answer")) return petition_answer(a, say);
    if (!strcmp(cmd, "enlist")) { int n = *a ? atoi(a) : 1; if (n < 1 || n > folk_total(FREED)) return no(say, "not so many freed folk");
        Row *u = find("UNIT", "freedfolk"); if (!u) return no(say, "no levy"); if (S.troops + coming() + n > command_cap()) return no(say, "the King cannot command so many yet"); leave_folk(FREED, n); S.n[u - W] += n; count(); if (say) printf("ENLISTED %d freed folk in the %s\n", n, u->c);
        return 0; }
    if (!strcmp(cmd, "appoint")) { Row *p = find("POST", a); if (!p) return no(say, "no such post"); if (locked("posts", say)) return 3; int k = post_no(p); if (S.officer[k]) return no(say, "that post is held: dismiss first");
        Row *u = unit(b); if (!u || S.n[u - W] <= 0) return no(say, "no such officer stands in your army"); Row *o = find("OFFICE", u->d); if (!o) return no(say, "that rank holds no post");
        for (int j = 0; j < 8; j++) if (S.officer[j] == (int)(u - W) + 1) return no(say, "that officer already holds a post");
        S.officer[k] = (int)(u - W) + 1; S.budget[k] = atoi(o->b); if (say) printf("APPOINTED %s, %s. Budget %d gold and %s acts a day\n", u->c, p->b, S.budget[k], o->c);
        return 0; }
    if (!strcmp(cmd, "dismiss")) { Row *p = find("POST", a); if (!p || !S.officer[post_no(p)]) return no(say, "nobody holds that post"); int k = post_no(p); if (say) printf("DISMISSED %s from %s\n", W[S.officer[k] - 1].c, p->b); S.officer[k] = 0; S.grant[k][0] = S.ban[k][0] = 0;
        return 0; }
    if (!strcmp(cmd, "budget")) { Row *p = find("POST", a); if (!p || !S.officer[post_no(p)]) return no(say, "nobody holds that post"); int k = post_no(p), n = atoi(b); Row *o = find("OFFICE", W[S.officer[k] - 1].d);
        if (!*b || n < 0 || !o || n > atoi(o->b)) return no(say, "more than that rank may be trusted with");
        S.budget[k] = n;
        if (say) printf("BUDGET %s %d a day\n", a, n);
        return 0; }
    if (!strcmp(cmd, "allow") || !strcmp(cmd, "forbid")) { Row *p = find("POST", a); if (!p || !*b || strlen(b) > 20) return no(say, "allow or forbid which post and which word?"); int k = post_no(p), al = *cmd == 'a'; char t[80]; snprintf(t, sizeof t, ",%s,", b);
        if (al && !strstr(p->c, t) && !strstr(p->d, t)) return no(say, "no King's word can give that post that task");
        char *to = al ? S.grant[k] : S.ban[k], *from = al ? S.ban[k] : S.grant[k], *q = strstr(from, t); if (q) memmove(q, q + strlen(t), strlen(q + strlen(t)) + 1);
        if (!strstr(to, t) && strlen(to) + strlen(t) < sizeof S.ban[0]) strcat(to, t);
        if (say) printf("%s %s: %s\n", al ? "ALLOWED" : "FORBIDDEN", a, b);
        return 0; }
    return -1;
}
