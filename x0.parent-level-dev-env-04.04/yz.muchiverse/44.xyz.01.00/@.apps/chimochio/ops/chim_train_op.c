/*
 * chim_train_op -- Chimochio OUTSIDE-GAME training dojo (2026-12-15).
 *
 * Usage: chim_train_op <appdir> <mapdir> <trainledger> <verb> [args]
 *   <appdir> holds rules.pdl + data/classes.pdl; <mapdir> is passed
 *   through to the sibling play op untouched (its skill/capture/pass
 *   verbs do not read mapdir files).
 *
 * A TRAIN LEDGER is its own authority, separate from any game ledger:
 * a trainee piece (P1, human) drills against one stationary dummy
 * (P2, kind ai). This op NEVER writes a game ledger. Earned XP/LEVEL
 * reach a game ledger only when a human reviews the rows printed by
 * `promote` and appends them by hand (see PROMOTE below).
 *
 * Verbs:
 *   init <unit> <sheet> <char> <x> <y> <dummy-sheet> <dx> <dy>
 *     REFUSE | EXISTS (exit 3, nothing written) if the trainledger
 *     exists and is non-empty; an existing EMPTY file is replaced.
 *     Else writes ATOMICALLY (mkstemp beside the ledger + rename;
 *     the ledger is never half-written):
 *       # train ledger (dojo authority, not a game ledger)
 *       SEAT | P1 | NW | human | P1
 *       SEAT | P2 | SE | ai | P2
 *       SPAWN | <unit> | P1 | <sheet> | <char> | <x> | <y>
 *       SPAWN | dummy | P2 | <dummy-sheet> | 0 | <dx> | <dy>
 *       TURN | 1 | P1 | <t_ms>
 *     The dummy's unit id is the fixed token "dummy" (so <unit> must
 *     not be "dummy": usage error exit 2). The P2 seat kind is "ai"
 *     to document that the dummy is machine-held -- but nothing here
 *     ever acts for P2 (see drill-pass). Adjacency/range are NOT
 *     pre-checked: drills validate (skill range, capture adjacency)
 *     exactly as in a game. Prints
 *       INIT | <trainledger> | <unit> vs dummy
 *   drill-skill <unit> <skill> <tx> <ty>
 *     Runs sibling chim_play_op.+x ... skill <unit> <skill> <tx> <ty>
 *     on the trainledger and relays its stdout verbatim (OK / SKILLED
 *     / XPAWARD / LEVELLED / REFUSE lines). On its success (exit 0)
 *     appends
 *       TRAIN | <unit> | skill:<skill> | turn | <turncounter>
 *     and prints "DRILLED | <unit> skill:<skill>". On REFUSE relays,
 *     appends NOTHING (no TRAIN row), exits 3; exit 2 propagates.
 *     INTENDED (not a leak): play_op's xp_award wiring runs on the
 *     trainledger too, appending XP (+LEVEL/EFFECT on level-up) rows
 *     using the game rules.pdl xp_* amounts. Train XP is REAL XP
 *     derivation over the train ledger; that is exactly what
 *     `promote` later reviews. The TRAIN row is dojo bookkeeping on
 *     top, never a substitute for the XP rows.
 *   drill-capture <unit> <tx> <ty>
 *     Target = the living unit at tile (<tx>,<ty>), found via sibling
 *     chim_unit_at_op.+x <trainledger> unit <tx> <ty> (chosen over a
 *     local replay so there is ONE definition of "unit at tile";
 *     that op excludes CAPTURE targets, i.e. dead units, so a dead
 *     dummy refuses here as REFUSE | NONE before play is even run --
 *     and would refuse naturally in play too). No unit: relay
 *     REFUSE | NONE, append nothing, exit 3. Else runs sibling play
 *     capture <unit> <target>, relays stdout; on success appends
 *       TRAIN | <unit> | capture:<target> | turn | <turncounter>
 *     and prints "DRILLED | <unit> capture:<target>". Refusals
 *     (NOTURN/NORANGE/WEAK/...) relayed, nothing appended, exit 3.
 *   drill-pass
 *     Runs sibling play pass: appends PASS + TURN, next seat cycles
 *     P1 -> P2 -> P1 ... and prints "TURN | <n> | <seat>". THE DRILL
 *     RHYTHM: the dummy seat P2 is never auto-played here -- it does
 *     not move, cast, or pass on its own. drill-pass exists precisely
 *     to step OVER the dummy's turn: at a P2 turn, a drill-skill by
 *     the P1 trainee refuses NOTURN until the next drill-pass brings
 *     P1 back. Two consecutive drill-passes = one full round.
 *     This op appends no TRAIN row for a pass.
 *   status <unit>
 *     Runs sibling chim_xp_op.+x <classes> <rules> <trainledger>
 *     show <unit> and relays its line. On success then prints
 *       TRAINED | <unit> | drills=<n>
 *     (n = TRAIN rows naming <unit>, replayed locally). On xp_op
 *     REFUSE (e.g. NOUNIT) relays it, prints no TRAINED line, exit 3.
 *   promote <unit>
 *     DERIVE-ONLY: appends nothing anywhere. Runs xp_op show +
 *     levelup on the trainledger (the show LINE is not relayed on
 *     success: "xp=<n>" is not an appendable ledger row, and the
 *     printed rows below must be exact). Refusals: NOUNIT (xp_op show
 *     REFUSE relayed, exit 3), NOTRAINED (derived xp == 0:
 *     "REFUSE | NOTRAINED", exit 3, nothing else printed), and any
 *     levelup refusal (e.g. NORULE/DEAD) relayed, exit 3.
 *     On success prints the exact rows a human should review and
 *     append to a GAME ledger themselves:
 *       PROMOTE | <unit> | train=<trainledger>
 *       XP | <unit> | <total_xp> | train:<drills>
 *       LEVEL | <unit> | <lv>                                  (only if
 *       EFFECT | <unit> | levelup | <mhp> | <mmp> | none | 0    levelup
 *                                                                has deltas)
 *     <total_xp> is xp_op show's derived sum on the trainledger;
 *     <drills> is the TRAIN-row count for <unit>. Note play's
 *     xp_award already appends LEVEL/EFFECT to the TRAIN ledger when
 *     a drill levels the trainee, so levelup here usually reports
 *     nochange and promote prints only PROMOTE+XP -- the LEVEL is
 *     already earned in the train ledger and the XP total carries
 *     the derived level with it. LEVEL/EFFECT print only when the
 *     train ledger holds XP without a matching LEVEL row.
 *     DUPLICATE WARNING (v1): promoting the same training twice
 *     double-counts -- the game-ledger XP row would be appended
 *     twice and xp_op would sum both. There is NO guard in v1; it
 *     is the caller's (human reviewer's) responsibility. Phase 2
 *     guard, named: a promote provenance check (refuse if the game
 *     ledger already carries an XP row with source train:<n> for
 *     this unit / a PROMOTE ledger row) before appending.
 *
 * Turn counter for TRAIN rows = count of TURN rows in the trainledger
 * at append time (same definition play_op uses for cd_until).
 *
 * Siblings resolved from argv[0]'s directory (play_op style):
 * chim_play_op.+x, chim_xp_op.+x, chim_unit_at_op.+x. Classes file =
 * <appdir>/data/classes.pdl, rules = <appdir>/rules.pdl.
 * File/usage errors: stderr, exit 2. Refusals: "REFUSE | <CODE>" on
 * stdout, exit 3. Parsing/run_sibling copied from chim_play_op.c.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>

#define LINE_CAP 8192
#define NAME_CAP 128
#define MAX_FIELDS 16

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_train_op: %s: %s\n", path, msg);
    exit(2);
}

static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q)
        die2(what, "out of memory");
    return q;
}

static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s))
        s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
    return s;
}

/* Split a line on '|' in place; trim each field. Returns field count. */
static int split_fields(char *line, char *fields[], int maxf)
{
    int n = 0;
    char *p = line;
    for (;;) {
        char *bar = strchr(p, '|');
        if (bar)
            *bar = '\0';
        if (n < maxf)
            fields[n] = trim(p);
        n++;
        if (!bar)
            break;
        p = bar + 1;
    }
    return n;
}

