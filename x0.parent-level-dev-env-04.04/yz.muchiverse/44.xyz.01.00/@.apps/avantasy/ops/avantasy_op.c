/* avantasy_op <world.pdl> <ledger> races|race [id]|look|status|go <dir>|muster|recruit [unit]|form <name>|clash|rest|provision|equip [unit]|parade [ansi]
 * The ledger is the only state: it holds accepted commands and is replayed on every call.
 * The first accepted command must be `race <id>`. `race` with no id takes it from the preference file race.pick (the choose_race event page).
 * `recruit [unit id]` musters a unit of your race (no id: the first rank and file below its limit). `muster` lists your units.
 * Exit 0 done, 2 usage or bad data, 3 move refused (nothing written), 4 ledger holds a move the rules refuse.
 * GAME CONVENTION: clash losses are a percentage of the other side's troops, not a physical model. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
typedef struct { char k[16], a[64], b[200], c[200], d[200], e[96], f[96], g[96], h[96], i[96], j[96]; } Row;
#define MAXR 1000
static Row W[MAXR]; static int nw;
#define FOES 8
#define DEALS 32
#define MAXP 4
#define ERRANDS 4
#define CONQUESTS 8
#define JOBS 8
#define SEATS 3
#define TEACHERS 8
#define BOOKS 24
#define FOLLOWERS 8
#define PLOTS 8
#define SHOPS 8
#define ENEMIES 4
typedef struct { int loy[FOLLOWERS], with[FOLLOWERS], gifted[FOLLOWERS], won_day; int plot[PLOTS], crop[PLOTS], age[PLOTS]; int shop[SHOPS], families; int stage, building, work, crew; int content, discontent, levy; int war, war_days, levied, cause[ENEMIES], settled[ENEMIES], wall_hurt[ENEMIES], garr_hurt[ENEMIES]; } ArcState;
enum { GUARD = 1, LEASE, GOODSDEAL, TITLEDEAL };
enum { OFFERED = 1, ACTIVE, OWED, CLOSED };
typedef struct { int state, kind, owner, buyer, row, unit, soldiers, days, pay, danger, called, due, late, tried, qty, oath; char hirer[16]; } Deal;
/* what every player shares */
static struct { Deal deal[DEALS]; char name[MAXP][24]; int players, ignored; } G;
static int cur, shared_world;
static struct { int room, troops, gold, t, food, unfed, pend[MAXR], wait[MAXR], unpaid[MAXR], kit[MAXR], foe[MAXR], n[MAXR], wound[MAXR]; char form[64]; Row *race;
    char opened[MAXR]; int clashes[FOES], fell[FOES][MAXR], foe_fell[FOES]; char fform[FOES][64]; int stand[8], trade[8], ally[8], lent[8]; char done[MAXR], beaten[FOES]; int came, down_at[FOES], xp[MAXR]; long king_xp; int good[MAXR], folk[MAXR][3], part[MAXR], unrest, officer[8], budget[8], spent[8], acts[8]; char grant[8][96], ban[8][96]; int petition, title[MAXR], kept, broken, capn[FOES], will[FOES], harshed[FOES], parleyed[FOES], starved, no_quarter, revenge, worked[FOES], taught[MAXR]; struct { int unit, from, escort, deed, days; } errand[ERRANDS]; int held[CONQUESTS], land_hurt[CONQUESTS], tax[CONQUESTS], anger[CONQUESTS]; int jh[JOBS][2][3]; struct { int job, level, teacher, book, read, lesson, from; } course[SEATS]; char engaged[TEACHERS], book[BOOKS]; int hurt[MAXR], idle_mode; ArcState arc; } S;
static void trim(char *s) { char *p = s; while (*p == ' ') p++; memmove(s, p, strlen(p) + 1); size_t n = strlen(s); while (n && (s[n-1] == ' ' || s[n-1] == '\n' || s[n-1] == '\r')) s[--n] = 0; }
static int rule(const char *k) { for (int i = 0; i < nw; i++) if (!strcmp(W[i].k, "RULE") && !strcmp(W[i].a, k)) return atoi(W[i].b); fprintf(stderr, "missing RULE %s\n", k); exit(2); }
static Row *find(const char *k, const char *a) { for (int i = 0; i < nw; i++) if (!strcmp(W[i].k, k) && !strcmp(W[i].a, a)) return &W[i]; return NULL; }
static int beats(const char *a, const char *b) { Row *r = find("FORM", a); return r && !strcmp(r->b, b); }
static Row *foe_here(void) { Row *f = find("FOE", W[S.room].a); return f && S.foe[f - W] > 0 ? f : NULL; }
static int is(const Row *r, const char *k) { return !strcmp(r->k, k); }
/* UNIT: a=race b=id c=name d=rank e=strike f=taken g=start h=per muster i=cost j=most.  RANK: a=id b=title c=falls d=muster e=ability f=value g=needed */
static Row *rank_of(const Row *u) { return find("RANK", u->d); }
static int mine_unit(const Row *u) { return is(u, "UNIT") && (!strcmp(u->a, S.race->a) || find("HIRE", u->a)); }
static int standing(const Row *u) { return mine_unit(u) && S.n[u - W] > 0; }
static void count(void) { S.troops = 0; for (int i = 0; i < nw; i++) if (mine_unit(&W[i])) S.troops += S.n[i]; }
static Row *unit(const char *id) { for (int i = 0; i < nw; i++) if (mine_unit(&W[i]) && !strcmp(W[i].b, id)) return &W[i]; return NULL; }
/* the summed value of one ability over the ranks that have a unit standing (each rank counts once) */
static int ability(const char *what) { int v = 0;
    for (int r = 0; r < nw; r++) if (is(&W[r], "RANK") && !strcmp(W[r].e, what))
        for (int i = 0; i < nw; i++) if (standing(&W[i]) && !strcmp(W[i].d, W[r].a)) { v += atoi(W[r].f); break; }
    return v; }
/* strike and guard added by companions of standing units */
static int companions(const Row *u, int guard) { int v = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "COMPANION") && !strcmp(W[i].a, u->b)) v += atoi(guard ? W[i].d : W[i].c); return v; }
static int taken_of(const Row *u);
/* a blow falls on the lowest rank first, in row order, and what one unit does not soak passes on */
static void suffer(int blow, int say) {
    int touched = 0; Row *front = NULL;
    for (int lvl = 1; lvl <= 99 && blow > 0; lvl++) for (int i = 0; i < nw && blow > 0; i++) {
        Row *u = &W[i]; if (!standing(u) || atoi(rank_of(u)->c) != lvl) continue;
        int taken = taken_of(u); if (!front) front = u;
        if (atoi(u->j) == 1) {   /* one named person */
            int need = (100 - S.wound[i] + taken - 1) / taken; touched = 1;
            if (blow >= need) { S.n[i] = 0; S.wound[i] = 0; blow -= need; if (say) printf("FALLEN %s\n", u->c); }
            else { S.wound[i] += blow * taken; blow = 0; if (say) printf("HURT %s: %d%% of health left\n", u->c, 100 - S.wound[i]); }
        } else {
            int lost = blow * taken / 100;
            if (lost >= S.n[i]) { blow -= (S.n[i] * 100 + taken - 1) / taken; lost = S.n[i]; } else blow = 0;
            S.n[i] -= lost; if (lost) touched = 1;
        }
    }
    if (!touched && front) S.n[front - W]--;   /* the front rank always pays something */
}
/* PAY. CONTRACT: a=id b=gold per 100 weighted heads a day c=unpaid dawns borne d=% gone each unpaid dawn after e=turns coat f=unfed dawns borne g=dawns to join.
 * HIRE: a=unit's side (not a race) b=contract: any race may recruit these. Every other unit is `sworn`. WAGE: a=rank b=how many heads one of that rank is paid as. */
static Row *contract_of(const Row *u) { Row *h = find("HIRE", u->a), *c = find("CONTRACT", h ? h->b : "sworn");
    if (!c) { fprintf(stderr, "no CONTRACT for %s\n", u->b); exit(2); } return c; }
