/* loyalty.h - named followers. Each stays for reasons that are rows, is judged at each dawn, and leaves for good when loyalty falls too low.
 * FOLLOWER: a=id b=name c=room where found d=gold to win e=starting loyalty f=what their loyalty helps g=percent h=why they stay.
 * CARE: a=follower b=fact c=lt|gt|eq d=number e=loyalty gained when so f=lost when not g=word when so h=word when not. */
static int with_me(int k) { return S.arc.with[k] == 1; }
/* the help of one kind from followers who trust you */
static int trust(const char *kind) { int v = 0; if (!arc_on()) return 0;
    for (int i = 0; i < nw; i++) if (is(&W[i], "FOLLOWER") && !strcmp(W[i].f, kind)) { int k = arc_no(&W[i], FOLLOWERS); if (with_me(k) && S.arc.loy[k] >= rule("loyalty_trust")) v += atoi(W[i].g); }
    return v; }
static void loyalty_dawn(int say) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "FOLLOWER")) { int k = arc_no(&W[i], FOLLOWERS); if (!with_me(k)) continue;
        int was = S.arc.loy[k]; char why[300] = "";
        for (int c = 0; c < nw; c++) if (is(&W[c], "CARE") && !strcmp(W[c].a, W[i].a)) { int so = holds(W[c].b, W[c].c, atoi(W[c].d)); int d = so ? atoi(W[c].e) : -atoi(W[c].f); S.arc.loy[k] += d;
            snprintf(why + strlen(why), sizeof why - strlen(why), "%s%s", *why ? "; " : "", so ? W[c].g : W[c].h); }
        if (S.arc.loy[k] > 100) S.arc.loy[k] = 100;
        if (S.arc.loy[k] < 0) S.arc.loy[k] = 0;
        if (S.arc.loy[k] < rule("loyalty_leave")) { S.arc.with[k] = 2; if (say) printf("LEFT %s leaves your service: %s. They will not come back.\n", W[i].b, why); continue; }
        if (say && S.arc.loy[k] != was) printf("LOYALTY %s %d (%+d): %s\n", W[i].b, S.arc.loy[k], S.arc.loy[k] - was, why);
        if (say && S.arc.loy[k] < rule("loyalty_warn")) printf("WAVERING %s may soon leave: give a gift (gift %s) or mend what grieves them.\n", W[i].b, W[i].a); } }
static int loyalty_fact(const char *k, int *out) { int have = 0, shaky = 0;
    for (int i = 0; i < nw; i++) if (is(&W[i], "FOLLOWER")) { int n = arc_no(&W[i], FOLLOWERS); if (with_me(n)) { have++; shaky += S.arc.loy[n] < rule("loyalty_warn"); } }
    if (!strcmp(k, "followers")) *out = have; else if (!strcmp(k, "wavering")) *out = shaky; else if (!strcmp(k, "unfed")) *out = S.unfed;
    else if (!strcmp(k, "days_since_win")) *out = S.arc.won_day ? S.t / watches() + 1 - S.arc.won_day : 999; else return 0;
    return 1; }
static void followers_show(void) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "FOLLOWER")) { int k = arc_no(&W[i], FOLLOWERS); Row *r = find("ROOM", W[i].c);
        if (S.arc.with[k] == 2) { printf("FOLLOWER %s: %s, gone\n", W[i].a, W[i].b); continue; }
        if (!with_me(k)) { printf("FOLLOWER %s: %s, not yet yours; found in %s, %s gold. %s\n", W[i].a, W[i].b, r ? r->b : W[i].c, W[i].d, W[i].h); continue; }
        printf("FOLLOWER %s: %s, loyalty %d%s. %s (%s +%s%% at %d or more)\n", W[i].a, W[i].b, S.arc.loy[k], S.arc.loy[k] < rule("loyalty_warn") ? ", WAVERING" : "", W[i].h, W[i].f, W[i].g, rule("loyalty_trust")); } }
static int loyalty_act(const char *cmd, const char *a, int say) {
    if (strcmp(cmd, "win") && strcmp(cmd, "gift")) return -1;
    Row *f = find("FOLLOWER", a); if (!f) return no(say, "no such follower (type followers)"); int k = arc_no(f, FOLLOWERS);
    if (!strcmp(cmd, "win")) {
        if (S.arc.with[k] == 1) return no(say, "they already follow you");
        if (S.arc.with[k] == 2) return no(say, "they left, and will not come back");
        if (strcmp(W[S.room].a, f->c)) { if (say) printf("REFUSED %s is found in %s\n", f->b, find("ROOM", f->c)->b); return 3; }
        if (S.gold < atoi(f->d)) return no(say, "not enough gold");
        S.gold -= atoi(f->d); S.arc.with[k] = 1; S.arc.loy[k] = atoi(f->e); if (say) printf("WON %s follows you, loyalty %d. %s\n", f->b, S.arc.loy[k], f->h); return 0; }
    if (!with_me(k)) return no(say, "they do not follow you");
    if (S.arc.gifted[k] == S.t / watches() + 1) return no(say, "one gift a day");
    if (S.gold < rule("gift_gold")) return no(say, "not enough gold");
    S.gold -= rule("gift_gold"); S.arc.gifted[k] = S.t / watches() + 1; S.arc.loy[k] += rule("gift_loyalty"); if (S.arc.loy[k] > 100) S.arc.loy[k] = 100;
    if (say) printf("GIFT to %s: loyalty %d\n", f->b, S.arc.loy[k]);
    return 0; }
static void loyalty_choices(void) { char t[200];
    for (int i = 0; i < nw; i++) if (is(&W[i], "FOLLOWER")) { snprintf(t, sizeof t, "Win %.60s to your service (%s gold)", W[i].b, W[i].d); offer("win", W[i].a, t); snprintf(t, sizeof t, "Give %.60s a gift", W[i].b); if (S.arc.loy[arc_no(&W[i], FOLLOWERS)] < rule("loyalty_warn")) offer("gift", W[i].a, t); } }
