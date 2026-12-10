/* psr_phone_op.c - PSR (Phone Street Raider), the +phone app's op.
 *
 * ECONOMY: WIRED to the DSR economy in &.widgits/dsr-sim (its own compiled ops). This op
 * holds NO economy rule. It only (a) starts a game with dsr_scenario_gen, (b) advances one
 * day per call of dsr_day_tick (--game <root>), and (c) reads the sim's files for the screen.
 * The game lives beside the instance: <instance>/psr/game (a SCRATCH game; test phones only
 * until the owner says otherwise). The sim's dsr_world/variables.txt (day) and
 * dsr_world/world_ledger.txt are the authority; nothing here copies them.
 *
 * Module mode (launched by the window with KHTPM_ARG3 = the instance dir):
 *   psr_phone_op <house> <package dir>
 *   projects <instance>/.hq_manager/ui.txt when the marker grows or every 5 s; ends when its
 *   parent window is gone. Starts the game on first open if it is not there yet.
 * Button mode (one press):
 *   psr_phone_op ui_<verb> <arg> <instance>
 *   verbs: ui_page <home|market|stores|bank|menu-research|menu-trade|menu-other>  (a preference)
 *          ui_advance <days 1..30>   runs dsr_day_tick once per day
 *          ui_stub <name>            a button whose rule is not built; says so
 * Test only: psr_phone_op <house> <package dir> --once <instance>
 *
 * State: the sim's game (authority). page.txt is a PREFERENCE. last.txt and ui.txt are
 * PROJECTIONS. Build: gcc -std=gnu11 -Wall -O2 -o +x/psr_phone_op.+x psr_phone_op.c
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define P 4096
#define UIMAX 16384
#define MAXST 16

static char INST[P], HQD[P], PSRD[P], HOUSED[P], GAMED[P], SIMD[P];
static char UI[UIMAX];
static size_t UN;
static int NI, NA, NT;

static void setup(const char *inst) {
    snprintf(INST, sizeof INST, "%s", inst);
    snprintf(HQD, sizeof HQD, "%s/.hq_manager", inst);
    snprintf(PSRD, sizeof PSRD, "%s/psr", inst);
    /* the house root is the part of the instance path before /&.hq-apps/plus-phone/instances/ */
    const char *h = strstr(inst, "/&.hq-apps/plus-phone/instances/");
    snprintf(HOUSED, sizeof HOUSED, "%.*s", h ? (int)(h - inst) : 0, inst);
    snprintf(GAMED, sizeof GAMED, "%s/game", PSRD);
    snprintf(SIMD, sizeof SIMD, "%s/&.widgits/dsr-sim", HOUSED);
    mkdir(HQD, 0775);
    mkdir(PSRD, 0775);
}

static void say(const char *text) {
    char f[P], t[P];
    snprintf(f, sizeof f, "%s/last.txt", HQD);
    snprintf(t, sizeof t, "%s.tmp", f);
    FILE *w = fopen(t, "w");
    if (w) { fputs(text, w); fclose(w); rename(t, f); }
}

static void bump(void) {
    char f[P];
    struct stat sb;
    snprintf(f, sizeof f, "%s/marker.txt", HQD);
    if (!stat(f, &sb) && sb.st_size > 4096) unlink(f);
    FILE *m = fopen(f, "a");
    if (m) { fputc('x', m); fclose(m); }
}

static long marker_size(void) {
    char f[P];
    struct stat sb;
    snprintf(f, sizeof f, "%s/marker.txt", HQD);
    return stat(f, &sb) ? 0 : (long)sb.st_size;
}

/* ---- reading the sim's key=int files ---- */
static long kv(const char *path, const char *key) {
    char ln[256];
    size_t kl = strlen(key);
    long v = 0;
    FILE *fp = fopen(path, "r");
    if (!fp) return 0;
    while (fgets(ln, sizeof ln, fp))
        if (!strncmp(ln, key, kl) && ln[kl] == '=') { v = atol(ln + kl + 1); break; }
    fclose(fp);
    return v;
}

static void money(long cents, char *out, size_t cap) { snprintf(out, cap, "$%ld.%02ld", cents / 100, cents % 100); }

