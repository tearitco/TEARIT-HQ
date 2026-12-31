/*
 * chim_play_op -- Chimochio turn driver: the only writer of the game ledger.
 *
 * Usage: chim_play_op <appdir> <mapdir> <ledger.pdl> <verb> [args]
 *   <appdir> holds rules.pdl and modes.pdl; <mapdir> holds cells.txt,
 *   map.txt and events.txt (the board, read by the sibling validators).
 *
 * Verbs:
 *   start <mode-id>
 *     Refusals (stdout "REFUSE | <CODE>", exit 3, nothing appended):
 *       EXISTS   ledger file exists and is non-empty
 *       NOMODE   no MODE row with that id in modes.pdl
 *       BADMODE  bank_s == 0 and id != custom (or malformed mode row /
 *                players not 2 or 4)
 *     Else appends, one single-line write per row (open "a", write, close):
 *       INIT   | game | chim-<mode-id> | seed | 1 | rules_hash | none
 *       CLOCK  | <mode-id> | <bank_s> | <inc_s>
 *       SEAT   | P1 | NW | human | P1            (2-player: P1 NW, P2 SE;
 *       SEAT   | P2 | SE | human | P2             4-player adds P2 NE,
 *                                                P3 SW, P4 SE in that order;
 *                                                [summon/auto patch] if mode
 *                                                id starts "auto_" kind is "ai"
 *                                                instead of "human"; name field
 *                                                stays P<n>)
 *       SPAWN  | <sheet>-<n> | P<q> | <sheet> | <charIndex> | <x> | <y>
 *              one per events.txt row whose sheet has a
 *              RULE | unit_sheet | <sheet> | 1 row; n counts per sheet in
 *              file order; P<q> is the spawn quadrant's seat
 *              (NW=P1 NE=P2 SW=P3 SE=P4, split at width/2, height/2);
 *              the quadrant name itself is not stored in the row.
 *              [summon/auto patch] events matching a RULE | summon
 *              home=<x>,<y> + sheet=<sheet> row are parked summons and are
 *              SKIPPED: no SPAWN until summoned via the chest verb, so
 *              STARTED spawns= drops by the number of catalogued homes
 *              present as unit events (alpha live rules: 76 -> 68).
 *       TURN   | 1 | P1 | <t_ms>
 *     Prints "STARTED | <mode-id> | seats=<n> | spawns=<n>", exit 0.
 *   move <unit> <tx> <ty>
 *     Runs sibling chim_move_op.+x <mapdir> <rules.pdl> <ledger> <unit>
 *     <tx> <ty> and relays its stdout. On its OK, appends
 *       MOVE | <unit> | <x0>,<y0> | <tx>,<ty> | cost | <n> | path | <path> | t_ms | <now_ms>
 *     (x0,y0 = unit's derived position before the move, replayed locally
 *     from SPAWN/MOVE rows, last wins; cost/path from the validator's
 *     "OK | <unit> | cost=<n> | path=<...>" line) and prints
 *     "MOVED | <unit> -> <tx>,<ty>". On its REFUSE appends nothing and
 *     exits 3; other sibling exit codes (2) are propagated.
 *   capture <attacker> <target>
 *     Runs sibling chim_capture_op.+x <rules.pdl> <ledger> <attacker>
 *     <target>, relays stdout. On OK appends
 *       CAPTURE | <attacker> | takes | <target> | <tx>,<ty>
 *     (target's derived position) and prints
 *     "CAPTURED | <attacker> takes <target>". REFUSE: append nothing, exit 3.
 *     Loyalty fallback: on v1 WEAK, chim_capture2_op loyalty is tried;
 *     its captures outcome appends the same CAPTURE row and prints
 *     "CAPTURED | ... (loyalty)".
 *   [summon/auto patch]
 *   skill <unit> <skill> <tx> <ty>
 *     Runs sibling chim_skill_op.+x <rules.pdl> <ledger> <unit> <skill>
 *     <tx> <ty>, relays stdout. On OK parses power=/mp_after=/target unit
 *     ("OK | <unit> casts <skill> on <target> | power=.. | mp_after=.."),
 *     looks up first-match RULE | skill row for cd=/kind= (malformed or
 *     missing -> stderr exit 2, BEFORE appending), appends
 *       SKILL | <unit> | <skill> | target | <tx>,<ty> | mp_after | <m> | cd_until | <turncounter+cd>
 *       EFFECT | <target> | <kind> | <hpdelta> | 0 | - | 0
 *     (turncounter = count of TURN rows; hpdelta=-power damage, +power
 *     heal) and prints "SKILLED | <unit> casts <skill> on <target>".
 *     REFUSE appends nothing, exit 3.
 *   [act patch] defend <unit> | diplo <unit> <tx> <ty> <enemy|friend>
 *     Runs sibling chim_act_op.+x <rules.pdl> <ledger> defend|diplo ...,
 *     relays stdout. On OK appends
 *       DEFEND | <unit>
 *         prints "DEFENDED | <unit> defends"
 *       SKILL | <unit> | diplo | target | <tx>,<ty> | mp_after | <m> | cd_until | <turncounter+cd>
 *       EFFECT | <target> | loyalty | 0 | <delta> | none | 0
 *         prints "DIPLOED | <unit> diplomacy on <target>"
 *         (cd from first-match RULE | diplo row; missing/malformed ->
 *          stderr exit 2 BEFORE appending; turncounter = count of
 *          TURN rows, as in the skill verb -- chim_act_op compares
 *          cd_until against the last TURN n field, identical for
 *          sequential TURNs). REFUSE appends nothing, exit 3.
 *         xp_award "skill" for diplo only (defend: no XP).
 *         chat_tick after appends, both verbs. [act patch end]
 *   chest <unit> <x> <y> | summon <unit> <name> <x> <y> | lever <unit> <x> <y>
 *     Runs sibling chim_summon_op.+x <mapdir> <rules.pdl> <ledger> <verb> ...,
 *     relays stdout. On OK parses prize=/seat=/sheet=/fence=/state= tokens and
 *     appends per spec 3.3:
 *       CHEST  | <unit> | <x>,<y> | prize | <p> | seat | <P>
 *         prints "CHESTED | <unit> <x>,<y> | prize=<p>"
 *       SUMMON | <unit> | <name> | as | <name> | at | <x>,<y> | turn | <turncounter>
 *       SPAWN  | <name> | <seat> | <sheet> | <char> | <x> | <y>
 *         (char from first-match RULE | summon row; its sheet= must match
 *          OK sheet= else stderr exit 2 BEFORE appends)
 *         prints "SUMMONED | <name> at <x>,<y>"
 *       LEVER  | <unit> | <x>,<y> | <state>
 *         prints "LEVERED | <x>,<y> | fence=<id> | state=<state>"
 *     REFUSE appends nothing, exit 3. chat_tick after appends.
 *   [life patch]
 *   eat <unit> <item> | drink <unit> | sleep <unit>
 *     Runs sibling chim_life_op.+x <rules.pdl> <ledger> eat|drink|sleep ...,
 *     relays stdout. On OK parses heal= and appends
 *       EAT   | <unit> | <item>            (eat only)
 *       DRINK | <unit>                     (drink only)
 *       SLEEP | <unit>                     (sleep only)
 *       EFFECT | <unit> | eat|drink|sleep | <heal> | 0 | none | 0
 *         (only when heal > 0)             prints ATE|/DRANK|/SLEPT|
 *     REFUSE appends nothing, exit 3. NO xp_award (documented: basic
 *     needs give no XP; harvest already awards). chat_tick both.
 *   pass drain wiring [life patch]: after the PASS/TURN appends, runs
 *     sibling chim_life_op drain <nextseat> (counters already include
 *     the new TURN row for the incoming seat), appends per DRAIN line
 *       EFFECT | <unit> | needs | <delta> | 0 | none | 0
 *     and prints NEEDDRAINED lines, before chat_tick. A drain sibling
 *     failure is stderr-only (the TURN row already stands).
 *   [life patch end]
 *   [chatback patch] talk <unit> <text...>
 *     Joins the text argv words with single spaces (each word and the unit
 *     must be a token: no '|', newline or CR), appends
 *       CHAT | <unit> | from=user | <text>
 *     then runs sibling chim_chat_op.+x reply <unit> and relays its
 *     stdout. The chat context (chatfile|preffile|audiofile|editorstate)
 *     comes from CHIM_CHAT_TICK exactly as chat_tick reads it; without it
 *     only the from= row is written and the reply is skipped (stderr
 *     note). If the sibling prints
 *       CHATBACK | <unit> | <reply>
 *     this verb appends CHAT | <unit> | to=user | <reply> too. A NOUNIT
 *     refusal is relayed and nothing is written. Prints
 *       TALKED | <unit> | <text>
 *   [chatback patch end]
 *   pass
 *     Current seat = seat of the last TURN row. Appends
 *       PASS | <seat> | t_ms | <now_ms>
 *       TURN | <prev_n+1> | <nextseat> | <now_ms>
 *     (nextseat cycles through the SEAT rows in file order) and prints
 *     "TURN | <n> | <nextseat>".
 *   resign <seat>
 *     Appends "OUT | <seat> | resigned", prints "OUT | <seat> resigned".
 *   clock | win
 *     Runs the sibling chim_clock_op.+x / chim_win_op.+x <ledger>,
 *     relays its stdout and exit code; appends nothing.
 *   [result patch]
 *   result
 *     Runs sibling chim_win_op.+x <ledger> (env CHIM_WIN_KIND and ledger
 *     WIN_KIND/CLOCK/MODE tokens reach it unchanged) and reads its FIRST
 *     stdout line:
 *       RESULT-OK | ...   a RESULT row already exists and is consistent:
 *                         print that line, exit 0, append nothing.
 *       WINNER | <P<n>|draw> | captures | <text>
 *                         parse winner and captures text (everything after
 *                         "captures | "), count TURN rows for turns, append
 *                         exactly
 *                           RESULT | winner | <seat|draw> | turns | <n> | captures | <text>
 *                         (the chim_ladder_op/chim_stats_op-accepted form),
 *                         print "RESULTED | <winner> | turns=<n>", exit 0.
 *       ONGOING | ...     print that line, exit 3 (refusal: nothing
 *                         appended).
 *       win exit != 0     print its first line and propagate its exit code
 *                         (a REFUSE | RESULT-MISMATCH ledger exits 3;
 *                         nothing appended).
 *     Any other win output with exit 0: stderr, exit 2.
 *
 * Sibling binaries are resolved next to this binary: the directory part
 * of argv[0] ("." when argv[0] has no slash) + "/chim_<verb>_op.+x".
 * t_ms values are CLOCK_MONOTONIC milliseconds.
 *
 * XP (2026-12-15): after a successful capture/skill/chest/summon append,
 * xp_award() runs sibling chim_xp_op.+x gain+levelup (classes from
 * <appdir>/data/classes.pdl) and appends XP | <unit> | <amt> | <source>
 * (amt>0 only), then LEVEL | <unit> | <lv> plus EFFECT mhp/mmp deltas
 * when the XP-derived level rose. Prints XPAWARD|... and LEVELLED|...
 * XP failures are stderr-only and never fail the game verb (the game
 * row already stands); amt=0 appends nothing.
 *
 * Chat (optional): when env CHIM_CHAT_TICK is set to
 * "<chatfile>|<preffile>|<audiofile>|<editorstatedir>", every verb
 * that appended rows (start/move/capture/pass [summon/auto patch] +
 * skill/chest/summon/lever) then runs the sibling
 * chim_chat_op.+x tick with rules+voices from <appdir> and relays its
 * stdout (SAID|/HELD|/DROPPED| lines). Chat is cosmetic: a missing
 * sibling or nonzero chat exit is reported on stderr and NEVER fails
 * the game verb (the ledger row already stands). Unset env = no chat
 * (harness/scratch runs without an editor stay silent).
 * File / usage errors: message to stderr, exit 2.
 * Refusals: "REFUSE | <CODE>" on stdout, exit 3.
 *
 * [evo patch] Roll-driven transforms (SECRETS-BACKLOG-V2 item 7):
 *   evolve <unit>
 *     Runs sibling chim_monster_op.+x roll on the ledger. On its EVOLVE line
 *     appends `EVOLVE | <unit> | <from> | <to> | roll | <n> | chance | <p>`
 *     and prints `EVOLVED | <unit> | <from> -> <to> | roll=<n> | chance=<p>`.
 *     NOEVOLVE is relayed and exits 0 (nothing appended); REFUSE is relayed
 *     with exit 3. The roll is DERIVED (never stored):
 *       roll_permille = sm64(sm64(sm64(seed) ^ turn_counter) ^ unit_index) % 1000
 *     sm64 = splitmix64 finaliser; seed = trailing int of the INIT row's seed
 *     field (else 1); turn_counter = count of TURN rows; unit_index = 0-based
 *     SPAWN order index. The identical code lives in chim_monster_op.c and
 *     chim_ai3_op.c under the same comment.
 *   convert <unit>
 *     First `RULE | convert | <from-sheet> | <to-sheet> | loyalty_below=<n> |
 *     chance=<permille>` row matching the unit's current sheet. Loyalty is
 *     derived like capture2 (RULE loyalty_start for the sheet else all, plus
 *     EFFECT loyalty mp_delta sums). If loyalty < n AND the same roll is
 *     < chance, appends the same EVOLVE row form and prints
 *     `CONVERTED | <unit> | <from> -> <to> | roll=<n> | chance=<p> | loyalty=<l>`;
 *     else prints `NOEVOLVE | <unit> | roll=<n> | chance=<p> | reason=<...>`
 *     (reason = norule/nounit/loyalty/roll) and exits 0.
 *   summon-chance <unit> <name> <x> <y>
 *     First `RULE | summon_chance | <actor-sheet-or-token> | <summon> |
 *     <permille>` row whose token is a case-insensitive substring of the
 *     unit's sheet or id and whose summon equals <name> (case-insensitive).
 *     No matching row: the normal summon path runs. Hit (roll < permille):
 *     the normal summon path runs (same args). Miss: prints
 *     `NOCHANCE | roll=<n> | need=<p>`, exits 0. Malformed row/args: exit 2.
 * [/evo patch]
 *
 * Ledger rows are the only state (house no-ghost-data standard); this
 * op derives positions/seats by replaying the ledger, never stores them.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <time.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>

#define LINE_CAP 8192
#define NAME_CAP 128
#define MAX_FIELDS 16

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_play_op: %s: %s\n", path, msg);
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

/* Parse "<x>,<y>". Returns 1 on success. */
static int parse_pair(const char *s, int *x, int *y)
{
    const char *comma = strchr(s, ',');
    if (!comma)
        return 0;
    char left[32];
    size_t llen = (size_t)(comma - s);
    if (llen == 0 || llen >= sizeof left)
        return 0;
    memcpy(left, s, llen);
    left[llen] = '\0';
    return parse_int_strict(trim(left), x) &&
           parse_int_strict(trim((char *)comma + 1), y);
}

