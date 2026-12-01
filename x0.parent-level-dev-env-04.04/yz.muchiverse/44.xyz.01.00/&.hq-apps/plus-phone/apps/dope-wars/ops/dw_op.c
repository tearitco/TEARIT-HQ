/* dw_op.c - Dope Wars rules (2026-12-01): classic mode, and sim mode (realty, rent, brewing). Design: 16.game/DOPE-WARS-PHONE-APP-DESIGN-AND-QUESTIONS-2026-12-01.md
   Usage:
     dw_op show   <rules.pdl>
     dw_op price  <rules.pdl> <city> <good> <day>
     dw_op replay <rules.pdl> <ledger.txt>
     dw_op act    <rules.pdl> <ledger.txt> buy <good> <qty>
                                           sell <good> <qty>
                                           travel <city>
                                           wait
                                           pay <amount>
                                           realty            (sim mode only: buy property in the current city)
                                           brew <good> <good> (sim mode only: a RECIPE row turns two goods into one)

   The ledger is the ONLY state. Cash, debt, day, city, stock and property are derived by replaying its rows
   (no stored state). Events (police) are derived from the seed and the day, not stored.
   `act` replays the ledger, checks the new row with the SAME rule function replay uses, and only
   then appends it. A refused act writes nothing (exit 1). replay refuses a ledger that breaks a rule
   (exit 2), so a hand-edited row is caught.
   Every number is a RULE / CITY / GOOD / RECIPE row in rules.pdl. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAXC 16
#define MAXG 16
#define MAXR 64
#define MAXRC 16
#define LINE 512

typedef struct { char id[32], label[64], focus[32]; long pct; } City;
typedef struct { char id[32], label[64]; long base; } Good;
typedef struct { char name[32], value[128]; } Rule;
typedef struct { int out, a, b; long cost; } Recipe;

static City cities[MAXC]; static int ncities;
static Good goods[MAXG];  static int ngoods;
static Rule rules[MAXR];  static int nrules;
static Recipe recipes[MAXRC]; static int nrecipes;

static long R(const char *name, long dflt) {
    for (int i = 0; i < nrules; i++) if (!strcmp(rules[i].name, name)) return atol(rules[i].value);
    return dflt;
}
static const char *Rs(const char *name, const char *dflt) {
    for (int i = 0; i < nrules; i++) if (!strcmp(rules[i].name, name)) return rules[i].value;
    return dflt;
}
static int sim_mode(void) { return !strcmp(Rs("mode", "classic"), "sim"); }

static void put(char *dst, size_t n, const char *src) {
    size_t i = 0; for (; i + 1 < n && src[i]; i++) dst[i] = src[i]; dst[i] = 0;
}

static void trim(char *s) {
    char *p = s; while (*p == ' ' || *p == '\t') p++;
    memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n && (s[n-1] == ' ' || s[n-1] == '\t' || s[n-1] == '\n' || s[n-1] == '\r')) s[--n] = 0;
}

/* split a pipe row into up to max trimmed fields; returns the field count */
static int split(char *line, char f[][128], int max) {
    int n = 0; char *tok = strtok(line, "|");
    while (tok && n < max) { put(f[n], 128, tok); trim(f[n]); n++; tok = strtok(NULL, "|"); }
    return n;
}