static int cmp_str(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

/* the entity folders of the game whose name starts with prefix, sorted */
static int list_pals(const char *prefix, char names[][64], int max) {
    char d[P];
    snprintf(d, sizeof d, "%s/pals", GAMED);
    DIR *dp = opendir(d);
    int n = 0;
    if (!dp) return 0;
    struct dirent *e;
    while ((e = readdir(dp)) && n < max)
        if (!strncmp(e->d_name, prefix, strlen(prefix))) { snprintf(names[n], 64, "%s", e->d_name); n++; }
    closedir(dp);
    qsort(names, (size_t)n, 64, cmp_str);
    return n;
}

static void pal_var(char *out, size_t cap, const char *name) {
    snprintf(out, cap, "%s/pals/%s/variables.txt", GAMED, name);
}

/* ---- running the sim's ops (short-lived children, waited for; output to /dev/null) ---- */
static int run_op(char *const argv[]) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        int fd = open("/dev/null", O_WRONLY);
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); }
        execv(argv[0], argv);
        _exit(127);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* starts the game (dsr_scenario_gen) if it is not there yet. seed > 0 gives that seed (New game). 0 = a game exists now. */
static int ensure_game(long seed) {
    char f[P], op[P], scen[P], sd[32];
    snprintf(f, sizeof f, "%s/dsr_world/variables.txt", GAMED);
    if (!access(f, R_OK)) return 0;
    if (!HOUSED[0]) return 1;
    snprintf(op, sizeof op, "%s/ops/+x/dsr_scenario_gen.+x", SIMD);
    snprintf(scen, sizeof scen, "%s/scenario.pdl", SIMD);
    snprintf(sd, sizeof sd, "%ld", seed);
    mkdir(GAMED, 0775);
    char *av[] = { op, scen, GAMED, "--seed", sd, NULL };
    char *av0[] = { op, scen, GAMED, NULL };
    return run_op(seed > 0 ? av : av0) == 0 ? 0 : 1;
}

/* ---- player orders: the sim's dsr_order_op queues ONE order for the next day; the next Advance applies it ---- */
static void order(const char *kind, const char *ent, long value) {
    char op[P], out[P], line[512] = "", msg[300], vs[32];
    snprintf(op, sizeof op, "%s/ops/+x/dsr_order_op.+x", SIMD);
    snprintf(out, sizeof out, "%s/order.out", PSRD);
    snprintf(vs, sizeof vs, "%ld", value);
    char *av[] = { op, GAMED, (char *)kind, (char *)ent, vs, NULL };
    pid_t pid = fork();
    if (pid < 0) { say("could not queue the order"); return; }
    if (pid == 0) {
        int fd = open(out, O_WRONLY | O_CREAT | O_TRUNC, 0664);
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); }
        execv(op, av);
        _exit(127);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    FILE *f = fopen(out, "r");
    if (f) { if (fgets(line, sizeof line, f)) line[strcspn(line, "\r\n")] = 0; fclose(f); }
    if (!strncmp(line, "ORDER-OK", 8)) snprintf(msg, sizeof msg, "queued %s %s for the next day: Advance to apply", kind, ent + 14);
    else snprintf(msg, sizeof msg, "not queued (%s)", line[0] ? line + (line[0] == 'O' && !strncmp(line, "ORDER-REFUSED ", 14) ? 14 : 0) : "no answer from the economy");
    say(msg);
}

static int valid_page(const char *p) {
    static const char *ok[] = { "home", "market", "stores", "bank", "setup", "population", "ledger", "menu-research", "menu-trade", "menu-other" };
    for (size_t i = 0; i < sizeof ok / sizeof ok[0]; i++) if (!strcmp(p, ok[i])) return 1;
    return 0;
}

static void get_page(char *out, size_t cap) {
    char f[P];
    snprintf(f, sizeof f, "%s/page.txt", PSRD);
    out[0] = 0;
    FILE *fp = fopen(f, "r");
    if (fp) { if (fgets(out, (int)cap, fp)) out[strcspn(out, "\r\n")] = 0; fclose(fp); }
    if (!out[0] || !valid_page(out)) snprintf(out, cap, "home");
}