static long long now_ms(void)
{
    const char *fixed = getenv("CHIM_NOW_MS"); /* tests: a fixed clock */
    if (fixed && *fixed)
        return atoll(fixed);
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

/* evo patch start -------------------------------------------------------------------
 * Shared roll definition (SECRETS-BACKLOG-V2 item 7). This exact code lives in
 * chim_monster_op.c, chim_play_op.c and chim_ai3_op.c (no shared lib in this app):
 *   roll_permille = sm64(sm64(sm64(seed) ^ turn_counter) ^ unit_index) % 1000
 * where sm64 is the splitmix64 finaliser, seed is the trailing int of the INIT
 * row's seed field (else 1), turn_counter counts TURN rows and unit_index is the
 * 0-based SPAWN order index. The roll is never stored: every op derives it.
 */
static unsigned long long sm64(unsigned long long x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static int roll_permille(unsigned long long seed, long long turns, int unit_index)
{
    unsigned long long h = sm64(seed);
    h = sm64(h ^ (unsigned long long)turns);
    h = sm64(h ^ (unsigned long long)unit_index);
    return (int)(h % 1000ULL);
}
/* evo patch end --------------------------------------------------------------------- */

/* Join dir + "/" + name into buf (dir may or may not end in '/'). */
static void join_path(char *buf, size_t cap, const char *dir, const char *name)
{
    size_t dlen = strlen(dir);
    int need_slash = (dlen > 0 && dir[dlen - 1] != '/');
    int n = snprintf(buf, cap, "%s%s%s", dir, need_slash ? "/" : "", name);
    if (n < 0 || (size_t)n >= cap) {
        fprintf(stderr, "chim_play_op: path too long: %s/%s\n", dir, name);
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
 * fails, with a message on stderr).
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
            fprintf(stderr, "chim_play_op: cannot run sibling %s\n", path);
            return 2;
        }
        return code;
    }
    fprintf(stderr, "chim_play_op: sibling %s did not exit normally\n", path);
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
            fprintf(stderr, "chim_play_op: argv[0] dir too long\n");
            exit(2);
        }
        memcpy(dirbuf, argv0, dlen);
        dirbuf[dlen] = '\0';
        dir = dirbuf;
    }
    join_path(buf, cap, dir, name);
}

/*
 * Chat tick (see header): env-gated, cosmetic. Runs sibling
 * chim_chat_op.+x tick and relays stdout; failures go to stderr and
 * never change the caller's exit code.
 */
static void chat_tick(const char *argv0, const char *appdir,
                      const char *ledger_path)
{
    const char *env = getenv("CHIM_CHAT_TICK");
    if (!env || !*env)
        return;
    char spec[LINE_CAP];
    if (snprintf(spec, sizeof spec, "%s", env) >= (int)sizeof spec) {
        fprintf(stderr, "chim_play_op: CHIM_CHAT_TICK too long, chat skipped\n");
        return;
    }
    char *fields[4];
    int nf = 0;
    char *save = NULL;
    for (char *tok = strtok_r(spec, "|", &save); tok && nf < 4;
         tok = strtok_r(NULL, "|", &save))
        fields[nf++] = tok;
    if (nf != 4) {
        fprintf(stderr, "chim_play_op: CHIM_CHAT_TICK needs 4 '|'-separated "
                        "paths (chat|pref|audio|editorstate), chat skipped\n");
        return;
    }
    char rules_path[LINE_CAP], voices_path[LINE_CAP], sib[LINE_CAP];
    {
        char suffix[LINE_CAP];
        if (snprintf(suffix, sizeof suffix, "%s/rules.pdl", appdir) >= (int)sizeof suffix ||
            snprintf(rules_path, sizeof rules_path, "%s", suffix) >= (int)sizeof rules_path ||
            snprintf(suffix, sizeof suffix, "%s/voices.pdl", appdir) >= (int)sizeof suffix ||
            snprintf(voices_path, sizeof voices_path, "%s", suffix) >= (int)sizeof voices_path) {
            fprintf(stderr, "chim_play_op: appdir path too long, chat skipped\n");
            return;
        }
    }
    sibling_path(sib, sizeof sib, argv0, "chim_chat_op.+x");
    char *const args[] = {sib, rules_path, (char *)ledger_path, fields[0],
                          fields[1], fields[2], voices_path, fields[3],
                          (char *)"tick", NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    if (out) {
        fputs(out, stdout);
        free(out);
    }
    if (code != 0)
        fprintf(stderr, "chim_play_op: chat tick skipped (exit %d)\n", code);
}

/*
 * Derived position of a unit: last MOVE target, else its SPAWN (x,y);
 * replay in file order, last wins. Returns 1 found, 0 not found,
 * -1 malformed row for this unit (message already on stderr).
 */
static int derive_pos(const char *ledger_path, const char *unit, int *ox, int *oy)
{
    char line[LINE_CAP];
    FILE *f = open_read(ledger_path);
    long lineno = 0;
    int found = 0, x = 0, y = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[1], unit) != 0)
            continue;
        if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !parse_int_strict(fields[5], &sx) ||
                !parse_int_strict(fields[6], &sy)) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n", ledger_path, lineno);
                fclose(f);
                return -1;
            }
            x = sx; y = sy; found = 1;
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x1, y1;
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1)) {
                fprintf(stderr, "%s:%ld: bad MOVE row\n", ledger_path, lineno);
                fclose(f);
                return -1;
            }
            x = x1; y = y1; found = 1;
        }
    }
    fclose(f);
    if (found) {
        *ox = x;
        *oy = y;
    }
    return found;
}

/* ---------------- start ---------------- */

typedef struct {
    char id[NAME_CAP];
    long long bank_s, inc_s, players;
} Mode;

typedef struct {
    char sheet[NAME_CAP];
    int is_unit;   /* first RULE | unit_sheet | <sheet> row decides */
    long counter;  /* spawn numbering for this sheet */
} UnitSheet;

typedef struct {
    int x, y;
    char sheet[NAME_CAP];
    char charindex[32];
    char evname[256];   /* original RPG Maker event name from names.pdl ("" = none) */
} EventRow;

/* summon/auto patch: parked summon home (RULE | summon ... home= + sheet=) */
typedef struct {
    int x, y;
    char sheet[NAME_CAP];
} SummonHome;

/* Slugify an event name into a ledger-safe unit id: lowercase, [a-z0-9]
 * kept, every other run becomes one '_', edge '_' trimmed. Empty -> "". */
static void slugify(const char *in, char *out, size_t cap)
{
    size_t n = 0; int last_us = 1; /* suppress leading '_' */
    for (const char *s = in; *s && n + 1 < cap; s++) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out[n++] = c; last_us = 0;
        } else if (!last_us) {
            out[n++] = '_'; last_us = 1;
        }
    }
    while (n > 0 && out[n - 1] == '_') n--;
    out[n] = 0;
}

static const char *seat_of(int x, int y, int w, int h, long long players)
{
    int east = x >= w / 2;
    int south = y >= h / 2;
    if (players == 2) return east ? "P2" : "P1"; /* lead fix 2026-12-15: 2p west=P1 east=P2 (worker mapped SE->P4, a seat that does not exist in 2p) */
    if (!east && !south) return "P1";
    if (east && !south) return "P2";
    if (!east && south) return "P3";
    return "P4";
}

