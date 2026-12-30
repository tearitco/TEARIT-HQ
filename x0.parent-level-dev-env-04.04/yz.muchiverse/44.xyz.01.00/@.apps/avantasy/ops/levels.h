/* levels.h - experience and levels, part of avantasy_op (included, one replay, one authority). Nothing is stored: XP is counted while the ledger replays.
 * The curve is RPG Maker MV's (Game_Actor.expForLevel, the same as chim_xp_op); each rank's class and curve name come from the house database
 * &.widgits/db-hq/data/classes.pdl; the curve's four numbers and every unlock are rows in level.pdl. RULE levels_on 0 turns all of it off. */
static int levels_on(void) { return rule("levels_on"); }
/* the curve name of a class, from the database rows (CLASS | name | X then CLASS | exp_curve | Y) */
static const Row *curve_of_rank(const char *rank) {
    Row *rc = find("RANKCLASS", rank); if (!rc) { fprintf(stderr, "no RANKCLASS for rank %s\n", rank); exit(2); }
    int mine = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "CLASS")) {
        if (!strcmp(W[i].a, "name")) mine = !strcmp(W[i].b, rc->b);
        else if (mine && !strcmp(W[i].a, "exp_curve")) { Row *c = find("CURVE", W[i].b); if (!c) { fprintf(stderr, "no CURVE %s\n", W[i].b); exit(2); } return c; } }
    fprintf(stderr, "no class %s with an exp_curve in classes.pdl\n", rc->b); exit(2); }
static long xp_for(const Row *c, int level) { double l = level, basis = atoi(c->b), extra = atoi(c->c), a = atoi(c->d), b = atoi(c->e);
    if (level <= 1) return 0;
    return lround(basis * pow(l - 1, 0.9 + a / 250) * l * (l + 1) / (6 + l * l / 50 / b) + (l - 1) * extra); }
static int level_at(const char *rank, long xp) { if (!levels_on()) return 1; const Row *c = curve_of_rank(rank); int l = 1; while (l < 99 && xp_for(c, l + 1) <= xp) l++; return l; }
static int king_level(void) { return level_at("king", S.king_xp); }
/* the level a thing opens at: UNLOCK | what | level | words */
static int opens_at(const char *what) { Row *u = find("UNLOCK", what); return u && levels_on() ? atoi(u->b) : 1; }
static int locked(const char *what, int say) { int need = opens_at(what); if (king_level() >= need) return 0;
    if (say) printf("REFUSED %s opens when the King is level %d (now %d): win battles and finish deeds\n", find("UNLOCK", what)->c, need, king_level());
    return 1; }
/* how many soldiers the King may command: CAP | level | soldiers, the last row not above his level */
static int command_cap(void) { if (!levels_on()) return 1000000; int cap = 0, lv = king_level(); for (int i = 0; i < nw; i++) if (is(&W[i], "CAP") && atoi(W[i].a) <= lv) cap = atoi(W[i].b); if (cap < 1) { fprintf(stderr, "no CAP row for level %d\n", lv); exit(2); } return cap; }
static int strike_bonus(int u) { return (level_at(W[u].d, S.xp[u]) - 1) * (levels_on() ? rule("level_strike_pct") : 0); }
static void king_line(void) { if (!levels_on() || !S.race) return; int l = king_level(); printf("KING level %d, experience %ld of %ld for the next. Commands %d of %d soldiers.\n", l, S.king_xp, xp_for(curve_of_rank("king"), l + 1), S.troops, command_cap()); }
