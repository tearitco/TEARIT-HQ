/* war.h - wars with named neighbours. A cause arises from what you have; you answer it or they stop waiting. You call families to arms, break the
 * enemy's walls, then the garrison, or make terms. While at war they raid you; your castle turns part of it aside.
 * ENEMY: a=id b=name c=fact d=lt|gt|eq e=number (the cause arises when so) f=room of their castle g=garrison h=walls i=formation j=tribute gold, with the words in a CAUSE row.
 * CAUSE: a=enemy b=words.  PEACE: a=id b=any|breached c=days of war at least d=gold you pay e=percent of their tribute you get f=discontent change g=words. */
static const char *cause_words(const Row *e) { Row *c = find("CAUSE", e->a); return c ? c->b : "an old quarrel"; }
static Row *enemy_at_war(void) { if (!S.arc.war) return NULL; for (int i = 0; i < nw; i++) if (is(&W[i], "ENEMY") && arc_no(&W[i], ENEMIES) == S.arc.war - 1) return &W[i]; return NULL; }
static int walls_left(const Row *e) { int v = atoi(e->h) - S.arc.wall_hurt[arc_no(e, ENEMIES)]; return v > 0 ? v : 0; }
static int garrison_left(const Row *e) { int v = atoi(e->g) - S.arc.garr_hurt[arc_no(e, ENEMIES)]; return v > 0 ? v : 0; }
/* the men called from the fields go home: as many as still stand, and their families with them */
static void war_end(int say) { Row *u = first_of_race(); int back = S.arc.levied; if (u && back > S.n[u - W]) back = S.n[u - W];
    if (S.arc.levied) { int home = back / rule("callup_men"); if (u) S.n[u - W] -= back; S.arc.families += home; count(); if (say) printf("HOME %d of the %d called to arms go back to their fields: %d households\n", back, S.arc.levied, home); }
    S.arc.levied = S.arc.war = S.arc.war_days = 0; }
static void war_begin(int k) { S.arc.war = k + 1; S.arc.war_days = 0; S.arc.cause[k] = 0; }
static void war_dawn(int say) {
    Row *e = enemy_at_war();
    if (e) { S.arc.war_days++;
        if (S.arc.war_days % rule("raid_every") == 0) { int turned = 100 - castle_guard(), blow = garrison_left(e) * rule("raid_pct") / 100 * turned / 100, burnt = rule("raid_food") * turned / 100, before = S.troops;
            if (burnt > S.food) burnt = S.food;
            S.food -= burnt; if (blow > 0 && S.troops > 0) { hit(blow, say); count(); }
            int driven = !S.arc.stage && S.arc.families > 0; S.arc.families -= driven;
            if (say) printf("RAID by %s: %d soldiers fall, %d rations burn%s%s\n", e->b, before - S.troops, burnt, driven ? ", a family is driven off" : "", S.arc.stage ? " (your walls turn part of it)" : ""); }
        return; }
    for (int i = 0; i < nw; i++) if (is(&W[i], "ENEMY")) { int k = arc_no(&W[i], ENEMIES);
        if (S.arc.settled[k]) continue;
        if (!S.arc.cause[k]) { if (holds(W[i].c, W[i].d, atoi(W[i].e))) { S.arc.cause[k] = 1; if (say) printf("CAUSE against %s: %s. War is yours to declare (declare %s).\n", W[i].b, cause_words(&W[i]), W[i].a); } continue; }
        if (++S.arc.cause[k] > rule("cause_patience")) { war_begin(k); if (say) printf("WAR %s will wait no longer and declares war on you (type war)\n", W[i].b); return; } } }
static int war_fact(const char *k, int *out) {
    if (!strcmp(k, "war")) *out = S.arc.war != 0; else if (!strcmp(k, "causes")) { int v = 0; for (int i = 0; i < ENEMIES; i++) v += S.arc.cause[i] > 0; *out = v; }
    else if (!strcmp(k, "breached")) { Row *e = enemy_at_war(); *out = e && !walls_left(e); } else return 0;
    return 1; }
static void war_show(void) { Row *now = enemy_at_war();
    for (int i = 0; i < nw; i++) if (is(&W[i], "ENEMY")) { int k = arc_no(&W[i], ENEMIES); Row *r = find("ROOM", W[i].f);
        printf("ENEMY %s: %s, castle by %s, walls %d, garrison %d in %s. %s%s\n", W[i].a, W[i].b, r ? r->b : W[i].f, walls_left(&W[i]), garrison_left(&W[i]), W[i].i, &W[i] == now ? "AT WAR" : S.arc.settled[k] ? "settled" : S.arc.cause[k] ? "cause: " : "no quarrel", S.arc.cause[k] && &W[i] != now ? cause_words(&W[i]) : ""); }
    if (now) for (int i = 0; i < nw; i++) if (is(&W[i], "PEACE")) printf("PEACE %s: %s (after %s days of war%s)\n", W[i].a, W[i].g, W[i].c, strcmp(W[i].b, "breached") ? "" : ", once their walls are broken"); }