static int verb_start(const char *argv0, const char *appdir, const char *mapdir,
                      const char *ledger_path, const char *mode_id)
{
    char line[LINE_CAP];

    /* Refusal order per spec listing: EXISTS, then NOMODE, then BADMODE. */
    struct stat st;
    if (stat(ledger_path, &st) == 0) {
        if (st.st_size > 0)
            return refuse("EXISTS");
    } else if (errno != ENOENT) {
        die2(ledger_path, strerror(errno));
    }

    /* --- modes.pdl: find the MODE row --- */
    char modes_path[LINE_CAP];
    join_path(modes_path, sizeof modes_path, appdir, "modes.pdl");
    Mode mode;
    memset(&mode, 0, sizeof mode);
    int have_mode = 0, mode_bad = 0;
    FILE *f = open_read(modes_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "MODE") != 0)
            continue;
        if (strcmp(fields[1], mode_id) != 0)
            continue;
        have_mode = 1;
        snprintf(mode.id, sizeof mode.id, "%s", fields[1]);
        if (nf != 7 || !parse_ll(fields[3], &mode.bank_s) ||
            !parse_ll(fields[4], &mode.inc_s) ||
            !parse_ll(fields[5], &mode.players))
            mode_bad = 1;
        break;
    }
    fclose(f);
    if (!have_mode)
        return refuse("NOMODE");
    if (mode_bad)
        return refuse("BADMODE");
    if (mode.bank_s == 0 && strcmp(mode_id, "custom") != 0)
        return refuse("BADMODE");
    if (mode.players != 2 && mode.players != 4)
        return refuse("BADMODE");

    /* --- rules.pdl: unit_sheet classification (first match decides) --- */
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    UnitSheet *sheets = NULL;
    size_t nsheets = 0, sheetcap = 0;
    /* summon/auto patch: collect summon homes in the same rules pass */
    SummonHome *homes = NULL;
    size_t nhomes = 0, homecap = 0;
    f = open_read(rules_path);
    lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        /* summon/auto patch: RULE | summon | <name> | sheet=<s> | char=<n> |
         * kind=<k> | home=<x>,<y> (fields 3 and 6); unusable rows ignored. */
        if (nf >= 7 && strcmp(fields[0], "RULE") == 0 &&
            strcmp(fields[1], "summon") == 0 &&
            strncmp(fields[3], "sheet=", 6) == 0 &&
            strncmp(fields[6], "home=", 5) == 0) {
            int hx, hy;
            if (parse_pair(fields[6] + 5, &hx, &hy) && fields[3][6]) {
                if (nhomes == homecap) {
                    homecap = homecap ? homecap * 2 : 16;
                    homes = xrealloc(homes, homecap * sizeof *homes, rules_path);
                }
                homes[nhomes].x = hx; homes[nhomes].y = hy;
                snprintf(homes[nhomes].sheet, sizeof homes[nhomes].sheet,
                         "%s", fields[3] + 6);
                nhomes++;
            }
            continue;
        }
        if (nf < 4 || strcmp(fields[0], "RULE") != 0 ||
            strcmp(fields[1], "unit_sheet") != 0)
            continue;
        long long v;
        if (!parse_ll(fields[3], &v))
            continue; /* unusable row: sheet simply not classified unit */
        size_t i;
        for (i = 0; i < nsheets; i++)
            if (strcmp(sheets[i].sheet, fields[2]) == 0)
                break;
        if (i < nsheets)
            continue; /* first row for this sheet already decided */
        if (nsheets == sheetcap) {
            sheetcap = sheetcap ? sheetcap * 2 : 16;
            sheets = xrealloc(sheets, sheetcap * sizeof *sheets, rules_path);
        }
        memset(&sheets[nsheets], 0, sizeof sheets[nsheets]);
        snprintf(sheets[nsheets].sheet, sizeof sheets[nsheets].sheet,
                 "%s", fields[2]);
        sheets[nsheets].is_unit = (v == 1);
        nsheets++;
    }
    fclose(f);

    /* --- cells.txt: board width/height for the quadrant split --- */
    int w = -1, h = -1;
    char cells_path[LINE_CAP];
    join_path(cells_path, sizeof cells_path, mapdir, "cells.txt");
    f = open_read(cells_path);
    while (fgets(line, sizeof line, f)) {
        if (w < 0 && strncmp(line, "width=", 6) == 0)
            w = atoi(line + 6);
        else if (h < 0 && strncmp(line, "height=", 7) == 0)
            h = atoi(line + 7);
        if (w > 0 && h > 0)
            break;
    }
    fclose(f);
    if (w <= 0 || h <= 0)
        die2(cells_path, "missing/bad width=/height= header");

    /* --- events.txt: collect unit spawns before appending anything --- */
    char events_path[LINE_CAP];
    join_path(events_path, sizeof events_path, mapdir, "events.txt");
    EventRow *events = NULL;
    size_t nevents = 0, eventcap = 0;
    f = open_read(events_path);
    lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        int x, y, r, g, b, dir, frame;
        char sheet[NAME_CAP], ci[32];
        int got = sscanf(t, "%d %d %d %d %d %127s %31s %d %d",
                         &x, &y, &r, &g, &b, sheet, ci, &dir, &frame);
        (void)r; (void)g; (void)b; (void)dir; (void)frame;
        if (got < 7) {
            fprintf(stderr, "%s:%ld: bad events row\n", events_path, lineno);
            exit(2);
        }
        /* charIndex (field 7) is kept verbatim as a token; validators
         * parse it as an integer, so a non-integer here is a file error. */
        int ci_int;
        if (!parse_int_strict(ci, &ci_int)) {
            fprintf(stderr, "%s:%ld: bad charIndex '%s'\n",
                    events_path, lineno, ci);
            exit(2);
        }
        size_t i;
        int is_unit = 0;
        for (i = 0; i < nsheets; i++)
            if (strcmp(sheets[i].sheet, sheet) == 0) {
                is_unit = sheets[i].is_unit;
                break;
            }
        if (!is_unit)
            continue;
        /* summon/auto patch: parked summon home -> no SPAWN at start
         * (spawns= drops by the catalogued count; see header). */
        {
            int parked = 0;
            for (size_t hi = 0; hi < nhomes; hi++)
                if (homes[hi].x == x && homes[hi].y == y &&
                    strcmp(homes[hi].sheet, sheet) == 0) { parked = 1; break; }
            if (parked)
                continue;
        }
        if (nevents == eventcap) {
            eventcap = eventcap ? eventcap * 2 : 64;
            events = xrealloc(events, eventcap * sizeof *events, events_path);
        }
        memset(&events[nevents], 0, sizeof events[nevents]);
        events[nevents].x = x;
        events[nevents].y = y;
        snprintf(events[nevents].sheet, sizeof events[nevents].sheet,
                 "%s", sheet);
        snprintf(events[nevents].charindex,
                 sizeof events[nevents].charindex, "%s", ci);
        nevents++;
    }
    fclose(f);

    /* Original RPG Maker event names (optional names.pdl beside events.txt):
     * NAME | x | y | sheet | <event name>. Matched by (x,y,sheet) in file
     * order; unmatched spawns fall back to <sheet>-<n> ids. */
    {
        char names_path[LINE_CAP];
        join_path(names_path, sizeof names_path, mapdir, "names.pdl");
        FILE *nf = fopen(names_path, "r");
        if (nf) {
            while (fgets(line, sizeof line, nf)) {
                char *tt = trim(line);
                if (*tt == '\0' || *tt == '#') continue;
                char *fields[MAX_FIELDS];
                int nf2 = split_fields(tt, fields, MAX_FIELDS);
                if (nf2 < 5 || strcmp(fields[0], "NAME") != 0) continue;
                int nx, ny;
                if (!parse_int_strict(fields[1], &nx) || !parse_int_strict(fields[2], &ny)) continue;
                for (size_t ei = 0; ei < nevents; ei++) {
                    if (events[ei].evname[0] == '\0' &&
                        events[ei].x == nx && events[ei].y == ny &&
                        strcmp(events[ei].sheet, fields[3]) == 0) {
                        snprintf(events[ei].evname, sizeof events[ei].evname, "%s", fields[4]);
                        break;
                    }
                }
            }
            fclose(nf);
        }
    }

    /* --- all inputs validated; append the ledger rows --- */
    char row[LINE_CAP];
    snprintf(row, sizeof row, "INIT | game | chim-%s | seed | 1 | rules_hash | none\n",
             mode_id);
    append_line(ledger_path, row);

    snprintf(row, sizeof row, "CLOCK | %s | %lld | %lld\n",
             mode_id, mode.bank_s, mode.inc_s);
    append_line(ledger_path, row);

    static const char *const quad4[4] = {"NW", "NE", "SW", "SE"};
    /* summon/auto patch: auto_* modes seat AI opponents */
    const char *seat_kind = strncmp(mode_id, "auto_", 5) == 0 ? "ai" : "human";
    int nseats;
    if (mode.players == 2) {
        snprintf(row, sizeof row, "SEAT | P1 | NW | %s | P1\n", seat_kind);
        append_line(ledger_path, row);
        snprintf(row, sizeof row, "SEAT | P2 | SE | %s | P2\n", seat_kind);
        append_line(ledger_path, row);
        nseats = 2;
    } else {
        for (int i = 0; i < 4; i++) {
            snprintf(row, sizeof row, "SEAT | P%d | %s | %s | P%d\n",
                     i + 1, quad4[i], seat_kind, i + 1);
            append_line(ledger_path, row);
        }
        nseats = 4;
    }

    for (size_t i = 0; i < nevents; i++) {
        size_t s;
        for (s = 0; s < nsheets; s++)
            if (strcmp(sheets[s].sheet, events[i].sheet) == 0)
                break;
        /* s < nsheets is guaranteed: only unit sheets were collected. */
        sheets[s].counter++;
        char unit_id[NAME_CAP];
        {
            char slug[NAME_CAP];
            slugify(events[i].evname, slug, sizeof slug);
            if (slug[0]) {
                /* de-duplicate identical names (e.g. four "gabriel legal mech lol") */
                snprintf(unit_id, sizeof unit_id, "%s", slug);
                for (size_t k = 0; k < i; k++) {
                    char prev[NAME_CAP];
                    slugify(events[k].evname, prev, sizeof prev);
                    if (strcmp(prev, slug) == 0 && unit_id[0])
                        snprintf(unit_id, sizeof unit_id, "%s-%s", slug, events[i].sheet);
                }
                static char seen_ids[1024][NAME_CAP]; static size_t nseen = 0;
                /* uniqueness suffix by occurrence count of the base slug */
                int occ = 0;
                for (size_t k = 0; k < i; k++) {
                    char prev[NAME_CAP];
                    slugify(events[k].evname, prev, sizeof prev);
                    if (strcmp(prev, slug) == 0) occ++;
                }
                if (occ > 0) snprintf(unit_id, sizeof unit_id, "%s_%d", slug, occ + 1);
                (void)seen_ids; (void)nseen;
            } else {
                snprintf(unit_id, sizeof unit_id, "%s-%ld", events[i].sheet, sheets[s].counter);
            }
        }
        snprintf(row, sizeof row, "SPAWN | %s | %s | %s | %s | %d | %d\n",
                 unit_id,
                 seat_of(events[i].x, events[i].y, w, h, mode.players),
                 events[i].sheet, events[i].charindex,
                 events[i].x, events[i].y);
        append_line(ledger_path, row);
    }

    snprintf(row, sizeof row, "TURN | 1 | P1 | %lld\n", now_ms());
    append_line(ledger_path, row);

    printf("STARTED | %s | seats=%d | spawns=%zu\n", mode_id, nseats, nevents);
    chat_tick(argv0, appdir, ledger_path);
    free(events);
    free(sheets);
    free(homes); /* summon/auto patch */
    return 0;
}

/* ---------------- move / capture ---------------- */

static int verb_move(const char *argv0, const char *appdir, const char *mapdir,
                     const char *ledger_path, const char *unit,
                     const char *tx_s, const char *ty_s)
{
    int tx, ty;
    if (!parse_int_strict(tx_s, &tx) || !parse_int_strict(ty_s, &ty)) {
        fprintf(stderr, "chim_play_op: move target must be integers, got '%s' '%s'\n",
                tx_s, ty_s);
        return 2;
    }
    int x0, y0;
    int have = derive_pos(ledger_path, unit, &x0, &y0);
    if (have < 0)
        return 2;
    /* have == 0 (unknown unit): the validator will REFUSE NOUNIT; there
     * is no position to record, and we append nothing either way. */

    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_move_op.+x");
    char *const args[] = {(char *)sib, (char *)mapdir, rules_path,
                          (char *)ledger_path, (char *)unit,
                          (char *)tx_s, (char *)ty_s, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    if (code != 0) {
        free(out);
        return code == 3 ? 3 : code;
    }

    /* Parse "OK | <unit> | cost=<n> | path=<x>,<y>;..." */
    const char *cpos = strstr(out, "cost=");
    const char *ppos = strstr(out, "path=");
    long long cost;
    char *cend = NULL;
    if (!cpos || !ppos || ppos < cpos) {
        fprintf(stderr, "chim_play_op: cannot parse chim_move_op output: %s", out);
        free(out);
        return 2;
    }
    errno = 0;
    cost = strtoll(cpos + 5, &cend, 10);
    if (errno == ERANGE || cend == cpos + 5 || cost < 0) {
        fprintf(stderr, "chim_play_op: cannot parse cost in: %s", out);
        free(out);
        return 2;
    }
    const char *pstart = ppos + 5;
    char pathbuf[LINE_CAP];
    {
        const char *eol = pstart;
        while (*eol && *eol != '\n' && *eol != '\r')
            eol++;
        size_t plen = (size_t)(eol - pstart);
        while (plen > 0 && isspace((unsigned char)pstart[plen - 1]))
            plen--;
        if (plen == 0 || plen >= sizeof pathbuf) {
            fprintf(stderr, "chim_play_op: bad path in chim_move_op output\n");
            free(out);
            return 2;
        }
        memcpy(pathbuf, pstart, plen);
        pathbuf[plen] = '\0';
    }
    free(out);
    if (!have) {
        fprintf(stderr, "chim_play_op: validator said OK but unit %s has no position\n",
                unit);
        return 2;
    }

    char row[LINE_CAP];
    int rn = snprintf(row, sizeof row,
             "MOVE | %s | %d,%d | %d,%d | cost | %lld | path | %s | t_ms | %lld\n",
             unit, x0, y0, tx, ty, cost, pathbuf, now_ms());
    if (rn < 0 || (size_t)rn >= sizeof row)
        die2(ledger_path, "MOVE row too long");
    append_line(ledger_path, row);
    printf("MOVED | %s -> %d,%d\n", unit, tx, ty);
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}

/* xp wiring (defined in the summon/skill section below, after
 * extract_token): award XP for <source> to <unit>. Cosmetic-safe:
 * failures are stderr-only, never change the caller's exit code. */
static int verb_result(const char *argv0, const char *ledger_path);
static void settle(const char *argv0, const char *ledger_path);
static void xp_award(const char *argv0, const char *appdir,
                     const char *ledger_path, const char *unit,
                     const char *source);

static int verb_capture(const char *argv0, const char *appdir,
                        const char *ledger_path, const char *attacker,
                        const char *target)
{
    int tx, ty;
    int have = derive_pos(ledger_path, target, &tx, &ty);
    if (have < 0)
        return 2;

    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_capture_op.+x");
    char *const args[] = {(char *)sib, rules_path, (char *)ledger_path,
                          (char *)attacker, (char *)target, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    if (code == 3 && out && strstr(out, "WEAK")) {
        /* Loyalty fallback (2026-12-15): v1 attack>defence refused, so
         * try TSOTSSECRETS loyalty capture via chim_capture2_op. Its
         * refusal is relayed after the WEAK line; a loyalty success
         * appends the same CAPTURE row as v1. Damage-mode outcomes of
         * capture2 are unreachable here (v1 already captures whenever
         * attack>defence), deliberately not handled. */
        fputs(out, stdout);
        free(out);
        sibling_path(sib, sizeof sib, argv0, "chim_capture2_op.+x");
        char *const args2[] = {sib, rules_path, (char *)ledger_path,
                               (char *)attacker, (char *)target,
                               (char *)"loyalty", NULL};
        out = NULL;
        code = run_sibling(sib, args2, &out);
        fputs(out, stdout);
        int loyalty_ok = code == 0 && out && strstr(out, "captures");
        free(out);
        if (!loyalty_ok)
            return code == 3 ? 3 : code;
        if (!have) {
            fprintf(stderr, "chim_play_op: validator said OK but target %s has no position\n",
                    target);
            return 2;
        }
        char row[LINE_CAP];
        snprintf(row, sizeof row, "CAPTURE | %s | takes | %s | %d,%d\n",
                 attacker, target, tx, ty);
        append_line(ledger_path, row);
        printf("CAPTURED | %s takes %s (loyalty)\n", attacker, target);
        xp_award(argv0, appdir, ledger_path, attacker, "capture");
        chat_tick(argv0, appdir, ledger_path);
        return 0;
    }
    fputs(out, stdout);
    free(out);
    if (code != 0)
        return code == 3 ? 3 : code;
    if (!have) {
        fprintf(stderr, "chim_play_op: validator said OK but target %s has no position\n",
                target);
        return 2;
    }

    char row[LINE_CAP];
    snprintf(row, sizeof row, "CAPTURE | %s | takes | %s | %d,%d\n",
             attacker, target, tx, ty);
    append_line(ledger_path, row);
    printf("CAPTURED | %s takes %s\n", attacker, target);
    xp_award(argv0, appdir, ledger_path, attacker, "capture");
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}

/* ---------------- summon/auto patch: skill / chest / summon / lever ---------------- */

/* Current turncounter = count of TURN rows (replay). Caller handles open. */
static long long count_turns(const char *ledger_path)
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
        if (nf >= 1 && strcmp(fields[0], "TURN") == 0)
            n++;
    }
    fclose(f);
    return n;
}

/* summon/auto patch: copy "<key>=<tok>" value (to space/|/EOL) from sibling
 * OK line into buf. Returns 1 found and non-empty, 0 otherwise. */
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

