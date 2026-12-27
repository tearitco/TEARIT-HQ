/*
 * chim_skill_op -- validate one Chimochio skill cast against rules+ledger.
 *
 * Usage: chim_skill_op <rules.pdl> <ledger.pdl> <unit> <skill> <tx> <ty>
 *
 * GAME CONVENTION (catalogue section 2, Chim. Mechanics Catalogue
 * 2026-12-15): a named skill verb, LEGAL iff MP/cooldown/turn derived
 * from the ledger. This op only validates; it appends nothing. On
 * success the caller appends the SKILL row (and an EFFECT row via the
 * effect op / event page). HP/MP are DERIVED by replay in file order;
 * there is no state file (no-ghost-data standard).
 *
 * Parsing approach copied from @.apps/chimochio/ops/chim_move_op.c and
 * chim_capture_op.c (trim / split_fields on '|' / parse_int /
 * parse_pair / first-match RULE lookup / refuse() / die2() exit-2).
 *
 * Rules file rows:
 *   RULE | skill   | <name> | cost_mp=<n> | cd=<n> | range=<n> |
 *        power=<n> | kind=<damage|heal>     (fields exactly in this order)
 * xp patch: optional field 8 (fields[8], nf=9): | lv=<n> (1..99). Absent
 *   (legacy nf=8 rows, e.g. live bolt/mend) means lv=1 (no gate). Field 8
 *   present but not lv=<int in 1..99> is a malformed row: stderr, exit 2.
 *   RULE | mp_max  | <sheet> | <n>
 *   RULE | hp_max  | <sheet> | <n>
 *   RULE | mp_start| <sheet> | <n>          (optional; default mp_max)
 *   RULE | mp_regen| <n>                    (global; default 0, first wins)
 * PER-UNIT OVERRIDE (chim_pieces_op apply shadow file): hp_max, mp_max
 * and mp_start may also be keyed by the UNIT NAME instead of the sheet
 *   RULE | hp_max | <unit> | <n>   (same for mp_max / mp_start)
 * Lookup is first by unit name (exact first match), else by sheet
 * (legacy). A shadow rules file placed FIRST therefore overrides those
 * pools for one unit. A unit name identical to a sheet name is
 * ambiguous: the name pass wins.
 *
 * waitcast patch (SECRETS-BACKLOG-V2 items 4+6, validator-only; play
 *   wiring -- appending the caller rows below -- is lead phase-2):
 *   Optional trailing skill RULE fields, any subset, in this EXACT order
 *   after kind= (field 7). Field order is therefore:
 *     ... | kind=<damage|heal> | lv=<n> (optional, field 8) |
 *         soul=<n> | crime=<n> | wait=<n>
 *   lv= may be absent while soul=/crime=/wait= follow kind= directly
 *   (parsers shift accordingly: after kind=, an optional lv= field is
 *   consumed first iff it starts "lv=", then soul=, then crime=, then
 *   wait=, each at most once and never out of order). Absent = 0.
 *     soul=<n>   soul cost, n>=0 (gate below; caller debits on cast)
 *     crime=<n>  crime points the caller records on cast, n>=0
 *     wait=<n>   charge turns, n>=0; absent/0 = instant, as before
 *   A trailing field that is unknown, duplicated, out of order, or whose
 *   value is not an int >=0 (lv=: not an int in 1..99) is a malformed
 *   RULE row: stderr, exit 2. Legacy nf=8 rows and nf=9 lv-only rows
 *   parse exactly as before.
 *   RULE | soul_start    | <sheet|all> | <n>=0..  first per-sheet match,
 *                                     else first `all`, else 0 (minimal
 *                                     chim_soul_op semantics; nf!=4, bad
 *                                     int, n<0 or empty sheet = exit 2)
 *   RULE | wait_per_lv   | <n>=0..     (global; default 0, first wins;
 *                                     nf!=3/bad/negative = exit 2)
 *   RULE | wait_late_window | <n>=0..  (global; default 0, first wins;
 *                                     nf!=3/bad/negative = exit 2)
 *   EV58 presets are just RULE data (no row added to live rules here):
 *     sword:   ... | power=5 | kind=damage | soul=1 | crime=10
 *     nothing: ... | power=10 | range=3 | kind=damage | wait=2
 *     (nothing's other fields/cost are the lead's data choice; 10dmg/
 *     3range are the EV58 numbers from chim_soul_op's header.)
 *
 * Ledger rows (pipe-separated, fields trimmed):
 *   SEAT    | P<n> | <quadrant> | <kind> | <name>
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN    | <n> | P<n> | <t_ms>
 *   MOVE    | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...>
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>   (target is DEAD)
 *   SKILL   | <unit> | <skill> | target | <x>,<y> | mp_after | <n> |
 *           cd_until | <turn>
 *   EFFECT  | <unit> | <kind> | <hp_delta> | <mp_delta> | <buff> |
 *           <turns_left>                            (buff ignored in v1)
 * xp patch: LEVEL | <unit> | <lv>  (lv 1..99; malformed row: exit 2)
 *   PASS    | P<n>
 *
 * waitcast patch ledger rows (all derived only; this op appends none):
 *   SOUL      | <unit> | <delta> | <source>  signed int delta; nf!=4,
 *             bad int, or empty unit/source = malformed, exit 2
 *             (chim_soul_op SOUL form).
 *   CASTSTART | <unit> | <skill> | <turn>    nf!=4/non-empty/bad turn
 *             = exit 2. <turn> is a bare int counter; the alias form
 *             turn=<n> is also accepted (parsed, then ignored as text).
 *   CAST      | <unit> | <skill> | <turn>    completion marker; same
 *             validation as CASTSTART. Completion still appends the
 *             normal SKILL row -- CAST only marks completion for the
 *             pending derivation below; it carries no MP/cooldown.
 *   CASTSCRAP | <unit> | <skill>             nf==3 (an optional 4th
 *             field, bare int or turn=<n>, is accepted and ignored;
 *             anything else = exit 2). Clears that pair's pending.
 *   CRIME rows are NOT replayed by this op; crime= below is a printed
 *   token for the caller, who appends the CRIME row (see caller rows).
 *
 * waitcast patch derivation (replay in file order):
 *   soul balance = soul_start(caster sheet) + sum of SOUL delta for the
 *     unit (no clamp, as chim_soul_op; a negative balance is derivable).
 *   pending(unit,skill) = the last CASTSTART for the pair with no later
 *     CAST for that pair and no later CASTSCRAP for that pair; a later
 *     CASTSTART for the pair supersedes an earlier pending one, and a
 *     STALE pending stays pending until CAST/CASTSCRAP (never auto-
 *     cleared here: a PASS row does NOT scrap in this validator).
 *   effective wait = wait + max(0, skill_lv - caster_lv) * wait_per_lv
 *     (skill_lv from lv=, default 1; caster_lv from LEVEL rows,
 *     default 1; recomputed deterministically at each validation from
 *     the derived caster level and both RULEs).
 *   ready_turn = pending CASTSTART turn + effective wait.
 *
 * waitcast patch caller rows (phase-2 play wiring appends these; this
 *   op appends nothing and deducts nothing):
 *   Instant cast (wait absent/0), on OK: the existing SKILL row, an
 *     EFFECT row via the effect op/event page, then SOUL | <unit> |
 *     -<soul> | <skill> iff soul>0, then CRIME | <unit> | <crime> |
 *     <skill> iff crime>0.
 *   Charged cast, first cast (CASTSTART printed): ONLY
 *     CASTSTART | <unit> | <skill> | <current_turn>. No SKILL, EFFECT,
 *     SOUL debit or CRIME row yet: MP is NOT deducted at start (the
 *     completion SKILL row's mp_after deducts cost_mp in replay, as
 *     today), soul is not debited (the NOSOUL gate is re-checked at
 *     completion, so soul spent elsewhere mid-charge refuses then),
 *     and cooldown applies only at completion (set by that SKILL row's
 *     cd_until, as today). All other checks (range/target/friendly/
 *     mana/cooldown) still run at start, before CASTSTART prints.
 *   Charged cast, completion (OK with charged=1): SKILL row, then
 *     CAST | <unit> | <skill> | <current_turn>, then SOUL/CRIME rows
 *     as for an instant cast, plus EFFECT via the effect op/event page.
 *   Scrap: on pass/cancel the play wiring (phase-2) appends
 *     CASTSCRAP | <unit> | <skill> before/with the PASS; this op never
 *     auto-scraps on PASS.
 *
 * Derivation (replay in file order):
 *   unit position = target of last MOVE row, else its SPAWN
 *   dead units    = units named as CAPTURE target (field 3)
 *   current turn/seat = last TURN row
 *   HP at SPAWN = hp_max (unit-name RULE first, else sheet RULE); MP at
 *     SPAWN = mp_start if there is one, else mp_max (same lookup). A
 *     unit with no EFFECT rows therefore
 *     starts at hp_max / (mp_start or mp_max).
 *   On a TURN row for seat S, every spawned unit of S gains mp_regen
 *     MP (capped at mp_max) -- EXCEPT at the first TURN row of its seat
 *     seen since its SPAWN: mp_start is defined as the unit's MP at
 *     the opening of its first seat turn, so regen starts at the NEXT
 *     own-turn opening. (Fixture arithmetic: mp_start=5, cast cost 3
 *     on turn 1 -> mp_after=2; turn-3 opening grants +1 -> 3.)
 *   On a SKILL row: deduct the skill RULE cost from the caster's MP
 *     (or take mp_after from the row if the skill has no RULE row)
 *     and set cooldown-until for (unit,skill) from the row's cd_until.
 *   On an EFFECT row: add hp_delta/mp_delta (upper-clamped to maxes).
 *   Target unit = spawned, non-dead unit whose derived position is
 *     exactly (tx,ty). v1 skills (damage/heal) REQUIRE a unit there.
 * xp patch: caster level = last LEVEL row for the unit in file order,
 *   default 1 when no LEVEL row exists.
 *
 * Checks, in order (first failure wins; prints "REFUSE | <CODE>", exit 3):
 *   NOUNIT    caster has no SPAWN row
 *   DEAD      caster is a CAPTURE target
 *   NOTURN    caster seat != last TURN seat (incl. no TURN row at all)
 *   NOSKILL   no RULE | skill | <skill> | ... row
 * xp patch: LEVEL   derived caster level < skill lv= gate; prints
 *   "REFUSE | LEVEL | need=<lv> have=<derived>", exit 3. Placed right
 *   after NOSKILL (before NORULE): the skill exists but has not been
 *   learned yet at this level -- a skill-availability failure, like
 *   NOSKILL, not a sheet/range/mana failure.
 * waitcast patch: LEVEL is waived when the skill's base wait>0. The
 *   effective-wait gap term max(0, skill_lv-caster_lv)*wait_per_lv is
 *   otherwise dead code (no under-level caster could ever start), so
 *   for a charging skill the level gap is priced as extra wait turns
 *   instead of a refusal; instant skills (wait absent/0) keep the
 *   hard LEVEL gate exactly as before. (Lead/owner to confirm.)
 * waitcast patch: NOSOUL  soul cost >0 and derived soul balance <
 *   soul cost; prints "REFUSE | NOSOUL | need=<n> have=<n>", exit 3.
 *   Placed right after LEVEL (and before NORULE): NOSOUL/NOSKILL/LEVEL
 *   are one resource-availability family -- "the caster cannot use
 *   this skill at all right now" -- decided from the skill RULE plus
 *   derived pools, before sheet/range/target geometry (NORULE..).
 *   soul=0/absent never gates (need=0 is not a refusal, even if a
 *   handedited ledger drove the balance negative). Re-checked on every
 *   attempt, including charged completion.
 *   NORULE    caster sheet lacks mp_max or hp_max RULE row
 *   NORANGE   Manhattan(caster -> (tx,ty)) > skill range
 *   NOUNITAT  no spawned, living unit at (tx,ty)
 *   FRIENDLY  heal on an enemy seat, or damage on caster's own seat
 *   NOMANA    derived MP < cost_mp
 *   COOLDOWN  current turn number < cd_until for this unit+skill
 * waitcast patch, after COOLDOWN (wait gate last, by design: it is a
 *   timing state on top of an otherwise-legal cast, like COOLDOWN, and
 *   keeping it last leaves every legacy refusal order untouched):
 *   NOTREADY  wait>0 and pending exists and current_turn < ready_turn;
 *             prints "REFUSE | NOTREADY | ready=<n>", exit 3
 *   STALE     wait>0 and pending exists and
 *             current_turn > ready_turn + wait_late_window; prints
 *             "REFUSE | STALE | ready=<n>", exit 3 (caller may scrap
 *             with CASTSCRAP and start fresh)
 *   (wait>0 and no pending is not a refusal: see CASTSTART success.)
 *   (wait absent/0 is instant as before and ignores any pending pair.)
 *
 * Success: prints "OK | <unit> casts <skill> on <target-unit> |
 * power=<n> | mp_after=<mp-cost>", exit 0.
 * waitcast patch success forms (exact):
 *   Charged completion appends the token " | charged=1" immediately
 *   after mp_after=<n>; crime>0 then appends " | crime=<n>" after any
 *   charged token:
 *     OK | <unit> casts <skill> on <target> | power=<n> |
 *        mp_after=<n>[ | charged=1][ | crime=<n>]
 *   Charged start (wait>0, no pending, all checks above passed) prints
 *   instead, exit 0, with no OK/REFUSE prefix and no crime token (crime
 *   is recorded by the caller only at completion):
 *     CASTSTART | <unit> | <skill> | wait=<effective_wait> |
 *               ready_turn=<current_turn+effective_wait>
 * Usage / file / malformed-row errors: message to stderr, exit 2.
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
    int dead;
    int hp, mp;
    int own_turns_seen;    /* TURN rows of own seat since SPAWN */
    /* xp patch start */ int level; /* derived level, default 1 */ /* xp patch end */
    /* waitcast patch start */ long soul_delta_sum; /* sum of SOUL delta */ /* waitcast patch end */
} Unit;