static int weight(const Row *u) { Row *w = find("WAGE", u->d); if (!w) { fprintf(stderr, "no WAGE for rank %s\n", u->d); exit(2); } return atoi(w->b); }
static int heads(const Row *c) { int v = 0; for (int i = 0; i < nw; i++) if (standing(&W[i]) && contract_of(&W[i]) == c) v += S.n[i]; return v; }
static int wages(const Row *c) { int v = 0; for (int i = 0; i < nw; i++) if (standing(&W[i]) && contract_of(&W[i]) == c) v += S.n[i] * weight(&W[i]); return (v * atoi(c->b) + 99) / 100; }
static int coming(void) { int v = 0; for (int i = 0; i < nw; i++) if (mine_unit(&W[i])) v += S.pend[i]; return v; }
/* `gone` heads of one contract leave, lowest rank first. A turncoat joins the foe that stands where the army is. */
static void depart(const Row *c, int gone, int turns, int say) {
    Row *f = turns ? foe_here() : NULL;
    for (int lvl = 1; lvl <= 99 && gone > 0; lvl++) for (int i = 0; i < nw && gone > 0; i++) {
        Row *u = &W[i]; if (!standing(u) || atoi(rank_of(u)->c) != lvl || contract_of(u) != c) continue;
        int go = gone < S.n[i] ? gone : S.n[i]; S.n[i] -= go; gone -= go; if (!S.n[i]) S.wound[i] = 0;
        if (f) S.foe[f - W] += go;
        if (say) printf("%s %s x%d\n", f ? "TURNED to the foe:" : "DESERTED", u->c, go); }
    count();
}
static void pay(int say) {
    for (int k = 0; k < nw; k++) if (is(&W[k], "CONTRACT")) { Row *c = &W[k]; int owed = wages(c);
        if (S.gold >= owed) { S.gold -= owed; S.unpaid[k] = 0; if (say && owed) printf("PAID %s %d gold\n", c->a, owed); continue; }
        S.unpaid[k]++; if (say) printf("UNPAID %s, %d gold owed\n", c->a, owed);
        if (S.unpaid[k] > atoi(c->c)) depart(c, (heads(c) * atoi(c->d) + 99) / 100, !strcmp(c->e, "yes"), say); }
}
static void arrive(int say) {
    for (int i = 0; i < nw; i++) if (mine_unit(&W[i]) && S.pend[i] && --S.wait[i] <= 0) {
        S.n[i] += S.pend[i]; if (say) printf("ARRIVED %s x%d\n", W[i].c, S.pend[i]); S.pend[i] = 0; }
    count();
}
static int opt(const char *k, int d);
static int boon(const char *kind);
static int errand_of(int unit_at);
static int job_power(const char *effect);
static int daily_food(void);
static void school_dawn(int say);
static void arc_dawn(int say);
static void arc_victory(void);
static int arc_fact(const char *k, int *out);
static void arc_next(void);
static int trust(const char *kind);
static void arc_season(void);
static void hit(int blow, int say);
static int errand_away(void);
static void errand_dawn(int say);
static void lands_dawn(int say);
static void deed_done(const Row *d, int say);
static void blows(int enemy, const char *form, int *mine, int *his);
static int nch;
/* UNIFORMS. KIT: a=tier b=name c=gold per 10 heads paid as d=strike % e=% of a blow taken. UNIFORM: a=race b=rank c=colour d=hex e,f,g=what tiers 0,1,2 wear. */
static Row *kit_row(int tier) { char t[16]; snprintf(t, sizeof t, "%d", tier); return find("KIT", t); }
static Row *uniform_of(const Row *u) { for (int i = 0; i < nw; i++) if (is(&W[i], "UNIFORM") && !strcmp(W[i].a, u->a) && !strcmp(W[i].b, u->d)) return &W[i]; return NULL; }
static int taken_of(const Row *u) { int t = atoi(u->f) * atoi(kit_row(S.kit[u - W])->e) / 100; return t < 1 ? 1 : t; }
/* the price of one tier for n heads of a unit */
static int kit_price(const Row *u, int tier, int n) { int paid = n * weight(u), least = rule("kit_min_heads"); if (paid < least) paid = least; return (paid * atoi(kit_row(tier)->c) * (100 - boon("kit") - job_power("gear")) + 999) / 1000; }
static const char *kit_worn(const Row *u) { const Row *r = uniform_of(u); int t = S.kit[u - W]; return t == 0 ? r->e : t == 1 ? r->f : r->g; }
static void parade(int ansi) {
    for (int i = 0; i < nw; i++) if (standing(&W[i])) { const Row *u = &W[i], *r = uniform_of(u), *k = kit_row(S.kit[i]); unsigned c = (unsigned)strtoul(r->d + 1, NULL, 16);
        if (ansi) printf("\033[48;2;%u;%u;%um      \033[0m ", c >> 16 & 255, c >> 8 & 255, c & 255);
        printf("PARADE %s x%d: %s %s. %s kit: %s. strike %s%%, takes %s%% of a blow\n", u->c, S.n[i], r->c, r->d, k->b, kit_worn(u), k->d, k->e); } }
/* FOOD: each head eats ration_per_head at dawn. An unfed army strikes at hungry_strike_pct; once a contract's unfed dawns are used up, desert_pct of its heads walk off each dawn. */
static int daily_food(void) { return (S.troops * rule("ration_per_head") * (100 - job_power("ration")) + 99) / 100; }
static void eat(int say) {
    int need = daily_food();
    if (S.food >= need) { S.food -= need; S.unfed = 0; } else { S.food = 0; S.unfed++; if (say) printf("HUNGRY no rations for %d soldiers\n", S.troops); }
    for (int k = 0; k < nw; k++) if (S.unfed && is(&W[k], "CONTRACT") && S.unfed >= atoi(W[k].f)) depart(&W[k], (heads(&W[k]) * rule("desert_pct") + 99) / 100, 0, say);
}
static void food_line(void) { printf("FOOD %d rations, %d eaten a day", S.food, daily_food()); if (S.unfed) printf(", HUNGRY for %d days", S.unfed); puts(""); }
static void pay_line(void) { int v = 0; for (int k = 0; k < nw; k++) if (is(&W[k], "CONTRACT")) v += wages(&W[k]);
    printf("WAGES %d gold due at dawn\n", v);
    for (int i = 0; i < nw; i++) if (mine_unit(&W[i]) && S.pend[i]) printf("COMING [%s] x%d, not yet arrived\n", W[i].c, S.pend[i]); }
/* TIME: PHASE rows are the watches of a day, in order; COST rows say how many watches a move takes. A dawn is each return to the first watch. */
static int watches(void) { int n = 0; for (int i = 0; i < nw; i++) n += is(&W[i], "PHASE"); return n; }
static Row *phase_now(void) { int k = S.t % watches(); for (int i = 0; i < nw; i++) if (is(&W[i], "PHASE") && !k--) return &W[i]; return NULL; }
static void land_dawn(int say);
static void start(void);
static int guards_of_others(void);
static int rise(int say);
static void capture(const Row *f, int say);
static void captives_dawn(int say);
static void titles_show(void);
static void captives_show(void);
static void deals_dawn(int say);
static int away(void);
static void dawn(int say) { if (say) printf("DAWN day %d\n", S.t / watches() + 1); eat(say); pay(say); arrive(say); land_dawn(say); deals_dawn(say); captives_dawn(say); errand_dawn(say); lands_dawn(say); school_dawn(say); arc_dawn(say); }
/* a roaming foe comes back: FOE column 6 is how many dawns it stays away */
static void respawn(int say) { int k = 0, day = S.t / watches() + 1; for (int i = 0; i < nw; i++) if (is(&W[i], "FOE")) { if (k < FOES && atoi(W[i].f) > 0 && S.down_at[k] && day - S.down_at[k] >= atoi(W[i].f)) { S.foe[i] = atoi(W[i].c) * (100 + (S.revenge ? rule("revenge_pct") * S.revenge : 0)) / 100; S.down_at[k] = 0; S.clashes[k] = 0; S.foe_fell[k] = 0; memset(S.fell[k], 0, sizeof S.fell[k]); if (say) printf("RETURNED %s are back in the %s\n", W[i].b, W[i].a); } k++; } }
static void faction_dawn(int say);
static void pass(const char *cmd, int say) { Row *c = find("COST", cmd);
    for (int i = c ? atoi(c->b) : 0; i > 0; i--) if (++S.t % watches() == 0) { dawn(say); respawn(say); faction_dawn(say); } }
static void clock_line(void) { int d = S.t / watches(), y = rule("days_per_year"); printf("TIME year %d, day %d, %s\n", d / y + 1, d % y + 1, phase_now()->a); arc_season(); }
static int king_level(void); static int level_at(const char *rank, long xp); static void king_line(void);
static void army(void) { printf("ARMY");
    if (!S.troops) printf(" none stands");
    for (int i = 0; i < nw; i++) if (standing(&W[i])) {
        if (atoi(W[i].j) == 1) { printf(" [%s", W[i].c); if (S.wound[i]) printf(", %d%% health", 100 - S.wound[i]);
            for (int c = 0; c < nw; c++) if (is(&W[c], "COMPANION") && !strcmp(W[c].a, W[i].b)) { printf(", %s at their side", W[c].b); if (atoi(W[c].c)) printf(" (+%d strike)", atoi(W[c].c) / 100); if (atoi(W[c].d)) printf(" (army takes %d%% less)", atoi(W[c].d)); }
            printf("]"); }
        else { printf(" [%s x%d", W[i].c, S.n[i]); if (level_at(W[i].d, S.xp[i]) > 1) printf(", level %d", level_at(W[i].d, S.xp[i])); printf("]"); } }
    puts(""); }