/* ---- the UI projection: text rows (i_N_text), buttons (a_N_*), tab buttons (t_N_*) ---- */
static void txt(const char *t) { UN += snprintf(UI + UN, UIMAX - UN, "i_%d_text=%s\n", NI++, t); }
static void btn(const char *label, const char *verb, const char *arg) {
    UN += snprintf(UI + UN, UIMAX - UN, "a_%d_label=%s\na_%d_verb=%s\na_%d_arg=%s\n", NA, label, NA, verb, NA, arg);
    NA++;
}
static void tab(const char *label, const char *arg) {
    UN += snprintf(UI + UN, UIMAX - UN, "t_%d_label=%s\nt_%d_verb=ui_page\nt_%d_arg=%s\n", NT, label, NT, NT, arg);
    NT++;
}

static void stub_list(const char *const *names, int n, const char *prefix) {
    char label[160];
    for (int i = 0; i < n; i++) {
        snprintf(label, sizeof label, "%s%s (not built)", prefix, names[i]);
        btn(label, "ui_stub", names[i]);
    }
}

/* the last n lines of a sim file that start with prefix (oldest first). Read only: the sim's own files are the authority. */
static int tail_rows(const char *path, const char *prefix, char rows[][256], int n) {
    FILE *fp = fopen(path, "r");
    int got = 0;
    if (!fp) return 0;
    char ln[256];
    while (fgets(ln, sizeof ln, fp)) {
        if (strncmp(ln, prefix, strlen(prefix))) continue;
        ln[strcspn(ln, "\r\n")] = 0;
        if (got < n) snprintf(rows[got++], 256, "%s", ln);
        else { memmove(rows[0], rows[1], (size_t)(n - 1) * 256); snprintf(rows[n - 1], 256, "%s", ln); }
    }
    fclose(fp);
    return got;
}

/* a sim row as a line a player reads. The raw rows stay in the sim's files; this is only the words on the screen.
 * Population row:  DAY|day|count|cash|avg_wage|unemployment            (5 pipes)
 * Ledger row:      DAY|day|cash|sink|loans_out|loans_owed|wages|tax|interest  (8 pipes)
 * ORDERSKIP row:   ORDERSKIP|day|kind|entity|why
 * Anything else is shown as it is. */
static void row_text(const char *row, char *out, size_t cap) {
    char b1[32], b2[32], b3[32], b4[32], b5[32];
    long d = 0, x1 = 0, x2 = 0, x3 = 0, x4 = 0, x5 = 0, x6 = 0, x7 = 0;
    size_t pipes = 0;
    for (const char *c = row; *c; c++) if (*c == '|') pipes++;
    if (!strncmp(row, "ORDERSKIP|", 10)) {
        char k[32] = "", e[80] = "", w[64] = "";
        if (sscanf(row + 10, "%ld|%31[^|]|%79[^|]|%63s", &d, k, e, w) == 4) {
            const char *shown = strlen(e) > 14 ? e + 14 : e;   /* dsrtest_store_a1 -> a1 */
            snprintf(out, cap, "Day %ld: %s on %s did not fit (%s)", d, k, shown, w);
        } else snprintf(out, cap, "%s", row);
        return;
    }
    if (pipes == 5 && sscanf(row, "DAY|%ld|%ld|%ld|%ld|%ld", &d, &x1, &x2, &x3, &x4) == 5) {
        money(x2, b1, sizeof b1); money(x3, b2, sizeof b2);
        snprintf(out, cap, "Day %ld: %ld people, cash %s, average wage %s, unemployment %ld permille", d, x1, b1, b2, x4);
        return;
    }
    if (pipes == 8 && sscanf(row, "DAY|%ld|%ld|%ld|%ld|%ld|%ld|%ld|%ld", &d, &x1, &x2, &x3, &x4, &x5, &x6, &x7) == 8) {
        money(x1, b1, sizeof b1); money(x3, b2, sizeof b2); money(x5, b3, sizeof b3); money(x6, b4, sizeof b4); money(x7, b5, sizeof b5);
        snprintf(out, cap, "Day %ld: cash %s, loans out %s, wages %s, tax %s, interest %s", d, b1, b2, b3, b4, b5);
        return;
    }
    snprintf(out, cap, "%s", row);
}

