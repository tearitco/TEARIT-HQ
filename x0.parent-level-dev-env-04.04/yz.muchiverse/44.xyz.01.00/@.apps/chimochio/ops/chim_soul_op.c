/*
 * chim_soul_op -- validate/derive Chimochio soul + crime against
 * rules+ledger. Two families (soul, crime) in ONE op.
 *
 * Usage:
 *   chim_soul_op <rules.pdl> <ledger.pdl> balance <unit>
 *   chim_soul_op <rules.pdl> <ledger.pdl> charge  <unit>
 *   chim_soul_op <rules.pdl> <ledger.pdl> spend   <unit> <amount> <purpose>
 *   chim_soul_op <rules.pdl> <ledger.pdl> revive  <unit> <tx> <ty> <zombie|opponent>
 *   chim_soul_op <rules.pdl> <ledger.pdl> crime   <unit>
 *
 * Validate/derive ONLY: appends NOTHING, writes no file. The caller
 * appends the ledger row named in each verb below after an OK.
 *
 * GAME CONVENTION / TO-TEST (TSOTS Secrets design extract section 7,
 * 2026-12-15, Map071 EV58/EV26 spells + Crime paragraph):
 *   Spells: Soul-blast 2dmg/10sp/1soul; Fire 3/5/2; Spirit blast
 *   5/2/3; Nothing blast 10/3/must-charge; sword 5dmg/1soul/+10crime
 *   (damage/range fields belong to chim_skill_op-style ops, not here);
 *   EV26 charge +1 soul; revive opponent 5 soul; zombie revive 1 soul;
 *   nun precautions free (no op here); nun buries next to Lucky +1 soul
 *   (a SOUL source token the caller may use; no special check here).
 *   Crime: per-piece, uncapped (can rise "2 like 300000"), lawyers
 *   seize all, repeat offences escalate, self-defence adds none.
 *   This op only DERIVES the per-unit crime sum; the seize/escalation
 *   application is phase-2 (a lawyer verb). The RULE crime_seize
 *   percent is derived/reported only (see crime verb).
 *   All numeric defaults below are TO-TEST labels, not observed play.
 *
 * Parsing approach copied from chim_capture2_op.c / chim_skill_op.c
 * (trim / split_fields on '|' / parse_int / parse_pair / first-match
 * RULE lookup / refuse() exit 3 / stderr exit 2). First matching RULE
 * row wins, so a scratch rules file may prepend a test row ahead of a
 * copied live file to shadow it.
 *
 * Rules rows (pipe-separated, fields trimmed; malformed = stderr exit 2):
 *   RULE | soul_start     | <sheet|all> | <n>=0..   first match per-sheet,
 *                                     else first match `all`, else 0
 *   RULE | soul_charge    | <n>=0..     (global; default 1; first wins)
 *   RULE | soul_revive    | <n>=0..     (global; default 5; first wins)
 *                                      opponent-revive soul cost
 *   RULE | soul_zombie    | <n>=0..     (global; default 1; first wins)
 *                                      zombie-revive soul cost
 *   RULE | soul_revive_hp | <n>=0..     (global; default 5; first wins)
 *                                      HP the caller restores (EFFECT row);
 *                                      parsed/validated here, not applied
 *   RULE | crime_seize    | <percent>   (global; 0..100; default 0;
 *                                      first wins) seize percent a
 *                                      phase-2 lawyer verb would seize
 *   RULE | soul_kind      | <sheet> | zombie
 *                                      marks <sheet> as zombie-kind for
 *                                      `revive <unit> <tx> <ty> zombie`;
 *                                      any other kind value = malformed
 *   RULE | hp_max         | <sheet> | <n>  (only for EFFECT raw-HP sum
 *                                      derivation below; not gated on)
 * (other RULE kinds are ignored here)
 *
 * Ledger rows (pipe-separated, fields trimmed):
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN    | <n> | P<n> [| <t_ms>]     (trailing fields accepted, >=3)
 *   MOVE    | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...>
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>   (target field 4 = dead)
 *   EFFECT  | <unit> | <kind> | <hp_delta> | <mp_delta> | <buff> |
 *           <turns_left>      (hp_delta summed raw, like capture2)
 *   SOUL    | <unit> | <delta> | <source>   signed int delta; nf!=4,
 *           bad int, or empty source = malformed exit 2. A spend debit
 *           is a negative delta, e.g. source = the spend purpose token.
 *   CRIME   | <unit> | <points>=0.. | <source>   nf!=4, bad int,
 *           points<0, or empty source = malformed exit 2. Kill form
 *           (capture2 kills line `crime=+1`): CRIME | <killer> | 1 | kill
 *   REVIVE  | <target> | by | <unit>   nf!=4 or field3!="by" = malformed
 *           exit 2. Marks target NOT dead for THIS op only (see below).
 * (SEAT/PASS/SKILL/DEFEND and other rows carry no state needed here.)
 *
 * Derivation (replay in file order):
 *   unit position = target of its last MOVE row, else its SPAWN
 *   current seat  = seat of the last TURN row
 *   dead (THIS OP ONLY) = CAPTURE target, cleared by a later REVIVE row
 *     naming the unit (CAPTURE after REVIVE makes it dead again).
 *   soul balance  = soul_start(unit sheet) + sum of SOUL delta for unit
 *                   (no clamp: a caller-written negative debit can take
 *                   it below zero in derivation; spend/revive gate on it)
 *   soul charges  = count of SOUL rows for the unit (any source)
 *   crime points  = sum of CRIME points for the unit (per-piece, uncapped)
 *   hp (raw, tracked for parity with capture2 only) =
 *                   hp_max(sheet, 0 if no RULE) + sum EFFECT hp_delta
 *
 * PHASE-2 WARNING -- REVIVE / un-dead is NOT cross-op:
 *   All current ops derive dead = CAPTURE-target with NO un-dead row,
 *   so a REVIVE row above is recorded and derived by THIS op only
 *   (balance/revive/charge/spend/crime checks here read REVIVE rows: a
 *   revived target is NOT dead for soul_op purposes after its REVIVE
 *   row, and a second revive of it here is NOTDEAD). Cross-op un-dead
 *   patching is phase-2. Affected ops (grep 2026-12-15 for dead =
 *   CAPTURE target / ->dead / unit_is_dead over CAPTURE rows):
 *     chim_ai_op.c, chim_ai3_op.c, chim_capture_op.c,
 *     chim_capture2_op.c, chim_chat_op.c, chim_monster_op.c,
 *     chim_skill_op.c, chim_summon_op.c, chim_trade_feed_op.c,
 *     chim_trade_op.c, chim_unit_at_op.c, chim_win_op.c,
 *     chim_xp_op.c, chim_yield_op.c
 *   Until phase-2 these ops still see a revived unit as dead.
 *
 * Verbs -- checks in order (first failure wins; prints
 * "REFUSE | <CODE>[ | ...]", exit 3). Usage/file/malformed = exit 2.
 *
 *   balance <unit>: NOUNIT only (no SPAWN row). Dead allowed (documented:
 *     a dead unit's balance is still derivable/row-true).
 *     Prints: SOUL | <unit> | soul=<derived total> | charges=<n SOUL rows>
 *
 *   crime <unit>: NOUNIT only. Dead allowed.
 *     Prints: CRIME | <unit> | points=<sum> | seize_pct=<p>
 *     where p = RULE crime_seize percent (default 0). No fine is
 *     computed/applied here: seize application (percent of what the
 *     lawyer seizes, escalation on repeats, self-defence none) is a
 *     phase-2 lawyer verb; this op only derives points + percent.
 *
 *   charge <unit>: NOUNIT -> DEAD -> NOTURN (seat != last TURN seat,
 *     incl. no TURN row; DEAD/NOTURN use this op's REVIVE-aware dead).
 *     OK: OK | <unit> charges soul | soul_after=<balance+soul_charge>
 *     Caller appends: SOUL | <unit> | <soul_charge> | charge
 *
 *   spend <unit> <amount> <purpose-token>: amount must parse as int >0
 *     and purpose be one non-empty token with no '|' else usage exit 2
 *     (checked before file replay, like coord parsing in skill_op).
 *     Prefix checks NOUNIT -> DEAD -> NOTURN, then:
 *       balance < amount:
 *         REFUSE | NOSOUL | need=<amount> have=<balance>   (exit 3)
 *       OK: OK | <unit> spends <amount> soul (<purpose>) |
 *           soul_after=<balance-amount>
 *     Caller appends: SOUL | <unit> | -<amount> | <purpose>
 *
 *   revive <unit> <tx> <ty> <zombie|opponent>:
 *     tx/ty must parse as ints and kind be exactly zombie|opponent
 *     else usage exit 2 (before file replay).
 *     Prefix checks on caster: NOUNIT -> DEAD -> NOTURN, then:
 *       NOUNITAT  no spawned unit (dead or alive) at derived (tx,ty)
 *       NOTDEAD   unit at (tx,ty) is not CAPTURE-dead for this op
 *                 (incl. already REVIVE-cleared)
 *       NOTZOMBIE kind=zombie and target sheet has no
 *                 RULE | soul_kind | <sheet> | zombie row
 *                 (REFUSE | NOTZOMBIE)
 *       NOSOUL    caster balance < cost =
 *                 zombie ? soul_zombie : soul_revive
 *                 (REFUSE | NOSOUL | need=<cost> have=<balance>)
 *       OK: OK | <unit> revives <target> | cost=<n> |
 *           soul_after=<caster balance-cost>
 *     Caller appends, in order:
 *       SOUL   | <unit> | -<cost> | revive-zombie   (or revive-opponent)
 *       REVIVE | <target> | by | <unit>
 *       EFFECT | <target> | revive | <soul_revive_hp> | 0 | none | 0
 *     (EV26 "nun buries next to Lucky +1 soul" would be a further
 *      caller SOUL | <unit> | 1 | bury-next-to-lucky row; not checked.)
 *
 * Exit codes: 0 = OK/balance/crime printed; 3 = REFUSE;
 *             2 = usage / cannot-open / malformed row (stderr).
 */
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
    char sheet[NAME_CAP];
    int spawn_x, spawn_y;
    int x, y;              /* derived current position */
    int has_spawn;
    int has_move;
    int dead;              /* this-op derivation: CAPTURE set, REVIVE clear */
    long hp_delta_sum;     /* sum of EFFECT hp_delta, replay order */
    long soul_delta_sum;   /* sum of SOUL delta */
    long soul_rows;        /* count of SOUL rows */
    long crime_sum;        /* sum of CRIME points (uncapped) */
} Unit;