static void muster(void) {
    for (int i = 0; i < nw; i++) if (mine_unit(&W[i])) { Row *u = &W[i], *r = rank_of(u);
        if (strcmp(r->d, "yes")) printf("UNIT %s: %s, %s. Commands the army; is never mustered\n", u->b, u->c, r->b);
        else printf("UNIT %s: %s, %s. %d gold for %s, most %s, have %d, %s\n", u->b, u->c, r->b, atoi(u->i), u->h, u->j, S.n[i], contract_of(u)->a); } }
/* a blow in battle: a doctor has some of the fallen rank and file carried back; they return at dawn */
static void hit(int blow, int say) { static int had[MAXR]; memcpy(had, S.n, sizeof had); suffer(blow, say); int heal = job_power("heal"), saved = 0;
    for (int i = 0; i < nw; i++) if (heal && mine_unit(&W[i]) && atoi(W[i].j) > 1 && had[i] > S.n[i]) { int c = (had[i] - S.n[i]) * heal / 100; S.hurt[i] += c; saved += c; }
    if (saved && say) printf("CARRIED %d of the fallen are brought to the doctor; they return at dawn\n", saved); }
static void load(const char *path) {
    FILE *f = fopen(path, "r"); char ln[512]; if (!f) { perror(path); exit(2); }
    while (nw < MAXR && fgets(ln, sizeof ln, f)) {
        if (*ln == '#') continue;
        char *c[11] = {"","","","","","","","","","",""}, *s = ln; int n = 0;
        while (s && n < 11) { c[n++] = s; s = strchr(s, '|'); if (s) *s++ = 0; }
        for (int i = 0; i < n; i++) trim(c[i]);
        if (!*c[0]) continue;
        if (!strcmp(c[0], "INCLUDE")) { char p[1024]; const char *sl = strrchr(path, '/'); snprintf(p, sizeof p, "%.*s%s", sl ? (int)(sl - path + 1) : 0, path, c[1]); load(p); continue; }
        if (!strcmp(c[0], "DATABASE")) { char p[1400]; const char *sl = strrchr(path, '/'); int n = sl ? (int)(sl - path + 1) : 0; snprintf(p, sizeof p, "%.*s%s", n, path, c[1]); if (access(p, R_OK)) snprintf(p, sizeof p, "%.*s../../../&.widgits/db-hq/data/%s", n, path, c[1]); load(p); continue; }
        Row *r = &W[nw++];
        snprintf(r->k, sizeof r->k, "%s", c[0]); snprintf(r->a, sizeof r->a, "%s", c[1]); snprintf(r->b, sizeof r->b, "%s", c[2]);
        snprintf(r->c, sizeof r->c, "%s", c[3]); snprintf(r->d, sizeof r->d, "%s", c[4]); snprintf(r->e, sizeof r->e, "%s", c[5]); snprintf(r->f, sizeof r->f, "%s", c[6]);
        snprintf(r->g, sizeof r->g, "%s", c[7]); snprintf(r->h, sizeof r->h, "%s", c[8]); snprintf(r->i, sizeof r->i, "%s", c[9]); snprintf(r->j, sizeof r->j, "%s", c[10]);
    }
    fclose(f);
}
static void look(void) {
    Row *r = &W[S.room], *f = foe_here();
    printf("%s. %s\n", r->b, r->c);
    for (int i = 0; i < nw; i++) if (!strcmp(W[i].k, "EXIT") && !strcmp(W[i].a, r->a)) printf("EXIT %s\n", W[i].b);
    if (f) printf("FOE %s: %d soldiers in %s\n", f->b, S.foe[f - W], f->d);
}
static const char *first_standing(void) { for (int i = 0; i < nw; i++) if (standing(&W[i]) && atoi(rank_of(&W[i])->c) == 1) return W[i].c; return "none"; }
static void status(void) { printf("STATUS room=%s troops=%d gold=%d form=%s race=%s soldier=%s\n", W[S.room].a, S.troops, S.gold, S.form, S.race->a, first_standing()); king_line(); clock_line(); food_line(); pay_line(); army(); }
static void races(void) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "RACE")) {
        printf("RACE %s: %s. %s\n", W[i].a, W[i].b, W[i].c);
        for (int u = 0; u < nw; u++) if (is(&W[u], "UNIT") && !strcmp(W[u].a, W[i].a)) printf("  %s: %s (%s), %d to start\n", W[u].b, W[u].c, rank_of(&W[u])->b, atoi(W[u].g));
    }
}
#include "players.h"
#include "levels.h"
static Row *first_of_race(void) { for (int i = 0; i < nw; i++) if (is(&W[i], "UNIT") && !strcmp(W[i].a, S.race->a) && atoi(rank_of(&W[i])->c) == 1) return &W[i]; return NULL; }
#include "kingdom.h"
/* the state as rows, for projections (the map); printing it changes nothing */
static int foe_no(const Row *f) { int k = 0; for (int i = 0; i < nw && &W[i] != f; i++) k += is(&W[i], "FOE"); if (k >= FOES) { fprintf(stderr, "too many FOE rows\n"); exit(2); } return k; }
static void dump(void) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "ROOM")) printf("room|%s|%s|%d\n", W[i].a, W[i].b, i == S.room);
    for (int i = 0; i < nw; i++) if (is(&W[i], "EXIT")) printf("exit|%s|%s|%s\n", W[i].a, W[i].b, W[i].c);
    for (int i = 0; i < nw; i++) if (is(&W[i], "FOE")) printf("foe|%s|%s|%d\n", W[i].a, W[i].b, S.foe[i]);
    for (int i = 0; i < nw; i++) if (is(&W[i], "FOE")) { int k = foe_no(&W[i]), c = S.clashes[k];
        printf("battle|%s|%s|%d|%d|%s|%s|%d\n", W[i].a, W[i].b, S.foe[i] + S.foe_fell[k], S.foe[i], W[i].d, c ? S.fform[k] : S.form, c);
        for (int u = 0; S.race && u < nw; u++) if (mine_unit(&W[u]) && (c ? S.n[u] + S.fell[k][u] : S.n[u]) > 0) printf("fighter|%s|%s|%s|%d|%d|%s|%d|%s\n", W[i].a, W[u].b, W[u].c, S.n[u] + (c ? S.fell[k][u] : 0), S.n[u], W[u].d, atoi(rank_of(&W[u])->c), uniform_of(&W[u])->d); }
    for (int i = 0; i < nw; i++) if (is(&W[i], "SITE")) for (int k = 0; k < KINDS; k++) if (S.folk[i][k]) printf("folk|%s|%s|%d|%s\n", W[i].a, W[i].b, S.folk[i][k], k == HIRED ? "hired" : k == BOUND ? "bound" : "freed");
    for (int i = 0; S.race && i < nw; i++) if (standing(&W[i])) printf("unit|%s|%s|%d|%s|%s\n", W[i].b, W[i].c, S.n[i], W[i].d, uniform_of(&W[i])->d);
}
#include "factions.h"
static void offer(const char *cmd, const char *arg, const char *label);
static void captive_choices(void);
static void will_choices(void);
#include "deals.h"
#include "trade.h"
#include "afield.h"
#include "school.h"
#include "captives.h"
static int holds(const char *k, const char *how, int n);
#include "arc.h"
static int fact(const char *k, int *out);
static int holds(const char *k, const char *how, int n);
/* one accepted command. say=0 while replaying. */
/* one clash of blows: what your army strikes, and what an enemy of this size and formation strikes back */
static void blows(int enemy, const char *form, int *mine_out, int *his_out) {
        int rank_file = 0, others = 0, guard = ability("guard"), his = enemy * rule("foe_strike_pct") / 100;
        for (int i = 0; i < nw; i++) if (standing(&W[i])) {
            int power = S.n[i] * atoi(W[i].e) * atoi(kit_row(S.kit[i])->d) / 100 + companions(&W[i], 0); power = power * (100 + strike_bonus(i)) / 100; guard += companions(&W[i], 1);
            if (atoi(rank_of(&W[i])->c) == 1) rank_file += power; else others += power; }
        int mine = (rank_file * (100 + ability("lead")) / 100 + others) / 100;
        if (beats(S.form, form)) mine = mine * (rule("advantage_pct") + ability("banner")) / 100;
        mine = mine * (100 + ally_bonus()) / 100;
        if (beats(form, S.form)) his = his * rule("advantage_pct") / 100;
        if (S.no_quarter) his = his * (100 + rule("no_quarter_pct")) / 100;
        Row *ph = phase_now(); mine = mine * atoi(ph->b) / 100; his = his * atoi(ph->c) / 100;
        if (S.unfed) mine = mine * rule("hungry_strike_pct") / 100;
        guard += guards_of_others() + trust("guard");
        if (guard > 90) guard = 90;
        his = his * (100 - guard) / 100;
        if (mine < 1) mine = 1;
        if (his < 1) his = 1;
    *mine_out = mine; *his_out = his;
}
static int act(const char *cmd, const char *arg, int say) {
    if (!strcmp(cmd, "race")) {
        Row *r = find("RACE", arg);
        if (S.race) { if (say) puts("REFUSED your race is already chosen"); return 3; }
        if (!r) { if (say) { puts(*arg ? "REFUSED no such race" : "REFUSED choose one: race <name>"); races(); } return 3; }
        S.race = r; for (int i = 0; i < nw; i++) if (mine_unit(&W[i])) { Row *b = find("BEGIN", W[i].b); S.n[i] = atoi(b ? b->b : W[i].g); } count();
        if (say) status();
        return 0;
    }
    if (!S.race) { if (say) { puts("REFUSED choose a race first: race <id>"); races(); } return 3; }
    if (!strcmp(cmd, "rise")) return rise(say);
    if (S.troops + coming() + away() <= 0) { if (say) puts(shared_world ? "REFUSED your army is gone: the game is over. Type rise to begin again." : "REFUSED your army is gone: the game is over. Type restart to begin again."); return 3; }
    if (!strcmp(cmd, "go")) {
        for (int i = 0; i < nw; i++) if (!strcmp(W[i].k, "EXIT") && !strcmp(W[i].a, W[S.room].a) && !strcmp(W[i].b, arg)) {
            if (foe_here() && (int)(find("ROOM", W[i].c) - W) != S.came && !boon("pass")) { if (say) printf("REFUSED %s bars the way\n", foe_here()->b); return 3; }
            S.came = S.room; S.room = (int)(find("ROOM", W[i].c) - W); pass(cmd, say); if (say) { look(); clock_line(); } return 0;
        }
        if (say) puts("REFUSED no way there");
        return 3;
    }
    if (!strcmp(cmd, "recruit")) {
        Row *u = NULL;
        if (*arg) u = unit(arg);
        else for (int i = 0; i < nw && !u; i++) if (is(&W[i], "UNIT") && !strcmp(W[i].a, S.race->a) && atoi(rank_of(&W[i])->c) == 1 && S.n[i] + S.pend[i] < atoi(W[i].j)) u = &W[i];
        if (!u) { if (say) puts(*arg ? "REFUSED no such unit in your army" : "REFUSED your rank and file is at its limit: no more can be mustered (type muster to see each limit)"); return 3; }
        { Row *h = find("HIRE", u->a); if (h && !strcmp(h->c, "enlist")) return no(say, "that levy is raised by enlisting the freed"); }
        { Row *h = find("HIRE", u->a); if (h && !strcmp(h->c, "convert")) return no(say, "they join only by being converted"); }
        if (atoi(rank_of(u)->c) > 1 && locked("officers", say)) return 3;
        if (strcmp(rank_of(u)->d, "yes")) { if (say) printf("REFUSED %s commands the army and is not mustered\n", u->c); return 3; }
        int at = (int)(u - W);
        if (strcmp(W[S.room].d, "yes")) { if (say) { printf("REFUSED no muster here: recruiting is done in"); for (int i = 0; i < nw; i++) if (is(&W[i], "ROOM") && !strcmp(W[i].d, "yes")) printf(" %s", W[i].b); puts(""); } return 3; }
        if (S.n[at] + S.pend[at] >= atoi(u->j)) { if (say) printf("REFUSED %s is at its limit (most %s%s)\n", u->c, u->j, atoi(u->j) == 1 ? ": one named person" : ""); return 3; }
        if (errand_of(at) >= 0) return no(say, "that officer is away on an errand");
        int got = atoi(u->h), room = atoi(u->j) - S.n[at] - S.pend[at], join = atoi(contract_of(u)->g); if (got > room) got = room;
        { int space = command_cap() - S.troops - coming() - away(); if (space <= 0) { if (say) printf("REFUSED the King can command %d soldiers at level %d: win battles to lead more\n", command_cap(), king_level()); return 3; } if (got > space) got = space; }
        int cost = atoi(u->i); for (int t = 1; t <= S.kit[at]; t++) cost += kit_price(u, t, got);   /* new heads are dressed like the rest */
        if (S.gold < cost) { if (say) puts("REFUSED not enough gold"); return 3; }
        S.gold -= cost; if (join) { S.pend[at] += got; S.wait[at] = join; } else S.n[at] += got;
        count(); if (say) status(); return 0;
    }
    if (!strcmp(cmd, "equip")) {
        Row *u = unit(arg); if (!u || S.n[u - W] + S.pend[u - W] <= 0) { if (say) puts("REFUSED you have no such unit to dress"); return 3; }
        int at = (int)(u - W), next = S.kit[at] + 1;
        if (strcmp(W[S.room].d, "yes")) { if (say) puts("REFUSED no armoury here"); return 3; }
        if (!kit_row(next)) { if (say) printf("REFUSED %s already wears the best\n", u->c); return 3; }
        if (locked(next == 1 ? "kit1" : "kit2", say)) return 3;
        int cost = kit_price(u, next, S.n[at] + S.pend[at]); if (S.gold < cost) { if (say) puts("REFUSED not enough gold"); return 3; }
        S.gold -= cost; S.kit[at] = next; if (say) { printf("EQUIPPED %s: %s, %d gold\n", u->c, kit_worn(u), cost); status(); } return 0; }
    if (!strcmp(cmd, "form")) {
        if (!find("FORM", arg)) { if (say) { printf("REFUSED %s: name a formation:", *arg ? "unknown formation" : "no formation named"); for (int i = 0; i < nw; i++) if (is(&W[i], "FORM")) printf(" %s (beats %s)", W[i].a, W[i].b); printf(". The one that beats theirs strikes %d%% as hard.\n", rule("advantage_pct")); } return 3; }
        snprintf(S.form, sizeof S.form, "%s", arg); if (say) status(); return 0;
    }
    if (!strcmp(cmd, "open")) { Row *c = find("CHEST", W[S.room].a); if (strcmp(arg, "chest") || !c) return no(say, "there is nothing here to open");
        if (foe_here()) { if (say) printf("REFUSED %s guards it\n", foe_here()->b); return 3; }
        if (S.opened[c - W]) return no(say, "the chest is already empty");
        S.opened[c - W] = 1; if (levels_on()) S.king_xp += rule("xp_chest"); S.gold += atoi(c->b); S.food += atoi(c->c); if (say) printf("CHEST %s Gold +%d, rations +%d.\n", c->d, atoi(c->b), atoi(c->c)); return 0; }
    if (!strcmp(cmd, "provision")) {
        if (strcmp(W[S.room].d, "yes")) { if (say) puts("REFUSED no stores here"); return 3; }
        if (S.gold < rule("food_price")) { if (say) puts("REFUSED not enough gold"); return 3; }
        S.gold -= rule("food_price") * (100 - boon("food")) / 100; S.food += rule("food_lot") * (100 + job_power("supply")) / 100; pass(cmd, say); if (say) status(); return 0; }
    if (!strcmp(cmd, "rest")) { pass(cmd, say); if (say) status(); return 0; }
    if (!strcmp(cmd, "clash")) {
        Row *f = foe_here(); if (!f) { if (say) puts("REFUSED nothing to fight"); return 3; }
        if (S.troops <= 0) { if (say) puts("REFUSED no soldiers have arrived"); return 3; }
        int at = (int)(f - W), mine, his; blows(S.foe[at], f->d, &mine, &his);
        S.foe_fell[foe_no(f)] += S.foe[at] > mine ? mine : S.foe[at];
        { int felled = S.foe[at] > mine ? mine : S.foe[at], gain = felled * (levels_on() ? rule("xp_per_foe") : 0); if (S.foe[at] <= mine) gain += levels_on() ? rule("xp_victory") : 0; S.king_xp += gain; for (int i = 0; i < nw; i++) if (standing(&W[i])) S.xp[i] += gain; }
        S.foe[at] = S.foe[at] > mine ? S.foe[at] - mine : 0;
        int k = foe_no(f), had[MAXR]; memcpy(had, S.n, sizeof had); S.clashes[k]++; snprintf(S.fform[k], sizeof S.fform[k], "%s", S.form);
        int before = S.troops; hit(his, say); count();
        for (int i = 0; i < nw; i++) if (mine_unit(&W[i]) && had[i] > S.n[i]) S.fell[k][i] += had[i] - S.n[i];
        if (S.foe[at] == 0 && S.troops > 0) S.gold += atoi(f->e);
        if (!S.foe[at]) { S.beaten[foe_no(f)] = 1; arc_victory(); }
        if (!S.foe[at]) S.down_at[foe_no(f)] = S.t / watches() + 1;
        if (say && beats(S.form, f->d)) printf("EDGE your %s beats their %s: you strike harder\n", S.form, f->d);
        if (say && beats(f->d, S.form)) printf("DANGER their %s beats your %s: they strike harder (try form)\n", f->d, S.form);
        if (say) { printf("CLASH you strike %d, you lose %d. Yours %d, theirs %d\n", mine, before - S.troops, S.troops, S.foe[at]);
            if (!S.troops) puts(shared_world ? "DEFEAT your army is gone. The game is over: type rise to begin again (the old story is kept)." : "DEFEAT your army is gone. The game is over: type restart to begin again (the old story is kept)."); else if (!S.foe[at]) printf("VICTORY %s is routed\n", f->b); }
        pass(cmd, say);
        if (!S.foe[at] && S.troops > 0) capture(f, say);
        return 0;
    }
    if (!strcmp(cmd, "when")) { char f[64] = "", how[8] = "", c[64] = ""; int n = 0, used = 0; if (sscanf(arg, "%63s %7s %d %63s %n", f, how, &n, c, &used) < 4) return no(say, "when <fact> lt|gt|eq <number> <command>");
        int v; if (!fact(f, &v) || (strcmp(how, "lt") && strcmp(how, "gt") && strcmp(how, "eq"))) return no(say, "I cannot weigh that: use lt, gt or eq and a fact I know");
        if (!holds(f, how, n)) return 9;
        return act(c, used ? arg + used : "", say); }
    if (!strcmp(cmd, "as")) { char post[64] = "", w[64] = ""; int used = 0; sscanf(arg, "%63s %n", post, &used); const char *rest = arg + used; Row *p = find("POST", post); if (!p) return no(say, "no such post");
        int k = post_no(p), at = S.officer[k] - 1; if (at < 0) return no(say, "nobody holds that post"); if (S.n[at] <= 0) return no(say, "that officer is not with you");
        used = 0; if (sscanf(rest, "%63s %n", w, &used) == 1 && !strcmp(w, W[at].b)) rest += used;
        char c[64] = ""; used = 0; if (sscanf(rest, "%63s %n", c, &used) < 1) return no(say, "do what?"); rest += used;
        /* a condition is weighed first; only an act counts against the officer */
        if (!strcmp(c, "when")) { char f[64] = "", how[8] = "", c2[64] = ""; int n = 0, u2 = 0, v; if (sscanf(rest, "%63s %7s %d %63s %n", f, how, &n, c2, &u2) < 4 || !fact(f, &v) || (strcmp(how, "lt") && strcmp(how, "gt") && strcmp(how, "eq"))) return no(say, "I cannot weigh that");
            if (!holds(f, how, n)) return 9;
            snprintf(c, sizeof c, "%s", c2); rest += u2; }
        int p_at = (int)(p - W); if (!strcmp(c, "as") || !strcmp(c, "when") || !may(p_at, c)) return no(say, "that is not for this post to do");
        Row *o = find("OFFICE", W[at].d); if (!o || S.acts[k] >= atoi(o->c)) return no(say, "that officer has done all an officer may in a day");
        static __typeof__(S) keep; keep = S; int gold = S.gold, rc = act(c, rest, 0); int cost = gold - S.gold; S = keep;
        if (!rc && cost > 0 && S.spent[k] + cost > S.budget[k]) return no(say, "that is beyond the budget the King set");
        if (say) printf("%s %s: ", p->b, W[at].c);
        rc = act(c, rest, say);
        if (!rc) { S.acts[k]++; if (cost > 0) S.spent[k] += cost; }
        return rc; }
    { int rc = arc_act(cmd, arg, say); if (rc >= 0) return rc; }
    { int rc = deal_act(cmd, arg, say); if (rc >= 0) return rc; }
    { int rc = trade_act(cmd, arg, say); if (rc >= 0) return rc; }
    { int rc = captive_act(cmd, arg, say); if (rc >= 0) return rc; }
    { int rc = will_act(cmd, arg, say); if (rc >= 0) return rc; }
    { int rc = afield_act(cmd, arg, say); if (rc >= 0) return rc; }
    { int rc = school_act(cmd, arg, say); if (rc >= 0) return rc; }
    { int rc = kingdom_act(cmd, arg, say); if (rc >= 0) return rc; }
    { int rc = faction_act(cmd, arg, say); if (rc >= 0) return rc; }
    if (say) puts("REFUSED unknown command");
    return 3;
}
static void split_line(char *ln, char **cmd, char **arg) { ln[strcspn(ln, "\r\n")] = 0; while (*ln == ' ') ln++; size_t n = strlen(ln); while (n && ln[n-1] == ' ') ln[--n] = 0;
    *cmd = ln; char *sp = strchr(ln, ' '); if (sp) { *sp++ = 0; while (*sp == ' ') sp++; *arg = sp; } else *arg = ln + strlen(ln); }
