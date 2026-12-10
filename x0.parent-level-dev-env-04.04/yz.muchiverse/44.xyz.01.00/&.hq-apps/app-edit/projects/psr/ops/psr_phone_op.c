/* psr_phone_op.c - PSR (Phone Street Raider), the +phone app's op (2026-12-10).
 * Economy: NOT WIRED. Every number on the screen is a PLACEHOLDER constant in this
 * file, labelled as such on the screen. The only fact the op keeps is the day counter.
 *
 * Module mode (launched by the window with KHTPM_ARG3 = the instance dir):
 *   psr_phone_op <house> <package dir>
 *   projects <instance>/.hq_manager/ui.txt from <instance>/psr/ledger.txt and page.txt,
 *   when the marker grows or every 5 s; ends when its parent window is gone.
 * Button mode (one press):
 *   psr_phone_op ui_<verb> <arg> <instance>
 *   verbs: ui_page <home|market|stores|bank|menu-research|menu-trade|menu-other>
 *          ui_advance <days 1..30>   appends one DAY row per day
 *          ui_stub <name>            a button whose rule is not built; says so
 * Test only: psr_phone_op <house> <package dir> --once <instance>
 *
 * State: psr/ledger.txt (DAY|n|... rows) is the only fact. psr/page.txt is a PREFERENCE
 * (which page the player looks at); it never changes an outcome. ui.txt and last.txt are
 * PROJECTIONS. Build: gcc -std=gnu11 -Wall -O2 -o +x/psr_phone_op.+x psr_phone_op.c
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>

#define P 4096
#define UIMAX 16384

static char INST[P], HQD[P], PSRD[P];
static char UI[UIMAX];
static size_t UN;
static int NI, NA, NT;

static void setup(const char *inst) {
    snprintf(INST, sizeof INST, "%s", inst);
    snprintf(HQD, sizeof HQD, "%s/.hq_manager", inst);
    snprintf(PSRD, sizeof PSRD, "%s/psr", inst);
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

static int day_now(void) {
    char f[P], ln[256];
    int n = 0;
    snprintf(f, sizeof f, "%s/ledger.txt", PSRD);
    FILE *fp = fopen(f, "r");
    if (fp) {
        while (fgets(ln, sizeof ln, fp)) if (!strncmp(ln, "DAY|", 4)) n++;
        fclose(fp);
    }
    return n + 1;
}

static int valid_page(const char *p) {
    static const char *ok[] = { "home", "market", "stores", "bank", "menu-research", "menu-trade", "menu-other" };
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

static void publish(void) {
    char page[64], buf[256], ln[256], last[256] = "";
    get_page(page, sizeof page);
    int day = day_now();
    UN = 0; NI = 0; NA = 0; NT = 0; UI[0] = 0;

    snprintf(buf, sizeof buf, "page_title=PSR - Day %d (Civ A, you)\n", day);
    UN += snprintf(UI + UN, UIMAX - UN, "%s", buf);

    /* tab bar: the current page is marked with ">" */
    /* tn = the page the tab name is marked for; ta = the page the tab opens (Menu opens Research) */
    static const char *tn[] = { "home", "market", "stores", "bank", "menu" };
    static const char *ta[] = { "home", "market", "stores", "bank", "menu-research" };
    static const char *tl[] = { "Home", "Market", "Stores", "Bank", "Menu" };
    for (int i = 0; i < 5; i++) {
        int on = !strcmp(page, tn[i]) || (!strcmp(tn[i], "menu") && !strncmp(page, "menu-", 5));
        snprintf(buf, sizeof buf, "%s%s", on ? "> " : "", tl[i]);
        tab(buf, ta[i]);
    }

    if (!strcmp(page, "home")) {
        txt("PLACEHOLDER numbers, not the economy:");
        txt("Cash 1,613");
        txt("Bank reserves 24,300");
        txt("News: Corp AFL falls 4% after a weak quarter.");
        txt("World: population 1,000, unemployment 18%, food 92%");
        btn("Advance 1 day", "ui_advance", "1");
        btn("Advance 30 days", "ui_advance", "30");
    } else if (!strcmp(page, "market")) {
        txt("PLACEHOLDER household bids (cents):");
        txt("Bread 8   Fuel 14   Tools 31");
        txt("Each bid is 5% of your cash per good (WSR rule, not wired yet).");
        btn("Buy bread (not built)", "ui_stub", "Buy bread");
        btn("Sell tools (not built)", "ui_stub", "Sell tools");
    } else if (!strcmp(page, "stores")) {
        txt("PLACEHOLDER store AFL Grocery:");
        txt("Cash 4,200   price 8c   stock 120");
        txt("Wages 310 a day   share price 115.04");
        btn("Raise price +1c (not built)", "ui_stub", "Raise price");
        btn("Lower price -1c (not built)", "ui_stub", "Lower price");
    } else if (!strcmp(page, "bank")) {
        txt("PLACEHOLDER bank A1:");
        txt("Reserves 24,300   loans out 2,000");
        txt("Rate 0.05% a day");
        btn("Borrow 500 (not built)", "ui_stub", "Borrow 500");
        btn("Repay 500 (not built)", "ui_stub", "Repay 500");
    } else {
        /* a menu page: the chosen group's items are buttons in the SCROLLING body (the page-level bars do not scroll) */
        if (!strcmp(page, "menu-trade")) {
            txt("TRADE (6). Items marked not built say so when pressed.");
            stub_list((const char *const[]){ "Buy/Sell", "Financing", "Private", "Other Trans", "List Futures", "Management" }, 6, "");
        } else if (!strcmp(page, "menu-other")) {
            txt("OTHER (8). Items marked not built say so when pressed.");
            btn("End Turn (advance 1 day)", "ui_advance", "1");
            stub_list((const char *const[]){ "Select Player", "Select Corp.", "Misc. Menu", "Auto", "New Game", "Back", "DB Search" }, 7, "");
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
        int n = atoi(arg), d = day_now(), k;
        if (n < 1) n = 1;
        if (n > 30) n = 30;
        snprintf(f, sizeof f, "%s/ledger.txt", PSRD);
        FILE *w = fopen(f, "a");
        if (!w) { say("could not write the ledger"); bump(); return 1; }
        for (k = 0; k < n; k++) fprintf(w, "DAY|%d|placeholder: counter only, economy not wired\n", d + k);
        fclose(w);
        char msg[160];
        snprintf(msg, sizeof msg, "%d day(s) passed, now day %d (counter only, economy not wired)", n, d + n);
        say(msg);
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
