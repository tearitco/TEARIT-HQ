/* title_menu (2026-12-13): the START SCREEN as a nav-numbered choice popup: list the OPTION rows, let the picker choose one, then run the chosen verb of title_op.
 *   title_menu <app_dir> show | choices <out_file> | pick <N> | hook <book> <page> <feed_file>   (hook+pick added 2026-12-13, written by hand: the free-worker job failed, no output from 4 models)
 * DATA <app_dir>/options.pdl (" | " separated, '#' comments, other rows ignored): OPTION | id | LABEL | action   (action is a verb, optionally followed by one argument word)
 * CHOICES writes OBJECT | label=<LABEL> | action=<action, first space as :> lines in file order and prints choices=<n>.
 * SHOW writes choices to /tmp/title_menu_<pid>.txt, runs the picker ($TITLE_PICKER, else <app_dir>/../../&.widgits/tile-picker/ops/+x/khtpm_show_choices.+x) with <app_dir> and that file, reads its token (empty = CANCELLED), prints PICKED <verb> <arg>, then runs <app_dir>/ops/+x/title_op.+x <app_dir> <verb> [<arg>] (new_clone with no arg uses Clone).
 * Exit: 0 ok, 2 usage / missing options.pdl / no OPTION row, 3 picker cannot be run; show otherwise returns the title_op exit code.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/title_menu.+x ops/title_menu.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define MAXO 128
static struct { char label[256], action[256]; } opt[MAXO]; static int nopt;
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ' || *b == '\t') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int has_quote(const char *s) { return strchr(s, '\'') != NULL; }
static int write_choices(const char *app_dir, const char *out) {
    char p[3100], ln[2048]; snprintf(p, sizeof p, "%s/options.pdl", app_dir); FILE *f = fopen(p, "r"); if (!f) return -1;
    nopt = 0;
    while (fgets(ln, sizeof ln, f)) { char *g[4]; int k = 0; char *c = ln; while (k < 4) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (!g[0][0] || g[0][0] == '#') continue;
        if (!strcmp(g[0], "OPTION") && k >= 4 && nopt < MAXO) { snprintf(opt[nopt].label, sizeof opt[nopt].label, "%s", g[2]); snprintf(opt[nopt].action, sizeof opt[nopt].action, "%s", g[3]); nopt++; } }
    fclose(f); if (!nopt) return -1;
    FILE *o = fopen(out, "w"); if (!o) return -1;
    for (int i = 0; i < nopt; i++) { char act[256]; snprintf(act, sizeof act, "%s", opt[i].action); char *sp = strchr(act, ' '); if (sp) *sp = ':'; fprintf(o, "OBJECT | label=%s | action=%s\n", opt[i].label, act); }
    if (fclose(o)) return -1;
    return nopt; }
static int picker_runnable(const char *picker) { if (!strchr(picker, '/')) return 1; struct stat st; if (stat(picker, &st) || !S_ISREG(st.st_mode)) return 0; return access(picker, X_OK) == 0; }
static int do_show(const char *app_dir) {
    char tmp[64]; snprintf(tmp, sizeof tmp, "/tmp/title_menu_%ld.txt", (long)getpid());
    if (write_choices(app_dir, tmp) < 0) { fprintf(stderr, "title_menu: no options\n"); unlink(tmp); return 2; }
    char defpick[3400]; const char *picker = getenv("TITLE_PICKER");
    if (!picker) { snprintf(defpick, sizeof defpick, "%s/../../&.widgits/tile-picker/ops/+x/khtpm_show_choices.+x", app_dir); picker = defpick; }
    if (has_quote(picker) || has_quote(app_dir) || has_quote(tmp) || !picker_runnable(picker)) { fprintf(stderr, "title_menu: cannot run picker\n"); unlink(tmp); return 3; }
    char cmd[7200]; int cn = snprintf(cmd, sizeof cmd, "'%s' '%s' '%s'", picker, app_dir, tmp); if (cn < 0 || (size_t)cn >= sizeof cmd) { unlink(tmp); return 3; }
    FILE *pp = popen(cmd, "r"); if (!pp) { fprintf(stderr, "title_menu: cannot run picker\n"); unlink(tmp); return 3; }
    char tok[201]; size_t got = fread(tok, 1, 200, pp); tok[got] = 0; int pst = pclose(pp);
    trim(tok);
    if (!tok[0]) { unlink(tmp); if (pst != -1 && WIFEXITED(pst) && (WEXITSTATUS(pst) == 126 || WEXITSTATUS(pst) == 127)) { fprintf(stderr, "title_menu: cannot run picker\n"); return 3; } if (pst != -1 && WIFSIGNALED(pst)) { fprintf(stderr, "title_menu: cannot run picker\n"); return 3; } printf("CANCELLED\n"); return 0; }
    char *colon = strchr(tok, ':'); if (colon) *colon = ' ';
    char *verb = tok, *arg = NULL; char *sp = strchr(tok, ' '); if (sp) { *sp = 0; arg = sp + 1; while (*arg == ' ') arg++; if (!*arg) arg = NULL; }
    printf("PICKED %s %s\n", verb, arg ? arg : "-"); fflush(stdout);
    const char *rarg = arg; if (!rarg && !strcmp(verb, "new_clone")) rarg = "Clone";
    char bin[3400]; snprintf(bin, sizeof bin, "%s/ops/+x/title_op.+x", app_dir);
    if (has_quote(bin) || has_quote(verb) || (rarg && has_quote(rarg))) { unlink(tmp); return 3; }
    char cmd2[7200]; int cn2 = rarg ? snprintf(cmd2, sizeof cmd2, "'%s' '%s' '%s' '%s'", bin, app_dir, verb, rarg) : snprintf(cmd2, sizeof cmd2, "'%s' '%s' '%s'", bin, app_dir, verb);
    if (cn2 < 0 || (size_t)cn2 >= sizeof cmd2) { unlink(tmp); return 3; }
    FILE *tp = popen(cmd2, "r"); if (!tp) { unlink(tmp); return 3; }
    char buf[1024]; size_t rd; while ((rd = fread(buf, 1, sizeof buf, tp)) > 0) fwrite(buf, 1, rd, stdout);
    int tst = pclose(tp); unlink(tmp);
    if (tst == -1) return 3;
    if (WIFEXITED(tst)) return WEXITSTATUS(tst);
    if (WIFSIGNALED(tst)) return 128 + WTERMSIG(tst);
    return 3; }
/* GOTO: after a verb succeeds, switch the editor to the page named by a "GOTO | verb | page" row of options.pdl (what the page dropdown does). Silent when there is no row or no live board session. */
static void goto_page(const char *app_dir, const char *page);
static void goto_after(const char *app_dir, const char *verb) {
    char p[3400], ln[1024], page[128] = "";
    snprintf(p, sizeof p, "%s/options.pdl", app_dir); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) { char *g[3]; int k = 0; char *c = ln; while (k < 3) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } if (k < 3) continue; for (int i = 0; i < k; i++) trim(g[i]);
        if (!strcmp(g[0], "GOTO") && !strcmp(g[1], verb)) { snprintf(page, sizeof page, "%s", g[2]); break; } }
    fclose(f); if (!page[0]) return;
    goto_page(app_dir, page); }