/* CHOICES: every command that the rules would accept now is found by trying it on a copy of the state; nobody has to remember one. */
typedef struct { char cmd[64], label[200]; } Choice;
static Choice CH[96]; static int nch;
static void offer(const char *cmd, const char *arg, const char *label) {
    static __typeof__(S) keep, others[MAXP]; static __typeof__(G) shared; keep = S; shared = G; memcpy(others, PS, sizeof PS); int was = cur; int rc = act(cmd, arg, 0); cur = was; S = keep; G = shared; memcpy(PS, others, sizeof PS);
    if (rc || nch >= 96) return;
    snprintf(CH[nch].cmd, sizeof CH[nch].cmd, "%s%s%s", cmd, *arg ? " " : "", arg); snprintf(CH[nch].label, sizeof CH[nch].label, "%.199s", label); nch++;
}
static void choices(void) {
    char t[520]; nch = 0;
    if (!S.race) { for (int i = 0; i < nw; i++) if (is(&W[i], "RACE")) { snprintf(t, sizeof t, "Lead %s: %s", W[i].b, W[i].c); offer("race", W[i].a, t); } return; }
    offer("clash", "", "Fight the foe here");
    offer("open", "chest", "Open the chest");
    deal_choices();
    captive_choices();
    will_choices();
    arc_choices();
    afield_choices();
    school_choices();
    for (int i = 0; i < nw; i++) if (is(&W[i], "DEED")) { snprintf(t, sizeof t, "Claim the deed: %.80s", W[i].c); offer("deed", W[i].a, t); }
    if (!strcmp(W[S.room].a, "lamphall")) for (int i = 0; i < nw; i++) if (is(&W[i], "FACTION")) for (int j = 0; j < nw; j++) if (is(&W[j], "TERM") && strcmp(W[j].a, "war") && strcmp(W[j].a, "demand")) { char x[80]; snprintf(x, sizeof x, "%.30s %.30s", W[i].a, W[j].a); snprintf(t, sizeof t, "Offer %.40s: %.60s", W[i].b, W[j].e); offer("offer", x, t); }
    for (int i = 0; i < nw; i++) if (is(&W[i], "EXIT") && !strcmp(W[i].a, W[S.room].a)) { Row *to = find("ROOM", W[i].c); snprintf(t, sizeof t, "March %s to %s", W[i].b, to ? to->b : W[i].c); offer("go", W[i].b, t); }
    for (int i = 0; i < nw; i++) if (mine_unit(&W[i])) { snprintf(t, sizeof t, "Muster %s (%s, %s gold for %s)", W[i].c, rank_of(&W[i])->b, W[i].i, W[i].h); offer("recruit", W[i].b, t); }
    for (int i = 0; i < nw; i++) if (standing(&W[i])) { snprintf(t, sizeof t, "Better kit for %s", W[i].c); offer("equip", W[i].b, t); }
    for (int i = 0; i < nw; i++) if (is(&W[i], "FORM") && strcmp(W[i].a, S.form)) { snprintf(t, sizeof t, "Form %s (beats %s)", W[i].a, W[i].b); offer("form", W[i].a, t); }
    snprintf(t, sizeof t, "Buy %d rations for %d gold", rule("food_lot"), rule("food_price")); offer("provision", "", t);
    offer("rest", "", "Rest one watch");
    const char *room = W[S.room].a;
    if (S.petition && !strcmp(room, "lamphall")) { snprintf(t, sizeof t, "Say yes to %.80s", W[S.petition - 1].b); offer("answer", "yes", t); snprintf(t, sizeof t, "Say no to %.80s", W[S.petition - 1].b); offer("answer", "no", t); }
    for (int i = 0; i < nw; i++) if (is(&W[i], "SITE")) { char a[80]; snprintf(a, sizeof a, "%.60s 2", W[i].a);
        if (strcmp(W[i].b, room)) continue;
        snprintf(t, sizeof t, "Hire 2 paid workers for the %.40s (%d gold)", W[i].a, 2 * rule("hire_price")); offer("hire", a, t);
        snprintf(t, sizeof t, "Buy 2 bound workers for the %.40s (%d gold, unrest grows)", W[i].a, 2 * rule("bound_price")); offer("buyfolk", a, t);
        snprintf(t, sizeof t, "Free 2 bound at the %.40s (unrest falls)", W[i].a); offer("free", a, t); }
    for (int i = 0; i < nw; i++) if (is(&W[i], "GOOD") && !strcmp(room, "lamphall") && strcmp(W[i].a, "grain")) { snprintf(t, sizeof t, "Sell %s %.20s for %.10s gold", W[i].e, W[i].a, W[i].d); offer("sell", W[i].a, t); }
    if (!strcmp(room, "lamphall")) offer("enlist", "1", "Enlist one of the freed");
    for (int i = 0; i < nw; i++) if (is(&W[i], "POST") && !strcmp(room, "lamphall")) { Row *p = &W[i];
        for (int u = 0; u < nw; u++) if (standing(&W[u])) { char a[80]; snprintf(a, sizeof a, "%.20s %.40s", p->a, W[u].b); snprintf(t, sizeof t, "Appoint %.60s as %.60s", W[u].c, p->b); int n = nch; offer("appoint", a, t); if (nch > n) break; }
        snprintf(t, sizeof t, "Dismiss the %.60s", p->b); offer("dismiss", p->a, t); }
}
static int appointed(void) { int n = 0; for (int i = 0; i < 8; i++) n += S.officer[i] != 0; return n; }
/* the facts a hint or a standing order may ask about */
static int fact(const char *k, int *out) {
    int due = 0, officers = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "CONTRACT") && S.race) due += wages(&W[i]);
    for (int i = 0; S.race && i < nw; i++) if (standing(&W[i]) && atoi(rank_of(&W[i])->c) > 1) officers += S.n[i];
    Row *f = S.race ? foe_here() : NULL; int eaten = S.race ? daily_food() : 0, foes = 0; for (int i = 0; i < nw; i++) if (is(&W[i], "FOE")) foes += S.foe[i] > 0;
    if (!strcmp(k, "gold")) *out = S.gold; else if (!strcmp(k, "food")) *out = S.food; else if (!strcmp(k, "troops")) *out = S.troops;
    else if (!strcmp(k, "food_days")) *out = eaten ? S.food / eaten : 999; else if (!strcmp(k, "day")) *out = S.t / watches() + 1;
    else if (!strcmp(k, "pay_short")) *out = due - S.gold; else if (!strcmp(k, "officers")) *out = officers; else if (!strcmp(k, "coming")) *out = S.race ? coming() : 0;
    else if (!strcmp(k, "foe_here")) *out = f != NULL; else if (!strcmp(k, "night_foe")) *out = f && !strcmp(phase_now()->a, "night");
    else if (!strcmp(k, "grain")) *out = S.food; else if (!strcmp(k, "unrest")) *out = S.unrest; else if (!strcmp(k, "bound")) *out = folk_total(BOUND); else if (!strcmp(k, "freed")) *out = folk_total(FREED);
    else if (!strcmp(k, "workers")) *out = S.race ? folk_total(HIRED) + folk_total(BOUND) + folk_total(FREED) : 0; else if (good_index(k) >= 0) *out = have_good(good_index(k));
    else if (!strcmp(k, "officers_idle")) *out = officers - appointed();
    else if (!strcmp(k, "books_unread")) *out = S.race && school_on() && !(skilled_all() + in_class());
    else if (!strcmp(k, "bad_form")) *out = f && !beats(S.form, f->d); else if (!strcmp(k, "routed")) *out = !foes;
    else return arc_fact(k, out);
    return 1;
}
static int holds(const char *k, const char *how, int n) { int v; if (!fact(k, &v)) { fprintf(stderr, "unknown fact %s\n", k); exit(2); }
    if (!strcmp(how, "lt")) return v < n;
    if (!strcmp(how, "gt")) return v > n;
    if (!strcmp(how, "eq")) return v == n;
    fprintf(stderr, "compare with lt, gt or eq, not %s\n", how); exit(2); }
