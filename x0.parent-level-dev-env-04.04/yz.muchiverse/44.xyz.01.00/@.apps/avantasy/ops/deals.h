/* deals.h - contracts, land titles, the call to defend and debts, part of avantasy_op (included, one replay, one authority). Every job, hirer, land and number is a row in contracts.pdl.
 * DICE: a roll is a hash of the seed, the owner, the deal, the day and what is rolled, so the same ledger always replays to the same result. It is not secret. */
static int away(void) { int v = 0; for (int i = 0; i < DEALS; i++) { Deal *d = &G.deal[i]; if (d->state == ACTIVE && d->owner == cur) v += d->soldiers; } int hurt = 0; for (int i = 0; i < nw; i++) hurt += S.hurt[i]; return v + errand_away() + hurt; }
static int roll(const char *tag, int deal) {
    char t[120]; snprintf(t, sizeof t, "%d|%s|%d|%d|%s", rule("dice_seed"), G.name[G.deal[deal].owner], deal, S.t / watches() + 1, tag);
    unsigned h = 2166136261u; for (const char *p = t; *p; p++) { h ^= (unsigned char)*p; h *= 16777619u; } h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (int)(h % 100); }
static Row *nth_row(int i) { return &W[i]; }
static int standing_with(const char *faction) { Row *f = find("FACTION", faction); return f ? S.stand[fac_no(f)] : 0; }
static const char *hirer_name(const Deal *d) { if (d->buyer >= 0) return G.name[d->buyer]; Row *f = find("FACTION", d->hirer); return f ? f->b : d->hirer; }
static const char *deal_what(const Deal *d) { static char t[2][200]; static int k; k = !k; Row *r = nth_row(d->row);
    if (d->kind == LEASE) snprintf(t[k], sizeof t[k], "lease of %.60s", r->b); else snprintf(t[k], sizeof t[k], "%d guards for %.80s", d->soldiers, d->buyer >= 0 ? G.name[d->buyer] : r->g); return t[k]; }
/* numbers are not reused while there is room, so "c2" keeps meaning the same contract */
static Deal *new_deal(void) { for (int pass = 0; pass < 2; pass++) for (int i = 0; i < DEALS; i++) if (!G.deal[i].state || (pass && G.deal[i].state == CLOSED)) { memset(&G.deal[i], 0, sizeof G.deal[i]); G.deal[i].buyer = -1; return &G.deal[i]; } return NULL; }
static int deal_no(const Deal *d) { return (int)(d - G.deal) + 1; }
static Deal *deal_of(const char *id) { if (*id != 'c') return NULL; int n = atoi(id + 1); return n >= 1 && n <= DEALS && G.deal[n-1].state ? &G.deal[n-1] : NULL; }
static int busy(int row) { for (int i = 0; i < DEALS; i++) if ((G.deal[i].state == ACTIVE || G.deal[i].state == OFFERED) && G.deal[i].row == row && G.deal[i].owner == cur) return 1; return 0; }
/* the guards come home, the land is yours to use again */
static void stand_down(Deal *d) { if (d->kind == GUARD && d->soldiers > 0) { S.n[d->unit] += d->soldiers; count(); } d->soldiers = 0; }
static void break_faith(Deal *d, int say) {
    stand_down(d); d->state = CLOSED; d->called = 0; S.broken++;
    if (*d->hirer) favour(d->hirer, rule("broke_favour"), 0);
    if (say && d->buyer >= 0) printf("BROKE FAITH c%d: you did not come. No pay, and %s will tell it\n", deal_no(d), hirer_name(d));
    else if (say) printf("BROKE FAITH c%d: you did not come. No pay, and %s remember it (standing %d)\n", deal_no(d), hirer_name(d), standing_with(d->hirer)); }
