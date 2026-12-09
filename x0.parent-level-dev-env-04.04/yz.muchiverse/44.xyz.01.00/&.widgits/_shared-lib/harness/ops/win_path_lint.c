#define _GNU_SOURCE
/* win_path_lint - FAIL when a tracked path cannot be checked out on Windows (owner 2026-12-06: "a few critical in-house path names can't be imported on Windows").
 *   win_path_lint <repo_root> [max_len]       (max_len default 240; whole repo-relative path, bytes)
 * Lists every TRACKED path (git ls-files -s -z, fork/exec, no shell) and prints one line per problem:
 *   BAD_CHAR <path>      a component has one of < > : " | ? * \ or a control char (incl. newline) (backslash is a separator on Windows)
 *   TRAIL <path>         a component ends with a dot or a space
 *   RESERVED <path>      a component's stem (text before the first dot) is con prn aux nul com1-9 lpt1-9 (any case)
 *   COLLIDE <a> <b>      two paths equal when ASCII-lowercased (a case-insensitive file system keeps only one)
 *   TOO_LONG <path>      longer than max_len bytes
 *   SYMLINK <path>       a tracked entry of mode 120000 (owner: no symlinks in code, D202; core.symlinks=false turns it into a text file on Windows; a link belongs in a TEST only, created at run time)
 * `$ & @ # + ~ ! %` and non-ASCII (emoji) are legal on NTFS and are NOT flagged. Last line: paths=N bad=B. Exit 0 = clean, 1 = problems, 2 = usage / git failed.
 * Not checked: Unicode case folding, 8.3 aliases. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/wait.h>
typedef struct { const char *p; char *lo; } Ent;
static int cmp(const void *a, const void *b) { return strcmp(((const Ent *)a)->lo, ((const Ent *)b)->lo); }
static int reserved(const char *c, size_t n) {
    char s[16]; size_t k = 0; while (k < n && c[k] != '.' && k < 15) { s[k] = (char)tolower((unsigned char)c[k]); k++; }
    if (k < n && c[k] != '.') return 0;
    s[k] = 0;
    if (!strcmp(s, "con") || !strcmp(s, "prn") || !strcmp(s, "aux") || !strcmp(s, "nul")) return 1;
    if (k == 4 && (!strncmp(s, "com", 3) || !strncmp(s, "lpt", 3)) && s[3] >= '1' && s[3] <= '9') return 1;
    return 0;
}
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: win_path_lint <repo_root> [max_len]\n"); return 2; }
    size_t maxlen = argc > 2 ? (size_t)atoi(argv[2]) : 240;
    int pfd[2]; if (pipe(pfd)) return 2; pid_t pid = fork(); if (pid < 0) return 2;
    if (pid == 0) { dup2(pfd[1], 1); close(pfd[0]); close(pfd[1]); execlp("git", "git", "-C", argv[1], "ls-files", "-s", "-z", (char *)NULL); _exit(127); }
    close(pfd[1]); size_t cap = 1 << 24, n = 0; char *buf = malloc(cap); ssize_t r;
    while ((r = read(pfd[0], buf + n, cap - 1 - n)) > 0) { n += (size_t)r; if (n + 1 >= cap) { cap *= 2; buf = realloc(buf, cap); } }
    buf[n] = 0; close(pfd[0]);
    int st = 0; waitpid(pid, &st, 0); if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) { fprintf(stderr, "win_path_lint: git ls-files failed\n"); return 2; }
    size_t cnt = 0; for (size_t i = 0; i < n; i += strlen(buf + i) + 1) cnt++;
    Ent *e = calloc(cnt + 1, sizeof *e); size_t k = 0; int bad = 0;
    for (size_t i = 0; i < n; i += strlen(buf + i) + 1) {
        const char *ent = buf + i, *tab = strchr(ent, '\t'); const char *p = tab ? tab + 1 : ent; size_t L = strlen(p); e[k].p = p; e[k].lo = strdup(p);
        if (!strncmp(ent, "120000 ", 7)) { printf("SYMLINK %s\n", p); bad++; }
        for (char *q = e[k].lo; *q; q++) { *q = (char)tolower((unsigned char)*q); }
        k++;
        int c_bad = 0, c_trail = 0, c_res = 0; size_t s = 0;
        for (size_t j = 0; j <= L; j++) {
            unsigned char ch = (unsigned char)p[j];
            if (ch && ch != '/') { if (ch < 32 || strchr("<>:\"|?*\\", ch)) c_bad = 1; continue; }
            size_t cl = j - s; if (cl) { if (p[j - 1] == '.' || p[j - 1] == ' ') c_trail = 1; if (reserved(p + s, cl)) c_res = 1; } s = j + 1;
        }
        if (c_bad) { printf("BAD_CHAR %s\n", p); bad++; }
        if (c_trail) { printf("TRAIL %s\n", p); bad++; }
        if (c_res) { printf("RESERVED %s\n", p); bad++; }
        if (L > maxlen) { printf("TOO_LONG %s\n", p); bad++; }
    }
    qsort(e, cnt, sizeof *e, cmp);
    for (size_t i = 1; i < cnt; i++) if (!strcmp(e[i - 1].lo, e[i].lo)) { printf("COLLIDE %s %s\n", e[i - 1].p, e[i].p); bad++; }
    printf("paths=%zu bad=%d\n", cnt, bad);
    return bad ? 1 : 0;
}