static void hints(void) { if (!S.race) { puts("HINT Choose a people first; each has its own soldiers."); return; }
    int shown = 0; for (int i = 0; i < nw && shown < 2; i++) if (is(&W[i], "HINT") && holds(W[i].a, W[i].b, atoi(W[i].c))) { printf("HINT %s\n", W[i].d); shown++; }
    arc_next(); }
static const char *say_of(const char *k) { Row *r = find("SAY", k); return r ? r->b : ""; }
static void petition_show(void);
static void ask(void) { const Row *who = NULL; for (int i = 0; S.race && i < nw; i++) if (standing(&W[i]) && atoi(rank_of(&W[i])->c) > 1 && (!who || atoi(rank_of(&W[i])->c) > atoi(rank_of(who)->c))) who = &W[i];
    printf("%s: \"%s\"\n", who ? who->c : "A page of the hall", say_of("ask")); }
static void menu(void) { choices(); if (S.petition) petition_show(); ask(); for (int i = 0; i < nch; i++) printf("  %d) %s\n", i + 1, CH[i].label); hints(); }
static void help(void) { puts(say_of("help")); for (int i = 0; i < nw; i++) if (is(&W[i], "HELP") && !(shared_world ? !strcmp(W[i].a, "restart") : !strcmp(W[i].a, "rise"))) printf("  %-18s %s\n", W[i].b, W[i].c); }
/* one letter wrong, missing, extra or swapped counts as one */
static int dist(const char *a, const char *b) { static int d[34][34]; int n = (int)strlen(a), m = (int)strlen(b); if (n > 32 || m > 32) return 99;
    for (int i = 0; i <= n; i++) d[i][0] = i;
    for (int j = 0; j <= m; j++) d[0][j] = j;
    for (int i = 1; i <= n; i++) for (int j = 1; j <= m; j++) { int v = d[i-1][j-1] + (a[i-1] != b[j-1]); if (d[i-1][j] + 1 < v) v = d[i-1][j] + 1; if (d[i][j-1] + 1 < v) v = d[i][j-1] + 1;
        if (i > 1 && j > 1 && a[i-1] == b[j-2] && a[i-2] == b[j-1] && d[i-2][j-2] + 1 < v) v = d[i-2][j-2] + 1;
        d[i][j] = v; }
    return d[n][m]; }
