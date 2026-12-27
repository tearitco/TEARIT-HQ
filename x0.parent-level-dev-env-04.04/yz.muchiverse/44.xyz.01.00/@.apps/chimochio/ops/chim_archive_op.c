/*
 * chim_archive_op -- Chimochio match archive: save, list, show, replay, film.
 *
 * Usage:
 *   chim_archive_op <appdir> <archdir> save <ledger> <name>
 *   chim_archive_op <appdir> <archdir> list
 *   chim_archive_op <appdir> <archdir> show <n>
 *   chim_archive_op <appdir> <archdir> replay <n> [out.html]
 *   chim_archive_op <appdir> <archdir> film <n> <outdir>
 *
 * <appdir> holds data/classes.pdl, rules.pdl, sprites/ and state/.
 * <archdir> is a matches archive folder. Pass "-" to mean the default
 * convention <appdir>/matches. It is created on demand: every archived
 * match is its own subfolder <archdir>/<name>/ (a session-shaped unit:
 * match.pdl = the ledger, charts.html = the stats page, replay.html =
 * the animated page, match.mp4 = the film) and <archdir>/index.pdl is
 * the append-only authority for the archive (the ledger-is-authority
 * shape: the folder files are projections of the rows, one MATCH row
 * per saved match, in save order).
 *
 * The sibling chim_stats_op.+x is resolved from argv[0]'s directory,
 * as in chim_platform_op.c / chim_play_op.c.
 *
 * Verbs:
 *   save <ledger> <name>
 *     <name> must match [a-z0-9_-]+ (usage error otherwise, exit 2).
 *     REFUSE | EXISTS, exit 3, if <archdir>/<name> exists non-empty.
 *     Else creates <archdir>/<name>/, copies the ledger atomically
 *     (".tmp" + rename) as match.pdl, runs the sibling
 *         chim_stats_op <classes> <rules> <match.pdl> html charts.html
 *     appends ONE row to <archdir>/index.pdl:
 *         MATCH | <name> | turns=<n> | result=<r> | mvp=<unit> | xp=<n> | saved=<date>
 *     (saved = local time, %Y-%m-%dT%H:%M:%S) and prints
 *         SAVED | <name> | <dir>
 *     The stats values are parsed exactly like chim_platform_op's archive
 *     verb (GAME turns=, RESULT, MVP xp=). Malformed stats output (or a
 *     nonzero sibling exit) is stderr + exit 2 and NOTHING is saved: the
 *     partial folder is removed again.
 *   list
 *     Reads index.pdl, validates every row (malformed row: stderr, exit 2)
 *     and prints, in file order, n = 1-based:
 *         ARCH | <n> | <name> | turns=<n> | result=<r> | mvp=<u> | xp=<n> | <saved>
 *     No index (or no rows): prints exactly "ARCH | empty".
 *   show <n>
 *     Prints the ARCH row for n, then the ledger path, and the charts /
 *     replay paths when those files exist:
 *         ARCH | ...
 *         LEDGER | <archdir>/<name>/match.pdl
 *         CHARTS | <path>          (only if present)
 *         REPLAY | <path>          (only if present)
 *     n out of range: REFUSE | NOARCH, exit 3.
 *   replay <n> [out.html]
 *     Regenerates the animated replay page from <archdir>/<name>/match.pdl
 *     into <archdir>/<name>/replay.html (or <out.html>), exactly the page
 *     of the one-off /tmp/opencode/mk_replay_anim.py generator, plus the
 *     ?t=<turn> and ?clean=1 hooks (apply events until that turn; hide the
 *     controls and the log) so a screenshot loop can film it.
 *     The board image is copied from the alpha map dir, which this op
 *     finds by reading the FIRST line of <appdir>/state/match_map.txt (a
 *     one-line pointer file, the same state-pointer shape as
 *     house_root.txt in a piececraft-hq session). Missing/unreadable
 *     pointer or missing map.painted.png:
 *         MISSINGMAP | <path>
 *     on stdout, exit 2. This env-free file was chosen over an env var so a
 *     later replay of an old match uses the map recorded with the app, not
 *     whatever the caller's shell happens to export.
 *     Sprites come from <appdir>/sprites; a unit whose sprite file is
 *     missing renders as a "?" div (never a crash).
 *     Events are derived from the ledger rows:
 *       TURN / SPAWN / MOVE / CAPTURE / LEVEL / SKILL / EVOLVE / RESULT.
 *     Prints: REPLAY | <path> | turns=<n> | events=<n>
 *   film <n> <outdir>
 *     Writes the replay (default path) then renders one headless-chrome
 *     screenshot per turn into <outdir>/f<NNN>.png and encodes
 *     <outdir>/match.mp4 with ffmpeg. FILM_MAX_TURNS (optional env, default
 *     = the match's turns) caps the last filmed turn so a test can film 3
 *     turns of a 42-turn match.
 *     If google-chrome or ffmpeg is not on PATH:
 *         REFUSE | NOCHROME
 *     exit 3 (both programs are checked; the code names the chrome case
 *     because that is the usual missing one).
 *     Prints: FILM | <mp4> | frames=<n>
 *
 * Refusals print "REFUSE|<CODE>" on stdout, exit 3. Usage/io/malformed
 * errors: stderr, exit 2. EXIT codes: 0 ok, 2 usage/io/malformed, 3 refusal.
 * No shell is ever involved: chrome and ffmpeg run via fork/execv with an
 * exact argv array.
 *
 * Build: gcc -std=c11 -Wall -Wextra -O2 -o chim_archive_op.+x chim_archive_op.c
 */
#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define LINE_CAP 8192
#define NAME_CAP 256
#define MAX_FIELDS 32
#define STATS_CAP 65536
#define BOARD_W 42
#define BOARD_H 52

static const char *g_appdir, *g_archdir;
static char g_argv0dir[PATH_MAX];

/* ---------- small helpers (trim/split style of chim_platform_op.c) ---------- */
static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    return s;
}

static int split_fields(char *line, char *fields[], int maxf)
{
    int n = 0;
    char *p = line;
    if (n < maxf)
        fields[n++] = p;
    for (; *p; p++) {
        if (*p == '|') {
            *p = '\0';
            if (n < maxf)
                fields[n++] = p + 1;
            else
                break;
        }
    }
    for (int i = 0; i < n; i++)
        fields[i] = trim(fields[i]);
    return n;
}

static void join_path(char *out, size_t cap, const char *dir, const char *name)
{
    size_t dl = strlen(dir);
    if (dl > 0 && dir[dl - 1] == '/')
        snprintf(out, cap, "%s%s", dir, name);
    else
        snprintf(out, cap, "%s/%s", dir, name);
}

static int die2(const char *msg)
{
    fprintf(stderr, "chim_archive_op: %s\n", msg);
    return 2;
}

static int mkdir_p(const char *path)
{
    char buf[PATH_MAX];
    snprintf(buf, sizeof buf, "%s", path);
    size_t len = strlen(buf);
    if (len == 0)
        return -1;
    if (buf[len - 1] == '/')
        buf[len - 1] = '\0';
    for (char *p = buf + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(buf, 0777) != 0 && errno != EEXIST)
                return -1;
            *p = '/';
        }
    }
    if (mkdir(buf, 0777) != 0 && errno != EEXIST)
        return -1;
    return 0;
}

