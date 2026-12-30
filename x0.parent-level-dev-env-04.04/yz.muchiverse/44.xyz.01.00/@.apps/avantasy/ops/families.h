/* families.h - the households on your land. They live in the houses of your plots and castle, eat from the same store as the army, and are content, or
 * grow, or flee. Safe means a castle stands or enough soldiers are yours. RULE family_ration, settle_cost, grow_after, flee_at, flee_pct, safe_soldiers,
 * hungry_discontent, unsafe_discontent, calm_discontent, harvest_pct_family, harvest_pct_most. */
static int houses(void) { int v = castle_houses(); for (int i = 0; i < nw; i++) if (is(&W[i], "PLOT") && S.arc.plot[arc_no(&W[i], PLOTS)]) v += atoi(W[i].e); return v; }
static int family_help(void) { int v = S.arc.families * rule("harvest_pct_family"), most = rule("harvest_pct_most"); return v > most ? most : v; }
static int safe(void) { return S.arc.stage > 0 || S.troops >= S.arc.families * rule("safe_soldiers"); }
static void discontent_by(int by) { S.arc.discontent += by; if (S.arc.discontent > 100) S.arc.discontent = 100; if (S.arc.discontent < 0) S.arc.discontent = 0; }
static void families_dawn(int say) {
    int n = S.arc.families; if (!n) { discontent_by(-rule("calm_discontent")); S.arc.content = 0; return; }
    int need = n * rule("family_ration"), fed = S.food >= need, ok = safe(), by = 0; if (fed) S.food -= need; else S.food = 0;
    if (!fed) by += rule("hungry_discontent");
    if (!ok) by += rule("unsafe_discontent");
    if (fed && ok) by -= rule("calm_discontent");
    by += atoi(levy_row()->c);
    discontent_by(by);
    { int take = fed ? n * atoi(levy_row()->b) / 10 : 0; S.gold += take; if (say) printf("TAX %s: %d families pay %d gold\n", levy_row()->a, n, take); }
    if (S.arc.discontent >= rule("riot_at")) { int lost = S.gold / 2; S.gold -= lost; if (say) printf("RIOT your families storm the treasury: %d gold is gone\n", lost); }
    if (say) printf("FAMILIES %d: %s, %s, discontent %d\n", n, fed ? "fed" : "HUNGRY", ok ? "safe" : "NOT SAFE (a castle, or more soldiers)", S.arc.discontent);
    if (S.arc.discontent >= rule("flee_at")) { int gone = (n * rule("flee_pct") + 99) / 100; S.arc.families -= gone; S.arc.content = 0; if (say) printf("FLED %d families leave your land\n", gone); return; }
    if (!fed || !ok || S.arc.discontent >= rule("flee_at") / 2) { S.arc.content = 0; return; }
    if (++S.arc.content >= rule("grow_after") && S.arc.families < houses()) { S.arc.families++; S.arc.content = 0; if (say) printf("GREW a new household: %d families\n", S.arc.families); } }
static int families_fact(const char *k, int *out) { if (!strcmp(k, "families")) *out = S.arc.families; else if (!strcmp(k, "houses_free")) *out = houses() - S.arc.families; else if (!strcmp(k, "discontent")) *out = S.arc.discontent; else return 0; return 1; }
static void people_show(void) { printf("PEOPLE %d families in %d houses, discontent %d of 100 (they flee at %d). They eat %d rations a day and add %d%% to a harvest. %s\n", S.arc.families, houses(), S.arc.discontent, rule("flee_at"), S.arc.families * rule("family_ration"), family_help(), safe() ? "They are safe." : "They are NOT safe: raise a castle or keep more soldiers."); }
static int families_act(const char *cmd, const char *a, int say) {
    if (strcmp(cmd, "settle")) return -1;
    int n = *a ? atoi(a) : 1; if (n < 1 || n > 20) return no(say, "settle 1 to 20 families");
    if (!plot_count(0)) return no(say, "families need land: buyland first");
    if (S.arc.families + n > houses()) { if (say) printf("REFUSED there are houses for %d more: buy land or build the castle\n", houses() - S.arc.families); return 3; }
    int cost = n * rule("settle_cost"); if (S.gold < cost) return no(say, "not enough gold");
    S.gold -= cost; S.arc.families += n; if (say) printf("SETTLED %d families for %d gold: %d now live on your land\n", n, cost, S.arc.families);
    return 0; }
static void families_choices(void) { offer("settle", "2", "Settle two families on your land"); }