static void unknown(const char *cmd) { const Row *best = NULL; int bd = 3; for (int i = 0; i < nw; i++) if (is(&W[i], "HELP") && dist(cmd, W[i].a) < bd) { bd = dist(cmd, W[i].a); best = &W[i]; }
    printf("I do not know '%s'.", cmd); if (best) printf(" Did you mean '%s'?", best->a); puts(" Type 'menu' for numbered choices or 'help' for the words."); }
static int known(const char *cmd) { return find("HELP", cmd) != NULL; }
static void show_map(const char *self, const char *world, const char *ledger) {
    char op[2048], mp[2048], cmd[64]; snprintf(op, sizeof op, "%s", self); char *s = strrchr(op, '/'); snprintf(s ? s + 1 : op, 64, "%s", strstr(self, ".+x") ? "avantasy_map_op.+x" : "map.bin");
    snprintf(mp, sizeof mp, "%s", world); s = strrchr(mp, '/'); snprintf(s ? s + 1 : mp, 64, "map.pdl"); snprintf(cmd, sizeof cmd, "ascii");
    fflush(stdout); pid_t p = fork(); if (!p) { execl(op, op, world, mp, ledger, cmd, (char *)NULL); _exit(127); }
    int st = 0; if (p > 0) waitpid(p, &st, 0); if (p < 0 || !WIFEXITED(st) || WEXITSTATUS(st)) puts("(no map)");
}
static void start(void);
/* A ledger whose rows start with "@name " is a shared world. There a row the rules refuse is counted and left out, so no player can wreck the world for the others. */
static int load_ledger(const char *path) { memset(&G, 0, sizeof G); G.players = 0; cur = 0; FILE *l = fopen(path, "r"); char ln[200], *c, *a; int c1 = 0;
    if (l) { while ((c1 = fgetc(l)) == '#' || c1 == '\n') if (c1 == '#') { if (!fgets(ln, sizeof ln, l)) break; } if (c1 != EOF) ungetc(c1, l); }
    const char *me = getenv("AVANTASY_PLAYER"); shared_world = c1 == '@' || (me && *me);
    if (!shared_world) { G.players = 1; strcpy(G.name[0], "king"); start(); } else start();
    if (l) { while (fgets(ln, sizeof ln, l)) { char raw[200]; snprintf(raw, sizeof raw, "%s", ln); split_line(ln, &c, &a); if (!*c || *c == '#') continue;
            if (shared_world) { if (*c != '@' || join(c + 1) < 0) { G.ignored++; continue; } switch_to(join(c + 1)); char *cmd; split_line(a, &cmd, &a); c = cmd;
                static __typeof__(S) keep, others[MAXP]; static __typeof__(G) both; keep = S; both = G; memcpy(others, PS, sizeof PS); int was = cur;
                if (act(c, a, 0)) { S = keep; G = both; cur = was; memcpy(PS, others, sizeof PS); G.ignored++; } else share_world(); }
            else if (act(c, a, 0)) { printf("LEDGER REFUSED at: %s", raw); fclose(l); return 4; } } fclose(l); }
    if (shared_world && me && *me) { int j = join(me); if (j < 0) { fprintf(stderr, "bad player name, or the world is full (%d players)\n", MAXP); return 2; } switch_to(j); }
    return 0; }
/* SCRIPTS. A script is a PAL file run by the house prisc VM; each line `exec king <command...>` is one typed command under the same rules.
 * `run <script>` puts a `king` link beside the script, runs prisc and prints one row per line that ran: OK|line|command, SKIP|line|command (a `when` that was not so),
 * REFUSED|line|command|why. The first refusal stops the script: nothing after it is done. */
