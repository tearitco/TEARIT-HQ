/* captives.h - prisoners, part of avantasy_op. After a victory some of the beaten are taken. The King holds, ransoms, converts, releases or executes them.
 * CAPTIVE: a=room of the foe b=id c=people d=temperament e=ransom a head f=chance in 100 to join at standing 0 g=will. Every other number is a RULE in captives.pdl. */
static Row *captive_of(int k) { for (int i = 0; i < nw; i++) if (is(&W[i], "FOE") && foe_no(&W[i]) == k) return find("CAPTIVE", W[i].a); return NULL; }
static int captive_no(const char *id) { for (int k = 0; k < FOES; k++) { Row *c = S.capn[k] ? captive_of(k) : NULL; if (c && !strcmp(c->b, id)) return k; } return -1; }
static int captives_total(void) { int v = 0; for (int k = 0; k < FOES; k++) v += S.capn[k]; return v; }
static void capture(const Row *f, int say) {
    Row *c = find("CAPTIVE", f->a); if (!c) return; int k = foe_no(f), n = atoi(f->c) * rule("capture_pct") / 100; if (n < 1) n = 1;
    if (!S.capn[k]) { S.will[k] = atoi(c->g); S.harshed[k] = 0; }
    S.capn[k] += n; if (say) printf("PRISONERS %d of %s are taken (type captives)\n", n, c->c); }
/* prisoners eat after the army does; unfed ones remember it */
static void captives_dawn(int say) { if (!captives_total()) { S.starved = 0; return; } int need = captives_total() * rule("captive_ration");
    if (S.food >= need) { S.food -= need; S.starved = 0; } else { S.food = 0; S.starved++; if (say) printf("HUNGRY the prisoners have not enough\n"); } }
static int mean_standing(void) { int v = 0, n = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "FACTION")) { v += S.stand[fac_no(&W[i])]; n++; } return n ? v / n : 0; }
static void all_favour(int by) { for (int i = 0; i < nw; i++) if (is(&W[i], "FACTION")) favour(W[i].a, by, 0); }
/* the chance in 100 that one of them will join: their people, the King's favour among the factions, and whether anyone here goes hungry */
static int join_chance(const Row *c) { int v = atoi(c->f) + mean_standing() / rule("convert_standing_div") - (S.unfed || S.starved ? rule("convert_hunger_pen") : 0); return v < 0 ? 0 : v > 100 ? 100 : v; }
static void captives_show(void) { if (!captives_total()) { puts("No prisoners are held."); return; }
    for (int k = 0; k < FOES; k++) if (S.capn[k]) { Row *c = captive_of(k); printf("HELD %s: %d of %s, will %d, ransom %d gold%s\n", c->b, S.capn[k], c->c, S.will[k], S.capn[k] * atoi(c->e), S.starved ? ", hungry" : ""); } }
/* returns -1 when the command is not one of these */
static int captive_act(const char *cmd, const char *arg, int say) {
    char a[64] = "", b[64] = ""; sscanf(arg, "%63s %63s", a, b);
    if (strcmp(cmd, "ransom") && strcmp(cmd, "release") && strcmp(cmd, "execute") && strcmp(cmd, "convert")) return -1;
    int k = captive_no(a); if (k < 0) return no(say, "you hold no such prisoners (type captives)"); Row *c = captive_of(k); int n = S.capn[k];
    if (!strcmp(cmd, "ransom")) { S.gold += n * atoi(c->e); S.capn[k] = 0; if (say) printf("RANSOMED %d of %s for %d gold\n", n, c->c, n * atoi(c->e)); return 0; }
    if (!strcmp(cmd, "release")) { all_favour(rule("release_favour")); S.capn[k] = 0; if (say) printf("RELEASED %d of %s. It is spoken of: every faction thinks %d better of you\n", n, c->c, rule("release_favour")); return 0; }
    if (!strcmp(cmd, "execute")) { if (strcmp(b, "yes")) return no(say, "this cannot be undone and is not forgotten: type execute <who> yes");
        all_favour(rule("execute_favour")); S.unrest += rule("execute_unrest"); clamp_unrest(); S.no_quarter = 1; if (S.revenge < 3) S.revenge++; S.capn[k] = 0;
        if (say) printf("EXECUTED %d of %s. Favour %d with every faction, unrest %d. No quarter will be given to you, and they will come for revenge.\n", n, c->c, rule("execute_favour"), S.unrest);
        return 0; }
    /* convert */
    if (rule("convert_needs_will") && S.will[k] > 0) { if (say) printf("REFUSED their will is not spent (%d): find what reaches them\n", S.will[k]); return 3; }
    if (S.parleyed[k] == S.t / watches() + 1) return no(say, "you have already asked them today");
    int joined = (n * join_chance(c) + 50) / 100, turned = (n - joined) * rule("betray_pct") / 100, space = command_cap() - S.troops - coming() - away();
    Row *u = NULL; for (int i = 0; i < nw; i++) if (is(&W[i], "UNIT") && !strcmp(W[i].b, S.harshed[k] ? "broken" : "turned")) u = &W[i];
    if (!u) return no(say, "there is no place for them in your army");
    if (joined > space) joined = space < 0 ? 0 : space;
    S.parleyed[k] = S.t / watches() + 1; S.n[u - W] += joined; S.capn[k] -= joined + turned; count();
    int stolen = turned * rule("betray_gold"); if (stolen > S.gold) stolen = S.gold; S.gold -= stolen;
    if (say) { printf("CONVERT %s: %d join as %s, %d still refuse", c->b, joined, u->c, S.capn[k]); if (turned) printf(", %d betray you and flee with %d gold", turned, stolen); puts(""); }
    return 0; }
