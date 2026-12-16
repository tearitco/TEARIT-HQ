/*
 * chim_act_op -- validate one Chimochio act (defend / diplomacy)
 * against rules+ledger. Validate-only: appends nothing.
 *
 * Usage: chim_act_op <rules.pdl> <ledger.pdl> defend <unit>
 *        chim_act_op <rules.pdl> <ledger.pdl> diplo <unit> <tx> <ty>
 *                      <enemy|friend>
 *
 * GAME CONVENTION (TSOTS Secrets design extract section 7, EV58
 * Sol spell table, 2026-12-15): "defend 50% evade else half;
 * diplomacy -3 enemy/+2 friendly loyalty". The 50%-evade/half
 * damage split is NOT modelled here: v1 DEFEND (per
 * chim_capture2_op) is an absolute block until the defender's
 * next TURN opening, and chim_capture2_op's DEFENDED refusal is
 * the consumer (see its header). Diplomacy numbers live in the
 * RULE row below (TO-TEST; EV58 values -3/+2 are the proposal).
 * This op only validates and prints the outcome; the caller
 * (chim_play_op defend/diplo verbs) appends the ledger rows.
 *
 * Parsing approach copied from chim_skill_op.c / chim_capture2_op.c
 * (trim / split_fields on '|' / parse_int / parse_kv_int /
 * parse_pair / first-match RULE lookup / refuse() / die2() exit-2).
 *
 * Rules file rows (pipe-separated, fields trimmed):
 *   RULE | diplo | cost_mp=<n> | cd=<n> | range=<n> |
 *        enemy_delta=<n> | friend_delta=<n>
 *        (fields exactly in this order, nf=7; a diplo row in any
 *        other shape is malformed: stderr, exit 2. cost/cd/range
 *        must be >= 0; deltas may be negative. Missing row is NOT
 *        malformed: diplo then refuses NORULE. First row wins.)
 *   RULE | mp_max   | <sheet> | <n>
 *   RULE | mp_start | <sheet> | <n>   (optional; default mp_max)
 *   RULE | mp_regen | <n>             (global; default 0, first wins)
 *   RULE | skill | <name> | cost_mp=<n> | ...  (lenient: only the
 *        cost_mp= token is read, first per name, to mirror
 *        chim_skill_op's SKILL-row MP deduction for non-diplo
 *        skills already in a ledger; malformed skill rows are
 *        ignored here -- chim_skill_op owns that validation)
 * (other RULE kinds are ignored here)
 *
 * Ledger rows (pipe-separated, fields trimmed):
 *   SEAT    | P<n> | <quadrant> | <kind> | <name>
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN    | <n> | P<n> [| <t_ms>]     (trailing fields accepted, >=3)
 *   MOVE    | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...>
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>   (target is DEAD)
 *   SKILL   | <unit> | <skill> | target | <x>,<y> | mp_after | <n> |
 *           cd_until | <turn>
 *   EFFECT  | <unit> | <kind> | <hp_delta> | <mp_delta> | <buff> |
 *           <turns_left>
 *   DEFEND  | <unit>
 *   PASS    | P<n>
 *
 * Derivation (replay in file order; MP part copied minimally
 * from chim_skill_op -- see its header for the full statement):
 *   unit position = target of its last MOVE row, else its SPAWN
 *   dead units    = units named as CAPTURE target (field 4)
 *   current seat+counter = last TURN row (seat field, n field)
 *   MP at SPAWN   = mp_start if the sheet has one, else mp_max,
 *                   else 0.
 *   On a TURN row for seat S, every spawned unit of S gains
 *     mp_regen MP (capped at mp_max) -- EXCEPT at the first TURN
 *     row of its seat seen since its SPAWN (mp_start is defined
 *     as the unit's MP at the opening of its first seat turn).
 *   On a SKILL row: if the skill has a RULE cost here (the diplo
 *     RULE for skill=diplo, else a lenient skill cost_mp= row),
 *     deduct that cost from the caster's MP; otherwise take
 *     mp_after from the row. NOTE (quirk mirrored exactly from
 *     chim_skill_op): a diplo SKILL row therefore deducts the
 *     current diplo cost_mp even if its mp_after field disagrees.
 *     Cooldown-until for (unit,skill) is set from cd_until.
 *   On an EFFECT row: add mp_delta to the unit's MP, upper-
 *     clamped to mp_max (no lower clamp). QUIRK, deliberate per
 *     task: this applies to ALL kinds including kind=loyalty,
 *     whose mp_delta field carries a LOYALTY delta for
 *     chim_capture2_op -- so a loyalty EFFECT also shifts the
 *     target's derived MP here, exactly as chim_skill_op would.
 *     HP is not derived (no act check needs it).
 *   defended      = a unit named by a DEFEND row stays defended
 *                   until the next TURN row for its own seat
 *                   after that DEFEND row (which clears it) --
 *                   chim_capture2_op semantics.
 *
 * Checks, in order (first failure wins; prints "REFUSE | <CODE>",
 * exit 3):
 *   defend:
 *     NOUNIT   unit has no SPAWN row
 *     DEAD     unit is a CAPTURE target
 *     NOTURN   unit seat != current seat (incl. no TURN row)
 *     DEFENDED unit already defended (DEFEND since its seat's
 *              last TURN opening)
 *     Success: "OK | <unit> defends | until_turn=<counter>"
 *              (counter = current turn counter, i.e. the n field
 *              of the last TURN row). Caller appends
 *              "DEFEND | <unit>".
 *   diplo:
 *     NOUNIT   caster has no SPAWN row
 *     DEAD     caster is a CAPTURE target
 *     NOTURN   caster seat != current seat (incl. no TURN row)
 *     NORULE   no RULE | diplo | ... row
 *     NORANGE  Manhattan(caster -> (tx,ty)) > diplo range
 *     NOUNITAT no spawned, living unit at (tx,ty)
 *     FRIENDLY enemy mode: target seat == caster seat; or
 *              friend mode: target seat != caster seat
 *     NOMANA   derived MP < diplo cost_mp
 *     COOLDOWN current turn counter < cd_until for (unit,diplo)
 *              from SKILL rows with skill=diplo
 *     Success: "OK | <unit> diplomacy on <target> |
 *              loyalty_delta=<signed> | mp_after=<n>".
 *              Caller appends
 *              "SKILL | <unit> | diplo | target | <x>,<y> |
 *               mp_after | <m> | cd_until | <turn+cd>" AND
 *              "EFFECT | <target> | loyalty | 0 | <delta> |
 *               none | 0" (capture2 loyalty field form: the
 *              EFFECT mp_delta field carries loyalty delta).
 *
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
    int mp;
    int own_turns_seen;    /* TURN rows of own seat since SPAWN */
    int defended;
} Unit;

