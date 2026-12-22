/* board_batch_op (2026-12-21): a LIST of named camera shots as DATA -> one PNG and one text frame per row. The generator side of the fast board controls (skill board-fast-driving).
 *   board_batch_op <session> <window_id> <shots.pdl> <outdir>
 * shots.pdl rows (fields split on `|`, `#` starts a comment):   <name> | <x> | <y> | <yaw> | <pitch> | <pan_x> | <pan_y> | <pan_z> | <level>
 * For each row it runs board_shot_op (shot ..., which waits for a REAL new frame) and frame_ascii_op (72 x 22 text frame over the box 30,40,760,380), writing <outdir>/<name>.png and <outdir>/<name>.txt, and prints one summary line per shot:
 *   <name> ok|stale <ms> hash=<8 hex> horizon=<row|none> colours=<n>
 * A harness or a free worker can diff the .txt files (same scene = same hash) or read the grid without any picture. Exit 0 all ok, 3 at least one stale, 2 usage, 6 list missing.
 * Tools are found beside this binary. fork/exec only. Build: gcc -std=gnu11 -Wall -Wextra -Wno-format-truncation -O2 -o tools/+x/board_batch_op.+x tools/board_batch_op.c */
#define _GNU_SOURCE
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int run(char *const argv[], const char *outfile, char *cap, size_t capsz) {
    int pf[2] = { -1, -1 }; if (cap && pipe(pf)) return -1;
    pid_t p = fork(); if (p < 0) return -1;
    if (p == 0) {
        if (outfile) { int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (fd >= 0) dup2(fd, 1); }
        else if (cap) { dup2(pf[1], 1); close(pf[0]); close(pf[1]); }
        execv(argv[0], argv); _exit(127);
    }
    if (cap) { close(pf[1]); size_t n = 0; ssize_t r; while (n + 1 < capsz && (r = read(pf[0], cap + n, capsz - 1 - n)) > 0) n += (size_t)r; cap[n] = 0; close(pf[0]); }
    int st = 0; waitpid(p, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; size_t l = strlen(s); while (l && (s[l - 1] == ' ' || s[l - 1] == '\t' || s[l - 1] == '\n' || s[l - 1] == '\r')) s[--l] = 0; return s; }

int main(int argc, char **argv) {
    if (argc != 5) { fprintf(stderr, "usage: board_batch_op <session> <window_id> <shots.pdl> <outdir>\n"); return 2; }
    char self[PATH_MAX], shot[PATH_MAX + 64], asc[PATH_MAX + 64], *sl; ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1); if (n <= 0) return 2;
    self[n] = 0; sl = strrchr(self, '/'); if (!sl) return 2; *sl = 0;
    snprintf(shot, sizeof shot, "%s/board_shot_op.+x", self); snprintf(asc, sizeof asc, "%s/frame_ascii_op.+x", self);
    mkdir(argv[4], 0755);      /* the output folder is created if missing */
    FILE *f = fopen(argv[3], "r"); if (!f) { fprintf(stderr, "board_batch_op: no list\n"); return 6; }
    char ln[512]; int stale = 0, rows = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *fl[10], *p = ln; int nf = 0; if (*trim(ln) == '#' || !*trim(ln)) continue;
        for (;;) { char *e = strchr(p, '|'); if (e) *e = 0; if (nf < 10) fl[nf++] = trim(p); if (!e) break; p = e + 1; }
        if (nf != 9) { fprintf(stderr, "board_batch_op: bad row (need 9 fields): %s\n", ln); continue; }
        char png[PATH_MAX + 64], txt[PATH_MAX + 64], cap[256], line[4096]; snprintf(png, sizeof png, "%s/%s.png", argv[4], fl[0]); snprintf(txt, sizeof txt, "%s/%s.txt", argv[4], fl[0]);
        char *a[] = { shot, argv[1], argv[2], png, "shot", fl[1], fl[2], fl[3], fl[4], fl[5], fl[6], fl[7], fl[8], NULL };
        int rc = run(a, NULL, cap, sizeof cap);
        char sz[16] = "0"; if (sscanf(cap, "SHOT ok %15s", sz) != 1) sz[0] = '0';
        char *b[] = { asc, argv[1], "72", "22", "30", "40", "760", "380", NULL }; run(b, txt, NULL, 0);
        char hash[16] = "?", hz[16] = "?"; int col = -1; FILE *t = fopen(txt, "r");
        if (t) { while (fgets(line, sizeof line, t)) { sscanf(line, "FRAME %*s box %*s hash %15s", hash); if (!strncmp(line, "HORIZON ", 8)) sscanf(line + 8, "%15s", hz); if (!strncmp(line, "COLOURS ", 8)) col = atoi(line + 8); } fclose(t); }
        printf("%s %s %s ms hash=%s horizon=%s colours=%d\n", fl[0], rc == 0 ? "ok" : "stale", sz, hash, hz, col); fflush(stdout);
        if (rc) { stale = 1; }
        rows++;
    }
    fclose(f); (void)rows; return stale ? 3 : 0;
}
