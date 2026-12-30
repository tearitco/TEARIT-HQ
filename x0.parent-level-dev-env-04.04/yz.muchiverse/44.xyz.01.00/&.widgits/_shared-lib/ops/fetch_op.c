/* fetch_op: find files by the words in their names (the cat helper, owner 2026-12-29: "it's just bringing me files ... doesn't need to be that smart just reuse").
 * Usage: fetch_op <words...> -- <root> [root...]     prints up to 5 lines `score|mtime|path`, most matching words first, then newest.
 * Never looks into hidden folders, symlinks or xyzfs, and never offers a file whose path looks secret (key, password, secret, recovery, wallet, token, credential). No writes.
 * Exit 0 found, 1 nothing, 2 usage. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o +x/fetch_op.+x fetch_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
static char *word[16]; static int nw; static long seen;
static struct { int score; long m; char p[4096]; } top[5]; static int nt;
static void walk(const char *dir, int depth) {
    DIR *d = opendir(dir); if (!d) return; struct dirent *e;
    while ((e = readdir(d)) && seen < 200000) {
        const char *n = e->d_name; if (n[0] == '.' || !strcmp(n, "xyzfs")) continue;
        char p[4096]; struct stat s; if (snprintf(p, sizeof p, "%s/%s", dir, n) >= (int)sizeof p || lstat(p, &s)) continue;
        static const char *no[] = { "key", "passw", "secret", "recovery", "wallet", "token", "credential", ".env" }; int bad = 0; for (int i = 0; i < 8; i++) if (strcasestr(n, no[i])) bad = 1;
        if (bad) continue;
        if (S_ISDIR(s.st_mode)) { if (depth < 6) walk(p, depth + 1); continue; }
        if (!S_ISREG(s.st_mode)) continue;
        seen++;
        int score = 0; for (int i = 0; i < nw; i++) if (strcasestr(n, word[i])) score += 2; else if (strcasestr(p, word[i])) score += 1;
        if (!score) continue;
        int at = nt; while (at > 0 && (score > top[at - 1].score || (score == top[at - 1].score && s.st_mtime > top[at - 1].m))) at--;
        if (at >= 5) continue;
        for (int i = nt < 5 ? nt : 4; i > at; i--) top[i] = top[i - 1];
        top[at].score = score; top[at].m = (long)s.st_mtime; snprintf(top[at].p, sizeof top[at].p, "%s", p); if (nt < 5) nt++;
    }
    closedir(d);
}
int main(int argc, char **argv) {
    int i = 1; for (; i < argc && strcmp(argv[i], "--"); i++) if (nw < 16 && strlen(argv[i]) > 1) word[nw++] = argv[i];
    if (!nw || i + 1 >= argc) { fputs("usage: fetch_op <words...> -- <root> [root...]\n", stderr); return 2; }
    for (i++; i < argc; i++) walk(argv[i], 0);
    for (int k = 0; k < nt; k++) printf("%d|%ld|%s\n", top[k].score, top[k].m, top[k].p);
    return nt ? 0 : 1;
}
