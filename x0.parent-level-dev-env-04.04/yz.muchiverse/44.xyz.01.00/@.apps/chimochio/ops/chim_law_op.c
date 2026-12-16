/*
 * chim_law_op -- Chimochio lawyer seize: crime derivation, escalation,
 * self-defence exclusion (SECRETS-BACKLOG-V2 item 3, section 7 crime:
 * crime per piece uncapped, lawyers seize all, repeat offences
 * escalate, self-defence adds none; design extract EV58/EV26 crime
 * paragraph as derived by chim_soul_op.c).
 *
 * Usage: chim_law_op <rules.pdl> <ledger.pdl> <verb> [args]
 *   seize   <lawyer> <unit>
 *   crime   <unit>
 *   record  <unit> <points> <source>
 *
 * VALIDATE / DERIVE ONLY: this op appends NOTHING to any file and
 * writes no state file. On an OK the CALLER appends the rows named
 * below through its event page / driver:
 *   seize OK -> caller appends BOTH rows, in this order:
 *     SEIZE  | <lawyer> | <unit> | <pts> | <turncounter>
 *     INCOME | <lawyerSeat> | <turncounter> | base | <pts> | territory | 0 | total | <pts>
 *     where <lawyerSeat> is the lawyer unit's SPAWN seat and
 *     <turncounter> is the counter printed as turn= on the OK line.
 *     INCOME form is EXACTLY chim_trade_op.c's (field 3 literal
 *     "base", field 5 "territory", field 7 "total": chim_trade_op
 *     rejects any other field-3 label as a bad INCOME row, so a
 *     "seize" label there would NOT credit anyone; the SEIZE row
 *     above carries the seize provenance instead). Derived seat pts
 *     in trade_op = sum of INCOME totals, so the second row credits
 *     <pts> to the lawyer's seat.
 *   record OK -> caller appends: CRIME | <unit> | <points> | <source>
 *   Seizing does NOT reduce crime points in v1: no CRIME row is
 *   appended by a seize, the unit's points stay, and repeat seizes
 *   grow only through escalation (SEIZE count). (A hand-written
 *   CRIME row with source "seize", if one exists, is NOT special:
 *   it counts normally -- see CRIME DERIVATION.)
 *
 * DEFINITIONS (v1 choices, documented; OWNER TO-TEST where noted):
 *   lawyer-actor: the ACTOR unit itself must be the lawyer (EV:
 *     lawyers seize). The actor's own id must CONTAIN the RULE
 *     lawyer_token as a case-insensitive substring (default
 *     "lawyer"). This is deliberately NOT chim_bank_op's presence
 *     rule (any living banker-token unit anywhere): a lawyer-token
 *     bystander does not empower a non-lawyer actor here. A dead
 *     lawyer actor still matches the token, then fails DEAD (see
 *     CHECK ORDER). Self-seize (lawyer == target) has no refusal
 *     code in v1 and is allowed when every check passes.
 *   crime derivation: per unit, raw = sum of ALL CRIME points;
 *     effective = raw sum EXCEPT rows whose source is "selfdefence"
 *     (case-insensitive equality) count 0. Such rows are still fully
 *     parsed/validated (nf==4, points int >= 0, nonempty source).
 *     Rows with source "seize" count normally (seize produces
 *     SEIZE rows, never CRIME rows; see header).
 *   seize base (OWNER decision needed; v1 documented choice):
 *     the base is the target's ESCALATED effective crime points.
 *       n        = (prior SEIZE rows naming unit as target, any
 *                   lawyer) + 1
 *       escalated = floor(effective * (100 + (n-1)*crime_escalate_pct) / 100)
 *       seize_pts = floor(escalated * crime_seize / 100)
 *     Backlog fixture: crime sum 100, crime_seize 50 => 50 credited.
 *     All operands are >= 0 by validation, so C truncation is floor.
 *     Amounts are expected to stay well inside 64-bit range.
 *   dead target: allowed -- a lawyer may seize from a dead unit's
 *     estate (documented v1 choice). Dead LAWYER actor: refused.
 *   record on a dead unit: allowed (NOUNIT only); kills/sword can
 *     record crime uniformly before/after death. Derivation only.
 *
 * RULE ROWS (rules.pdl; first matching row wins for the value, but
 * EVERY matching row is validated -- malformed is exit 2; other
 * RULE kinds ignored):
 *   RULE | lawyer_token       | <tok>   (default "lawyer"; nonempty)
 *   RULE | crime_seize        | <pct>   (existing live row = 50;
 *                                        0..100; default 0 if absent
 *                                        -- a seize then credits 0)
 *   RULE | crime_escalate_pct | <n>     (TO-TEST; n >= 0; default 0
 *                                        if absent = no escalation)
 *
 * LEDGER ROWS READ (pipe-separated, fields trimmed; other kinds
 * ignored):
 *   SPAWN   | <unit> | <seat> | <sheet> | <char> | <x> | <y>
 *   TURN    | <n> | <seat> [| <t_ms>]     (see TURN COUNTER)
 *   CAPTURE | <unit> | takes | <target> | <x>,<y>   (target DEAD)
 *   CRIME   | <unit> | <points>=0.. | <source>     (see derivation)
 *   SEIZE   | <lawyer> | <unit> | <pts>=0.. | <turn>=0..
 *           (target = field 3; bare counter int, NOT turn=<n> --
 *           deviation from the backlog doc's "turn=<n>" spelling,
 *           chosen to match the LOAN row's bare turn field in
 *           chim_bank_op.c; the turn= form is malformed here)
 *   Malformed SPAWN/TURN/CAPTURE/REVIVE/CRIME/SEIZE rows: stderr, exit 2.
 *   REVIVE | <target> | by | <unit> clears the target's dead flag in
 *   file order (a CAPTURE after it makes the unit dead again); all other
 *   rows carry no state here (see the phase-2 note in chim_soul_op.c).
 *
 * TURN COUNTER (chim_bank_op.c precedent): current turn counter =
 * number of TURN rows replayed so far (first TURN row => 1),
 * regardless of the TURN row's own number field (parsed strictly,
 * then ignored). Current seat = last TURN row's seat. The <turn>
 * printed on OK lines is this counter; the caller writes it into
 * the SEIZE/INCOME rows, so escalation timing and crediting agree.
 *
 * CHECK ORDER (first failure wins; refusals print "REFUSE | <CODE>"
 * to stdout, exit 3, nothing appended):
 *   All verbs: NOUNIT (no SPAWN row for <unit>) where applicable.
 *   record <unit> <points> <source>: points must parse as int >= 0
 *     and source be one nonempty token with no '|' and no blank,
 *     else usage exit 2 (checked BEFORE any file is read).
 *     Then: NOUNIT only (dead allowed, any seat, no NOTURN).
 *   crime <unit>: NOUNIT only (dead allowed, any seat).
 *   seize <lawyer> <unit>:
 *     NOUNIT (lawyer) -> NOUNIT (target) -> NOLAWYER (actor id does
 *     not contain lawyer_token, case-insensitive) -> DEAD (lawyer
 *     is a CAPTURE target; target dead is ALLOWED) -> NOTURN
 *     (lawyer seat != last TURN seat, incl. no TURN row) ->
 *     NOCRIME (target's derived effective crime == 0) -> OK.
 *
 * SUCCESS LINES (exit 0):
 *   OK | <lawyer> seizes <unit> | pts=<computed> | n=<nth> | turn=<counter>
 *   CRIME | <unit> | points=<raw sum> | effective=<selfdefence-excluded sum> | seizes=<n prior SEIZE rows>
 *   OK | record crime <points> on <unit> (<source>) | effective=<this row's effective points> | total=<new effective sum if caller appends>
 *   (record's effective=<eff> is 0 when source is "selfdefence",
 *   else <points>; total = prior effective sum + eff. Raw sum is
 *   not printed by record; use the crime verb for raw.)
 *
 * Exit codes: 0 = OK/crime printed; 3 = REFUSE;
 *             2 = usage / cannot-open / malformed row (stderr).
 *
 * Parsing style copied from chim_soul_op.c / chim_bank_op.c
 * (trim / split_fields on '|' / parse_int / parse_pair / first-match
 * RULE lookup / refuse() / die2-with-exit-2; contains_ci from
 * chim_bank_op.c; SPAWN/TURN/CAPTURE/CRIME forms as in
 * chim_soul_op.c).
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define MAX_FIELDS 16

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];
    int has_spawn;
    int dead;                   /* CAPTURE target */
    long long crime_raw;        /* sum of all CRIME points */
    long long crime_eff;        /* sum excluding selfdefence rows */
    long long seize_count;      /* SEIZE rows naming unit as target */
} Unit;