/* 1 when path exists as a directory with at least one entry. */
static int dir_nonempty(const char *path)
{
    DIR *d = opendir(path);
    if (!d)
        return 0;
    int any = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        any = 1;
        break;
    }
    closedir(d);
    return any;
}

/* Copy src to dst atomically: dst.tmp then rename (feed/file house shape). */
static int copy_atomic(const char *src, const char *dst)
{
    char tmp[PATH_MAX + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    FILE *in = fopen(src, "rb");
    if (!in)
        return -1;
    FILE *out = fopen(tmp, "wb");
    if (!out) {
        fclose(in);
        return -1;
    }
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            fclose(in);
            fclose(out);
            remove(tmp);
            return -1;
        }
    }
    int bad = ferror(in);
    fclose(in);
    if (fclose(out) != 0 || bad) {
        remove(tmp);
        return -1;
    }
    if (rename(tmp, dst) != 0) {
        remove(tmp);
        return -1;
    }
    return 0;
}

/* Plain copy (projection assets: board.png, sprites). */
static int copy_plain(const char *src, const char *dst)
{
    FILE *in = fopen(src, "rb");
    if (!in)
        return -1;
    FILE *out = fopen(dst, "wb");
    if (!out) {
        fclose(in);
        return -1;
    }
    char buf[65536];
    size_t n;
    int bad = 0;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            bad = 1;
            break;
        }
    }
    if (ferror(in))
        bad = 1;
    fclose(in);
    if (fclose(out) != 0 || bad) {
        remove(dst);
        return -1;
    }
    return 0;
}

static void now_iso(char *buf, size_t cap)
{
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(buf, cap, "%Y-%m-%dT%H:%M:%S", &tm);
}

static int valid_name(const char *name)
{
    if (!*name)
        return 0;
    for (const unsigned char *p = (const unsigned char *)name; *p; p++)
        if (!(islower(*p) || isdigit(*p) || *p == '_' || *p == '-'))
            return 0;
    return 1;
}

static int find_in_path(const char *cmd)
{
    if (strchr(cmd, '/'))
        return access(cmd, X_OK) == 0;
    const char *path = getenv("PATH");
    if (!path)
        path = "/usr/local/bin:/usr/bin:/bin";
    const char *p = path;
    for (;;) {
        const char *end = strchr(p, ':');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        char cand[PATH_MAX];
        if (len == 0)
            snprintf(cand, sizeof cand, "./%s", cmd);
        else
            snprintf(cand, sizeof cand, "%.*s/%s", (int)len, p, cmd);
        if (access(cand, X_OK) == 0)
            return 1;
        if (!end)
            break;
        p = end + 1;
    }
    return 0;
}

/* ---------- running the sibling stats op ---------- */
static int run_stats(const char *ledger, const char *verb, const char *extra,
                     char *out, size_t cap)
{
    char stats[PATH_MAX + 64], classes[PATH_MAX], rules[PATH_MAX];
    snprintf(stats, sizeof stats, "%.4000s/chim_stats_op.+x", g_argv0dir);
    join_path(classes, sizeof classes, g_appdir, "data/classes.pdl");
    join_path(rules, sizeof rules, g_appdir, "rules.pdl");

    int pipefd[2];
    if (pipe(pipefd) != 0)
        return -1;
    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }
    if (pid == 0) {
        close(pipefd[0]);
        if (dup2(pipefd[1], STDOUT_FILENO) < 0)
            _exit(127);
        close(pipefd[1]);
        const char *av[7];
        int i = 0;
        av[i++] = stats;
        av[i++] = classes;
        av[i++] = rules;
        av[i++] = ledger;
        av[i++] = verb;
        if (extra)
            av[i++] = extra;
        av[i] = NULL;
        execv(stats, (char *const *)av);
        _exit(127);
    }
    close(pipefd[1]);
    size_t n = 0;
    char chunk[1024];
    ssize_t r;
    out[0] = '\0';
    while ((r = read(pipefd[0], chunk, sizeof chunk)) > 0) {
        if (n + (size_t)r < cap) {
            memcpy(out + n, chunk, (size_t)r);
            n += (size_t)r;
            out[n] = '\0';
        }
    }
    close(pipefd[0]);
    int st = 0;
    if (waitpid(pid, &st, 0) < 0)
        return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static int parse_stats_value(const char *line, long long *value)
{
    const char *eq = strchr(line, '=');
    if (!eq)
        return 0;
    char *end = NULL;
    errno = 0;
    long long v = strtoll(eq + 1, &end, 10);
    if (errno || end == eq + 1 || (*end && *end != '|' && !isspace((unsigned char)*end)))
        return 0;
    *value = v;
    return 1;
}

struct stats {
    long long turns;
    char result[NAME_CAP];
    char mvp[NAME_CAP];
    long long xp;
};

/* Exactly chim_platform_op's archive parse (GAME turns=, RESULT, MVP xp=). */
static int stats_game(const char *ledger, struct stats *st)
{
    char out[STATS_CAP];
    int rc = run_stats(ledger, "game", NULL, out, sizeof out);
    if (rc != 0) {
        fprintf(stderr, "chim_archive_op: sibling chim_stats_op exited %d for %s\n", rc, ledger);
        return 2;
    }
    long long turns = -1, mvp_xp = -1;
    char result[NAME_CAP] = "", mvp[NAME_CAP] = "";
    int have_game = 0, have_result = 0, have_mvp = 0;
    char *save = NULL;
    for (char *ln = strtok_r(out, "\n", &save); ln; ln = strtok_r(NULL, "\n", &save)) {
        char buf[LINE_CAP];
        snprintf(buf, sizeof buf, "%s", ln);
        char *fld[MAX_FIELDS];
        int nf = split_fields(buf, fld, MAX_FIELDS);
        if (nf < 2)
            continue;
        if (!strcmp(fld[0], "GAME")) {
            for (int i = 1; i < nf; i++) {
                if (!strncmp(fld[i], "turns=", 6)) {
                    long long v;
                    if (!parse_stats_value(fld[i], &v))
                        return die2("malformed GAME turns= in chim_stats_op output");
                    turns = v;
                    have_game = 1;
                }
            }
        } else if (!strcmp(fld[0], "RESULT")) {
            snprintf(result, sizeof result, "%s", fld[1]);
            have_result = result[0] != '\0';
        } else if (!strcmp(fld[0], "MVP")) {
            snprintf(mvp, sizeof mvp, "%s", fld[1]);
            have_mvp = mvp[0] != '\0';
            for (int i = 2; i < nf; i++) {
                if (!strncmp(fld[i], "xp=", 3)) {
                    long long v;
                    if (!parse_stats_value(fld[i], &v))
                        return die2("malformed MVP xp= in chim_stats_op output");
                    mvp_xp = v;
                }
            }
        }
    }
    if (!have_game || !have_result || !have_mvp || turns < 0 || mvp_xp < 0)
        return die2("malformed chim_stats_op output: missing GAME turns=/RESULT/MVP xp=");
    st->turns = turns;
    snprintf(st->result, sizeof st->result, "%s", result);
    snprintf(st->mvp, sizeof st->mvp, "%s", mvp);
    st->xp = mvp_xp;
    return 0;
}

/* ---------- index.pdl rows (the archive authority) ---------- */
struct archrow {
    char name[NAME_CAP];
    long long turns;
    char result[NAME_CAP];
    char mvp[NAME_CAP];
    long long xp;
    char saved[64];
};

