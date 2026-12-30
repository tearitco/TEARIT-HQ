/* afield.h - what happens away from the army, part of avantasy_op (included, one replay, one authority): officers sent on deeds, faction favours,
 * lands taken from others and taxed, and the framed text view. Every number is a row in afield.pdl; with no rows all of it is off.
 * FAVOUR: a=faction b=standing needed c=kind (food|kit|book|pass) d=percent off, or the room for pass e=words.
 * CONQUEST: a=id b=name c=room it is reached from d=who holds it e=garrison f=their formation g=gold a day h=rations a day.
 * TAXRATE: a=level b=percent of the yield taken c=anger added a day e=words. */
static int opt(const char *k, int d) { Row *r = find("RULE", k); return r ? atoi(r->b) : d; }
/* the best favour of one kind a friendly faction grants; for `pass`, 1 when some faction opens the way out of this room */
static int boon(const char *kind) { int v = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "FAVOUR") && !strcmp(W[i].c, kind)) {
        Row *f = find("FACTION", W[i].a); if (!f) { fprintf(stderr, "no FACTION %s\n", W[i].a); exit(2); }
        if (S.stand[fac_no(f)] < atoi(W[i].b)) continue;
        int got = !strcmp(kind, "pass") ? !strcmp(W[i].d, W[S.room].a) : atoi(W[i].d); if (got > v) v = got; }
    return v; }
static void deed_done(const Row *d, int say) { S.done[d - W] = 1; S.gold += atoi(d->f); favour(d->b, atoi(d->g), 1); if (levels_on()) S.king_xp += rule("xp_chest");
    if (say) printf("DEED DONE %s. Gold +%d, standing with %s now %d.\n", d->c, atoi(d->f), d->b, S.stand[fac_no(find("FACTION", d->b))]); }
/* errands: an officer and an escort leave for errand_days dawns */
static int errand_of(int unit_at) { for (int e = 0; e < ERRANDS; e++) if (S.errand[e].unit == unit_at + 1) return e; return -1; }
static int errand_away(void) { int v = 0; for (int e = 0; e < ERRANDS; e++) if (S.errand[e].unit) v += 1 + S.errand[e].escort; return v; }
static void errand_dawn(int say) {
    for (int e = 0; e < ERRANDS; e++) { if (!S.errand[e].unit || --S.errand[e].days > 0) continue;
        int at = S.errand[e].unit - 1, from = S.errand[e].from, n = S.errand[e].escort; const Row *d = &W[S.errand[e].deed], *u = &W[at]; int ok = 1;
        if (!strcmp(d->d, "rout")) { int k = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "FOE")) {
                if (!strcmp(W[i].a, d->e) && !S.beaten[k]) { int power = (n * atoi(W[from].e) + atoi(u->e)) / 100 * opt("errand_days", 2), foes = S.foe[i];
                    int lost = (foes * opt("errand_loss_pct", 25) + 99) / 100; if (lost > n) lost = n; n -= lost;
                    ok = power >= foes; if (say && lost) printf("ERRAND %s: %d of the escort fell\n", u->c, lost);
                    if (ok) { S.foe[i] = 0; S.beaten[k] = 1; S.down_at[k] = S.t / watches() + 1; } }
                k++; } }
        S.n[at] = 1; S.n[from] += n; memset(&S.errand[e], 0, sizeof S.errand[e]); count();
        if (say) printf("RETURNED %s with %d of the escort\n", u->c, n);
        if (!ok) { if (say) printf("ERRAND FAILED %s: they were too few\n", d->c); }
        else if (!S.done[d - W]) deed_done(d, say); }
}
/* lands */
static int land_no(const Row *l) { int k = 0; for (int i = 0; i < nw && &W[i] != l; i++) k += is(&W[i], "CONQUEST"); if (k >= CONQUESTS) { fprintf(stderr, "too many CONQUEST rows\n"); exit(2); } return k; }
static int land_left(const Row *l) { return atoi(l->e) - S.land_hurt[land_no(l)]; }
static Row *tax_row(int level) { for (int i = 0; i < nw; i++) if (is(&W[i], "TAXRATE") && !level--) return &W[i]; return NULL; }
static int land_elsewhere(int k) { for (int i = 0; i < G.players; i++) if (i != cur && PS[i].held[k]) return 1; return 0; }
static void lands_dawn(int say) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "CONQUEST")) { int k = land_no(&W[i]); if (!S.held[k]) continue; const Row *t = tax_row(S.tax[k]); if (!t) { fprintf(stderr, "no TAXRATE rows\n"); exit(2); }
        int gold = atoi(W[i].g) * atoi(t->b) / 100, food = atoi(W[i].h) * atoi(t->b) / 100; S.gold += gold; S.food += food;
        S.anger[k] += atoi(t->c); if (S.anger[k] < 0) S.anger[k] = 0;
        if (say) printf("RENT %s +%d gold, +%d rations (%s tax, anger %d)\n", W[i].b, gold, food, t->a, S.anger[k]);
        if (S.anger[k] >= opt("land_revolt", 100)) { S.held[k] = 0; S.anger[k] = 0; S.land_hurt[k] = atoi(W[i].e) / 2; if (say) printf("REVOLT %s throws off your rule; %d hold it against you\n", W[i].b, land_left(&W[i])); } }
}
static void lands_show(void) { int any = 0;
    for (int i = 0; i < nw; i++) if (is(&W[i], "CONQUEST")) { int k = land_no(&W[i]); Row *r = find("ROOM", W[i].c); any = 1;
        if (S.held[k]) printf("LAND %s: %s, yours. %s gold and %s rations a day before tax; tax %s, anger %d\n", W[i].a, W[i].b, W[i].g, W[i].h, tax_row(S.tax[k])->a, S.anger[k]);
        else printf("LAND %s: %s, %s, from %s. Garrison %d in %s; %s gold and %s rations a day\n", W[i].a, W[i].b, W[i].d, r ? r->b : W[i].c, land_left(&W[i]), W[i].f, W[i].g, W[i].h); }
    if (!any) puts("No lands are known to you."); }