/* summon/auto patch: first-match RULE | skill row lookup for cd=/kind=.
 * Field order cost_mp/cd/range/power/kind (fields 3..7). Returns 1 ok,
 * 0 missing/malformed (kind must be damage|heal, cd an integer >= 0). */
static int lookup_skill_rule(const char *rules_path, const char *skill,
                             long long *cd_out, char *kind_buf, size_t kindcap,
                             long long *soul_out, long long *crime_out)
{
    char line[LINE_CAP];
    FILE *f = open_read(rules_path);
    int found = 0;
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 3 || strcmp(fields[0], "RULE") != 0 ||
            strcmp(fields[1], "skill") != 0 ||
            strcmp(fields[2], skill) != 0)
            continue;
        found = 1; /* first match decides, even if malformed */
        if (nf >= 8 && strncmp(fields[4], "cd=", 3) == 0 &&
            strncmp(fields[7], "kind=", 5) == 0 && fields[7][5]) {
            long long cd;
            if (parse_ll(fields[4] + 3, &cd) && cd >= 0 &&
                (strcmp(fields[7] + 5, "damage") == 0 ||
                 strcmp(fields[7] + 5, "heal") == 0) &&
                strlen(fields[7] + 5) < kindcap) {
                *cd_out = cd;
                snprintf(kind_buf, kindcap, "%s", fields[7] + 5);
                /* waitcast play patch: trailing soul=/crime= (validator
                 * already grammar-checked them; absent = 0). */
                if (soul_out) *soul_out = 0;
                if (crime_out) *crime_out = 0;
                for (int fi = 8; fi < nf; fi++) {
                    long long v;
                    if (strncmp(fields[fi], "soul=", 5) == 0 &&
                        parse_ll(fields[fi] + 5, &v) && soul_out)
                        *soul_out = v;
                    else if (strncmp(fields[fi], "crime=", 6) == 0 &&
                             parse_ll(fields[fi] + 6, &v) && crime_out)
                        *crime_out = v;
                }
                fclose(f);
                return 1;
            }
        }
        break;
    }
    fclose(f);
    (void)found;
    return 0;
}

/* summon/auto patch: first-match RULE | summon row lookup for sheet=/char=.
 * Returns 1 ok, 0 missing/malformed (char must be an integer). */
static int lookup_summon_rule(const char *rules_path, const char *name,
                              char *sheet_buf, size_t sheetcap,
                              char *char_buf, size_t charcap)
{
    char line[LINE_CAP];
    FILE *f = open_read(rules_path);
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 3 || strcmp(fields[0], "RULE") != 0 ||
            strcmp(fields[1], "summon") != 0 ||
            strcmp(fields[2], name) != 0)
            continue;
        if (nf >= 5 && strncmp(fields[3], "sheet=", 6) == 0 && fields[3][6] &&
            strncmp(fields[4], "char=", 5) == 0 && fields[4][5] &&
            strlen(fields[3] + 6) < sheetcap && strlen(fields[4] + 5) < charcap) {
            int ci;
            if (parse_int_strict(fields[4] + 5, &ci)) {
                snprintf(sheet_buf, sheetcap, "%s", fields[3] + 6);
                snprintf(char_buf, charcap, "%s", fields[4] + 5);
                fclose(f);
                return 1;
            }
        }
        break; /* first match decides, even if malformed */
    }
    fclose(f);
    return 0;
}

/* XP wiring: gain preview -> append XP row -> levelup -> append LEVEL
 * (+EFFECT mhp/mmp) when the derived level rose. All failures are
 * stderr-only (the game row already stands; XP never fails a verb). */
static void xp_award(const char *argv0, const char *appdir,
                     const char *ledger_path, const char *unit,
                     const char *source)
{
    char rules_path[LINE_CAP], classes_path[LINE_CAP], sib[LINE_CAP];
    if (snprintf(rules_path, sizeof rules_path, "%s/rules.pdl", appdir) >= (int)sizeof rules_path ||
        snprintf(classes_path, sizeof classes_path, "%s/data/classes.pdl", appdir) >= (int)sizeof classes_path) {
        fprintf(stderr, "chim_play_op: appdir path too long, xp skipped\n");
        return;
    }
    sibling_path(sib, sizeof sib, argv0, "chim_xp_op.+x");
    char *const gain_args[] = {sib, classes_path, rules_path,
                               (char *)ledger_path, (char *)"gain",
                               (char *)unit, (char *)source, NULL};
    char *out = NULL;
    int code = run_sibling(sib, gain_args, &out);
    if (code != 0 || !out) {
        fprintf(stderr, "chim_play_op: xp award skipped (%s exit %d)\n",
                source, code);
        free(out);
        return;
    }
    /* OK | <unit> gains <amt> xp (<source>) | xp_after=.. | lv_after=.. */
    const char *gp = strstr(out, " gains ");
    char *endp = NULL;
    long long amt = gp ? strtoll(gp + 7, &endp, 10) : 0;
    char lv_after_s[32];
    int have_lv = extract_token(out, "lv_after=", lv_after_s,
                                sizeof lv_after_s);
    free(out);
    if (!gp || endp == gp + 7) {
        fprintf(stderr, "chim_play_op: cannot parse chim_xp_op gain output\n");
        return;
    }
    if (amt <= 0)
        return; /* nothing to award (absent RULE = 0, documented) */
    char row[LINE_CAP];
    snprintf(row, sizeof row, "XP | %s | %lld | %s\n", unit, amt, source);
    append_line(ledger_path, row);
    printf("XPAWARD | %s | +%lld xp (%s)\n", unit, amt, source);

    char *const lv_args[] = {sib, classes_path, rules_path,
                             (char *)ledger_path, (char *)"levelup",
                             (char *)unit, NULL};
    out = NULL;
    code = run_sibling(sib, lv_args, &out);
    if (code != 0 || !out) {
        fprintf(stderr, "chim_play_op: xp levelup check skipped (exit %d)\n",
                code);
        free(out);
        return;
    }
    if (strstr(out, "nochange")) {
        free(out);
        return;
    }
    /* LEVELUP | <unit> | lv=<n> | mhp<d> | mmp<d> | atk<d> | ... */
    char lv_s[32];
    const char *mhpp = strstr(out, "mhp");
    const char *mmpp = strstr(out, "mmp");
    long long mhp = 0, mmp = 0;
    int ok = extract_token(out, "lv=", lv_s, sizeof lv_s) && mhpp && mmpp;
    if (mhpp) { char *e = NULL; mhp = strtoll(mhpp + 3, &e, 10); ok = ok && e != mhpp + 3; }
    if (mmpp) { char *e = NULL; mmp = strtoll(mmpp + 3, &e, 10); ok = ok && e != mmpp + 3; }
    if (!ok) {
        fprintf(stderr, "chim_play_op: cannot parse chim_xp_op levelup output: %s", out);
        free(out);
        return;
    }
    (void)have_lv;
    snprintf(row, sizeof row, "LEVEL | %s | %s\n", unit, lv_s);
    append_line(ledger_path, row);
    snprintf(row, sizeof row, "EFFECT | %s | levelup | %lld | %lld | none | 0\n",
             unit, mhp, mmp);
    append_line(ledger_path, row);
    printf("LEVELLED | %s | lv=%s | mhp%+lld | mmp%+lld\n",
           unit, lv_s, mhp, mmp);
    free(out);
}

/* waitcast play patch: last TURN row's number field (skill_op's
 * current_turn), for CASTSTART/CAST rows. 0 when no TURN row. */
static long long last_turn_n(const char *ledger_path)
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
        if (nf >= 2 && strcmp(fields[0], "TURN") == 0) {
            long long v;
            if (parse_ll(fields[1], &v))
                n = v;
        }
    }
    fclose(f);
    return n;
}

static int verb_skill(const char *argv0, const char *appdir,
                      const char *ledger_path, const char *unit,
                      const char *skill, const char *tx_s, const char *ty_s)
{
    int tx, ty;
    if (!parse_int_strict(tx_s, &tx) || !parse_int_strict(ty_s, &ty)) {
        fprintf(stderr, "chim_play_op: skill target must be integers, got '%s' '%s'\n",
                tx_s, ty_s);
        return 2;
    }
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_skill_op.+x");
    char *const args[] = {sib, rules_path, (char *)ledger_path, (char *)unit,
                          (char *)skill, (char *)tx_s, (char *)ty_s, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    if (code != 0) {
        free(out);
        return code == 3 ? 3 : code;
    }
    /* waitcast play patch: charged start -- validator printed
     * CASTSTART (no OK/power tokens). Append CASTSTART row only
     * (no SKILL/EFFECT/XP yet; completion appends those + CAST). */
    if (strncmp(out, "CASTSTART |", 11) == 0) {
        char row[LINE_CAP];
        snprintf(row, sizeof row, "CASTSTART | %s | %s | %lld\n",
                 unit, skill, last_turn_n(ledger_path));
        append_line(ledger_path, row);
        printf("CASTSTARTED | %s begins %s\n", unit, skill);
        free(out);
        chat_tick(argv0, appdir, ledger_path);
        return 0;
    }
    int charged = strstr(out, "charged=1") != NULL;
    /* Parse "OK | <unit> casts <skill> on <target> | power=<n> | mp_after=<n>" */
    char power_s[64], mp_s[64], target[NAME_CAP];
    const char *on = strstr(out, " on ");
    const char *bar = on ? strstr(on + 4, " |") : NULL;
    if (strncmp(out, "OK", 2) != 0 || !on || !bar ||
        !extract_token(out, "power=", power_s, sizeof power_s) ||
        !extract_token(out, "mp_after=", mp_s, sizeof mp_s)) {
        fprintf(stderr, "chim_play_op: cannot parse chim_skill_op output: %s", out);
        free(out);
        return 2;
    }
    {
        size_t len = (size_t)(bar - (on + 4));
        while (len > 0 && isspace((unsigned char)on[4 + len - 1]))
            len--;
        if (len == 0 || len >= sizeof target) {
            fprintf(stderr, "chim_play_op: bad target in chim_skill_op output: %s", out);
            free(out);
            return 2;
        }
        memcpy(target, on + 4, len);
        target[len] = '\0';
    }
    long long power, mp_after;
    if (!parse_ll(power_s, &power) || !parse_ll(mp_s, &mp_after)) {
        fprintf(stderr, "chim_play_op: bad power/mp_after in chim_skill_op output: %s", out);
        free(out);
        return 2;
    }
    free(out);
    char kind[32];
    long long cd, soul_cost = 0, crime_pts = 0;
    if (!lookup_skill_rule(rules_path, skill, &cd, kind, sizeof kind,
                           &soul_cost, &crime_pts)) {
        fprintf(stderr, "chim_play_op: missing/malformed RULE | skill | %s row in %s\n",
                skill, rules_path);
        return 2;
    }
    long long cd_until = count_turns(ledger_path) + cd;
    long long hpdelta = strcmp(kind, "heal") == 0 ? power : -power;
    char row[LINE_CAP];
    snprintf(row, sizeof row,
             "SKILL | %s | %s | target | %d,%d | mp_after | %lld | cd_until | %lld\n",
             unit, skill, tx, ty, mp_after, cd_until);
    append_line(ledger_path, row);
    snprintf(row, sizeof row, "EFFECT | %s | %s | %lld | 0 | - | 0\n",
             target, kind, hpdelta);
    append_line(ledger_path, row);
    /* waitcast play patch: completion extras -- CAST marker, soul
     * debit, crime record (amounts from the same RULE row the
     * validator gated on). */
    if (charged) {
        snprintf(row, sizeof row, "CAST | %s | %s | %lld\n",
                 unit, skill, last_turn_n(ledger_path));
        append_line(ledger_path, row);
    }
    if (soul_cost > 0) {
        snprintf(row, sizeof row, "SOUL | %s | %lld | %s\n",
                 unit, -soul_cost, skill);
        append_line(ledger_path, row);
    }
    if (crime_pts > 0) {
        snprintf(row, sizeof row, "CRIME | %s | %lld | %s\n",
                 unit, crime_pts, skill);
        append_line(ledger_path, row);
    }
    printf("SKILLED | %s casts %s on %s\n", unit, skill, target);
    xp_award(argv0, appdir, ledger_path, unit, "skill");
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}

/* act patch start: first-match RULE | diplo row lookup for cd=.
 * Field order cost_mp/cd/range/enemy_delta/friend_delta (fields 2..6).
 * Returns 1 ok, 0 missing/malformed (cd an integer >= 0). */
static int lookup_diplo_rule(const char *rules_path, long long *cd_out)
{
    char line[LINE_CAP];
    FILE *f = open_read(rules_path);
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 3 || strcmp(fields[0], "RULE") != 0 ||
            strcmp(fields[1], "diplo") != 0)
            continue;
        /* first match decides, even if malformed */
        if (nf == 7 && strncmp(fields[2], "cost_mp=", 8) == 0 &&
            strncmp(fields[3], "cd=", 3) == 0 &&
            strncmp(fields[4], "range=", 6) == 0 &&
            strncmp(fields[5], "enemy_delta=", 12) == 0 &&
            strncmp(fields[6], "friend_delta=", 13) == 0) {
            long long cd;
            if (parse_ll(fields[3] + 3, &cd) && cd >= 0) {
                *cd_out = cd;
                fclose(f);
                return 1;
            }
        }
        break;
    }
    fclose(f);
    return 0;
}