static int load_rules(const char *path) {
    FILE *fp = fopen(path, "r"); if (!fp) { fprintf(stderr, "cannot open rules %s\n", path); return 0; }
    char line[LINE], f[6][128];
    while (fgets(line, sizeof line, fp)) {
        trim(line);
        if (!line[0] || line[0] == '#') continue;
        int n = split(line, f, 6);
        if (n >= 3 && !strcmp(f[0], "RULE") && nrules < MAXR) {
            put(rules[nrules].name, 32, f[1]); put(rules[nrules].value, 128, f[2]); nrules++;
        } else if (n >= 5 && !strcmp(f[0], "CITY") && ncities < MAXC) {
            put(cities[ncities].id, 32, f[1]); put(cities[ncities].label, 64, f[2]);
            put(cities[ncities].focus, 32, f[3]); cities[ncities].pct = atol(f[4]); ncities++;
        } else if (n >= 4 && !strcmp(f[0], "GOOD") && ngoods < MAXG) {
            put(goods[ngoods].id, 32, f[1]); put(goods[ngoods].label, 64, f[2]);
            goods[ngoods].base = atol(f[3]); ngoods++;
        }
    }
    /* second pass for RECIPE rows, which name goods and so need the GOOD table first */
    rewind(fp);
    while (fgets(line, sizeof line, fp)) {
        trim(line);
        if (!line[0] || line[0] == '#') continue;
        int n = split(line, f, 6);
        if (n >= 5 && !strcmp(f[0], "RECIPE") && nrecipes < MAXRC) {
            int o = -1, a = -1, b = -1;
            for (int i = 0; i < ngoods; i++) {
                if (!strcmp(goods[i].id, f[1])) o = i;
                if (!strcmp(goods[i].id, f[2])) a = i;
                if (!strcmp(goods[i].id, f[3])) b = i;
            }
            if (o < 0 || a < 0 || b < 0) { fprintf(stderr, "RECIPE names an unknown good: %s\n", line); continue; }
            recipes[nrecipes].out = o; recipes[nrecipes].a = a; recipes[nrecipes].b = b;
            recipes[nrecipes].cost = atol(f[4]); nrecipes++;
        }
    }
    fclose(fp); return 1;
}

static int city_idx(const char *id) { for (int i = 0; i < ncities; i++) if (!strcmp(cities[i].id, id)) return i; return -1; }
static int good_idx(const char *id) { for (int i = 0; i < ngoods; i++) if (!strcmp(goods[i].id, id)) return i; return -1; }

/* splitmix-style integer hash: the same inputs give the same number on any machine */
static uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL; x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL; return x ^ (x >> 31);
}
static uint64_t hkey(int ci, int gi, long day, long salt) {
    return mix((uint64_t)R("seed", 1) ^ mix((uint64_t)(ci + 1) * 1000003ULL ^ (uint64_t)(gi + 1) * 7919ULL
                                            ^ (uint64_t)(day + 1) * 104729ULL ^ (uint64_t)salt * 15485863ULL));
}

/* price of one unit: base x city economy x a daily swing (100 - swing .. 100 + swing) */
static long price_of(int ci, int gi, long day) {
    long swing = R("price_swing_pct", 30);
    long factor = 100 - swing + (long)(hkey(ci, gi, day, 1) % (uint64_t)(2 * swing + 1));
    long p = goods[gi].base * cities[ci].pct / 100 * factor / 100;
    /* sim mode: a seeded market shock, per city, good and day (a spike or a glut), derived not stored */
    if (sim_mode() && (long)(hkey(ci, gi, day, 3) % 100) < R("shock_odds_pct", 0))
        p = p * (hkey(ci, gi, day, 4) & 1 ? R("shock_up_pct", 150) : R("shock_down_pct", 60)) / 100;
    return p;
}

/* a police check on arrival: derived from the seed, so replay gives the same answer every time */
static int cop_today(int ci, long day) {
    return (long)(hkey(ci, 0, day, 2) % 100) < R("cop_odds_pct", 15);
}

typedef struct {
    long day, cash, debt, stock[MAXG];
    int owned[MAXC];
    int loc; int over;
} State;

static long days_total(void) { return R("days", 30); }

static void new_state(State *s) {
    memset(s, 0, sizeof *s);
    s->day = 1; s->cash = R("start_cash", 1000); s->debt = R("start_debt", 5000); s->loc = 0;
}