/* returns -1 when the command is not one of these */
static int afield_act(const char *cmd, const char *arg, int say) {
    char a[64] = "", b[64] = ""; sscanf(arg, "%63s %63s", a, b);
    if (!strcmp(cmd, "send")) { Row *u = unit(a), *d = find("DEED", b); if (!opt("errand_days", 0)) return no(say, "no one can be sent");
        if (!u || S.n[u - W] <= 0 || atoi(rank_of(u)->c) < 2) return no(say, "send an officer of yours who stands here: send <officer> <deed>");
        if (!d) return no(say, "no such deed (type factions to see them)");
        if (S.done[d - W]) return no(say, "that deed is already done");
        int slot = -1; for (int e = 0; e < ERRANDS; e++) { if (!S.errand[e].unit) { if (slot < 0) slot = e; } else if (S.errand[e].deed == (int)(d - W)) return no(say, "someone is already on that errand"); }
        if (slot < 0) return no(say, "too many are away already");
        int need = opt("errand_escort", 4); if (!strcmp(d->d, "soldiers") && atoi(d->e) - 1 > need) need = atoi(d->e) - 1;
        Row *f = NULL; for (int i = 0; i < nw && !f; i++) if (standing(&W[i]) && atoi(rank_of(&W[i])->c) == 1 && S.n[i] >= need) f = &W[i];
        if (!f) { if (say) printf("REFUSED an errand needs an escort of %d from one unit\n", need); return 3; }
        if (!strcmp(d->d, "rations")) { if (S.food < atoi(d->e)) return no(say, "not enough rations to send"); S.food -= atoi(d->e); }
        else if (!strcmp(d->d, "gold")) { if (S.gold < atoi(d->e)) return no(say, "not enough gold"); S.gold -= atoi(d->e); }
        int at = (int)(u - W); S.errand[slot].unit = at + 1; S.errand[slot].from = (int)(f - W); S.errand[slot].escort = need; S.errand[slot].deed = (int)(d - W); S.errand[slot].days = opt("errand_days", 2);
        S.n[at] = 0; S.n[f - W] -= need; for (int p = 0; p < 8; p++) if (S.officer[p] == at + 1) S.officer[p] = 0;
        count(); if (say) printf("SENT %s with %d %s: %s. Back in %d days.\n", u->c, need, f->c, d->c, S.errand[slot].days); return 0; }
    if (!strcmp(cmd, "assault")) { Row *l = find("CONQUEST", a); if (!l) return no(say, "no such land (type lands)"); int k = land_no(l);
        if (S.held[k]) return no(say, "that land is already yours");
        if (land_elsewhere(k)) return no(say, "another lord holds that land");
        if (strcmp(W[S.room].a, l->c)) { if (say) printf("REFUSED it is reached from %s\n", find("ROOM", l->c)->b); return 3; }
        if (foe_here()) { if (say) printf("REFUSED %s bars the way\n", foe_here()->b); return 3; }
        if (S.troops <= 0) return no(say, "no soldiers stand with you");
        int left = land_left(l), mine, his; blows(left, l->f, &mine, &his);
        if (his >= S.troops && strcmp(b, "yes")) { if (say) printf("REFUSED their blow (%d) would destroy your %d soldiers: bring more, or type assault %s yes\n", his, S.troops, l->a); return 3; }
        S.land_hurt[k] += mine > left ? left : mine; int before = S.troops; hit(his, say); count();
        if (say) printf("ASSAULT %s: you strike %d, you lose %d. Yours %d, theirs %d\n", l->b, mine, before - S.troops, S.troops, land_left(l));
        if (!land_left(l) && S.troops > 0) { S.held[k] = 1; S.tax[k] = 0; S.anger[k] = 0; for (int i = 1; tax_row(i); i++) if (!strcmp(tax_row(i)->a, "fair")) S.tax[k] = i; if (levels_on()) S.king_xp += rule("xp_victory"); if (say) printf("TAKEN %s is yours. Set its tax: tax %s light|fair|heavy\n", l->b, l->a); }
        pass("clash", say); return 0; }
    if (!strcmp(cmd, "tax")) { Row *l = find("CONQUEST", a); if (!l || !S.held[land_no(l)]) return no(say, "you hold no such land (type lands)");
        for (int i = 0; tax_row(i); i++) if (!strcmp(tax_row(i)->a, b)) { S.tax[land_no(l)] = i; if (say) printf("TAX %s is now %s: %s\n", l->b, b, tax_row(i)->e); return 0; }
        return no(say, "tax <land> light, fair or heavy"); }
    return -1;
}
static int school_on(void);
static int skilled(int j);
static Row *nth_of(const char *k, int n);
static void afield_choices(void) { char t[200], x[120];
    for (int i = 0; i < nw; i++) if (is(&W[i], "CONQUEST")) { snprintf(t, sizeof t, "Assault %.60s", W[i].b); offer("assault", W[i].a, t);
        for (int j = 0; tax_row(j); j++) if (S.held[land_no(&W[i])] && S.tax[land_no(&W[i])] != j) { snprintf(x, sizeof x, "%.40s %.20s", W[i].a, tax_row(j)->a); snprintf(t, sizeof t, "Tax %.40s %.20s", W[i].b, tax_row(j)->a); offer("tax", x, t); } }
    for (int i = 0; i < nw; i++) if (is(&W[i], "DEED")) for (int u = 0; u < nw; u++) if (standing(&W[u]) && atoi(rank_of(&W[u])->c) > 1) { int n = nch; snprintf(x, sizeof x, "%.40s %.40s", W[u].b, W[i].a); snprintf(t, sizeof t, "Send %.40s: %.60s", W[u].c, W[i].c); offer("send", x, t); if (nch > n) break; } }