static void beside(char *out, size_t cap, const char *file, const char *name) { snprintf(out, cap, "%s", file); char *s = strrchr(out, '/'); if (s) s[1] = 0; else *out = 0; snprintf(out + strlen(out), cap - strlen(out), "%s", name); }
static int run_script(const char *self, const char *world, const char *ledger, const char *pal, int say) {
    char me[4096], w[4096], l[4096], link[4300], res[4300], prisc[4200], dir[4200], scr[4096];
    static const char *ENVS[] = { "AVANTASY_WORLD", "AVANTASY_LEDGER", "AVANTASY_RESULT", "AVANTASY_PAL", "AVANTASY_DEPTH" };
    const char *dp = getenv("AVANTASY_DEPTH"); int depth = dp ? atoi(dp) : 0, made = 0; char kept[5][4096];
    if (depth > 1) { puts("REFUSED scripts go no deeper than one inside another"); return 3; }
    for (int i = 0; i < 5; i++) { const char *v = getenv(ENVS[i]); snprintf(kept[i], sizeof kept[i], "%s", v ? v : ""); }
    const char *nd = depth ? "2" : "1";
    FILE *t = fopen(pal, "r"); if (!t) { printf("REFUSED no script %s\n", pal); return 3; } fclose(t);
    if (!(t = fopen(ledger, "ab"))) { perror(ledger); return 2; } fclose(t);
    if (!realpath(self, me) || !realpath(world, w) || !realpath(ledger, l) || !realpath(pal, scr)) { perror("realpath"); return 2; }
    beside(dir, sizeof dir, scr, ""); snprintf(link, sizeof link, "%sking", dir); snprintf(res, sizeof res, "%s.result", scr);
    const char *p = getenv("AVANTASY_PRISC"); if (p && *p) { char rp[4096]; if (!realpath(p, rp)) { perror(p); return 2; } snprintf(prisc, sizeof prisc, "%s", rp); }
    else beside(prisc, sizeof prisc, me, strstr(me, ".+x") ? "prisc.+x" : "prisc.bin");
    if (access(prisc, X_OK)) { printf("REFUSED the script machine (prisc) is not built: %s\n", prisc); return 3; }
    if (access(link, F_OK)) { unlink(link); if (symlink(me, link)) { perror(link); return 2; } made = 1; }
    remove(res); setenv("AVANTASY_DEPTH", nd, 1);
    setenv("AVANTASY_WORLD", w, 1); setenv("AVANTASY_LEDGER", l, 1); setenv("AVANTASY_RESULT", res, 1); setenv("AVANTASY_PAL", scr, 1);
    fflush(stdout); pid_t pid = fork(); if (!pid) { if (chdir(dir)) _exit(127); execl(prisc, prisc, scr, (char *)NULL); _exit(127); }
    int st = 0; if (pid > 0) waitpid(pid, &st, 0);
    if (made) unlink(link);
    for (int i = 0; i < 5; i++) { if (*kept[i]) setenv(ENVS[i], kept[i], 1); else unsetenv(ENVS[i]); }
    int bad = 0; char ln[512]; if ((t = fopen(res, "r"))) { while (fgets(ln, sizeof ln, t)) { if (say) fputs(ln, stdout); if (!strncmp(ln, "REFUSED", 7)) bad = 3; } fclose(t); remove(res); }
    if (pid < 0 || !WIFEXITED(st) || WEXITSTATUS(st) == 127) { puts("REFUSED the script did not run"); return 2; }
    return bad;
}
/* the line of the PAL file that the nth exec stands on */
static int pal_line(const char *pal, int nth) { FILE *f = fopen(pal, "r"); char ln[512]; int line = 0, k = 0; while (f && fgets(ln, sizeof ln, f)) { line++; const char *s = ln; while (*s == ' ' || *s == '\t') s++; if (!strncmp(s, "exec ", 5) && ++k == nth) break; } if (f) fclose(f); return line; }
/* the first time a post is manned, its default standing orders (beside the world file) are copied beside the ledger: the King's own copy to edit */
static void default_orders(const char *world, const char *pal, const char *rel) {
    char from[4200], dir[4200]; if (!access(pal, F_OK)) return; beside(from, sizeof from, world, rel); FILE *in = fopen(from, "r"); if (!in) return;
    beside(dir, sizeof dir, pal, ""); mkdir(dir, 0755); FILE *out = fopen(pal, "w"); int c; if (out) { while ((c = fgetc(in)) != EOF) fputc(c, out); fclose(out); } fclose(in); }