typedef struct {
    char name[NAME_CAP];
    int cost_mp, cd, range, power;
    int is_heal;           /* 0 = damage, 1 = heal */
    /* xp patch start */ int req_level; /* lv= gate, default 1 */ /* xp patch end */
    /* waitcast patch start */ int soul_cost, crime_pts, wait_base; /* trailing soul=/crime=/wait=, default 0 */ /* waitcast patch end */
} Skill;

/* waitcast patch start */
typedef struct {
    char sheet[NAME_CAP];   /* soul_start sheet key, or "all" */
    int value;
} SoulStart;

typedef struct {
    char unit[NAME_CAP];
    char skill[NAME_CAP];
    int start_turn;         /* CASTSTART turn; pending until CAST/CASTSCRAP */
} Pending;
/* waitcast patch end */

typedef struct {
    char sheet[NAME_CAP];
    int mp_max, hp_max, mp_start;
    int has_mp_max, has_hp_max, has_mp_start;
} SheetRule;

typedef struct {
    char unit[NAME_CAP];
    char skill[NAME_CAP];
    int until;
} Cooldown;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_skill_op: %s: %s\n", path, msg);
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

/* Parse "<key><n>" (the cost_mp=<n> / cd=<n> / ... RULE form). */
static int parse_kv_int(const char *field, const char *key, int *out)
{
    size_t klen = strlen(key);
    if (strncmp(field, key, klen) != 0)
        return 0;
    return parse_int(field + klen, out);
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
    /* trim the two halves (fields are already trimmed as a whole) */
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
    /* xp patch start */ u->level = 1; /* xp patch end */
    return (int)(*n)++;
}

