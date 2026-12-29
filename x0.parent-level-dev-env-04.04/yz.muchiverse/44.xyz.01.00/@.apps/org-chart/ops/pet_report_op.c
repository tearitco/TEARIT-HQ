/* pet_report_op - a pet report that is an EVENT (data) with an owner that can be traded.
 *   pet_report_op <house> <event.pdl> <data_dir> owner
 *   pet_report_op <house> <event.pdl> <data_dir> heard <words...>   prints "owner|voice|line" (exit 0), or nothing (exit 1) when no HEARD word was said
 *   pet_report_op <house> <event.pdl> <data_dir> give <from> <to>   appends "epoch|event|give|from|to"; refused (exit 3) unless <from> owns it and <data_dir>/<to>.ledger exists
 * <data_dir> holds <pet>.ledger, <pet>.status and events.ledger (the only authority on who owns an event).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/pet_report_op.+x ops/pet_report_op.c */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
static char ev[48], owner[48], voice[48], say[400], heard[400], phrase[120], opens[16];
static char sound[48];  /* SOUND name: <data>/../sounds/<name>.ogg is played before the line is handed on (a recording kept outside the repo) */
static char ping_file[200], ping_text[300];  /* PING | orders file | words: whoever looks after the pet is told whenever it is mentioned or wants something; $WORKERS = env PET_WORKERS */
static char sayfile[64];    /* SAYFILE name: the words are <data>/<name>, written by another op, instead of SAY */
static int maxwords;      /* MAXWORDS n: a call counts only when the whole line is short, so talk that merely mentions the word does not (0 = any length) */
static int name_ok(const char *s) { if (!*s || strlen(s) > 40) return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_') return 0; return 1; }
static void load(const char *pdl) {
    FILE *f = fopen(pdl, "r"); char l[600]; if (!f) exit(2);
    while (fgets(l, sizeof l, f)) {
        char *bar = strchr(l, '|'), k[16]; if (l[0] == '#' || !bar || sscanf(l, "%15s", k) != 1) continue;
        char *v = bar + 1; while (*v == ' ') v++; v[strcspn(v, "\r\n")] = 0;
        if (!strcmp(k, "EVENT")) snprintf(ev, sizeof ev, "%.40s", v); else if (!strcmp(k, "OWNER")) snprintf(owner, sizeof owner, "%.40s", v);
        else if (!strcmp(k, "VOICE")) snprintf(voice, sizeof voice, "%.40s", v); else if (!strcmp(k, "SAY")) snprintf(say, sizeof say, "%.399s", v); else if (!strcmp(k, "HEARD")) snprintf(heard, sizeof heard, " %.396s ", v);
        else if (!strcmp(k, "SOUND")) snprintf(sound, sizeof sound, "%.40s", v); else if (!strcmp(k, "PING")) { char *bar = strchr(v, '|'); if (bar) { *bar++ = 0; while (*bar == ' ') bar++; for (char *e = v + strlen(v); e > v && e[-1] == ' ';) *--e = 0; snprintf(ping_file, sizeof ping_file, "%.190s", v); snprintf(ping_text, sizeof ping_text, "%.290s", bar); ping_text[strcspn(ping_text, "\r\n")] = 0; } }
        else if (!strcmp(k, "SAYFILE")) snprintf(sayfile, sizeof sayfile, "%.60s", v); else if (!strcmp(k, "MAXWORDS")) maxwords = atoi(v); else if (!strcmp(k, "PHRASE")) snprintf(phrase, sizeof phrase, "%.100s", v); else if (!strcmp(k, "OPEN")) snprintf(opens, sizeof opens, "%.12s", v);
    }
    fclose(f); if (!name_ok(ev) || !name_ok(owner) || (!say[0] && !sayfile[0])) exit(2);
}
static void replay(const char *data) {
    char p[4200], l[200], e[48], from[48], to[48]; long t; snprintf(p, sizeof p, "%s/events.ledger", data); FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "%ld|%40[^|]|give|%40[^|]|%40[^|\n]", &t, e, from, to) == 4 && !strcmp(e, ev) && !strcmp(from, owner) && name_ok(to)) snprintf(owner, sizeof owner, "%s", to);
    fclose(f);
}
static int said(int n, char **w) {
    for (int i = 0; i < n; i++) { const char *s = w[i]; while (*s) { char word[42] = " "; int k = 1;
        while (*s && !isalpha((unsigned char)*s)) s++;
        while (isalpha((unsigned char)*s)) { if (k < 40) word[k++] = (char)tolower((unsigned char)*s); s++; }
        word[k] = ' '; word[k + 1] = 0; if (k > 1 && strstr(heard, word)) return 1; } }
    return 0;
}
/* PHRASE is heard only as whole words in a row */
static int phrased(int n, char **w) {
    char t[2000] = " "; size_t o = 1; if (!phrase[0]) return 0;
    for (int i = 0; i < n; i++) for (const char *s = w[i]; ; s++) { if (isalpha((unsigned char)*s)) { if (o < sizeof t - 3) t[o++] = (char)tolower((unsigned char)*s); } else { if (t[o - 1] != ' ') t[o++] = ' '; if (!*s) break; } }
    t[o] = 0; char want[124]; snprintf(want, sizeof want, " %s ", phrase); return strstr(t, want) != NULL;
}
static int nwords(int n, char **w) { int c = 0; for (int i = 0; i < n; i++) for (const char *s = w[i]; *s; s++) if (!isspace((unsigned char)*s) && (s == w[i] || isspace((unsigned char)s[-1]))) c++; return c; }
/* one line per pet in the carer's orders file, replaced each time, so it never grows */
static void ping(const char *why) {
    const char *w = getenv("PET_WORKERS"); if (!w || !*w || strncmp(ping_file, "$WORKERS/", 9) || strstr(ping_file, "..")) return;
    char path[4200], tmp[4300], mark[80], l[4096]; snprintf(path, sizeof path, "%s/%s", w, ping_file + 9); snprintf(tmp, sizeof tmp, "%s.ping.tmp", path); snprintf(mark, sizeof mark, "Pet ping (%s):", owner);
    FILE *f = fopen(path, "r"), *o = fopen(tmp, "w"); if (!f || !o) { if (f) fclose(f); if (o) fclose(o); return; }
    while (fgets(l, sizeof l, f)) if (strncmp(l, mark, strlen(mark))) { fputs(l, o); if (!strchr(l, '\n')) fputc('\n', o); }
    fprintf(o, "%s %s %s (%ld)\n", mark, why, ping_text, (long)time(NULL));
    fclose(f); if (!fclose(o)) rename(tmp, path);
}
static void status(const char *house, const char *data, char *out, size_t cap) {
    char op[4200], care[4200], stages[4200], led[4200]; int fd[2]; out[0] = 0;
    snprintf(op, sizeof op, "%s/@.apps/org-chart/ops/+x/terumon_care_op.+x", house); snprintf(care, sizeof care, "%s/@.apps/org-chart/pets/care.pdl", house);
    snprintf(stages, sizeof stages, "%s/@.apps/0_the_title_screen/terumon.pdl", house); snprintf(led, sizeof led, "%s/%s.ledger", data, owner);
    if (access(led, R_OK) || pipe(fd)) return;
    pid_t k = fork(); if (k == 0) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); execl(op, op, care, stages, led, "status", (char *)NULL); _exit(127); }
    close(fd[1]); ssize_t n = read(fd[0], out, cap - 1); close(fd[0]); if (k > 0) waitpid(k, NULL, 0); out[n > 0 ? n : 0] = 0;
}
static void field(const char *s, const char *key, char *out, size_t cap) {
    char want[24]; snprintf(want, sizeof want, "%s=", key); const char *p = strstr(s, want); out[0] = 0;
    if (p) { p += strlen(want); size_t n = strcspn(p, " \n"); snprintf(out, cap, "%.*s", (int)n, p); }
}
int main(int argc, char **argv) {
    if (argc < 5) return 2;
    const char *house = argv[1], *data = argv[3], *verb = argv[4]; load(argv[2]); replay(data);
    if (!strcmp(verb, "owner")) { puts(owner); return 0; }
    if (!strcmp(verb, "give") && argc == 7) {
        char p[4200]; snprintf(p, sizeof p, "%s/%.40s.ledger", data, argv[6]);
        if (strcmp(argv[5], owner) || !name_ok(argv[6]) || !strcmp(argv[6], owner) || access(p, R_OK)) { puts("refused"); return 3; }
        snprintf(p, sizeof p, "%s/events.ledger", data); FILE *f = fopen(p, "a"); if (!f) return 3;
        fprintf(f, "%ld|%s|give|%s|%s\n", (long)time(NULL), ev, owner, argv[6]); fclose(f); printf("%s now belongs to %s\n", ev, argv[6]); return 0;
    }
    if (!strcmp(verb, "ping") && argc >= 6) { ping(argv[5]); return 0; }
    if (strcmp(verb, "heard") || (!said(argc - 5, argv + 5) && !phrased(argc - 5, argv + 5)) || (maxwords > 0 && nwords(argc - 5, argv + 5) > maxwords)) return 1;
    ping("Mentioned by voice.");
    if (!strcmp(opens, "menu")) { char rq[4200]; snprintf(rq, sizeof rq, "%s/menu_request.txt", data); FILE *m = fopen(rq, "w"); if (m) { fprintf(m, "%s\n", owner); fclose(m); } }
    if (sayfile[0]) { if (strchr(sayfile, '/')) return 2; char sp[4200], t[900] = ""; snprintf(sp, sizeof sp, "%s/%s", data, sayfile); FILE *sf = fopen(sp, "r"); if (sf) { if (!fgets(t, sizeof t, sf)) t[0] = 0; fclose(sf); } t[strcspn(t, "\r\n")] = 0; if (!t[0]) return 2; printf("%s|%s|%s\n", owner, voice, t); return 0; }
    char s[400], p[4200], last[200] = "", did[24], line[900]; status(house, data, s, sizeof s); if (!s[0]) return 2;
    snprintf(p, sizeof p, "%s/%s.status", data, owner); FILE *f = fopen(p, "r"); if (f) { if (!fgets(last, sizeof last, f)) last[0] = 0; fclose(f); }
    field(last, "did", did, sizeof did);
    char name[48]; snprintf(name, sizeof name, "%s", owner); name[0] = (char)toupper((unsigned char)name[0]);
    size_t o = 0;
    for (const char *c = say; *c && o + 60 < sizeof line;) {
        const char *end = *c == '{' ? strchr(c, '}') : NULL;
        if (!end || end - c > 20) { line[o++] = *c++; continue; }
        char key[24], v[48]; snprintf(key, sizeof key, "%.*s", (int)(end - c - 1), c + 1);
        if (!strcmp(key, "name")) snprintf(v, sizeof v, "%s", name);
        else if (!strcmp(key, "did")) snprintf(v, sizeof v, "%s", did[0] && strcmp(did, "-") ? did : "nothing");
        else { field(s, key, v, sizeof v); if (!strcmp(v, "-")) snprintf(v, sizeof v, "nothing"); }
        o += (size_t)snprintf(line + o, sizeof line - o, "%s", v); c = end + 1;
    }
    line[o] = 0;
    if (sound[0] && name_ok(sound)) { snprintf(p, sizeof p, "%s/../sounds/%s.ogg", data, sound); if (!access(p, R_OK)) { pid_t k = fork(); if (k == 0) { execlp("timeout", "timeout", "6", "paplay", p, (char *)NULL); _exit(127); } if (k > 0) waitpid(k, NULL, 0); } }
    printf("%s|%s|%s\n", owner, voice, line); return 0;
}