/* act patch: defend <unit> via sibling chim_act_op. */
static int verb_defend(const char *argv0, const char *appdir,
                       const char *ledger_path, const char *unit)
{
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_act_op.+x");
    char *const args[] = {sib, rules_path, (char *)ledger_path,
                          (char *)"defend", (char *)unit, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    if (code != 0) {
        free(out);
        return code == 3 ? 3 : code;
    }
    if (strncmp(out, "OK", 2) != 0) {
        fprintf(stderr, "chim_play_op: cannot parse chim_act_op output: %s", out);
        free(out);
        return 2;
    }
    free(out);
    char row[LINE_CAP];
    snprintf(row, sizeof row, "DEFEND | %s\n", unit);
    append_line(ledger_path, row);
    printf("DEFENDED | %s defends\n", unit);
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}

/* act patch: diplo <unit> <tx> <ty> <enemy|friend> via chim_act_op. */
static int verb_diplo(const char *argv0, const char *appdir,
                      const char *ledger_path, const char *unit,
                      const char *tx_s, const char *ty_s, const char *mode)
{
    int tx, ty;
    if (!parse_int_strict(tx_s, &tx) || !parse_int_strict(ty_s, &ty)) {
        fprintf(stderr, "chim_play_op: diplo target must be integers, got '%s' '%s'\n",
                tx_s, ty_s);
        return 2;
    }
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_act_op.+x");
    char *const args[] = {sib, rules_path, (char *)ledger_path,
                          (char *)"diplo", (char *)unit,
                          (char *)tx_s, (char *)ty_s, (char *)mode, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    if (code != 0) {
        free(out);
        return code == 3 ? 3 : code;
    }
    /* Parse "OK | <unit> diplomacy on <target> | loyalty_delta=.. | mp_after=.." */
    char delta_s[64], mp_s[64], target[NAME_CAP];
    const char *on = strstr(out, " on ");
    const char *bar = on ? strstr(on + 4, " |") : NULL;
    if (strncmp(out, "OK", 2) != 0 || !on || !bar ||
        !extract_token(out, "loyalty_delta=", delta_s, sizeof delta_s) ||
        !extract_token(out, "mp_after=", mp_s, sizeof mp_s)) {
        fprintf(stderr, "chim_play_op: cannot parse chim_act_op output: %s", out);
        free(out);
        return 2;
    }
    {
        size_t len = (size_t)(bar - (on + 4));
        while (len > 0 && isspace((unsigned char)on[4 + len - 1]))
            len--;
        if (len == 0 || len >= sizeof target) {
            fprintf(stderr, "chim_play_op: bad target in chim_act_op output: %s", out);
            free(out);
            return 2;
        }
        memcpy(target, on + 4, len);
        target[len] = '\0';
    }
    long long delta, mp_after;
    if (!parse_ll(delta_s, &delta) || !parse_ll(mp_s, &mp_after)) {
        fprintf(stderr, "chim_play_op: bad loyalty_delta/mp_after in chim_act_op output: %s", out);
        free(out);
        return 2;
    }
    free(out);
    long long cd;
    if (!lookup_diplo_rule(rules_path, &cd)) {
        fprintf(stderr, "chim_play_op: missing/malformed RULE | diplo row in %s\n",
                rules_path);
        return 2;
    }
    long long cd_until = count_turns(ledger_path) + cd;
    char row[LINE_CAP];
    snprintf(row, sizeof row,
             "SKILL | %s | diplo | target | %d,%d | mp_after | %lld | cd_until | %lld\n",
             unit, tx, ty, mp_after, cd_until);
    append_line(ledger_path, row);
    snprintf(row, sizeof row, "EFFECT | %s | loyalty | 0 | %lld | none | 0\n",
             target, delta);
    append_line(ledger_path, row);
    printf("DIPLOED | %s diplomacy on %s\n", unit, target);
    xp_award(argv0, appdir, ledger_path, unit, "skill");
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}
/* act patch end */

/* summon/auto patch: one family verb (chest/summon/lever via chim_summon_op).
 * name is non-NULL only for summon. */
static int verb_summon_family(const char *argv0, const char *appdir,
                              const char *mapdir, const char *ledger_path,
                              const char *verbword, const char *unit,
                              const char *name, const char *x_s, const char *y_s)
{
    int x, y;
    if (!parse_int_strict(x_s, &x) || !parse_int_strict(y_s, &y)) {
        fprintf(stderr, "chim_play_op: %s target must be integers, got '%s' '%s'\n",
                verbword, x_s, y_s);
        return 2;
    }
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_summon_op.+x");
    char *const args[] = {sib, (char *)mapdir, rules_path, (char *)ledger_path,
                          (char *)verbword, (char *)unit,
                          (char *)name, (char *)x_s, (char *)y_s, NULL};
    /* chest/lever have no name token: build a shifted argv for them */
    char *const args_noname[] = {sib, (char *)mapdir, rules_path,
                                 (char *)ledger_path, (char *)verbword,
                                 (char *)unit, (char *)x_s, (char *)y_s, NULL};
    char *out = NULL;
    int code = run_sibling(sib, name ? args : args_noname, &out);
    fputs(out, stdout);
    if (code != 0) {
        free(out);
        return code == 3 ? 3 : code;
    }
    if (strncmp(out, "OK", 2) != 0) {
        fprintf(stderr, "chim_play_op: cannot parse chim_summon_op output: %s", out);
        free(out);
        return 2;
    }
    char row[LINE_CAP];
    if (strcmp(verbword, "chest") == 0) {
        char prize[NAME_CAP], seat[NAME_CAP];
        if (!extract_token(out, "prize=", prize, sizeof prize) ||
            !extract_token(out, "seat=", seat, sizeof seat)) {
            fprintf(stderr, "chim_play_op: bad prize/seat in chim_summon_op output: %s", out);
            free(out);
            return 2;
        }
        free(out);
        snprintf(row, sizeof row, "CHEST | %s | %d,%d | prize | %s | seat | %s\n",
                 unit, x, y, prize, seat);
        append_line(ledger_path, row);
        printf("CHESTED | %s %d,%d | prize=%s\n", unit, x, y, prize);
        xp_award(argv0, appdir, ledger_path, unit, "chest");
    } else if (strcmp(verbword, "summon") == 0) {
        char sheet[NAME_CAP], seat[NAME_CAP];
        if (!extract_token(out, "sheet=", sheet, sizeof sheet) ||
            !extract_token(out, "seat=", seat, sizeof seat)) {
            fprintf(stderr, "chim_play_op: bad sheet/seat in chim_summon_op output: %s", out);
            free(out);
            return 2;
        }
        free(out);
        char rule_sheet[NAME_CAP], char_buf[32];
        if (!lookup_summon_rule(rules_path, name, rule_sheet, sizeof rule_sheet,
                                char_buf, sizeof char_buf) ||
            strcmp(rule_sheet, sheet) != 0) {
            fprintf(stderr, "chim_play_op: missing/malformed RULE | summon | %s row "
                            "(sheet mismatch) in %s\n", name, rules_path);
            return 2;
        }
        snprintf(row, sizeof row,
                 "SUMMON | %s | %s | as | %s | at | %d,%d | turn | %lld\n",
                 unit, name, name, x, y, count_turns(ledger_path));
        append_line(ledger_path, row);
        snprintf(row, sizeof row, "SPAWN | %s | %s | %s | %s | %d | %d\n",
                 name, seat, sheet, char_buf, x, y);
        append_line(ledger_path, row);
        printf("SUMMONED | %s at %d,%d\n", name, x, y);
        xp_award(argv0, appdir, ledger_path, unit, "summon");
    } else { /* lever */
        char fence[NAME_CAP], state[32];
        if (!extract_token(out, "fence=", fence, sizeof fence) ||
            !extract_token(out, "state=", state, sizeof state)) {
            fprintf(stderr, "chim_play_op: bad fence/state in chim_summon_op output: %s", out);
            free(out);
            return 2;
        }
        free(out);
        snprintf(row, sizeof row, "LEVER | %s | %d,%d | %s\n", unit, x, y, state);
        append_line(ledger_path, row);
        printf("LEVERED | %d,%d | fence=%s | state=%s\n", x, y, fence, state);
    }
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}

/* evo patch start -------------------------------------------------------------------
 * Roll-driven transforms (evolve / convert / summon-chance), SECRETS-BACKLOG-V2
 * item 7. The roll code is the shared definition above.
 */

/* Derive the roll inputs for a unit: current sheet (last EVOLVE new-sheet else
 * SPAWN), 0-based SPAWN order index, INIT seed and TURN count.
 * Returns 1 found, 0 no SPAWN row for the unit, -1 malformed row. */
static int derive_roll_inputs(const char *ledger_path, const char *unit,
                              char *sheet, size_t sheetcap, int *spawn_index,
                              unsigned long long *seed, long long *turns)
{
    char line[LINE_CAP];
    int spawn_seen = 0, index = -1, have_sheet = 0;
    long long nturn = 0;
    unsigned long long sd = 1;
    FILE *f = open_read(ledger_path);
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
        if (strcmp(fields[0], "INIT") == 0) {
            for (int fi = 1; fi + 1 < nf; fi++) {
                int sv;
                if (strcmp(fields[fi], "seed") == 0 &&
                    parse_int_strict(fields[fi + 1], &sv)) {
                    sd = (unsigned long long)(long long)sv;
                    break;
                }
            }
        } else if (strcmp(fields[0], "TURN") == 0) {
            nturn++;
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            if (nf < 4) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n", ledger_path, lineno);
                fclose(f);
                return -1;
            }
            if (strcmp(fields[1], unit) == 0) {
                if (index < 0)
                    index = spawn_seen;
                if (!have_sheet) {
                    snprintf(sheet, sheetcap, "%s", fields[3]);
                    have_sheet = 1;
                }
            }
            spawn_seen++;
        } else if (strcmp(fields[0], "EVOLVE") == 0 && nf >= 4 &&
                   strcmp(fields[1], unit) == 0) {
            snprintf(sheet, sheetcap, "%s", fields[3]);
            have_sheet = 1;
        }
    }
    fclose(f);
    if (index < 0 || !have_sheet)
        return 0;
    *spawn_index = index;
    *seed = sd;
    *turns = nturn;
    return 1;
}

/* evo patch: first RULE | loyalty_start | <sheet> | <n>, else the "all" row.
 * Returns 1 ok, 0 missing, -1 malformed. */
static int lookup_loyalty_start(const char *rules_path, const char *sheet,
                                long long *out)
{
    char line[LINE_CAP];
    int have_sheet = 0, have_all = 0;
    long long sheet_v = 0, all_v = 0;
    FILE *f = open_read(rules_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "RULE") != 0 ||
            strcmp(fields[1], "loyalty_start") != 0)
            continue;
        long long v;
        if (nf != 4 || !parse_ll(fields[3], &v)) {
            fprintf(stderr, "%s:%ld: bad loyalty_start RULE row\n",
                    rules_path, lineno);
            fclose(f);
            return -1;
        }
        if (!have_sheet && strcmp(fields[2], sheet) == 0) {
            sheet_v = v;
            have_sheet = 1;
        } else if (!have_all && strcmp(fields[2], "all") == 0) {
            all_v = v;
            have_all = 1;
        }
    }
    fclose(f);
    if (have_sheet) { *out = sheet_v; return 1; }
    if (have_all) { *out = all_v; return 1; }
    return 0;
}

/* evo patch: loyalty = loyalty_start(sheet, else all, else 0) + sum of
 * EFFECT | <unit> | loyalty | <hp> | <delta> ... rows (capture2 derivation).
 * Returns 1 ok, -1 malformed. */
static int derive_loyalty(const char *rules_path, const char *ledger_path,
                          const char *unit, const char *sheet, long long *out)
{
    long long loyalty = 0;
    int lr = lookup_loyalty_start(rules_path, sheet, &loyalty);
    if (lr < 0)
        return -1;
    if (lr == 0)
        loyalty = 0;
    char line[LINE_CAP];
    FILE *f = open_read(ledger_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 5 || strcmp(fields[0], "EFFECT") != 0 ||
            strcmp(fields[1], unit) != 0 || strcmp(fields[2], "loyalty") != 0)
            continue;
        int delta;
        if (!parse_int_strict(fields[4], &delta)) {
            fprintf(stderr, "%s:%ld: bad EFFECT loyalty row\n",
                    ledger_path, lineno);
            fclose(f);
            return -1;
        }
        loyalty += delta;
    }
    fclose(f);
    *out = loyalty;
    return 1;
}

/* evo patch: first RULE | convert row for <sheet>. 1 found, 0 none, -1
 * malformed (a matching row that is not
 * `RULE | convert | <from> | <to> | loyalty_below=<n> | chance=<permille>`). */
static int lookup_convert_rule(const char *rules_path, const char *sheet,
                               char *to, size_t tocap, long long *below,
                               int *chance)
{
    char line[LINE_CAP];
    FILE *f = open_read(rules_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 3 || strcmp(fields[0], "RULE") != 0 ||
            strcmp(fields[1], "convert") != 0 ||
            strcmp(fields[2], sheet) != 0)
            continue;
        long long b;
        int c;
        if (nf != 6 || !*fields[3] ||
            strncmp(fields[4], "loyalty_below=", 14) != 0 ||
            strncmp(fields[5], "chance=", 7) != 0 ||
            !parse_ll(fields[4] + 14, &b) || b < 0 ||
            !parse_int_strict(fields[5] + 7, &c) || c < 0 || c > 1000) {
            fprintf(stderr, "%s:%ld: bad convert RULE row\n",
                    rules_path, lineno);
            fclose(f);
            return -1;
        }
        snprintf(to, tocap, "%s", fields[3]);
        *below = b;
        *chance = c;
        fclose(f);
        return 1;
    }
    fclose(f);
    return 0;
}

