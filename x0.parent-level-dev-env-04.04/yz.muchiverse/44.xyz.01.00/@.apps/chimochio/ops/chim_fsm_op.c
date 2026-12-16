/*
 * chim_fsm_op -- Chimochio FSM game manager: phase + action budget.
 *
 * Usage: chim_fsm_op <ledger.pdl> <verb> [args]
 *   chim_fsm_op <ledger.pdl> state
 *   chim_fsm_op <ledger.pdl> check <action>
 *     <action> in {move,capture,skill,trade,defend,pass,resign}
 *
 * This op only derives and prints; it appends nothing and writes no
 * state file (house no-ghost-data standard). Legality of a concrete
 * move/capture/skill stays with the sibling validators (e.g.
 * chim_move_op's VOID/WALLSLOT board rules: units stay inside the
 * square board); this op answers only "is this kind of action legal
 * in the current FSM phase, and is the 2-action budget spent?".
 *
 * Design basis: CHIMOCHIO-PLAYABILITY-DESIGN-DRAFT-2026-12-15.md
 * sections 5, 6 and 13 (TSOTSSECRETS reconciliation): 2 ACTIONS per
 * turn (EV97, MOVES=2); DEFEND lasts through the enemy turn (its
 * expiry on the next TURN is chim_capture2_op's derivation, not
 * this op's); chess clocks start/stop on END TURN (chim_clock_op,
 * not this op); NO coded win in the original (king/queen victory
 * and banker-death hints only) -- so GAME_OVER here is entered
 * ONLY when a RESULT row is present, and the winner printed is
 * that row's field 3 verbatim. This op never derives a winner
 * from units (chim_win_op's last-seat-standing is a labelled GAME
 * CONVENTION and stays there).
 *
 * FSM derivation (replay the ledger in file order, one pass):
 *   NOGAME     no INIT row anywhere in the ledger
 *   SETUP      INIT present, no TURN row yet
 *   TURN_OPEN  last TURN row exists, actions_used < 2
 *   TURN_FULL  actions_used == 2 since the last TURN row
 *   GAME_OVER  a RESULT row is present
 * Precedence when several hold: GAME_OVER > NOGAME > SETUP >
 * TURN_OPEN/TURN_FULL (a RESULT row ends the game even in a ledger
 * with no INIT; a TURN row before any INIT does not open a game).
 *
 * Action budget: since the last TURN row, count one per MOVE,
 * CAPTURE, SKILL or DEFEND row whose actor (field 1, 0-based [1])
 * is a unit whose seat -- from its last SPAWN row seen so far in
 * the replay (later SPAWN wins, chim_win_op convention) -- equals
 * the last TURN row's seat. Rows by other seats' units and rows
 * naming unknown units count nowhere. TRADE, OFFER and ACCEPT
 * rows do NOT count: the economy is free-form (catalogue/design
 * section 3, chim_trade_op), not an action. The count saturates
 * at 2 (a third budget row in one turn is a gameplay error this
 * op reports as TURN_FULL 2/2, not as 3/2).
 *
 * state verb prints (stdout, exit 0):
 *   FSM | NOGAME
 *   FSM | SETUP
 *   FSM | TURN_OPEN | seat=<P> | actions=<n>/2
 *   FSM | TURN_FULL | seat=<P> | actions=2/2
 *   FSM | GAME_OVER | winner=<field3 or ?>
 * (field 3 is 1-based: RESULT | winner | <here> | ...; "?" when
 * the RESULT row has fewer than 3 fields -- see parsing below.)
 *
 * check <action> prints "OK | <action> | <state suffix as above,
 * without the leading FSM>" and exits 0 iff the action is legal:
 *   move/capture/skill/defend  TURN_OPEN only
 *   trade                      TURN_OPEN or TURN_FULL
 *   pass                       TURN_OPEN or TURN_FULL
 *   resign                     TURN_OPEN or TURN_FULL
 * In SETUP no action is legal (only `state`): resign included --
 * there is no seat to resign from before the first TURN.
 *
 * Refusals (stdout "REFUSE | <CODE>", exit 3, nothing appended --
 * this op never appends):
 *   PHASE   action not legal in this state (NOGAME, SETUP and
 *           GAME_OVER refuse every action with PHASE)
 *   BUDGET  move/capture/skill/defend in TURN_FULL (budget spent)
 * Decision order: usage errors (exit 2) first, then ledger parse
 * errors (exit 2), then PHASE (GAME_OVER/NOGAME/SETUP), then
 * BUDGET (TURN_FULL budget actions), then OK. An unknown <action>
 * is a usage error (exit 2, stderr) -- there is no NOACTION code;
 * an unknown top-level verb likewise. NOGAME has no code of its
 * own: it folds into PHASE.
 *
 * Parsing strictness (pipe-separated fields, trimmed; copied from
 * chim_win_op.c):
 *   SEAT    nf>=5, field1 is P<n>, fields 2..4 nonempty, no
 *           duplicate seat                  -> bad row, exit 2
 *   SPAWN   nf>=7, unit nonempty, field2 is P<n>, sheet nonempty,
 *           charIndex/x/y integers          -> bad row, exit 2
 *   RESULT  duplicate RESULT row            -> bad row, exit 2
 *           nf>=3: field3 must be "draw" or P<n> (the winner) --
 *           a malformed winner is exit 2. nf<3: winner prints
 *           "?" (the "<field3 or ?>" case above); the row still
 *           ends the game. Fields past field 3 are not validated
 *           here (chim_win_op owns the full RESULT shape).
 *   TURN    nf>=3, field1 integer, field3 (the seat) nonempty
 *           (full P<n> shape is the seat rows' business; FSM needs
 *           only the seat token to compare against SPAWN seats)
 *                                             -> bad row, exit 2
 *   MOVE/CAPTURE/SKILL/DEFEND
 *           nf>=2 and actor field nonempty  -> bad row, exit 2.
 *           Only the actor matters to the FSM; the rest of each
 *           row is the sibling validators' business.
 *   INIT    presence only; its fields are not validated.
 *   Unknown row kinds (CLOCK, PASS, OUT, EFFECT, ELO, ...) are
 *   ignored. Blank lines and '#' comments are skipped. A missing
 *   ledger file is exit 2 (cannot open), NOT NOGAME: NOGAME is an
 *   existing ledger with no INIT row. Usage / file / malformed-row
 *   errors: message to stderr, exit 2.
 * No SEAT rows are required globally: SETUP/NOGAME derivation must
 * work on INIT-only and empty ledgers (unlike chim_win_op).
 */
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define MAX_FIELDS 16
#define ACTIONS_PER_TURN 2

