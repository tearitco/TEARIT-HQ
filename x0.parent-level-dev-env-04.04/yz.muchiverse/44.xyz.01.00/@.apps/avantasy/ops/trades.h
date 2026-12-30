/* trades.h - shops and trades with keepers. A crown shop is yours: its takings less the keeper's wage and the stock. A folk trade belongs to its family:
 * you grant the charter and draw a due from its takings. Takings grow with the families who live on your land.
 * SHOP: a=id b=name c=room d=price to found e=crown|folk f=keeper g=wage a day h=stock a day i=takings with no families j=takings added a family. RULE takings_cap. */
static int shop_takings(const Row *s) { int v = atoi(s->i) + atoi(s->j) * S.arc.families, cap = rule("takings_cap"); if (v > cap) v = cap; return v * (100 + trust("profit")) / 100; }
static int folk_due(void) { return rule("folk_due_pct"); }
static void trades_dawn(int say) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "SHOP")) { int k = arc_no(&W[i], SHOPS); if (!S.arc.shop[k]) continue; int took = shop_takings(&W[i]);
        if (!strcmp(W[i].e, "folk")) { int due = took * folk_due() / 100; S.gold += due; if (say) printf("TRADE %s takes %d; your due is %d\n", W[i].b, took, due); continue; }
        int wage = atoi(W[i].g), stock = atoi(W[i].h), net = took - wage - stock;
        if (S.gold + net < 0) { S.arc.shop[k] = 0; if (say) printf("SHUT %s: you cannot pay %s, and the doors close\n", W[i].b, W[i].f); continue; }
        S.gold += net; if (say) printf("SHOP %s took %d, wage %d, stock %d: %+d gold%s\n", W[i].b, took, wage, stock, net, net < 0 ? " (a loss: settle more families, or shut it)" : ""); } }
static int trades_fact(const char *k, int *out) { if (strcmp(k, "shops")) return 0; int v = 0; for (int i = 0; i < SHOPS; i++) v += S.arc.shop[i]; *out = v; return 1; }
static void shops_show(void) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "SHOP")) { int k = arc_no(&W[i], SHOPS); Row *r = find("ROOM", W[i].c); int took = shop_takings(&W[i]);
        if (!strcmp(W[i].e, "folk")) printf("SHOP %s: %s, a family trade of %s, %s. Charter %s gold; takes %d a day, your due %d\n", W[i].a, W[i].b, W[i].f, S.arc.shop[k] ? "open" : r ? r->b : W[i].c, W[i].d, took, took * folk_due() / 100);
        else printf("SHOP %s: %s, kept by %s, %s. %s gold to found; takes %d, wage %s, stock %s: %+d a day\n", W[i].a, W[i].b, W[i].f, S.arc.shop[k] ? "open" : r ? r->b : W[i].c, W[i].d, took, W[i].g, W[i].h, took - atoi(W[i].g) - atoi(W[i].h)); } }
static int trades_act(const char *cmd, const char *a, int say) {
    if (strcmp(cmd, "found") && strcmp(cmd, "shut")) return -1;
    Row *s = find("SHOP", a); if (!s) return no(say, "no such trade (type shops)"); int k = arc_no(s, SHOPS);
    if (!strcmp(cmd, "shut")) { if (!S.arc.shop[k]) return no(say, "it is not open"); S.arc.shop[k] = 0; if (say) printf("CLOSED %s\n", s->b); return 0; }
    if (S.arc.shop[k]) return no(say, "it is already open");
    if (strcmp(W[S.room].a, s->c)) { if (say) printf("REFUSED it is founded in %s\n", find("ROOM", s->c)->b); return 3; }
    if (S.gold < atoi(s->d)) return no(say, "not enough gold");
    S.gold -= atoi(s->d); S.arc.shop[k] = 1; if (say) printf("FOUNDED %s, kept by %s\n", s->b, s->f);
    return 0; }
static void trades_choices(void) { char t[200];
    for (int i = 0; i < nw; i++) if (is(&W[i], "SHOP")) { snprintf(t, sizeof t, "Found %.60s (%s gold)", W[i].b, W[i].d); offer("found", W[i].a, t); } }