/* evo patch: case-insensitive substring test (the "banker" token precedent). */
static int ci_contains(const char *hay, const char *needle)
{
    if (!needle || !*needle)
        return 0;
    for (const char *p = hay; *p; p++) {
        const char *a = p, *b = needle;
        while (*a && *b && tolower((unsigned char)*a) ==
                           tolower((unsigned char)*b)) {
            a++;
            b++;
        }
        if (!*b)
            return 1;
    }
    return 0;
}

/* evo patch: first summon_chance row whose actor token is a case-insensitive
 * substring of the unit's sheet or id and whose summon equals <name>
 * (case-insensitive). 1 found, 0 none, -1 malformed matching row. */
static int lookup_summon_chance(const char *rules_path, const char *sheet,
                                const char *unit, const char *name,
                                int *permille)
{
    char line[LINE_CAP];
    FILE *f = open_read(rules_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 3 || strcmp(fields[0], "RULE") != 0 ||
            strcmp(fields[1], "summon_chance") != 0)
            continue;
        if (!ci_contains(sheet, fields[2]) && !ci_contains(unit, fields[2]))
            continue;
        if (nf < 4 || strcasecmp(fields[3], name) != 0)
            continue;
        int p;
        if (nf != 5 || !parse_int_strict(fields[4], &p) || p < 0 || p > 1000) {
            fprintf(stderr, "%s:%ld: bad summon_chance RULE row\n",
                    rules_path, lineno);
            fclose(f);
            return -1;
        }
        *permille = p;
        fclose(f);
        return 1;
    }
    fclose(f);
    return 0;
}