/* Strict whole-string integer parse. Returns 1 on success. */
static int parse_ll(const char *s, long long *out)
{
    char *end = NULL;
    long long v;
    if (!s || !*s)
        return 0;
    errno = 0;
    v = strtoll(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0')
        return 0;
    *out = v;
    return 1;
}

static int parse_int_strict(const char *s, int *out)
{
    long long v;
    if (!parse_ll(s, &v) || v < INT_MIN || v > INT_MAX)
        return 0;
    *out = (int)v;
    return 1;
}

static long long now_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        die2("clock_gettime", strerror(errno));
    return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

/* Join dir + "/" + name into buf (dir may or may not end in '/'). */
static void join_path(char *buf, size_t cap, const char *dir, const char *name)
{
    size_t dlen = strlen(dir);
    int need_slash = (dlen > 0 && dir[dlen - 1] != '/');
    int n = snprintf(buf, cap, "%s%s%s", dir, need_slash ? "/" : "", name);
    if (n < 0 || (size_t)n >= cap) {
        fprintf(stderr, "chim_train_op: path too long: %s/%s\n", dir, name);
        exit(2);
    }
}

/* Append one line as a single write: open append, write, close. */
static void append_line(const char *ledger_path, const char *line)
{
    FILE *f = fopen(ledger_path, "a");
    if (!f)
        die2(ledger_path, strerror(errno));
    size_t len = strlen(line);
    if (fwrite(line, 1, len, f) != len) {
        int e = errno;
        fclose(f);
        die2(ledger_path, strerror(e));
    }
    if (fclose(f) != 0)
        die2(ledger_path, strerror(errno));
}

static FILE *open_read(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die2(path, strerror(errno));
    return f;
}

/*
 * Run a sibling op (path + args, argv NULL-terminated), capturing its
 * stdout into a NUL-terminated buffer (*out, caller frees). Its stderr
 * is inherited. Returns the child exit code (2 when killed / spawn
 * fails, with a message on stderr). Copied from chim_play_op.c.
 */
static int run_sibling(const char *path, char *const args[], char **out)
{
    int pipefd[2];
    if (pipe(pipefd) != 0)
        die2(path, strerror(errno));
    pid_t pid = fork();
    if (pid < 0)
        die2(path, strerror(errno));
    if (pid == 0) {
        close(pipefd[0]);
        if (dup2(pipefd[1], STDOUT_FILENO) < 0)
            _exit(127);
        close(pipefd[1]);
        execv(path, args);
        _exit(127);
    }
    close(pipefd[1]);
    size_t cap = 4096, len = 0;
    char *buf = xrealloc(NULL, cap, "run_sibling");
    char chunk[4096];
    ssize_t r;
    while ((r = read(pipefd[0], chunk, sizeof chunk)) > 0) {
        if (len + (size_t)r + 1 > cap) {
            while (len + (size_t)r + 1 > cap)
                cap *= 2;
            buf = xrealloc(buf, cap, "run_sibling");
        }
        memcpy(buf + len, chunk, (size_t)r);
        len += (size_t)r;
    }
    close(pipefd[0]);
    buf[len] = '\0';
    *out = buf;

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            die2(path, strerror(errno));
    }
    if (WIFEXITED(status)) {
        int code = WEXITSTATUS(status);
        if (code == 127) {
            fprintf(stderr, "chim_train_op: cannot run sibling %s\n", path);
            return 2;
        }
        return code;
    }
    fprintf(stderr, "chim_train_op: sibling %s did not exit normally\n", path);
    return 2;
}