/* a new day: debt grows, rent comes in (sim), a police check may take a fine, the game may end */
static void next_day(State *s) {
    s->debt += s->debt * R("debt_interest_pct", 10) / 100;
    for (int i = 0; i < ncities; i++) if (s->owned[i]) s->cash += R("realty_rent", 40);
    if (cop_today(s->loc, s->day + 1)) {
        long fine = s->cash * R("fine_pct_of_cash", 20) / 100;
        s->cash -= fine;
    }
    s->day++;
    if (s->day > days_total()) s->over = 1;
}

static long hotel_here(const State *s, int city) {
    if (sim_mode() && s->owned[city]) return 0;   /* your own property: no hotel */
    return R("hotel", 50);
}

/* ONE rule function, used by replay and by act. Returns 0 if ok, else sets why. */
static int apply(State *s, char f[][128], int n, char *why) {
    if (n < 1) { snprintf(why, 128, "empty row"); return 1; }
    if (s->over) { snprintf(why, 128, "game over"); return 1; }
    if (!strcmp(f[0], "BUY") && n >= 3) {
        int g = good_idx(f[1]); long qty = atol(f[2]);
        if (g < 0 || qty <= 0) { snprintf(why, 128, "bad good or quantity"); return 1; }
        long total = 0; for (int i = 0; i < ngoods; i++) total += s->stock[i];
        if (total + qty > R("max_stock", 100)) { snprintf(why, 128, "over the stock limit"); return 1; }
        long cost = price_of(s->loc, g, s->day) * qty;
        if (cost > s->cash) { snprintf(why, 128, "not enough cash (need %ld)", cost); return 1; }
        s->cash -= cost; s->stock[g] += qty; return 0;
    }
    if (!strcmp(f[0], "SELL") && n >= 3) {
        int g = good_idx(f[1]); long qty = atol(f[2]);
        if (g < 0 || qty <= 0) { snprintf(why, 128, "bad good or quantity"); return 1; }
        if (qty > s->stock[g]) { snprintf(why, 128, "you hold only %ld", s->stock[g]); return 1; }
        s->cash += price_of(s->loc, g, s->day) * qty; s->stock[g] -= qty; return 0;
    }
    if (!strcmp(f[0], "TRAVEL") && n >= 2) {
        int c = city_idx(f[1]);
        if (c < 0 || c == s->loc) { snprintf(why, 128, "not a city you can travel to"); return 1; }
        long cost = R("fare", 200) + hotel_here(s, c);
        if (cost > s->cash) { snprintf(why, 128, "a fare and a hotel cost %ld", cost); return 1; }
        s->cash -= cost; s->loc = c; next_day(s); return 0;
    }
    if (!strcmp(f[0], "WAIT")) {
        long cost = hotel_here(s, s->loc);
        if (cost > s->cash) { snprintf(why, 128, "a hotel night costs %ld", cost); return 1; }
        s->cash -= cost; next_day(s); return 0;
    }
    if (!strcmp(f[0], "PAY") && n >= 2) {
        long amt = atol(f[1]);
        if (amt <= 0 || amt > s->cash || amt > s->debt) { snprintf(why, 128, "pay between 1 and the smaller of cash and debt"); return 1; }
        s->cash -= amt; s->debt -= amt; return 0;
    }
    if (!strcmp(f[0], "REALTY")) {
        if (!sim_mode()) { snprintf(why, 128, "property is sim mode only"); return 1; }
        if (s->owned[s->loc]) { snprintf(why, 128, "you already own property here"); return 1; }
        long cost = R("realty_cost", 2000);
        if (cost > s->cash) { snprintf(why, 128, "property costs %ld", cost); return 1; }
        s->cash -= cost; s->owned[s->loc] = 1; return 0;
    }
    if (!strcmp(f[0], "BREW") && n >= 3) {
        if (!sim_mode()) { snprintf(why, 128, "brewing is sim mode only"); return 1; }
        int a = good_idx(f[1]), b = good_idx(f[2]), r = -1;
        for (int i = 0; i < nrecipes; i++)
            if ((recipes[i].a == a && recipes[i].b == b) || (recipes[i].a == b && recipes[i].b == a)) r = i;
        if (r < 0) { snprintf(why, 128, "no recipe for those two goods"); return 1; }
        if (a == b ? s->stock[a] < 2 : (s->stock[a] < 1 || s->stock[b] < 1)) { snprintf(why, 128, "you do not hold the ingredients"); return 1; }
        if (recipes[r].cost > s->cash) { snprintf(why, 128, "the lab costs %ld", recipes[r].cost); return 1; }
        s->cash -= recipes[r].cost; s->stock[a]--; s->stock[b]--; s->stock[recipes[r].out]++;
        return 0;
    }
    snprintf(why, 128, "unknown row %s", f[0]); return 1;
}