static Unit *units = NULL;
static size_t nunits = 0, unitcap = 0;
static char current_seat[NAME_CAP] = "";
static int have_turn = 0;
static int turn_counter = 0;    /* count of TURN rows replayed */

/* RULE-derived globals (defaults documented in the header). */
static char lawyer_token[NAME_CAP] = "lawyer";
static long long crime_seize_pct = 0;
static long long crime_escalate_pct = 0;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_law_op: %s: %s\n", path, msg);
    exit(2);
}

static void bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "chim_law_op: %s:%ld: bad %s row\n", path, lineno, what);
    exit(2);
}

static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q)
        die2(what, "out of memory");
    return q;
}

static FILE *open_path(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        die2(path, "cannot open (missing?)");
    return f;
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

static int parse_int(const char *s, int *out)
{
    if (!s || !*s)
        return 0;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < INT_MIN || v > INT_MAX)
        return 0;
    *out = (int)v;
    return 1;
}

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
    return parse_int(trim(left), x) && parse_int(trim((char *)comma + 1), y);
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

/* Case-insensitive substring test (needle nonempty by RULE checks). */
static int contains_ci(const char *hay, const char *needle)
{
    size_t nlen = strlen(needle);
    if (nlen == 0)
        return 1;
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (needle[i] && p[i] &&
               tolower((unsigned char)p[i]) ==
               tolower((unsigned char)needle[i]))
            i++;
        if (i == nlen)
            return 1;
    }
    return 0;
}