/* standing orders: every post with an officer runs <ledger's folder>/orders/<post>.pal */
static void officers_act(const char *self, const char *world, const char *ledger) {
    for (int i = 0; i < nw; i++) if (is(&W[i], "POST") && S.race && S.officer[post_no(&W[i])]) { char rel[120], pal[1200]; snprintf(rel, sizeof rel, "orders/%.60s.pal", W[i].a); beside(pal, sizeof pal, ledger, rel);
        default_orders(world, pal, rel);
        if (access(pal, R_OK)) continue;
        printf("ORDERS %s (%s):\n", W[i].b, W[S.officer[post_no(&W[i])] - 1].c); run_script(self, world, ledger, pal, 1); load_ledger(ledger); }
}
/* one command from the King: a number picks a choice, words are the command itself; what is accepted is appended to the ledger in words */
static int perform(const char *self, const char *world, const char *ledger, const char *cmd, const char *arg) {
    if (*cmd && strspn(cmd, "0123456789") == strlen(cmd)) { choices(); int k = atoi(cmd); if (k < 1 || k > nch) { printf("There is no choice %s. Choose 1 to %d.\n", cmd, nch); return 3; }
        static char c[64]; snprintf(c, sizeof c, "%s", CH[k-1].cmd); char *sp = strchr(c, ' '); if (sp) *sp++ = 0; printf("> %s%s%s\n", c, sp ? " " : "", sp ? sp : ""); cmd = c; arg = sp ? sp : ""; }
    if (shared_world && (!strcmp(cmd, "restart") || !strcmp(cmd, "run") || !strcmp(cmd, "orders"))) { puts("REFUSED that is not done in a shared world"); return 3; }
    if (S.race && !strcmp(cmd, "who")) { who_show(); return 0; }
    if (S.race && !strcmp(cmd, "titles")) { titles_show(); return 0; }
    if (S.race && !strcmp(cmd, "captives")) { captives_show(); return 0; }
    if (S.race && !strcmp(cmd, "offers")) { offers_show(); return 0; }
    if (!strcmp(cmd, "restart")) { char old[4200]; if (access(ledger, F_OK)) { puts("There is no story to set aside yet."); return 3; }
        if (S.race && S.troops + coming() + away() > 0 && strcmp(arg, "yes")) { puts("REFUSED your army still stands: type restart yes to set this story aside"); return 3; }
        int n = 1; do snprintf(old, sizeof old, "%s.%d", ledger, n++); while (!access(old, F_OK)); if (rename(ledger, old)) { perror(old); return 2; }
        start(); printf("RESTARTED. Your old story is kept in %s\n", old); return 0; }
    if (!strcmp(cmd, "races")) { races(); return 0; }
    if (!strcmp(cmd, "dump")) { dump(); return 0; }
    if (!strcmp(cmd, "help")) { help(); return 0; }
    if (!strcmp(cmd, "menu")) { menu(); return 0; }
    if (!strcmp(cmd, "hint")) { hints(); return 0; }
    if (!strcmp(cmd, "map")) { show_map(self, world, ledger); return 0; }
    if (S.race && !strcmp(cmd, "view")) { view(); return 0; }
    if (S.race && arc_show(cmd)) return 0;
    if (S.race && !strcmp(cmd, "lands")) { lands_show(); return 0; }
    if (S.race && !strcmp(cmd, "school")) { school_show(); return 0; }
    if (S.race && !strcmp(cmd, "books")) { books_show(); return 0; }
    if (!strcmp(cmd, "run")) { int r = run_script(self, world, ledger, arg, 1); load_ledger(ledger); return r; }
    if (S.race && !strcmp(cmd, "jobs")) { deals_show(); return 0; }
    if (S.race && !strcmp(cmd, "factions")) { factions_show(); return 0; }
    if (S.race && !strcmp(cmd, "realm")) { realm(); return 0; }
    if (S.race && !strcmp(cmd, "petition")) { petition_show(); return 0; }
    if (S.race && !strcmp(cmd, "orders")) { officers_act(self, world, ledger); return 0; }
    for (const char *p = arg; *p; p++) if ((unsigned char)*p < 32) { puts("REFUSED a command is one line: no line breaks or control characters"); return 3; }
    if (!known(cmd)) { unknown(cmd); return 3; }
    if (S.race && !strcmp(cmd, "parade")) { parade(!strcmp(arg, "ansi")); return 0; }
    if (S.race && !strcmp(cmd, "muster")) { muster(); return 0; }
    if (S.race && !strcmp(cmd, "look")) { look(); return 0; }
    if (S.race && !strcmp(cmd, "status")) { status(); return 0; }
    static char named[200]; if (S.race && !strcmp(cmd, "as")) { char post[64] = "", w[64] = ""; int used = 0; sscanf(arg, "%63s %n", post, &used); Row *p = find("POST", post); int at = p ? S.officer[post_no(p)] - 1 : -1;
        if (at >= 0 && (sscanf(arg + used, "%63s", w) != 1 || strcmp(w, W[at].b))) { snprintf(named, sizeof named, "%s %s %s", post, W[at].b, arg + used); arg = named; } }
    int was = S.race ? king_level() : 1; int rc = act(cmd, arg, 1);
    if (!rc && S.race && king_level() > was) printf("LEVEL UP the King is now level %d. He commands %d soldiers.\n", king_level(), command_cap());
    if (rc == 9) { puts("SKIP the condition is not so"); return 9; }
    if (!rc) { FILE *l = fopen(ledger, "ab+"); if (!l) { perror(ledger); return 2; }
        if (!fseek(l, -1, SEEK_END) && fgetc(l) != '\n') { fseek(l, 0, SEEK_END); fputc('\n', l); }   /* a row without a newline must not swallow this one */
        fseek(l, 0, SEEK_END); if (shared_world) fprintf(l, "@%s ", G.name[cur]); fprintf(l, "%s%s%s\n", cmd, *arg ? " " : "", arg); if (fclose(l)) return 2; }
    return rc;
}
/* play: the room as a map, the officer's question, numbered choices and hints; read a line; repeat */
static int play(const char *self, const char *world, const char *ledger, const char *input) {
    FILE *in = input ? fopen(input, "r") : stdin; if (!in) { perror(input); return 2; }
    help(); char ln[160], *cmd, *arg; int show = 1;
    for (;;) { if (show) { puts(""); if (S.race) { show_map(self, world, ledger); clock_line(); printf("GOLD %d  FOOD %d  SOLDIERS %d\n", S.gold, S.food, S.troops); } menu(); }
        printf("> "); fflush(stdout); if (!fgets(ln, sizeof ln, in)) break; if (input) fputs(ln, stdout); split_line(ln, &cmd, &arg);
        show = *cmd && strcmp(cmd, "help") && strcmp(cmd, "muster"); if (!strcmp(cmd, "quit")) break;
        if (*cmd) { int day = S.race ? S.t / watches() : 0; perform(self, world, ledger, cmd, arg); if (S.race && S.t / watches() > day && appointed()) officers_act(self, world, ledger); } }
    puts("\nYour kingdom is kept in the ledger."); return 0;
}
/* the state before the first ledger row */
static void start(void) {
    memset(&S, 0, sizeof S);
    S.room = -1; for (int i = 0; i < nw; i++) { if (S.room < 0 && !strcmp(W[i].k, "ROOM")) S.room = i; if (!strcmp(W[i].k, "FOE")) S.foe[i] = atoi(W[i].c); }
    if (S.room < 0 || !find("FORM", "wall") || !watches()) { fprintf(stderr, "bad world data\n"); exit(2); }
    S.gold = rule("start_gold"); S.food = rule("start_food"); strcpy(S.form, "loose");
    S.came = S.room;
    for (int i = 0, k = 0; i < nw; i++) if (is(&W[i], "FACTION") && k < 8) S.stand[k++] = atoi(W[i].c);
}
/* `king <command...>` inside a script: the world and ledger come from the runner; after a refusal nothing more is done */
static int scripted(const char *self, int argc, char **argv) {
    const char *w = getenv("AVANTASY_WORLD"), *l = getenv("AVANTASY_LEDGER"), *res = getenv("AVANTASY_RESULT"), *pal = getenv("AVANTASY_PAL");
    if (!w || !l || !res || !pal) { fprintf(stderr, "king is only for scripts: avantasy_op world.pdl ledger run <script.pal>\n"); return 2; }
    int nth = 1; char ln[512]; FILE *r = fopen(res, "r"); while (r && fgets(ln, sizeof ln, r)) { if (!strncmp(ln, "REFUSED", 7)) { fclose(r); return 0; } if (*ln != ' ') nth++; } if (r) fclose(r);
    load(w); if (load_ledger(l)) return 4;
    char line[200] = ""; for (int i = 1; i < argc; i++) snprintf(line + strlen(line), sizeof line - strlen(line), "%s%s", i > 1 ? " " : "", argv[i]);
    char shown[200]; snprintf(shown, sizeof shown, "%s", line); char *c, *a; split_line(line, &c, &a);
    FILE *out = tmpfile(); if (!out) return 2; fflush(stdout); int old = dup(1); dup2(fileno(out), 1); int rc = perform(self, w, l, c, a); fflush(stdout); dup2(old, 1); close(old);
    char why[300] = ""; rewind(out); while (fgets(ln, sizeof ln, out)) if (!strncmp(ln, "REFUSED ", 8) || !strncmp(ln, "I do not know", 13)) { ln[strcspn(ln, "\n")] = 0; snprintf(why, sizeof why, "%.299s", ln + (*ln == 'R' ? 8 : 0)); break; }
    r = fopen(res, "a"); if (!r) { fclose(out); return 2; }
    rewind(out); while (fgets(ln, sizeof ln, out)) if (!strncmp(ln, "OK|", 3) || !strncmp(ln, "SKIP|", 5) || !strncmp(ln, "REFUSED|", 8) || !strncmp(ln, "ORDERS ", 7)) fprintf(r, "  %s", ln);
    fclose(out);
    if (!rc) fprintf(r, "OK|%d|%s\n", pal_line(pal, nth), shown); else if (rc == 9) fprintf(r, "SKIP|%d|%s\n", pal_line(pal, nth), shown); else fprintf(r, "REFUSED|%d|%s|%s\n", pal_line(pal, nth), shown, why);
    fclose(r); return rc == 9 ? 0 : rc;
}
int main(int argc, char **argv) {
    { const char *s = strrchr(argv[0], '/'); if (!strcmp(s ? s + 1 : argv[0], "king")) return scripted(argv[0], argc, argv); }
    if (argc < 4) { fprintf(stderr, "usage: avantasy_op world.pdl ledger races|race [id]|look|status|go <dir>|muster|recruit [unit]|form <name>|clash|rest|provision|equip <unit>|parade [ansi]\n"); return 2; }
    load(argv[1]);
    int kinds = 0;
    for (int i = 0; i < nw; i++) if (is(&W[i], "UNIT")) { Row *u = &W[i], *r = rank_of(u);
        if (!r || atoi(r->c) < 1 || (!strcmp(r->d, "yes") && (atoi(u->e) <= 0 || atoi(u->f) <= 0 || atoi(u->h) <= 0 || atoi(u->i) <= 0 || atoi(u->j) <= 0))) { fprintf(stderr, "bad UNIT row %s\n", u->b); return 2; } }
    for (int i = 0; i < nw; i++) if (is(&W[i], "RACE")) { kinds++;
        for (int r = 0; r < nw; r++) if (is(&W[r], "RANK") && !strcmp(W[r].g, "yes")) { int have = 0;
            for (int u = 0; u < nw; u++) if (is(&W[u], "UNIT") && !strcmp(W[u].a, W[i].a) && !strcmp(W[u].d, W[r].a)) have = 1;
            if (!have) { fprintf(stderr, "race %s has no %s\n", W[i].a, W[r].a); return 2; } } }
    if (!kinds) { fprintf(stderr, "bad world data: no RACE\n"); return 2; }
    for (int i = 0; i < nw; i++) if (is(&W[i], "UNIT") && (!uniform_of(&W[i]) || !kit_row(0))) { fprintf(stderr, "no uniform for %s %s\n", W[i].a, W[i].d); return 2; }
    { int rc = load_ledger(argv[2]); if (rc) return rc; }
    if (!strcmp(argv[3], "play") && shared_world) { puts("REFUSED play mode is for one story: give one command at a time"); return 3; }
    if (!strcmp(argv[3], "play")) return play(argv[0], argv[1], argv[2], argc > 4 ? argv[4] : NULL);
    char joined[128] = ""; for (int i = 4; i < argc; i++) snprintf(joined + strlen(joined), sizeof joined - strlen(joined), "%s%s", i > 4 ? " " : "", argv[i]);
    const char *cmd = argv[3], *arg = joined;
    char pick[64] = "";
    if ((!strcmp(cmd, "race") || !strcmp(cmd, "equip")) && !*arg) { FILE *p = fopen(*cmd == 'r' ? "race.pick" : "equip.pick", "r");
        if (p) { if (fscanf(p, "%63s", pick) != 1) *pick = 0; fclose(p); } arg = pick; }
    { int rc = perform(argv[0], argv[1], argv[2], cmd, arg); return rc == 9 ? 0 : rc; }
}
