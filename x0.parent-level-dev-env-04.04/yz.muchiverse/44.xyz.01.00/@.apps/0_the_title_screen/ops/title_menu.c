/* title_menu (2026-12-13): the START SCREEN as a nav-numbered choice popup: list the OPTION rows, let the picker choose one, then run the chosen verb of title_op.
 *   title_menu <app_dir> show | title_menu <app_dir> choices <out_file>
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
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: title_menu <app_dir> show|choices <out_file>\n"); return 2; }
    if (!strcmp(argv[2], "choices")) { if (argc != 4) { fprintf(stderr, "usage: title_menu <app_dir> choices <out_file>\n"); return 2; }
        int n = write_choices(argv[1], argv[3]); if (n < 0) { fprintf(stderr, "title_menu: no options\n"); return 2; } printf("choices=%d\n", n); return 0; }
    if (!strcmp(argv[2], "show")) { if (argc != 3) { fprintf(stderr, "usage: title_menu <app_dir> show\n"); return 2; } return do_show(argv[1]); }
    fprintf(stderr, "usage: title_menu <app_dir> show|choices <out_file>\n"); return 2; }