/* Case-insensitive whole-string equality (selfdefence source). */
static int equals_ci(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int is_selfdefence(const char *source)
{
    return equals_ci(source, "selfdefence");
}

static int unit_find_or_add(const char *name)
{
    for (size_t i = 0; i < nunits; i++)
        if (strcmp(units[i].name, name) == 0)
            return (int)i;
    if (nunits == unitcap) {
        unitcap = unitcap ? unitcap * 2 : 16;
        units = xrealloc(units, unitcap * sizeof *units, "ledger");
    }
    memset(&units[nunits], 0, sizeof units[nunits]);
    snprintf(units[nunits].name, sizeof units[nunits].name, "%s", name);
    return (int)(nunits++);
}

static int unit_find(const char *name)
{
    for (size_t i = 0; i < nunits; i++)
        if (strcmp(units[i].name, name) == 0)
            return (int)i;
    return -1;
}

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_law_op <rules.pdl> <ledger.pdl> <verb> [args]\n"
            "  seize   <lawyer> <unit>\n"
            "  crime   <unit>\n"
            "  record  <unit> <points> <source>\n");
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        usage();
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];

    enum { V_SEIZE, V_CRIME, V_RECORD } vop;
    const char *lawyer_name = NULL;   /* seize actor */
    const char *unit_name = NULL;     /* crime/record unit, seize target */
    int record_points = 0;
    const char *record_source = NULL;

    if (strcmp(verb, "seize") == 0) {
        if (argc != 6) {
            fprintf(stderr,
                    "usage: chim_law_op %s %s seize <lawyer> <unit>\n",
                    rules_path, ledger_path);
            return 2;
        }
        lawyer_name = argv[4];
        unit_name = argv[5];
        vop = V_SEIZE;
    } else if (strcmp(verb, "crime") == 0) {
        if (argc != 5) {
            fprintf(stderr,
                    "usage: chim_law_op %s %s crime <unit>\n",
                    rules_path, ledger_path);
            return 2;
        }
        unit_name = argv[4];
        vop = V_CRIME;
    } else if (strcmp(verb, "record") == 0) {
        if (argc != 7) {
            fprintf(stderr,
                    "usage: chim_law_op %s %s record <unit> <points> <source>\n",
                    rules_path, ledger_path);
            return 2;
        }
        unit_name = argv[4];
        record_source = argv[6];
        if (!parse_int(argv[5], &record_points) || record_points < 0 ||
            !*record_source || strchr(record_source, '|') != NULL) {
            fprintf(stderr,
                    "chim_law_op: record points must be int >= 0 and "
                    "source one token without '|': '%s' '%s'\n",
                    argv[5], record_source);
            return 2;
        }
        for (const char *p = record_source; *p; p++)
            if (isspace((unsigned char)*p)) {
                fprintf(stderr,
                        "chim_law_op: record source must be one token\n");
                return 2;
            }
        vop = V_RECORD;
    } else {
        fprintf(stderr, "chim_law_op: unknown verb '%s'\n", verb);
        usage();
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl: lawyer_token / crime_seize / crime_escalate_pct
     *     (first wins; every matching row validated) --- */
    int have_token = 0, have_seize = 0, have_escalate = 0;
    FILE *f = open_path(rules_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "RULE") != 0)
            continue;
        if (strcmp(fields[1], "lawyer_token") == 0) {
            if (nf != 3 || !*fields[2] || strlen(fields[2]) >= NAME_CAP)
                bad_row(rules_path, lineno, "lawyer_token RULE");
            if (!have_token) {
                snprintf(lawyer_token, sizeof lawyer_token, "%s",
                         fields[2]);
                have_token = 1;
            }
        } else if (strcmp(fields[1], "crime_seize") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0 || v > 100)
                bad_row(rules_path, lineno, "crime_seize RULE");
            if (!have_seize) {
                crime_seize_pct = v;
                have_seize = 1;
            }
        } else if (strcmp(fields[1], "crime_escalate_pct") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0)
                bad_row(rules_path, lineno, "crime_escalate_pct RULE");
            if (!have_escalate) {
                crime_escalate_pct = v;
                have_escalate = 1;
            }
        }
        /* other RULE kinds are ignored here */
    }
    fclose(f);

    /* --- ledger.pdl: replay SPAWN/TURN/CAPTURE/CRIME/SEIZE --- */
    f = open_path(ledger_path);
    lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1)
            continue;
        if (strcmp(fields[0], "SPAWN") == 0) {
            int sx, sy;
            if (nf < 7 || !*fields[1] || !*fields[2] ||
                !parse_int(fields[5], &sx) || !parse_int(fields[6], &sy))
                bad_row(ledger_path, lineno, "SPAWN");
            (void)sx; (void)sy;
            int idx = unit_find_or_add(fields[1]);
            snprintf(units[idx].seat, sizeof units[idx].seat, "%s",
                     fields[2]);
            units[idx].has_spawn = 1;
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no) || !*fields[2])
                bad_row(ledger_path, lineno, "TURN");
            (void)turn_no;  /* counter counts rows (see header) */
            turn_counter++;
            have_turn = 1;
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !*fields[3] || !parse_pair(fields[4], &cx, &cy))
                bad_row(ledger_path, lineno, "CAPTURE");
            (void)cx; (void)cy;
            int idx = unit_find_or_add(fields[3]);
            units[idx].dead = 1;
            /* (CAPTURE of a REVIVEd unit makes it dead again, file order;
             * see the REVIVE branch below.) */
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target. */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3])
                bad_row(ledger_path, lineno, "REVIVE");
            int idx = unit_find_or_add(fields[1]);
            units[idx].dead = 0;
        } else if (strcmp(fields[0], "CRIME") == 0) {
            int points;
            if (nf != 4 || !*fields[1] || !parse_int(fields[2], &points) ||
                points < 0 || !*fields[3])
                bad_row(ledger_path, lineno, "CRIME");
            int idx = unit_find_or_add(fields[1]);
            units[idx].crime_raw += points;
            if (!is_selfdefence(fields[3]))
                units[idx].crime_eff += points;
        } else if (strcmp(fields[0], "SEIZE") == 0) {
            int pts, turn;
            if (nf != 5 || !*fields[1] || !*fields[2] ||
                !parse_int(fields[3], &pts) || pts < 0 ||
                !parse_int(fields[4], &turn) || turn < 0)
                bad_row(ledger_path, lineno, "SEIZE");
            (void)pts; (void)turn;  /* only the count derives state */
            unit_find_or_add(fields[1]);
            int idx = unit_find_or_add(fields[2]);
            units[idx].seize_count++;
        }
        /* MOVE/EFFECT/INCOME/etc. carry no law state here. */
    }
    fclose(f);

    /* --- crime / record: NOUNIT only (dead allowed, any seat) --- */
    if (vop == V_CRIME || vop == V_RECORD) {
        int ui = unit_find(unit_name);
        if (ui < 0 || !units[ui].has_spawn)
            return refuse("NOUNIT");
        Unit *me = &units[ui];
        if (vop == V_CRIME) {
            printf("CRIME | %s | points=%lld | effective=%lld | seizes=%lld\n",
                   unit_name, me->crime_raw, me->crime_eff,
                   me->seize_count);
            return 0;
        }
        long long eff = is_selfdefence(record_source) ? 0 : record_points;
        printf("OK | record crime %d on %s (%s) | effective=%lld | total=%lld\n",
               record_points, unit_name, record_source, eff,
               me->crime_eff + eff);
        return 0;
    }

    /* --- seize: NOUNIT(lawyer) -> NOUNIT(target) -> NOLAWYER ->
     *     DEAD(lawyer) -> NOTURN -> NOCRIME (see header) --- */
    int li = unit_find(lawyer_name);
    if (li < 0 || !units[li].has_spawn)
        return refuse("NOUNIT");
    int ui = unit_find(unit_name);
    if (ui < 0 || !units[ui].has_spawn)
        return refuse("NOUNIT");
    Unit *lawyer = &units[li];
    Unit *target = &units[ui];
    if (!contains_ci(lawyer_name, lawyer_token))
        return refuse("NOLAWYER");
    if (lawyer->dead)
        return refuse("DEAD");
    if (!have_turn || strcmp(lawyer->seat, current_seat) != 0)
        return refuse("NOTURN");
    if (target->crime_eff == 0)
        return refuse("NOCRIME");
    {
        long long n = target->seize_count + 1;
        long long escalated = target->crime_eff *
                              (100 + (n - 1) * crime_escalate_pct) / 100;
        long long pts = escalated * crime_seize_pct / 100;
        printf("OK | %s seizes %s | pts=%lld | n=%lld | turn=%d\n",
               lawyer_name, unit_name, pts, n, turn_counter);
        return 0;
    }
}
