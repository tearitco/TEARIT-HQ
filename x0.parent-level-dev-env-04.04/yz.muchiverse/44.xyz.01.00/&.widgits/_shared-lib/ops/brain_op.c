/* brain_op - the ONE shared AI chooser for every game of the house (2026-12-10).
 * It knows no game rule: it scores the feature values on `legal` ACT lines by
 * a personality's WEIGHT rows and picks an action text, so every game gets the
 * same choosing logic and only the game supplies the features.
 *   brain_op pick <personalities.pdl> <name> <legal.txt> <seed>
 *     Read WEIGHT rows `WEIGHT | <personality> | <feature> | <integer>` (fields
 *     separated by ' | ', lines starting with # are comments) for the given
 *     personality. For every line of legal.txt starting with `ACT ` the score
 *     is the sum over its `feature=value` pairs (separated by ' ; ') of
 *     weight[feature] * value (features without a weight count 0; values are
 *     integers, maybe negative). Pick the highest score. Ties: a deterministic
 *     splitmix64 hash of (seed, line index); among tied lines the lowest hash
 *     wins. Print ONLY the action text (what stands between 'ACT ' and the
 *     first ' ; ', or the whole rest if none).
 *     Exit 0 ok | 2 unknown personality (no WEIGHT row with that name), a
 *     non-integer weight, unreadable files or bad usage | 3 no ACT line.
 *   brain_op play <game_op> <dir> <personalities.pdl> <name_player1> <name_player2> <seed> <max_steps>
 *     Loop up to max_steps: run `<game_op> legal <dir>` capturing stdout through
 *     a pipe (fork/exec, never a shell); exit status 4 means game over, any
 *     other non-zero prints `illegal legal-failed` and exits 1. Read the
 *     `PLAYER <p>` line, choose the action as in `pick` with the personality
 *     of player p and seed+step (step counts from 0), split the action text
 *     on spaces and run `<game_op> do <dir> <those words>`; a non-zero exit
 *     prints `illegal <action text>` and exits 1. On game over, run
 *     `<game_op> show <dir>`, take `winner=` from its last line and print
 *     `done winner=<w> steps=<n>`, exit 0. When max_steps is reached print
 *     `stopped steps=<n>`, exit 0. Nothing except the given game_op with the
 *     verbs legal, do and show is ever run.
 * Bounds: at most 64 WEIGHT rows, 256 ACT lines, lines up to 512 chars, and
 * 16 argv words for a `do` action; anything past a bound is refused.
 * Compile-time mutation: defining BRAIN_MUT_SIGN negates every weight when
 * loading; it is used only as a negative control.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o brain_op brain_op.c
 * With BRAIN_LIB defined only the choosing is compiled, no main and no `play`: player_core.c includes it that way (2026-12-29).
 */
#ifndef BRAIN_OP_C      /* games that include the chooser twice (dsr_core.h and player_core.c) get it once */
#define BRAIN_OP_C
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include <ctype.h>
#include <stdint.h>
#ifndef BRAIN_LIB
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#endif

#define MAX_WEIGHTS 128
#define MAX_ACTS 256
#define BR_LINE_MAX 512
#define LINE_BUF 1024
#define MAX_WORDS 16
#define BR_NAME_MAX 128
#define CAPTURE_MAX 262144

typedef struct {
    char pers[BR_NAME_MAX];
    char feat[BR_NAME_MAX];
    long long weight;
} Weight;

typedef struct {
    char text[BR_LINE_MAX + 1];
    long long score;
    uint64_t hash;
    int index;
} Act;

static Weight weights[MAX_WEIGHTS];
static int n_weights;
static Act acts[MAX_ACTS];
static int n_acts;
#ifndef BRAIN_LIB
static char cap_buf[CAPTURE_MAX + 1];
static size_t cap_len;
static int cap_overflow;
#endif

static char *op_trim(char *s) {
    char *e;
    while (*s && isspace((unsigned char)*s)) s++;
    e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) e--;
    *e = '\0';
    return s;
}