typedef struct {
    char kind[NAME_CAP];   /* soul_start | hp_max */
    char sheet[NAME_CAP];
    int value;
} Rule;

typedef struct {
    char sheet[NAME_CAP];  /* soul_kind <sheet> | zombie */
} SoulKind;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_soul_op: %s: %s\n", path, msg);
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

/* Trim leading/trailing blanks in place; return pointer to trimmed start. */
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

/* Strict whole-string int parse. Returns 1 on success. */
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

/* Parse "<x>,<y>" (the <x0>,<y0> / <x1>,<y1> ledger form). */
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

/* Find or append a unit by name. Returns index. */
static int unit_find_or_add(Unit **arr, size_t *n, size_t *cap, const char *name)
{
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].name, name) == 0)
            return (int)i;
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "ledger");
    }
    Unit *u = &(*arr)[*n];
    memset(u, 0, sizeof *u);
    snprintf(u->name, sizeof u->name, "%s", name);
    return (int)(*n)++;
}

static int unit_find(const Unit *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (int)i;
    return -1;
}

/* First matching RULE of `kind` for `sheet` wins. Returns 1 if found. */
static int rule_find(const Rule *rules, size_t n, const char *kind,
                     const char *sheet, int *out)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(rules[i].kind, kind) == 0 &&
            strcmp(rules[i].sheet, sheet) == 0) {
            *out = rules[i].value;
            return 1;
        }
    return 0;
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

