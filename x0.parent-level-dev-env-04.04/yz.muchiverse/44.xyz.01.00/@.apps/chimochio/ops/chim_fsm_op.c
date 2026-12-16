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
 *
 * fsm2 patch (per-unit FSM: IDLE, ENGAGE, RETREAT, WORK, QUEST)
 * Usage additions (the legacy verbs above are unchanged):
 *   chim_fsm_op <ledger.pdl> state <unit> [rules.pdl]
 *   chim_fsm_op <ledger.pdl> tick  <unit> [rules.pdl]
 * RULE grammar (exact field order, 9 fields):
 *   RULE | fsm | <state> | on | <trigger> | -> | <state> | cost | <n>
 * <state> is one of IDLE ENGAGE RETREAT WORK QUEST (uppercase, exact).
 * Triggers: enemy_adjacent, hp_below_<n> (n = 1..100 percent),
 * no_enemy_near, on_farm, quest_active, turn_start, defended.
 * A malformed RULE fsm row (wrong field count/token, unknown state or
 * trigger, bad percent, negative cost) is exit 2. First matching
 * transition wins in file order. RULE rows are read from [rules.pdl]
 * when given, else from the ledger (only fsm/hp_max rows are parsed;
 * every other RULE kind is ignored).
 * Ledger rows read (in addition to the legacy replay):
 *   FSM   | <unit> | <state> | <turn>   (exact 4 fields; last wins)
 *   FARM  | <unit> | <x>,<y> | <crop> | plant_turn | <n>  (on_farm)
 *   QUEST | <unit> | ...               (quest_active; if no QUEST row
 *                                       exists at all the fact is none)
 *   EFFECT | <unit> | <kind> | <hp_delta> | ...  (capture2 HP sum)
 *   DEFEND | <unit> (cleared at the next TURN of its own seat)
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>  (target dead)
 * SPAWN/MOVE give a unit's position (MOVE field 4 best-effort).
 * Derived facts per unit: enemy_adjacent = living enemy Manhattan 1;
 * no_enemy_near = no living enemy Manhattan <= 3; hp_below_<n> uses
 * hp percent = floor((hp_max + EFFECT hp sum) * 100 / hp_max), 100
 * when the sheet has no hp_max row; turn_start = a TURN row is newer
 * than the unit's last FSM row (default when it has none); defended =
 * DEFEND since its seat's last TURN.
 * state <unit> prints:
 *   STATE | <unit> | <state> | since | <turn> | next=<trigger or ->
 * (state defaults to IDLE, since 0; next is the first matching
 * transition's trigger, or -> when none matches).
 * tick <unit> derives the same, takes the first matching transition
 * and prints:
 *   FSM | <unit> | <from> | -> | <to> | trigger=<t>
 * It APPENDS NOTHING (the caller appends the FSM row). Budget: the
 * transition cost is charged against the same 2-action turn budget as
 * MOVE/CAPTURE/SKILL/DEFEND (turn_open/turn_full). tick only takes the
 * transition when actions+cost <= 2; otherwise it prints to=<from> and
 * trigger=->. An appended FSM row is charged its cost during replay
 * (first rule from the previous state to the new one), so a later
 * `state`/`check` sees TURN_FULL exactly as a real action would.
 * An unknown <unit> (no SPAWN and no FSM row) is exit 2.
 * fsm2 patch end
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

/* fsm2 patch start */
typedef enum { US_IDLE, US_ENGAGE, US_RETREAT, US_WORK, US_QUEST } UnitState;
typedef enum {
    TR_ENEMY_ADJACENT, TR_HP_BELOW, TR_NO_ENEMY_NEAR,
    TR_ON_FARM, TR_QUEST_ACTIVE, TR_TURN_START, TR_DEFENDED
} TrigKind;
typedef struct {
    UnitState from, to;
    char trig[NAME_CAP]; /* trigger token as written */
    TrigKind kind;
    int n;               /* hp_below_<n> percent, else 0 */
    int cost;
} FsmRule;
typedef struct {
    char sheet[NAME_CAP];
    int value;
} HpRule;
/* fsm2 patch end */

typedef struct {
    char name[NAME_CAP]; /* unit id */
    char seat[NAME_CAP]; /* seat from its (last) SPAWN row */
    int has_spawn;
    /* fsm2 patch start */
    char sheet[NAME_CAP];
    int x, y, has_pos;
    int defended;
    int has_farm;
    int quest_active;
    int has_fsm;
    int fsm_state;        /* UnitState, 0 = IDLE */
    int fsm_since;
    long hp_delta;
    /* fsm2 patch end */
} Unit;

typedef struct {
    int have_init;
    int have_turn;
    char turn_seat[NAME_CAP];
    int actions; /* budget rows by turn seat since last TURN, capped */
    int have_result;
    char winner[NAME_CAP]; /* RESULT field 3, or "?" */
    /* fsm2 patch start */
    FsmRule *frules; size_t nfrules, frulecap;
    HpRule *hprules; size_t nhprules, hprulecap;
    char (*dead)[NAME_CAP]; size_t ndead, deadcap;
    int current_turn;
    /* fsm2 patch end */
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

/* fsm2 patch start: per-unit FSM helpers */
static const char *ustate_name(UnitState s)
{
    switch (s) {
    case US_IDLE:    return "IDLE";
    case US_ENGAGE:  return "ENGAGE";
    case US_RETREAT: return "RETREAT";
    case US_WORK:    return "WORK";
    case US_QUEST:   return "QUEST";
    }
    return "?";
}

static int ustate_parse(const char *s, UnitState *out)
{
    static const struct { const char *n; UnitState s; } tbl[] = {
        {"IDLE", US_IDLE}, {"ENGAGE", US_ENGAGE},
        {"RETREAT", US_RETREAT}, {"WORK", US_WORK}, {"QUEST", US_QUEST}
    };
    for (size_t i = 0; i < sizeof tbl / sizeof tbl[0]; i++)
        if (strcmp(s, tbl[i].n) == 0) {
            *out = tbl[i].s;
            return 1;
        }
    return 0;
}

static int trigger_parse(const char *tok, TrigKind *k, int *n)
{
    *n = 0;
    if (strcmp(tok, "enemy_adjacent") == 0) { *k = TR_ENEMY_ADJACENT; return 1; }
    if (strcmp(tok, "no_enemy_near") == 0)  { *k = TR_NO_ENEMY_NEAR; return 1; }
    if (strcmp(tok, "on_farm") == 0)        { *k = TR_ON_FARM; return 1; }
    if (strcmp(tok, "quest_active") == 0)   { *k = TR_QUEST_ACTIVE; return 1; }
    if (strcmp(tok, "turn_start") == 0)     { *k = TR_TURN_START; return 1; }
    if (strcmp(tok, "defended") == 0)       { *k = TR_DEFENDED; return 1; }
    if (strncmp(tok, "hp_below_", 9) == 0) {
        int v;
        if (!parse_int(tok + 9, &v) || v < 1 || v > 100)
            return 0;
        *k = TR_HP_BELOW;
        *n = v;
        return 1;
    }
    return 0;
}

static int fsm_pair(const char *s, int *x, int *y)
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

static int fsm_manhattan(int x0, int y0, int x1, int y1)
{
    int dx = x0 - x1, dy = y0 - y1;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx + dy;
}

static int unit_is_dead(const Derivation *d, const char *name)
{
    for (size_t i = 0; i < d->ndead; i++)
        if (strcmp(d->dead[i], name) == 0)
            return 1;
    return 0;
}

static int unit_is_living(const Unit *u, const Derivation *d)
{
    return u->has_spawn && !unit_is_dead(d, u->name);
}

static int nearest_enemy_dist(const Unit *u, const Unit *units, size_t nunits,
                              const Derivation *d)
{
    int best = INT_MAX;
    if (!u->has_pos)
        return best;
    for (size_t i = 0; i < nunits; i++) {
        const Unit *e = &units[i];
        if (!unit_is_living(e, d) || strcmp(e->seat, u->seat) == 0)
            continue;
        if (!e->has_pos)
            continue;
        int m = fsm_manhattan(u->x, u->y, e->x, e->y);
        if (m < best)
            best = m;
    }
    return best;
}

static int fsm_hp_max(const Derivation *d, const char *sheet)
{
    for (size_t i = 0; i < d->nhprules; i++)
        if (strcmp(d->hprules[i].sheet, sheet) == 0)
            return d->hprules[i].value;
    return 0;
}

/* floor percent; 100 when the sheet has no hp_max row (documented). */
static int fsm_hp_percent(const Unit *u, const Derivation *d)
{
    int hpmax = fsm_hp_max(d, u->sheet);
    if (hpmax <= 0)
        return 100;
    long hp = (long)hpmax + u->hp_delta;
    return (int)(hp * 100 / hpmax);
}

static int trigger_true(const FsmRule *r, const Unit *u,
                        const Unit *units, size_t nunits,
                        const Derivation *d)
{
    switch (r->kind) {
    case TR_ENEMY_ADJACENT:
        return nearest_enemy_dist(u, units, nunits, d) == 1;
    case TR_HP_BELOW:
        return fsm_hp_percent(u, d) < r->n;
    case TR_NO_ENEMY_NEAR:
        return nearest_enemy_dist(u, units, nunits, d) > 3;
    case TR_ON_FARM:
        return u->has_farm;
    case TR_QUEST_ACTIVE:
        return u->quest_active;
    case TR_TURN_START:
        return d->have_turn &&
               (!u->has_fsm || d->current_turn > u->fsm_since);
    case TR_DEFENDED:
        return u->defended;
    }
    return 0;
}

/* First transition out of the unit's current state whose trigger
 * holds, in rule file order; NULL when none matches. */
static const FsmRule *first_transition(const Derivation *d, const Unit *u,
                                       const Unit *units, size_t nunits)
{
    for (size_t i = 0; i < d->nfrules; i++)
        if (d->frules[i].from == (UnitState)u->fsm_state &&
            trigger_true(&d->frules[i], u, units, nunits, d))
            return &d->frules[i];
    return NULL;
}

static int add_hp_rule(Derivation *d, const char *sheet, int value)
{
    if (d->nhprules == d->hprulecap) {
        d->hprulecap = d->hprulecap ? d->hprulecap * 2 : 8;
        d->hprules = xrealloc(d->hprules,
                              d->hprulecap * sizeof *d->hprules, "rules");
    }
    snprintf(d->hprules[d->nhprules].sheet,
             sizeof d->hprules[d->nhprules].sheet, "%s", sheet);
    d->hprules[d->nhprules].value = value;
    d->nhprules++;
    return 1;
}

static int add_fsm_rule(Derivation *d, UnitState from, const char *trig,
                        TrigKind kind, int n, UnitState to, int cost)
{
    if (d->nfrules == d->frulecap) {
        d->frulecap = d->frulecap ? d->frulecap * 2 : 8;
        d->frules = xrealloc(d->frules,
                             d->frulecap * sizeof *d->frules, "rules");
    }
    FsmRule *r = &d->frules[d->nfrules++];
    memset(r, 0, sizeof *r);
    r->from = from;
    r->to = to;
    snprintf(r->trig, sizeof r->trig, "%s", trig);
    r->kind = kind;
    r->n = n;
    r->cost = cost;
    return 1;
}

/* One RULE row. Only fsm/hp_max are ours; every other kind is ignored
 * (return 0). Returns 2 on a malformed fsm/hp_max row. */
static int parse_rule_row(const char *path, long lineno, char *fields[],
                          int nf, Derivation *d)
{
    if (nf < 2 || strcmp(fields[0], "RULE") != 0)
        return 0;
    if (strcmp(fields[1], "fsm") == 0) {
        UnitState from, to;
        TrigKind kind;
        int n, cost;
        if (nf != 9 || !ustate_parse(fields[2], &from) ||
            strcmp(fields[3], "on") != 0 ||
            !trigger_parse(fields[4], &kind, &n) ||
            strcmp(fields[5], "->") != 0 ||
            !ustate_parse(fields[6], &to) ||
            strcmp(fields[7], "cost") != 0 ||
            !parse_int(fields[8], &cost) || cost < 0) {
            fprintf(stderr, "%s:%ld: bad fsm RULE row\n", path, lineno);
            return 2;
        }
        add_fsm_rule(d, from, fields[4], kind, n, to, cost);
        return 1;
    }
    if (strcmp(fields[1], "hp_max") == 0) {
        int v;
        if (nf != 4 || !nonempty_name(fields[2]) ||
            !parse_int(fields[3], &v) || v <= 0) {
            fprintf(stderr, "%s:%ld: bad hp_max RULE row\n", path, lineno);
            return 2;
        }
        add_hp_rule(d, fields[2], v);
        return 1;
    }
    return 0;
}

/* RULE rows from an explicit rules file (fsm/hp_max only). */
static int load_rules_file(const char *path, Derivation *d)
{
    char line[LINE_CAP];
    FILE *f = open_path(path);
    long lineno = 0;
    int rc = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || nf > MAX_FIELDS) {
            rc = 2;
            break;
        }
        int r = parse_rule_row(path, lineno, fields, nf, d);
        if (r == 2) { rc = 2; break; }
    }
    fclose(f);
    return rc;
}
/* fsm2 patch end */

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
 * the actor is a spawned unit of the current TURN seat. n = its cost
 * (1 for MOVE/CAPTURE/SKILL/DEFEND, the RULE cost for an FSM row). */