static int parse_prefix(const char *field, const char *prefix, long long *v)
{
    size_t pl = strlen(prefix);
    if (strncmp(field, prefix, pl) != 0)
        return 0;
    char *end = NULL;
    errno = 0;
    long long n = strtoll(field + pl, &end, 10);
    if (errno || end == field + pl || *end)
        return 0;
    if (n < 0)
        return 0;
    *v = n;
    return 1;
}

static void arch_row_line(char *buf, size_t cap, const struct archrow *r)
{
    snprintf(buf, cap, "MATCH | %s | turns=%lld | result=%s | mvp=%s | xp=%lld | saved=%s",
             r->name, r->turns, r->result, r->mvp, r->xp, r->saved);
}

/* Reads <archdir>/index.pdl. Missing index = zero rows, ok. */
static int load_rows(struct archrow **rows_out, size_t *n_out)
{
    char path[PATH_MAX];
    join_path(path, sizeof path, g_archdir, "index.pdl");
    FILE *f = fopen(path, "r");
    if (!f) {
        *rows_out = NULL;
        *n_out = 0;
        return 0;
    }
    struct archrow *rows = NULL;
    size_t n = 0, cap = 0;
    char line[LINE_CAP];
    int lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (!*t)
            continue;
        char buf[LINE_CAP];
        snprintf(buf, sizeof buf, "%s", t);
        char *fld[MAX_FIELDS];
        int nf = split_fields(buf, fld, MAX_FIELDS);
        struct archrow r;
        memset(&r, 0, sizeof r);
        int ok = nf == 7 && !strcmp(fld[0], "MATCH") && valid_name(fld[1]);
        if (ok)
            snprintf(r.name, sizeof r.name, "%s", fld[1]);
        long long v;
        if (ok) {
            if (!parse_prefix(fld[2], "turns=", &v))
                ok = 0;
            else
                r.turns = v;
        }
        if (ok) {
            if (!strncmp(fld[3], "result=", 7) && fld[3][7]) {
                snprintf(r.result, sizeof r.result, "%s", fld[3] + 7);
            } else
                ok = 0;
        }
        if (ok) {
            if (!strncmp(fld[4], "mvp=", 4) && fld[4][4]) {
                snprintf(r.mvp, sizeof r.mvp, "%s", fld[4] + 4);
            } else
                ok = 0;
        }
        if (ok) {
            if (!parse_prefix(fld[5], "xp=", &v))
                ok = 0;
            else
                r.xp = v;
        }
        if (ok) {
            if (!strncmp(fld[6], "saved=", 6) && fld[6][6]) {
                snprintf(r.saved, sizeof r.saved, "%s", fld[6] + 6);
            } else
                ok = 0;
        }
        if (!ok) {
            fclose(f);
            free(rows);
            fprintf(stderr, "chim_archive_op: malformed row %d in %s: %s\n", lineno, path, t);
            return 2;
        }
        if (n == cap) {
            cap = cap ? cap * 2 : 16;
            struct archrow *nr = realloc(rows, cap * sizeof *nr);
            if (!nr) {
                fclose(f);
                free(rows);
                return die2("out of memory");
            }
            rows = nr;
        }
        rows[n++] = r;
    }
    fclose(f);
    *rows_out = rows;
    *n_out = n;
    return 0;
}

static int parse_index_arg(const char *s, long long *n)
{
    char *end = NULL;
    errno = 0;
    long long v = strtoll(s, &end, 10);
    if (errno || end == s || *end || v < 1)
        return 0;
    *n = v;
    return 1;
}

/* ---------- save ---------- */
static void clean_partial(const char *dir)
{
    char p[PATH_MAX];
    join_path(p, sizeof p, dir, "match.pdl.tmp");
    remove(p);
    join_path(p, sizeof p, dir, "match.pdl");
    remove(p);
    join_path(p, sizeof p, dir, "charts.html.tmp");
    remove(p);
    join_path(p, sizeof p, dir, "charts.html");
    remove(p);
    rmdir(dir);
}

static int verb_save(const char *ledger, const char *name)
{
    if (!valid_name(name))
        return die2("save needs a name matching [a-z0-9_-]+");
    char dir[PATH_MAX], match[PATH_MAX], charts[PATH_MAX], index[PATH_MAX];
    join_path(dir, sizeof dir, g_archdir, name);
    if (dir_nonempty(dir)) {
        printf("REFUSE | EXISTS\n");
        return 3;
    }
    if (mkdir_p(g_archdir) != 0 || mkdir_p(dir) != 0)
        return die2("cannot create archive folder");
    struct stats st;
    if (stats_game(ledger, &st) != 0) {
        clean_partial(dir);
        return 2;
    }
    join_path(match, sizeof match, dir, "match.pdl");
    if (copy_atomic(ledger, match) != 0) {
        fprintf(stderr, "chim_archive_op: cannot copy %s: %s\n", ledger, strerror(errno));
        clean_partial(dir);
        return 2;
    }
    join_path(charts, sizeof charts, dir, "charts.html");
    char out[STATS_CAP];
    if (run_stats(match, "html", charts, out, sizeof out) != 0) {
        fprintf(stderr, "chim_archive_op: sibling chim_stats_op html failed for %s\n", charts);
        clean_partial(dir);
        return 2;
    }
    struct archrow r;
    memset(&r, 0, sizeof r);
    snprintf(r.name, sizeof r.name, "%s", name);
    r.turns = st.turns;
    snprintf(r.result, sizeof r.result, "%s", st.result);
    snprintf(r.mvp, sizeof r.mvp, "%s", st.mvp);
    r.xp = st.xp;
    now_iso(r.saved, sizeof r.saved);
    char row[LINE_CAP];
    arch_row_line(row, sizeof row, &r);
    join_path(index, sizeof index, g_archdir, "index.pdl");
    FILE *f = fopen(index, "a");
    if (!f) {
        fprintf(stderr, "chim_archive_op: cannot append %s: %s\n", index, strerror(errno));
        clean_partial(dir);
        return 2;
    }
    if (fprintf(f, "%s\n", row) < 0 || fclose(f) != 0) {
        fprintf(stderr, "chim_archive_op: cannot append %s: %s\n", index, strerror(errno));
        clean_partial(dir);
        return 2;
    }
    printf("SAVED | %s | %s\n", name, dir);
    return 0;
}

/* ---------- list / show ---------- */
static void print_row(long long n, const struct archrow *r)
{
    printf("ARCH | %lld | %s | turns=%lld | result=%s | mvp=%s | xp=%lld | %s\n",
           n, r->name, r->turns, r->result, r->mvp, r->xp, r->saved);
}

static int verb_list(void)
{
    struct archrow *rows = NULL;
    size_t n = 0;
    if (load_rows(&rows, &n) != 0)
        return 2;
    if (n == 0)
        printf("ARCH | empty\n");
    for (size_t i = 0; i < n; i++)
        print_row((long long)i + 1, &rows[i]);
    free(rows);
    return 0;
}

static int get_row(long long n, struct archrow *out)
{
    struct archrow *rows = NULL;
    size_t cnt = 0;
    if (load_rows(&rows, &cnt) != 0)
        return 2;
    if (n < 1 || (size_t)n > cnt) {
        free(rows);
        printf("REFUSE | NOARCH\n");
        return 3;
    }
    *out = rows[n - 1];
    free(rows);
    return 0;
}