static int refuse_nosoul(long need, long have)
{
    printf("REFUSE | NOSOUL | need=%ld have=%ld\n", need, have);
    return 3;
}

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_soul_op <rules.pdl> <ledger.pdl> "
            "balance <unit> | charge <unit> |\n"
            "       spend <unit> <amount> <purpose> | "
            "revive <unit> <tx> <ty> <zombie|opponent> | crime <unit>\n");
}

static int bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "%s:%ld: bad %s row\n", path, lineno, what);
    return 2;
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
    enum { V_BALANCE, V_CHARGE, V_SPEND, V_REVIVE, V_CRIME } which;
    const char *unit_name = NULL;
    int amount = 0;
    const char *purpose = NULL;
    int tx = 0, ty = 0, revive_zombie = 0;

    if (strcmp(verb, "balance") == 0 || strcmp(verb, "charge") == 0 ||
        strcmp(verb, "crime") == 0) {
        if (argc != 5) {
            usage();
            return 2;
        }
        which = strcmp(verb, "balance") == 0 ? V_BALANCE
                : strcmp(verb, "charge") == 0 ? V_CHARGE : V_CRIME;
        unit_name = argv[4];
    } else if (strcmp(verb, "spend") == 0) {
        if (argc != 7) {
            usage();
            return 2;
        }
        which = V_SPEND;
        unit_name = argv[4];
        purpose = argv[6];
        if (!parse_int(argv[5], &amount) || amount <= 0 ||
            !*purpose || strchr(purpose, '|') != NULL) {
            fprintf(stderr,
                    "chim_soul_op: spend amount must be int >0 and "
                    "purpose one token without '|': '%s' '%s'\n",
                    argv[5], purpose);
            return 2;
        }
        for (const char *p = purpose; *p; p++)
            if (isspace((unsigned char)*p)) {
                fprintf(stderr,
                        "chim_soul_op: spend purpose must be one token\n");
                return 2;
            }
    } else if (strcmp(verb, "revive") == 0) {
        if (argc != 8) {
            usage();
            return 2;
        }
        which = V_REVIVE;
        unit_name = argv[4];
        if (!parse_int(argv[5], &tx) || !parse_int(argv[6], &ty)) {
            fprintf(stderr, "chim_soul_op: bad revive coordinates: %s %s\n",
                    argv[5], argv[6]);
            return 2;
        }
        if (strcmp(argv[7], "zombie") == 0)
            revive_zombie = 1;
        else if (strcmp(argv[7], "opponent") == 0)
            revive_zombie = 0;
        else {
            fprintf(stderr,
                    "chim_soul_op: bad revive kind '%s' (want zombie|opponent)\n",
                    argv[7]);
            return 2;
        }
    } else {
        fprintf(stderr, "chim_soul_op: bad verb '%s'\n", verb);
        usage();
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl --- */
    Rule *rules = NULL;
    size_t nrules = 0, rulecap = 0;
    SoulKind *kinds = NULL;
    size_t nkinds = 0, kindcap = 0;
    int soul_charge = 1, soul_revive = 5, soul_zombie = 1;
    int soul_revive_hp = 5, crime_seize = 0;
    int have_charge = 0, have_revive = 0, have_zombie = 0;
    int have_revive_hp = 0, have_seize = 0;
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
        if (strcmp(fields[1], "soul_start") == 0 ||
            strcmp(fields[1], "hp_max") == 0) {
            int v;
            if (nf != 4 || !parse_int(fields[3], &v) || v < 0 ||
                !*fields[2]) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1],
                        nf >= 4 ? fields[3] : "");
                return 2;
            }
            if (nrules == rulecap) {
                rulecap = rulecap ? rulecap * 2 : 16;
                rules = xrealloc(rules, rulecap * sizeof *rules,
                                 rules_path);
            }
            snprintf(rules[nrules].kind, sizeof rules[nrules].kind,
                     "%s", fields[1]);
            snprintf(rules[nrules].sheet, sizeof rules[nrules].sheet,
                     "%s", fields[2]);
            rules[nrules].value = v;
            nrules++;
        } else if (strcmp(fields[1], "soul_kind") == 0) {
            if (nf != 4 || !*fields[2] ||
                strcmp(fields[3], "zombie") != 0) {
                fprintf(stderr, "%s:%ld: bad soul_kind row\n",
                        rules_path, lineno);
                return 2;
            }
            if (nkinds == kindcap) {
                kindcap = kindcap ? kindcap * 2 : 16;
                kinds = xrealloc(kinds, kindcap * sizeof *kinds,
                                 rules_path);
            }
            snprintf(kinds[nkinds].sheet, sizeof kinds[nkinds].sheet,
                     "%s", fields[2]);
            nkinds++;
        } else if (strcmp(fields[1], "soul_charge") == 0 ||
                   strcmp(fields[1], "soul_revive") == 0 ||
                   strcmp(fields[1], "soul_zombie") == 0 ||
                   strcmp(fields[1], "soul_revive_hp") == 0 ||
                   strcmp(fields[1], "crime_seize") == 0) {
            int v;
            int is_seize = strcmp(fields[1], "crime_seize") == 0;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0 ||
                (is_seize && v > 100)) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1],
                        nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (strcmp(fields[1], "soul_charge") == 0) {
                if (!have_charge) { soul_charge = v; have_charge = 1; }
            } else if (strcmp(fields[1], "soul_revive") == 0) {
                if (!have_revive) { soul_revive = v; have_revive = 1; }
            } else if (strcmp(fields[1], "soul_zombie") == 0) {
                if (!have_zombie) { soul_zombie = v; have_zombie = 1; }
            } else if (strcmp(fields[1], "soul_revive_hp") == 0) {
                if (!have_revive_hp) {
                    soul_revive_hp = v; have_revive_hp = 1;
                }
                (void)soul_revive_hp; /* caller restores; see header */
            } else {
                if (!have_seize) { crime_seize = v; have_seize = 1; }
            }
        }
        /* other RULE kinds are ignored here */
    }
    fclose(f);

    /* --- ledger.pdl: replay in file order (see header) --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    char current_seat[NAME_CAP] = "";
    int have_turn = 0;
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
            if (nf < 7 || !parse_int(fields[5], &sx) ||
                !parse_int(fields[6], &sy))
                return bad_row(ledger_path, lineno, "SPAWN");
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->spawn_x = sx;
            u->spawn_y = sy;
            u->has_spawn = 1;
            if (!u->has_move) {
                u->x = sx;
                u->y = sy;
            }
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x1, y1;
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1))
                return bad_row(ledger_path, lineno, "MOVE");
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].x = x1;
            units[idx].y = y1;
            units[idx].has_move = 1;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy))
                return bad_row(ledger_path, lineno, "CAPTURE");
            (void)cx; (void)cy;
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[3]);
            units[idx].dead = 1;
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3])
                return bad_row(ledger_path, lineno, "REVIVE");
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].dead = 0;   /* this op only; see PHASE-2 WARNING */
        } else if (strcmp(fields[0], "TURN") == 0) {
            if (nf < 3)
                return bad_row(ledger_path, lineno, "TURN");
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            have_turn = 1;
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            int hp_delta, mp_delta;
            if (nf < 5 || !parse_int(fields[3], &hp_delta) ||
                !parse_int(fields[4], &mp_delta))
                return bad_row(ledger_path, lineno, "EFFECT");
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].hp_delta_sum += hp_delta; /* raw HP tracked only */
        } else if (strcmp(fields[0], "SOUL") == 0) {
            int delta;
            if (nf != 4 || !parse_int(fields[2], &delta) || !*fields[3])
                return bad_row(ledger_path, lineno, "SOUL");
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].soul_delta_sum += delta;
            units[idx].soul_rows++;
        } else if (strcmp(fields[0], "CRIME") == 0) {
            int points;
            if (nf != 4 || !parse_int(fields[2], &points) || points < 0 ||
                !*fields[3])
                return bad_row(ledger_path, lineno, "CRIME");
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].crime_sum += points;
        }
        /* SEAT/PASS/SKILL/DEFEND/other rows: no state needed here. */
    }
    fclose(f);

    /* --- derived helpers --- */
    int mi = unit_find(units, nunits, unit_name);
    if (mi < 0 || !units[mi].has_spawn) {
        free(kinds); free(rules); free(units);
        return refuse("NOUNIT");
    }
    Unit *me = &units[mi];
    int start_v = 0;
    if (!rule_find(rules, nrules, "soul_start", me->sheet, &start_v))
        (void)rule_find(rules, nrules, "soul_start", "all", &start_v);
    long balance = (long)start_v + me->soul_delta_sum;

    int rc = 0;
    if (which == V_BALANCE) {
        /* NOUNIT only above; dead allowed (documented in header). */
        printf("SOUL | %s | soul=%ld | charges=%ld\n",
               unit_name, balance, me->soul_rows);
        rc = 0;
    } else if (which == V_CRIME) {
        /* NOUNIT only above; dead allowed. Seize is phase-2 (header). */
        printf("CRIME | %s | points=%ld | seize_pct=%d\n",
               unit_name, me->crime_sum, crime_seize);
        rc = 0;
    } else {
        /* charge / spend / revive share the prefix checks. */
        if (me->dead)
            rc = refuse("DEAD");
        else if (!have_turn || strcmp(me->seat, current_seat) != 0)
            rc = refuse("NOTURN");
        else if (which == V_CHARGE) {
            printf("OK | %s charges soul | soul_after=%ld\n",
                   unit_name, balance + (long)soul_charge);
            rc = 0;
        } else if (which == V_SPEND) {
            if (balance < (long)amount)
                rc = refuse_nosoul(amount, balance);
            else {
                printf("OK | %s spends %d soul (%s) | soul_after=%ld\n",
                       unit_name, amount, purpose,
                       balance - (long)amount);
                rc = 0;
            }
        } else { /* V_REVIVE */
            int ti = -1;
            for (size_t i = 0; i < nunits; i++)
                if (units[i].has_spawn && units[i].x == tx &&
                    units[i].y == ty) {
                    ti = (int)i;
                    break;
                }
            if (ti < 0) {
                rc = refuse("NOUNITAT");
            } else if (!units[ti].dead) {
                rc = refuse("NOTDEAD");
            } else if (revive_zombie) {
                int is_zombie = 0;
                for (size_t k = 0; k < nkinds; k++)
                    if (strcmp(kinds[k].sheet, units[ti].sheet) == 0)
                        is_zombie = 1;
                if (!is_zombie)
                    rc = refuse("NOTZOMBIE");
                else if (balance < (long)soul_zombie)
                    rc = refuse_nosoul(soul_zombie, balance);
                else {
                    printf("OK | %s revives %s | cost=%d | soul_after=%ld\n",
                           unit_name, units[ti].name, soul_zombie,
                           balance - (long)soul_zombie);
                    rc = 0;
                }
            } else if (balance < (long)soul_revive) {
                rc = refuse_nosoul(soul_revive, balance);
            } else {
                printf("OK | %s revives %s | cost=%d | soul_after=%ld\n",
                       unit_name, units[ti].name, soul_revive,
                       balance - (long)soul_revive);
                rc = 0;
            }
        }
    }

    free(kinds);
    free(rules);
    free(units);
    return rc;
}