/* switch the editor to <page> (the second half of goto_after, split 2026-12-15 so LOAD CLONE can use it with the page the loaded clone was saved on) */
static void goto_page(const char *app_dir, const char *page) {
    char ln[1024], house[3400], ui[3600], sess[3400] = ""; FILE *f;
    snprintf(house, sizeof house, "%s", app_dir); char *at = strstr(house, "/@.apps/"); if (!at) return; *at = 0;
    snprintf(ui, sizeof ui, "%s/@.apps/rpg-edit-hq/board/state/ui.txt", house); f = fopen(ui, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "bv_session=", 11)) { snprintf(sess, sizeof sess, "%s", ln + 11); sess[strcspn(sess, "\r\n")] = 0; break; }
    fclose(f); if (!sess[0] || has_quote(sess) || has_quote(house) || has_quote(page)) return;
    char cmd[8000]; snprintf(cmd, sizeof cmd, "sh '%s/@.apps/piececraft-hq/ops/pchq_board_action.sh' '%s' desk '%s' >/dev/null 2>&1", house, sess, page);
    if (system(cmd) == 0) printf("GOTO %s\n", page); }
/* CUTSCENE: after a verb and its GOTO, play the scene named by a "CUTSCENE | verb | scene" row of options.pdl through ops/+x/cut_op.+x (writes step 1 into the editor's layout feed). Silent when there is no row, no cut_op or no editor. */
static void cutscene_after(const char *app_dir, const char *verb) {
    char p[3400], ln[1024], scene[128] = "", ui[3600], house[3400], feed[3600], cmd[8000];
    snprintf(p, sizeof p, "%s/options.pdl", app_dir); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(ln, sizeof ln, f)) { char *g[3]; int k = 0; char *c = ln; while (k < 3) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } if (k < 3) continue; for (int i = 0; i < k; i++) trim(g[i]);
        if (!strcmp(g[0], "CUTSCENE") && !strcmp(g[1], verb)) { snprintf(scene, sizeof scene, "%s", g[2]); break; } }
    fclose(f); if (!scene[0]) return;
    snprintf(house, sizeof house, "%s", app_dir); char *at = strstr(house, "/@.apps/"); if (!at) return; *at = 0;
    snprintf(ui, sizeof ui, "%s/@.apps/rpg-edit-hq/board/state/ui.txt", house); if (access(ui, R_OK)) return;
    snprintf(feed, sizeof feed, "%s/@.apps/rpg-edit-hq/state/layout_ui.txt", house);
    if (has_quote(app_dir) || has_quote(scene) || has_quote(feed)) return;
    snprintf(cmd, sizeof cmd, "( sleep 3; '%s/ops/+x/cut_op.+x' '%s' show '%s' 1 '%s' ) >/dev/null 2>&1 &", app_dir, app_dir, scene, feed);
    char bin[3500]; snprintf(bin, sizeof bin, "%s/ops/+x/cut_op.+x", app_dir); if (access(bin, X_OK)) return;
    if (system(cmd) == 0) printf("CUTSCENE %s\n", scene); }