static int unit_find(const Unit *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (int)i;
    return -1;
}

static SheetRule *sheet_find_or_add(SheetRule **arr, size_t *n, size_t *cap,
                                    const char *sheet)
{
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].sheet, sheet) == 0)
            return &(*arr)[i];
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "rules");
    }
    SheetRule *r = &(*arr)[*n];
    memset(r, 0, sizeof *r);
    snprintf(r->sheet, sizeof r->sheet, "%s", sheet);
    (*n)++;
    return r;
}

static const SheetRule *sheet_find(const SheetRule *arr, size_t n,
                                   const char *sheet)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].sheet, sheet) == 0)
            return &arr[i];
    return NULL;
}

/* PER-UNIT OVERRIDE (chim_pieces_op apply shadow file): a hp_max/mp_max/
 * mp_start row may be keyed by the UNIT NAME instead of the sheet. Each
 * FIELD resolves on its own: the unit-name row's field if it has it,
 * else the sheet row's field (legacy). A unit-name row carrying only
 * hp_max therefore still inherits the sheet's mp_max. A unit name
 * identical to a sheet name is ambiguous: the name pass wins. */
static int hp_max_for(const SheetRule *arr, size_t n, const char *unit,
                      const char *sheet, int *out)
{
    const SheetRule *r = sheet_find(arr, n, unit);
    if (r && r->has_hp_max) { *out = r->hp_max; return 1; }
    r = sheet_find(arr, n, sheet);
    if (r && r->has_hp_max) { *out = r->hp_max; return 1; }
    return 0;
}