typedef struct {
    char sheet[NAME_CAP];
    int mp_max, mp_start;
    int has_mp_max, has_mp_start;
} SheetRule;

typedef struct {
    int cost_mp, cd, range, enemy_delta, friend_delta;
    int have;
} DiploRule;

typedef struct {
    char name[NAME_CAP];
    int cost_mp;
} SkillCost;

typedef struct {
    char unit[NAME_CAP];
    char skill[NAME_CAP];
    int until;
} Cooldown;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_act_op: %s: %s\n", path, msg);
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

static int skill_cost_find(const SkillCost *arr, size_t n, const char *name,
                           int *out)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0) {
            *out = arr[i].cost_mp;
            return 1;
        }
    return 0;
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

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr,
                "usage: chim_act_op <rules.pdl> <ledger.pdl> "
                "defend <unit>\n"
                "       chim_act_op <rules.pdl> <ledger.pdl> "
                "diplo <unit> <tx> <ty> <enemy|friend>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];
    int is_defend, is_diplo = 0, mode_enemy = 0;
    const char *unit_name = NULL;
    int tx = 0, ty = 0;
    if (strcmp(verb, "defend") == 0) {
        if (argc != 5) {
            fprintf(stderr,
                    "usage: chim_act_op <rules.pdl> <ledger.pdl> "
                    "defend <unit>\n");
            return 2;
        }
        is_defend = 1;
        unit_name = argv[4];
    } else if (strcmp(verb, "diplo") == 0) {
        if (argc != 8) {
            fprintf(stderr,
                    "usage: chim_act_op <rules.pdl> <ledger.pdl> "
                    "diplo <unit> <tx> <ty> <enemy|friend>\n");
            return 2;
        }
        is_defend = 0;
        is_diplo = 1;
        unit_name = argv[4];
        if (!parse_int(argv[5], &tx) || !parse_int(argv[6], &ty)) {
            fprintf(stderr, "chim_act_op: bad target coordinates: %s %s\n",
                    argv[5], argv[6]);
            return 2;
        }
        if (strcmp(argv[7], "enemy") == 0)
            mode_enemy = 1;
        else if (strcmp(argv[7], "friend") == 0)
            mode_enemy = 0;
        else {
            fprintf(stderr,
                    "chim_act_op: bad diplo mode '%s' (want enemy|friend)\n",
                    argv[7]);
            return 2;
        }
    } else {
        fprintf(stderr,
                "chim_act_op: bad verb '%s' (want defend|diplo)\n", verb);
        return 2;
    }
    (void)is_diplo;

    char line[LINE_CAP];

    /* --- rules.pdl: diplo / mp_max / mp_start / mp_regen (+ lenient skill costs) --- */
    DiploRule diplo;
    memset(&diplo, 0, sizeof diplo);
    SheetRule *sheets = NULL;
    size_t nsheets = 0, sheetcap = 0;
    SkillCost *skillcosts = NULL;
    size_t nskillcosts = 0, skillcostcap = 0;
    int mp_regen = 0, have_regen = 0;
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
        if (strcmp(fields[1], "diplo") == 0) {
            DiploRule cand;
            memset(&cand, 0, sizeof cand);
            if (nf != 7 ||
                !parse_kv_int(fields[2], "cost_mp=", &cand.cost_mp) ||
                !parse_kv_int(fields[3], "cd=", &cand.cd) ||
                !parse_kv_int(fields[4], "range=", &cand.range) ||
                !parse_kv_int(fields[5], "enemy_delta=", &cand.enemy_delta) ||
                !parse_kv_int(fields[6], "friend_delta=", &cand.friend_delta) ||
                cand.cost_mp < 0 || cand.cd < 0 || cand.range < 0) {
                fprintf(stderr, "%s:%ld: bad diplo RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            if (!diplo.have) {   /* first match wins; later rows still validated */
                cand.have = 1;
                diplo = cand;
            }
        } else if (strcmp(fields[1], "skill") == 0) {
            /* Lenient (see header): record first parseable cost_mp=. */
            int c;
            if (nf >= 4 && parse_kv_int(fields[3], "cost_mp=", &c) &&
                !skill_cost_find(skillcosts, nskillcosts, fields[2], &c)) {
                /* re-parse into the stored slot below */
                if (nskillcosts == skillcostcap) {
                    skillcostcap = skillcostcap ? skillcostcap * 2 : 16;
                    skillcosts = xrealloc(skillcosts,
                                          skillcostcap * sizeof *skillcosts,
                                          rules_path);
                }
                snprintf(skillcosts[nskillcosts].name,
                         sizeof skillcosts[nskillcosts].name, "%s", fields[2]);
                skillcosts[nskillcosts].cost_mp = c;
                nskillcosts++;
            }
        } else if (strcmp(fields[1], "mp_max") == 0 ||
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
            } else {
                r->mp_start = v;
                r->has_mp_start = 1;
            }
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
        /* other RULE kinds (move_points, attack, hp_max, ...) ignored */
    }
    fclose(f);

    /* --- ledger.pdl: replay in file order (see header derivation) --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    Cooldown *cds = NULL;
    size_t ncds = 0, cdcap = 0;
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
            const SheetRule *sr = sheet_find(sheets, nsheets, u->sheet);
            u->mp = (sr && sr->has_mp_start) ? sr->mp_start
                    : (sr && sr->has_mp_max) ? sr->mp_max : 0;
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
            /* Own-turn opening: MP regen (not first own turn) and
             * this seat's DEFEND clears (capture2 semantics). */
            for (size_t i = 0; i < nunits; i++) {
                Unit *u = &units[i];
                if (!u->has_spawn || strcmp(u->seat, fields[2]) != 0)
                    continue;
                u->defended = 0;
                u->own_turns_seen++;
                if (u->own_turns_seen >= 2 && mp_regen != 0) {
                    u->mp += mp_regen;
                    const SheetRule *sr = sheet_find(sheets, nsheets,
                                                     u->sheet);
                    if (sr && sr->has_mp_max && u->mp > sr->mp_max)
                        u->mp = sr->mp_max;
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
            int cost;
            if (strcmp(fields[2], "diplo") == 0 && diplo.have)
                units[idx].mp -= diplo.cost_mp;
            else if (skill_cost_find(skillcosts, nskillcosts, fields[2],
                                     &cost))
                units[idx].mp -= cost;
            else
                units[idx].mp = mp_after;
            cooldown_set(&cds, &ncds, &cdcap, fields[1], fields[2],
                         cd_until);
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            int hp_delta, mp_delta, turns_left;
            if (nf < 7 || !parse_int(fields[3], &hp_delta) ||
                !parse_int(fields[4], &mp_delta) ||
                !parse_int(fields[6], &turns_left)) {
                fprintf(stderr, "%s:%ld: bad EFFECT row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)hp_delta;   /* HP not derived here (see header) */
            (void)turns_left; /* buff duration: no v1 behaviour */
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            /* Quirk (see header): mp_delta applies for ALL kinds,
             * incl. kind=loyalty whose field carries loyalty. */
            u->mp += mp_delta;
            const SheetRule *sr = sheet_find(sheets, nsheets, u->sheet);
            if (sr && sr->has_mp_max && u->mp > sr->mp_max)
                u->mp = sr->mp_max;
        } else if (strcmp(fields[0], "DEFEND") == 0) {
            if (nf < 2) {
                fprintf(stderr, "%s:%ld: bad DEFEND row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].defended = 1;
        }
        /* SEAT and PASS rows carry no state needed here. */
    }
    fclose(f);

    /* --- checks common to both verbs, in order --- */
    int mi = unit_find(units, nunits, unit_name);
    if (mi < 0 || !units[mi].has_spawn)
        return refuse("NOUNIT");
    Unit *me = &units[mi];

    if (me->dead)
        return refuse("DEAD");

    if (!have_turn || strcmp(me->seat, current_seat) != 0)
        return refuse("NOTURN");

    if (is_defend) {
        if (me->defended)
            return refuse("DEFENDED");
        printf("OK | %s defends | until_turn=%d\n",
               unit_name, current_turn);
        free(cds);
        free(units);
        free(sheets);
        free(skillcosts);
        return 0;
    }

    /* diplo */
    if (!diplo.have)
        return refuse("NORULE");

    long dx = (long)me->x - (long)tx;
    long dy = (long)me->y - (long)ty;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dx + dy > diplo.range)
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
    if ((mode_enemy && same_seat) || (!mode_enemy && !same_seat))
        return refuse("FRIENDLY");

    if (me->mp < diplo.cost_mp)
        return refuse("NOMANA");

    int have_cd = 0;
    int cd_until = cooldown_until(cds, ncds, unit_name, "diplo", &have_cd);
    if (have_cd && current_turn < cd_until)
        return refuse("COOLDOWN");

    int delta = mode_enemy ? diplo.enemy_delta : diplo.friend_delta;
    printf("OK | %s diplomacy on %s | loyalty_delta=%+d | mp_after=%d\n",
           unit_name, tgt->name, delta, me->mp - diplo.cost_mp);

    free(cds);
    free(units);
    free(sheets);
    free(skillcosts);
    return 0;
}