/* evo patch: evolve <unit> via sibling chim_monster_op roll. */
static int verb_evolve(const char *argv0, const char *appdir,
                       const char *ledger_path, const char *unit)
{
    char rules_path[LINE_CAP], sib[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    sibling_path(sib, sizeof sib, argv0, "chim_monster_op.+x");
    char *const args[] = {sib, rules_path, (char *)ledger_path,
                          (char *)"roll", (char *)unit, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    if (!out)
        return code;
    if (code != 0) {
        fputs(out, stdout);
        free(out);
        return code == 3 ? 3 : code;
    }
    char buf[LINE_CAP];
    snprintf(buf, sizeof buf, "%s", out);
    free(out);
    char *bt = trim(buf);
    if (strncmp(bt, "NOEVOLVE", 8) == 0) {
        printf("%s\n", bt); /* relayed; nothing appended */
        return 0;
    }
    char *fields[MAX_FIELDS];
    int nf = split_fields(bt, fields, MAX_FIELDS);
    if (nf != 6 || strcmp(fields[0], "EVOLVE") != 0 ||
        strncmp(fields[4], "roll=", 5) != 0 ||
        strncmp(fields[5], "chance=", 7) != 0) {
        fprintf(stderr, "chim_play_op: cannot parse chim_monster_op roll output: %s\n", buf);
        return 2;
    }
    long long roll_n, chance;
    if (!parse_ll(fields[4] + 5, &roll_n) || !parse_ll(fields[5] + 7, &chance)) {
        fprintf(stderr, "chim_play_op: bad roll/chance in chim_monster_op output: %s\n", buf);
        return 2;
    }
    char row[LINE_CAP];
    snprintf(row, sizeof row,
             "EVOLVE | %s | %s | %s | roll | %lld | chance | %lld\n",
             unit, fields[2], fields[3], roll_n, chance);
    append_line(ledger_path, row);
    printf("EVOLVED | %s | %s -> %s | roll=%lld | chance=%lld\n",
           unit, fields[2], fields[3], roll_n, chance);
    return 0;
}

/* evo patch: convert <unit> (loyalty below n and roll < chance). */
static int verb_convert(const char *appdir, const char *ledger_path,
                        const char *unit)
{
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sheet[NAME_CAP];
    int spawn_index = 0;
    unsigned long long seed = 1;
    long long turns = 0;
    int dr = derive_roll_inputs(ledger_path, unit, sheet, sizeof sheet,
                                &spawn_index, &seed, &turns);
    if (dr < 0)
        return 2;
    int roll = dr == 1 ? roll_permille(seed, turns, spawn_index) : 0;
    if (dr == 0) {
        printf("NOEVOLVE | %s | roll=%d | chance=0 | reason=nounit\n",
               unit, roll);
        return 0;
    }
    char to[NAME_CAP];
    long long below = 0;
    int chance = 0;
    int lr = lookup_convert_rule(rules_path, sheet, to, sizeof to,
                                 &below, &chance);
    if (lr < 0)
        return 2;
    if (lr == 0) {
        printf("NOEVOLVE | %s | roll=%d | chance=0 | reason=norule\n",
               unit, roll);
        return 0;
    }
    long long loyalty;
    if (derive_loyalty(rules_path, ledger_path, unit, sheet, &loyalty) < 0)
        return 2;
    if (loyalty >= below) {
        printf("NOEVOLVE | %s | roll=%d | chance=%d | reason=loyalty\n",
               unit, roll, chance);
        return 0;
    }
    if (roll >= chance) {
        printf("NOEVOLVE | %s | roll=%d | chance=%d | reason=roll\n",
               unit, roll, chance);
        return 0;
    }
    char row[LINE_CAP];
    snprintf(row, sizeof row,
             "EVOLVE | %s | %s | %s | roll | %d | chance | %d\n",
             unit, sheet, to, roll, chance);
    append_line(ledger_path, row);
    printf("CONVERTED | %s | %s -> %s | roll=%d | chance=%d | loyalty=%lld\n",
           unit, sheet, to, roll, chance, loyalty);
    return 0;
}

/* evo patch: summon-chance <unit> <name> <x> <y> -- gate the summon path. */
static int verb_summon_chance(const char *argv0, const char *appdir,
                              const char *mapdir, const char *ledger_path,
                              const char *unit, const char *name,
                              const char *x_s, const char *y_s)
{
    int x, y;
    if (!parse_int_strict(x_s, &x) || !parse_int_strict(y_s, &y)) {
        fprintf(stderr, "chim_play_op: summon-chance target must be integers, got '%s' '%s'\n",
                x_s, y_s);
        return 2;
    }
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sheet[NAME_CAP];
    int spawn_index = 0;
    unsigned long long seed = 1;
    long long turns = 0;
    int dr = derive_roll_inputs(ledger_path, unit, sheet, sizeof sheet,
                                &spawn_index, &seed, &turns);
    if (dr < 0)
        return 2;
    int permille = 0;
    int lr = 0;
    if (dr == 1) {
        lr = lookup_summon_chance(rules_path, sheet, unit, name, &permille);
        if (lr < 0)
            return 2;
    }
    if (lr == 1) {
        int roll = roll_permille(seed, turns, spawn_index);
        if (roll >= permille) {
            printf("NOCHANCE | roll=%d | need=%d\n", roll, permille);
            return 0;
        }
    }
    /* delegate to the existing summon family path with the same args */
    return verb_summon_family(argv0, appdir, mapdir, ledger_path,
                              "summon", unit, name, x_s, y_s);
}
/* evo patch end --------------------------------------------------------------------- */

/* life patch start: eat/drink/sleep via chim_life_op, NO xp_award
 * (basic needs give no XP; harvest already awards XP). */
static int verb_life(const char *argv0, const char *appdir,
                     const char *ledger_path, const char *verbword,
                     const char *unit, const char *item)
{
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_life_op.+x");
    int is_eat = strcmp(verbword, "eat") == 0;
    char *const args_eat[] = {sib, rules_path, (char *)ledger_path,
                              (char *)verbword, (char *)unit,
                              (char *)item, NULL};
    char *const args_plain[] = {sib, rules_path, (char *)ledger_path,
                                (char *)verbword, (char *)unit, NULL};
    char *out = NULL;
    int code = run_sibling(sib, is_eat ? args_eat : args_plain, &out);
    fputs(out, stdout);
    if (code != 0) {
        free(out);
        return code == 3 ? 3 : code;
    }
    /* Parse "OK | <unit> eats|drinks|sleeps ... | heal=<n>" */
    char heal_s[64];
    long long heal;
    if (strncmp(out, "OK", 2) != 0 ||
        !extract_token(out, "heal=", heal_s, sizeof heal_s) ||
        !parse_ll(heal_s, &heal) || heal < 0) {
        fprintf(stderr, "chim_play_op: cannot parse chim_life_op output: %s", out);
        free(out);
        return 2; /* life patch: parse failure BEFORE appending */
    }
    free(out);
    char row[LINE_CAP];
    if (is_eat)
        snprintf(row, sizeof row, "EAT | %s | %s\n", unit, item);
    else if (strcmp(verbword, "drink") == 0)
        snprintf(row, sizeof row, "DRINK | %s\n", unit);
    else
        snprintf(row, sizeof row, "SLEEP | %s\n", unit);
    append_line(ledger_path, row);
    if (heal > 0) {
        snprintf(row, sizeof row, "EFFECT | %s | %s | %lld | 0 | none | 0\n",
                 unit, verbword, heal);
        append_line(ledger_path, row);
    }
    if (is_eat)
        printf("ATE | %s eats %s | heal=%lld\n", unit, item, heal);
    else if (strcmp(verbword, "drink") == 0)
        printf("DRANK | %s drinks | heal=%lld\n", unit, heal);
    else
        printf("SLEPT | %s sleeps | heal=%lld\n", unit, heal);
    /* life patch: no xp_award here by design (see header). */
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}

/* life patch: pass drain for the incoming seat. Runs sibling
 * chim_life_op drain <seat> AFTER the PASS/TURN rows stand (so the
 * counters include the new seat's TURN), appends one EFFECT needs
 * row per DRAIN line and prints NEEDDRAINED lines. Sibling failure
 * is stderr-only: the TURN row already stands and must not fail. */
static void life_drain_pass(const char *argv0, const char *appdir,
                            const char *ledger_path, const char *next_seat)
{
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_life_op.+x");
    char *const args[] = {sib, rules_path, (char *)ledger_path,
                          (char *)"drain", (char *)next_seat, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    if (code != 0 || !out) {
        fprintf(stderr, "chim_play_op: life drain skipped (exit %d)\n", code);
        free(out);
        return;
    }
    char *copy = xrealloc(NULL, strlen(out) + 1, "life drain");
    strcpy(copy, out);
    free(out);
    char *save = NULL;
    for (char *ln = strtok_r(copy, "\n", &save); ln;
         ln = strtok_r(NULL, "\n", &save)) {
        char *t = trim(ln);
        if (*t == '\0')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        long long delta;
        if (nf < 4 || strcmp(fields[0], "DRAIN") != 0 ||
            !parse_ll(fields[2], &delta) || delta >= 0) {
            fprintf(stderr, "chim_play_op: bad life drain line skipped: %s\n", t);
            continue;
        }
        char row[LINE_CAP];
        snprintf(row, sizeof row, "EFFECT | %s | needs | %lld | 0 | none | 0\n",
                 fields[1], delta);
        append_line(ledger_path, row);
        printf("NEEDDRAINED | %s | delta=%lld | reasons=%s\n",
               fields[1], delta, fields[3]);
    }
    free(copy);
}
/* life patch end */

/* pet patch start: care/watch -- attention and affection are ROWS, no
 * xp_award (companionship is not a level grind). */
static int pet_token_ok(const char *s)
{
    if (!s || !*s || strlen(s) >= NAME_CAP)
        return 0;
    for (const char *p = s; *p; p++)
        if (isspace((unsigned char)*p) || *p == '|')
            return 0;
    return 1;
}

/* care <unit> <kind>: runs sibling chim_pet_op care, then appends
 *   BOND | <unit> | +1 | care-<kind>
 * and prints "CARED | <unit> cared (<kind>) | bond_after=<n>". The cap
 * is enforced by derivation (chim_pet_op prints bond_after=cap at the
 * cap; the row is still appended). REFUSE appends nothing. */
static int verb_care(const char *argv0, const char *appdir,
                     const char *ledger_path, const char *unit,
                     const char *kind)
{
    if (!pet_token_ok(unit) || !pet_token_ok(kind)) {
        fprintf(stderr, "chim_play_op: malformed care token\n");
        return 2;
    }
    char rules_path[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_pet_op.+x");
    char *const args[] = {sib, rules_path, (char *)ledger_path,
                          (char *)"care", (char *)unit, (char *)kind, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    if (code != 0) {
        free(out);
        return code == 3 ? 3 : code;
    }
    char bond_s[64];
    long long bond_after;
    if (strncmp(out, "OK", 2) != 0 ||
        !extract_token(out, "bond_after=", bond_s, sizeof bond_s) ||
        !parse_ll(bond_s, &bond_after) || bond_after < 0) {
        fprintf(stderr, "chim_play_op: cannot parse chim_pet_op output: %s",
                out);
        free(out);
        return 2; /* parse failure BEFORE appending */
    }
    free(out);
    char row[LINE_CAP];
    snprintf(row, sizeof row, "BOND | %s | +1 | care-%s\n", unit, kind);
    append_line(ledger_path, row);
    printf("CARED | %s cared (%s) | bond_after=%lld\n",
           unit, kind, bond_after);
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}

/* watch <unit> <viewer>: attention is a row, no state:
 *   WATCH | <unit> | <viewer> | <turncounter>
 * prints "WATCHED | <unit> | <viewer> | <turncounter>". Only token
 * validation (nonempty, no '|'), else usage exit 2. */
static int verb_watch(const char *argv0, const char *appdir,
                      const char *ledger_path, const char *unit,
                      const char *viewer)
{
    if (!pet_token_ok(unit) || !pet_token_ok(viewer)) {
        fprintf(stderr, "chim_play_op: malformed watch token\n");
        return 2;
    }
    long long turn = count_turns(ledger_path);
    char row[LINE_CAP];
    snprintf(row, sizeof row, "WATCH | %s | %s | %lld\n", unit, viewer, turn);
    append_line(ledger_path, row);
    printf("WATCHED | %s | %s | %lld\n", unit, viewer, turn);
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}
/* pet patch end */

/* ---------------- chatback patch: talk ---------------- */

/* Validate a token for a CHAT row (no '|', newline or CR). */
static int chat_token_ok(const char *s, int allow_space)
{
    if (!s || !*s)
        return 0;
    for (const char *p = s; *p; p++) {
        if (*p == '|' || *p == '\n' || *p == '\r')
            return 0;
        if (!allow_space && isspace((unsigned char)*p))
            return 0;
    }
    return 1;
}

/*
 * talk <unit> <text...>: append the from=user CHAT row, run the sibling
 * chim_chat_op.+x reply <unit>, and append the to=user row when it
 * answers. The chat context comes from CHIM_CHAT_TICK (chat|pref|audio|
 * editorstate), the same env chat_tick reads. See the header.
 */
static int verb_talk(const char *argv0, const char *appdir,
                     const char *ledger_path, const char *unit,
                     int nwords, char **words)
{
    if (!chat_token_ok(unit, 0)) {
        fprintf(stderr, "chim_play_op: bad talk unit '%s'\n", unit);
        return 2;
    }
    char text[LINE_CAP];
    size_t used = 0;
    for (int i = 0; i < nwords; i++) {
        if (!chat_token_ok(words[i], 1)) {
            fprintf(stderr, "chim_play_op: bad talk word '%s'\n", words[i]);
            return 2;
        }
        int n = snprintf(text + used, sizeof text - used, "%s%s",
                         i ? " " : "", words[i]);
        if (n < 0 || (size_t)n >= sizeof text - used) {
            fprintf(stderr, "chim_play_op: talk text too long\n");
            return 2;
        }
        used += (size_t)n;
    }
    if (used == 0) {
        fprintf(stderr, "chim_play_op: talk needs text\n");
        return 2;
    }

    char rules_path[LINE_CAP], voices_path[LINE_CAP], sib[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    join_path(voices_path, sizeof voices_path, appdir, "voices.pdl");
    sibling_path(sib, sizeof sib, argv0, "chim_chat_op.+x");

    /* parse CHIM_CHAT_TICK exactly like chat_tick */
    char *fields[4]; int nf = 0;
    const char *env = getenv("CHIM_CHAT_TICK");
    char spec[LINE_CAP];
    if (env && *env && snprintf(spec, sizeof spec, "%s", env) < (int)sizeof spec) {
        char *save = NULL;
        for (char *tok = strtok_r(spec, "|", &save); tok && nf < 4;
             tok = strtok_r(NULL, "|", &save))
            fields[nf++] = tok;
    }
    int can_reply = (nf == 4);

    int ux, uy;
    int found = derive_pos(ledger_path, unit, &ux, &uy);
    if (found < 0)
        return 2;
    if (found == 0) {
        /* The reply sibling is the NOUNIT authority: relay its refusal
         * and write nothing. Without a chat context, refuse directly. */
        if (!can_reply) {
            printf("REFUSE | NOUNIT\n");
            return 3;
        }
        char *const args[] = {sib, rules_path, (char *)ledger_path, fields[0],
                              fields[1], fields[2], voices_path, fields[3],
                              (char *)"reply", (char *)unit, NULL};
        char *out = NULL;
        int code = run_sibling(sib, args, &out);
        if (out) { fputs(out, stdout); free(out); }
        return code ? code : 3;
    }

    char row[LINE_CAP];
    int rn = snprintf(row, sizeof row, "CHAT | %s | from=user | %s\n", unit, text);
    if (rn < 0 || (size_t)rn >= sizeof row) {
        fprintf(stderr, "chim_play_op: talk row too long\n");
        return 2;
    }
    append_line(ledger_path, row);

    if (!can_reply) {
        fprintf(stderr, "chim_play_op: CHIM_CHAT_TICK not set, reply skipped\n");
        printf("TALKED | %s | %s\n", unit, text);
        return 0;
    }

    char *const args[] = {sib, rules_path, (char *)ledger_path, fields[0],
                          fields[1], fields[2], voices_path, fields[3],
                          (char *)"reply", (char *)unit, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    if (out) { fputs(out, stdout); }
    if (code != 0) {
        free(out);
        return code;
    }
    if (out && strncmp(out, "CHATBACK | ", 11) == 0) {
        const char *bar = strchr(out + 11, '|');
        if (bar) {
            const char *reply = bar + 1;
            while (*reply == ' ') reply++;
            char rtext[LINE_CAP];
            snprintf(rtext, sizeof rtext, "%s", reply);
            char *nl = strchr(rtext, '\n');
            if (nl) *nl = '\0';
            int n2 = snprintf(row, sizeof row,
                              "CHAT | %s | to=user | %s\n", unit, rtext);
            if (n2 < 0 || (size_t)n2 >= sizeof row) {
                fprintf(stderr, "chim_play_op: talk reply row too long\n");
                free(out);
                return 2;
            }
            append_line(ledger_path, row);
        }
    }
    free(out);
    printf("TALKED | %s | %s\n", unit, text);
    return 0;
}
/* chatback patch end */

/* ---------------- pass / resign ---------------- */

static int ledger_has(const char *ledger_path, const char *f0, const char *f1,
                      char *turn_seat, size_t cap);
static int verb_pass(const char *argv0, const char *appdir,
                     const char *ledger_path)
{
    char line[LINE_CAP];
    char seats[256][NAME_CAP];
    size_t nseats = 0;
    char cur_seat[NAME_CAP] = "";
    long long turn_n = 0;
    int have_turn = 0;
    FILE *f = open_read(ledger_path);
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
            if (nf < 2) {
                fprintf(stderr, "%s:%ld: bad SEAT row\n", ledger_path, lineno);
                fclose(f);
                return 2;
            }
            size_t i;
            for (i = 0; i < nseats; i++)
                if (strcmp(seats[i], fields[1]) == 0)
                    break;
            if (i == nseats && nseats < 256) {
                snprintf(seats[nseats], NAME_CAP, "%s", fields[1]);
                nseats++;
            }
        } else if (strcmp(fields[0], "TURN") == 0) {
            long long n;
            if (nf < 3 || !parse_ll(fields[1], &n)) {
                fprintf(stderr, "%s:%ld: bad TURN row\n", ledger_path, lineno);
                fclose(f);
                return 2;
            }
            turn_n = n;
            snprintf(cur_seat, sizeof cur_seat, "%s", fields[2]);
            have_turn = 1;
        }
    }
    fclose(f);
    if (!have_turn) {
        fprintf(stderr, "chim_play_op: %s: no TURN row\n", ledger_path);
        return 2;
    }
    if (nseats == 0) {
        fprintf(stderr, "chim_play_op: %s: no SEAT rows\n", ledger_path);
        return 2;
    }
    size_t idx = 0;
    int found = 0;
    for (size_t i = 0; i < nseats; i++)
        if (strcmp(seats[i], cur_seat) == 0) {
            idx = i;
            found = 1;
            break;
        }
    if (!found) {
        fprintf(stderr, "chim_play_op: %s: current seat %s not in SEAT rows\n",
                ledger_path, cur_seat);
        return 2;
    }
    const char *next = seats[(idx + 1) % nseats];
    for (size_t k = 1; k <= nseats; k++) { /* match patch: a seat that is OUT gets no turn */
        next = seats[(idx + k) % nseats];
        if (!ledger_has(ledger_path, "OUT", next, NULL, 0))
            break;
    }
    long long t = now_ms();
    char row[LINE_CAP];
    snprintf(row, sizeof row, "PASS | %s | t_ms | %lld\n", cur_seat, t);
    append_line(ledger_path, row);
    snprintf(row, sizeof row, "TURN | %lld | %s | %lld\n", turn_n + 1, next, t);
    append_line(ledger_path, row);
    printf("TURN | %lld | %s\n", turn_n + 1, next);
    /* life patch start: drain the incoming seat before chat. */
    life_drain_pass(argv0, appdir, ledger_path, next);
    /* life patch end */
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}

static int verb_resign(const char *ledger_path, const char *seat)
{
    char row[LINE_CAP];
    snprintf(row, sizeof row, "OUT | %s | resigned\n", seat);
    append_line(ledger_path, row);
    printf("OUT | %s resigned\n", seat);
    return 0;
}

/* ---------------- clock / win relay ---------------- */

static int verb_relay(const char *argv0, const char *ledger_path,
                      const char *sibname)
{
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, sibname);
    char *const args[] = {sib, (char *)ledger_path, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    free(out);
    return code;
}

/* ---------------- result patch ---------------- */

/* Copy the first line of s into buf, trimmed of trailing blanks/CR. */
static void first_line(const char *s, char *buf, size_t cap)
{
    size_t i = 0;
    if (!s)
        s = "";
    while (s[i] && s[i] != '\n' && i + 1 < cap) {
        buf[i] = s[i];
        i++;
    }
    buf[i] = '\0';
    while (i > 0 && isspace((unsigned char)buf[i - 1]))
        buf[--i] = '\0';
}

/* result: derive the winner with chim_win_op and, when the game is over
 * and no RESULT row exists yet, append the one canonical RESULT row (see
 * header). The win sibling is the only judge; this verb never re-derives. */
static int verb_result(const char *argv0, const char *ledger_path)
{
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_win_op.+x");
    char *const args[] = {sib, (char *)ledger_path, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    char first[LINE_CAP];
    first_line(out, first, sizeof first);

    if (strncmp(first, "RESULT-OK |", 11) == 0) {
        printf("%s\n", first);
        free(out);
        return 0;
    }
    if (strncmp(first, "WINNER |", 8) == 0) {
        /* fields: WINNER | <P<n>|draw> | captures | <text> */
        char copy[LINE_CAP];
        snprintf(copy, sizeof copy, "%s", first);
        char *fields[MAX_FIELDS];
        int nf = split_fields(copy, fields, MAX_FIELDS);
        const char *cap = strstr(first, "captures | ");
        if (nf < 4 || strcmp(fields[0], "WINNER") != 0 ||
            !*fields[1] || strcmp(fields[2], "captures") != 0 || !cap) {
            fprintf(stderr, "chim_play_op: cannot parse chim_win_op output: %s\n",
                    first);
            free(out);
            return 2;
        }
        cap += strlen("captures | ");
        long long turns = count_turns(ledger_path);
        char row[LINE_CAP];
        int rn = snprintf(row, sizeof row,
                 "RESULT | winner | %s | turns | %lld | captures | %s\n",
                 fields[1], turns, cap);
        if (rn < 0 || (size_t)rn >= sizeof row) {
            free(out);
            die2(ledger_path, "RESULT row too long");
        }
        append_line(ledger_path, row);
        printf("RESULTED | %s | turns=%lld\n", fields[1], turns);
        free(out);
        return 0;
    }
    if (strncmp(first, "ONGOING |", 9) == 0) {
        printf("%s\n", first);
        free(out);
        return 3;
    }
    if (code != 0) {
        if (*first)
            printf("%s\n", first); /* relay REFUSE | ... and propagate */
        free(out);
        return code;
    }
    fprintf(stderr, "chim_play_op: unexpected chim_win_op output: %s\n", first);
    free(out);
    return 2;
}
/* result patch end */

/* ---------------- match patch: gate, result, flag, farm, trade ----------------
 * Every action verb first passes gate(): a match with a RESULT row takes no more
 * actions (REFUSE | GAMEOVER), and the flag-fall rule (chim_flag_op) is applied:
 * a flagged seat gets "OUT | P<n> | eliminated | flag_fall" and, if it was the
 * one to play, "REFUSE | FLAGFALL". After an action that succeeds, settle()
 * records the RESULT row the moment chim_win_op names a winner.
 *   flag                          apply the flag rule now (no other action)
 *   plant <unit> <x> <y> <crop>   chim_yield_op -> FARM row
 *   harvest <unit> <x> <y>        chim_yield_op -> HARVEST row (eat <item> then cures hunger)
 *   offer <id> <seat> <give> <want> | accept <id> <seat> | execute <id>
 *                                 chim_trade_op, which appends its own rows
 */
static int ledger_has(const char *ledger_path, const char *f0, const char *f1,
                      char *turn_seat, size_t cap)
{
    FILE *f = fopen(ledger_path, "r");
    if (!f)
        return 0;
    char line[LINE_CAP];
    int hit = 0;
    while (fgets(line, sizeof line, f)) {
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf >= 1 && strcmp(fields[0], f0) == 0 &&
            (!f1 || (nf >= 2 && strcmp(fields[1], f1) == 0)))
            hit = 1;
        if (turn_seat && nf >= 3 && strcmp(fields[0], "TURN") == 0)
            snprintf(turn_seat, cap, "%s", fields[2]);
    }
    fclose(f);
    return hit;
}

static int have_sibling(const char *argv0, const char *name)
{
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, name);
    return access(sib, X_OK) == 0;
}

/* Record the RESULT row once chim_win_op names a winner. */
static void settle(const char *argv0, const char *ledger_path)
{
    if (!have_sibling(argv0, "chim_win_op.+x") ||
        ledger_has(ledger_path, "RESULT", NULL, NULL, 0))
        return;
    char sib[LINE_CAP];
    sibling_path(sib, sizeof sib, argv0, "chim_win_op.+x");
    char *const args[] = {sib, (char *)ledger_path, NULL};
    char *out = NULL;
    (void)run_sibling(sib, args, &out);
    int won = out && strncmp(out, "WINNER |", 8) == 0;
    free(out);
    if (won)
        (void)verb_result(argv0, ledger_path);
}

/* 0 = the action may go on; otherwise the exit code (refusal already printed). */
static int gate(const char *argv0, const char *appdir, const char *ledger_path)
{
    if (ledger_has(ledger_path, "RESULT", NULL, NULL, 0))
        return refuse("GAMEOVER");
    if (!have_sibling(argv0, "chim_flag_op.+x") ||
        !have_sibling(argv0, "chim_clock_op.+x"))
        return 0;
    char rules_path[LINE_CAP], sib[LINE_CAP], now[32], seat[NAME_CAP] = "";
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    sibling_path(sib, sizeof sib, argv0, "chim_flag_op.+x");
    snprintf(now, sizeof now, "%lld", now_ms());
    if (access(ledger_path, F_OK) != 0 || access(rules_path, F_OK) != 0)
        return 0;
    char *const args[] = {sib, rules_path, (char *)ledger_path, now, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    if (code != 0) {
        free(out);
        return code;
    }
    (void)ledger_has(ledger_path, "TURN", NULL, seat, sizeof seat);
    int mine = 0, any = 0;
    char *save = NULL;
    for (char *l = strtok_r(out, "\n", &save); l; l = strtok_r(NULL, "\n", &save)) {
        if (strncmp(l, "FLAGFALL | ", 11) != 0)
            continue;
        char row[LINE_CAP];
        snprintf(row, sizeof row, "OUT | %s | eliminated | flag_fall\n", l + 11);
        append_line(ledger_path, row);
        printf("%s\n", l);
        any = 1;
        if (strcmp(l + 11, seat) == 0)
            mine = 1;
    }
    free(out);
    if (!any)
        return 0;
    settle(argv0, ledger_path);
    int over = ledger_has(ledger_path, "RESULT", NULL, NULL, 0);
    if (mine) {
        if (!over)
            (void)verb_pass(argv0, appdir, ledger_path);
        return refuse("FLAGFALL");
    }
    return over ? refuse("GAMEOVER") : 0;
}

static int verb_farm(const char *argv0, const char *appdir, const char *ledger_path,
                     const char *verbword, const char *unit, const char *x,
                     const char *y, const char *crop)
{
    char rules_path[LINE_CAP], sib[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    sibling_path(sib, sizeof sib, argv0, "chim_yield_op.+x");
    char *const args[] = {sib, rules_path, (char *)ledger_path, (char *)verbword,
                          (char *)unit, (char *)x, (char *)y, (char *)crop, NULL};
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    if (code != 0) {
        free(out);
        return code == 3 ? 3 : code;
    }
    char row[LINE_CAP], tok[64];
    if (crop) {
        if (!extract_token(out, "plant_turn=", tok, sizeof tok)) {
            fprintf(stderr, "chim_play_op: cannot parse chim_yield_op output: %s", out);
            free(out);
            return 2;
        }
        snprintf(row, sizeof row, "FARM | %s | %s,%s | %s | plant_turn | %s\n",
                 unit, x, y, crop, tok);
        append_line(ledger_path, row);
        printf("PLANTED | %s plants %s at %s,%s\n", unit, crop, x, y);
    } else {
        /* "OK | <unit> harvests <item>x<qty> at <x>,<y>" */
        char *h = strstr(out, " harvests ");
        char *at = h ? strstr(h + 10, " at ") : NULL;
        if (!at) {
            fprintf(stderr, "chim_play_op: cannot parse chim_yield_op output: %s", out);
            free(out);
            return 2;
        }
        *at = '\0';
        char *qty = strrchr(h + 10, 'x');
        if (!qty) {
            free(out);
            return 2;
        }
        *qty++ = '\0';
        snprintf(row, sizeof row, "HARVEST | %s | %s,%s | %s | %s\n",
                 unit, x, y, h + 10, qty);
        append_line(ledger_path, row);
        printf("HARVESTED | %s %sx%s\n", unit, h + 10, qty);
    }
    free(out);
    chat_tick(argv0, appdir, ledger_path);
    return 0;
}

static int verb_trade(const char *argv0, const char *appdir, const char *ledger_path,
                      int argc, char **argv)
{
    char rules_path[LINE_CAP], sib[LINE_CAP];
    join_path(rules_path, sizeof rules_path, appdir, "rules.pdl");
    sibling_path(sib, sizeof sib, argv0, "chim_trade_op.+x");
    char *args[12];
    int n = 0;
    args[n++] = sib;
    args[n++] = rules_path;
    args[n++] = (char *)ledger_path;
    for (int i = 4; i < argc && n < 11; i++)
        args[n++] = argv[i];
    args[n] = NULL;
    char *out = NULL;
    int code = run_sibling(sib, args, &out);
    fputs(out, stdout);
    free(out);
    if (code == 0)
        chat_tick(argv0, appdir, ledger_path);
    return code;
}

/* ---------------- main ---------------- */

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_play_op <appdir> <mapdir> <ledger.pdl> <verb> [args]\n"
            "  verbs: start <mode-id> | move <unit> <tx> <ty> |\n"
            "         capture <attacker> <target> | pass | resign <seat> |\n"
            "         clock | win | result |\n"
            /* summon/auto patch */
            "         skill <unit> <skill> <tx> <ty> |\n"
            "         chest <unit> <x> <y> | summon <unit> <name> <x> <y> |\n"
            "         lever <unit> <x> <y> |\n"
            /* act patch */
            "         defend <unit> | diplo <unit> <tx> <ty> <enemy|friend> |\n"
            /* act patch end */
            /* evo patch */
            "         evolve <unit> | convert <unit> |\n"
            "         summon-chance <unit> <name> <x> <y> |\n"
            /* evo patch end */
            /* life patch */
            "         eat <unit> <item> | drink <unit> | sleep <unit>\n"
            /* life patch end */
            /* chatback patch */
            "         talk <unit> <text...>\n"
            /* chatback patch end */
            /* pet patch */
            "         care <unit> <kind> | watch <unit> <viewer>\n");
            /* pet patch end */
}

static int dispatch(int argc, char **argv)
{
    if (argc < 5) {
        usage();
        return 2;
    }
    const char *appdir = argv[1];
    const char *mapdir = argv[2];
    const char *ledger_path = argv[3];
    const char *verb = argv[4];

    if (strcmp(verb, "start") == 0) {
        if (argc != 6) { usage(); return 2; }
        return verb_start(argv[0], appdir, mapdir, ledger_path, argv[5]);
    }
    if (strcmp(verb, "move") == 0) {
        if (argc != 8) { usage(); return 2; }
        return verb_move(argv[0], appdir, mapdir, ledger_path,
                         argv[5], argv[6], argv[7]);
    }
    if (strcmp(verb, "capture") == 0) {
        if (argc != 7) { usage(); return 2; }
        return verb_capture(argv[0], appdir, ledger_path, argv[5], argv[6]);
    }
    /* summon/auto patch */
    if (strcmp(verb, "skill") == 0) {
        if (argc != 9) { usage(); return 2; }
        return verb_skill(argv[0], appdir, ledger_path,
                          argv[5], argv[6], argv[7], argv[8]);
    }
    /* act patch start */
    if (strcmp(verb, "defend") == 0) {
        if (argc != 6) { usage(); return 2; }
        return verb_defend(argv[0], appdir, ledger_path, argv[5]);
    }
    if (strcmp(verb, "diplo") == 0) {
        if (argc != 9) { usage(); return 2; }
        return verb_diplo(argv[0], appdir, ledger_path,
                          argv[5], argv[6], argv[7], argv[8]);
    }
    /* act patch end */
    /* evo patch start */
    if (strcmp(verb, "evolve") == 0) {
        if (argc != 6) { usage(); return 2; }
        return verb_evolve(argv[0], appdir, ledger_path, argv[5]);
    }
    if (strcmp(verb, "convert") == 0) {
        if (argc != 6) { usage(); return 2; }
        return verb_convert(appdir, ledger_path, argv[5]);
    }
    if (strcmp(verb, "summon-chance") == 0) {
        if (argc != 9) { usage(); return 2; }
        return verb_summon_chance(argv[0], appdir, mapdir, ledger_path,
                                  argv[5], argv[6], argv[7], argv[8]);
    }
    /* evo patch end */
    if (strcmp(verb, "chest") == 0) {
        if (argc != 8) { usage(); return 2; }
        return verb_summon_family(argv[0], appdir, mapdir, ledger_path,
                                  verb, argv[5], NULL, argv[6], argv[7]);
    }
    if (strcmp(verb, "summon") == 0) {
        if (argc != 9) { usage(); return 2; }
        return verb_summon_family(argv[0], appdir, mapdir, ledger_path,
                                  verb, argv[5], argv[6], argv[7], argv[8]);
    }
    if (strcmp(verb, "lever") == 0) {
        if (argc != 8) { usage(); return 2; }
        return verb_summon_family(argv[0], appdir, mapdir, ledger_path,
                                  verb, argv[5], NULL, argv[6], argv[7]);
    }
    /* life patch start */
    if (strcmp(verb, "eat") == 0) {
        if (argc != 7) { usage(); return 2; }
        return verb_life(argv[0], appdir, ledger_path, verb, argv[5], argv[6]);
    }
    if (strcmp(verb, "drink") == 0 || strcmp(verb, "sleep") == 0) {
        if (argc != 6) { usage(); return 2; }
        return verb_life(argv[0], appdir, ledger_path, verb, argv[5], NULL);
    }
    /* life patch end */
    /* pet patch start */
    if (strcmp(verb, "care") == 0) {
        if (argc != 7) { usage(); return 2; }
        return verb_care(argv[0], appdir, ledger_path, argv[5], argv[6]);
    }
    if (strcmp(verb, "watch") == 0) {
        if (argc != 7) { usage(); return 2; }
        return verb_watch(argv[0], appdir, ledger_path, argv[5], argv[6]);
    }
    /* pet patch end */
    /* chatback patch start */
    if (strcmp(verb, "talk") == 0) {
        if (argc < 7) { usage(); return 2; }
        return verb_talk(argv[0], appdir, ledger_path, argv[5],
                         argc - 6, &argv[6]);
    }
    /* chatback patch end */
    if (strcmp(verb, "pass") == 0) {
        if (argc != 5) { usage(); return 2; }
        return verb_pass(argv[0], appdir, ledger_path);
    }
    if (strcmp(verb, "resign") == 0) {
        if (argc != 6) { usage(); return 2; }
        return verb_resign(ledger_path, argv[5]);
    }
    if (strcmp(verb, "plant") == 0) {
        if (argc != 9) { usage(); return 2; }
        return verb_farm(argv[0], appdir, ledger_path, verb, argv[5], argv[6], argv[7], argv[8]);
    }
    if (strcmp(verb, "harvest") == 0) {
        if (argc != 8) { usage(); return 2; }
        return verb_farm(argv[0], appdir, ledger_path, verb, argv[5], argv[6], argv[7], NULL);
    }
    if ((strcmp(verb, "offer") == 0 && argc == 9) ||
        (strcmp(verb, "accept") == 0 && argc == 7) ||
        (strcmp(verb, "execute") == 0 && argc == 6))
        return verb_trade(argv[0], appdir, ledger_path, argc, argv);
    if (strcmp(verb, "clock") == 0) {
        if (argc != 5) { usage(); return 2; }
        return verb_relay(argv[0], ledger_path, "chim_clock_op.+x");
    }
    if (strcmp(verb, "win") == 0) {
        if (argc != 5) { usage(); return 2; }
        return verb_relay(argv[0], ledger_path, "chim_win_op.+x");
    }
    /* result patch */
    if (strcmp(verb, "result") == 0) {
        if (argc != 5) { usage(); return 2; }
        return verb_result(argv[0], ledger_path);
    }
    fprintf(stderr, "chim_play_op: unknown verb '%s'\n", verb);
    usage();
    return 2;
}

int main(int argc, char **argv)
{
    static const char *const acts[] = {
        "move", "capture", "skill", "defend", "diplo", "evolve", "convert",
        "summon-chance", "chest", "summon", "lever", "eat", "drink", "sleep",
        "care", "pass", "plant", "harvest", "offer", "accept", "execute",
        "resign", "flag"};
    int action = 0;
    for (size_t i = 0; argc >= 5 && i < sizeof acts / sizeof *acts; i++)
        if (strcmp(argv[4], acts[i]) == 0)
            action = 1;
    if (!action)
        return dispatch(argc, argv);
    int rc = gate(argv[0], argv[1], argv[3]);
    if (rc != 0)
        return rc;
    if (strcmp(argv[4], "flag") == 0) {
        printf("FLAG | ok\n");
        return 0;
    }
    rc = dispatch(argc, argv);
    if (rc == 0)
        settle(argv[0], argv[3]);
    return rc;
}