static int mp_max_for(const SheetRule *arr, size_t n, const char *unit,
                      const char *sheet, int *out)
{
    const SheetRule *r = sheet_find(arr, n, unit);
    if (r && r->has_mp_max) { *out = r->mp_max; return 1; }
    r = sheet_find(arr, n, sheet);
    if (r && r->has_mp_max) { *out = r->mp_max; return 1; }
    return 0;
}

static int mp_start_for(const SheetRule *arr, size_t n, const char *unit,
                        const char *sheet, int *out)
{
    const SheetRule *r = sheet_find(arr, n, unit);
    if (r && r->has_mp_start) { *out = r->mp_start; return 1; }
    r = sheet_find(arr, n, sheet);
    if (r && r->has_mp_start) { *out = r->mp_start; return 1; }
    return 0;
}

static const Skill *skill_find(const Skill *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return &arr[i];
    return NULL;
}

/* Set (or replace) the cooldown-until for one unit+skill pair. */
static void cooldown_set(Cooldown **arr, size_t *n, size_t *cap,
                         const char *unit, const char *skill, int until)
{
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].unit, unit) == 0 &&
            strcmp((*arr)[i].skill, skill) == 0) {
            (*arr)[i].until = until;
            return;
        }
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "ledger");
    }
    snprintf((*arr)[*n].unit, sizeof (*arr)[*n].unit, "%s", unit);
    snprintf((*arr)[*n].skill, sizeof (*arr)[*n].skill, "%s", skill);
    (*arr)[*n].until = until;
    (*n)++;
}