/* "<dir of argv[0]>/<name>" into buf. Dir is "." when argv[0] has no '/'. */
static void sibling_path(char *buf, size_t cap, const char *argv0,
                         const char *name)
{
    const char *slash = strrchr(argv0, '/');
    char dirbuf[LINE_CAP];
    const char *dir;
    if (!slash) {
        dir = ".";
    } else if (slash == argv0) {
        dir = "/";
    } else {
        size_t dlen = (size_t)(slash - argv0);
        if (dlen >= sizeof dirbuf) {
            fprintf(stderr, "chim_train_op: argv[0] dir too long\n");
            exit(2);
        }
        memcpy(dirbuf, argv0, dlen);
        dirbuf[dlen] = '\0';
        dir = dirbuf;
    }
    join_path(buf, cap, dir, name);
}

/* Copy "<key><tok>" value (to space/|/EOL) from sibling output into buf. */
static int extract_token(const char *out, const char *key, char *buf, size_t cap)
{
    const char *p = strstr(out, key);
    if (!p)
        return 0;
    p += strlen(key);
    const char *e = p;
    while (*e && *e != ' ' && *e != '\t' && *e != '|' && *e != '\n' && *e != '\r')
        e++;
    while (e > p && isspace((unsigned char)e[-1]))
        e--;
    size_t len = (size_t)(e - p);
    if (len == 0 || len >= cap)
        return 0;
    memcpy(buf, p, len);
    buf[len] = '\0';
    return 1;
}