static void publish(void) {
    char page[64], buf[256], ln[256], last[256] = "", m1[32], m2[32], m3[32], vf[P], pth[P];
    get_page(page, sizeof page);
    snprintf(vf, sizeof vf, "%s/dsr_world/variables.txt", GAMED);
    int have = !access(vf, R_OK);
    long day = have ? kv(vf, "day") : 0;
    UN = 0; NI = 0; NA = 0; NT = 0; UI[0] = 0;

    snprintf(buf, sizeof buf, "page_title=PSR - Day %ld (Civ A, you)\n", day);
    UN += snprintf(UI + UN, UIMAX - UN, "%s", buf);
    /* the window's title bar: the phone's number and port, then the app (not the page name "main") */
    {
        char pf[P], pnum[32] = "?", pport[32] = "?", pl[256];
        snprintf(pf, sizeof pf, "%s/phone.txt", INST);
        FILE *pp = fopen(pf, "r");
        if (pp) {
            while (fgets(pl, sizeof pl, pp)) {
                /* lines look like "PHONE | 2": the value follows the bar, after spaces */
                if (!strncmp(pl, "PHONE", 5)) { char *b = strchr(pl, '|'); if (b) { const char *v = b + 1; while (*v == ' ') v++; snprintf(pnum, sizeof pnum, "%s", v); pnum[strcspn(pnum, "\r\n ")] = 0; } }
                if (!strncmp(pl, "PORT", 4)) { char *b = strchr(pl, '|'); if (b) { const char *v = b + 1; while (*v == ' ') v++; snprintf(pport, sizeof pport, "%s", v); pport[strcspn(pport, "\r\n ")] = 0; } }
            }
            fclose(pp);
        }
        snprintf(buf, sizeof buf, "window_title=+%s :%s PSR\n", pnum, pport);
        UN += snprintf(UI + UN, UIMAX - UN, "%s", buf);
    }

    /* tab bar: the current page is marked with ">". ta = the page the tab opens (Menu opens Research) */
    static const char *tn[] = { "home", "market", "stores", "bank", "menu" };
    static const char *ta[] = { "home", "market", "stores", "bank", "menu-research" };
    static const char *tl[] = { "Home", "Market", "Stores", "Bank", "Menu" };
    for (int i = 0; i < 5; i++) {
        int on = !strcmp(page, tn[i]) || (!strcmp(tn[i], "menu") && !strncmp(page, "menu-", 5));
        snprintf(buf, sizeof buf, "%s%s", on ? "> " : "", tl[i]);
        tab(buf, ta[i]);
    }

    if (!have) {
        txt("The economy is not started. Advance will start it (needs the dsr-sim ops built).");
        btn("Start the economy", "ui_advance", "0");
    } else if (!strcmp(page, "home")) {
        /* Civ A = the scenario's human seat (a*): stores, banks, population, castle */
        char names[MAXST][64];
        long st_cash = 0, reserves = 0, loans = 0;
        int ns = list_pals("dsrtest_store_a", names, MAXST);
        for (int i = 0; i < ns; i++) { pal_var(pth, sizeof pth, names[i]); st_cash += kv(pth, "cash"); }
        int nb = list_pals("dsrtest_bank_a", names, MAXST);
        for (int i = 0; i < nb; i++) { pal_var(pth, sizeof pth, names[i]); reserves += kv(pth, "reserves"); loans += kv(pth, "loans_out"); }
        pal_var(pth, sizeof pth, "dsrtest_population_a");
        long people = kv(pth, "count"), unemp = kv(pth, "unemployment"), food = kv(pth, "food_supply");
        pal_var(pth, sizeof pth, "dsrtest_castle_a");
        long treas = kv(pth, "treasury"), taxr = kv(pth, "tax_rate");
        money(st_cash, m1, sizeof m1); money(reserves, m2, sizeof m2); money(loans, m3, sizeof m3);
        snprintf(ln, sizeof ln, "Your stores hold %s cash (%d stores)", m1, ns); txt(ln);
        snprintf(ln, sizeof ln, "Your banks: reserves %s, loans out %s", m2, m3); txt(ln);
        snprintf(ln, sizeof ln, "Population %ld, unemployment %ld permille", people, unemp); txt(ln);
        snprintf(ln, sizeof ln, "Food supply %ld. Castle treasury %s, tax rate %ld", food, (money(treas, m1, sizeof m1), m1), taxr); txt(ln);
        btn("Advance 1 day", "ui_advance", "1");
        btn("Advance 30 days", "ui_advance", "30");
    } else if (!strcmp(page, "market")) {
        /* the latest MARKET row of the sim's own ledger (read, not copied) */
        char lf[P], row[256] = "";
        snprintf(lf, sizeof lf, "%s/dsr_world/world_ledger.txt", GAMED);
        FILE *fp = fopen(lf, "r");
        if (fp) { char l2[256]; while (fgets(l2, sizeof l2, fp)) if (!strncmp(l2, "MARKET|", 7)) snprintf(row, sizeof row, "%s", l2); fclose(fp); }
        row[strcspn(row, "\r\n")] = 0;
        txt("The shared market, last trading row from the economy's ledger:");
        txt(row[0] ? row : "no trades yet");
        txt("Buy 5 food for your people (at the store's posted price, else its last traded price):");
        {
            char sn[MAXST][64];
            int ms = list_pals("dsrtest_store_a", sn, MAXST);
            for (int i = 0; i < ms; i++) {
                char ag[96];
                snprintf(ln, sizeof ln, "Buy 5 food from %s", sn[i] + 14);
                snprintf(ag, sizeof ag, "%s 5", sn[i]);
                btn(ln, "ui_buyfood", ag);
            }
        }
    } else if (!strcmp(page, "stores")) {
        char names[MAXST][64];
        int ns = list_pals("dsrtest_store_a", names, MAXST);
        for (int i = 0; i < ns; i++) {
            pal_var(pth, sizeof pth, names[i]);
            long c = kv(pth, "cash"), pr = kv(pth, "price"), sk = kv(pth, "stock"), sh = kv(pth, "share_price");
            money(c, m1, sizeof m1); money(sh, m2, sizeof m2);
            snprintf(ln, sizeof ln, "%s: cash %s, price %ldc, stock %ld, share %s", names[i] + 14, m1, pr, sk, m2);
            txt(ln);
            snprintf(ln, sizeof ln, "   you hold %ld shares of it", kv(pth, "held_civ"));
            txt(ln);
        }
        for (int i = 0; i < ns; i++) {
            char ag[96], lb[96];
            snprintf(lb, sizeof lb, "%s price +1c", names[i] + 14);
            snprintf(ag, sizeof ag, "%s +1", names[i]);
            btn(lb, "ui_price", ag);
            snprintf(lb, sizeof lb, "%s price -1c", names[i] + 14);
            snprintf(ag, sizeof ag, "%s -1", names[i]);
            btn(lb, "ui_price", ag);
            snprintf(lb, sizeof lb, "Buy 5 shares of %s", names[i] + 14);
            snprintf(ag, sizeof ag, "%s 5", names[i]);
            btn(lb, "ui_buyshares", ag);
            snprintf(lb, sizeof lb, "Sell 5 shares of %s", names[i] + 14);
            btn(lb, "ui_sellshares", ag);
        }
    } else if (!strcmp(page, "bank")) {
        char names[MAXST][64];
        int nb = list_pals("dsrtest_bank_a", names, MAXST);
        for (int i = 0; i < nb; i++) {
            pal_var(pth, sizeof pth, names[i]);
            long r = kv(pth, "reserves"), lo = kv(pth, "loans_out"), rt = kv(pth, "rate");
            money(r, m1, sizeof m1); money(lo, m2, sizeof m2);
            snprintf(ln, sizeof ln, "%s: reserves %s, loans out %s, rate %ld ppm/day", names[i] + 14, m1, m2, rt);
            txt(ln);
        }
        txt("A store borrows from its own civ's bank, $500 at a time, and repays it the same way.");
        {
            char sn[MAXST][64];
            int ms = list_pals("dsrtest_store_a", sn, MAXST);
            for (int i = 0; i < ms; i++) {
                char ag[96], lb[96];
                snprintf(ag, sizeof ag, "%s 500", sn[i]);
                snprintf(lb, sizeof lb, "Borrow $500 for %s", sn[i] + 14);
                btn(lb, "ui_borrow", ag);
                snprintf(lb, sizeof lb, "Repay $500 for %s", sn[i] + 14);
                btn(lb, "ui_repay", ag);
            }
        }
    } else if (!strcmp(page, "population")) {
        /* Civ A's population pal (the sim's variables) and its last days (the sim's dsr_history.txt) */
        pal_var(pth, sizeof pth, "dsrtest_population_a");
        if (have) {
            long cnt = kv(pth, "count"), cash = kv(pth, "cash"), wage = kv(pth, "avg_wage"), un = kv(pth, "unemployment"), food = kv(pth, "food_supply");
            money(cash, m1, sizeof m1);
            snprintf(ln, sizeof ln, "People %ld. Cash %s. Average wage %s.", cnt, m1, (money(wage, m2, sizeof m2), m2)); txt(ln);
            snprintf(ln, sizeof ln, "Unemployment %ld permille. Food bought today %ld units.", un, food); txt(ln);
        }
        txt("Last days (count, cash, avg wage, unemployment):");
        {
            char rows[8][256], hp[P];
            snprintf(hp, sizeof hp, "%s/pals/dsrtest_population_a/dsr_history.txt", GAMED);
            int nr = tail_rows(hp, "DAY|", rows, 8);
            if (nr == 0) txt("no days yet");
            for (int i = 0; i < nr; i++) { char t[300]; row_text(rows[i], t, sizeof t); txt(t); }
        }
        btn("Back to Menu", "ui_page", "menu-other");
    } else if (!strcmp(page, "ledger")) {
        /* the sim's world ledger: the last days' totals, and any order that did not fit (ORDERSKIP) */
        char lf[P], rows[8][256];
        snprintf(lf, sizeof lf, "%s/dsr_world/world_ledger.txt", GAMED);
        txt("Days (day, cash, sink, loans out, wages, tax, interest):");
        int nr = tail_rows(lf, "DAY|", rows, 8);
        if (nr == 0) txt("no days yet");
        for (int i = 0; i < nr; i++) { char t[300]; row_text(rows[i], t, sizeof t); txt(t); }
        int ns = tail_rows(lf, "ORDERSKIP|", rows, 4);
        txt(ns ? "Orders that did not fit (applied to nothing):" : "No order was skipped.");
        for (int i = 0; i < ns; i++) { char t[300]; row_text(rows[i], t, sizeof t); txt(t); }
        btn("Back to Menu", "ui_page", "menu-other");
    } else if (!strcmp(page, "setup")) {
        snprintf(ln, sizeof ln, "Current game: day %ld, seed %ld.", day, have ? kv(vf, "seed") : 0L);
        txt(ln);
        txt("A new game starts a fresh economy. The current game is kept in an archive folder, never deleted.");
        btn("New game, seed 1789", "ui_newgame", "1789");
        btn("New game, seed 42", "ui_newgame", "42");
        btn("Back to Home", "ui_page", "home");
    } else {
        /* a menu page: the chosen group's items are buttons in the SCROLLING body (the page-level bars do not scroll) */
        if (!strcmp(page, "menu-trade")) {
            txt("TRADE (6). Items marked not built say so when pressed.");
            stub_list((const char *const[]){ "Buy/Sell", "Financing", "Private", "Other Trans", "List Futures", "Management" }, 6, "");
        } else if (!strcmp(page, "menu-other")) {
            txt("OTHER (8). Items marked not built say so when pressed.");
            btn("End Turn (advance 1 day)", "ui_advance", "1");
            btn("New Game (setup)", "ui_page", "setup");
            btn("Population (Civ A)", "ui_page", "population");
            btn("Ledger (the economy's days)", "ui_page", "ledger");
            stub_list((const char *const[]){ "Select Player", "Select Corp.", "Misc. Menu", "Auto", "Back", "DB Search" }, 6, "");
        } else {
            txt("RESEARCH (15). Items marked not built say so when pressed.");
            stub_list((const char *const[]){ "Research Report", "List Portfolio", "Financial Profile", "List Options",
                "Earnings Report", "Shareholder List", "My Corporations", "Chart", "Watchlist", "TICKER",
                "History", "Entity Info", "Culture", "General", "Tools" }, 15, "");
        }
    }
    /* the group selector: one blue bar, the chosen group marked "> ". Shown only on a menu-* page (menu_on = 1). */
    UN += snprintf(UI + UN, UIMAX - UN, "menu_on=%d\n", strncmp(page, "menu-", 5) ? 0 : 1);
    {
        int rr = !strcmp(page, "menu-research"), tt = !strcmp(page, "menu-trade"), oo = !rr && !tt;
        UN += snprintf(UI + UN, UIMAX - UN, "g_r=%sRESEARCH (15)\ng_t=%sTRADE (6)\ng_o=%sOTHER (8)\n",
            rr ? "> " : "", tt ? "> " : "", oo ? "> " : "");
    }

    /* the last press, as a line the player can read */
    { char f[P]; snprintf(f, sizeof f, "%s/last.txt", HQD); FILE *r = fopen(f, "r");
      if (r) { if (fgets(last, sizeof last, r)) last[strcspn(last, "\r\n")] = 0; fclose(r); } }
    if (last[0]) { snprintf(ln, sizeof ln, "Last: %s", last); txt(ln); }
    /* the counts the screen's <repeat count=...> tags read; without them every list is empty */
    UN += snprintf(UI + UN, UIMAX - UN, "n_t=%d\nn_i=%d\nn_a=%d\n", NT, NI, NA);

    char uf[P], tf[P], old[UIMAX] = "";
    snprintf(uf, sizeof uf, "%s/ui.txt", HQD);
    FILE *fp = fopen(uf, "r");
    if (fp) { size_t r = fread(old, 1, sizeof old - 1, fp); old[r] = 0; fclose(fp); }
    if (strcmp(old, UI)) {
        snprintf(tf, sizeof tf, "%s/ui.txt.tmp", HQD);
        fp = fopen(tf, "w");
        if (fp) { fputs(UI, fp); fclose(fp); rename(tf, uf); }
    }
}