static void print_state(const State *s) {
    printf("day=%ld/%ld city=%s cash=%ld debt=%ld stock=", s->day, days_total(), cities[s->loc].id, s->cash, s->debt);
    int first = 1;
    for (int i = 0; i < ngoods; i++) if (s->stock[i]) { printf("%s%s:%ld", first ? "" : ",", goods[i].id, s->stock[i]); first = 0; }
    if (first) printf("none");
    printf(" property=");
    first = 1;
    for (int i = 0; i < ncities; i++) if (s->owned[i]) { printf("%s%s", first ? "" : ",", cities[i].id); first = 0; }
    if (first) printf("none");
    printf(" status=%s score=%ld\n", s->over ? "over" : "playing", s->cash - s->debt + 0);
}

/* replay the ledger; returns the number of rows that break a rule */
static int replay(const char *ledger, State *s) {
    new_state(s);
    FILE *fp = fopen(ledger, "r");
    if (!fp) return 0;               /* no ledger yet = a new game */
    char line[LINE], raw[LINE], f[6][128]; int bad = 0, lineno = 0;
    while (fgets(line, sizeof line, fp)) {
        lineno++; trim(line);
        if (!line[0] || line[0] == '#') continue;
        snprintf(raw, sizeof raw, "%s", line);
        int n = split(line, f, 6); char why[128];
        if (apply(s, f, n, why)) { fprintf(stderr, "ledger line %d refused: %s (%s)\n", lineno, raw, why); bad++; }
    }
    fclose(fp); return bad;
}

static int cmd_price(const char *city, const char *good, long day) {
    int c = city_idx(city), g = good_idx(good);
    if (c < 0 || g < 0) { fprintf(stderr, "unknown city or good\n"); return 1; }
    printf("%ld\n", price_of(c, g, day)); return 0;
}

static int cmd_act(const char *ledger, int argc, char **argv) {
    State s; int bad = replay(ledger, &s);
    if (bad) { printf("REFUSED ledger has %d bad rows; fix it first\n", bad); return 2; }
    char row[LINE], f[6][128], why[128];
    /* build the row exactly as it will be stored */
    if (argc < 1) { printf("REFUSED no verb\n"); return 1; }
    if (!strcmp(argv[0], "buy") && argc >= 3) snprintf(row, sizeof row, "BUY|%s|%s", argv[1], argv[2]);
    else if (!strcmp(argv[0], "sell") && argc >= 3) snprintf(row, sizeof row, "SELL|%s|%s", argv[1], argv[2]);
    else if (!strcmp(argv[0], "travel") && argc >= 2) snprintf(row, sizeof row, "TRAVEL|%s", argv[1]);
    else if (!strcmp(argv[0], "wait")) snprintf(row, sizeof row, "WAIT");
    else if (!strcmp(argv[0], "pay") && argc >= 2) snprintf(row, sizeof row, "PAY|%s", argv[1]);
    else if (!strcmp(argv[0], "realty")) snprintf(row, sizeof row, "REALTY");
    else if (!strcmp(argv[0], "brew") && argc >= 3) snprintf(row, sizeof row, "BREW|%s|%s", argv[1], argv[2]);
    else { printf("REFUSED unknown verb %s\n", argv[0]); return 1; }
    char stored[LINE];
    snprintf(stored, sizeof stored, "%s", row);     /* split() edits its input, so keep the stored text */
    int n = split(row, f, 6);
    if (apply(&s, f, n, why)) { printf("REFUSED %s\n", why); return 1; }
    FILE *fp = fopen(ledger, "a");
    if (!fp) { printf("REFUSED cannot write %s\n", ledger); return 1; }
    fprintf(fp, "%s\n", stored); fclose(fp);
    printf("OK %s\n", stored);
    return 0;
}