static int op_long(const char *s, long long *out) {
    char *end;
    long long v;
    if (!s || !*s) return -1;
    errno = 0;
    v = strtoll(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0') return -1;
    *out = v;
    return 0;
}

static uint64_t splitmix64_hash(uint64_t seed, uint64_t idx) {
    uint64_t z = seed + (idx + 1) * 0x9e3779b97f4a7c15ULL;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static int op_data_line(char *line) {
    char *p = line;
    while (*p && isspace((unsigned char)*p)) p++;
    return (*p && *p != '#');
}

static int split_pipe(char *line, char **f, int cap) {
    int n = 0;
    char *p;
    f[n++] = line;
    for (p = line; *p; p++) if (*p == '|') {
        *p = '\0';
        if (n >= cap) return -1;
        f[n++] = p + 1;
    }
    for (int i = 0; i < n; i++) f[i] = op_trim(f[i]);
    return n;
}

static int strip_eol(char *line, size_t len) {
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
    return (int)len;
}

static int load_weights(const char *path) {
    FILE *in = fopen(path, "r");
    char line[LINE_BUF];
    if (!in) {
        fprintf(stderr, "brain_op: cannot open %s\n", path);
        return 2;
    }
    n_weights = 0;
    while (fgets(line, sizeof line, in)) {
        size_t len = strlen(line);
        int slen = strip_eol(line, len);
        char *f[8];
        int nf;
        if (slen > BR_LINE_MAX) {
            fprintf(stderr, "brain_op: line too long in %s\n", path);
            fclose(in);
            return 2;
        }
        if (len == sizeof line - 1 && slen == (int)sizeof line - 1 && !feof(in)) {
            fprintf(stderr, "brain_op: line too long in %s\n", path);
            fclose(in);
            return 2;
        }
        if (!op_data_line(line)) continue;
        nf = split_pipe(line, f, 8);
        if (nf < 0) {
            fprintf(stderr, "brain_op: bad row in %s\n", path);
            fclose(in);
            return 2;
        }
        if (strcmp(f[0], "WEIGHT")) continue;
        if (nf != 4 || !f[1][0] || !f[2][0] || !f[3][0]) {
            fprintf(stderr, "brain_op: bad WEIGHT row in %s\n", path);
            fclose(in);
            return 2;
        }
        if (n_weights >= MAX_WEIGHTS) {
            fprintf(stderr, "brain_op: too many WEIGHT rows in %s\n", path);
            fclose(in);
            return 2;
        }
        if (strlen(f[1]) >= sizeof weights[0].pers || strlen(f[2]) >= sizeof weights[0].feat) {
            fprintf(stderr, "brain_op: bad WEIGHT row in %s\n", path);
            fclose(in);
            return 2;
        }
        {
            long long w;
            Weight *wt;
            if (op_long(f[3], &w)) {
                fprintf(stderr, "brain_op: bad WEIGHT row in %s\n", path);
                fclose(in);
                return 2;
            }
#ifdef BRAIN_MUT_SIGN
            if (w != LLONG_MIN) w = -w;
            else w = LLONG_MAX;
#endif
            wt = &weights[n_weights];
            strcpy(wt->pers, f[1]);
            strcpy(wt->feat, f[2]);
            wt->weight = w;
            n_weights++;
        }
    }
    if (ferror(in)) {
        fprintf(stderr, "brain_op: cannot read %s\n", path);
        fclose(in);
        return 2;
    }
    fclose(in);
    return 0;
}

static int pers_known(const char *name) {
    for (int i = 0; i < n_weights; i++)
        if (!strcmp(weights[i].pers, name)) return 1;
    return 0;
}

static int lookup_weight(const char *pers, const char *feat, long long *out) {
    int found = 0;
    long long v = 0;
    for (int i = 0; i < n_weights; i++) {
        if (!strcmp(weights[i].pers, pers) && !strcmp(weights[i].feat, feat)) {
            v = weights[i].weight;
            found = 1;
        }
    }
    if (found) *out = v;
    return found;
}

/* Parse one ACT line into act. Returns 0 ok, 2 malformed. */
static int parse_act_line(const char *orig, const char *pers, uint64_t seed, int idx, Act *act) {
    char buf[LINE_BUF];
    char *rest;
    char *sep;
    char *featpart = NULL;
    size_t len;
    if (!orig || strlen(orig) > BR_LINE_MAX) return 2;
    if (strlen(orig) >= sizeof buf) return 2;
    strcpy(buf, orig);
    if (strncmp(buf, "ACT ", 4) != 0) return 2;
    rest = buf + 4;
    sep = strstr(rest, " ; ");
    if (sep) {
        *sep = '\0';
        featpart = sep + 3;
    }
    len = strlen(rest);
    while (len > 0 && isspace((unsigned char)rest[len - 1])) rest[--len] = '\0';
    if (strlen(rest) >= sizeof act->text) return 2;
    strcpy(act->text, rest);
    act->score = 0;
    act->index = idx;
    act->hash = splitmix64_hash(seed, (uint64_t)idx);
    if (featpart) {
        char *cur = featpart;
        for (;;) {
            char *next = strstr(cur, " ; ");
            char *tok;
            if (next) *next = '\0';
            tok = op_trim(cur);
            if (*tok) {
                char *eq = strchr(tok, '=');
                char *fname, *fval;
                long long v, w;
                if (!eq) return 2;
                *eq = '\0';
                fname = op_trim(tok);
                fval = op_trim(eq + 1);
                if (!*fname) return 2;
                /* fsm2 patch start: a non-integer feature value (the
                 * display-only `state=<name>`) scores 0 instead of
                 * failing the line; integer features are unchanged. */
                if (op_long(fval, &v)) v = 0;
                /* fsm2 patch end */
                if (lookup_weight(pers, fname, &w)) {
                    __int128 ns = (__int128)act->score + (__int128)w * (__int128)v;
                    if (ns > (__int128)LLONG_MAX) act->score = LLONG_MAX;
                    else if (ns < (__int128)LLONG_MIN) act->score = LLONG_MIN;
                    else act->score = (long long)ns;
                }
            }
            if (!next) break;
            cur = next + 3;
        }
    }
    return 0;
}

static int choose_best(void) {
    int best = 0;
    for (int i = 1; i < n_acts; i++) {
        if (acts[i].score > acts[best].score ||
            (acts[i].score == acts[best].score && acts[i].hash < acts[best].hash))
            best = i;
    }
    return best;
}

static int cmd_pick(const char *pers_path, const char *name, const char *legal_path, const char *seed_s) {
    long long seed_ll;
    uint64_t seed;
    int rc;
    FILE *in;
    char line[LINE_BUF];
    if (op_long(seed_s, &seed_ll)) {
        fprintf(stderr, "brain_op: bad seed %s\n", seed_s);
        return 2;
    }
    seed = (uint64_t)seed_ll;
    rc = load_weights(pers_path);
    if (rc) return rc;
    if (!pers_known(name)) {
        fprintf(stderr, "brain_op: unknown personality %s\n", name);
        return 2;
    }
    in = fopen(legal_path, "r");
    if (!in) {
        fprintf(stderr, "brain_op: cannot open %s\n", legal_path);
        return 2;
    }
    n_acts = 0;
    while (fgets(line, sizeof line, in)) {
        size_t len = strlen(line);
        int slen = strip_eol(line, len);
        if (slen > BR_LINE_MAX) {
            fprintf(stderr, "brain_op: line too long in %s\n", legal_path);
            fclose(in);
            return 2;
        }
        if (len == sizeof line - 1 && line[len - 1] != '\n' && !feof(in)) {
            fprintf(stderr, "brain_op: line too long in %s\n", legal_path);
            fclose(in);
            return 2;
        }
        if (strncmp(line, "ACT ", 4) != 0) continue;
        if (n_acts >= MAX_ACTS) {
            fprintf(stderr, "brain_op: too many ACT lines in %s\n", legal_path);
            fclose(in);
            return 2;
        }
        if (parse_act_line(line, name, seed, n_acts, &acts[n_acts])) {
            fprintf(stderr, "brain_op: bad ACT line in %s\n", legal_path);
            fclose(in);
            return 2;
        }
        n_acts++;
    }
    if (ferror(in)) {
        fprintf(stderr, "brain_op: cannot read %s\n", legal_path);
        fclose(in);
        return 2;
    }
    fclose(in);
    if (!n_acts) return 3;
    printf("%s\n", acts[choose_best()].text);
    return 0;
}

#ifndef BRAIN_LIB
/* Run prog with argv (argv[0] is prog), capture stdout into cap_buf.
 * Returns 0 when the child ran (exit_status set, -1 if signalled), -1 on
 * pipe/fork failure. Child stderr goes to /dev/null. */
static int run_capture(const char *prog, char *const argv[], int *exit_status) {
    int pipefd[2];
    pid_t pid;
    int status;
    *exit_status = -1;
    cap_len = 0;
    cap_overflow = 0;
    cap_buf[0] = '\0';
    if (pipe(pipefd) < 0) return -1;
    pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }
    if (pid == 0) {
        int devnull;
        close(pipefd[0]);
        if (dup2(pipefd[1], STDOUT_FILENO) < 0) _exit(127);
        if (pipefd[1] != STDOUT_FILENO) close(pipefd[1]);
        devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) {
            if (dup2(devnull, STDERR_FILENO) < 0) { /* keep inherited stderr */ }
            if (devnull > STDERR_FILENO) close(devnull);
        }
        execvp(prog, argv);
        _exit(127);
    }
    close(pipefd[1]);
    for (;;) {
        ssize_t r;
        if (cap_len < (size_t)CAPTURE_MAX) {
            size_t want = (size_t)CAPTURE_MAX - cap_len;
            r = read(pipefd[0], cap_buf + cap_len, want);
            if (r > 0) {
                cap_len += (size_t)r;
                cap_buf[cap_len] = '\0';
                continue;
            }
        } else {
            char scratch[1024];
            r = read(pipefd[0], scratch, sizeof scratch);
            if (r > 0) {
                cap_overflow = 1;
                continue;
            }
        }
        if (r == 0) break;
        if (errno == EINTR) continue;
        break;
    }
    close(pipefd[0]);
    cap_buf[cap_len] = '\0';
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) continue;
        return -1;
    }
    if (WIFEXITED(status)) *exit_status = WEXITSTATUS(status);
    else *exit_status = -1;
    return 0;
}