static int cooldown_until(const Cooldown *arr, size_t n,
                          const char *unit, const char *skill, int *found)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].unit, unit) == 0 &&
            strcmp(arr[i].skill, skill) == 0) {
            *found = 1;
            return arr[i].until;
        }
    *found = 0;
    return 0;
}

/* waitcast patch start */
/* Parse a CASTSTART/CAST turn field: bare "<n>" or the "turn=<n>" alias. */
static int parse_turn_field(const char *s, int *out)
{
    if (strncmp(s, "turn=", 5) == 0)
        return parse_kv_int(s, "turn=", out);
    return parse_int(s, out);
}

/* First soul_start value for <sheet>, else first for "all", else 0. */
static int soul_start_for(const SoulStart *arr, size_t n, const char *sheet)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].sheet, sheet) == 0)
            return arr[i].value;
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].sheet, "all") == 0)
            return arr[i].value;
    return 0;
}

/* Index of pending (unit,skill), or -1. Set replaces (last CASTSTART). */
static int pending_find(const Pending *arr, size_t n,
                        const char *unit, const char *skill)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].unit, unit) == 0 &&
            strcmp(arr[i].skill, skill) == 0)
            return (int)i;
    return -1;
}

static void pending_set(Pending **arr, size_t *n, size_t *cap,
                        const char *unit, const char *skill, int start_turn)
{
    int i = pending_find(*arr, *n, unit, skill);
    if (i >= 0) {
        (*arr)[i].start_turn = start_turn;
        return;
    }
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "ledger");
    }
    snprintf((*arr)[*n].unit, sizeof (*arr)[*n].unit, "%s", unit);
    snprintf((*arr)[*n].skill, sizeof (*arr)[*n].skill, "%s", skill);
    (*arr)[*n].start_turn = start_turn;
    (*n)++;
}

static void pending_clear(Pending *arr, size_t n,
                          const char *unit, const char *skill)
{
    int i = pending_find(arr, n, unit, skill);
    if (i >= 0)
        arr[i].unit[0] = '\0';   /* tombstone: name can never match again */
}
/* waitcast patch end */

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