/* the framed view: one screen with what the King needs to know */
static void frame_line(const char *s) { do { int n = (int)strlen(s); if (n > 74) { n = 74; while (n > 20 && s[n] != ' ') n--; } printf("| %-74.*s |\n", n, s); s += n; while (*s == ' ') s++; } while (*s); }
static void frame_rule(const char *title) { char t[90]; snprintf(t, sizeof t, "+- %s ", title); printf("%s", t); for (int i = (int)strlen(t); i < 77; i++) putchar('-'); puts("+"); }
static void view(void) { char t[600];
    int d = S.t / watches(), y = rule("days_per_year"); Row *r = &W[S.room], *f = foe_here();
    snprintf(t, sizeof t, "%s - year %d, day %d, %s", r->b, d / y + 1, d % y + 1, phase_now()->a); frame_rule(t); frame_line(r->c);
    char ways[600] = "Ways:"; for (int i = 0; i < nw; i++) if (is(&W[i], "EXIT") && !strcmp(W[i].a, r->a)) { Row *to = find("ROOM", W[i].c); snprintf(ways + strlen(ways), sizeof ways - strlen(ways), "  %s to %s", W[i].b, to ? to->b : W[i].c); } frame_line(ways);
    if (f) { snprintf(t, sizeof t, "!! %s: %d soldiers in %s", f->b, S.foe[f - W], f->d); frame_line(t); }
    frame_rule("Treasury"); snprintf(t, sizeof t, "Gold %d   Rations %d (%d eaten a day)   Unrest %d", S.gold, S.food, daily_food(), S.unrest); frame_line(t);
    snprintf(t, sizeof t, "King level %d   Commands %d of %d", king_level(), S.troops, command_cap()); frame_line(t);
    frame_rule("Army"); for (int i = 0; i < nw; i++) if (standing(&W[i])) { char bar[21] = ""; int n = S.n[i] > 20 ? 20 : S.n[i]; memset(bar, '#', n); snprintf(t, sizeof t, "%-22.22s %4d %s", W[i].c, S.n[i], atoi(W[i].j) > 1 ? bar : "(named)"); frame_line(t); }
    for (int e = 0; e < ERRANDS; e++) if (S.errand[e].unit) { snprintf(t, sizeof t, "Away: %s with %d, %d days: %s", W[S.errand[e].unit - 1].c, S.errand[e].escort, S.errand[e].days, W[S.errand[e].deed].c); frame_line(t); }
    int lands = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "CONQUEST")) { int k = land_no(&W[i]); if (!lands++) frame_rule("Lands");
        if (S.held[k]) snprintf(t, sizeof t, "%-22.22s yours, %s tax, anger %d", W[i].b, tax_row(S.tax[k])->a, S.anger[k]); else snprintf(t, sizeof t, "%-22.22s %s, %d guard it", W[i].b, W[i].d, land_left(&W[i])); frame_line(t); }
    if (school_on()) { frame_rule("School"); for (int n = 0; nth_of("ARMYJOB", n); n++) if (skilled(n)) { snprintf(t, sizeof t, "%-22.22s %d trained", nth_of("ARMYJOB", n)->b, skilled(n)); frame_line(t); }
        for (int c = 0; c < SEATS; c++) if (S.course[c].job) { snprintf(t, sizeof t, "Class: %s %d, %d reading and %d lesson days left", nth_of("ARMYJOB", S.course[c].job - 1)->b, S.course[c].level, S.course[c].read, S.course[c].lesson); frame_line(t); } }
    printf("+"); for (int i = 0; i < 76; i++) putchar('-'); puts("+"); }