static void count_action(Derivation *d, const Unit *units, size_t nunits,
                         const char *actor, int n)
{
    if (n <= 0 || !d->have_turn || d->actions >= ACTIONS_PER_TURN)
        return;
    int u = unit_find(units, nunits, actor);
    if (u < 0 || !units[u].has_spawn)
        return;
    if (strcmp(units[u].seat, d->turn_seat) == 0) {
        d->actions += n;
        if (d->actions > ACTIONS_PER_TURN)
            d->actions = ACTIONS_PER_TURN;
    }
}

/*
 * Replay the ledger once. Returns 0 on success, 2 on a malformed
 * row (message on stderr).
 */
static int derive(const char *ledger_path, const char *rules_path,
                  Derivation *d, Unit **units_out, size_t *nunits_out)
{
    char (*seats)[NAME_CAP] = NULL;
    size_t nseats = 0, seatcap = 0;
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;

    memset(d, 0, sizeof *d);
    snprintf(d->winner, sizeof d->winner, "%s", "?");

    char line[LINE_CAP];
    int rc = 0;
    /* fsm2 patch start: RULE rows come from [rules.pdl] when given,
     * else from the ledger. Read them before the replay so an FSM row
     * is priced by a rule written later in the file too. */
    if (rules_path) {
        rc = load_rules_file(rules_path, d);
        if (rc != 0)
            return rc;
    } else {
        FILE *rf = open_path(ledger_path);
        long rlineno = 0;
        while (fgets(line, sizeof line, rf)) {
            rlineno++;
            char *t = trim(line);
            if (*t == '\0' || *t == '#')
                continue;
            char *fields[MAX_FIELDS];
            int nf = split_fields(t, fields, MAX_FIELDS);
            if (nf < 1 || nf > MAX_FIELDS)
                continue;
            int r = parse_rule_row(ledger_path, rlineno, fields, nf, d);
            if (r == 2) { fclose(rf); return 2; }
        }
        fclose(rf);
    }
    /* fsm2 patch end */

    FILE *f = open_path(ledger_path);
    long lineno = 0;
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

        if (strcmp(fields[0], "RULE") == 0) {
            continue; /* fsm2: already parsed above */
        } else if (strcmp(fields[0], "INIT") == 0) {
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
                (void)ci;
                rc = bad_row(ledger_path, lineno, "SPAWN");
                break;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1], ledger_path);
            snprintf(units[idx].seat, sizeof units[idx].seat,
                     "%s", fields[2]);
            snprintf(units[idx].sheet, sizeof units[idx].sheet,
                     "%s", fields[3]);
            units[idx].has_spawn = 1;
            units[idx].x = sx;
            units[idx].y = sy;
            units[idx].has_pos = 1;
        } else if (strcmp(fields[0], "TURN") == 0) {
            int n;
            if (nf < 3 || !parse_int(fields[1], &n) ||
                !nonempty_name(fields[2])) {
                rc = bad_row(ledger_path, lineno, "TURN");
                break;
            }
            snprintf(d->turn_seat, sizeof d->turn_seat, "%s", fields[2]);
            d->have_turn = 1;
            d->actions = 0;
            /* fsm2 patch start */
            d->current_turn = n;
            for (size_t i = 0; i < nunits; i++)
                if (units[i].has_spawn &&
                    strcmp(units[i].seat, fields[2]) == 0)
                    units[i].defended = 0;
            /* fsm2 patch end */
        } else if (strcmp(fields[0], "MOVE") == 0 ||
                   strcmp(fields[0], "CAPTURE") == 0 ||
                   strcmp(fields[0], "SKILL") == 0 ||
                   strcmp(fields[0], "DEFEND") == 0) {
            if (nf < 2 || !nonempty_name(fields[1])) {
                rc = bad_row(ledger_path, lineno, fields[0]);
                break;
            }
            count_action(d, units, nunits, fields[1], 1);
            /* fsm2 patch start: positions / death / defended, lenient
             * (legacy verbs gain no new parse errors). */
            int u = unit_find(units, nunits, fields[1]);
            if (strcmp(fields[0], "MOVE") == 0 && u >= 0 && nf >= 4) {
                int mx, my;
                if (fsm_pair(fields[3], &mx, &my)) {
                    units[u].x = mx;
                    units[u].y = my;
                    units[u].has_pos = 1;
                }
            } else if (strcmp(fields[0], "CAPTURE") == 0 && nf >= 4) {
                if (d->ndead == d->deadcap) {
                    d->deadcap = d->deadcap ? d->deadcap * 2 : 8;
                    d->dead = xrealloc(d->dead,
                                       d->deadcap * sizeof *d->dead,
                                       ledger_path);
                }
                snprintf(d->dead[d->ndead], sizeof d->dead[d->ndead],
                         "%s", fields[3]);
                d->ndead++;
            } else if (strcmp(fields[0], "DEFEND") == 0 && u >= 0) {
                units[u].defended = 1;
            }
            /* fsm2 patch end */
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
        /* fsm2 patch start: per-unit FSM / facts */
        } else if (strcmp(fields[0], "FSM") == 0) {
            UnitState st;
            int tn;
            if (nf != 4 || !nonempty_name(fields[1]) ||
                !ustate_parse(fields[2], &st) ||
                !parse_int(fields[3], &tn) || tn < 0) {
                rc = bad_row(ledger_path, lineno, "FSM");
                break;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1], ledger_path);
            UnitState prev = units[idx].has_fsm
                                 ? (UnitState)units[idx].fsm_state
                                 : US_IDLE;
            int cost = 0;
            for (size_t ri = 0; ri < d->nfrules; ri++)
                if (d->frules[ri].from == prev &&
                    d->frules[ri].to == st) {
                    cost = d->frules[ri].cost;
                    break;
                }
            count_action(d, units, nunits, fields[1], cost);
            units[idx].has_fsm = 1;
            units[idx].fsm_state = st;
            units[idx].fsm_since = tn;
        } else if (strcmp(fields[0], "FARM") == 0) {
            int fx, fy, pt;
            if (nf >= 6 && nonempty_name(fields[1]) &&
                fsm_pair(fields[2], &fx, &fy) && *fields[3] &&
                strcmp(fields[4], "plant_turn") == 0 &&
                parse_int(fields[5], &pt)) {
                int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                           fields[1], ledger_path);
                units[idx].has_farm = 1;
            }
        } else if (strcmp(fields[0], "QUEST") == 0) {
            if (nf >= 2 && nonempty_name(fields[1])) {
                int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                           fields[1], ledger_path);
                units[idx].quest_active = 1;
            }
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            int hd;
            if (nf >= 5 && nonempty_name(fields[1]) &&
                parse_int(fields[3], &hd)) {
                int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                           fields[1], ledger_path);
                units[idx].hp_delta += hd;
            }
        }
        /* fsm2 patch end */
        /* TRADE/OFFER/ACCEPT and every other row kind: no FSM
         * effect (see header: economy does not spend actions). */
    }
    fclose(f);
    free(seats);
    if (units_out) {
        *units_out = units;
        *nunits_out = nunits;
    } else {
        free(units);
    }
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
            "       chim_fsm_op <ledger.pdl> state <unit> [rules.pdl]\n"
            "       chim_fsm_op <ledger.pdl> tick <unit> [rules.pdl]\n"
            "  actions: move | capture | skill | trade | defend |\n"
            "           pass | resign\n");
}