static int verb_show(long long n)
{
    struct archrow r;
    int rc = get_row(n, &r);
    if (rc != 0)
        return rc;
    print_row(n, &r);
    char dir[PATH_MAX], p[PATH_MAX];
    join_path(dir, sizeof dir, g_archdir, r.name);
    join_path(p, sizeof p, dir, "match.pdl");
    printf("LEDGER | %s\n", p);
    join_path(p, sizeof p, dir, "charts.html");
    if (access(p, R_OK) == 0)
        printf("CHARTS | %s\n", p);
    join_path(p, sizeof p, dir, "replay.html");
    if (access(p, R_OK) == 0)
        printf("REPLAY | %s\n", p);
    return 0;
}

/* ---------- replay ---------- */
struct unit {
    char u[NAME_CAP], sheet[NAME_CAP], ch[NAME_CAP], seat[NAME_CAP], sp[NAME_CAP];
    int x, y, sx, sy, dead, lv;
};

struct event {
    int t;
    char k[16];
    char u[NAME_CAP], tg[NAME_CAP];
    int has_move, fx, fy, tx, ty;
    char text[LINE_CAP];
};

struct sheetent {
    char sheet[NAME_CAP];
    char ch[NAME_CAP];
    char file[NAME_CAP];
};

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static int all_digits(const char *s)
{
    if (!*s)
        return 0;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s))
            return 0;
    return 1;
}

/* <sheet>_<ch>_<x>_<y>.png -> sheet, ch (mk_replay_anim.py's regex). */
static int sprite_key(const char *fname, char *sheet, size_t scap, char *ch, size_t ccap)
{
    size_t len = strlen(fname);
    if (len < 5 || strcmp(fname + len - 4, ".png") != 0)
        return 0;
    char base[NAME_CAP];
    snprintf(base, sizeof base, "%.*s", (int)(len - 4), fname);
    char *p3 = strrchr(base, '_');
    if (!p3)
        return 0;
    *p3 = '\0';
    char *p2 = strrchr(base, '_');
    if (!p2)
        return 0;
    *p2 = '\0';
    char *p1 = strrchr(base, '_');
    if (!p1)
        return 0;
    *p1 = '\0';
    if (!all_digits(p1 + 1) || !all_digits(p2 + 1) || !all_digits(p3 + 1))
        return 0;
    if (!*base)
        return 0;
    snprintf(sheet, scap, "%s", base);
    snprintf(ch, ccap, "%s", p1 + 1);
    return 1;
}

static int find_unit(const struct unit *units, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (!strcmp(units[i].u, name))
            return (int)i;
    return -1;
}

static int parse_xy(const char *s, int *x, int *y)
{
    char *end = NULL;
    errno = 0;
    long vx = strtol(s, &end, 10);
    if (errno || end == s || *end != ',')
        return 0;
    const char *ys = end + 1;
    long vy = strtol(ys, &end, 10);
    if (errno || end == ys || *end)
        return 0;
    *x = (int)vx;
    *y = (int)vy;
    return 1;
}

static int parse_int(const char *s, int *v)
{
    char *end = NULL;
    errno = 0;
    long n = strtol(s, &end, 10);
    if (errno || end == s || *end)
        return 0;
    *v = (int)n;
    return 1;
}

static int parse_xy_ints(const char *sx, const char *sy, int *x, int *y);

struct arrays {
    struct unit *units;
    size_t nunits, capunits;
    struct event *events;
    size_t nevents, capevents;
    int turn, max_t;
};

static int add_event(struct arrays *a, const struct event *e)
{
    if (a->nevents == a->capevents) {
        a->capevents = a->capevents ? a->capevents * 2 : 64;
        struct event *ne = realloc(a->events, a->capevents * sizeof *ne);
        if (!ne)
            return -1;
        a->events = ne;
    }
    a->events[a->nevents++] = *e;
    if (e->t > a->max_t)
        a->max_t = e->t;
    return 0;
}

static int add_unit(struct arrays *a, const struct unit *u)
{
    if (a->nunits == a->capunits) {
        a->capunits = a->capunits ? a->capunits * 2 : 32;
        struct unit *nu = realloc(a->units, a->capunits * sizeof *nu);
        if (!nu)
            return -1;
        a->units = nu;
    }
    a->units[a->nunits++] = *u;
    return 0;
}

/* Parse the ledger rows into the animation state (mk_replay_anim.py's read loop). */
static int read_ledger(const char *ledger, struct arrays *a)
{
    FILE *f = fopen(ledger, "r");
    if (!f) {
        fprintf(stderr, "chim_archive_op: cannot read %s: %s\n", ledger, strerror(errno));
        return 2;
    }
    char line[LINE_CAP];
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (!*t || *t == '#')
            continue;
        char buf[LINE_CAP];
        snprintf(buf, sizeof buf, "%s", t);
        char *fld[MAX_FIELDS];
        int nf = split_fields(buf, fld, MAX_FIELDS);
        if (nf < 1)
            continue;
        const char *k = fld[0];
        if (!strcmp(k, "TURN") && nf >= 2) {
            int tn;
            if (!parse_int(fld[1], &tn))
                continue;
            a->turn = tn;
            struct event e;
            memset(&e, 0, sizeof e);
            e.t = a->turn;
            snprintf(e.k, sizeof e.k, "turn");
            snprintf(e.text, sizeof e.text, "turn %d - %s", tn, nf >= 3 ? fld[2] : "");
            if (add_event(a, &e) != 0)
                goto oom;
        } else if (!strcmp(k, "SPAWN") && nf >= 7) {
            struct unit u;
            memset(&u, 0, sizeof u);
            int x, y;
            if (!parse_xy_ints(fld[5], fld[6], &x, &y))
                continue;
            snprintf(u.u, sizeof u.u, "%s", fld[1]);
            snprintf(u.seat, sizeof u.seat, "%s", fld[2]);
            snprintf(u.sheet, sizeof u.sheet, "%s", fld[3]);
            snprintf(u.ch, sizeof u.ch, "%s", fld[4]);
            u.x = u.sx = x;
            u.y = u.sy = y;
            u.lv = 1;
            int idx = find_unit(a->units, a->nunits, u.u);
            if (idx >= 0)
                a->units[idx] = u;
            else if (add_unit(a, &u) != 0)
                goto oom;
            struct event e;
            memset(&e, 0, sizeof e);
            e.t = a->turn;
            snprintf(e.k, sizeof e.k, "spawn");
            snprintf(e.u, sizeof e.u, "%s", u.u);
            snprintf(e.text, sizeof e.text, "%s enters at %s,%s", u.u, fld[5], fld[6]);
            if (add_event(a, &e) != 0)
                goto oom;
        } else if (!strcmp(k, "MOVE") && nf >= 4) {
            int idx = find_unit(a->units, a->nunits, fld[1]);
            int tx, ty;
            if (idx < 0 || !parse_xy(fld[3], &tx, &ty))
                continue;
            struct unit *u = &a->units[idx];
            struct event e;
            memset(&e, 0, sizeof e);
            e.t = a->turn;
            snprintf(e.k, sizeof e.k, "move");
            snprintf(e.u, sizeof e.u, "%s", fld[1]);
            e.has_move = 1;
            e.fx = u->x;
            e.fy = u->y;
            e.tx = tx;
            e.ty = ty;
            snprintf(e.text, sizeof e.text, "%s moves %d,%d -> %d,%d", fld[1], u->x, u->y, tx, ty);
            u->x = tx;
            u->y = ty;
            if (add_event(a, &e) != 0)
                goto oom;
        } else if (!strcmp(k, "CAPTURE") && nf >= 4) {
            int idx = find_unit(a->units, a->nunits, fld[3]);
            if (idx >= 0)
                a->units[idx].dead = 1;
            struct event e;
            memset(&e, 0, sizeof e);
            e.t = a->turn;
            snprintf(e.k, sizeof e.k, "capture");
            snprintf(e.u, sizeof e.u, "%s", fld[1]);
            snprintf(e.tg, sizeof e.tg, "%s", fld[3]);
            snprintf(e.text, sizeof e.text, "%s captures %s at %s", fld[1], fld[3],
                     nf >= 5 ? fld[4] : "");
            if (add_event(a, &e) != 0)
                goto oom;
        } else if (!strcmp(k, "LEVEL") && nf >= 3) {
            int idx = find_unit(a->units, a->nunits, fld[1]);
            int lv;
            if (idx < 0 || !parse_int(fld[2], &lv))
                continue;
            a->units[idx].lv = lv;
            struct event e;
            memset(&e, 0, sizeof e);
            e.t = a->turn;
            snprintf(e.k, sizeof e.k, "level");
            snprintf(e.u, sizeof e.u, "%s", fld[1]);
            snprintf(e.text, sizeof e.text, "%s reaches level %d", fld[1], lv);
            if (add_event(a, &e) != 0)
                goto oom;
        } else if (!strcmp(k, "SKILL") && nf >= 2) {
            struct event e;
            memset(&e, 0, sizeof e);
            e.t = a->turn;
            snprintf(e.k, sizeof e.k, "skill");
            snprintf(e.u, sizeof e.u, "%s", fld[1]);
            snprintf(e.text, sizeof e.text, "%s casts %s", fld[1], nf >= 3 ? fld[2] : "");
            if (add_event(a, &e) != 0)
                goto oom;
        } else if (!strcmp(k, "EVOLVE") && nf >= 4) {
            struct event e;
            memset(&e, 0, sizeof e);
            e.t = a->turn;
            snprintf(e.k, sizeof e.k, "evolve");
            snprintf(e.u, sizeof e.u, "%s", fld[1]);
            snprintf(e.text, sizeof e.text, "%s evolves %s -> %s", fld[1], fld[2], fld[3]);
            if (add_event(a, &e) != 0)
                goto oom;
        } else if (!strcmp(k, "RESULT") && nf >= 2) {
            struct event e;
            memset(&e, 0, sizeof e);
            e.t = a->turn;
            snprintf(e.k, sizeof e.k, "result");
            snprintf(e.text, sizeof e.text, "RESULT: winner %s after %s turns",
                     nf >= 3 ? fld[2] : "?", nf >= 5 ? fld[4] : "?");
            if (add_event(a, &e) != 0)
                goto oom;
        }
    }
    fclose(f);
    return 0;
