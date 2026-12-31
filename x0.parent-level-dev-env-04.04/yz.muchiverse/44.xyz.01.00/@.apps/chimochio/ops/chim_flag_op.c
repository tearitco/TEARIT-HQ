/*
 * chim_flag_op -- the flag-fall rule: which seats have just lost on time.
 *
 * Usage: chim_flag_op <rules.pdl> <ledger.pdl> <now_ms>
 *
 * RULE | flag_fall | lose_seat    a flagged seat is out of the match
 * RULE | flag_fall | none         (or no row) running out of time costs nothing
 * Any other value is a bad row (stderr, exit 2).
 *
 * The clock itself is chim_clock_op (sibling), asked for the time now, so the
 * open turn counts. Prints one line "FLAGFALL | P<n>" per flagged seat that has
 * no OUT row yet. Appends nothing: chim_play_op appends
 *   OUT | P<n> | eliminated | flag_fall
 * A ledger with no CLOCK row (or bank -1) never flags. Exit 0, or 2 on error.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

/* Field n (0-based) of a pipe row, trimmed, into out. */
static int field(const char *line, int n, char *out, size_t cap)
{
    const char *p = line;
    while (n-- > 0) {
        p = strchr(p, '|');
        if (!p)
            return 0;
        p++;
    }
    while (*p == ' ' || *p == '\t')
        p++;
    size_t len = strcspn(p, "|\r\n");
    while (len > 0 && (p[len - 1] == ' ' || p[len - 1] == '\t'))
        len--;
    if (len >= cap)
        return 0;
    memcpy(out, p, len);
    out[len] = '\0';
    return 1;
}

static int has_out_row(const char *ledger, const char *seat)
{
    char line[8192], a[64], b[64];
    int hit = 0;
    FILE *f = fopen(ledger, "r");
    if (!f)
        return 0;
    while (!hit && fgets(line, sizeof line, f))
        hit = field(line, 0, a, sizeof a) && strcmp(a, "OUT") == 0 &&
              field(line, 1, b, sizeof b) && strcmp(b, seat) == 0;
    fclose(f);
    return hit;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "usage: chim_flag_op <rules.pdl> <ledger.pdl> <now_ms>\n");
        return 2;
    }
    char line[8192], a[64], b[64], v[64] = "none";
    FILE *f = fopen(argv[1], "r");
    if (!f) {
        perror(argv[1]);
        return 2;
    }
    while (fgets(line, sizeof line, f))
        if (field(line, 0, a, sizeof a) && strcmp(a, "RULE") == 0 &&
            field(line, 1, b, sizeof b) && strcmp(b, "flag_fall") == 0) {
            if (!field(line, 2, v, sizeof v))
                v[0] = '\0';
            break;
        }
    fclose(f);
    if (strcmp(v, "none") == 0)
        return 0;
    if (strcmp(v, "lose_seat") != 0) {
        fprintf(stderr, "chim_flag_op: bad RULE flag_fall '%s'\n", v);
        return 2;
    }

    char clock[4096];
    const char *slash = strrchr(argv[0], '/');
    snprintf(clock, sizeof clock, "%.*s/chim_clock_op.+x",
             slash ? (int)(slash - argv[0]) : 1, slash ? argv[0] : ".");
    int fd[2];
    if (pipe(fd) != 0)
        return 2;
    pid_t pid = fork();
    if (pid < 0)
        return 2;
    if (pid == 0) {
        close(fd[0]);
        dup2(fd[1], STDOUT_FILENO);
        close(fd[1]);
        execl(clock, clock, argv[2], argv[3], (char *)NULL);
        _exit(127);
    }
    close(fd[1]);
    FILE *in = fdopen(fd[0], "r");
    while (in && fgets(line, sizeof line, in))
        if (field(line, 1, b, sizeof b) && field(line, 2, a, sizeof a) &&
            strcmp(a, "FLAGGED") == 0 && !has_out_row(argv[2], b))
            printf("FLAGFALL | %s\n", b);
    if (in)
        fclose(in);
    int status = 0;
    waitpid(pid, &status, 0);
    /* 3 = NOCLOCK: a match without a clock */
    if (WIFEXITED(status) && (WEXITSTATUS(status) == 0 || WEXITSTATUS(status) == 3))
        return 0;
    fprintf(stderr, "chim_flag_op: chim_clock_op failed\n");
    return 2;
}
