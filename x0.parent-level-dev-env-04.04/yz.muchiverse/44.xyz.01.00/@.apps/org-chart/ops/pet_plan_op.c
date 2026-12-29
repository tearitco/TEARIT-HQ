/* pet_plan_op <plan> next <lessons> <lesson_op> <allow> | done <n> <actor> <proof> | add <actor> <text>
 * The plan file is append-only and the only state: "PHASE|n|actor|text" and "DONE|n|actor|proof".
 * next = the first phase with no DONE and the tool to try first; with none left, ask Selah. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define MAXP 200
static char text[MAXP + 1][300]; static int done[MAXP + 1], top;

static void load(const char *path) {
    FILE *f = fopen(path, "r"); char l[512], who[64], t[300]; int n;
    if (!f) return;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "PHASE|%d|%63[^|]|%299[^\n]", &n, who, t) == 3 && n > 0 && n <= MAXP) { snprintf(text[n], sizeof text[n], "%s", t); if (n > top) top = n; }
        else if (sscanf(l, "DONE|%d|%63[^|]|%299[^\n]", &n, who, t) == 3 && n > 0 && n <= MAXP) done[n] = 1;
    }
    fclose(f);
}

int main(int argc, char **argv) {
    if (argc < 3) goto usage;
    const char *verb = argv[2];
    load(argv[1]);
    if (!strcmp(verb, "add") && argc == 5 && !strpbrk(argv[3], "|\n") && !strchr(argv[4], '\n')) {
        if (top >= MAXP) { printf("refused: the plan is full\n"); return 3; }
        FILE *f = fopen(argv[1], "a");
        if (!f) return 4;
        fprintf(f, "PHASE|%d|%.60s|%.290s\n", top + 1, argv[3], argv[4]); fclose(f); printf("added phase %d\n", top + 1); return 0;
    }
    if (!strcmp(verb, "done") && argc == 6 && !strpbrk(argv[4], "|\n") && !strchr(argv[5], '\n')) {
        int n = atoi(argv[3]);
        if (n < 1 || n > top || !text[n][0] || done[n] || strlen(argv[5]) < 8) { printf("refused: need an open phase and a proof (a test name or a file)\n"); return 3; }
        FILE *f = fopen(argv[1], "a");
        if (!f) return 4;
        fprintf(f, "DONE|%d|%.60s|%.200s\n", n, argv[4], argv[5]); fclose(f); printf("phase %d done\n", n); return 0;
    }
    if (!strcmp(verb, "next") && argc == 6) {
        int n = 1; while (n <= top && (!text[n][0] || done[n])) n++;
        if (n > top) { printf("NO PHASES LEFT: ask Selah for more phases\n"); return 1; }
        int p[2], st = 0; char tool[64] = "";
        if (pipe(p)) return 4;
        pid_t pid = fork();
        if (pid == 0) { dup2(p[1], 1); close(p[0]); close(p[1]); execl(argv[4], argv[4], argv[3], argv[5], "ask", text[n], (char *)NULL); _exit(127); }
        close(p[1]); ssize_t r = read(p[0], tool, sizeof tool - 1); close(p[0]); waitpid(pid, &st, 0);
        printf("PHASE %d: %s\n", n, text[n]);
        if (r > 0 && WIFEXITED(st) && WEXITSTATUS(st) == 0) { tool[strcspn(tool, "\n")] = 0; printf("TRY THE TOOL FIRST: %s\n", tool); }
        else printf("NO TOOL KNOWN: search the harness bank; if none fits, give it to a soldier, then teach it to me\n");
        return 0;
    }
usage:
    fprintf(stderr, "usage: pet_plan_op <plan> next <lessons> <lesson_op> <allow> | done <n> <actor> <proof> | add <actor> <text>\n");
    return 2;
}
