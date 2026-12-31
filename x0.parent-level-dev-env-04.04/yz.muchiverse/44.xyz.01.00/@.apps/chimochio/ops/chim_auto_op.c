/*
 * chim_auto_op -- autonomous auto-chess driver for Chimochio.
 *
 * Usage: chim_auto_op <appdir> <mapdir> <ledger.pdl> <personalities.pdl>
 *                     <brain_op_path> <pers_csv> <max_turns> <seed>
 *   <appdir> holds rules.pdl (passed to chim_ai3_op / chim_play_op).
 *   <pers_csv> e.g. "aggressive,greedy,cautious,loyal" is mapped to
 *   P1,P2,P3,P4 by position (whitespace around names is trimmed). Seat
 *   mapping rule, documented choice: a seat P<n> with 1<=n<=4 uses the
 *   n-th csv entry when present, otherwise the FIRST entry (missing
 *   seats reuse first); a seat P<n> with n>=5 (or a seat name that is
 *   not P<digits>) reuses the LAST entry for n>=5 and the first entry
 *   otherwise. An empty csv (no names) is a usage error.
 *   <max_turns> is a strict non-negative integer; <seed> a strict
 *   integer. Usage errors: message to stderr, exit 2.
 *
 * Siblings chim_play_op.+x, chim_ai3_op.+x and chim_win_op.+x are
 * resolved from the directory part of argv[0] like chim_play_op's
 * sibling_path ("." when argv[0] has no slash). The ai3 relay file is
 * "<ledger>.auto_relay"; ai3's own legal scratch is "<relay>.legal",
 * overwritten by ai3 on every call (this op never touches it).
 * Sibling stderr is inherited; sibling stdout is captured (fork/exec
 * pipe, the chim_play_op run_sibling shape) and never relayed raw:
 * the only stdout lines this op prints are AUTO*, AUTOWIN, AUTOSTOP,
 * AUTOREFUSE, AUTORE and the initial "REFUSE | NOTURN".
 *
 * Protocol assumed from the siblings (headers in ops/):
 *   chim_ai3_op  prints RELAY lines then
 *     "AI3 | <seat> | <pers> | <action text> | acts=<n>"
 *     (action text may contain spaces; this op scans stdout lines for
 *     the "AI3 | " line, then splits seat/pers/action on the first
 *     three " | " separators and the acts= field on the LAST " | ",
 *     so spaces in the action survive). Exit 3 REFUSE (e.g. NOTAI
 *     for human seats)
 *     and any other nonzero exit are treated the same: AUTOREFUSE.
 *   chim_play_op verbs start/move/capture/pass plus the assumed new
 *     verb `skill <unit> <skill> <tx> <ty>` (runs chim_skill_op, on OK
 *     appends SKILL+EFFECT rows, prints "SKILLED | <unit> casts <skill>
 *     on <target>", possibly after relaying the validator line like
 *     its move/capture verbs). Seat kind "ai" for auto_* modes is a
 *     chim_play_op-side concern; this op only needs ai3-legal seats.
 *   chim_win_op  game-over forms (its header): with no RESULT row,
 *     "WINNER | <P<n>|draw> | captures | ..." (exactly/one alive or
 *     none); with a consistent RESULT row, "RESULT-OK | winner | ...".
 *     Ongoing games print "ONGOING | alive=...". EXACT MATCH RULE:
 *     game over iff the first stdout line begins with "WINNER |" or
 *     with "RESULT-OK |". Any other win output, or a nonzero win exit
 *     that is not one of those two forms, is an AUTOREFUSE + exit 2.
 *   chim_clock_op is not used by this driver (its output form is
 *     documented in its header for callers that need banks).
 *
 * Loop:
 *   1. Replay the ledger (SEAT/TURN rows only; a SEAT row with <2
 *      fields or an empty seat, a TURN row with <3 fields, a
 *      non-integer turn number or an empty seat is malformed:
 *      stderr, exit 2). Current seat/turn = the last TURN row. No
 *      TURN row: print "REFUSE | NOTURN", exit 3.
 *   2. Run chim_win_op once at start and after EVERY pass (normal or
 *      forced). Game over per the match rule above: print
 *      "AUTOWIN | <win first line>", then [result patch] run the play
 *      `result` verb (the only RESULT-row writer) and print
 *      "AUTORESULT | <play first line>", exit 0. If that record fails,
 *      print "AUTOREFUSE | <play first line>" and exit 2 (the game
 *      ended but the record did not -- honest failure). (Win beats
 *      AUTOSTOP when both trigger on the same pass.) max_turns==0
 *      therefore prints AUTOSTOP after the initial win check.
 *   3. Per seat turn, up to cap ACTs (pace patch: env
 *      CHIM_ACTS_PER_TURN, default 8; see env note at file end). Each ACT runs
 *        chim_ai3_op <mapdir> <appdir>/rules.pdl <pers.pdl>
 *          <seat-personality> <ledger> <relay> <brain_op_path>
 *          <seed + turn_counter*cap + act_index>   (cap = pace cap)
 *      with act_index 0-based within the turn (documented choice;
 *      turn_counter is the current TURN number). ai3 exit != 0:
 *      print "AUTOREFUSE | <ai3 first line>" and force-pass. The
 *      action text must be exactly one of "pass", "move <u> <x> <y>",
 *      "capture <a> <t>", "skill <u> <s> <x> <y>" (integer coords)
 *      [surv patch] plus, via chim_ai3_op surv patch (build47):
 *      [surv patch] "eat <u> <item>", "drink <u>", "sleep <u>",
 *      [surv patch] "defend <u>", "diplo <u> <x> <y> enemy|friend",
 *      [surv patch] "chest <u> <x> <y>", "summon <u> <name> <x> <y>",
 *      [surv patch] "lever <u> <x> <y>"; each translates to the play verb
 *      [surv patch] of the same name (eat/drink/sleep via chim_life_op,
 *      [surv patch] defend/diplo via chim_act_op, chest/summon/lever via
 *      [surv patch] chim_summon_op, all through chim_play_op). Anything
 *      [surv patch] else still AUTOREFUSEs as before. [/surv patch];
 *      [evo patch] "evolve <u>" and "convert <u>" translate to the play
 *      [evo patch] verbs of the same name (roll-driven transforms);
 *      anything else, an absent/malformed AI3 line, a seat mismatch
 *      with the replayed current seat, or a bad acts= field is also
 *      AUTOREFUSE + force-pass, with the ai3 line (or "(empty)") as
 *      the payload.
 *      The action is run through chim_play_op and play's FIRST stdout
 *      line is relayed inside the AUTO line:
 *        "AUTO | turn=<n> | <seat> | <action> | <play first line>"
 *      (the play first line is the validator OK/REFUSE line for
 *      move/capture, the SKILL verb line for skill, and the new
 *      "TURN | ..." line for pass; later play lines, e.g. chat SAID
 *      lines, are deliberately not printed here).
 *      Play exit 3 (a refusal, e.g. a loyalty capture that the v1
 *      capture validator refuses as WEAK): print
 *        "AUTORE | turn=<n> | <seat> | <action> | <refusal line>"
 *      and continue with the next ACT. The ledger is unchanged by a
 *      refused play verb, so ai3 may re-pick the same action; the
 *      cap (with a fresh seed per ACT) is what prevents an
 *      infinite loop, ending in a force-pass. A refused "pass" is
 *      treated the same way (counts as an ACT, retried by ai3, and
 *      finally by the force-pass).
 *      Play exit 2 or any other nonzero: "AUTOREFUSE | <play first
 *      line>", then force-pass.
 *   4. Visual relay (optional): when env CHIM_AUTO_VISUAL_RELAY is
 *      set to a path, after EACH ai3 call this op appends the relay
 *      file (<ledger>.auto_relay, the ai3 keycode protocol: cursor
 *      select/arrows/confirm/pass codes) to that path and sleeps
 *      CHIM_VISUAL_MS ms (pace patch env, default 400; nanosleep;
 *      0 = no sleep). A live
 *      editor session watching that path therefore animates the
 *      cursor/possession while auto runs, exactly as a human-path
 *      relay drive would. A missing/unreadable relay file is skipped
 *      silently (no sleep); an unwritable visual path is reported on
 *      stderr and skipped. Unset env = no copy, no sleep.
 *   5. Force-pass: after cap ACTs without a pass, or on AUTOREFUSE,
 *      run chim_play_op pass and print
 *      "AUTOFORCEPASS | turn=<n> | <seat>". If that pass itself
 *      fails (any nonzero exit), print "AUTOREFUSE | <play first
 *      line>" and exit 2 -- the driver cannot advance the game.
 *   6. Turns processed = play-pass appends (normal and forced
 *      alike; each pass appends one PASS+TURN pair). When processed
 *      reaches max_turns: print "AUTOSTOP | turns=<n>", exit 0.
 *      Env CHIM_CHAT_TICK is not read by this op; it is inherited by
 *      the fork/exec'd chim_play_op children automatically, so chat
 *      ticks happen inside play exactly as in a human-driven game.
 *
 * Exit codes: 0 win/stop; 2 usage/file/malformed/player-failure
 * (AUTOREFUSE paths that cannot force-pass, win failures); 3
 * REFUSE | NOTURN. Ledger rows are the only state: this op derives
 * seat/turn by replay and after each pass, and writes nothing itself.
 *
 * Pace patch env knobs (CHIM_ACTS_PER_TURN / CHIM_VISUAL_MS), chosen
 * policy -- invalid stays alive: unset = documented default (8 acts,
 * 400 ms, exactly today's behaviour). Set but invalid (non-integer,
 * empty, out of range: acts < 1, visual < 0) is IGNORED with one
 * stderr note and the default is used; exit codes and stdout are
 * unchanged, so a typo cannot kill a running auto game. Surrounding
 * whitespace is trimmed. Seed note: the per-ACT seed is
 * seed + turn*cap + act, so cap != 8 changes seed spacing and thus
 * ai3 picks across runs -- expected; cap == 8 (incl. env unset or
 * invalid-fallback) reproduces pre-patch seeds byte for byte.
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
#include <sys/types.h>
#include <sys/wait.h>

#define LINE_CAP 8192
#define NAME_CAP 128
#define MAX_FIELDS 16
#define MAX_PERS 64
/* pace patch: defaults = pre-patch constants; env overrides in main */
#define DEFAULT_ACTS_PER_TURN 8
#define DEFAULT_VISUAL_MS 400
static int g_acts_per_turn = DEFAULT_ACTS_PER_TURN;
static int g_visual_ms = DEFAULT_VISUAL_MS;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_auto_op: %s: %s\n", path, msg);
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