static void captive_choices(void) { char t[200];
    for (int k = 0; k < FOES; k++) if (S.capn[k]) { Row *c = captive_of(k);
        snprintf(t, sizeof t, "Ask %.60s to join you", c->c); offer("convert", c->b, t);
        snprintf(t, sizeof t, "Ransom %.60s (%d gold)", c->c, S.capn[k] * atoi(c->e)); offer("ransom", c->b, t);
        snprintf(t, sizeof t, "Release %.60s", c->c); offer("release", c->b, t); } }
/* WILL: the King chooses an approach; the temperament decides what it does. Harsh methods are one plain choice with a lasting cost. */
static int temper_shift(const Row *t, const char *way) { const char *v = !strcmp(way, "teach") ? t->c : !strcmp(way, "feed") ? t->d : !strcmp(way, "entertain") ? t->e : !strcmp(way, "labour") ? t->f : t->g; return atoi(v); }
static int will_act(const char *cmd, const char *arg, int say) {
    char a[64] = "", b[64] = ""; sscanf(arg, "%63s %63s", a, b);
    if (!strcmp(cmd, "train")) { Row *u = unit(a), *l = find("LESSON", b); if (!u || S.n[u - W] <= 0) return no(say, "no such unit of yours stands here"); if (!l) return no(say, "train <unit> drill or letters");
        int at = (int)(u - W), day = S.t / watches() + 1; if (S.taught[at] == day) return no(say, "they have had their lesson today"); if (S.gold < atoi(l->c)) return no(say, "not enough gold");
        S.gold -= atoi(l->c); S.xp[at] += atoi(l->d); S.taught[at] = day; if (say) printf("TRAINED %s: %s, experience %d, level %d\n", u->c, l->b, S.xp[at], level_at(u->d, S.xp[at]));
        pass(cmd, say); return 0; }
    if (strcmp(cmd, "approach")) return -1;
    int k = captive_no(a); if (k < 0) return no(say, "you hold no such prisoners (type captives)"); Row *c = captive_of(k), *way = find("APPROACH", b), *t = find("TEMPER", c->d);
    if (!way) return no(say, "approach <who> teach, feed, entertain, labour or harsh");
    if (!t) { fprintf(stderr, "no TEMPER %s\n", c->d); exit(2); }
    int day = S.t / watches() + 1, n = S.capn[k], gold = atoi(way->c), food = atoi(way->d) * n;
    if (S.worked[k] == day) return no(say, "you have already worked on them today");
    if (S.gold < gold) return no(say, "not enough gold");
    if (S.food < food) return no(say, "not enough rations");
    S.gold += atoi(way->e) * n - gold; S.food -= food; S.worked[k] = day;
    int shift = temper_shift(t, way->a); S.will[k] += shift; if (S.will[k] < 0) S.will[k] = 0; if (S.will[k] > 100) S.will[k] = 100;
    if (say) printf("%s (%s): %s. Will %d\n", way->b, c->c, shift < 0 ? "something gives" : shift > 0 ? "they harden" : "nothing stirs", S.will[k]);
    if (say && shift < 0 && strcmp(way->a, "harsh")) printf("LEARNED %s: %s\n", c->c, t->b);
    if (!strcmp(way->a, "harsh")) { S.harshed[k] = 1; all_favour(rule("harsh_favour")); S.unrest += rule("harsh_unrest"); clamp_unrest();
        if (say) printf("It is not forgotten: favour %d with every faction, unrest %d. Whoever joins after this joins broken.\n", rule("harsh_favour"), S.unrest);
        if (S.unrest >= rule("revolt_unrest")) { int gone = (S.capn[k] * rule("revolt_escape_pct") + 99) / 100; S.capn[k] -= gone; int before = S.troops; suffer((S.troops * rule("captive_revolt_troop_pct") + 99) / 100, 0); count();
            if (say) printf("REVOLT %d prisoners break free and %d of your soldiers are lost\n", gone, before - S.troops); } }
    pass(cmd, say);
    return 0; }
static void will_choices(void) { char t[200], x[120];
    for (int k = 0; k < FOES; k++) if (S.capn[k]) { Row *c = captive_of(k); for (int i = 0; i < nw; i++) if (is(&W[i], "APPROACH")) { snprintf(t, sizeof t, "%.60s: %.60s", W[i].b, c->c); snprintf(x, sizeof x, "%.40s %.40s", c->b, W[i].a); offer("approach", x, t); } }
    for (int i = 0; i < nw; i++) if (standing(&W[i]) && atoi(rank_of(&W[i])->c) == 1) { snprintf(t, sizeof t, "Drill %.60s", W[i].c); snprintf(x, sizeof x, "%.40s drill", W[i].b); offer("train", x, t); } }