oom:
    fclose(f);
    return die2("out of memory");
}

static int parse_xy_ints(const char *sx, const char *sy, int *x, int *y)
{
    return parse_int(sx, x) && parse_int(sy, y);
}

static void json_str(FILE *o, const char *s)
{
    fputc('"', o);
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        unsigned char c = *p;
        if (c == '"' || c == '\\') {
            fputc('\\', o);
            fputc(c, o);
        } else if (c == '<') {
            fputs("\\u003c", o);
        } else if (c == '>') {
            fputs("\\u003e", o);
        } else if (c == '&') {
            fputs("\\u0026", o);
        } else if (c < 0x20) {
            fprintf(o, "\\u%04x", c);
        } else {
            fputc(c, o);
        }
    }
    fputc('"', o);
}

static void html_escape(FILE *o, const char *s)
{
    for (; *s; s++) {
        if (*s == '&')
            fputs("&amp;", o);
        else if (*s == '<')
            fputs("&lt;", o);
        else if (*s == '>')
            fputs("&gt;", o);
        else if (*s == '"')
            fputs("&quot;", o);
        else
            fputc(*s, o);
    }
}

/* The sprite filenames in <appdir>/sprites, sorted, first per (sheet,ch). */
static int load_sheets(const char *spritesdir, struct sheetent **out, size_t *n_out)
{
    DIR *d = opendir(spritesdir);
    if (!d)
        return -1;
    char **names = NULL;
    size_t n = 0, cap = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.')
            continue;
        if (n == cap) {
            cap = cap ? cap * 2 : 64;
            char **nn = realloc(names, cap * sizeof *nn);
            if (!nn) {
                closedir(d);
                for (size_t i = 0; i < n; i++)
                    free(names[i]);
                free(names);
                return -1;
            }
            names = nn;
        }
        names[n] = strdup(e->d_name);
        if (!names[n]) {
            closedir(d);
            for (size_t i = 0; i < n; i++)
                free(names[i]);
            free(names);
            return -1;
        }
        n++;
    }
    closedir(d);
    qsort(names, n, sizeof *names, cmp_str);
    struct sheetent *ents = NULL;
    size_t ne = 0, cape = 0;
    for (size_t i = 0; i < n; i++) {
        char sheet[NAME_CAP], ch[NAME_CAP];
        if (sprite_key(names[i], sheet, sizeof sheet, ch, sizeof ch)) {
            int seen = 0;
            for (size_t j = 0; j < ne; j++)
                if (!strcmp(ents[j].sheet, sheet) && !strcmp(ents[j].ch, ch)) {
                    seen = 1;
                    break;
                }
            if (!seen) {
                if (ne == cape) {
                    cape = cape ? cape * 2 : 32;
                    struct sheetent *nn = realloc(ents, cape * sizeof *nn);
                    if (!nn) {
                        for (size_t k = 0; k < n; k++)
                            free(names[k]);
                        free(names);
                        free(ents);
                        return -1;
                    }
                    ents = nn;
                }
                snprintf(ents[ne].sheet, sizeof ents[ne].sheet, "%s", sheet);
                snprintf(ents[ne].ch, sizeof ents[ne].ch, "%s", ch);
                snprintf(ents[ne].file, sizeof ents[ne].file, "%s", names[i]);
                ne++;
            }
        }
    }
    for (size_t k = 0; k < n; k++)
        free(names[k]);
    free(names);
    *out = ents;
    *n_out = ne;
    return 0;
}

static void read_mapdir(const char *appdir, char *out, size_t cap)
{
    char ptr[PATH_MAX];
    join_path(ptr, sizeof ptr, appdir, "state/match_map.txt");
    out[0] = '\0';
    FILE *f = fopen(ptr, "r");
    if (!f)
        return;
    char line[PATH_MAX];
    if (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        snprintf(out, cap, "%s", t);
    }
    fclose(f);
}

static void abs_path(const char *in, char *out, size_t cap)
{
    if (in[0] == '/') {
        snprintf(out, cap, "%s", in);
        return;
    }
    char cwd[PATH_MAX];
    if (!getcwd(cwd, sizeof cwd)) {
        snprintf(out, cap, "%s", in);
        return;
    }
    size_t cl = strlen(cwd), il = strlen(in);
    if (cl + 1 + il + 1 > cap) {
        snprintf(out, cap, "%s", in);
        return;
    }
    memcpy(out, cwd, cl);
    out[cl] = '/';
    memcpy(out + cl + 1, in, il + 1);
}