/* pace patch: env int knob. Unset = default silently. Invalid
 * (empty, non-integer, < minv, overflow) = stderr note + default. */
static int env_int_or_default(const char *name, int dflt, int minv)
{
    const char *v = getenv(name);
    if (!v)
        return dflt;
    char buf[64];
    if (strlen(v) >= sizeof buf) {
        fprintf(stderr,
                "chim_auto_op: ignoring invalid %s='%s' "
                "(need int >= %d), using %d\n", name, v, minv, dflt);
        return dflt;
    }
    snprintf(buf, sizeof buf, "%s", v);
    long long val;
    if (!parse_ll(trim(buf), &val) || val < minv || val > INT_MAX) {
        fprintf(stderr,
                "chim_auto_op: ignoring invalid %s='%s' "
                "(need int >= %d), using %d\n", name, v, minv, dflt);
        return dflt;
    }
    return (int)val;
}
/* pace patch end (env helper) */

static void join_path(char *buf, size_t cap, const char *dir, const char *name)
{
    size_t dlen = strlen(dir);
    int need_slash = (dlen > 0 && dir[dlen - 1] != '/');
    int n = snprintf(buf, cap, "%s%s%s", dir, need_slash ? "/" : "", name);
    if (n < 0 || (size_t)n >= cap) {
        fprintf(stderr, "chim_auto_op: path too long: %s/%s\n", dir, name);
        exit(2);
    }
}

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
            fprintf(stderr, "chim_auto_op: argv[0] dir too long\n");
            exit(2);
        }
        memcpy(dirbuf, argv0, dlen);
        dirbuf[dlen] = '\0';
        dir = dirbuf;
    }
    join_path(buf, cap, dir, name);
}