/* ---- the phone screen (2026-12-01): `screen` writes the screen's variables to a ui.txt file (the same
   key=value shape stock+x uses: n_b=N, b_0_label=..., read by screens/game.xhtpm). `ui` runs ONE action
   from a button and then rewrites the screen. The ledger is <instance>/dope/ledger.txt. The rules are
   <app>/rules.pdl, found from this binary's own path (<app>/ops/+x/dw_op.+x). ---- */
static void money(long v, char *o, size_t cap) { snprintf(o, cap, "$%ld", v); }

/* the phone window reads ONE ui.txt: keep the phone's own keys, replace only the keys this app writes (stock+x does the same). */
static int ours(const char *k) {
    static const char *pre[] = { "line_", "b_", "s_", "t_", "w_", "p_", "r_", "x_", "y_", "show_", "r_show", "x_show", "y_show", "cur_only", "status", "n_b", "n_s", "n_t", "n_g", "g_" };
    for (size_t i = 0; i < sizeof pre / sizeof pre[0]; i++) if (!strncmp(k, pre[i], strlen(pre[i]))) return 1;
    return 0;
}
static void merge_screen(const char *ui_path, const char *mine_path) {
    static char old[4096][256]; int n = 0; FILE *fp = fopen(ui_path, "r"); char l[256];
    if (fp) { while (n < 4096 && fgets(l, sizeof l, fp)) { char k[128]; size_t j = 0; for (; l[j] && l[j] != '=' && j < sizeof k - 1; j++) k[j] = l[j]; k[j] = 0; if (!ours(k) && l[0] != '#') { snprintf(old[n], sizeof old[n], "%s", l); n++; } } fclose(fp); }
    FILE *out = fopen(ui_path, "w"); if (!out) return;
    for (int i = 0; i < n; i++) fputs(old[i], out);
    fp = fopen(mine_path, "r"); if (fp) { while (fgets(l, sizeof l, fp)) fputs(l, out); fclose(fp); }
    fclose(out); unlink(mine_path);
}