typedef enum {
    ST_NOGAME,
    ST_SETUP,
    ST_TURN_OPEN,
    ST_TURN_FULL,
    ST_GAME_OVER
} FsmState;

typedef struct {
    char name[NAME_CAP]; /* unit id */
    char seat[NAME_CAP]; /* seat from its (last) SPAWN row */
    int has_spawn;
} Unit;

typedef struct {
    int have_init;
    int have_turn;
    char turn_seat[NAME_CAP];
    int actions; /* budget rows by turn seat since last TURN, capped */
    int have_result;
    char winner[NAME_CAP]; /* RESULT field 3, or "?" */
} Derivation;

static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q) {
        fprintf(stderr, "chim_fsm_op: %s: out of memory\n", what);
        exit(2);
    }
    return q;
}

static FILE *open_path(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "chim_fsm_op: %s: cannot open (missing?)\n", path);
        exit(2);
    }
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

/* "P<n>": 'P' followed by one or more digits, nothing else. */
static int is_seat_name(const char *s)
{
    if (!s || s[0] != 'P' || !s[1])
        return 0;
    for (size_t i = 1; s[i]; i++)
        if (!isdigit((unsigned char)s[i]))
            return 0;
    return 1;
}

static int nonempty_name(const char *s)
{
    return s && *s && strlen(s) < NAME_CAP;
}

static int bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "%s:%ld: bad %s row\n", path, lineno, what);
    return 2;
}

/* Find or append a unit by name. Returns index. */
static int unit_find_or_add(Unit **arr, size_t *n, size_t *cap,
                            const char *name, const char *path)
{
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].name, name) == 0)
            return (int)i;
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, path);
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

/* One budget row seen: count it iff nothing has ended the turn and
 * the actor is a spawned unit of the current TURN seat. */