static void settle(Deal *d, int say) {
    if (d->buyer >= 0) { stand_down(d); d->state = OWED; d->due = d->pay; if (say) printf("TERM OVER c%d: %s owes you %d gold\n", deal_no(d), G.name[d->buyer], d->due); return; }
    int no_d = deal_no(d), st = standing_with(d->hirer); Row *h = find("HIRER", d->hirer); if (!h) { fprintf(stderr, "no HIRER %s\n", d->hirer); exit(2); }
    int never = atoi(h->b) - st / 2, part = atoi(h->c), late = atoi(h->d), r = roll("pay", no_d - 1); if (never < 0) never = 0;
    stand_down(d);
    if (r < never) { d->state = OWED; d->due = d->pay; if (say) printf("UNPAID c%d: %s will not pay %d gold (collect, forgive or press c%d)\n", no_d, hirer_name(d), d->due, no_d); }
    else if (r < never + part) { int got = d->pay * rule("part_paid_pct") / 100; S.gold += got; d->due = d->pay - got; d->state = OWED; if (say) printf("PART PAID c%d: %s pay %d and owe %d\n", no_d, hirer_name(d), got, d->due); }
    else if (r < never + part + late) { d->state = OWED; d->due = d->pay; d->late = rule("late_days"); if (say) printf("LATE c%d: %s ask %d more days for the %d gold\n", no_d, hirer_name(d), d->late, d->due); }
    else { S.gold += d->pay; d->state = CLOSED; if (say) printf("PAID IN FULL c%d: %s pay %d gold\n", no_d, hirer_name(d), d->pay); } }
static void deals_dawn(int say) {
    for (int i = 0; i < DEALS; i++) { Deal *d = &G.deal[i]; if (d->owner != cur) continue;
        if (d->state == OWED && d->late > 0 && --d->late == 0) { S.gold += d->due; if (say) printf("PAID LATE c%d: %s pay the %d gold at last\n", i + 1, hirer_name(d), d->due); d->due = 0; d->state = CLOSED; }
        if (d->state != ACTIVE) continue;
        if (d->called) { break_faith(d, say); continue; }
        if (--d->days <= 0) { settle(d, say); continue; }
        if (roll("call", i) < d->danger) { d->called = 1; if (say) printf("CALL TO DEFEND c%d: %s is attacked. answer c%d or forsake c%d before the next dawn\n", i + 1, deal_what(d), i + 1, i + 1); } } }
static void deals_show(void) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "JOB")) printf("JOB %s: %s for %s: %s soldiers, %s days, %s gold, %s%% danger a day%s\n", W[i].a, W[i].g, W[i].b, W[i].d, W[i].e, W[i].f, W[i].h, busy(i) ? " [taken]" : "");
    for (int i = 0; i < nw; i++) if (is(&W[i], "LAND")) printf("LAND %s: %s. Title %s gold%s. Leased to %s: %s days, %s gold, %s%% danger a day\n", W[i].a, W[i].b, W[i].c, S.title[i] ? " (yours)" : "", W[i].d, W[i].e, W[i].f, W[i].g);
    for (int i = 0; i < DEALS; i++) { Deal *d = &G.deal[i]; if (!d->state || d->state == CLOSED || d->state == OFFERED || d->owner != cur) continue;
        if (d->state == ACTIVE) printf("DEAL c%d: %s, %d days left, %d gold%s\n", i + 1, deal_what(d), d->days, d->pay, d->called ? ", CALLED TO DEFEND" : "");
        else printf("DEBT c%d: %s owe %d gold for the %s%s\n", i + 1, hirer_name(d), d->due, deal_what(d), d->late ? " (promised late)" : ""); } }
