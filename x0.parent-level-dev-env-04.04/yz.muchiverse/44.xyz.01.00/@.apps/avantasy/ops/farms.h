/* farms.h - land bought, sown and harvested by days and seasons. Harvests are rations: the same store feeds the army and the families.
 * SEASON: a=id b=name c=days (rows in order make the year).  PLOT: a=id b=name c=room where sold d=price e=houses for families.
 * CROP: a=id b=name c=seed in rations d=days to ripen e=rations reaped f=seasons it may be sown, commas g=stands through winter yes|no. */
static Row *season_of(int day) { int year = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "SEASON")) year += atoi(W[i].c); if (!year) return NULL;
    day %= year; for (int i = 0; i < nw; i++) if (is(&W[i], "SEASON")) { if (day < atoi(W[i].c)) return &W[i]; day -= atoi(W[i].c); } return NULL; }
static void arc_season(void) { if (!arc_on()) return; int d = S.t / watches(), left = 1; Row *s = season_of(d); if (!s) return; while (season_of(d + left) == s && left < 99) left++; printf("SEASON %s, %d day%s left in it\n", s->b, left, left == 1 ? "" : "s"); }
static int plot_count(int what) { int v = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "PLOT")) { int k = arc_no(&W[i], PLOTS); if (!S.arc.plot[k]) continue;
        const Row *c = S.arc.crop[k] ? &W[S.arc.crop[k] - 1] : NULL; v += what == 0 ? 1 : what == 1 ? c != NULL : what == 2 ? c && S.arc.age[k] >= atoi(c->d) : !c; }
    return v; }
static void farms_dawn(int say) { int day = S.t / watches(); Row *now = season_of(day), *was = season_of(day - 1); int frost = now && was != now && !strcmp(now->a, "winter");
    for (int i = 0; i < nw; i++) if (is(&W[i], "PLOT")) { int k = arc_no(&W[i], PLOTS); if (!S.arc.crop[k]) continue; const Row *c = &W[S.arc.crop[k] - 1]; S.arc.age[k]++;
        if (frost && strcmp(c->g, "yes")) { S.arc.crop[k] = 0; if (say) printf("FROST the %s on %s is lost to winter\n", c->b, W[i].b); }
        else if (S.arc.age[k] > atoi(c->d) + rule("rot_days")) { S.arc.crop[k] = 0; if (say) printf("ROTTED the %s on %s stood too long unreaped\n", c->b, W[i].b); }
        else if (say && S.arc.age[k] == atoi(c->d)) printf("RIPE the %s on %s: type harvest\n", c->b, W[i].b); } }
static int farms_fact(const char *k, int *out) {
    if (!strcmp(k, "plots")) *out = plot_count(0); else if (!strcmp(k, "sown")) *out = plot_count(1); else if (!strcmp(k, "ripe")) *out = plot_count(2); else if (!strcmp(k, "fallow")) *out = plot_count(3); else return 0;
    return 1; }
static int family_help(void);
static int harvest_of(const Row *c) { return atoi(c->e) * (100 + trust("harvest") + family_help()) / 100; }
static void farms_show(void) { arc_season();
    for (int i = 0; i < nw; i++) if (is(&W[i], "PLOT")) { int k = arc_no(&W[i], PLOTS); Row *r = find("ROOM", W[i].c);
        if (!S.arc.plot[k]) printf("PLOT %s: %s, for sale in %s for %s gold, room for %s families\n", W[i].a, W[i].b, r ? r->b : W[i].c, W[i].d, W[i].e);
        else if (!S.arc.crop[k]) printf("PLOT %s: %s, yours, fallow\n", W[i].a, W[i].b);
        else { const Row *c = &W[S.arc.crop[k] - 1]; int left = atoi(c->d) - S.arc.age[k]; if (left > 0) printf("PLOT %s: %s, %s, ripe in %d days\n", W[i].a, W[i].b, c->b, left); else printf("PLOT %s: %s, %s, RIPE (%d rations)\n", W[i].a, W[i].b, c->b, harvest_of(c)); } }
    for (int i = 0; i < nw; i++) if (is(&W[i], "CROP")) printf("CROP %s: %s. Seed %s rations, %s days, reaps %s; sow in %s%s\n", W[i].a, W[i].b, W[i].c, W[i].d, W[i].e, W[i].f, !strcmp(W[i].g, "yes") ? "; stands through winter" : "; frost kills it"); }