/* run title_op <verb> [arg]; stdout into out; returns the exit code (3 on failure to start). The ids come from the ledger, but are quote-checked anyway. */
static int op_run(const char *app_dir, const char *verb, const char *arg, char *out, size_t cap) {
    char cmd[7200]; out[0] = 0;
    if (has_quote(app_dir) || has_quote(verb) || (arg && has_quote(arg))) return 3;
    int cn = arg ? snprintf(cmd, sizeof cmd, "'%s/ops/+x/title_op.+x' '%s' '%s' '%s' 2>/dev/null", app_dir, app_dir, verb, arg) : snprintf(cmd, sizeof cmd, "'%s/ops/+x/title_op.+x' '%s' '%s' 2>/dev/null", app_dir, app_dir, verb);
    if (cn < 0 || (size_t)cn >= sizeof cmd) return 3;
    FILE *p = popen(cmd, "r"); if (!p) return 3; size_t n = fread(out, 1, cap - 1, p); out[n] = 0; int st = pclose(p); return WIFEXITED(st) ? WEXITSTATUS(st) : 3; }
/* LOAD CLONE (2026-12-15, owner: "load clone isn't loading our old clone"). The old `load` verb only PRINTED the clone list to nobody. Now: list the living clones
 * (title_op load), let the picker choose one (rows "OBJECT | label=... | action=pick:<id>", same picker as the start screen), activate it (title_op pick <id>, a ledger
 * row), read where it was saved (title_op where) and switch the editor to that page. One clone = no picker, it loads at once. Cancel = nothing changes. */