static int war_act(const char *cmd, const char *a, const char *b, int say) {
    if (!strcmp(cmd, "declare")) { Row *e = find("ENEMY", a); if (!e) return no(say, "declare war on whom? (type war)"); int k = arc_no(e, ENEMIES);
        if (S.arc.war) return no(say, "you are already at war");
        if (S.arc.settled[k]) return no(say, "that quarrel is settled");
        if (!S.arc.cause[k]) { if (strcmp(b, "yes")) { if (say) printf("REFUSED you have no cause: your families and followers will think you unjust. To do it anyway: declare %s yes\n", e->a); return 3; }
            discontent_by(rule("unjust_discontent")); for (int i = 0; i < FOLLOWERS; i++) if (with_me(i)) { S.arc.loy[i] -= rule("unjust_loyalty"); if (S.arc.loy[i] < 0) S.arc.loy[i] = 0; } if (say) puts("UNJUST you make war without cause: discontent grows and your followers doubt you"); }
        war_begin(k); if (say) printf("WAR declared on %s. Their walls %d, garrison %d. Call up families (callup 2), march to %s and siege.\n", e->b, walls_left(e), garrison_left(e), find("ROOM", e->f)->b); return 0; }
    if (!strcmp(cmd, "callup")) { int n = *a ? atoi(a) : 0; Row *u = first_of_race(); if (!S.arc.war) return no(say, "you call families to arms only in war");
        if (n < 1 || n > S.arc.families || !u) return no(say, "not so many families to call");
        int men = n * rule("callup_men"); if (S.troops + coming() + away() + men > command_cap()) return no(say, "the King cannot command so many yet");
        if (S.n[u - W] + S.pend[u - W] + men > atoi(u->j)) { if (say) printf("REFUSED %s cannot take so many: these soldiers are named persons or at their limit\n", u->c); return 3; }
        S.arc.families -= n; S.arc.levied += men; S.n[u - W] += men; count(); if (say) printf("CALLED %d families: %d men join the %s\n", n, men, u->c);
        return 0; }
    if (!strcmp(cmd, "siege")) { Row *e = enemy_at_war(); if (!e) return no(say, "you are at war with no one");
        if (strcmp(W[S.room].a, e->f)) { if (say) printf("REFUSED their castle is reached from %s\n", find("ROOM", e->f)->b); return 3; }
        if (S.troops <= 0) return no(say, "no soldiers stand with you");
        int k = arc_no(e, ENEMIES), g = garrison_left(e), w = walls_left(e), mine, his; blows(g, e->i, &mine, &his);
        if (his >= S.troops && strcmp(a, "yes")) { if (say) printf("REFUSED their blow (%d) would destroy your %d soldiers: bring more, or type siege yes\n", his, S.troops); return 3; }
        if (w) S.arc.wall_hurt[k] += mine; else S.arc.garr_hurt[k] += mine;
        int before = S.troops; hit(his, say); count();
        if (say) printf("SIEGE %s: you strike %d at the %s, you lose %d. Yours %d, walls %d, garrison %d\n", e->b, mine, w ? "walls" : "garrison", before - S.troops, S.troops, walls_left(e), garrison_left(e));
        if (say && w && !walls_left(e)) puts("BREACH their walls are broken");
        if (!garrison_left(e) && S.troops > 0) { S.arc.settled[k] = 1; S.gold += atoi(e->j); arc_victory(); if (levels_on()) S.king_xp += rule("xp_victory"); if (say) printf("WON %s is beaten. You take %s gold.\n", e->b, e->j); war_end(say); }
        pass("clash", say); return 0; }
    if (!strcmp(cmd, "peace")) { Row *e = enemy_at_war(), *p = find("PEACE", a); if (!e) return no(say, "you are at war with no one");
        if (!p) return no(say, "peace on which terms? (type war)");
        if (S.arc.war_days < atoi(p->c)) { if (say) printf("REFUSED they will not talk of that before day %s of the war\n", p->c); return 3; }
        if (!strcmp(p->b, "breached") && walls_left(e)) return no(say, "they will not pay while their walls stand");
        int pay = atoi(p->d), get = atoi(e->j) * atoi(p->e) / 100; if (S.gold < pay) return no(say, "not enough gold to meet those terms");
        S.gold += get - pay; discontent_by(atoi(p->f)); S.arc.settled[arc_no(e, ENEMIES)] = 1; if (say) printf("PEACE with %s: %s. Gold %+d\n", e->b, p->g, get - pay); war_end(say); return 0; }
    return -1; }
static void war_choices(void) { char t[200];
    for (int i = 0; i < nw; i++) if (is(&W[i], "ENEMY") && S.arc.cause[arc_no(&W[i], ENEMIES)]) { snprintf(t, sizeof t, "Declare war on %.60s", W[i].b); offer("declare", W[i].a, t); }
    offer("callup", "2", "Call two families to arms"); offer("siege", "", "Siege their castle");
    for (int i = 0; i < nw; i++) if (is(&W[i], "PEACE")) { snprintf(t, sizeof t, "Make peace: %.80s", W[i].g); offer("peace", W[i].a, t); } }
