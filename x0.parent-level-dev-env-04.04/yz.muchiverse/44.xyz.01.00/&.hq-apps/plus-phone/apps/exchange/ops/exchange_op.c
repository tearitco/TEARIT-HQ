/* exchange_op.c - read-only exchange view for +phone (design: 16.game/PHONE-TOKEN-EXCHANGE-BETWEEN-TWO-CHAINS-DESIGN-2026-12-11.md, sections 6c-6e).
 * usage: exchange_op view <chain.txt> <rates.txt> <view.txt>
 * Runs verify_chain.js (next to this binary) under node. The page's chain.js does the verifying; this file only launches it.
 * Exit 0 when the view file is written (its status line says ok or refused). Exit 2 usage. A missing node writes a refused view. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <sys/wait.h>

static void refuse(const char *view, const char *why) {
    FILE *f = fopen(view, "w");
    if (f) { fprintf(f, "status|refused|%s\n", why); fclose(f); }
}

int main(int argc, char **argv) {
    if (argc != 5 || strcmp(argv[1], "view") != 0) {
        fprintf(stderr, "usage: exchange_op view <chain.txt> <rates.txt> <view.txt>\n");
        return 2;
    }
    char self[PATH_MAX], dir[PATH_MAX], js[PATH_MAX + 32];
    if (!realpath(argv[0], self)) { refuse(argv[4], "cannot find own path"); return 0; }
    snprintf(dir, sizeof dir, "%s", self);
    char *slash = strrchr(dir, '/');
    if (slash) *slash = 0;
    snprintf(js, sizeof js, "%s/verify_chain.js", dir);
    if (access(js, R_OK) != 0) { refuse(argv[4], "verify_chain.js missing"); return 0; }

    pid_t pid = fork();
    if (pid < 0) { refuse(argv[4], "fork failed"); return 0; }
    if (pid == 0) {
        execlp("node", "node", js, argv[2], argv[3], argv[4], (char *)NULL);
        _exit(127);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) {
        /* node missing (127) or the script died: the view must still say refused, never a balance */
        refuse(argv[4], "node did not run verify_chain.js (is node installed?)");
    }
    return 0;
}