static void count_action(Derivation *d, const Unit *units, size_t nunits,
                         const char *actor)
{
    if (!d->have_turn || d->actions >= ACTIONS_PER_TURN)
        return;
    int u = unit_find(units, nunits, actor);
    if (u < 0 || !units[u].has_spawn)
        return;
    if (strcmp(units[u].seat, d->turn_seat) == 0)
        d->actions++;
}

/*
 * Replay the ledger once. Returns 0 on success, 2 on a malformed
 * row (message on stderr).
 */
static int derive(const char *ledger_path, Derivation *d)
{
    char (*seats)[NAME_CAP] = NULL;
    size_t nseats = 0, seatcap = 0;
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;

    memset(d, 0, sizeof *d);
    snprintf(d->winner, sizeof d->winner, "%s", "?");

    char line[LINE_CAP];
    FILE *f = open_path(ledger_path);
    long lineno = 0;
    int rc = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        size_t len = strlen(line);
        if (len == sizeof line - 1 && line[len - 1] != '\n' && !feof(f)) {
            fprintf(stderr, "%s:%ld: line too long\n", ledger_path, lineno);
            rc = 2;
            break;
        }
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || nf > MAX_FIELDS) {
            rc = bad_row(ledger_path, lineno, "ledger");
            break;
        }

        if (strcmp(fields[0], "INIT") == 0) {
            d->have_init = 1;
        } else if (strcmp(fields[0], "SEAT") == 0) {
            if (nf < 5 || !is_seat_name(fields[1]) ||
                !*fields[2] || !*fields[3] || !*fields[4] ||
                !nonempty_name(fields[1])) {
                rc = bad_row(ledger_path, lineno, "SEAT");
                break;
            }
            size_t i;
            for (i = 0; i < nseats; i++)
                if (strcmp(seats[i], fields[1]) == 0)
                    break;
            if (i < nseats) {
                rc = bad_row(ledger_path, lineno, "SEAT (duplicate seat)");
                break;
            }
            if (nseats == seatcap) {
                seatcap = seatcap ? seatcap * 2 : 8;
                seats = xrealloc(seats, seatcap * sizeof *seats,
                                 ledger_path);
            }
            snprintf(seats[nseats], sizeof seats[nseats], "%s", fields[1]);
            nseats++;
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int ci, sx, sy;
            if (nf < 7 || !nonempty_name(fields[1]) ||
                !is_seat_name(fields[2]) || !nonempty_name(fields[2]) ||
                !*fields[3] || !parse_int(fields[4], &ci) ||
                !parse_int(fields[5], &sx) || !parse_int(fields[6], &sy)) {
                (void)ci; (void)sx; (void)sy;
                rc = bad_row(ledger_path, lineno, "SPAWN");
                break;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1], ledger_path);
            snprintf(units[idx].seat, sizeof units[idx].seat,
                     "%s", fields[2]);
            units[idx].has_spawn = 1;
        } else if (strcmp(fields[0], "TURN") == 0) {
            int n;
            if (nf < 3 || !parse_int(fields[1], &n) ||
                !nonempty_name(fields[2])) {
                (void)n;
                rc = bad_row(ledger_path, lineno, "TURN");
                break;
            }
            snprintf(d->turn_seat, sizeof d->turn_seat, "%s", fields[2]);
            d->have_turn = 1;
            d->actions = 0;
        } else if (strcmp(fields[0], "MOVE") == 0 ||
                   strcmp(fields[0], "CAPTURE") == 0 ||
                   strcmp(fields[0], "SKILL") == 0 ||
                   strcmp(fields[0], "DEFEND") == 0) {
            if (nf < 2 || !nonempty_name(fields[1])) {
                rc = bad_row(ledger_path, lineno, fields[0]);
                break;
            }
            count_action(d, units, nunits, fields[1]);
        } else if (strcmp(fields[0], "RESULT") == 0) {
            if (d->have_result) {
                rc = bad_row(ledger_path, lineno,
                             "RESULT (duplicate RESULT row)");
                break;
            }
            if (nf >= 3) {
                if (!nonempty_name(fields[2]) ||
                    (strcmp(fields[2], "draw") != 0 &&
                     !is_seat_name(fields[2]))) {
                    rc = bad_row(ledger_path, lineno,
                                 "RESULT (malformed winner)");
                    break;
                }
                snprintf(d->winner, sizeof d->winner, "%s", fields[2]);
            }
            /* nf < 3: winner stays "?" (documented above). */
            d->have_result = 1;
        }
        /* TRADE/OFFER/ACCEPT and every other row kind: no FSM
         * effect (see header: economy does not spend actions). */
    }
    fclose(f);
    free(seats);
    free(units);
    return rc;
}

