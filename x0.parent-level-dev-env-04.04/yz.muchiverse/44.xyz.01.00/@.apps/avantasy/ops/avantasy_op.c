/* avantasy_op <world.pdl> <ledger> look|status|go <dir>|recruit|form <name>|clash
 * The ledger is the only state: it holds accepted commands and is replayed on every call.
 * Exit 0 done, 2 usage or bad data, 3 move refused (nothing written), 4 ledger holds a move the rules refuse.
 * GAME CONVENTION: clash losses are a percentage of the other side's troops, not a physical model. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { char k[8], a[64], b[64], c[160], d[64], e[32]; } Row;
static Row W[128]; static int nw;
static struct { int room, troops, gold, foe[128]; char form[64]; } S;
static void trim(char *s) { char *p = s; while (*p == ' ') p++; memmove(s, p, strlen(p) + 1); size_t n = strlen(s); while (n && (s[n-1] == ' ' || s[n-1] == '\n' || s[n-1] == '\r')) s[--n] = 0; }
static int rule(const char *k) { for (int i = 0; i < nw; i++) if (!strcmp(W[i].k, "RULE") && !strcmp(W[i].a, k)) return atoi(W[i].b); fprintf(stderr, "missing RULE %s\n", k); exit(2); }
static Row *find(const char *k, const char *a) { for (int i = 0; i < nw; i++) if (!strcmp(W[i].k, k) && !strcmp(W[i].a, a)) return &W[i]; return NULL; }
static int beats(const char *a, const char *b) { Row *r = find("FORM", a); return r && !strcmp(r->b, b); }
static Row *foe_here(void) { Row *f = find("FOE", W[S.room].a); return f && S.foe[f - W] > 0 ? f : NULL; }
static void load(const char *path) {
    FILE *f = fopen(path, "r"); char ln[512]; if (!f) { perror(path); exit(2); }
    while (nw < 128 && fgets(ln, sizeof ln, f)) {
        if (*ln == '#') continue;
        char *c[6] = {"","","","","",""}, *s = ln; int n = 0;
        while (s && n < 6) { c[n++] = s; s = strchr(s, '|'); if (s) *s++ = 0; }
        for (int i = 0; i < n; i++) trim(c[i]);
        if (!*c[0]) continue;
        Row *r = &W[nw++];
        snprintf(r->k, sizeof r->k, "%s", c[0]); snprintf(r->a, sizeof r->a, "%s", c[1]); snprintf(r->b, sizeof r->b, "%s", c[2]);
        snprintf(r->c, sizeof r->c, "%s", c[3]); snprintf(r->d, sizeof r->d, "%s", c[4]); snprintf(r->e, sizeof r->e, "%s", c[5]);
    }
    fclose(f);
}
static void look(void) {
    Row *r = &W[S.room], *f = foe_here();
    printf("%s. %s\n", r->b, r->c);
    for (int i = 0; i < nw; i++) if (!strcmp(W[i].k, "EXIT") && !strcmp(W[i].a, r->a)) printf("EXIT %s\n", W[i].b);
    if (f) printf("FOE %s: %d soldiers in %s\n", f->b, S.foe[f - W], f->d);
}
static void status(void) { printf("STATUS room=%s troops=%d gold=%d form=%s\n", W[S.room].a, S.troops, S.gold, S.form); }
/* one accepted command. say=0 while replaying. */
static int act(const char *cmd, const char *arg, int say) {
    if (S.troops <= 0) { if (say) puts("REFUSED your army is gone"); return 3; }
    if (!strcmp(cmd, "go")) {
        for (int i = 0; i < nw; i++) if (!strcmp(W[i].k, "EXIT") && !strcmp(W[i].a, W[S.room].a) && !strcmp(W[i].b, arg)) {
            if (foe_here() && strcmp(arg, "south")) { if (say) printf("REFUSED %s bars the way\n", foe_here()->b); return 3; }
            S.room = (int)(find("ROOM", W[i].c) - W); if (say) look(); return 0;
        }
        if (say) puts("REFUSED no way there");
        return 3;
    }
    if (!strcmp(cmd, "recruit")) {
        if (strcmp(W[S.room].d, "yes") || S.gold < rule("recruit_cost")) { if (say) puts("REFUSED no muster here, or not enough gold"); return 3; }
        S.gold -= rule("recruit_cost"); S.troops += rule("recruit_troops"); if (say) status(); return 0;
    }
    if (!strcmp(cmd, "form")) {
        if (!find("FORM", arg)) { if (say) puts("REFUSED unknown formation"); return 3; }
        snprintf(S.form, sizeof S.form, "%s", arg); if (say) status(); return 0;
    }
    if (!strcmp(cmd, "clash")) {
        Row *f = foe_here(); if (!f) { if (say) puts("REFUSED nothing to fight"); return 3; }
        int at = (int)(f - W), mine = S.troops * rule("strike_pct") / 100, his = S.foe[at] * rule("strike_pct") / 100;
        if (beats(S.form, f->d)) mine = mine * rule("advantage_pct") / 100;
        if (beats(f->d, S.form)) his = his * rule("advantage_pct") / 100;
        if (mine < 1) mine = 1;
        if (his < 1) his = 1;
        S.foe[at] = S.foe[at] > mine ? S.foe[at] - mine : 0; S.troops = S.troops > his ? S.troops - his : 0;
        if (S.foe[at] == 0 && S.troops > 0) S.gold += atoi(f->e);
        if (say) { printf("CLASH you strike %d, you lose %d. Yours %d, theirs %d\n", mine, his, S.troops, S.foe[at]);
            if (!S.troops) puts("DEFEAT"); else if (!S.foe[at]) printf("VICTORY %s is routed\n", f->b); }
        return 0;
    }
    if (say) puts("REFUSED unknown command");
    return 3;
}
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: avantasy_op world.pdl ledger look|status|go <dir>|recruit|form <name>|clash\n"); return 2; }
    load(argv[1]);
    S.room = -1; for (int i = 0; i < nw; i++) { if (S.room < 0 && !strcmp(W[i].k, "ROOM")) S.room = i; if (!strcmp(W[i].k, "FOE")) S.foe[i] = atoi(W[i].c); }
    if (S.room < 0 || !find("FORM", "wall")) { fprintf(stderr, "bad world data\n"); return 2; }
    S.troops = rule("start_troops"); S.gold = rule("start_gold"); strcpy(S.form, "loose");
    FILE *l = fopen(argv[2], "r"); char ln[160];
    if (l) { while (fgets(ln, sizeof ln, l)) { char c[64] = "", a[64] = ""; sscanf(ln, "%63s %63s", c, a);
            if (act(c, a, 0)) { printf("LEDGER REFUSED at: %s", ln); return 4; } } fclose(l); }
    const char *cmd = argv[3], *arg = argc > 4 ? argv[4] : "";
    if (!strcmp(cmd, "look")) { look(); return 0; }
    if (!strcmp(cmd, "status")) { status(); return 0; }
    int rc = act(cmd, arg, 1);
    if (!rc) { l = fopen(argv[2], "a+"); if (!l) { perror(argv[2]); return 2; }
        if (!fseek(l, -1, SEEK_END) && fgetc(l) != '\n') { fseek(l, 0, SEEK_END); fputc('\n', l); }   /* a row without a newline must not swallow this one */
        fseek(l, 0, SEEK_END); fprintf(l, "%s%s%s\n", cmd, *arg ? " " : "", arg); if (fclose(l)) return 2; }
    return rc;
}
