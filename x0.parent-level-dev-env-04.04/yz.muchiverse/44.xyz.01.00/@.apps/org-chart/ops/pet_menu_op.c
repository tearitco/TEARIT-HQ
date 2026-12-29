/* pet_menu_op - the rows a pet adds to its in-game menu, and what a click on them does.
 *   pet_menu_op <house> <data_dir> <pet> rows              "TEXT|words" and "ITEM|label|verb arg" lines: care stats, Feed/Clean/Train, then this pet's commands (pets/commands.pdl), most used first
 *   pet_menu_op <house> <data_dir> <pet> do feed|clean|train   one care verb through terumon_care_op, actor jb
 *   pet_menu_op <house> <data_dir> <pet> run <case>        run a harness case LISTED for this pet (niced), note it in commands.ledger, say the verdict
 *   pet_menu_op <house> <data_dir> <pet> want <n>          append the n-th WANT row to wishes.log for the Boss
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/pet_menu_op.+x ops/pet_menu_op.c */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
static const char *H, *D, *PET;
static int name_ok(const char *s) { if (!*s || strlen(s) > 40) return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_') return 0; return 1; }
static void run(char *const av[], char *out, size_t cap) {
    int fd[2]; if (out) out[0] = 0; if (pipe(fd)) return; pid_t k = fork();
    if (k == 0) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); execv(av[0], av); _exit(127); }
    close(fd[1]); size_t n = 0; char b[512]; ssize_t r;
    while ((r = read(fd[0], b, sizeof b)) > 0) if (out) { size_t take = (size_t)r; if (n + take >= cap) take = cap - 1 - n; memcpy(out + n, b, take); n += take; out[n] = 0; }
    close(fd[0]); if (k > 0) waitpid(k, NULL, 0);
}
static void care(const char *verb, char *out, size_t cap) {
    char op[4200], pdl[4200], st[4200], led[4200];
    snprintf(op, sizeof op, "%s/@.apps/org-chart/ops/+x/terumon_care_op.+x", H); snprintf(pdl, sizeof pdl, "%s/@.apps/org-chart/pets/care.pdl", H);
    snprintf(st, sizeof st, "%s/@.apps/0_the_title_screen/terumon.pdl", H); snprintf(led, sizeof led, "%s/%s.ledger", D, PET);
    char *av[] = { op, pdl, st, led, (char *)verb, "jb", NULL }; run(av, out, cap);
}
static void say(const char *text) {
    char ev[4200], l[200], voice[48] = "duckling-voice"; snprintf(ev, sizeof ev, "%s/@.apps/org-chart/pets/events/%s.pdl", H, PET); FILE *f = fopen(ev, "r");      /* the pet's own voice */
    while (f && fgets(l, sizeof l, f)) if (sscanf(l, "VOICE | %47s", voice) == 1) break;
    if (f) fclose(f);
    char op[4200]; snprintf(op, sizeof op, "%s/&.widgits/listener/ops/+x/voice_say.+x", H);
    char *av[] = { op, "--fast", "--as", (char *)PET, "--voice", voice, "--lead-ms", "300", "--max-chars", "300", "--text", (char *)text, NULL }; run(av, NULL, 0);
}
typedef struct { char label[80], arg[48]; int want, uses; } Cmd;
static int commands(Cmd *c, int max) {
    char p[4200], l[300]; snprintf(p, sizeof p, "%s/@.apps/org-chart/pets/commands.pdl", H); FILE *f = fopen(p, "r"); int n = 0, w = 0; if (!f) return 0;
    while (n < max && fgets(l, sizeof l, f)) {
        char kind[8], pet[48], label[80], arg[48] = ""; if (l[0] == '#') continue;
        if (sscanf(l, "%7s | %47s | %79[^|\n] | %47s", kind, pet, label, arg) < 3 || strcmp(pet, PET)) continue;
        for (char *e = label + strlen(label); e > label && e[-1] == ' ';) *--e = 0;
        memset(&c[n], 0, sizeof c[n]); snprintf(c[n].label, sizeof c[n].label, "%s", label); c[n].want = !strcmp(kind, "WANT");
        if (c[n].want) snprintf(c[n].arg, sizeof c[n].arg, "%d", ++w); else if (name_ok(arg)) snprintf(c[n].arg, sizeof c[n].arg, "%s", arg); else continue;
        n++;
    }
    fclose(f);
    snprintf(p, sizeof p, "%s/commands.ledger", D); f = fopen(p, "r");
    while (f && fgets(l, sizeof l, f)) { char pet[48], cs[48]; if (sscanf(l, "%*[^|]|%47[^|]|%47[^|]", pet, cs) == 2 && !strcmp(pet, PET)) for (int i = 0; i < n; i++) if (!c[i].want && !strcmp(c[i].arg, cs)) c[i].uses++; }
    if (f) fclose(f);
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && !c[j].want && c[j].uses > c[j - 1].uses; j--) { Cmd t = c[j]; c[j] = c[j - 1]; c[j - 1] = t; }
    return n;
}
static void note(const char *file, const char *a, const char *b) { char p[4200]; snprintf(p, sizeof p, "%s/%s", D, file); FILE *f = fopen(p, "a"); if (f) { fprintf(f, "%ld|%s|%s|%s\n", (long)time(NULL), PET, a, b); fclose(f); } }
int main(int argc, char **argv) {
    if (argc < 5) return 2;
    H = argv[1]; D = argv[2]; PET = argv[3]; if (!name_ok(PET)) return 2;
    const char *v = argv[4]; Cmd c[24]; char s[600];
    if (!strcmp(v, "rows")) {
        care("status", s, sizeof s); int lv = 0, xp = 0, hu = 0, wa = 0; const char *q;
        if ((q = strstr(s, "level="))) lv = atoi(q + 6);
        if ((q = strstr(s, "xp="))) xp = atoi(q + 3);
        if ((q = strstr(s, "hunger="))) hu = atoi(q + 7);
        if ((q = strstr(s, "waste="))) wa = atoi(q + 6);
        printf("TEXT|Level %d  XP %d\nTEXT|Hunger %d  Mess %d\nITEM|Feed|do feed\nITEM|Clean|do clean\nITEM|Train|do train\n", lv, xp, hu, wa);
        int n = commands(c, 24); for (int i = 0; i < n; i++) printf("ITEM|%s%s|%s %s\n", c[i].want ? "Build: " : "", c[i].label, c[i].want ? "want" : "run", c[i].arg);
        return 0;
    }
    if (argc < 6) return 2;
    const char *a = argv[5];
    if (!strcmp(v, "do") && (!strcmp(a, "feed") || !strcmp(a, "clean") || !strcmp(a, "train"))) { care(a, s, sizeof s); return 0; }
    int n = commands(c, 24);
    for (int i = 0; i < n; i++) {
        if (strcmp(c[i].arg, a)) continue;
        if (!strcmp(v, "want") && c[i].want) { note("wishes.log", "want", c[i].label); say("I wrote that down for the Boss."); return 0; }
        if (!strcmp(v, "run") && !c[i].want) {
            char op[4200], vop[4200], cs[4200], out[600], line[300];
            snprintf(op, sizeof op, "%s/&.widgits/_shared-lib/harness/ops/+x/harness_case_op.+x", H); snprintf(vop, sizeof vop, "%s/&.widgits/_shared-lib/harness/ops/+x/harness_verdict_op.+x", H);
            snprintf(cs, sizeof cs, "%s/&.widgits/_shared-lib/harness/cases/%s.pdl", H, a);
            char *r[] = { "/usr/bin/nice", "-n", "15", op, cs, (char *)H, NULL }; run(r, NULL, 0); char *w[] = { vop, cs, NULL }; run(w, out, sizeof out);
            int pass = strstr(out, "VERDICT|PASS") != NULL; note("commands.ledger", a, pass ? "pass" : "fail");
            snprintf(line, sizeof line, "Woof. %s: %s.", c[i].label, pass ? "passed" : "failed"); say(line); printf("%s\n", pass ? "pass" : "fail"); return pass ? 0 : 1;
        }
    }
    return 3;
}