static int cmd_play(const char *game_op, const char *dir, const char *pers_path,
                    const char *name1, const char *name2, const char *seed_s, const char *max_s) {
    long long seed_ll, max_steps_ll;
    uint64_t seed;
    long long steps = 0;
    int rc;
    if (op_long(seed_s, &seed_ll) || op_long(max_s, &max_steps_ll) || max_steps_ll < 0) {
        fprintf(stderr, "brain_op: bad seed or max_steps\n");
        return 2;
    }
    seed = (uint64_t)seed_ll;
    rc = load_weights(pers_path);
    if (rc) return rc;
    if (!pers_known(name1) || !pers_known(name2)) {
        fprintf(stderr, "brain_op: unknown personality\n");
        return 2;
    }
    for (long long step = 0; step < max_steps_ll; step++) {
        int st = -1;
        char *legal_argv[4];
        char *act_ptrs[MAX_ACTS];
        int n_act_ptrs = 0;
        int player = 0;
        int player_found = 0;
        int bad = 0;
        const char *pers;
        char action_text[BR_LINE_MAX + 1];
        char words_buf[BR_LINE_MAX + 1];
        char *words[MAX_WORDS];
        int n_words = 0;
        char *do_argv[MAX_WORDS + 4];
        int do_st = -1;
        legal_argv[0] = (char *)game_op;
        legal_argv[1] = (char *)"legal";
        legal_argv[2] = (char *)dir;
        legal_argv[3] = NULL;
        if (run_capture(game_op, legal_argv, &st) < 0) {
            printf("illegal legal-failed\n");
            return 1;
        }
        if (st == 4) {
            char wbuf[64];
            char *show_argv[4];
            int show_st = -1;
            strcpy(wbuf, "?");
            show_argv[0] = (char *)game_op;
            show_argv[1] = (char *)"show";
            show_argv[2] = (char *)dir;
            show_argv[3] = NULL;
            if (run_capture(game_op, show_argv, &show_st) == 0 && show_st == 0 && !cap_overflow && cap_len > 0) {
                char *last;
                char *p;
                size_t end = cap_len;
                size_t i;
                while (end > 0 && (cap_buf[end - 1] == '\n' || cap_buf[end - 1] == '\r' ||
                                   cap_buf[end - 1] == ' ' || cap_buf[end - 1] == '\t')) {
                    cap_buf[--end] = '\0';
                    cap_len = end;
                }
                last = cap_buf;
                for (i = 0; i < end; i++) if (cap_buf[i] == '\n') last = cap_buf + i + 1;
                p = strstr(last, "winner=");
                if (p) {
                    size_t k = 0;
                    p += 7;
                    while (p[k] && !isspace((unsigned char)p[k]) && k < sizeof wbuf - 1) {
                        wbuf[k] = p[k];
                        k++;
                    }
                    wbuf[k] = '\0';
                    if (!wbuf[0]) strcpy(wbuf, "?");
                }
            }
            printf("done winner=%s steps=%lld\n", wbuf, steps);
            return 0;
        }
        if (st != 0 || cap_overflow) {
            printf("illegal legal-failed\n");
            return 1;
        }
        /* Split captured legal output into lines in place. */
        {
            size_t i = 0;
            while (i < cap_len) {
                char *ln = cap_buf + i;
                char *nl = memchr(ln, '\n', cap_len - i);
                size_t next;
                size_t ll;
                if (nl) {
                    *nl = '\0';
                    next = (size_t)(nl - cap_buf) + 1;
                } else {
                    next = cap_len;
                }
                ll = strlen(ln);
                if (ll > 0 && ln[ll - 1] == '\r') ln[--ll] = '\0';
                if (ll > BR_LINE_MAX) bad = 1;
                if (!strncmp(ln, "PLAYER ", 7)) {
                    long long pv;
                    if (!player_found && op_long(op_trim(ln + 7), &pv) == 0) {
                        player = (int)pv;
                        player_found = 1;
                    } else if (!player_found) {
                        bad = 1;
                    }
                } else if (!strncmp(ln, "ACT ", 4)) {
                    if (n_act_ptrs >= MAX_ACTS) bad = 1;
                    else act_ptrs[n_act_ptrs++] = ln;
                }
                i = next;
            }
        }
        if (bad || !player_found || (player != 1 && player != 2) || !n_act_ptrs) {
            printf("illegal legal-failed\n");
            return 1;
        }
        pers = (player == 1) ? name1 : name2;
        n_acts = 0;
        for (int i = 0; i < n_act_ptrs; i++) {
            if (parse_act_line(act_ptrs[i], pers, seed + (uint64_t)step, n_acts, &acts[n_acts])) {
                printf("illegal legal-failed\n");
                return 1;
            }
            n_acts++;
        }
        if (!n_acts) {
            printf("illegal legal-failed\n");
            return 1;
        }
        strcpy(action_text, acts[choose_best()].text);
        /* Split the action text on spaces into argv words. */
        strcpy(words_buf, action_text);
        {
            char *p = words_buf;
            while (*p) {
                char *start;
                while (*p && isspace((unsigned char)*p)) p++;
                if (!*p) break;
                start = p;
                while (*p && !isspace((unsigned char)*p)) p++;
                if (*p) *p++ = '\0';
                if (n_words >= MAX_WORDS) {
                    printf("illegal %s\n", action_text);
                    return 1;
                }
                words[n_words++] = start;
            }
        }
        if (!n_words) {
            printf("illegal %s\n", action_text);
            return 1;
        }
        do_argv[0] = (char *)game_op;
        do_argv[1] = (char *)"do";
        do_argv[2] = (char *)dir;
        for (int i = 0; i < n_words; i++) do_argv[3 + i] = words[i];
        do_argv[3 + n_words] = NULL;
        if (run_capture(game_op, do_argv, &do_st) < 0 || do_st != 0) {
            printf("illegal %s\n", action_text);
            return 1;
        }
        steps++;
    }
    printf("stopped steps=%lld\n", steps);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "pick")) {
        if (argc != 6) {
            fprintf(stderr, "usage: brain_op pick <personalities.pdl> <name> <legal.txt> <seed>\n");
            return 2;
        }
        return cmd_pick(argv[2], argv[3], argv[4], argv[5]);
    }
    if (argc >= 2 && !strcmp(argv[1], "play")) {
        if (argc != 9) {
            fprintf(stderr, "usage: brain_op play <game_op> <dir> <personalities.pdl> <name_player1> <name_player2> <seed> <max_steps>\n");
            return 2;
        }
        return cmd_play(argv[2], argv[3], argv[4], argv[5], argv[6], argv[7], argv[8]);
    }
    fprintf(stderr, "usage: brain_op pick <personalities.pdl> <name> <legal.txt> <seed> | brain_op play <game_op> <dir> <personalities.pdl> <name_player1> <name_player2> <seed> <max_steps>\n");
    return 2;
}
#endif      /* BRAIN_LIB */
#endif
