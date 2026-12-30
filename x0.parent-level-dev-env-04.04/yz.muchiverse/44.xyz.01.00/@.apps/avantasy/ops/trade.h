/* trade.h - contracts, land and goods between players, part of avantasy_op. An offer is one player's row; it binds only when the other writes `accept`. */
static int guards_of_others(void) { int v = 0; for (int i = 0; i < DEALS; i++) { Deal *d = &G.deal[i]; if (d->state == ACTIVE && d->kind == GUARD && d->buyer == cur && d->owner != cur) v += rule("player_guard_pct"); }
    int cap = v ? rule("player_guard_cap") : 0; return v > cap ? cap : v; }
static int busy_land(int row) { for (int i = 0; i < DEALS; i++) if ((G.deal[i].state == ACTIVE) && G.deal[i].kind == LEASE && G.deal[i].row == row && G.deal[i].owner == cur) return 1; return 0; }
static Deal *offer_to(const char *who, int kind, int say) {
    int j = player_no(who); if (j < 0 || j == cur) { no(say, "no such other player (type who)"); return NULL; }
    Deal *d = new_deal(); if (!d) { no(say, "too many contracts are open"); return NULL; }
    d->state = OFFERED; d->kind = kind; d->owner = cur; d->buyer = j; d->danger = rule("player_call_pct"); return d; }
static void who_show(void) { for (int j = 0; j < G.players; j++) { const __typeof__(S) *p = j == cur ? &S : &PS[j]; printf("PLAYER %s%s: %s, %d gold, promises kept %d, broken %d\n", G.name[j], j == cur ? " (you)" : "", p->race ? p->race->b : "no people yet", p->gold, p->kept, p->broken); }
    if (G.ignored) printf("IGNORED %d rows the rules refuse\n", G.ignored); }
static const char *terms(const Deal *d) { static char t[240]; Row *r = nth_row(d->row);
    if (d->kind == GUARD) snprintf(t, sizeof t, "%d guards for %d days, %d gold at the end", d->soldiers, d->days, d->pay);
    else if (d->kind == LEASE) snprintf(t, sizeof t, "%.60s leased for %d days, %d gold at the end", r->b, d->days, d->pay);
    else if (d->kind == TITLEDEAL) snprintf(t, sizeof t, "the title to %.60s for %d gold", r->b, d->pay);
    else snprintf(t, sizeof t, "%d %.40s for %d gold", d->qty, r->a, d->pay);
    return t; }
static void offers_show(void) {
    for (int i = 0; i < DEALS; i++) { Deal *d = &G.deal[i]; if (!d->state || d->state == CLOSED || d->buyer < 0 || (d->buyer != cur && d->owner != cur)) continue;
        printf("BETWEEN c%d: %s -> %s, %s: %s", i + 1, G.name[d->owner], G.name[d->buyer], d->state == OFFERED ? "offered" : d->state == ACTIVE ? "running" : "a debt", d->state == OWED ? "term over" : terms(d));
        if (d->state == OWED) printf(", %d still owed", d->due);
        puts(""); } }