/* returns -1 when the command is not one of these */
static int player_debt(Deal *d, char how, int say);
static int title_elsewhere(int row);
static int owed_wages(void) { for (int i = 0; i < nw; i++) if (is(&W[i], "CONTRACT") && S.unpaid[i]) return 1; return 0; }
static int deal_act(const char *cmd, const char *arg, int say) {
    char a[64] = ""; sscanf(arg, "%63s", a);
    if (!strcmp(cmd, "rent")) { Row *j = find("JOB", a); if (!j) return no(say, "no such job (type jobs to see them)"); int row = (int)(j - W), n = atoi(j->d);
        if (busy(row)) return no(say, "your guards are already on that job");
        int at = -1; for (int i = 0; i < nw && at < 0; i++) if (standing(&W[i]) && atoi(rank_of(&W[i])->c) == 1 && S.n[i] >= n) at = i;
        if (at < 0) { if (say) printf("REFUSED the job needs %d of one rank and file, standing at home\n", n); return 3; }
        Deal *d = new_deal(); if (!d) return no(say, "too many contracts are open");
        d->state = ACTIVE; d->kind = GUARD; d->owner = cur; d->row = row; d->unit = at; d->soldiers = n; d->days = atoi(j->e); d->pay = atoi(j->f); d->danger = atoi(j->h); snprintf(d->hirer, sizeof d->hirer, "%.15s", j->b);
        S.n[at] -= n; count(); if (say) printf("RENTED c%d: %d %s guard %s for %d days, %d gold due at the end\n", deal_no(d), n, W[at].c, j->g, d->days, d->pay);
        return 0; }
    if (!strcmp(cmd, "claim")) { Row *l = find("LAND", a); if (!l) return no(say, "no such land (type jobs to see it)"); int row = (int)(l - W);
        if (S.title[row]) return no(say, "the title is already yours");
        if (title_elsewhere(row)) return no(say, "another player holds that title: buy it from them");
        if (S.gold < atoi(l->c)) return no(say, "not enough gold");
        S.gold -= atoi(l->c); S.title[row] = 1; if (say) printf("TITLE %s is yours for %s gold\n", l->b, l->c); return 0; }
    if (!strcmp(cmd, "lease")) { Row *l = find("LAND", a); if (!l) return no(say, "no such land (type jobs to see it)"); int row = (int)(l - W);
        if (!S.title[row]) return no(say, "you hold no title to that land: claim it first");
        if (busy(row)) return no(say, "that land is already leased");
        Deal *d = new_deal(); if (!d) return no(say, "too many contracts are open");
        d->state = ACTIVE; d->kind = LEASE; d->owner = cur; d->row = row; d->days = atoi(l->e); d->pay = atoi(l->f); d->danger = atoi(l->g); snprintf(d->hirer, sizeof d->hirer, "%.15s", l->d);
        if (say) printf("LEASED c%d: %s for %d days, %d gold due at the end\n", deal_no(d), l->b, d->days, d->pay);
        return 0; }
    if (!strcmp(cmd, "answer") && *a == 'c') { Deal *d = deal_of(a); if (!d || d->owner != cur || !d->called) return no(say, "no one is calling on that contract");
        if (d->oath == 1) return no(say, "they stand accused: judge them first (judge c1 dock, demote or mercy)");
        if (d->kind == GUARD && !d->oath && (S.unfed || owed_wages())) { d->oath = 1; if (say) printf("DISOBEYED c%d: your guards swore to stand, and do not stir (%s). Judge them: judge c%d dock, demote or mercy\n", deal_no(d), S.unfed ? "they are hungry" : "they are unpaid", deal_no(d)); return 0; }
        if (d->kind == GUARD) { int lost = (d->soldiers * rule("defend_loss_pct") + 99) / 100; d->soldiers -= lost; if (say) printf("ANSWERED c%d: your guards hold, %d of them fall", deal_no(d), lost); }
        else { if (S.troops < rule("land_defend_troops")) { if (say) printf("REFUSED defending your land takes %d soldiers at home\n", rule("land_defend_troops")); return 3; }
            int before = S.troops; suffer(rule("land_defend_blow"), 0); count(); if (say) printf("ANSWERED c%d: you march to your land and hold it, %d fall", deal_no(d), before - S.troops); }
        d->called = 0; S.kept++;
        if (d->buyer >= 0) { if (say) puts("."); return 0; }
        favour(d->hirer, rule("answer_favour"), 0); if (say) printf(". Standing with %s %d\n", hirer_name(d), standing_with(d->hirer)); return 0; }
    if (!strcmp(cmd, "judge")) { char b[64] = ""; sscanf(arg, "%*s %63s", b); Deal *d = deal_of(a); if (!d || d->owner != cur || d->oath != 1) return no(say, "no one stands accused on that contract");
        Row *v = find("VERDICT", b); if (!v) return no(say, "judge <contract> dock, demote or mercy");
        d->oath = 2; S.gold += atoi(v->b); if (d->unit >= 0 && d->kind == GUARD) { S.xp[d->unit] += atoi(v->c); if (S.xp[d->unit] < 0) S.xp[d->unit] = 0; }
        S.unrest += atoi(v->d); clamp_unrest(); if (*d->hirer) favour(d->hirer, atoi(v->e), 0);
        if (say) printf("VERDICT c%d: guilty. %s. They will stand now.\n", deal_no(d), v->f);
        return 0; }
    if (!strcmp(cmd, "forsake")) { Deal *d = deal_of(a); if (!d || d->owner != cur || !d->called) return no(say, "no one is calling on that contract"); break_faith(d, say); return 0; }
    if (!strcmp(cmd, "collect") || !strcmp(cmd, "forgive") || !strcmp(cmd, "press")) { Deal *d = deal_of(a);
        if (!d || d->owner != cur || d->state != OWED) return no(say, "no one owes you on that contract");
        if (d->buyer >= 0) return player_debt(d, *cmd, say);
        if (*cmd == 'f') { d->state = CLOSED; favour(d->hirer, rule("forgive_favour"), 0); if (say) printf("FORGIVEN c%d: %d gold. Standing with %s %d\n", deal_no(d), d->due, hirer_name(d), standing_with(d->hirer)); return 0; }
        if (d->late > 0) return no(say, "they have asked for days: wait them out, or forgive");
        if (*cmd == 'c') { int day = S.t / watches() + 1; if (d->tried == day) return no(say, "you have already sent to them today"); d->tried = day;
            int chance = rule("collect_chance") + standing_with(d->hirer) / 2;
            if (roll("collect", deal_no(d) - 1) < chance) { S.gold += d->due; d->state = CLOSED; if (say) printf("COLLECTED c%d: %d gold\n", deal_no(d), d->due); }
            else if (say) printf("NOTHING c%d: your messenger comes back empty-handed\n", deal_no(d));
            return 0; }
        Row *f = find("FACTION", d->hirer); int need = atoi(f->d) * rule("press_strength_pct") / 100;
        favour(d->hirer, rule("press_favour"), 0);
        if (S.troops >= need) { S.gold += d->due; d->state = CLOSED; if (say) printf("PRESSED c%d: they see %d soldiers and pay %d gold. Standing %d\n", deal_no(d), S.troops, d->due, standing_with(d->hirer)); }
        else { int before = S.troops; suffer((S.troops * rule("press_loss_pct") + 99) / 100, 0); count(); if (say) printf("BEATEN BACK c%d: you needed %d soldiers; %d fall and the debt stands. Standing %d\n", deal_no(d), need, before - S.troops, standing_with(d->hirer)); }
        return 0; }
    return -1;
}
static void deal_choices(void) { char t[300];
    for (int i = 0; i < DEALS; i++) { Deal *d = &G.deal[i]; if (!d->state || d->state == CLOSED || d->state == OFFERED || d->owner != cur) continue; char id[8]; snprintf(id, sizeof id, "c%d", i + 1);
        if (d->oath == 1) for (int v = 0; v < nw; v++) if (is(&W[v], "VERDICT")) { char x[80]; snprintf(x, sizeof x, "%.8s %.20s", id, W[v].a); snprintf(t, sizeof t, "Judge the guards: %.80s", W[v].f); offer("judge", x, t); }
        if (d->called) { snprintf(t, sizeof t, "Answer the call: %.80s", deal_what(d)); offer("answer", id, t); snprintf(t, sizeof t, "Forsake it: %.80s", deal_what(d)); offer("forsake", id, t); }
        if (d->state == OWED) { snprintf(t, sizeof t, "Collect %d gold owed (%s)", d->due, id); offer("collect", id, t); snprintf(t, sizeof t, "Forgive the debt (%s)", id); offer("forgive", id, t); snprintf(t, sizeof t, "Press for it with your army (%s)", id); offer("press", id, t); } }
    for (int i = 0; i < nw; i++) if (is(&W[i], "JOB") && !strcmp(W[S.room].a, "lamphall")) { snprintf(t, sizeof t, "Rent %s guards to %.60s (%s gold)", W[i].d, W[i].g, W[i].f); offer("rent", W[i].a, t); }
    for (int i = 0; i < nw; i++) if (is(&W[i], "LAND") && !strcmp(W[S.room].a, "lamphall")) { snprintf(t, sizeof t, "Claim the title to %.60s (%s gold)", W[i].b, W[i].c); offer("claim", W[i].a, t); snprintf(t, sizeof t, "Lease out %.60s (%s gold)", W[i].b, W[i].f); offer("lease", W[i].a, t); }
}