/* Ledger token must be non-empty and carry no '|' / whitespace. */
static int token_ok(const char *s)
{
    if (!s || !*s)
        return 0;
    for (const char *p = s; *p; p++)
        if (*p == '|' || isspace((unsigned char)*p))
            return 0;
    return 1;
}

/* Count TURN rows (turn counter) / TRAIN rows for <unit> in ledger.
 * Missing ledger is a file error (exit 2 via die2 in open_read). */
static long long count_rows(const char *ledger_path, const char *kind,
                            const char *unit_or_null)
{
    char line[LINE_CAP];
    long long n = 0;
    FILE *f = open_read(ledger_path);
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf >= 1 && strcmp(fields[0], kind) == 0 &&
            (!unit_or_null || (nf >= 2 && strcmp(fields[1], unit_or_null) == 0)))
            n++;
    }
    fclose(f);
    return n;
}

static long long count_turns(const char *ledger_path)
{
    return count_rows(ledger_path, "TURN", NULL);
}

static long long count_drills(const char *ledger_path, const char *unit)
{
    return count_rows(ledger_path, "TRAIN", unit);
}

/* ---------------- init ---------------- */

static int verb_init(const char *ledger_path, const char *unit,
                     const char *sheet, const char *char_s,
                     const char *x_s, const char *y_s,
                     const char *dummy_sheet, const char *dx_s,
                     const char *dy_s)
{
    int ci, x, y, dx, dy;
    if (!token_ok(unit) || !token_ok(sheet) || !token_ok(dummy_sheet) ||
        strcmp(unit, "dummy") == 0 ||
        !parse_int_strict(char_s, &ci) || !parse_int_strict(x_s, &x) ||
        !parse_int_strict(y_s, &y) || !parse_int_strict(dx_s, &dx) ||
        !parse_int_strict(dy_s, &dy)) {
        fprintf(stderr, "chim_train_op: init needs token unit/sheet/dummy-sheet "
                        "and integer char/x/y/dx/dy (unit != dummy)\n");
        return 2;
    }
    struct stat st;
    if (stat(ledger_path, &st) == 0) {
        if (st.st_size > 0)
            return refuse("EXISTS");
    } else if (errno != ENOENT) {
        die2(ledger_path, strerror(errno));
    }

    /* Atomic write: mkstemp beside the ledger, fill, rename over it. */
    char tmpl[LINE_CAP];
    int tn = snprintf(tmpl, sizeof tmpl, "%s.tmpXXXXXX", ledger_path);
    if (tn < 0 || (size_t)tn >= sizeof tmpl)
        die2(ledger_path, "path too long");
    int fd = mkstemp(tmpl);
    if (fd < 0)
        die2(tmpl, strerror(errno));
    FILE *f = fdopen(fd, "w");
    if (!f) {
        int e = errno;
        close(fd);
        unlink(tmpl);
        die2(tmpl, strerror(e));
    }
    char row[LINE_CAP];
    /* const char * keeps -Wformat-truncation quiet on bounded buffers */
    const char *fmt = "# train ledger (dojo authority, not a game ledger)\n"
                      "SEAT | P1 | NW | human | P1\n"
                      "SEAT | P2 | SE | ai | P2\n"
                      "SPAWN | %s | P1 | %s | %d | %d | %d\n"
                      "SPAWN | dummy | P2 | %s | 0 | %d | %d\n"
                      "TURN | 1 | P1 | %lld\n";
    int rn = snprintf(row, sizeof row, fmt, unit, sheet, ci, x, y,
                      dummy_sheet, dx, dy, now_ms());
    if (rn < 0 || (size_t)rn >= sizeof row) {
        fclose(f);
        unlink(tmpl);
        die2(ledger_path, "init block too long");
    }
    if (fwrite(row, 1, (size_t)rn, f) != (size_t)rn || fflush(f) != 0) {
        int e = errno;
        fclose(f);
        unlink(tmpl);
        die2(tmpl, strerror(e));
    }
    if (fchmod(fileno(f), 0644) != 0) {
        int e = errno;
        fclose(f);
        unlink(tmpl);
        die2(tmpl, strerror(e));
    }
    if (fclose(f) != 0) {
        int e = errno;
        unlink(tmpl);
        die2(tmpl, strerror(e));
    }
    if (rename(tmpl, ledger_path) != 0) {
        int e = errno;
        unlink(tmpl);
        die2(ledger_path, strerror(e));
    }
    printf("INIT | %s | %s vs dummy\n", ledger_path, unit);
    return 0;
}