/* Run a sibling, capturing stdout (stderr inherited). Returns the
 * child exit code (2 on spawn/kill failure, message on stderr). */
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
    if (r < 0 && errno != EINTR)
        fprintf(stderr, "chim_auto_op: reading %s: %s\n", path, strerror(errno));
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
            fprintf(stderr, "chim_auto_op: cannot run sibling %s\n", path);
            return 2;
        }
        return code;
    }
    fprintf(stderr, "chim_auto_op: sibling %s did not exit normally\n", path);
    return 2;
}

/* Copy the first line of `out` (newline/\r stripped) into dst. */
static void copy_first_line(const char *out, char *dst, size_t cap)
{
    size_t n = 0;
    if (!out)
        out = "";
    while (out[n] && out[n] != '\n' && n + 1 < cap) {
        dst[n] = out[n];
        n++;
    }
    dst[n] = '\0';
    while (n > 0 && dst[n - 1] == '\r')
        dst[--n] = '\0';
}

static const char *line_or_empty(const char *s)
{
    return (s && *s) ? s : "(empty)";
}

/* Find the "AI3 | ..." line in captured ai3 stdout. 1 found. */
static int find_ai3_line(const char *out, char *dst, size_t cap)
{
    const char *p = out ? out : "";
    while (*p) {
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        while (len > 0 && p[len - 1] == '\r')
            len--;
        if (len >= 6 && strncmp(p, "AI3 | ", 6) == 0) {
            if (len + 1 > cap)
                return 0;
            memcpy(dst, p, len);
            dst[len] = '\0';
            return 1;
        }
        if (!eol)
            break;
        p = eol + 1;
    }
    return 0;
}

