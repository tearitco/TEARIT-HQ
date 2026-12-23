/* rmmc_stats_op.c - flat hp and hunger for one rmmc actor (draft, not installed).
 * The fold is vox_op's. This file does not re-implement hunger, hurt, or turns.
 * Usage: rmmc_stats_op <vox_op> <data_dir> <ledger> <actor> <out_file>
 *   runs: <vox_op> hunger <data_dir> <ledger> <actor>
 *   parses hunger=<n> max=<m> and " hp=<n> of <of>" (the same line rmmc_driver.c reads)
 *   writes hp=<n>\nhunger=<n>\n to <out_file> by <out_file>.tmp then rename.
 * Exit: 0 ok, 2 usage, 3 vox_op missing, nonzero, or the line has no hp (survival off, or unknown actor).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o rmmc_stats_op.+x rmmc_stats_op.c
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static int hunger_line(const char *vox, const char *data, const char *led, const char *actor, char *out, size_t cap) {
    int p[2];
    if (pipe(p)) return 3;
    pid_t c = fork();
    if (c < 0) { close(p[0]); close(p[1]); return 3; }
    if (c == 0) {
        dup2(p[1], 1);
        dup2(p[1], 2);
        close(p[0]);
        close(p[1]);
        execl(vox, vox, "hunger", data, led, actor, (char *)NULL);
        _exit(127);
    }
    close(p[1]);
    size_t n = 0;
    ssize_t k;
    while (n + 1 < cap && (k = read(p[0], out + n, cap - 1 - n)) > 0) n += (size_t)k;
    out[n] = 0;
    close(p[0]);
    int st = 0;
    if (waitpid(c, &st, 0) < 0) return 3;
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) return 3;
    return 0;
}

static int write_atomic(const char *path, const char *body) {
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return 3;
    if (fputs(body, f) < 0) { fclose(f); remove(tmp); return 3; }
    if (fclose(f) != 0) { remove(tmp); return 3; }
    if (rename(tmp, path) != 0) { remove(tmp); return 3; }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 6) {
        fprintf(stderr, "usage: rmmc_stats_op <vox_op> <data_dir> <ledger> <actor> <out_file>\n");
        return 2;
    }
    char line[512];
    if (hunger_line(argv[1], argv[2], argv[3], argv[4], line, sizeof line)) return 3;
    int hunger = 0, mx = 0, hp = 0, of = 0;
    char *h = strstr(line, "hunger=");
    char *p = strstr(line, " hp=");
    if (!h || sscanf(h, "hunger=%d max=%d", &hunger, &mx) != 2) return 3;
    if (!p || sscanf(p, " hp=%d of %d", &hp, &of) != 2) return 3;
    (void)mx;
    (void)of;
    char body[64];
    snprintf(body, sizeof body, "hp=%d\nhunger=%d\n", hp, hunger);
    return write_atomic(argv[5], body);
}