/* returns -1 when the command is not one of these */
static int trade_act(const char *cmd, const char *arg, int say) {
    char a[64] = "", b[64] = ""; int n = 0, m = 0;
    if (!strcmp(cmd, "hire_out")) { int days = 0; if (sscanf(arg, "%63s %d %d %d", a, &n, &m, &days) < 4) return no(say, "hire_out <player> <soldiers> <gold> <days>");
        if (n < 1 || m < 0 || m > 100000 || days < 1 || days > 30) return no(say, "at least one soldier, 1 to 30 days");
        Deal *d = offer_to(a, GUARD, say); if (!d) return 3; d->soldiers = n; d->pay = m; d->days = days; if (say) printf("OFFERED c%d to %s: %s\n", deal_no(d), a, terms(d)); return 0; }
    if (!strcmp(cmd, "lease_to")) { int days = 0; if (sscanf(arg, "%63s %63s %d %d", a, b, &m, &days) < 4) return no(say, "lease_to <player> <land> <gold> <days>");
        Row *l = find("LAND", b); if (!l || !S.title[l - W]) return no(say, "you hold no title to that land"); if (m < 0 || m > 100000 || days < 1 || days > 30) return no(say, "1 to 30 days");
        Deal *d = offer_to(a, LEASE, say); if (!d) return 3; d->row = (int)(l - W); d->pay = m; d->days = days; if (say) printf("OFFERED c%d to %s: %s\n", deal_no(d), a, terms(d)); return 0; }
    if (!strcmp(cmd, "sell_title")) { if (sscanf(arg, "%63s %63s %d", a, b, &m) < 3) return no(say, "sell_title <player> <land> <gold>");
        Row *l = find("LAND", b); if (!l || !S.title[l - W]) return no(say, "you hold no title to that land"); if (m < 0 || m > 100000) return no(say, "bad price");
        Deal *d = offer_to(a, TITLEDEAL, say); if (!d) return 3; d->row = (int)(l - W); d->pay = m; if (say) printf("OFFERED c%d to %s: %s\n", deal_no(d), a, terms(d)); return 0; }
    if (!strcmp(cmd, "barter")) { if (sscanf(arg, "%63s %63s %d %d", a, b, &n, &m) < 4) return no(say, "barter <player> <good> <how many> <gold>");
        int g = good_index(b); if (g < 0) return no(say, "no such good"); if (n < 1 || n > 10000 || m < 0 || m > 100000) return no(say, "bad amount");
        Deal *d = offer_to(a, GOODSDEAL, say); if (!d) return 3; d->row = g; d->qty = n; d->pay = m; if (say) printf("OFFERED c%d to %s: %s\n", deal_no(d), a, terms(d)); return 0; }
    if (!strcmp(cmd, "accept")) { sscanf(arg, "%63s", a); Deal *d = deal_of(a); if (!d || d->state != OFFERED || d->buyer != cur) return no(say, "no such offer to you");
        int me = cur, owner = d->owner, gold = S.gold; const char *why = NULL; int unit_at = -1;
        if ((d->kind == TITLEDEAL || d->kind == GOODSDEAL) && gold < d->pay) return no(say, "not enough gold");
        switch_to(owner);
        if (d->kind == GUARD) { for (int i = 0; i < nw && unit_at < 0; i++) if (standing(&W[i]) && atoi(rank_of(&W[i])->c) == 1 && S.n[i] >= d->soldiers) unit_at = i;
            if (unit_at < 0) why = "they no longer have that many soldiers"; else { d->unit = unit_at; S.n[unit_at] -= d->soldiers; count(); } }
        else if (d->kind == LEASE) { if (!S.title[d->row] || busy_land(d->row)) why = "that land is no longer free to lease"; }
        else if (d->kind == TITLEDEAL) { if (!S.title[d->row] || busy_land(d->row)) why = "that title is leased out or gone"; else { S.title[d->row] = 0; S.gold += d->pay; } }
        else { if (have_good(d->row) < d->qty) why = "they no longer have the goods"; else { add_good(d->row, -d->qty); S.gold += d->pay; } }
        switch_to(me);
        if (why) return no(say, why);
        if (d->kind == TITLEDEAL) { S.gold -= d->pay; S.title[d->row] = 1; d->state = CLOSED; }
        else if (d->kind == GOODSDEAL) { S.gold -= d->pay; add_good(d->row, d->qty); d->state = CLOSED; }
        else d->state = ACTIVE;
        if (say) printf("ACCEPTED c%d from %s: %s\n", deal_no(d), G.name[owner], terms(d));
        return 0; }
    if (!strcmp(cmd, "decline")) { sscanf(arg, "%63s", a); Deal *d = deal_of(a); if (!d || d->state != OFFERED || (d->buyer != cur && d->owner != cur)) return no(say, "no such offer of yours"); d->state = CLOSED; if (say) printf("DECLINED c%d\n", deal_no(d)); return 0; }
    if (!strcmp(cmd, "pay")) { if (sscanf(arg, "%63s %d", a, &m) < 2) return no(say, "pay <contract> <gold>"); Deal *d = deal_of(a); if (!d || d->state != OWED || d->buyer != cur) return no(say, "you owe nothing on that contract");
        if (m < 1 || m > d->due) return no(say, "pay from 1 gold up to what you owe");
        if (m > S.gold) return no(say, "not enough gold");
        int me = cur; S.gold -= m; d->due -= m; int owner = d->owner; switch_to(owner); S.gold += m; switch_to(me);
        if (!d->due) { d->state = CLOSED; S.kept++; }
        if (say) printf("PAID c%d: %d gold to %s, %d still owed\n", deal_no(d), m, G.name[owner], d->due);
        return 0; }
    return -1;
}
/* the debtor is another player: what they have can be taken by a messenger's luck or by the stronger army */
static int player_debt(Deal *d, char how, int say) {
    int me = cur; switch_to(d->buyer); int their_gold = S.gold, their_troops = S.troops; switch_to(me);
    int take = d->due < their_gold ? d->due : their_gold;
    if (how == 'f') { d->state = CLOSED; if (say) printf("FORGIVEN c%d: %d gold to %s\n", deal_no(d), d->due, G.name[d->buyer]); return 0; }
    if (how == 'c') { int day = S.t / watches() + 1; if (d->tried == day) return no(say, "you have already sent to them today"); d->tried = day;
        if (roll("collect", deal_no(d) - 1) >= rule("collect_chance")) { if (say) printf("NOTHING c%d: your messenger comes back empty-handed\n", deal_no(d)); return 0; } }
    else if (S.troops <= their_troops) { int before = S.troops; suffer((S.troops * rule("press_loss_pct") + 99) / 100, 0); count(); if (say) printf("BEATEN BACK c%d: %s holds %d soldiers to your %d; %d of yours fall\n", deal_no(d), G.name[d->buyer], their_troops, before, before - S.troops); return 0; }
    switch_to(d->buyer); S.gold -= take; switch_to(me); S.gold += take; d->due -= take; if (!d->due) d->state = CLOSED;
    if (say) printf("%s c%d: %d gold taken from %s, %d still owed\n", how == 'c' ? "COLLECTED" : "PRESSED", deal_no(d), take, G.name[d->buyer], d->due);
    return 0; }
/* A shared ledger is never set aside, so a fallen player begins again inside it: a new people, and what they held is given up. */
static int rise(int say) {
    if (!shared_world) return no(say, "in your own story type restart");
    if (S.troops + coming() + away() > 0) return no(say, "your army still stands");
    for (int i = 0; i < DEALS; i++) if (G.deal[i].state && (G.deal[i].owner == cur || G.deal[i].buyer == cur)) G.deal[i].state = CLOSED;
    static __typeof__(S) old; old = S; start(); memcpy(S.foe, old.foe, sizeof S.foe); memcpy(S.opened, old.opened, sizeof S.opened);
    if (say) puts("RISEN you begin again: choose your people");
    return 0; }
/* the register of land: derived from the rows, like everything else */
static void titles_show(void) { for (int i = 0; i < nw; i++) if (is(&W[i], "LAND")) { const char *who = S.title[i] ? (shared_world ? G.name[cur] : "you") : NULL; for (int j = 0; !who && j < G.players; j++) if (j != cur && PS[j].title[i]) who = G.name[j]; printf("TITLE %s: %s\n", W[i].a, who ? who : "unclaimed"); } }
