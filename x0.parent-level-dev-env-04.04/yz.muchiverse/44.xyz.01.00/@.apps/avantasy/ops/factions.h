/* factions.h - favour, deeds and parley, part of avantasy_op (included, one replay, one authority). Every faction, deed and price is a row in factions.pdl. */
#define FAC 8
static int fac_no(const Row *f) { int k = 0; for (int i = 0; i < nw && &W[i] != f; i++) k += is(&W[i], "FACTION"); if (k >= FAC) { fprintf(stderr, "too many FACTION rows\n"); exit(2); } return k; }
static void favour(const char *id, int by, int rivals) { Row *f = find("FACTION", id); if (!f) { fprintf(stderr, "no FACTION %s\n", id); exit(2); } int k = fac_no(f); S.stand[k] += by; if (S.stand[k] > 100) S.stand[k] = 100; if (S.stand[k] < -100) S.stand[k] = -100;
    if (rivals && by > 0) for (int i = 0; i < nw; i++) if (is(&W[i], "RIVAL") && !strcmp(W[i].a, id)) favour(W[i].b, -(by * atoi(W[i].c) / 100), 0); }
static int ally_bonus(void) { int v = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "FACTION") && S.ally[fac_no(&W[i])]) v += rule("ally_strike_pct"); return v; }
static void faction_dawn(int say) { for (int i = 0; i < nw; i++) if (is(&W[i], "FACTION") && S.trade[fac_no(&W[i])]) { S.gold += rule("trade_gold"); if (say) printf("TRADE with %s: +%d gold\n", W[i].b, rule("trade_gold")); } }
static const char *mood(int s) { return s >= 40 ? "friends" : s >= 10 ? "warm" : s > -10 ? "watchful" : s > -40 ? "cold" : "enemies"; }
static void factions_show(void) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "FACTION")) { int k = fac_no(&W[i]); printf("FACTION %s: %s, standing %d (%s)%s%s\n", W[i].a, W[i].b, S.stand[k], mood(S.stand[k]), S.trade[k] ? ", trading" : "", S.ally[k] ? ", allied" : ""); }
    for (int i = 0; i < nw; i++) if (is(&W[i], "DEED")) printf("DEED %s (%s): %s%s\n", W[i].a, W[i].b, W[i].c, S.done[i] ? " [done]" : "");
    for (int i = 0; i < nw; i++) if (is(&W[i], "FAVOUR")) printf("FAVOUR %s at standing %s: %s%s\n", W[i].a, W[i].b, W[i].e, S.stand[fac_no(find("FACTION", W[i].a))] >= atoi(W[i].b) ? " [yours]" : "");
    for (int i = 0; i < nw; i++) if (is(&W[i], "TERM")) printf("TERM offer <faction> %s: %s (needs standing %d, costs %d gold)\n", W[i].a, W[i].e, atoi(W[i].b), atoi(W[i].c)); }
static int beaten(const char *room) { int k = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "FOE")) { if (!strcmp(W[i].a, room) && S.beaten[k]) return 1; k++; } return 0; }
/* returns -1 when the command is not one of these */
static int faction_act(const char *cmd, const char *arg, int say) {
    char a[64] = "", b[64] = ""; sscanf(arg, "%63s %63s", a, b);
    if (!strcmp(cmd, "deed")) { Row *d = find("DEED", a); if (!d) return no(say, "no such deed (type factions to see them)"); if (S.done[d - W]) return no(say, "that deed is already done");
        const char *kind = d->d; int n = atoi(d->e);
        if (!strcmp(kind, "rout")) { if (!beaten(d->e)) { if (say) printf("REFUSED not yet done: rout the foe in the %s first\n", d->e); return 3; } }
        else if (!strcmp(kind, "rations")) { if (S.food < n) return no(say, "not enough rations to send"); S.food -= n; }
        else if (!strcmp(kind, "gold")) { if (S.gold < n) return no(say, "not enough gold"); S.gold -= n; }
        else if (!strcmp(kind, "soldiers")) { if (S.troops < n) return no(say, "not enough soldiers to show them"); }
        else { fprintf(stderr, "bad DEED kind %s\n", kind); exit(2); }
        for (int e = 0; e < ERRANDS; e++) if (S.errand[e].unit && S.errand[e].deed == (int)(d - W)) return no(say, "someone is already on that errand");
        deed_done(d, say); return 0; }
    if (!strcmp(cmd, "offer")) { Row *f = find("FACTION", a), *t = find("TERM", b); if (!f) return no(say, "no such faction (type factions to see them)"); if (!t) return no(say, "no such offer: gift, trade, alliance, levy, truce, demand or war");
        int k = fac_no(f), need = atoi(t->b), cost = atoi(t->c);
        if (S.stand[k] < need) { if (say) printf("REFUSED %s will not hear of it: their standing is %d, it takes %d\n", f->b, S.stand[k], need); return 3; }
        if (S.gold < cost) return no(say, "not enough gold");
        if (!strcmp(b, "trade")) { if (S.trade[k]) return no(say, "you already trade with them"); S.trade[k] = 1; }
        else if (!strcmp(b, "alliance")) { if (S.ally[k]) return no(say, "you are already allied"); S.ally[k] = 1; }
        else if (!strcmp(b, "levy")) { if (S.lent[k]) return no(say, "they have already lent what they can"); Row *u = first_of_race(); int room = command_cap() - S.troops - coming(), n = rule("levy_soldiers"); if (n > room) n = room; if (!u || n < 1) return no(say, "the King cannot command more soldiers yet"); S.lent[k] = 1; S.n[u - W] += n; count(); if (say) printf("LEVY %d soldiers join your %s\n", n, u->c); }
        else if (!strcmp(b, "truce")) { if (S.stand[k] >= 0) return no(say, "there is no quarrel to mend"); }
        else if (!strcmp(b, "demand")) { if (S.troops < atoi(f->d)) { favour(a, -10, 0); if (say) printf("LAUGHED AT %s are %s strong and you are %d. Standing %d.\n", f->b, f->d, S.troops, S.stand[k]); return 0; } S.gold += rule("demand_gold"); S.trade[k] = S.ally[k] = 0; }
        else if (!strcmp(b, "war")) { S.trade[k] = S.ally[k] = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "RIVAL") && !strcmp(W[i].a, a)) favour(W[i].b, rule("war_rival_gain"), 0); }
        S.gold -= cost; favour(a, atoi(t->d), !strcmp(b, "gift")); if (say) printf("ANSWER %s: %s agreed. Standing %d (%s).\n", f->b, b, S.stand[k], mood(S.stand[k])); return 0; }
    return -1;
}