static int button(const char *v, const char *arg) {
    char f[P];
    if (!strcmp(v, "ui_page")) {
        const char *p = valid_page(arg) ? arg : "home";
        snprintf(f, sizeof f, "%s/page.txt", PSRD);
        FILE *w = fopen(f, "w"); if (w) { fprintf(w, "%s\n", p); fclose(w); }
        char msg[160];
        snprintf(msg, sizeof msg, "opened %s", p);
        say(msg);
    } else if (!strcmp(v, "ui_advance")) {
        int n = atoi(arg);
        if (n < 0) n = 0;
        if (n > 30) n = 30;
        if (ensure_game(0)) { say("the economy could not start (dsr-sim ops not built?)"); bump(); return 1; }
        char op[P], vf[P], msg[200];
        snprintf(op, sizeof op, "%s/ops/+x/dsr_day_tick.+x", SIMD);
        int done = 0;
        for (int k = 0; k < n; k++) {
            char *av[] = { op, "--game", GAMED, NULL };
            if (run_op(av)) break;
            done++;
        }
        snprintf(vf, sizeof vf, "%s/dsr_world/variables.txt", GAMED);
        long day = kv(vf, "day");
        if (done < n) snprintf(msg, sizeof msg, "a day failed after %d; now day %ld", done, day);
        else if (n == 0) snprintf(msg, sizeof msg, "the economy started at day %ld", day);
        else snprintf(msg, sizeof msg, "%d day(s) passed, now day %ld (the economy's own tick)", done, day);
        say(msg);
    } else if (!strcmp(v, "ui_price")) {
        /* arg = "<store> <+1|-1>": the posted price moves one cent from the price now in force */
        char ent[96] = "", pth[P];
        long d = 0;
        if (sscanf(arg, "%95s %ld", ent, &d) != 2) say("bad price press");
        else {
            pal_var(pth, sizeof pth, ent);
            long cur = kv(pth, "posted"); if (cur <= 0) cur = kv(pth, "price");
            long nv = cur + d; if (nv < 1) nv = 1;
            order("set_price", ent, nv);
        }
    } else if (!strcmp(v, "ui_buyshares") || !strcmp(v, "ui_sellshares")) {
        /* arg = "<store> <shares>": the civ's population buys new shares the store issues, or sells held ones back, at share_price */
        char ent[96] = ""; long n = 0;
        if (sscanf(arg, "%95s %ld", ent, &n) != 2) say("bad share press");
        else order(!strcmp(v, "ui_buyshares") ? "buy_shares" : "sell_shares", ent, n);
    } else if (!strcmp(v, "ui_buyfood")) {
        char ent[96] = ""; long u = 0;
        if (sscanf(arg, "%95s %ld", ent, &u) != 2) say("bad buy press");
        else order("buy_food", ent, u);
    } else if (!strcmp(v, "ui_borrow") || !strcmp(v, "ui_repay")) {
        char ent[96] = ""; long dollars = 0;
        if (sscanf(arg, "%95s %ld", ent, &dollars) != 2) say("bad loan press");
        else order(!strcmp(v, "ui_borrow") ? "borrow" : "repay", ent, dollars * 100);   /* the sim's money is whole cents */
    } else if (!strcmp(v, "ui_newgame")) {
        /* the current game is MOVED into an archive folder (never deleted), then a new one starts with the seed */
        long seed = atol(arg), t = (long)time(NULL);
        char arch[P], msg[200];
        if (seed <= 0) seed = 1789;
        snprintf(arch, sizeof arch, "%s/archive-%ld", PSRD, t);
        if (!access(GAMED, F_OK) && rename(GAMED, arch)) { say("could not archive the current game; nothing changed"); bump(); return 1; }
        if (ensure_game(seed)) { say("the new game could not start (dsr-sim ops not built?)"); bump(); return 1; }
        snprintf(msg, sizeof msg, "new game started, seed %ld; the old game is in archive-%ld", seed, t);
        say(msg);
        char pf[P]; snprintf(pf, sizeof pf, "%s/page.txt", PSRD);
        FILE *w = fopen(pf, "w"); if (w) { fputs("home\n", w); fclose(w); }
    } else if (!strcmp(v, "ui_stub")) {
        char msg[160];
        snprintf(msg, sizeof msg, "not built yet: %s", arg);
        say(msg);
    } else {
        fprintf(stderr, "psr_phone_op: unknown verb %s\n", v);
        return 2;
    }
    bump();
    return 0;
}

static int module_loop(void) {
    pid_t pp = getppid();
    long seen = -1;
    time_t last = 0;
    ensure_game(0);
    publish();
    for (;;) {
        if (getppid() != pp) return 0;
        long m = marker_size();
        time_t now = time(NULL);
        if (m != seen || now - last >= 5) { publish(); seen = m; last = now; }
        usleep(200000);
    }
}

int main(int argc, char **argv) {
    const char *ki = getenv("KHTPM_ARG3");
    if (argc >= 3 && argv[1][0] == '/' && argv[2][0] == '/') {
        if (argc >= 5 && !strcmp(argv[3], "--once")) { setup(argv[4]); publish(); return 0; }
        if (!ki || !ki[0]) { fprintf(stderr, "psr_phone_op: no KHTPM_ARG3\n"); return 2; }
        setup(ki);
        return module_loop();
    }
    if (argc >= 4 && !strncmp(argv[1], "ui_", 3)) {
        setup(argv[3]);
        int rc = button(argv[1], argv[2]);
        publish();
        return rc;
    }
    fprintf(stderr, "usage: psr_phone_op <house> <pkg> [--once <inst>] | ui_<verb> <arg> <instance>\n");
    return 2;
}