static int write_screen(const char *rules_path, const char *ledger, const char *ui_path, int cur_only_note) {
    char mine[1100]; snprintf(mine, sizeof mine, "%s.dope", ui_path);
    State s; int bad = replay(ledger, &s);
    char t[64], u[64], line[256]; FILE *fp = fopen(mine, "w"); if (!fp) return 0;
    fprintf(fp, "line_day=day %ld of %ld\n", s.day, days_total());
    fprintf(fp, "line_city=%s\n", cities[s.loc].label);
    money(s.cash, t, sizeof t); money(s.debt, u, sizeof u);
    fprintf(fp, "line_cash=cash %s\nline_debt=debt %s\n", t, u);
    long total = 0; for (int i = 0; i < ngoods; i++) total += s.stock[i];
    fprintf(fp, "line_stock=bag %ld of %ld\n", total, R("max_stock", 100));
    int first = 1; line[0] = 0;
    for (int i = 0; i < ncities; i++) if (s.owned[i]) { char q[80]; snprintf(q, sizeof q, "%s%s", first ? "" : ", ", cities[i].label); strncat(line, q, sizeof line - strlen(line) - 1); first = 0; }
    fprintf(fp, "line_prop=%s\n", first ? "no property" : line);
    { int gn = 0; for (int i = 0; i < ngoods; i++) if (s.stock[i] > 0) { fprintf(fp, "g_%d_text=  %s x%ld  \n", gn, goods[i].label, s.stock[i]); gn++; } if (gn == 0) { fprintf(fp, "g_0_text=  bag is empty  \n"); gn = 1; } fprintf(fp, "n_g=%d\n", gn); }
    fprintf(fp, "status=%s\n", bad ? "LEDGER BROKEN: see the terminal" : (s.over ? "the game is over" : "playing"));
    fprintf(fp, "show_new=0\nshow_acct=1\nshow_over=%d\n", s.over ? 1 : 0);
    int n = 0;
    for (int i = 0; i < ngoods; i++) {
        long p = price_of(s.loc, i, s.day);
        fprintf(fp, "b_%d_label=  buy 1 %s ($%ld)  \nb_%d_verb=buy\nb_%d_arg=%s\n", n, goods[i].label, p, n, n, goods[i].id);
        { long sp = price_of(s.loc, i, s.day); fprintf(fp, "s_%d_label=  sell 1 %s ($%ld)  \ns_%d_verb=sell\ns_%d_arg=%s\n", n, goods[i].label, sp, n, n, goods[i].id); }
        n++;
    }
    fprintf(fp, "n_b=%d\nn_s=%d\n", n, n);
    int t_n = 0;
    for (int i = 0; i < ncities; i++) if (i != s.loc) {
        fprintf(fp, "t_%d_label=  fly to %s ($%ld)  \nt_%d_verb=travel\nt_%d_arg=%s\n", t_n, cities[i].label, R("fare", 200) + hotel_here(&s, i), t_n, t_n, cities[i].id);
        t_n++;
    }
    fprintf(fp, "n_t=%d\n", t_n);
    fprintf(fp, "w_label=  stay a day here  \n");
    fprintf(fp, "p_label=  pay $500 of debt  \n");
    fprintf(fp, "r_label=  buy property here ($%ld)  \nr_show=%d\n", R("realty_cost", 2000), sim_mode() ? 1 : 0);
    fprintf(fp, "x_label=  brew pills (weed + coke)  \nx_show=%d\nx_arg=weed+coke\n", sim_mode() ? 1 : 0);
    fprintf(fp, "y_label=  brew tabs (coke + heroin)  \ny_show=%d\ny_arg=coke+heroin\n", sim_mode() ? 1 : 0);
    fprintf(fp, "cur_only_note=%d\n", cur_only_note);
    fclose(fp);
    (void)rules_path; merge_screen(ui_path, mine);
    return 1;
}

/* the app folder = the parent of ops/+x/ (this binary's own path) */
static int app_dir(const char *argv0, char *out, size_t cap) {
    char p[1024]; put(p, sizeof p, argv0);
    char *s = strrchr(p, '/'); if (!s) return 0; *s = 0;          /* .../ops/+x */
    s = strrchr(p, '/'); if (!s) return 0; *s = 0;                 /* .../ops */
    s = strrchr(p, '/'); if (!s) return 0; *s = 0;                 /* .../app */
    put(out, cap, p); return 1;
}