/* fsm2 patch start: state <unit> / tick <unit> */
static int fsm_query(int is_tick, const char *name, const Derivation *d,
                     const Unit *units, size_t nunits)
{
    int ui = unit_find(units, nunits, name);
    if (ui < 0) {
        fprintf(stderr, "chim_fsm_op: unknown unit '%s'\n", name);
        return 2;
    }
    const Unit *u = &units[ui];
    UnitState cur = u->has_fsm ? (UnitState)u->fsm_state : US_IDLE;
    const FsmRule *r = first_transition(d, u, units, nunits);
    if (!is_tick) {
        printf("STATE | %s | %s | since | %d | next=%s\n",
               name, ustate_name(cur), u->has_fsm ? u->fsm_since : 0,
               r ? r->trig : "->");
        return 0;
    }
    UnitState to = cur;
    const char *trig = "->";
    if (r && d->actions + r->cost <= ACTIONS_PER_TURN) {
        to = r->to;
        trig = r->trig;
    }
    printf("FSM | %s | %s | -> | %s | trigger=%s\n",
           name, ustate_name(cur), ustate_name(to), trig);
    return 0;
}
/* fsm2 patch end */

int main(int argc, char **argv)
{
    if (argc < 3) {
        usage();
        return 2;
    }
    const char *ledger_path = argv[1];
    const char *verb = argv[2];

    const char *action = NULL;
    const char *unit_name = NULL;
    const char *rules_path = NULL;
    int fsm_verb = 0; /* 1 = state <unit>, 2 = tick <unit> */
    if (strcmp(verb, "state") == 0) {
        if (argc == 3) {
            /* legacy state */
        } else if (argc == 4 || argc == 5) {
            unit_name = argv[3];
            if (argc == 5)
                rules_path = argv[4];
            fsm_verb = 1;
        } else {
            usage();
            return 2;
        }
    } else if (strcmp(verb, "tick") == 0) {
        if (argc != 4 && argc != 5) {
            usage();
            return 2;
        }
        unit_name = argv[3];
        if (argc == 5)
            rules_path = argv[4];
        fsm_verb = 2;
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
    Unit *units = NULL;
    size_t nunits = 0;
    int rc = derive(ledger_path, rules_path, &d,
                    fsm_verb ? &units : NULL, &nunits);
    if (rc != 0)
        return rc;

    if (fsm_verb) {
        rc = fsm_query(fsm_verb == 2, unit_name, &d, units, nunits);
        free(units);
        free(d.frules);
        free(d.hprules);
        free(d.dead);
        return rc;
    }
    free(d.frules);
    free(d.hprules);
    free(d.dead);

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
