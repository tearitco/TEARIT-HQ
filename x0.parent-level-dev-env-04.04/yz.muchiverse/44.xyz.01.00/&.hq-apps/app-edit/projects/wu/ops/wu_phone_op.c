/* wu_phone_op - the WU Sim +phone app (design: BOOK 16.game/PLUS-PHONE-WU-APP-DESIGN-2026-11-29.md, decision D182).
 * A THIN op: it holds NO rule of the simulation. The rules, the ledger and every RESULT row belong to the rules op @.apps/wu/ops/+x/wu_op.+x (decision D172);
 * this op (a) projects the company ledger into <instance>/.hq_manager/ui.txt for the phone window, and (b) turns each button press into ONE wu_op verb.
 * State: <instance>/wu/ledger.txt is the ONLY fact. ui.txt, last.txt, marker.txt are PROJECTIONS; page.txt and dpage.txt (the page the player looks at) are PREFERENCES that never change an outcome.
 * usage (the window's module, the harness, and every button):
 *   wu_phone_op <house> <package dir> [--once <instance>]       module launch (KHTPM_ARG3 = the instance when started by the window); --once publishes once and exits
 *   wu_phone_op ui_new|ui_restart|ui_page|ui_dpage|ui_step|ui_toggle|ui_setopt|ui_submit|ui_rescue <arg> <instance>      one button press; writes <instance>/.hq_manager/last.txt (one line, words) and appends one byte to marker.txt
 * env: WU_OP overrides the rules op path (harness), WU_STAGES overrides stages.pdl, WU_RULES is passed through to wu_op.
 * WHICH decisions are open is the rules op's (wu_op `stage`: rules.pdl STAGE rows + the `staged` option, D183); stages.pdl here only carries the label and the step size of each control.
 * Game setup (D183): before a company exists the screen is the Game setup page, built from `wu_op options`; the choices are a PREFERENCE (<instance>/wu/setup.txt) until a start button commits them as OPT rows (`wu_op new <kind> name=value ...`).
 * Exit: 0 ok, 1 refused (nothing written, last.txt says why), 2 usage or io.
 * Build: gcc -std=gnu11 -Wall -O2 -o +x/wu_phone_op.+x wu_phone_op.c */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define P 4096
#define MAXV 160
#define MAXST 48
#define ROWBUD 7   /* button rows per Decide page: a stepper is 2 rows, a switch 1; with the title, company lines, two page buttons, 'more decisions' and the message the page must fit the phone screen with every button visible (rows below the fold have NO nav number and need scrolling: found on the real window 2026-11-29) */

static char INSTD[P], HQD[P], WUD[P], LEDGER[P], HOUSED[P], PKGD[P], WUOP[P], STAGES[P];