static void out_dir_of(const char *path, char *dir, size_t cap)
{
    snprintf(dir, cap, "%s", path);
    char *s = strrchr(dir, '/');
    if (s)
        *s = '\0';
    else
        snprintf(dir, cap, ".");
}

static void emit_js(FILE *o, int max_t);

/* Writes the replay page for row r into outpath. */
static int write_replay(const struct archrow *r, const char *outpath)
{
    char dir[PATH_MAX], match[PATH_MAX], sprites[PATH_MAX];
    join_path(dir, sizeof dir, g_archdir, r->name);
    join_path(match, sizeof match, dir, "match.pdl");
    join_path(sprites, sizeof sprites, g_appdir, "sprites");

    char mapdir[PATH_MAX];
    read_mapdir(g_appdir, mapdir, sizeof mapdir);
    char mapimg[PATH_MAX];
    if (mapdir[0])
        join_path(mapimg, sizeof mapimg, mapdir, "map.painted.png");
    else
        mapimg[0] = '\0';
    if (!mapdir[0] || access(mapimg, R_OK) != 0) {
        char ptr[PATH_MAX];
        join_path(ptr, sizeof ptr, g_appdir, "state/match_map.txt");
        printf("MISSINGMAP | %s\n", mapdir[0] ? mapimg : ptr);
        return 2;
    }

    char outabs[PATH_MAX], outdir[PATH_MAX];
    abs_path(outpath, outabs, sizeof outabs);
    out_dir_of(outabs, outdir, sizeof outdir);
    if (mkdir_p(outdir) != 0)
        return die2("cannot create replay output folder");
    char spdir[PATH_MAX], board[PATH_MAX];
    join_path(spdir, sizeof spdir, outdir, "sprites");
    if (mkdir_p(spdir) != 0)
        return die2("cannot create replay sprites folder");
    join_path(board, sizeof board, outdir, "board.png");
    if (copy_plain(mapimg, board) != 0) {
        printf("MISSINGMAP | %s\n", mapimg);
        return 2;
    }

    struct arrays a;
    memset(&a, 0, sizeof a);
    if (read_ledger(match, &a) != 0) {
        free(a.units);
        free(a.events);
        return 2;
    }

    struct sheetent *sheets = NULL;
    size_t nsheets = 0;
    if (load_sheets(sprites, &sheets, &nsheets) != 0)
        nsheets = 0; /* no sprite sheet: every unit renders as '?' */
    for (size_t i = 0; i < a.nunits; i++) {
        struct unit *u = &a.units[i];
        u->sp[0] = '\0';
        for (size_t j = 0; j < nsheets; j++) {
            if (!strcmp(sheets[j].sheet, u->sheet) && !strcmp(sheets[j].ch, u->ch)) {
                snprintf(u->sp, sizeof u->sp, "%s", sheets[j].file);
                break;
            }
        }
        if (u->sp[0]) {
            char src[PATH_MAX], dst[PATH_MAX];
            join_path(src, sizeof src, sprites, u->sp);
            join_path(dst, sizeof dst, spdir, u->sp);
            if (access(dst, F_OK) != 0 && copy_plain(src, dst) != 0)
                u->sp[0] = '\0'; /* missing sprite: '?' div, never a crash */
        }
    }
    free(sheets);

    char tmp[PATH_MAX + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", outabs);
    FILE *o = fopen(tmp, "w");
    if (!o) {
        fprintf(stderr, "chim_archive_op: cannot write %s: %s\n", outabs, strerror(errno));
        free(a.units);
        free(a.events);
        return 2;
    }

    size_t ncap = 0, nlv = 0, nsk = 0;
    for (size_t i = 0; i < a.nevents; i++) {
        if (!strcmp(a.events[i].k, "capture"))
            ncap++;
        else if (!strcmp(a.events[i].k, "level"))
            nlv++;
        else if (!strcmp(a.events[i].k, "skill"))
            nsk++;
    }

    fputs("<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">\n"
          "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n"
          "<title>Chimochio animated replay</title>\n"
          "<style>\n"
          "body{font-family:ui-sans-serif,system-ui,sans-serif;margin:0;background:#0f1115;color:#e8e8e8}\n"
          "main{max-width:760px;margin:0 auto;padding:18px}\n"
          "h1{color:#ffd75a;font-size:1.3em}\n"
          "#wrap{position:relative;background:#0d0d0d;border:1px solid #2a2f3a;border-radius:10px;overflow:hidden;width:100%}\n"
          "#wrap img.board{display:block;width:100%;image-rendering:pixelated}\n"
          ".unit{position:absolute;width:2.38%;height:auto;image-rendering:pixelated;transition:left .25s,top .25s;pointer-events:none}\n"
          ".unit.dead{opacity:.15;filter:grayscale(1)}\n"
          ".cap{position:absolute;font-size:20px;pointer-events:none;animation:pop .8s ease-out forwards}\n"
          "@keyframes pop{0%{transform:scale(.4);opacity:0}30%{transform:scale(1.3);opacity:1}100%{transform:scale(1);opacity:0}}\n"
          "#ctl{display:flex;gap:8px;align-items:center;margin:10px 0}\n"
          "button{background:#2a2a2a;color:#eee;border:1px solid #444;border-radius:6px;padding:5px 12px;cursor:pointer}\n"
          "input[type=range]{flex:1}\n"
          "#log{height:130px;overflow:auto;font-size:.85em;color:#9c9;font-family:ui-monospace,monospace;background:#0d1512;border:1px solid #253;border-radius:6px;padding:6px}\n"
          ".pill{display:inline-block;padding:2px 8px;border-radius:999px;background:#1a1f29;border:1px solid #2a2f3a;margin-right:6px;font-size:.85em}\n"
          "</style></head><body><main>\n"
          "<h1>\xf0\x9f\x8e\xac Chimochio - animated replay</h1>\n"
          "<div>",
          o);
    /* summary pills, exactly mk_replay_anim.py's five lines */
    {
        char pill[NAME_CAP + 64];
        int first = 1;
        for (int i = 0; i < 5; i++) {
            const char *fmt = NULL;
            long long val = 0;
            switch (i) {
            case 0:
                fmt = "\xf0\x9f\x8e\xb2 %lld pieces";
                val = (long long)a.nunits;
                break;
            case 1:
                fmt = "\xe2\x8f\xb1\xef\xb8\x8f %lld turns";
                val = a.max_t;
                break;
            case 2:
                fmt = "\xe2\x9a\x94\xef\xb8\x8f %lld captures";
                val = (long long)ncap;
                break;
            case 3:
                fmt = "\xe2\xac\x86\xef\xb8\x8f %lld level-ups";
                val = (long long)nlv;
                break;
            default:
                fmt = "\xe2\x9c\xa8 %lld skills";
                val = (long long)nsk;
                break;
            }
            snprintf(pill, sizeof pill, fmt, val);
            if (!first)
                fputc(' ', o);
            first = 0;
            fputs("<span class=\"pill\">", o);
            html_escape(o, pill);
            fputs("</span>", o);
        }
    }
    fputs("</div>\n"
          "<div id=\"wrap\"><img class=\"board\" src=\"board.png\" alt=\"map\"></div>\n"
          "<div id=\"ctl\">\n"
          " <button id=\"play\">\xe2\x96\xb6 play</button>\n"
          " <button id=\"step\">step</button>\n"
          " <input id=\"slider\" type=\"range\" min=\"0\" max=\"",
          o);
    fprintf(o, "%d", a.max_t);
    fputs("\" value=\"0\">\n"
          " <span id=\"tn\">turn 0</span>\n"
          "</div>\n"
          "<div id=\"log\"></div>\n"
          "<script>\n"
          "const D = ",
          o);

    /* ---- the JSON data ---- */
    fprintf(o, "{\"w\":%d,\"h\":%d,\"maxT\":%d,\"events\":[", BOARD_W, BOARD_H, a.max_t);
    for (size_t i = 0; i < a.nevents; i++) {
        const struct event *e = &a.events[i];
        if (i)
            fputc(',', o);
        fprintf(o, "{\"t\":%d,\"k\":", e->t);
        json_str(o, e->k);
        if (e->u[0]) {
            fputs(",\"u\":", o);
            json_str(o, e->u);
        }
        if (e->tg[0]) {
            fputs(",\"tg\":", o);
            json_str(o, e->tg);
        }
        if (e->has_move)
            fprintf(o, ",\"fx\":%d,\"fy\":%d,\"tx\":%d,\"ty\":%d", e->fx, e->fy, e->tx, e->ty);
        fputs(",\"x\":", o);
        json_str(o, e->text);
        fputc('}', o);
    }
    fputs("],\"units\":[", o);
    for (size_t i = 0; i < a.nunits; i++) {
        const struct unit *u = &a.units[i];
        if (i)
            fputc(',', o);
        fputs("{\"u\":", o);
        json_str(o, u->u);
        fputs(",\"sheet\":", o);
        json_str(o, u->sheet);
        fputs(",\"ch\":", o);
        json_str(o, u->ch);
        fputs(",\"seat\":", o);
        json_str(o, u->seat);
        fprintf(o, ",\"x\":%d,\"y\":%d,\"sx\":%d,\"sy\":%d,\"dead\":%s,\"lv\":%d,\"sp\":",
                u->x, u->y, u->sx, u->sy, u->dead ? "true" : "false", u->lv);
        json_str(o, u->sp);
        fputc('}', o);
    }
    fputs("],\"spawn\":{", o);
    for (size_t i = 0; i < a.nunits; i++) {
        const struct unit *u = &a.units[i];
        if (i)
            fputc(',', o);
        json_str(o, u->u);
        fprintf(o, ":{\"x\":%d,\"y\":%d}", u->sx, u->sy);
    }
    fputs("}};\n", o);

    emit_js(o, a.max_t);

    int bad = ferror(o);
    if (fclose(o) != 0 || bad) {
        remove(tmp);
        free(a.units);
        free(a.events);
        return die2("cannot write replay page");
    }
    if (rename(tmp, outabs) != 0) {
        remove(tmp);
        free(a.units);
        free(a.events);
        return die2("cannot install replay page");
    }
    printf("REPLAY | %s | turns=%d | events=%zu\n", outabs, a.max_t, a.nevents);
    free(a.units);
    free(a.events);
    return 0;
}

static void emit_js(FILE *o, int max_t)
{
    (void)max_t;
    fputs("const TILE = 24, TW = D.w, TH = D.h;\n"
          "const wrap = document.getElementById('wrap');\n"
          "const logEl = document.getElementById('log');\n"
          "const slider = document.getElementById('slider');\n"
          "const tn = document.getElementById('tn');\n"
          "// build unit elements from their FINAL state, then rewind/replay events\n"
          "const els = {};\n"
          "for (const u of D.units) {\n"
          "  const e = document.createElement(u.sp ? 'img' : 'div');\n"
          "  if (u.sp) { e.src = 'sprites/' + u.sp; e.className = 'unit'; }\n"
          "  else { e.className = 'unit'; e.textContent = '?'; }\n"
          "  e.title = u.u;\n"
          "  wrap.appendChild(e); els[u.u] = e;\n"
          "}\n"
          "const state = {}; for (const u of D.units) state[u.u] = {x:u.x, y:u.y, dead:u.dead, seen:false};\n"
          "let cursor = 0, turn = 0;\n"
          "function place(u) {\n"
          "  const s = state[u], e = els[u];\n"
          "  if (!s.seen) { e.style.display = 'none'; return; }\n"
          "  e.style.display = '';\n"
          "  e.style.left = (s.x / TW * 100) + '%';\n"
          "  e.style.top = (s.y / TH * 100) + '%';\n"
          "  e.classList.toggle('dead', !!s.dead);\n"
          "}\n"
          "function reset() { cursor = 0; turn = 0; for (const u of D.units) state[u.u] = {x:u.x,y:u.y,dead:u.dead,seen:false};\n"
          "  for (const u of D.units) place(u.u);\n"
          "  logEl.innerHTML = ''; slider.value = 0; tn.textContent = 'turn 0'; }\n"
          "const SPAWN = D.spawn || {};\n"
          "function apply(e) {\n"
          "  if (e.k === 'turn') turn = e.t;\n"
          "  else if (e.k === 'spawn') { state[e.u] = {x:SPAWN[e.u].x, y:SPAWN[e.u].y, dead:false, seen:true}; place(e.u); }\n"
          "  else if (e.k === 'move') { state[e.u].x = e.tx; state[e.u].y = e.ty; place(e.u); }\n"
          "  else if (e.k === 'capture') { state[e.tg] && (state[e.tg].dead = true, place(e.tg));\n"
          "    const cap=document.createElement('div'); cap.className='cap'; cap.textContent='\xf0\x9f\x92\xa5';\n"
          "    cap.style.left=(state[e.tg]?state[e.tg].x:0)/TW*100+'%'; cap.style.top=(state[e.tg]?state[e.tg].y:0)/TH*100+'%';\n"
          "    wrap.appendChild(cap); setTimeout(()=>cap.remove(),900); }\n"
          "  else if (e.k === 'level') { const el=els[e.u]; if(el){const b=document.createElement('div');b.className='cap';b.textContent='\xe2\xac\x86\xef\xb8\x8f';b.style.left=(state[e.u].x/TW*100)+'%';b.style.top=(state[e.u].y/TH*100)+'%';wrap.appendChild(b);setTimeout(()=>b.remove(),900);} }\n"
          "  if (e.x) { const d=document.createElement('div'); d.textContent = 'T' + e.t + ' ' + e.x; logEl.appendChild(d); logEl.scrollTop = logEl.scrollHeight; }\n"
          "}\n"
          "function step() { if (cursor >= D.events.length) return false; apply(D.events[cursor++]); slider.value = turn; tn.textContent = 'turn ' + turn; return true; }\n"
          "let timer = null;\n"
          "document.getElementById('play').onclick = () => {\n"
          "  if (timer) { clearInterval(timer); timer = null; document.getElementById('play').textContent = '\xe2\x96\xb6 play'; return; }\n"
          "  document.getElementById('play').textContent = '\xe2\x8f\xb8 pause';\n"
          "  timer = setInterval(() => { if (!step()) { clearInterval(timer); timer = null; document.getElementById('play').textContent = '\xe2\x96\xb6 play'; } }, 220);\n"
          "};\n"
          "document.getElementById('step').onclick = step;\n"
          "slider.oninput = () => { const target = +slider.value; if (target < turn) { location.reload(); return; } while (turn < target && step()) {} };\n"
          "const q = new URLSearchParams(location.search);\n"
          "if (q.has('t')) { const target = +q.get('t'); while (turn < target && step()) {} }\n"
          "if (q.has('clean')) { document.getElementById('ctl').style.display = 'none'; logEl.style.display = 'none'; }\n"
          "</script></body></html>\n",
          o);
}

static int verb_replay(long long n, const char *out)
{
    struct archrow r;
    int rc = get_row(n, &r);
    if (rc != 0)
        return rc;
    char def[PATH_MAX];
    join_path(def, sizeof def, g_archdir, r.name);
    size_t dl = strlen(def);
    snprintf(def + dl, sizeof def - dl, "/replay.html");
    return write_replay(&r, out ? out : def);
}

/* ---------- film ---------- */
static int run_prog(char *const argv[])
{
    pid_t pid = fork();
    if (pid < 0)
        return -1;
    if (pid == 0) {
        execvp(argv[0], argv);
        _exit(127);
    }
    int st = 0;
    if (waitpid(pid, &st, 0) < 0)
        return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* Best-effort recursive remove (the throwaway chrome profile). */
static void rm_rf(const char *path)
{
    DIR *d = opendir(path);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
                continue;
            char child[PATH_MAX];
            join_path(child, sizeof child, path, e->d_name);
            struct stat sb;
            if (lstat(child, &sb) == 0 && S_ISDIR(sb.st_mode))
                rm_rf(child);
            else
                unlink(child);
        }
        closedir(d);
    }
    rmdir(path);
}