static int load_flow(const char *app_dir) {
    char list[4096], ids[16][32], names[16][64]; int n = 0;
    if (op_run(app_dir, "load", NULL, list, sizeof list) != 0) return 3;
    for (char *ln = strtok(list, "\n"); ln && n < 16; ln = strtok(NULL, "\n")) { char id[32], nm[64]; if (sscanf(ln, "%31s %63s", id, nm) == 2) { snprintf(ids[n], sizeof ids[n], "%s", id); snprintf(names[n], sizeof names[n], "%s", nm); n++; } }
    if (!n) { printf("no clones yet: choose NEW CLONE first\n"); return 0; }
    char want[32]; snprintf(want, sizeof want, "%s", ids[0]);
    if (n > 1) {
        char tmp[64]; snprintf(tmp, sizeof tmp, "/tmp/title_menu_load_%ld.txt", (long)getpid()); FILE *o = fopen(tmp, "w"); if (!o) return 3;
        for (int i = 0; i < n; i++) fprintf(o, "OBJECT | label=%s (%s) | action=pick:%s\n", names[i], ids[i], ids[i]);
        if (fclose(o)) return 3;
        char defpick[3400]; const char *picker = getenv("TITLE_PICKER");
        if (!picker) { snprintf(defpick, sizeof defpick, "%s/../../&.widgits/tile-picker/ops/+x/khtpm_show_choices.+x", app_dir); picker = defpick; }
        if (has_quote(picker) || has_quote(tmp) || !picker_runnable(picker)) { unlink(tmp); fprintf(stderr, "title_menu: cannot run picker\n"); return 3; }
        char cmd[7200]; int cn = snprintf(cmd, sizeof cmd, "'%s' '%s' '%s'", picker, app_dir, tmp); if (cn < 0 || (size_t)cn >= sizeof cmd) { unlink(tmp); return 3; }
        FILE *pp = popen(cmd, "r"); if (!pp) { unlink(tmp); return 3; }
        char tok[201]; size_t got = fread(tok, 1, 200, pp); tok[got] = 0; pclose(pp); unlink(tmp); trim(tok);
        if (!tok[0]) { printf("load cancelled\n"); return 0; }
        char *colon = strchr(tok, ':'); if (!colon || strncmp(tok, "pick", 4)) { printf("load cancelled\n"); return 0; }
        snprintf(want, sizeof want, "%s", colon + 1); trim(want);
        int ok = 0; for (int i = 0; i < n; i++) if (!strcmp(want, ids[i])) ok = 1; if (!ok) { fprintf(stderr, "title_menu: unknown clone '%s'\n", want); return 2; } }
    char out[1024]; int rc = op_run(app_dir, "pick", want, out, sizeof out); if (rc != 0) return rc; fputs(out, stdout);
    rc = op_run(app_dir, "where", NULL, out, sizeof out); if (rc != 0) return rc;
    char *tk[8]; int k = 0; for (char *t = strtok(out, " \n"); t && k < 8; t = strtok(NULL, " \n")) tk[k++] = t;   /* <clone> POS <x> <y> PAGE <page> */
    char page[64] = "mothra_base"; for (int q = 0; q + 1 < k; q++) if (!strcmp(tk[q], "PAGE")) snprintf(page, sizeof page, "%s", tk[q + 1]);
    printf("LOADED %s on %s\n", want, page); fflush(stdout); goto_page(app_dir, page); return 0; }
