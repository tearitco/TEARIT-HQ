/* tmojio_ctl <command> <games_dir> [ignored...] - what a Tmojio popup button runs. It only APPENDS the line <command> to <games_dir>/action.txt; tmojio_driver reads it. No game logic here.
 * Extra arguments are ignored on purpose: the khtpm renderer appends 2 arguments (the click position) to every action string (same trap as deskopoly_ctl, found live 2026-11-08).
 * A command is 1 to 20 characters of a-z, 0-9, underscore. Exit 0 ok, 1 cannot write, 2 usage.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o tmojio_ctl tmojio_ctl.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <limits.h>
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: tmojio_ctl <command> <games_dir>\n"); return 2; }
    size_t n = strlen(argv[1]); if (n < 1 || n > 20) { fprintf(stderr, "tmojio_ctl: a command is 1 to 20 characters\n"); return 2; }
    for (const char *c = argv[1]; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_')) { fprintf(stderr, "tmojio_ctl: a command is lower-case letters, digits and underscore\n"); return 2; }
    char p[PATH_MAX]; if (snprintf(p, sizeof p, "%s/action.txt", argv[2]) >= (int)sizeof p) return 2;
    int fd = open(p, O_WRONLY | O_CREAT | O_APPEND, 0644); if (fd < 0) { perror("tmojio_ctl"); return 1; }
    char ln[32]; int l = snprintf(ln, sizeof ln, "%s\n", argv[1]); int ok = write(fd, ln, (size_t)l) == l; close(fd); return ok ? 0 : 1;
}