static int verb_film(long long n, const char *outdir)
{
    if (!find_in_path("google-chrome") || !find_in_path("ffmpeg")) {
        printf("REFUSE | NOCHROME\n");
        return 3;
    }
    struct archrow r;
    int rc = get_row(n, &r);
    if (rc != 0)
        return rc;
    char replay[PATH_MAX];
    join_path(replay, sizeof replay, g_archdir, r.name);
    size_t dl = strlen(replay);
    snprintf(replay + dl, sizeof replay - dl, "/replay.html");
    rc = write_replay(&r, replay);
    if (rc != 0)
        return rc;

    /* the animation's own turn count, capped by FILM_MAX_TURNS */
    char dir[PATH_MAX], match[PATH_MAX];
    join_path(dir, sizeof dir, g_archdir, r.name);
    join_path(match, sizeof match, dir, "match.pdl");
    struct arrays a;
    memset(&a, 0, sizeof a);
    if (read_ledger(match, &a) != 0) {
        free(a.units);
        free(a.events);
        return 2;
    }
    int turns = a.max_t;
    free(a.units);
    free(a.events);
    const char *capenv = getenv("FILM_MAX_TURNS");
    if (capenv && *capenv) {
        int cap;
        if (!parse_int(capenv, &cap) || cap < 0) {
            fprintf(stderr, "chim_archive_op: bad FILM_MAX_TURNS=%s\n", capenv);
            return 2;
        }
        if (cap < turns)
            turns = cap;
    }
    if (mkdir_p(outdir) != 0)
        return die2("cannot create film output folder");

    char profile[PATH_MAX];
    snprintf(profile, sizeof profile, "/tmp/chim_arch_chrome_XXXXXX");
    if (!mkdtemp(profile))
        return die2("cannot create chrome profile dir");

    char replayabs[PATH_MAX];
    abs_path(replay, replayabs, sizeof replayabs);

    int frames = 0;
    for (int t = 0; t <= turns; t++) {
        char url[PATH_MAX * 2], shot[PATH_MAX];
        snprintf(url, sizeof url, "file://%s?t=%d&clean=1", replayabs, t);
        snprintf(shot, sizeof shot, "%s/f%03d.png", outdir, t);
        char udd[PATH_MAX + 32];
        snprintf(udd, sizeof udd, "--user-data-dir=%s", profile);
        char winsz[64];
        snprintf(winsz, sizeof winsz, "--window-size=760,1250");
        char vtb[64];
        snprintf(vtb, sizeof vtb, "--virtual-time-budget=4000");
        char sshot[PATH_MAX + 32];
        snprintf(sshot, sizeof sshot, "--screenshot=%s", shot);
        char *av[] = { (char *)"google-chrome", (char *)"--headless=new",
                       (char *)"--disable-gpu", (char *)"--no-sandbox", udd,
                       winsz, vtb, sshot, url, NULL };
        int prc = run_prog(av);
        if (prc != 0) {
            fprintf(stderr, "chim_archive_op: chrome exited %d for turn %d\n", prc, t);
            rm_rf(profile);
            return 2;
        }
        frames++;
    }
    rm_rf(profile);

    char pattern[PATH_MAX], mp4[PATH_MAX];
    snprintf(pattern, sizeof pattern, "%s/f%%03d.png", outdir);
    snprintf(mp4, sizeof mp4, "%s/match.mp4", outdir);
    char *fav[] = { (char *)"ffmpeg", (char *)"-y", (char *)"-framerate", (char *)"2",
                    (char *)"-i", pattern, (char *)"-c:v", (char *)"libx264",
                    (char *)"-pix_fmt", (char *)"yuv420p", mp4, NULL };
    int frc = run_prog(fav);
    if (frc != 0) {
        fprintf(stderr, "chim_archive_op: ffmpeg exited %d\n", frc);
        return 2;
    }
    printf("FILM | %s | frames=%d\n", mp4, frames);
    return 0;
}