/* ---------------- running the rules op ---------------- */
static int runv(char *const argv[], char *out, size_t cap) {
    int fd[2]; if (pipe(fd)) return -1; pid_t pid = fork(); if (pid < 0) return -1;
    if (pid == 0) { close(fd[0]); dup2(fd[1], 1); dup2(fd[1], 2); close(fd[1]); execv(argv[0], argv); _exit(127); }
    close(fd[1]); size_t n = 0; ssize_t r; while (n + 1 < cap && (r = read(fd[0], out + n, cap - 1 - n)) > 0) n += (size_t)r;
    out[n] = 0; close(fd[0]); int st = 0; waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int wuv(char *const extra[], int ne, const char *verb, char *out, size_t cap) {   /* wu_op <ledger> <verb> <extra...> */
    char *av[24]; int k = 0; av[k++] = WUOP; av[k++] = LEDGER; av[k++] = (char *)verb; for (int i = 0; i < ne && k < 22; i++) av[k++] = extra[i]; av[k] = NULL; return runv(av, out, cap);
}
static int wu(const char *verb, const char *a, const char *b, char *out, size_t cap) {
    char *ex[2]; int n = 0; if (a) ex[n++] = (char *)a; if (b) ex[n++] = (char *)b; return wuv(ex, n, verb, out, cap);
}

/* ---------------- status of the company (parsed text of `wu_op status`) ---------------- */
static struct { char k[32]; char v[48]; } KV[MAXV]; static int NKV;
static const char *get(const char *k) { for (int i = 0; i < NKV; i++) if (!strcmp(KV[i].k, k)) return KV[i].v; return NULL; }
static double getd(const char *k) { const char *v = get(k); return v ? atof(v) : 0; }
static void load_open(void);
static int load_status(void) {
    load_open();
    static char out[16384]; NKV = 0; if (wu("status", NULL, NULL, out, sizeof out) != 0) return 0;
    for (char *t = strtok(out, " \n"); t && NKV < MAXV; t = strtok(NULL, " \n")) { char *e = strchr(t, '='); if (!e || e == t) continue; *e = 0;
        snprintf(KV[NKV].k, sizeof KV[NKV].k, "%s", t); snprintf(KV[NKV].v, sizeof KV[NKV].v, "%s", e + 1); NKV++; }
    return get("quarter") != NULL;
}

/* ---------------- the decision table (stages.pdl) ---------------- */
typedef struct { char key[24]; char label[72]; double step, mn, mx; int toggle; } Stage;
static Stage ST[MAXST]; static int NST;
static void load_stages(void) {
    FILE *f = fopen(STAGES, "r"); char ln[512]; NST = 0; if (!f) return;
    while (fgets(ln, sizeof ln, f) && NST < MAXST) {
        if (strncmp(ln, "STAGE", 5)) continue; ln[strcspn(ln, "\r\n")] = 0; char *fld[7]; int n = 0; char *s = ln;
        while (n < 7) { fld[n++] = s; char *b = strchr(s, '|'); if (!b) break; *b = 0; s = b + 1; }
        if (n < 7) continue; for (int i = 0; i < 7; i++) { while (*fld[i] == ' ') fld[i]++; char *e = fld[i] + strlen(fld[i]); while (e > fld[i] && e[-1] == ' ') *--e = 0; }
        Stage *g = &ST[NST++]; snprintf(g->key, sizeof g->key, "%s", fld[1]); snprintf(g->label, sizeof g->label, "%s", fld[2]);
        g->step = atof(fld[3]); g->mn = atof(fld[4]); g->mx = atof(fld[5]); g->toggle = !strcmp(fld[6], "toggle");
    }
    fclose(f);
}
static char OPENK[4096];   /* the keys wu_op says are open this quarter, one per line, wrapped in newlines */
static void load_open(void) { static char out[4096]; OPENK[0] = 0; if (wu("stage", NULL, NULL, out, sizeof out) != 0) return; snprintf(OPENK, sizeof OPENK, "\n%s", out); }
static int is_open(const char *key) { char pat[40]; snprintf(pat, sizeof pat, "\n%s\n", key); return strstr(OPENK, pat) != NULL; }
static Stage *stage_of(const char *key, int quarter) { (void)quarter; if (!is_open(key)) return NULL; for (int i = 0; i < NST; i++) if (!strcmp(ST[i].key, key)) return &ST[i]; return NULL; }

/* ---------------- small helpers ---------------- */
static void bumpq(void) { char f[P]; snprintf(f, sizeof f, "%s/marker.txt", HQD); struct stat sb; if (!stat(f, &sb) && sb.st_size > 4096) unlink(f); FILE *m = fopen(f, "a"); if (m) { fputc('x', m); fclose(m); } }
static long msizeq(void) { char f[P]; struct stat sb; snprintf(f, sizeof f, "%s/marker.txt", HQD); return stat(f, &sb) ? 0 : (long)sb.st_size; }
static void put_file(const char *name, const char *text) { char f[P], t[P]; snprintf(f, sizeof f, "%s/%s", WUD, name); snprintf(t, sizeof t, "%s.tmp", f); FILE *w = fopen(t, "w"); if (w) { fputs(text, w); fclose(w); rename(t, f); } }
static void say(const char *text) { char f[P], t[P]; snprintf(f, sizeof f, "%s/last.txt", HQD); snprintf(t, sizeof t, "%s.tmp", f); FILE *w = fopen(t, "w"); if (w) { fputs(text, w); fclose(w); rename(t, f); } }
static void read_small(const char *name, char *out, size_t cap, const char *dflt) { char f[P]; snprintf(f, sizeof f, "%s/%s", WUD, name); FILE *r = fopen(f, "r"); out[0] = 0; if (r) { if (fgets(out, (int)cap, r)) out[strcspn(out, "\r\n")] = 0; fclose(r); } if (!out[0]) snprintf(out, cap, "%s", dflt); }
static void commas(long long v, char *o, size_t cap) { char t[40]; snprintf(t, sizeof t, "%lld", v < 0 ? -v : v); char r[64]; int n = (int)strlen(t), j = 0; if (v < 0) r[j++] = '-'; for (int i = 0; i < n; i++) { if (i && (n - i) % 3 == 0) r[j++] = ','; r[j++] = t[i]; } r[j] = 0; snprintf(o, cap, "%s", r); }
static const char *PAGES[] = { "start", "decide", "check", "results", "rescue", "help" };
static const char *PTITLE[] = { "Start", "Decide", "Check and submit", "Results", "Rescue lab", "Help" };
static int page_ok(int i) { if (i == 4) { const char *k = get("kind"); return k && !strcmp(k, "q6"); } return 1; }
static int page_idx(const char *n) { for (int i = 0; i < 6; i++) if (!strcmp(PAGES[i], n)) return i; return 0; }
static int step_page(int i, int dir) { for (int k = 0; k < 6; k++) { i = (i + dir + 6) % 6; if (page_ok(i)) return i; } return 0; }
static int have_ledger(void) { return !access(LEDGER, F_OK); }

/* ---------------- the projection ---------------- */
static char UI[32768]; static int UN; static int NI, NA;
static void info(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void info(const char *fmt, ...) { char t[300]; va_list ap; va_start(ap, fmt); vsnprintf(t, sizeof t, fmt, ap); va_end(ap);
    UN += snprintf(UI + UN, sizeof UI - UN, "i_%d_text=%s\n", NI++, t); }
static void act(const char *label, const char *verb, const char *arg) { UN += snprintf(UI + UN, sizeof UI - UN, "a_%d_label=  %s  \na_%d_verb=%s\na_%d_arg=%s\n", NA, label, NA, verb, NA, arg); NA++; }

static int pref_book(const char *house, char *out, size_t cap) { char f[P], ln[300]; snprintf(f, sizeof f, "%s/&.hq-apps/plus-phone/phone_prefs.pdl", house); FILE *fp = fopen(f, "r"); out[0] = 0; while (fp && fgets(ln, sizeof ln, fp)) if (!strncmp(ln, "BOOK", 4)) { char *b = strchr(ln, '|'); if (b) { b++; while (*b == ' ') b++; b[strcspn(b, "\r\n")] = 0; snprintf(out, cap, "%s", b); } } if (fp) fclose(fp); return out[0] != 0; }
/* STOPGAP (copy of stock-x's book_vars; remove when phone_projector publishes the phone bar's book:page variables): the pages of the phone's top bar. */
static void book_vars(const char *page) {
    char b[80] = "", un[80] = "", ln[300]; if (!HOUSED[0] || !pref_book(HOUSED, b, sizeof b)) snprintf(b, sizeof b, "phone"); UN += snprintf(UI + UN, sizeof UI - UN, "book_label=%s\npage_label=%s\n", b, page);
    { char sf[P]; snprintf(sf, sizeof sf, "%s/#.desktop/strip_ui.txt", HOUSED); FILE *pf = HOUSED[0] ? fopen(sf, "r") : NULL; if (pf) { while (fgets(ln, sizeof ln, pf)) if (!strncmp(ln, "username=", 9)) { ln[strcspn(ln, "\r\n")] = 0; snprintf(un, sizeof un, "%s", ln + 9); break; } fclose(pf); } if (!un[0]) snprintf(un, sizeof un, "home"); }
    char ad[P]; snprintf(ad, sizeof ad, "%s/&.hq-apps/plus-phone/apps", HOUSED); UN += snprintf(UI + UN, sizeof UI - UN, "pg_0_label=%s\npg_0_act='%s/&.hq-apps/plus-phone/ops/+x/phone_op.+x' 'home' '%s'\n", un, HOUSED, INSTD); int k = 1;
    DIR *dp = HOUSED[0] ? opendir(ad) : NULL; if (dp) { struct dirent *e; while ((e = readdir(dp)) && k < 12) { if (e->d_name[0] == '.') continue; char mf[P]; snprintf(mf, sizeof mf, "%s/%s/manifest.pdl", ad, e->d_name); if (access(mf, R_OK)) continue;
        UN += snprintf(UI + UN, sizeof UI - UN, "pg_%d_label=%s\npg_%d_act='%s/&.hq-apps/plus-phone/ops/+x/phone_op.+x' 'open' '%s' '%s'\n", k, e->d_name, k, HOUSED, INSTD, e->d_name); k++; } closedir(dp); }
    UN += snprintf(UI + UN, sizeof UI - UN, "n_pages=%d\n", k);
}
static int history(char lines[][160], int max) {   /* newest first, from the RESULT rows of the ledger */
    static char all[64][160]; int n = 0; FILE *f = fopen(LEDGER, "r"); char ln[400]; while (f && fgets(ln, sizeof ln, f)) if (!strncmp(ln, "RESULT|", 7) && n < 64) { ln[strcspn(ln, "\r\n")] = 0; long q, uq, ug; long long rev, ni, cash, tp;
        if (sscanf(ln, "RESULT|%ld|%ld|%ld|%lld|%lld|%lld|%lld", &q, &uq, &ug, &rev, &ni, &cash, &tp) == 7) { char a[24], b[24], c[24]; commas(rev, a, sizeof a); commas(ni, b, sizeof b); commas(cash, c, sizeof c); snprintf(all[n++], 160, "Q%ld  bikes %ld+%ld  revenue %s  income %s  cash %s  score %lld.%06lld", q, uq, ug, a, b, c, tp / 1000000, tp % 1000000); } }
    if (f) fclose(f); int m = 0; for (int i = n - 1; i >= 0 && m < max; i--) snprintf(lines[m++], 160, "%s", all[i]); return m;
}
static void result_words(const char *row, char *out, size_t cap) {
    long q, uq, ug; long long rev, ni, cash, tp; if (sscanf(row, "RESULT|%ld|%ld|%ld|%lld|%lld|%lld|%lld", &q, &uq, &ug, &rev, &ni, &cash, &tp) != 7) { snprintf(out, cap, "%s", row); return; }
    char a[24], b[24], c[24]; commas(rev, a, sizeof a); commas(ni, b, sizeof b); commas(cash, c, sizeof c); snprintf(out, cap, "Quarter %ld done: sold %ld + %ld bikes, revenue %s, net income %s, cash %s.", q, uq, ug, a, b, c);
}
/* ---- the game setup preference: <instance>/wu/setup.txt, lines name=value; read ONLY to build the setup page and the start command, never as a game fact ---- */
static double setup_get(const char *name, double dflt) { char f[P], ln[200]; snprintf(f, sizeof f, "%s/setup.txt", WUD); FILE *r = fopen(f, "r"); double v = dflt; size_t nl = strlen(name); while (r && fgets(ln, sizeof ln, r)) if (!strncmp(ln, name, nl) && ln[nl] == '=') v = atof(ln + nl + 1); if (r) fclose(r); return v; }
static void setup_put(const char *name, double v) { char f[P], t[P], all[2048] = "", ln[200]; snprintf(f, sizeof f, "%s/setup.txt", WUD); FILE *r = fopen(f, "r"); size_t nl = strlen(name); while (r && fgets(ln, sizeof ln, r)) if (!(!strncmp(ln, name, nl) && ln[nl] == '=') && strlen(all) + strlen(ln) < sizeof all - 1) strcat(all, ln); if (r) fclose(r); snprintf(ln, sizeof ln, "%s=%.10g\n", name, v); if (strlen(all) + strlen(ln) < sizeof all - 1) strcat(all, ln); snprintf(t, sizeof t, "%s.tmp", f); FILE *w = fopen(t, "w"); if (w) { fputs(all, w); fclose(w); rename(t, f); } }
static int options_list(char names[][24], double def[], double mn[], double mx[], double step[], char labels[][120], int max) {   /* from `wu_op options` (defaults when there is no game) */
    static char out[4096]; int n = 0; if (wu("options", NULL, NULL, out, sizeof out) != 0) return 0;
    for (char *ln = strtok(out, "\n"); ln && n < max; ln = strtok(NULL, "\n")) { char *f[7]; int k = 0; char *p = ln; while (k < 7) { f[k++] = p; char *b = strchr(p, '|'); if (!b) break; *b = 0; p = b + 1; } if (k < 7) continue;
        snprintf(names[n], 24, "%s", f[0]); def[n] = atof(f[1]); mn[n] = atof(f[3]); mx[n] = atof(f[4]); step[n] = atof(f[5]); snprintf(labels[n], 120, "%s", f[6]); n++; }
    return n;
}
static void publish(void) {
    NI = NA = 0; UN = 0; UI[0] = 0; static char old[32768]; char t[200], lastmsg[300];
    UN += snprintf(UI + UN, sizeof UI - UN, "window_title=WU Sim\n"); book_vars("wu");
    { char f[P]; snprintf(f, sizeof f, "%s/last.txt", HQD); FILE *r = fopen(f, "r"); lastmsg[0] = 0; if (r) { if (fgets(lastmsg, sizeof lastmsg, r)) lastmsg[strcspn(lastmsg, "\r\n")] = 0; fclose(r); } }
    if (!have_ledger()) {
        UN += snprintf(UI + UN, sizeof UI - UN, "page_title=Game setup\n"); info("Choose how this game works. These are fixed once you start."); info("More options will be added here.");
        { char nm[16][24], lb[16][120]; double df[16], mn[16], mx[16], st[16]; int no = options_list(nm, df, mn, mx, st, lb, 16);
          for (int i = 0; i < no; i++) { double v = setup_get(nm[i], df[i]); char row[200], arg[64];
              if (mn[i] == 0 && mx[i] == 1) { snprintf(row, sizeof row, "[%s] %s", v != 0 ? "x" : " ", lb[i]); act(row, "ui_setopt", nm[i]); }
              else { char vv[24]; snprintf(vv, sizeof vv, "%.10g", v); snprintf(row, sizeof row, "- %s (%s)", lb[i], vv); snprintf(arg, sizeof arg, "%s:-1", nm[i]); act(row, "ui_setopt", arg); snprintf(row, sizeof row, "+ %s (%s)", lb[i], vv); snprintf(arg, sizeof arg, "%s:+1", nm[i]); act(row, "ui_setopt", arg); } } }
        act("start: new company", "ui_new", "new"); act("start: the finished company (rescue it)", "ui_new", "q6");
    } else {
        char chk[600]; int vrc = wu("verify", NULL, NULL, chk, sizeof chk);
        if (vrc != 0) { UN += snprintf(UI + UN, sizeof UI - UN, "page_title=WU Sim\n"); info("This ledger does not replay."); info("It was edited, so nothing is shown from it."); info("%.100s", chk); act("start over (the old file is kept)", "ui_restart", "-"); }
        else if (!load_status()) { UN += snprintf(UI + UN, sizeof UI - UN, "page_title=WU Sim\n"); info("The company could not be read."); act("start over (the old file is kept)", "ui_restart", "-"); }
        else {
            int q = (int)getd("quarter"); char pg[40]; read_small("page.txt", pg, sizeof pg, "start"); int pi = page_idx(pg); if (!page_ok(pi)) pi = 0;
            char cash[24], cd[24]; commas((long long)llround(getd("cash")), cash, sizeof cash); commas((long long)llround(getd("cd")), cd, sizeof cd);
            UN += snprintf(UI + UN, sizeof UI - UN, "page_title=%s\n", PTITLE[pi]);
            snprintf(t, sizeof t, "%s, quarter %d", !strcmp(get("kind"), "q6") ? "O-Qarbon" : "Your company", q); info("%s", t); snprintf(t, sizeof t, "Cash %s   CD %s", cash, cd); info("%s", t);
            int oq = get("opt.quarters") ? (int)getd("opt.quarters") : 16, over = q > oq;   /* the game length is an OPTION of the rules op (D183), not a constant of the screen */
            if (over) info("The game is over (%d quarters). Open Results to see how it went, or start over.", oq);
            act("<< previous page", "ui_page", "prev"); { char nx[40]; snprintf(nx, sizeof nx, "%s >>", PTITLE[step_page(pi, 1)]); act(nx, "ui_page", "next"); }
            if (pi == 0) {
                info("Pages: Decide, Check and submit, Results%s, Help.", page_ok(4) ? ", Rescue lab" : "");
                if (q == 1) { info("Quarter 1 is set-up only: design a brand, schedule a store, place cash in a CD."); int brand = getd("d.dq") != 0 || getd("d.dg") != 0 || getd("bq") != 0 || getd("bg") != 0, store = 0; const char *ck[4] = { "d.c_ams", "d.c_nyc", "d.c_rio", "d.c_blr" }; for (int i = 0; i < 4; i++) store |= getd(ck[i]) != 0;
                    info("[%s] a brand is designed", brand ? "x" : " "); info("[%s] a store is scheduled", store ? "x" : " "); info("[%s] cash is in a CD", (getd("d.cd") > 0 || getd("cd") > 0) ? "x" : " "); }
                else if (q <= 6 && !strcmp(get("kind"), "new")) info("Quarter %d: set prices, advertising and sales people, then check and submit.", q);
                act("start over (the old file is kept)", "ui_restart", "-");
            } else if (over && (pi == 1 || pi == 2)) {   /* game over: no decision or submit buttons that can only be refused (found by the coverage walk 2026-11-29: 1,549 refused presses) */
                info("Nothing more to decide: the game is over."); act("start over (the old file is kept)", "ui_restart", "-");
            } else if (pi == 1) {
                int ndec = 0; Stage *rows[MAXST]; for (int i = 0; i < NST; i++) if (is_open(ST[i].key)) { if (ST[i].toggle && (!strcmp(ST[i].key, "dq") && getd("bq") != 0)) continue; if (ST[i].toggle && (!strcmp(ST[i].key, "dg") && getd("bg") != 0)) continue; rows[ndec++] = &ST[i]; }
                int pst[MAXST + 2], npg = 0; { int acc = 0; pst[0] = 0; npg = 1; for (int i = 0; i < ndec; i++) { int need = rows[i]->toggle ? 1 : 2; if (acc + need > ROWBUD) { pst[npg++] = i; acc = 0; } acc += need; } pst[npg] = ndec; }
                char dp[16]; read_small("dpage.txt", dp, sizeof dp, "0"); int d = atoi(dp); if (d < 0 || d >= npg) d = 0;
                info("Decisions for quarter %d  (page %d of %d)", q, d + 1, npg);
                for (int i = pst[d]; i < pst[d + 1]; i++) { Stage *g = rows[i]; char key[40], arg[64], lb[160]; snprintf(key, sizeof key, "d.%s", g->key); double v = getd(key);
                    if (g->toggle) { snprintf(lb, sizeof lb, "[%s] %s", v != 0 ? "x" : " ", g->label); act(lb, "ui_toggle", g->key); }
                    else { char vv[32]; snprintf(vv, sizeof vv, "%.10g", v); snprintf(lb, sizeof lb, "- %s (%s)", g->label, vv); snprintf(arg, sizeof arg, "%s:-1", g->key); act(lb, "ui_step", arg); snprintf(lb, sizeof lb, "+ %s (%s)", g->label, vv); snprintf(arg, sizeof arg, "%s:+1", g->key); act(lb, "ui_step", arg); } }
                if (npg > 1) act("more decisions >>", "ui_dpage", "next");
            } else if (pi == 2) {
                static char pf[4096]; wu("proforma", NULL, NULL, pf, sizeof pf); char *l2 = strchr(pf, '\n'); char *l3 = l2 ? strchr(l2 + 1, '\n') : NULL; if (l2) *l2 = 0; if (l3) *l3 = 0;
                { char *p = pf; double uq = 0, ug = 0, rev = 0, ni = 0, cs = 0; char *x; if ((x = strstr(p, "uq="))) uq = atof(x + 3); if ((x = strstr(p, "ug="))) ug = atof(x + 3); if ((x = strstr(p, "revenue="))) rev = atof(x + 8); if ((x = strstr(p, "ni="))) ni = atof(x + 3); if ((x = strstr(p, "cash="))) cs = atof(x + 5);
                  char a[24], b[24], c[24]; commas((long long)rev, a, sizeof a); commas((long long)ni, b, sizeof b); commas((long long)cs, c, sizeof c); info("If you submit now: sold %.0f + %.0f bikes, revenue %s, net income %s, cash %s.", uq, ug, a, b, c); }
                if (l2 && (q >= 3 || !strcmp(get("kind"), "q6"))) { /* the scorecard opens in quarter 3; on the phone it is COMPACT (the total and the three weakest of ten) so the submit button stays on the screen */ static const char *nm[10] = { "Financial", "Market", "Marketing", "Investment in future", "Wealth", "Human resources", "Asset management", "Manufacturing", "Financial risk", "Reputation" }; static const char *ks[10] = { "financial=", "market=", "marketing=", "future=", "wealth=", "hr=", "asset=", "mfg=", "risk=", "reputation=" }; char *s2 = l2 + 1; char *x = strstr(s2, "tp="); double iv[10]; int have = 0; for (int i = 0; i < 10; i++) { char key[40]; snprintf(key, sizeof key, " %s", ks[i]); char *y = strstr(s2, key); iv[i] = y ? atof(y + strlen(key)) : 1e9; if (y) have++; }
                    if (x) { char w3[200] = ""; int used[10] = {0}; for (int k = 0; k < 3 && have; k++) { int bi = -1; for (int i = 0; i < 10; i++) if (!used[i] && iv[i] < 1e8 && (bi < 0 || iv[i] < iv[bi])) bi = i; if (bi < 0) break; used[bi] = 1; char t[60]; snprintf(t, sizeof t, "%s%s %.2f", k ? ", " : "", nm[bi], iv[bi]); if (strlen(w3) + strlen(t) < sizeof w3 - 1) strcat(w3, t); } info("Total Performance %.4f. Weakest: %s.", atof(x + 3), w3); } }
                { static char pf2[4096]; wu("proforma", NULL, NULL, pf2, sizeof pf2); char *m = strstr(pf2, "must fix: "); if (m) { m += 10; m[strcspn(m, "\r\n")] = 0; info("MUST FIX: %.150s", m); } else info("Nothing to fix. Ready to submit."); }
                { char lb[60]; snprintf(lb, sizeof lb, "submit quarter %d", q); act(lb, "ui_submit", "-"); }
            } else if (pi == 3) {
                static char hl[16][160]; int m = history(hl, 3); if (!m) info("No quarter has been played yet."); for (int i = 0; i < m; i++) info("%s", hl[i]); if (m >= 3) info("(last three quarters; the ledger has all)");
                if (over) act("start over (the old file is kept)", "ui_restart", "-");
            } else if (pi == 4) {
                if (over) { info("The game is over: no plan can be run now."); act("start over (the old file is kept)", "ui_restart", "-"); } else {
                info("Run ONE quarter of a plan on the finished company. Compare the results quarter by quarter."); act("plan A: do nothing", "ui_rescue", "hold"); act("plan B: post-mortem advice (cut marketing)", "ui_rescue", "pm"); act("plan C: right-size capacity only", "ui_rescue", "size");
                act("plan D: right-size and grow marketing", "ui_rescue", "grow"); act("plan F: the rivals' way", "ui_rescue", "big"); }
            } else {
                info("The ledger is your save: it is plain rows, and nothing else holds the game."); info("Verify replays every row from the rules and refuses an edited one."); info("Demand is an assumption (every other number is read from the school reports or fitted); see the web copy."); info("Web copy: jbro885wgu.github.io/wu-sim");
            }
        }
    }
    /* the message of the last button goes BELOW the buttons (its own repeat in the screen): a message that appears or wraps can never move a button (found on the real window 2026-11-29) */
    UN += snprintf(UI + UN, sizeof UI - UN, "m_0_text=%s\nn_m=1\nn_i=%d\nn_a=%d\n", lastmsg[0] ? lastmsg : " ", NI, NA);
    char uf[P], tf[P]; snprintf(uf, sizeof uf, "%s/ui.txt", HQD); FILE *fp = fopen(uf, "r"); old[0] = 0; if (fp) { size_t r = fread(old, 1, sizeof old - 1, fp); old[r] = 0; fclose(fp); }
    if (strcmp(old, UI)) { snprintf(tf, sizeof tf, "%s/ui.txt.tmp", HQD); fp = fopen(tf, "w"); if (fp) { fputs(UI, fp); fclose(fp); rename(tf, uf); } }
}

/* ---------------- one button = one rules-op verb ---------------- */
static int do_decide(const char *key, double v, const char *words) {
    char vv[40], out[600]; snprintf(vv, sizeof vv, "%.10g", v); int rc = wu("decide", key, vv, out, sizeof out); if (rc != 0) { char m[700]; out[strcspn(out, "\r\n")] = 0; snprintf(m, sizeof m, "Not accepted: %.200s", out); say(m); return 1; } say(words); return 0;
}
static int ui_verb(const char *v, const char *arg, const char *inst) {
    (void)inst;
    char out[4096], msg[700];
    if (!strcmp(v, "ui_new")) {
        if (have_ledger()) { say("A company already exists. Use start over first (your old game is kept)."); return 1; }
        mkdir(WUD, 0755); if (strcmp(arg, "new") && strcmp(arg, "q6")) { say("Unknown company kind."); return 1; } char nm[16][24], lb[16][120]; double df[16], mn[16], mx[16], st[16]; int no = options_list(nm, df, mn, mx, st, lb, 16); char optarg[16][60]; char *ex[18]; int ne = 0; ex[ne++] = (char *)arg;
        for (int i = 0; i < no; i++) { double sv = setup_get(nm[i], df[i]); if (sv != df[i]) { snprintf(optarg[i], sizeof optarg[i], "%s=%.10g", nm[i], sv); ex[ne++] = optarg[i]; } }   /* the preference becomes ledger rows here, and only here */
        int rc = wuv(ex, ne, "new", out, sizeof out); if (rc) { say("Could not start the company."); return 1; }
        say(!strcmp(arg, "q6") ? "The finished O-Qarbon company is ready at quarter 7. Try to rescue it." : "A new company has started."); put_file("page.txt", "start"); return 0;
    }
    if (!strcmp(v, "ui_setopt")) {   /* arg = name (a switch) or name:+1 / name:-1 (a stepper); touches setup.txt only, never the ledger */
        if (have_ledger()) { say("The game has begun; its options are fixed."); return 1; }
        char nm[16][24], lb[16][120]; double df[16], mn[16], mx[16], st[16]; int no = options_list(nm, df, mn, mx, st, lb, 16); char key[40]; snprintf(key, sizeof key, "%s", arg); int dir = 0; char *co = strchr(key, ':'); if (co) { *co = 0; dir = atoi(co + 1); }
        for (int i = 0; i < no; i++) if (!strcmp(nm[i], key)) { double cur = setup_get(key, df[i]), nv;
            if (mn[i] == 0 && mx[i] == 1) nv = cur != 0 ? 0 : 1; else { nv = cur + dir * st[i]; if (nv < mn[i]) nv = mn[i]; if (nv > mx[i]) nv = mx[i]; }
            setup_put(key, nv); char short_lb[120]; snprintf(short_lb, sizeof short_lb, "%s", lb[i]); { char *par = strstr(short_lb, " ("); if (par) *par = 0; }   /* the label without its parenthesis: a message must never be cut mid-word (the film showed 'off = e is now 0') */
            char m[200]; snprintf(m, sizeof m, "%s is now %.10g.", short_lb, nv); say(m); return 0; }
        say("Unknown option."); return 1;
    }
    if (!strcmp(v, "ui_restart")) {
        if (!have_ledger()) { say("There is no company to start over."); return 1; } char to[P]; int n = 1; do { snprintf(to, sizeof to, "%s/ledger-prev-%d.txt", WUD, n++); } while (!access(to, F_OK) && n < 1000);
        if (rename(LEDGER, to)) { say("Could not archive the old game."); return 1; } put_file("page.txt", "start"); put_file("dpage.txt", "0"); say("The old game was kept as a file. Start a new company."); return 0;
    }
    if (!strcmp(v, "ui_page")) { char pg[40]; read_small("page.txt", pg, sizeof pg, "start"); int i = page_idx(pg); load_status(); i = strcmp(arg, "prev") ? step_page(i, 1) : step_page(i, -1); put_file("page.txt", PAGES[i]); put_file("dpage.txt", "0"); say(""); return 0; }
    if (!strcmp(v, "ui_dpage")) { char dp[16]; read_small("dpage.txt", dp, sizeof dp, "0"); int d = atoi(dp) + 1; char t[16]; snprintf(t, sizeof t, "%d", d > 20 ? 0 : d); put_file("dpage.txt", t); say(""); return 0; }
    if (!have_ledger()) { say("There is no company yet."); return 1; }
    if (!load_status()) { say("The ledger does not replay; nothing was written."); return 1; } int q = (int)getd("quarter");
    if (!strcmp(v, "ui_step") || !strcmp(v, "ui_toggle")) {
        char key[40] = ""; int dir = 0; snprintf(key, sizeof key, "%s", arg); char *c = strchr(key, ':'); if (c) { *c = 0; dir = atoi(c + 1); }
        Stage *g = stage_of(key, q); if (!g) { snprintf(msg, sizeof msg, "%s is not open in quarter %d.", key, q); say(msg); return 1; }
        char dk[48]; snprintf(dk, sizeof dk, "d.%s", key); double cur = getd(dk);
        if (!strcmp(v, "ui_toggle")) { if (!g->toggle) { say("That is a step control, not a switch."); return 1; } return do_decide(key, cur != 0 ? 0 : 1, cur != 0 ? "Removed from this quarter's decisions." : "Added to this quarter's decisions."); }
        if (g->toggle || !dir) { say("That is a switch, not a step control."); return 1; } double nv = cur + (dir > 0 ? g->step : -g->step); if (nv < g->mn) nv = g->mn; if (nv > g->mx) nv = g->mx;
        snprintf(msg, sizeof msg, "%s is now %.10g.", g->label, nv); return do_decide(key, nv, msg);
    }
    if (!strcmp(v, "ui_submit")) {
        int rc = wu("submit", NULL, NULL, out, sizeof out); out[strcspn(out, "\r\n")] = 0;
        if (rc != 0) { snprintf(msg, sizeof msg, "Cannot submit: %.200s", !strncmp(out, "refused: ", 9) ? out + 9 : out); say(msg); return 1; }
        result_words(out, msg, sizeof msg); say(msg); put_file("page.txt", "results"); put_file("dpage.txt", "0"); return 0;
    }
    if (!strcmp(v, "ui_rescue")) {
        if (strcmp(get("kind"), "q6")) { say("The rescue lab is for the finished company."); return 1; }
        int rc = wu("rescue", arg, "1", out, sizeof out); char *nl = strchr(out, '\n'); if (nl) *nl = 0; if (rc != 0) { snprintf(msg, sizeof msg, "Plan not run: %.200s", !strncmp(out, "refused: ", 9) ? out + 9 : out); say(msg); return 1; }
        char w[600]; result_words(out, w, sizeof w); snprintf(msg, sizeof msg, "Plan %s. %s", arg, w); say(msg); put_file("page.txt", "results"); return 0;
    }
    say("Unknown action."); return 2;
}

/* ---------------- setup, module, main ---------------- */
static void ui_set(const char *inst) {
    snprintf(INSTD, sizeof INSTD, "%s", inst); const char *h = strstr(inst, "/&.hq-apps/plus-phone/instances/"); if (h) snprintf(HOUSED, sizeof HOUSED, "%.*s", (int)(h - inst), inst);
    snprintf(HQD, sizeof HQD, "%s/.hq_manager", inst); mkdir(HQD, 0755); snprintf(WUD, sizeof WUD, "%s/wu", inst); mkdir(WUD, 0755); snprintf(LEDGER, sizeof LEDGER, "%s/ledger.txt", WUD);
}
static void find_paths(void) {
    char self[P]; ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1); if (n < 0) n = 0; self[n] = 0; char *sl = strrchr(self, '/'); if (sl) *sl = 0;    /* .../apps/wu/ops/+x */
    snprintf(PKGD, sizeof PKGD, "%s/../..", self);
    const char *e = getenv("WU_STAGES"); if (e && e[0]) snprintf(STAGES, sizeof STAGES, "%s", e); else snprintf(STAGES, sizeof STAGES, "%s/stages.pdl", PKGD);
    e = getenv("WU_OP"); if (e && e[0]) snprintf(WUOP, sizeof WUOP, "%s", e);
    else { const char *k = strstr(self, "/&.hq-apps/");   /* the installed copy (plus-phone/apps/wu) and the app-edit project (app-edit/projects/wu) are both under the house */ char house[P] = ""; if (k) snprintf(house, sizeof house, "%.*s", (int)(k - self), self); snprintf(WUOP, sizeof WUOP, "%s/@.apps/wu/ops/+x/wu_op.+x", house); }
}
static int module_main(const char *inst, int once) {
    ui_set(inst); find_paths(); load_stages(); if (once) { publish(); return 0; }
    pid_t pp = getppid(); long seen = -1; time_t last = 0;
    for (;;) { if (getppid() != pp) return 0; long m = msizeq(); time_t now = time(NULL); if (m != seen || now - last >= 5) { load_stages(); publish(); seen = m; last = now; } usleep(200000); }
}
int main(int argc, char **argv) {
    const char *ki = getenv("KHTPM_ARG3");
    if (argc >= 3 && argv[1][0] == '/' && argv[2][0] == '/') {      /* module launch: <house> <package dir>; a verb never starts with a slash */
        if (argc >= 5 && !strcmp(argv[3], "--once")) return module_main(argv[4], 1);
        if (!ki || !ki[0]) { fprintf(stderr, "wu_phone_op: no KHTPM_ARG3\n"); return 2; } return module_main(ki, 0);
    }
    if (argc >= 4 && !strncmp(argv[1], "ui_", 3)) { ui_set(argv[3]); find_paths(); load_stages();
        { char lp[P]; snprintf(lp, sizeof lp, "%s/lastpress.txt", HQD); FILE *w = fopen(lp, "w"); if (w) { fprintf(w, "%s:%s\n", argv[1], argv[2]); fclose(w); } }   /* a projection: WHICH button the app executed last (a coverage walk on the real window checks its press landed on the intended button) */
        int rc = ui_verb(argv[1], argv[2], argv[3]); bumpq(); return rc; }
    fprintf(stderr, "usage: wu_phone_op <house> <pkg> [--once <inst>] | ui_<verb> <arg> <instance>\n"); return 2;
}