static FsmState fsm_state(const Derivation *d)
{
    if (d->have_result)
        return ST_GAME_OVER;
    if (!d->have_init)
        return ST_NOGAME;
    if (!d->have_turn)
        return ST_SETUP;
    if (d->actions >= ACTIONS_PER_TURN)
        return ST_TURN_FULL;
    return ST_TURN_OPEN;
}

static const char *state_name(FsmState s)
{
    switch (s) {
    case ST_NOGAME:    return "NOGAME";
    case ST_SETUP:     return "SETUP";
    case ST_TURN_OPEN: return "TURN_OPEN";
    case ST_TURN_FULL: return "TURN_FULL";
    case ST_GAME_OVER: return "GAME_OVER";
    }
    return "?";
}

/* The part after "FSM | " in `state` output; after "OK | <a> | "
 * in a successful `check`. TURN_OPEN/TURN_FULL only occur with a
 * TURN seat; GAME_OVER carries the RESULT winner. */
static void print_state_suffix(const Derivation *d, FsmState s)
{
    printf("%s", state_name(s));
    switch (s) {
    case ST_TURN_OPEN:
        printf(" | seat=%s | actions=%d/%d", d->turn_seat, d->actions,
               ACTIONS_PER_TURN);
        break;
    case ST_TURN_FULL:
        printf(" | seat=%s | actions=%d/%d", d->turn_seat,
               ACTIONS_PER_TURN, ACTIONS_PER_TURN);
        break;
    case ST_GAME_OVER:
        printf(" | winner=%s", d->winner);
        break;
    case ST_NOGAME:
    case ST_SETUP:
        break;
    }
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

static int is_budget_action(const char *a)
{
    return strcmp(a, "move") == 0 || strcmp(a, "capture") == 0 ||
           strcmp(a, "skill") == 0 || strcmp(a, "defend") == 0;
}

static int is_known_action(const char *a)
{
    return is_budget_action(a) || strcmp(a, "trade") == 0 ||
           strcmp(a, "pass") == 0 || strcmp(a, "resign") == 0;
}

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_fsm_op <ledger.pdl> state\n"
            "       chim_fsm_op <ledger.pdl> check <action>\n"
            "  actions: move | capture | skill | trade | defend |\n"
            "           pass | resign\n");
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        usage();
        return 2;
    }
    const char *ledger_path = argv[1];
    const char *verb = argv[2];

    const char *action = NULL;
    if (strcmp(verb, "state") == 0) {
        if (argc != 3) {
            usage();
            return 2;
        }
    } else if (strcmp(verb, "check") == 0) {
        if (argc != 4) {
            usage();
            return 2;
        }
        action = argv[3];
        if (!is_known_action(action)) {
            /* Unknown action = usage error (exit 2), not a REFUSE:
             * see header (no NOACTION code). */
            fprintf(stderr, "chim_fsm_op: unknown action '%s'\n", action);
            usage();
            return 2;
        }
    } else {
        fprintf(stderr, "chim_fsm_op: unknown verb '%s'\n", verb);
        usage();
        return 2;
    }

    Derivation d;
    int rc = derive(ledger_path, &d);
    if (rc != 0)
        return rc;

    FsmState s = fsm_state(&d);

    if (!action) { /* state */
        printf("FSM | ");
        print_state_suffix(&d, s);
        printf("\n");
        return 0;
    }

    /* check: PHASE (GAME_OVER/NOGAME/SETUP) before BUDGET. */
    if (s == ST_GAME_OVER || s == ST_NOGAME || s == ST_SETUP)
        return refuse("PHASE");
    if (s == ST_TURN_FULL && is_budget_action(action))
        return refuse("BUDGET");
    /* TURN_OPEN: every known action legal. TURN_FULL: trade, pass
     * and resign legal (budget actions handled above). */
    printf("OK | %s | ", action);
    print_state_suffix(&d, s);
    printf("\n");
    return 0;
}