int main(int argc, char **argv)
{
    if (argc != 7) {
        fprintf(stderr,
                "usage: chim_skill_op <rules.pdl> <ledger.pdl> "
                "<unit> <skill> <tx> <ty>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *unit_name = argv[3];
    const char *skill_name = argv[4];
    int tx, ty;
    if (!parse_int(argv[5], &tx) || !parse_int(argv[6], &ty)) {
        fprintf(stderr, "chim_skill_op: bad target coordinates: %s %s\n",
                argv[5], argv[6]);
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl: skill / mp_max / hp_max / mp_start / mp_regen --- */
    Skill *skills = NULL;
    size_t nskills = 0, skillcap = 0;
    SheetRule *sheets = NULL;
    size_t nsheets = 0, sheetcap = 0;
    int mp_regen = 0, have_regen = 0;
    /* waitcast patch start */
    SoulStart *soul_starts = NULL;
    size_t nsoul_starts = 0, soul_startcap = 0;
    int wait_per_lv = 0, have_wpl = 0;
    int wait_late_window = 0, have_wlw = 0;
    /* waitcast patch end */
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
        if (strcmp(fields[1], "skill") == 0) {
            Skill sk;
            memset(&sk, 0, sizeof sk);
            /* xp patch start: optional field 8 lv=<1..99>; absent (nf=8) = lv 1 */
            sk.req_level = 1;
            /* waitcast patch start: trailing soul=/crime=/wait= grammar.
               Optional lv= (field 8) first, then soul=, crime=, wait=,
               each at most once, in that order; any subset. Defaults 0. */
            sk.soul_cost = 0;
            sk.crime_pts = 0;
            sk.wait_base = 0;
            int lv_ok = 0;
            if (nf >= 8) {
                int idx = 8, stage = 0;
                lv_ok = 1;
                if (idx < nf && strncmp(fields[idx], "lv=", 3) == 0) {
                    if (!parse_kv_int(fields[idx], "lv=", &sk.req_level) ||
                        sk.req_level < 1 || sk.req_level > 99)
                        lv_ok = 0;
                    idx++;
                }
                while (lv_ok && idx < nf) {
                    if (stage == 0 &&
                        strncmp(fields[idx], "soul=", 5) == 0) {
                        if (!parse_kv_int(fields[idx], "soul=", &sk.soul_cost) ||
                            sk.soul_cost < 0)
                            lv_ok = 0;
                        stage = 1;
                    } else if (stage <= 1 &&
                               strncmp(fields[idx], "crime=", 6) == 0) {
                        if (!parse_kv_int(fields[idx], "crime=", &sk.crime_pts) ||
                            sk.crime_pts < 0)
                            lv_ok = 0;
                        stage = 2;
                    } else if (stage <= 2 &&
                               strncmp(fields[idx], "wait=", 5) == 0) {
                        if (!parse_kv_int(fields[idx], "wait=", &sk.wait_base) ||
                            sk.wait_base < 0)
                            lv_ok = 0;
                        stage = 3;
                    } else {
                        lv_ok = 0;
                    }
                    idx++;
                }
            }
            /* waitcast patch end */
            /* xp patch end */
            if (!lv_ok ||
                !parse_kv_int(fields[3], "cost_mp=", &sk.cost_mp) ||
                !parse_kv_int(fields[4], "cd=", &sk.cd) ||
                !parse_kv_int(fields[5], "range=", &sk.range) ||
                !parse_kv_int(fields[6], "power=", &sk.power) ||
                (strcmp(fields[7], "kind=damage") != 0 &&
                 strcmp(fields[7], "kind=heal") != 0) ||
                sk.cost_mp < 0 || sk.cd < 0 || sk.range < 0 || sk.power < 0) {
                fprintf(stderr, "%s:%ld: bad skill RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            snprintf(sk.name, sizeof sk.name, "%s", fields[2]);
            sk.is_heal = (strcmp(fields[7], "kind=heal") == 0);
            if (nskills == skillcap) {
                skillcap = skillcap ? skillcap * 2 : 16;
                skills = xrealloc(skills, skillcap * sizeof *skills,
                                  rules_path);
            }
            skills[nskills++] = sk;
        } else if (strcmp(fields[1], "mp_max") == 0 ||
                   strcmp(fields[1], "hp_max") == 0 ||
                   strcmp(fields[1], "mp_start") == 0) {
            int v;
            if (nf != 4 || !parse_int(fields[3], &v)) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1],
                        nf >= 4 ? fields[3] : "");
                return 2;
            }
            SheetRule *r = sheet_find_or_add(&sheets, &nsheets, &sheetcap,
                                             fields[2]);
            if (strcmp(fields[1], "mp_max") == 0) {
                r->mp_max = v;
                r->has_mp_max = 1;
            } else if (strcmp(fields[1], "hp_max") == 0) {
                r->hp_max = v;
                r->has_hp_max = 1;
            } else {
                r->mp_start = v;
                r->has_mp_start = 1;
            }
        /* waitcast patch start: soul_start / wait_per_lv / wait_late_window */
        } else if (strcmp(fields[1], "soul_start") == 0) {
            int v;
            if (nf != 4 || !*fields[2] || !parse_int(fields[3], &v) || v < 0) {
                fprintf(stderr, "%s:%ld: bad soul_start value '%s'\n",
                        rules_path, lineno, nf >= 4 ? fields[3] : "");
                return 2;
            }
            if (nsoul_starts == soul_startcap) {
                soul_startcap = soul_startcap ? soul_startcap * 2 : 16;
                soul_starts = xrealloc(soul_starts,
                                       soul_startcap * sizeof *soul_starts,
                                       rules_path);
            }
            snprintf(soul_starts[nsoul_starts].sheet,
                     sizeof soul_starts[nsoul_starts].sheet, "%s", fields[2]);
            soul_starts[nsoul_starts].value = v;
            nsoul_starts++;
        } else if (strcmp(fields[1], "wait_per_lv") == 0 ||
                   strcmp(fields[1], "wait_late_window") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1],
                        nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (strcmp(fields[1], "wait_per_lv") == 0) {
                if (!have_wpl) { wait_per_lv = v; have_wpl = 1; }
            } else {
                if (!have_wlw) { wait_late_window = v; have_wlw = 1; }
            }
        /* waitcast patch end */
        } else if (strcmp(fields[1], "mp_regen") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v)) {
                fprintf(stderr, "%s:%ld: bad mp_regen value '%s'\n",
                        rules_path, lineno, nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (!have_regen) {
                mp_regen = v;
                have_regen = 1;
            }
        }
        /* other RULE kinds (move_points, attack, ...) are ignored here */
    }
    fclose(f);

    /* --- ledger.pdl: replay in file order (see header derivation) --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    Cooldown *cds = NULL;
    size_t ncds = 0, cdcap = 0;
    /* waitcast patch start */
    Pending *pends = NULL;
    size_t npends = 0, pendcap = 0;
    /* waitcast patch end */
    char current_seat[NAME_CAP] = "";
    int current_turn = 0, have_turn = 0;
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
                !parse_int(fields[6], &sy)) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->spawn_x = sx;
            u->spawn_y = sy;
            u->has_spawn = 1;
            u->own_turns_seen = 0;
            int v;
            u->hp = hp_max_for(sheets, nsheets, u->name, u->sheet, &v)
                    ? v : 0;
            if (mp_start_for(sheets, nsheets, u->name, u->sheet, &v))
                u->mp = v;
            else
                u->mp = mp_max_for(sheets, nsheets, u->name, u->sheet, &v)
                        ? v : 0;
            if (!u->has_move) {
                u->x = sx;
                u->y = sy;
            }
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x1, y1;
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1)) {
                fprintf(stderr, "%s:%ld: bad MOVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].x = x1;
            units[idx].y = y1;
            units[idx].has_move = 1;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy)) {
                fprintf(stderr, "%s:%ld: bad CAPTURE row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)cx; (void)cy;
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[3]);
            units[idx].dead = 1;
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3]) {
                fprintf(stderr, "%s:%ld: bad REVIVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].dead = 0;
        /* xp patch start: LEVEL | <unit> | <lv>, last wins, default 1 */
        } else if (strcmp(fields[0], "LEVEL") == 0) {
            int lv;
            if (nf != 3 || !parse_int(fields[2], &lv) || lv < 1 || lv > 99) {
                fprintf(stderr, "%s:%ld: bad LEVEL row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].level = lv;
        /* xp patch end */
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no)) {
                fprintf(stderr, "%s:%ld: bad TURN row\n",
                        ledger_path, lineno);
                return 2;
            }
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            current_turn = turn_no;
            have_turn = 1;
            /* MP regen at own-turn opening (not the first own turn
             * since SPAWN; see header). */
            for (size_t i = 0; i < nunits; i++) {
                Unit *u = &units[i];
                if (!u->has_spawn || strcmp(u->seat, fields[2]) != 0)
                    continue;
                u->own_turns_seen++;
                if (u->own_turns_seen >= 2 && mp_regen != 0) {
                    u->mp += mp_regen;
                    int mpmax;
                    if (mp_max_for(sheets, nsheets, u->name, u->sheet,
                                   &mpmax) && u->mp > mpmax)
                        u->mp = mpmax;
                }
            }
        } else if (strcmp(fields[0], "SKILL") == 0) {
            int sx, sy, mp_after, cd_until;
            if (nf < 9 || strcmp(fields[3], "target") != 0 ||
                !parse_pair(fields[4], &sx, &sy) ||
                strcmp(fields[5], "mp_after") != 0 ||
                !parse_int(fields[6], &mp_after) ||
                strcmp(fields[7], "cd_until") != 0 ||
                !parse_int(fields[8], &cd_until)) {
                fprintf(stderr, "%s:%ld: bad SKILL row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)sx; (void)sy;
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            const Skill *sk = skill_find(skills, nskills, fields[2]);
            if (sk)
                units[idx].mp -= sk->cost_mp;
            else
                units[idx].mp = mp_after;
            cooldown_set(&cds, &ncds, &cdcap, fields[1], fields[2],
                         cd_until);
        /* waitcast patch start: SOUL / CASTSTART / CAST / CASTSCRAP */
        } else if (strcmp(fields[0], "SOUL") == 0) {
            int delta;
            if (nf != 4 || !*fields[1] || !parse_int(fields[2], &delta) ||
                !*fields[3]) {
                fprintf(stderr, "%s:%ld: bad SOUL row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].soul_delta_sum += delta;
        } else if (strcmp(fields[0], "CASTSTART") == 0 ||
                   strcmp(fields[0], "CAST") == 0) {
            int turn_no;
            if (nf != 4 || !*fields[1] || !*fields[2] ||
                !parse_turn_field(fields[3], &turn_no)) {
                fprintf(stderr, "%s:%ld: bad %s row\n",
                        ledger_path, lineno, fields[0]);
                return 2;
            }
            if (strcmp(fields[0], "CASTSTART") == 0)
                pending_set(&pends, &npends, &pendcap,
                            fields[1], fields[2], turn_no);
            else
                pending_clear(pends, npends, fields[1], fields[2]);
        } else if (strcmp(fields[0], "CASTSCRAP") == 0) {
            int turn_no;
            if (nf < 3 || nf > 4 || !*fields[1] || !*fields[2] ||
                (nf == 4 && !parse_turn_field(fields[3], &turn_no))) {
                fprintf(stderr, "%s:%ld: bad CASTSCRAP row\n",
                        ledger_path, lineno);
                return 2;
            }
            pending_clear(pends, npends, fields[1], fields[2]);
        /* waitcast patch end */
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            int hp_delta, mp_delta, turns_left;
            if (nf < 7 || !parse_int(fields[3], &hp_delta) ||
                !parse_int(fields[4], &mp_delta) ||
                !parse_int(fields[6], &turns_left)) {
                fprintf(stderr, "%s:%ld: bad EFFECT row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)turns_left; /* buff duration: no v1 behaviour */
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            u->hp += hp_delta;
            u->mp += mp_delta;
            int lim;
            if (hp_max_for(sheets, nsheets, u->name, u->sheet, &lim) &&
                u->hp > lim)
                u->hp = lim;
            if (mp_max_for(sheets, nsheets, u->name, u->sheet, &lim) &&
                u->mp > lim)
                u->mp = lim;
        }
        /* SEAT and PASS rows carry no state needed here. */
    }
    fclose(f);

    /* --- checks, in the specified order; first failure wins --- */
    int mi = unit_find(units, nunits, unit_name);
    if (mi < 0 || !units[mi].has_spawn)
        return refuse("NOUNIT");
    Unit *me = &units[mi];

    if (me->dead)
        return refuse("DEAD");

    if (!have_turn || strcmp(me->seat, current_seat) != 0)
        return refuse("NOTURN");

    const Skill *skill = skill_find(skills, nskills, skill_name);
    if (!skill)
        return refuse("NOSKILL");

    /* xp patch start: LEVEL gate right after NOSKILL (see header) */
    /* waitcast patch start: LEVEL waived for wait>0 skills -- the level
       gap is priced into the effective wait instead (see header). */
    if (skill->wait_base == 0 && me->level < skill->req_level) {
        printf("REFUSE | LEVEL | need=%d have=%d\n",
               skill->req_level, me->level);
        return 3;
    }
    /* waitcast patch end */
    /* xp patch end */

    /* waitcast patch start: NOSOUL gate right after LEVEL, before
       NORULE (resource-availability family; see header). */
    if (skill->soul_cost > 0) {
        long balance = (long)soul_start_for(soul_starts, nsoul_starts,
                                            me->sheet)
                     + me->soul_delta_sum;
        if (balance < skill->soul_cost) {
            printf("REFUSE | NOSOUL | need=%d have=%ld\n",
                   skill->soul_cost, balance);
            return 3;
        }
    }
    /* waitcast patch end */

    int pool;
    if (!mp_max_for(sheets, nsheets, me->name, me->sheet, &pool) ||
        !hp_max_for(sheets, nsheets, me->name, me->sheet, &pool))
        return refuse("NORULE");

    long dx = (long)me->x - (long)tx;
    long dy = (long)me->y - (long)ty;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dx + dy > skill->range)
        return refuse("NORANGE");

    int ti = -1;
    for (size_t i = 0; i < nunits; i++)
        if (units[i].has_spawn && !units[i].dead &&
            units[i].x == tx && units[i].y == ty) {
            ti = (int)i;
            break;
        }
    if (ti < 0)
        return refuse("NOUNITAT");
    Unit *tgt = &units[ti];

    int same_seat = (strcmp(tgt->seat, me->seat) == 0);
    if ((skill->is_heal && !same_seat) || (!skill->is_heal && same_seat))
        return refuse("FRIENDLY");

    if (me->mp < skill->cost_mp)
        return refuse("NOMANA");

    int have_cd = 0;
    int cd_until = cooldown_until(cds, ncds, unit_name, skill_name, &have_cd);
    if (have_cd && current_turn < cd_until)
        return refuse("COOLDOWN");

    /* waitcast patch start: wait gate last, after COOLDOWN (see header) */
    int charged = 0;
    if (skill->wait_base > 0) {
        long gap = (long)skill->req_level - (long)me->level;
        long eff_wait = (long)skill->wait_base +
                        (gap > 0 ? gap * (long)wait_per_lv : 0);
        int pi = pending_find(pends, npends, unit_name, skill_name);
        if (pi < 0) {
            printf("CASTSTART | %s | %s | wait=%ld | ready_turn=%ld\n",
                   unit_name, skill_name, eff_wait,
                   (long)current_turn + eff_wait);
            free(cds);
            free(pends);
            free(soul_starts);
            free(units);
            free(sheets);
            free(skills);
            return 0;
        }
        long ready = (long)pends[pi].start_turn + eff_wait;
        if ((long)current_turn < ready) {
            printf("REFUSE | NOTREADY | ready=%ld\n", ready);
            return 3;
        }
        if ((long)current_turn > ready + (long)wait_late_window) {
            printf("REFUSE | STALE | ready=%ld\n", ready);
            return 3;
        }
        charged = 1;
    }
    /* waitcast patch end */

    printf("OK | %s casts %s on %s | power=%d | mp_after=%d",
           unit_name, skill_name, tgt->name, skill->power,
           me->mp - skill->cost_mp);
    /* waitcast patch start: exact suffixes -- charged, then crime */
    if (charged)
        printf(" | charged=1");
    if (skill->crime_pts > 0)
        printf(" | crime=%d", skill->crime_pts);
    /* waitcast patch end */
    printf("\n");

    free(pends);
    free(soul_starts);
    free(cds);
    free(units);
    free(sheets);
    free(skills);
    return 0;
}
