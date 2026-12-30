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
    for (int k = 0; k < FOES; k++) if (S.capn[k]) { Row *c = captive_of(k); printf("HELD %s: %d of %s, ransom %d gold%s\n", c->b, S.capn[k], c->c, S.capn[k] * atoi(c->e), S.starved ? ", hungry" : ""); } }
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
    if (S.parleyed[k] == S.t / watches() + 1) return no(say, "you have already asked them today");
    int joined = n * join_chance(c) / 100, turned = (n - joined) * rule("betray_pct") / 100, space = command_cap() - S.troops - coming() - away();
    Row *u = find("UNIT", S.harshed[k] ? "broken" : "turned"); if (!u) return no(say, "there is no place for them in your army");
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