static int do_pick(const char *app_dir, int n) {
    char tmp[64]; snprintf(tmp, sizeof tmp, "/tmp/title_menu_%ld.txt", (long)getpid());
    int cnt = write_choices(app_dir, tmp); unlink(tmp);
    if (cnt < 1 || n < 1 || n > cnt) { fprintf(stderr, "title_menu: no option %d\n", n); return 2; }
    char act[256]; snprintf(act, sizeof act, "%s", opt[n - 1].action);
    char *verb = act, *arg = NULL, *sp = strchr(act, ' '); if (sp) { *sp = 0; arg = sp + 1; while (*arg == ' ') arg++; if (!*arg) arg = NULL; }
    printf("PICKED %s %s\n", verb, arg ? arg : "-"); fflush(stdout);
    if (!strcmp(verb, "load")) return load_flow(app_dir);
    const char *rarg = arg; if (!rarg && !strcmp(verb, "new_clone")) rarg = "Clone";
    char bin[3400], cmd[7200]; snprintf(bin, sizeof bin, "%s/ops/+x/title_op.+x", app_dir);
    if (has_quote(bin) || has_quote(app_dir) || has_quote(verb) || (rarg && has_quote(rarg))) return 3;
    int cn = rarg ? snprintf(cmd, sizeof cmd, "'%s' '%s' '%s' '%s'", bin, app_dir, verb, rarg) : snprintf(cmd, sizeof cmd, "'%s' '%s' '%s'", bin, app_dir, verb);
    if (cn < 0 || (size_t)cn >= sizeof cmd) return 3;
    FILE *tp = popen(cmd, "r"); if (!tp) return 3;
    char buf[1024]; size_t rd; while ((rd = fread(buf, 1, sizeof buf, tp)) > 0) fwrite(buf, 1, rd, stdout);
    int st = pclose(tp); int rc = WIFEXITED(st) ? WEXITSTATUS(st) : 3; if (rc == 0) { goto_after(app_dir, verb); cutscene_after(app_dir, verb); } return rc; }
/* hook: the editor's page_change hook. Writes the layout feed (lay_on, lay_title, n_lay, lay_N_label/act); the title page gets the options, any other page gets the off lines. */
static int do_hook(const char *app_dir, const char *book, const char *page, const char *feed) {
    if (has_quote(app_dir) || has_quote(book) || has_quote(page) || has_quote(feed) || strchr(book, '\n') || strchr(page, '\n') || strchr(feed, '\n')) { fprintf(stderr, "title_menu: bad argument\n"); return 3; }
    { FILE *cf = fopen(feed, "r"); if (cf) { char cl[256]; int cut = 0; while (fgets(cl, sizeof cl, cf)) if (!strncmp(cl, "lay_cut=1", 9)) cut = 1; fclose(cf); if (cut && !strcmp(book, "0_the_title_screen") && strcmp(page, "title")) { printf("LAYOUT kept (cutscene)\n"); return 0; } } }
    char tmp[3500]; snprintf(tmp, sizeof tmp, "%s.tmp", feed); FILE *o = fopen(tmp, "w"); if (!o) return 3;
    int on = !strcmp(book, "0_the_title_screen") && !strcmp(page, "title"), n = 0;
    if (on) { char c[64]; snprintf(c, sizeof c, "/tmp/title_menu_%ld.txt", (long)getpid()); n = write_choices(app_dir, c); unlink(c); if (n < 1) on = 0; }
    if (!on) fputs("lay_on=\nn_lay=0\n", o);
    else { fprintf(o, "lay_on=1\nlay_title=LyfeDesk\nn_lay=%d\n", n);
        for (int i = 0; i < n; i++) fprintf(o, "lay_%d_label=%s\nlay_%d_act='%s/ops/+x/title_menu.+x' '%s' pick %d\n", i, opt[i].label, i, app_dir, app_dir, i + 1); }
    if (fclose(o) || rename(tmp, feed)) return 3;
    if (on) printf("LAYOUT on %d\n", n); else printf("LAYOUT off\n");
    return 0; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: title_menu <app_dir> show|choices <out_file>\n"); return 2; }
    if (!strcmp(argv[2], "hook") && argc == 6) return do_hook(argv[1], argv[3], argv[4], argv[5]);
    if (!strcmp(argv[2], "pick") && argc >= 4)   /* the renderer appends 2 args to every action */ return do_pick(argv[1], atoi(argv[3]));
    if (!strcmp(argv[2], "choices")) { if (argc != 4) { fprintf(stderr, "usage: title_menu <app_dir> choices <out_file>\n"); return 2; }
        int n = write_choices(argv[1], argv[3]); if (n < 0) { fprintf(stderr, "title_menu: no options\n"); return 2; } printf("choices=%d\n", n); return 0; }
    if (!strcmp(argv[2], "show")) { if (argc != 3) { fprintf(stderr, "usage: title_menu <app_dir> show\n"); return 2; } return do_show(argv[1]); }
    fprintf(stderr, "usage: title_menu <app_dir> show|choices <out_file>\n"); return 2; }
