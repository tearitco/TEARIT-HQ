/* terumon_lesson_op: teach a pet employee which words mean which harness case, then let it do the task.
 *   <lessons> <allow.pdl> teach <actor> <case> <word>...
 *   <lessons> <allow.pdl> ask <word>...
 *   <lessons> <allow.pdl> do <care ledger> <harness dir> <house> <actor> <word>...
 * Lessons are append-only rows "actor|case| word word ". Only ALLOW rows may be taught or run. A pass is a ledger row; XP comes from it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

static int name_ok(const char *s) { if (!*s || strlen(s) > 40) return 0; for (; *s; s++) if (!islower((unsigned char)*s) && !isdigit((unsigned char)*s) && *s != '_') return 0; return 1; }

static int allowed(const char *path, const char *c) {
    FILE *f = fopen(path, "r"); char l[128], n[48]; int ok = 0;
    if (!f) return 0;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "ALLOW | %47s", n) == 1 && !strcmp(n, c)) ok = 1;
    fclose(f); return ok;
}

static void words(int argc, char **argv, int from, char *out, size_t n) {
    size_t k = 1; out[0] = ' ';
    for (int i = from; i < argc; i++) {
        for (const char *p = argv[i]; *p && k + 2 < n; p++) {
            if (isalnum((unsigned char)*p)) out[k++] = (char)tolower((unsigned char)*p);
            else if (out[k - 1] != ' ') out[k++] = ' ';
        }
        if (out[k - 1] != ' ' && k + 1 < n) out[k++] = ' ';
    }
    out[k] = 0;
}

/* best case by number of goal words (3+ letters) found in its lessons; 0 = never taught */
static int pick(const char *lessons, const char *allow, const char *goal, char *best, size_t bn) {
    FILE *f = fopen(lessons, "r"); char l[600], who[64], c[48], w[400], g[400], padded[48]; int top = 0;
    if (!f) return 0;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "%63[^|]|%47[^|]|%399[^\n]", who, c, w) != 3 || !allowed(allow, c)) continue;
        int score = 0; snprintf(g, sizeof g, "%s", goal);
        for (char *t = strtok(g, " "); t; t = strtok(NULL, " ")) {
            if (strlen(t) < 3) continue;
            snprintf(padded, sizeof padded, " %.40s ", t);
            if (strstr(w, padded)) score++;
        }
        if (score > top) { top = score; snprintf(best, bn, "%s", c); }
    }
    fclose(f); return top;
}

static int run(const char *dir, const char *prog, const char *arg1, const char *arg2, char *out, size_t n) {
    int p[2], st = 0; size_t k = 0; ssize_t r; char skip[512];
    if (pipe(p)) return 0;
    pid_t pid = fork();
    if (pid == 0) {
        dup2(p[1], 1); close(p[0]); close(p[1]);
        if (chdir(dir) == 0 && nice(10) != -1) execl(prog, prog, arg1, arg2, (char *)NULL);
        _exit(127);
    }
    close(p[1]);
    while ((r = read(p[0], k + 1 < n ? out + k : skip, k + 1 < n ? n - 1 - k : sizeof skip)) > 0) if (k + 1 < n) k += (size_t)r;
    out[k] = 0; close(p[0]);
    return pid > 0 && waitpid(pid, &st, 0) == pid;
}

int main(int argc, char **argv) {
    char goal[400], c[48] = "", out[256], rel[64];
    if (argc < 5) goto usage;
    const char *lessons = argv[1], *allow = argv[2], *verb = argv[3];
    if (!strcmp(verb, "teach")) {
        if (argc < 7 || strpbrk(argv[4], "|\n")) goto usage;
        if (!name_ok(argv[5]) || !allowed(allow, argv[5])) { printf("refused: %s is not an allowed case\n", argv[5]); return 3; }
        FILE *f = fopen(lessons, "a+"); long rows = 0; int ch;
        if (!f) return 4;
        rewind(f); while ((ch = fgetc(f)) != EOF) rows += ch == '\n';
        if (rows >= 200) { fclose(f); printf("refused: 200 lessons is the cap\n"); return 3; }
        words(argc, argv, 6, goal, sizeof goal);
        fprintf(f, "%.60s|%s|%s\n", argv[4], argv[5], goal); fclose(f);
        printf("learned %s\n", argv[5]); return 0;
    }
    if (!strcmp(verb, "ask")) {
        words(argc, argv, 4, goal, sizeof goal);
        if (!pick(lessons, allow, goal, c, sizeof c)) { printf("i do not know that yet\n"); return 1; }
        printf("%s\n", c); return 0;
    }
    if (!strcmp(verb, "do") && argc >= 9 && !strpbrk(argv[7], "|\n")) {
        words(argc, argv, 8, goal, sizeof goal);
        if (!pick(lessons, allow, goal, c, sizeof c) || !name_ok(c)) { printf("i do not know that yet\n"); return 1; }
        snprintf(rel, sizeof rel, "cases/%s.pdl", c);
        run(argv[5], "./ops/+x/harness_case_op.+x", rel, argv[6], out, sizeof out);
        run(argv[5], "./ops/+x/harness_verdict_op.+x", rel, NULL, out, sizeof out);
        int pass = !strncmp(out, "VERDICT|PASS", 12);
        FILE *f = fopen(argv[4], "a");
        if (!f) return 4;
        fprintf(f, "%ld|%.60s|%s\n", (long)time(NULL), argv[7], pass ? "pass" : "fail"); fclose(f);
        printf("%s %s\n", c, pass ? "PASS" : "FAIL"); return pass ? 0 : 5;
    }
usage:
    fprintf(stderr, "usage: terumon_lesson_op <lessons> <allow.pdl> teach <actor> <case> <word>.. | ask <word>.. | do <ledger> <harness dir> <house> <actor> <word>..\n");
    return 2;
}