/* ---------------- ledger replay ---------------- */

typedef struct {
    char seat[NAME_CAP];
    long long turn_n;
    int have_turn;
} State;

/* Replay SEAT/TURN rows. Returns 0 ok (have_turn may be 0), 2 on a
 * file or malformed-row error (message on stderr). */
static int replay_state(const char *ledger_path, State *st)
{
    memset(st, 0, sizeof *st);
    FILE *f = fopen(ledger_path, "r");
    if (!f) {
        fprintf(stderr, "chim_auto_op: %s: %s\n", ledger_path, strerror(errno));
        return 2;
    }
    char line[LINE_CAP];
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1)
            continue;
        if (strcmp(fields[0], "SEAT") == 0) {
            if (nf < 2 || !*fields[1]) {
                fprintf(stderr, "%s:%ld: bad SEAT row\n", ledger_path, lineno);
                fclose(f);
                return 2;
            }
        } else if (strcmp(fields[0], "TURN") == 0) {
            long long n;
            if (nf < 3 || !parse_ll(fields[1], &n) || !*fields[2]) {
                fprintf(stderr, "%s:%ld: bad TURN row\n", ledger_path, lineno);
                fclose(f);
                return 2;
            }
            st->turn_n = n;
            snprintf(st->seat, sizeof st->seat, "%s", fields[2]);
            st->have_turn = 1;
        }
    }
    if (ferror(f)) {
        fprintf(stderr, "chim_auto_op: %s: read error\n", ledger_path);
        fclose(f);
        return 2;
    }
    fclose(f);
    return 0;
}

/* ---------------- personalities ---------------- */

static char g_pers[MAX_PERS][NAME_CAP];
static int g_npers;

/* Seat -> personality per the documented csv mapping rule. */
static const char *pers_for_seat(const char *seat)
{
    long n = -1;
    if (seat[0] == 'P' && seat[1]) {
        char *end = NULL;
        long v = strtol(seat + 1, &end, 10);
        if (end && *end == '\0')
            n = v;
    }
    if (n >= 1 && n <= 4) {
        if (n - 1 < g_npers)
            return g_pers[n - 1];
        return g_pers[0];
    }
    if (n >= 5)
        return g_pers[g_npers - 1];
    return g_pers[0];
}

static int parse_pers_csv(const char *csv)
{
    char *copy = xrealloc(NULL, strlen(csv) + 1, "pers_csv");
    strcpy(copy, csv);
    g_npers = 0;
    char *save = NULL;
    for (char *tok = strtok_r(copy, ",", &save); tok;
         tok = strtok_r(NULL, ",", &save)) {
        char *t = trim(tok);
        if (!*t)
            continue;
        if (g_npers >= MAX_PERS || strlen(t) >= NAME_CAP) {
            free(copy);
            return 0;
        }
        snprintf(g_pers[g_npers], NAME_CAP, "%s", t);
        g_npers++;
    }
    free(copy);
    return g_npers > 0;
}

/* ---------------- visual relay ---------------- */

static void visual_relay_copy(const char *relay_path)
{
    const char *vis = getenv("CHIM_AUTO_VISUAL_RELAY");
    if (!vis || !*vis)
        return;
    FILE *in = fopen(relay_path, "r");
    if (!in)
        return;
    FILE *out = fopen(vis, "a");
    if (!out) {
        fprintf(stderr, "chim_auto_op: %s: %s (visual relay skipped)\n",
                vis, strerror(errno));
        fclose(in);
        return;
    }
    char chunk[4096];
    size_t r;
    while ((r = fread(chunk, 1, sizeof chunk, in)) > 0) {
        if (fwrite(chunk, 1, r, out) != r) {
            fprintf(stderr, "chim_auto_op: %s: write failed (visual relay skipped)\n", vis);
            break;
        }
    }
    fclose(in);
    if (fclose(out) != 0)
        fprintf(stderr, "chim_auto_op: %s: %s (visual relay close failed)\n",
                vis, strerror(errno));
    /* pace patch: CHIM_VISUAL_MS (default 400) replaces fixed 400 ms */
    struct timespec req;
    req.tv_sec = g_visual_ms / 1000;
    req.tv_nsec = (long)(g_visual_ms % 1000) * 1000000L;
    while (nanosleep(&req, &req) != 0 && errno == EINTR)
        ;
}