/* ---------- main ---------- */
static void usage(void)
{
    fprintf(stderr,
            "usage: chim_archive_op <appdir> <archdir> save <ledger> <name>\n"
            "       chim_archive_op <appdir> <archdir> list\n"
            "       chim_archive_op <appdir> <archdir> show <n>\n"
            "       chim_archive_op <appdir> <archdir> replay <n> [out.html]\n"
            "       chim_archive_op <appdir> <archdir> film <n> <outdir>\n");
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        usage();
        return 2;
    }
    g_appdir = argv[1];
    static char arch[PATH_MAX];
    if (!strcmp(argv[2], "-")) {
        join_path(arch, sizeof arch, g_appdir, "matches");
        g_archdir = arch;
    } else {
        g_archdir = argv[2];
    }
    snprintf(g_argv0dir, sizeof g_argv0dir, "%s", argv[0]);
    char *slash = strrchr(g_argv0dir, '/');
    if (slash)
        *slash = '\0';
    else
        snprintf(g_argv0dir, sizeof g_argv0dir, ".");

    const char *verb = argv[3];
    if (!strcmp(verb, "save")) {
        if (argc != 6) {
            usage();
            return 2;
        }
        return verb_save(argv[4], argv[5]);
    }
    if (!strcmp(verb, "list")) {
        if (argc != 4) {
            usage();
            return 2;
        }
        return verb_list();
    }
    if (!strcmp(verb, "show")) {
        long long n;
        if (argc != 5 || !parse_index_arg(argv[4], &n)) {
            usage();
            return 2;
        }
        return verb_show(n);
    }
    if (!strcmp(verb, "replay")) {
        long long n;
        if ((argc != 5 && argc != 6) || !parse_index_arg(argv[4], &n)) {
            usage();
            return 2;
        }
        return verb_replay(n, argc == 6 ? argv[5] : NULL);
    }
    if (!strcmp(verb, "film")) {
        long long n;
        if (argc != 6 || !parse_index_arg(argv[4], &n)) {
            usage();
            return 2;
        }
        return verb_film(n, argv[5]);
    }
    usage();
    return 2;
}
