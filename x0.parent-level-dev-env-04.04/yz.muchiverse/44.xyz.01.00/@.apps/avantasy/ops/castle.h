/* castle.h - one castle, raised in stages. A stage takes its materials when begun, then hands you hire and pay until the work-days are done.
 * It turns part of a raid aside (war.h) and houses families (families.h).
 * STAGE: a=number b=name c=timber d=stone e=iron f=work-days g=percent of a raid turned aside h=houses. Rows in order. RULE labour_pay_per_10, crew_most. */
static Row *stage_row(int n) { for (int i = 0; i < nw; i++) if (is(&W[i], "STAGE") && !n--) return &W[i]; return NULL; }
static int castle_guard(void) { return S.arc.stage ? atoi(stage_row(S.arc.stage - 1)->g) : 0; }
static int castle_houses(void) { return S.arc.stage ? atoi(stage_row(S.arc.stage - 1)->h) : 0; }
static int crew_pay(int n) { return (n * rule("labour_pay_per_10") + 9) / 10; }
static void castle_dawn(int say) {
    if (!S.arc.building) return;
    const Row *s = stage_row(S.arc.stage); int n = S.arc.crew, pay = crew_pay(n);
    if (!n) { if (say) printf("IDLE the %s waits for hands: labour <how many>\n", s->b); return; }
    if (S.gold < pay) { if (say) printf("NO PAY %d gold owed to %d hands: no work is done\n", pay, n); return; }
    S.gold -= pay; S.arc.work += n * (100 + trust("build")) / 100;
    if (S.arc.work < atoi(s->f)) { if (say) printf("BUILDING %s: %d of %s work-days (%d hands, %d gold)\n", s->b, S.arc.work, s->f, n, pay); return; }
    S.arc.stage++; S.arc.building = S.arc.work = S.arc.crew = 0; if (say) printf("RAISED %s stands. It turns %s%% of a raid aside and houses %s families\n", s->b, s->g, s->h); }
static int castle_fact(const char *k, int *out) { if (!strcmp(k, "stage")) *out = S.arc.stage; else if (!strcmp(k, "building")) *out = S.arc.building; else if (!strcmp(k, "crew")) *out = S.arc.crew; else return 0; return 1; }
static void castle_show(void) {
    printf("CASTLE %s: turns %d%% of a raid aside, houses %d families\n", S.arc.stage ? stage_row(S.arc.stage - 1)->b : "none yet", castle_guard(), castle_houses());
    const Row *s = stage_row(S.arc.stage); if (!s) { puts("It is finished."); return; }
    if (S.arc.building) printf("BUILDING %s: %d of %s work-days, %d hands at %d gold a day\n", s->b, S.arc.work, s->f, S.arc.crew, crew_pay(S.arc.crew));
    else printf("NEXT STAGE %s: %s timber (you have %d), %s stone (%d), %s iron (%d), %s work-days. Turns %s%% of a raid aside, houses %s families. Type build\n", s->b, s->c, have_good(good_index("timber")), s->d, have_good(good_index("stone")), s->e, have_good(good_index("iron")), s->f, s->g, s->h); }
static int castle_act(const char *cmd, const char *a, int say) {
    if (!strcmp(cmd, "build")) {
        if (S.arc.building) return no(say, "a stage is already being built");
        const Row *s = stage_row(S.arc.stage); if (!s) return no(say, "the castle is finished");
        if (!plot_count(0)) return no(say, "a castle stands on your own land: buyland first");
        int t = good_index("timber"), st = good_index("stone"), ir = good_index("iron"); if (t < 0 || st < 0 || ir < 0) return no(say, "no such materials");
        if (have_good(t) < atoi(s->c) || have_good(st) < atoi(s->d) || have_good(ir) < atoi(s->e)) { if (say) printf("REFUSED the %s takes %s timber, %s stone, %s iron (you have %d, %d, %d): buy timber 2\n", s->b, s->c, s->d, s->e, have_good(t), have_good(st), have_good(ir)); return 3; }
        add_good(t, -atoi(s->c)); add_good(st, -atoi(s->d)); add_good(ir, -atoi(s->e)); S.arc.building = 1; S.arc.work = 0; S.arc.crew = 0;
        if (say) printf("BEGUN %s. Hire hands: labour <how many>\n", s->b);
        return 0; }
    if (!strcmp(cmd, "labour")) { if (!S.arc.building) return no(say, "nothing is being built"); int n = *a ? atoi(a) : 0; if (n < 0 || n > rule("crew_most") || !*a) { if (say) printf("REFUSED labour takes 0 to %d hands\n", rule("crew_most")); return 3; }
        S.arc.crew = n; if (say) printf("HANDS %d, %d gold a day\n", n, crew_pay(n));
        return 0; }
    return -1; }
static void castle_choices(void) { offer("build", "", "Begin the next stage of the castle"); if (S.arc.building && S.arc.crew != 10) offer("labour", "10", "Hire 10 hands"); }