/* ---------------- win check ---------------- */

/* Returns 0 continue, 1 game over (AUTOWIN printed), 2 failure
 * (AUTOREFUSE printed). Match rule documented in the header. */
static int check_win(const char *argv0, const char *ledger_path)
{
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_win_op.+x");
    char *const args[] = {sib, (char *)ledger_path, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    char first[LINE_CAP];
    copy_first_line(out, first, sizeof first);
    free(out);
    if (strncmp(first, "WINNER |", 8) == 0 ||
        strncmp(first, "RESULT-OK |", 11) == 0) {
        printf("AUTOWIN | %s\n", first);
        return 1;
    }
    if (code != 0 || strncmp(first, "ONGOING |", 9) != 0) {
        printf("AUTOREFUSE | %s\n", line_or_empty(first));
        return 2;
    }
    return 0;
}

/* ---------------- play calls ---------------- */

static int run_play(const char *argv0, const char *appdir, const char *mapdir,
                    const char *ledger_path, char *const verb_args[],
                    char *first, size_t first_cap)
{
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_play_op.+x");
    char *args[16];
    int n = 0;
    args[n++] = sib;
    args[n++] = (char *)appdir;
    args[n++] = (char *)mapdir;
    args[n++] = (char *)ledger_path;
    for (int i = 0; verb_args[i] && n < 15; i++)
        args[n++] = verb_args[i];
    args[n] = NULL;
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    copy_first_line(out, first, first_cap);
    free(out);
    return code;
}

/* result patch: a win was detected -- record it with the play `result`
 * verb (the only RESULT-row writer) before the driver exits.
 * Returns 0 recorded, 2 failed (AUTOREFUSE printed: the game ended but
 * the record did not, an honest failure; max_turns stops are untouched). */
static int auto_result(const char *argv0, const char *appdir,
                       const char *mapdir, const char *ledger_path)
{
    char first[LINE_CAP];
    char *args_result[] = {(char *)"result", NULL};
    int pcode = run_play(argv0, appdir, mapdir, ledger_path,
                         args_result, first, sizeof first);
    if (pcode != 0) {
        printf("AUTOREFUSE | %s\n", line_or_empty(first));
        return 2;
    }
    printf("AUTORESULT | %s\n", line_or_empty(first));
    return 0;
}
/* result patch end */

/* Parse an AI3 line into seat/action buffers. 1 ok, 0 malformed. */
static int parse_ai3_line(const char *line, char *seat, size_t seat_cap,
                          char *action, size_t action_cap)
{
    /* line: "AI3 | <seat> | <pers> | <action> | acts=<n>" */
    const char *p1 = strstr(line, " | ");
    if (!p1)
        return 0;
    const char *p = p1 + 3;
    const char *sep_seat = strstr(p, " | ");
    if (!sep_seat)
        return 0;
    const char *sep_pers = strstr(sep_seat + 3, " | ");
    if (!sep_pers)
        return 0;
    const char *act = sep_pers + 3;
    const char *p2 = sep_seat; /* seat field is [p, sep_seat) */
    const char *plast = strrchr(act, '|');
    if (!plast)
        return 0;
    const char *sep = plast;
    if (sep < act || (size_t)(sep - act) < 1 || sep[-1] != ' ' ||
        plast[1] != ' ')
        return 0;
    const char *acts = trim((char *)plast + 1);
    int nacts;
    if (strncmp(acts, "acts=", 5) != 0 ||
        !parse_int_strict(acts + 5, &nacts))
        return 0;
    (void)nacts;
    size_t slen = (size_t)(p2 - p);
    size_t alen = (size_t)(sep - 1 - act);
    if (slen == 0 || slen >= seat_cap || alen == 0 || alen >= action_cap)
        return 0;
    memcpy(seat, p, slen);
    seat[slen] = '\0';
    memcpy(action, act, alen);
    action[alen] = '\0';
    /* trim a stray trailing space left by the separator arithmetic */
    size_t l = strlen(action);
    while (l > 0 && isspace((unsigned char)action[l - 1]))
        action[--l] = '\0';
    return *seat && *action;
}

/* ---------------- main ---------------- */

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_auto_op <appdir> <mapdir> <ledger.pdl> "
            "<personalities.pdl> <brain_op_path> <pers_csv> "
            "<max_turns> <seed>\n");
}