/* Append the TRAIN bookkeeping row after a successful drill. */
static void append_train_row(const char *ledger_path, const char *unit,
                             const char *tag)
{
    /* tag is "skill:<skill>" or "capture:<target>" */
    char row[LINE_CAP];
    int rn = snprintf(row, sizeof row, "TRAIN | %s | %s | turn | %lld\n",
                      unit, tag, count_turns(ledger_path));
    if (rn < 0 || (size_t)rn >= sizeof row)
        die2(ledger_path, "TRAIN row too long");
    append_line(ledger_path, row);
}

/* ---------------- drills ---------------- */

static int verb_drill_skill(const char *argv0, const char *appdir,
                            const char *mapdir, const char *ledger_path,
                            const char *unit, const char *skill,
                            const char *tx_s, const char *ty_s)
{
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_play_op.+x");
    char *const args[] = {sib, (char *)appdir, (char *)mapdir,
                          (char *)ledger_path, (char *)"skill",
                          (char *)unit, (char *)skill, (char *)tx_s,
                          (char *)ty_s, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    free(out);
    if (code != 0)
        return code == 3 ? 3 : code;
    char tag[LINE_CAP];
    int tn = snprintf(tag, sizeof tag, "skill:%s", skill);
    if (tn < 0 || (size_t)tn >= sizeof tag)
        die2(ledger_path, "skill tag too long");
    append_train_row(ledger_path, unit, tag);
    printf("DRILLED | %s %s\n", unit, tag);
    return 0;
}

static int verb_drill_capture(const char *argv0, const char *appdir,
                              const char *mapdir, const char *ledger_path,
                              const char *unit, const char *tx_s,
                              const char *ty_s)
{
    int tx, ty;
    if (!parse_int_strict(tx_s, &tx) || !parse_int_strict(ty_s, &ty)) {
        fprintf(stderr, "chim_train_op: drill-capture target must be integers\n");
        return 2;
    }
    /* Target = unit at tile, via the sibling unit_at op (one definition). */
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_unit_at_op.+x");
    char *const uargs[] = {sib, (char *)ledger_path, (char *)"unit",
                           (char *)tx_s, (char *)ty_s, NULL};
    char *out = NULL;
    int code = run_sibling(sib, uargs, &out);
    if (code != 0) {
        fputs(out, stdout); /* REFUSE | NONE on a miss */
        free(out);
        return code == 3 ? 3 : code;
    }
    char target[NAME_CAP];
    {
        char *t = trim(out);
        if (!token_ok(t) || strlen(t) >= sizeof target) {
            fprintf(stderr, "chim_train_op: bad unit_at output: %s", out);
            free(out);
            return 2;
        }
        snprintf(target, sizeof target, "%s", t);
    }
    free(out);

    sibling_path(sib, sizeof sib, argv0, "chim_play_op.+x");
    char *const args[] = {sib, (char *)appdir, (char *)mapdir,
                          (char *)ledger_path, (char *)"capture",
                          (char *)unit, target, NULL};
    out = NULL;
    code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    free(out);
    if (code != 0)
        return code == 3 ? 3 : code;
    char tag[LINE_CAP];
    int tn = snprintf(tag, sizeof tag, "capture:%s", target);
    if (tn < 0 || (size_t)tn >= sizeof tag)
        die2(ledger_path, "capture tag too long");
    append_train_row(ledger_path, unit, tag);
    printf("DRILLED | %s %s\n", unit, tag);
    return 0;
}

static int verb_drill_pass(const char *argv0, const char *appdir,
                           const char *mapdir, const char *ledger_path)
{
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_play_op.+x");
    char *const args[] = {sib, (char *)appdir, (char *)mapdir,
                          (char *)ledger_path, (char *)"pass", NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    free(out);
    return code == 3 ? 3 : code;
}

/* ---------------- status / promote ---------------- */

/* xp_op show relay; on success *xp_out = derived total. Exit code out. */
static int xp_show(const char *argv0, const char *appdir,
                   const char *ledger_path, const char *unit,
                   long long *xp_out, char **out_keep)
{
    char classes_path[LINE_CAP], rules_path[LINE_CAP], sib[LINE_CAP];
    join_path(classes_path, sizeof classes_path, appdir, "data/classes.pdl");
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    sibling_path(sib, sizeof sib, argv0, "chim_xp_op.+x");
    char *const args[] = {sib, classes_path, rules_path,
                          (char *)ledger_path, (char *)"show",
                          (char *)unit, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    if (code == 0) {
        char xp_s[64];
        if (!extract_token(out, "xp=", xp_s, sizeof xp_s) ||
            !parse_ll(xp_s, xp_out)) {
            fprintf(stderr, "chim_train_op: cannot parse chim_xp_op show output: %s", out);
            free(out);
            return 2;
        }
    }
    *out_keep = out;
    return code;
}

static int verb_status(const char *argv0, const char *appdir,
                       const char *ledger_path, const char *unit)
{
    long long xp = 0;
    char *out = NULL;
    int code = xp_show(argv0, appdir, ledger_path, unit, &xp, &out);
    fputs(out, stdout);
    free(out);
    if (code != 0)
        return code == 3 ? 3 : code;
    printf("TRAINED | %s | drills=%lld\n", unit,
           count_drills(ledger_path, unit));
    return 0;
}

static int verb_promote(const char *argv0, const char *appdir,
                        const char *ledger_path, const char *unit)
{
    long long xp = 0;
    char *out = NULL;
    int code = xp_show(argv0, appdir, ledger_path, unit, &xp, &out);
    if (code != 0) {
        fputs(out, stdout); /* the REFUSE line only */
        free(out);
        return code == 3 ? 3 : code;
    }
    free(out); /* show line parsed, NOT relayed (see header) */
    if (xp == 0)
        return refuse("NOTRAINED");

    /* levelup on the trainledger (derive-only) */
    char classes_path[LINE_CAP], rules_path[LINE_CAP], sib[LINE_CAP];
    join_path(classes_path, sizeof classes_path, appdir, "data/classes.pdl");
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    sibling_path(sib, sizeof sib, argv0, "chim_xp_op.+x");
    char *const args[] = {sib, classes_path, rules_path,
                          (char *)ledger_path, (char *)"levelup",
                          (char *)unit, NULL};
    out = NULL;
    code = run_sibling(sib, args, &out);
    if (code != 0) {
        fputs(out, stdout);
        free(out);
        return code == 3 ? 3 : code;
    }
    /* Parse: "LEVELUP | <unit> | lv=<n> | nochange" or
     *        "LEVELUP | <unit> | lv=<n> | mhp<d> | mmp<d> | ..." */
    int has_deltas = strstr(out, "mhp") != NULL;
    char lv_s[32];
    long long mhp = 0, mmp = 0;
    if (has_deltas) {
        const char *mhpp = strstr(out, "mhp");
        const char *mmpp = strstr(out, "mmp");
        char *e = NULL;
        int ok = extract_token(out, "lv=", lv_s, sizeof lv_s) && mhpp && mmpp;
        if (mhpp) { mhp = strtoll(mhpp + 3, &e, 10); ok = ok && e != mhpp + 3; }
        if (mmpp) { e = NULL; mmp = strtoll(mmpp + 3, &e, 10); ok = ok && e != mmpp + 3; }
        if (!ok) {
            fprintf(stderr, "chim_train_op: cannot parse chim_xp_op levelup output: %s", out);
            free(out);
            return 2;
        }
    }
    free(out);

    long long drills = count_drills(ledger_path, unit);
    printf("PROMOTE | %s | train=%s\n", unit, ledger_path);
    printf("XP | %s | %lld | train:%lld\n", unit, xp, drills);
    if (has_deltas) {
        printf("LEVEL | %s | %s\n", unit, lv_s);
        printf("EFFECT | %s | levelup | %lld | %lld | none | 0\n",
               unit, mhp, mmp);
    }
    return 0;
}

/* ---------------- main ---------------- */

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_train_op <appdir> <mapdir> <trainledger> <verb> [args]\n"
            "  verbs: init <unit> <sheet> <char> <x> <y> <dummy-sheet> <dx> <dy> |\n"
            "         drill-skill <unit> <skill> <tx> <ty> |\n"
            "         drill-capture <unit> <tx> <ty> | drill-pass |\n"
            "         status <unit> | promote <unit>\n");
}

int main(int argc, char **argv)
{
    if (argc < 5) {
        usage();
        return 2;
    }
    const char *appdir = argv[1];
    const char *mapdir = argv[2];
    const char *ledger_path = argv[3];
    const char *verb = argv[4];

    if (strcmp(verb, "init") == 0) {
        if (argc != 13) { usage(); return 2; }
        return verb_init(ledger_path, argv[5], argv[6], argv[7], argv[8],
                         argv[9], argv[10], argv[11], argv[12]);
    }
    if (strcmp(verb, "drill-skill") == 0) {
        if (argc != 9) { usage(); return 2; }
        return verb_drill_skill(argv[0], appdir, mapdir, ledger_path,
                                argv[5], argv[6], argv[7], argv[8]);
    }
    if (strcmp(verb, "drill-capture") == 0) {
        if (argc != 8) { usage(); return 2; }
        return verb_drill_capture(argv[0], appdir, mapdir, ledger_path,
                                  argv[5], argv[6], argv[7]);
    }
    if (strcmp(verb, "drill-pass") == 0) {
        if (argc != 5) { usage(); return 2; }
        return verb_drill_pass(argv[0], appdir, mapdir, ledger_path);
    }
    if (strcmp(verb, "status") == 0) {
        if (argc != 6) { usage(); return 2; }
        return verb_status(argv[0], appdir, ledger_path, argv[5]);
    }
    if (strcmp(verb, "promote") == 0) {
        if (argc != 6) { usage(); return 2; }
        return verb_promote(argv[0], appdir, ledger_path, argv[5]);
    }
    fprintf(stderr, "chim_train_op: unknown verb '%s'\n", verb);
    usage();
    return 2;
}