static int ui_main(int argc, char **argv) {
    char verb_arg_a[64] = "weed", verb_arg_b[64] = "coke";
    /* dw_op screen <rules.pdl> <ledger> <ui.txt>      |  dw_op ui <verb> <arg> <instance dir> */
    if (!strcmp(argv[1], "screen") && argc >= 5) {
        if (!load_rules(argv[2])) return 1;
        return write_screen(argv[2], argv[3], argv[4], 0) ? 0 : 1;
    }
    if (!strcmp(argv[1], "ui") && argc >= 5) {
        char app[1024]; if (!app_dir(argv[0], app, sizeof app)) { printf("REFUSED cannot find the app folder\n"); return 1; }
        char rules[1100], ledger[1100], ui[1100];
        snprintf(rules, sizeof rules, "%s/rules.pdl", app);
        snprintf(ledger, sizeof ledger, "%s/dope/ledger.txt", argv[4]);
        snprintf(ui, sizeof ui, "%s/.hq_manager/ui.txt", argv[4]);
        if (!load_rules(rules)) return 1;
        char verb[32]; put(verb, sizeof verb, argv[2]);
        char *av[3] = { verb, argv[3], NULL }; int ac = 2;
        if (!strcmp(verb, "pay")) { av[1] = "500"; ac = 2; }
        if (!strcmp(verb, "wait")) ac = 1;
        if (!strcmp(verb, "realty")) ac = 1;
        if (!strcmp(verb, "brew")) {
            /* the button arg is "good+good" (one recipe per button) */
            char pair[64]; put(pair, sizeof pair, argv[3]); char *plus = strchr(pair, '+');
            if (plus) { *plus = 0; put(verb_arg_a, sizeof verb_arg_a, pair); put(verb_arg_b, sizeof verb_arg_b, plus + 1); }
            else { put(verb_arg_a, sizeof verb_arg_a, "weed"); put(verb_arg_b, sizeof verb_arg_b, "coke"); }
            av[1] = verb_arg_a; av[2] = verb_arg_b; ac = 3;
        }
        if (!strcmp(verb, "travel") || !strcmp(verb, "buy") || !strcmp(verb, "sell")) {
            if (!strcmp(verb, "buy") || !strcmp(verb, "sell")) { av[2] = "1"; ac = 3; }
        }
        { char dir[1100]; snprintf(dir, sizeof dir, "%s/dope", argv[4]); mkdir(dir, 0755); }
        { char hq[1100]; snprintf(hq, sizeof hq, "%s/.hq_manager", argv[4]); mkdir(hq, 0755); }
        int rc = cmd_act(ledger, ac, av);
        write_screen(rules, ledger, ui, rc);
        return rc;
    }
    return -1;
}

int main(int argc, char **argv) {
    if (argc >= 2 && argv[1][0] == '/') {   /* the phone projector launch: write this app's lines into the window's ui.txt */
        const char *inst = getenv("KHTPM_ARG3"); if (!inst || !*inst) return 0;
        char rules[1100], ledger[1100], ui[1100]; char app[1024];
        if (!app_dir(argv[0], app, sizeof app)) return 0;
        snprintf(rules, sizeof rules, "%s/rules.pdl", app); snprintf(ledger, sizeof ledger, "%s/dope/ledger.txt", inst);
        snprintf(ui, sizeof ui, "%s/.hq_manager/ui.txt", inst); mkdir(inst, 0755);
        if (!load_rules(rules)) return 1;
        return write_screen(rules, ledger, ui, 0) ? 0 : 1;
    }

    if (argc >= 2 && (!strcmp(argv[1], "ui") || !strcmp(argv[1], "screen"))) {
        int rc = ui_main(argc, argv);
        if (rc >= 0) return rc;
    }
    if (argc < 3) { fprintf(stderr, "usage: dw_op show|price|replay|act <rules.pdl> ...\n"); return 1; }
    if (!load_rules(argv[2])) return 1;
    if (!strcmp(argv[1], "show")) {
        printf("cities=%d goods=%d recipes=%d rules=%d days=%ld mode=%s\n", ncities, ngoods, nrecipes, nrules, days_total(), Rs("mode", "classic"));
        return 0;
    }
    if (!strcmp(argv[1], "price") && argc >= 6) return cmd_price(argv[3], argv[4], atol(argv[5]));
    if (!strcmp(argv[1], "replay") && argc >= 4) {
        State s; int bad = replay(argv[3], &s);
        print_state(&s);
        return bad ? 2 : 0;
    }
    if (!strcmp(argv[1], "act") && argc >= 5) return cmd_act(argv[3], argc - 4, argv + 4);
    fprintf(stderr, "bad usage\n");
    return 1;
}