int main(int argc, char **argv)
{
    if (argc != 9) {
        usage();
        return 2;
    }
    const char *appdir = argv[1];
    const char *mapdir = argv[2];
    const char *ledger_path = argv[3];
    const char *pers_path = argv[4];
    const char *brain_path = argv[5];
    long long max_turns, seed;
    if (!parse_ll(argv[7], &max_turns) || max_turns < 0) {
        fprintf(stderr, "chim_auto_op: max_turns must be a non-negative integer, got '%s'\n",
                argv[7]);
        return 2;
    }
    if (!parse_ll(argv[8], &seed)) {
        fprintf(stderr, "chim_auto_op: seed must be an integer, got '%s'\n", argv[8]);
        return 2;
    }
    if (!parse_pers_csv(argv[6])) {
        fprintf(stderr, "chim_auto_op: bad pers_csv '%s'\n", argv[6]);
        return 2;
    }
    /* pace patch: env pace knobs (invalid = note + default, see header) */
    g_acts_per_turn = env_int_or_default("CHIM_ACTS_PER_TURN",
                                         DEFAULT_ACTS_PER_TURN, 1);
    g_visual_ms = env_int_or_default("CHIM_VISUAL_MS",
                                     DEFAULT_VISUAL_MS, 0);

    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char relay_path[LINE_CAP];
    {
        int rn = snprintf(relay_path, sizeof relay_path, "%s.auto_relay",
                          ledger_path);
        if (rn < 0 || (size_t)rn >= sizeof relay_path)
            die2(ledger_path, "relay path too long");
    }
    char ai3_sib[LINE_CAP];
    sibling_path(ai3_sib, sizeof ai3_sib, argv[0], "chim_ai3_op.+x");

    State st;
    if (replay_state(ledger_path, &st) != 0)
        return 2;
    if (!st.have_turn) {
        printf("REFUSE | NOTURN\n");
        return 3;
    }

    int wr = check_win(argv[0], ledger_path);
    if (wr == 1)
        return auto_result(argv[0], appdir, mapdir, ledger_path);
    if (wr == 2)
        return 2;

    long long processed = 0;
    if (processed >= max_turns) {
        printf("AUTOSTOP | turns=%lld\n", processed);
        return 0;
    }

    while (processed < max_turns) {
        char seat[NAME_CAP];
        snprintf(seat, sizeof seat, "%s", st.seat);
        long long turn_n = st.turn_n;
        const char *pers = pers_for_seat(seat);

        int passed = 0, forced = 0;
        for (int act = 0; act < g_acts_per_turn; act++) {
            char seedbuf[64];
            /* pace patch: cap in seed spacing (8 = legacy seeds) */
            long long act_seed = seed + turn_n * g_acts_per_turn + act;
            snprintf(seedbuf, sizeof seedbuf, "%lld", act_seed);
            char *const ai3_args[] = {ai3_sib, (char *)mapdir, rules_path,
                                      (char *)pers_path, (char *)pers,
                                      (char *)ledger_path, relay_path,
                                      (char *)brain_path, seedbuf, NULL};
            char *ai3_out = NULL;
            int ai3_code = run_sibling(ai3_sib, ai3_args, &ai3_out);
            visual_relay_copy(relay_path);

            char ai3_first[LINE_CAP];
            copy_first_line(ai3_out, ai3_first, sizeof ai3_first);

            if (ai3_code != 0) {
                printf("AUTOREFUSE | %s\n", line_or_empty(ai3_first));
                free(ai3_out);
                forced = 1;
                break;
            }

            char ai3_line[LINE_CAP];
            char ai3_seat[NAME_CAP];
            char action[LINE_CAP];
            int ok = find_ai3_line(ai3_out, ai3_line, sizeof ai3_line) &&
                     parse_ai3_line(ai3_line, ai3_seat, sizeof ai3_seat,
                                    action, sizeof action);
            free(ai3_out);
            if (!ok || strcmp(ai3_seat, seat) != 0) {
                printf("AUTOREFUSE | %s\n", line_or_empty(ai3_first));
                forced = 1;
                break;
            }

            /* Tokenise the action (spaces/tabs). */
            char tokbuf[LINE_CAP];
            snprintf(tokbuf, sizeof tokbuf, "%s", action);
            char *toks[8];
            int ntok = 0;
            char *save = NULL;
            for (char *tok = strtok_r(tokbuf, " \t", &save); tok && ntok < 8;
                 tok = strtok_r(NULL, " \t", &save))
                toks[ntok++] = tok;

            int is_pass = 0;
            char *verb_args[8];
            int nverb = 0;
            char xbuf[32], ybuf[32];
            int cx = 0, cy = 0;
            if (ntok == 1 && strcmp(toks[0], "pass") == 0) {
                is_pass = 1;
                verb_args[nverb++] = (char *)"pass";
            } else if (ntok == 4 && strcmp(toks[0], "move") == 0 &&
                       parse_int_strict(toks[2], &cx) &&
                       parse_int_strict(toks[3], &cy)) {
                snprintf(xbuf, sizeof xbuf, "%d", cx);
                snprintf(ybuf, sizeof ybuf, "%d", cy);
                verb_args[nverb++] = (char *)"move";
                verb_args[nverb++] = toks[1];
                verb_args[nverb++] = xbuf;
                verb_args[nverb++] = ybuf;
            } else if (ntok == 3 && strcmp(toks[0], "capture") == 0) {
                verb_args[nverb++] = (char *)"capture";
                verb_args[nverb++] = toks[1];
                verb_args[nverb++] = toks[2];
            } else if (ntok == 5 && strcmp(toks[0], "skill") == 0 &&
                       parse_int_strict(toks[3], &cx) &&
                       parse_int_strict(toks[4], &cy)) {
                snprintf(xbuf, sizeof xbuf, "%d", cx);
                snprintf(ybuf, sizeof ybuf, "%d", cy);
                verb_args[nverb++] = (char *)"skill";
                verb_args[nverb++] = toks[1];
                verb_args[nverb++] = toks[2];
                verb_args[nverb++] = xbuf;
                verb_args[nverb++] = ybuf;
            /* surv patch start: new ACT texts -> play verbs of the
             * same name (chim_play_op routes eat/drink/sleep to
             * chim_life_op, defend/diplo to chim_act_op, and
             * chest/summon/lever to chim_summon_op). Coordinates are
             * integer-validated exactly like move/skill above. */
            } else if (ntok == 3 && strcmp(toks[0], "eat") == 0) {
                verb_args[nverb++] = (char *)"eat";
                verb_args[nverb++] = toks[1];
                verb_args[nverb++] = toks[2];
            } else if (ntok == 2 && strcmp(toks[0], "drink") == 0) {
                verb_args[nverb++] = (char *)"drink";
                verb_args[nverb++] = toks[1];
            } else if (ntok == 2 && strcmp(toks[0], "sleep") == 0) {
                verb_args[nverb++] = (char *)"sleep";
                verb_args[nverb++] = toks[1];
            } else if (ntok == 2 && strcmp(toks[0], "defend") == 0) {
                verb_args[nverb++] = (char *)"defend";
                verb_args[nverb++] = toks[1];
            /* evo patch start: transform ACT texts -> play verbs */
            } else if (ntok == 2 && strcmp(toks[0], "evolve") == 0) {
                verb_args[nverb++] = (char *)"evolve";
                verb_args[nverb++] = toks[1];
            } else if (ntok == 2 && strcmp(toks[0], "convert") == 0) {
                verb_args[nverb++] = (char *)"convert";
                verb_args[nverb++] = toks[1];
            /* evo patch end */
            } else if (ntok == 5 && strcmp(toks[0], "diplo") == 0 &&
                       (strcmp(toks[4], "enemy") == 0 ||
                        strcmp(toks[4], "friend") == 0) &&
                       parse_int_strict(toks[2], &cx) &&
                       parse_int_strict(toks[3], &cy)) {
                snprintf(xbuf, sizeof xbuf, "%d", cx);
                snprintf(ybuf, sizeof ybuf, "%d", cy);
                verb_args[nverb++] = (char *)"diplo";
                verb_args[nverb++] = toks[1];
                verb_args[nverb++] = xbuf;
                verb_args[nverb++] = ybuf;
                verb_args[nverb++] = toks[4];
            } else if (ntok == 4 && strcmp(toks[0], "chest") == 0 &&
                       parse_int_strict(toks[2], &cx) &&
                       parse_int_strict(toks[3], &cy)) {
                snprintf(xbuf, sizeof xbuf, "%d", cx);
                snprintf(ybuf, sizeof ybuf, "%d", cy);
                verb_args[nverb++] = (char *)"chest";
                verb_args[nverb++] = toks[1];
                verb_args[nverb++] = xbuf;
                verb_args[nverb++] = ybuf;
            } else if (ntok == 5 && strcmp(toks[0], "summon") == 0 &&
                       parse_int_strict(toks[3], &cx) &&
                       parse_int_strict(toks[4], &cy)) {
                snprintf(xbuf, sizeof xbuf, "%d", cx);
                snprintf(ybuf, sizeof ybuf, "%d", cy);
                verb_args[nverb++] = (char *)"summon";
                verb_args[nverb++] = toks[1];
                verb_args[nverb++] = toks[2];
                verb_args[nverb++] = xbuf;
                verb_args[nverb++] = ybuf;
            } else if (ntok == 4 && strcmp(toks[0], "lever") == 0 &&
                       parse_int_strict(toks[2], &cx) &&
                       parse_int_strict(toks[3], &cy)) {
                snprintf(xbuf, sizeof xbuf, "%d", cx);
                snprintf(ybuf, sizeof ybuf, "%d", cy);
                verb_args[nverb++] = (char *)"lever";
                verb_args[nverb++] = toks[1];
                verb_args[nverb++] = xbuf;
                verb_args[nverb++] = ybuf;
            /* surv patch end */
            } else {
                verb_args[0] = NULL;
            }
            verb_args[nverb] = NULL;
            if (!verb_args[0]) {
                printf("AUTOREFUSE | %s\n", line_or_empty(ai3_line));
                forced = 1;
                break;
            }

            char play_first[LINE_CAP];
            int pcode = run_play(argv[0], appdir, mapdir, ledger_path,
                                 verb_args, play_first, sizeof play_first);
            /* match patch: a capture or a flag fall can end the match mid-turn */
            if (strncmp(play_first, "CAPTURED", 8) == 0 || strstr(play_first, "GAMEOVER") ||
                strstr(play_first, "FLAGFALL") || (pcode == 0 && strcmp(verb_args[0], "capture") == 0)) {
                int w = check_win(argv[0], ledger_path);
                if (w == 1) {
                    printf("AUTO | turn=%lld | %s | %s | %s\n", turn_n, seat,
                           action, line_or_empty(play_first));
                    return auto_result(argv[0], appdir, mapdir, ledger_path);
                }
                if (w == 2)
                    return 2;
            }
            if (pcode == 0) {
                printf("AUTO | turn=%lld | %s | %s | %s\n", turn_n, seat,
                       action, line_or_empty(play_first));
                if (is_pass) {
                    passed = 1;
                    break;
                }
                continue;
            }
            if (pcode == 3) {
                printf("AUTORE | turn=%lld | %s | %s | %s\n", turn_n, seat,
                       action, line_or_empty(play_first));
                continue;
            }
            printf("AUTOREFUSE | %s\n", line_or_empty(play_first));
            forced = 1;
            break;
        }

        if (!passed) {
            /* cap ACTs spent without a pass, or AUTOREFUSE: force-pass.
             * (forced is descriptive; both paths land here.) */
            (void)forced;
            char pass_first[LINE_CAP];
            char *pass_args[] = {(char *)"pass", NULL};
            int pcode = run_play(argv[0], appdir, mapdir, ledger_path,
                                 pass_args, pass_first, sizeof pass_first);
            if (pcode != 0) {
                printf("AUTOREFUSE | %s\n", line_or_empty(pass_first));
                return 2;
            }
            printf("AUTOFORCEPASS | turn=%lld | %s\n", turn_n, seat);
        }
        processed++;

        wr = check_win(argv[0], ledger_path);
        if (wr == 1)
            return auto_result(argv[0], appdir, mapdir, ledger_path);
        if (wr == 2)
            return 2;
        if (processed >= max_turns) {
            printf("AUTOSTOP | turns=%lld\n", processed);
            return 0;
        }
        if (replay_state(ledger_path, &st) != 0)
            return 2;
        if (!st.have_turn) {
            printf("REFUSE | NOTURN\n");
            return 3;
        }
    }

    printf("AUTOSTOP | turns=%lld\n", processed);
    return 0;
}