static int farms_act(const char *cmd, const char *a, const char *b, int say) {
    if (!strcmp(cmd, "buyland")) { Row *p = find("PLOT", a); if (!p) return no(say, "no such plot (type farms)"); int k = arc_no(p, PLOTS);
        if (S.arc.plot[k]) return no(say, "that land is already yours");
        for (int j = 0; j < G.players; j++) if (j != cur && PS[j].arc.plot[k]) return no(say, "another lord owns that land");
        if (strcmp(W[S.room].a, p->c)) { if (say) printf("REFUSED that land is sold in %s\n", find("ROOM", p->c)->b); return 3; }
        if (S.gold < atoi(p->d)) return no(say, "not enough gold");
        S.gold -= atoi(p->d); S.arc.plot[k] = 1; if (say) printf("BOUGHT %s is yours. Sow it: plant %s <crop>\n", p->b, p->a); return 0; }
    if (!strcmp(cmd, "plant")) { Row *p = find("PLOT", a), *c = find("CROP", b); if (!p || !S.arc.plot[arc_no(p, PLOTS)]) return no(say, "you own no such plot (type farms)"); int k = arc_no(p, PLOTS);
        if (!c) return no(say, "plant <plot> <crop> (type farms to see the crops)");
        if (S.arc.crop[k]) return no(say, "that plot is already sown");
        Row *s = season_of(S.t / watches()); char seasons[200], now[80]; snprintf(seasons, sizeof seasons, ",%s,", c->f); snprintf(now, sizeof now, ",%.60s,", s ? s->a : "");
        if (!strstr(seasons, now)) { if (say) printf("REFUSED %s is not sown in %s; sow it in %s\n", c->b, s ? s->b : "this season", c->f); return 3; }
        if (S.food < atoi(c->c)) return no(say, "not enough rations for seed");
        S.food -= atoi(c->c); S.arc.crop[k] = (int)(c - W) + 1; S.arc.age[k] = 0; if (say) printf("SOWN %s on %s, ripe in %s days\n", c->b, p->b, c->d); return 0; }
    if (!strcmp(cmd, "harvest")) { int got = 0; if (*a && !find("PLOT", a)) return no(say, "no such plot");
        for (int i = 0; i < nw; i++) if (is(&W[i], "PLOT") && (!*a || !strcmp(W[i].a, a))) { int k = arc_no(&W[i], PLOTS); if (!S.arc.crop[k]) continue; const Row *c = &W[S.arc.crop[k] - 1]; if (S.arc.age[k] < atoi(c->d)) continue;
            S.food += harvest_of(c); S.arc.crop[k] = 0; got++; if (say) printf("HARVEST %s: +%d rations of %s. Rations %d\n", W[i].b, harvest_of(c), c->b, S.food); }
        return got ? 0 : no(say, "nothing is ripe"); }
    return -1; }
static void farms_choices(void) { char t[200], x[120];
    offer("harvest", "", "Harvest what is ripe");
    for (int i = 0; i < nw; i++) if (is(&W[i], "PLOT")) { snprintf(t, sizeof t, "Buy %.60s (%s gold)", W[i].b, W[i].d); offer("buyland", W[i].a, t);
        for (int c = 0; c < nw; c++) if (is(&W[c], "CROP")) { snprintf(x, sizeof x, "%.40s %.40s", W[i].a, W[c].a); snprintf(t, sizeof t, "Sow %.40s on %.60s", W[c].b, W[i].b); offer("plant", x, t); } } }
