/*
 * chim_monster_op -- Chimochio evolve + type-wheel checks (catalogue s.4).
 *
 * Usage:
 *   chim_monster_op <rules.pdl> <ledger.pdl> evolve <unit>
 *   chim_monster_op <rules.pdl> <ledger.pdl> type <attacker-sheet> <defender-sheet>
 *
 * Parsing approach copied from @.apps/chimochio/ops/chim_capture_op.c
 * (trim / split_fields on '|' / parse_int / parse_pair / first-match
 * RULE lookup / refuse() / die2() exit-2 errors).
 *
 * GAME CONVENTION: type-wheel / evolution thresholds are catalogue TO-TEST
 * proposals (2026-12-15); numbers live in RULE rows, never in code.
 * This op only validates/looks up; it appends nothing. On an OK evolve
 * the caller appends the EVOLVE row.
 *
 * Rules rows:
 *   RULE | evo        | <from-sheet> | <to-sheet> | <xp_threshold>
 *   RULE | type_wheel | <atk-type>   | <def-type> | <permille>
 *   RULE | unit_type  | <sheet>      | <typename>
 * (other RULE kinds are ignored here)
 *
 * Ledger rows (pipe-separated, fields trimmed):
 *   SEAT    | P<n> | <quadrant> | <kind> | <name>
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN    | <n> | P<n>
 *   MOVE    | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...>
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>
 *   SKILL   | <...>
 *   EFFECT  | <unit> | <kind> | <hp_delta> | <mp_delta> | <buff> | <turns>
 *   XP      | <unit> | <source-ref> | +<n> | total | <n>
 *   EVOLVE  | <unit> | <old-sheet> | <new-sheet> | xp_spent | <n>
 *
 * Derivation (replay, file order):
 *   unit sheet = new-sheet of its last EVOLVE row, else its SPAWN sheet
 *   XP balance = sum of XP-row gains (field 4, "+<n>") for the unit
 *              - sum of xp_spent (field 6) of its EVOLVE rows
 *   dead units = units named as CAPTURE target (field 4) in any
 *                CAPTURE row in the ledger
 *
 * Verb "evolve", checks in order (first failure wins):
 *   prints "REFUSE | <CODE>", exit 3:
 *   NOUNIT       no SPAWN row for <unit>
 *   DEAD         unit named as a CAPTURE target
 *   NORULE       no "RULE | evo | <unit current sheet> | ..." row
 *   INSUFFICIENT XP balance < threshold for that evo row
 * Success: prints "OK | <unit> evolves <old> -> <new> | xp=<balance> |
 *           cost=<threshold>", exit 0. Appends nothing.
 *
 * Verb "type": looks up unit_type for both sheets (missing either ->
 *   "REFUSE | NORULE", exit 3); then the type_wheel row for
 *   (attacker type, defender type): absent means neutral 1000.
 *   Prints "TYPE | <atk-sheet> | <def-sheet> | permille=<n>", exit 0.
 *   (The ledger argument is accepted for a uniform signature but is
 *    not needed for this lookup.)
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
    char sheet[NAME_CAP];   /* current sheet: SPAWN, then last EVOLVE wins */
    int has_spawn;
    int has_evolve;
    long xp_balance;        /* cumulative XP gains - EVOLVE xp_spent */
} Unit;

typedef struct {
    char from[NAME_CAP];    /* evo: from-sheet; type_wheel: atk-type; unit_type: sheet */
    char to[NAME_CAP];      /* evo: to-sheet;   type_wheel: def-type; unit_type: typename */
    int value;              /* evo: threshold;  type_wheel: permille */
    int kind;               /* 0 = evo, 1 = type_wheel, 2 = unit_type */
} Rule;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_monster_op: %s: %s\n", path, msg);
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

/* Un-dead: drop every list entry named <name> (REVIVE row). A later
 * CAPTURE appends it again, so file order still decides. */
static void dead_clear(char (*dead)[NAME_CAP], size_t *ndead, const char *name)
{
    size_t w = 0;
    for (size_t i = 0; i < *ndead; i++) {
        if (strcmp(dead[i], name) == 0)
            continue;
        if (w != i)
            memcpy(dead[w], dead[i], NAME_CAP);
        w++;
    }
    *ndead = w;
}

static int unit_find(const Unit *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (int)i;
    return -1;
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
                "usage: chim_monster_op <rules.pdl> <ledger.pdl> evolve <unit>\n"
                "       chim_monster_op <rules.pdl> <ledger.pdl> type "
                "<attacker-sheet> <defender-sheet>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];
    int is_evolve, is_type;
    if (strcmp(verb, "evolve") == 0 && argc == 5) {
        is_evolve = 1;
        is_type = 0;
    } else if (strcmp(verb, "type") == 0 && argc == 6) {
        is_evolve = 0;
        is_type = 1;
    } else {
        fprintf(stderr,
                "usage: chim_monster_op <rules.pdl> <ledger.pdl> evolve <unit>\n"
                "       chim_monster_op <rules.pdl> <ledger.pdl> type "
                "<attacker-sheet> <defender-sheet>\n");
        return 2;
    }
    (void)is_type;

    char line[LINE_CAP];

    /* --- rules.pdl: RULE | evo|type_wheel|unit_type | ... --- */
    Rule *rules = NULL;
    size_t nrules = 0, rulecap = 0;
    FILE *f = open_path(rules_path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || strcmp(fields[0], "RULE") != 0)
            continue;
        int kind = -1;
        if (nf == 5 && strcmp(fields[1], "evo") == 0)
            kind = 0;
        else if (nf == 5 && strcmp(fields[1], "type_wheel") == 0)
            kind = 1;
        else if (nf == 4 && strcmp(fields[1], "unit_type") == 0)
            kind = 2;
        if (kind < 0)
            continue;
        int v = 0;
        if (kind != 2 && !parse_int(fields[4], &v)) {
            fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                    rules_path, lineno, fields[1], fields[4]);
            return 2;
        }
        if (nrules == rulecap) {
            rulecap = rulecap ? rulecap * 2 : 16;
            rules = xrealloc(rules, rulecap * sizeof *rules, rules_path);
        }
        snprintf(rules[nrules].from, sizeof rules[nrules].from, "%s", fields[2]);
        snprintf(rules[nrules].to, sizeof rules[nrules].to, "%s", fields[3]);
        rules[nrules].value = v;
        rules[nrules].kind = kind;
        nrules++;
    }
    fclose(f);

    if (!is_evolve) {
        /* --- verb "type": unit_type for both sheets, then wheel --- */
        const char *atk_sheet = argv[4];
        const char *def_sheet = argv[5];
        const char *atk_type = NULL;
        const char *def_type = NULL;
        for (size_t i = 0; i < nrules; i++) {
            if (rules[i].kind != 2)
                continue;
            if (!atk_type && strcmp(rules[i].from, atk_sheet) == 0)
                atk_type = rules[i].to;
            if (!def_type && strcmp(rules[i].from, def_sheet) == 0)
                def_type = rules[i].to;
        }
        if (!atk_type || !def_type) {
            free(rules);
            return refuse("NORULE");
        }
        int permille = 1000;
        for (size_t i = 0; i < nrules; i++) {
            if (rules[i].kind == 1 &&
                strcmp(rules[i].from, atk_type) == 0 &&
                strcmp(rules[i].to, def_type) == 0) {
                permille = rules[i].value;
                break;
            }
        }
        printf("TYPE | %s | %s | permille=%d\n",
               atk_sheet, def_sheet, permille);
        free(rules);
        return 0;
    }

    /* --- verb "evolve": replay ledger for sheet / XP balance / dead --- */
    const char *unit_name = argv[4];
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    char (*dead)[NAME_CAP] = NULL;
    size_t ndead = 0, deadcap = 0;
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
            (void)sx; (void)sy;
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            if (!u->has_evolve)
                snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->has_spawn = 1;
        } else if (strcmp(fields[0], "XP") == 0) {
            int gain;
            if (nf < 4 || !parse_int(fields[3], &gain)) {
                fprintf(stderr, "%s:%ld: bad XP row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].xp_balance += gain;
        } else if (strcmp(fields[0], "EVOLVE") == 0) {
            int spent;
            if (nf < 6 || !parse_int(fields[5], &spent)) {
                fprintf(stderr, "%s:%ld: bad EVOLVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            /* last EVOLVE wins for the current sheet; xp_spent is spent */
            snprintf(units[idx].sheet, sizeof units[idx].sheet, "%s", fields[3]);
            units[idx].has_evolve = 1;
            units[idx].xp_balance -= spent;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy)) {
                fprintf(stderr, "%s:%ld: bad CAPTURE row\n",
                        ledger_path, lineno);
                return 2;
            }
            (void)cx; (void)cy;
            if (ndead == deadcap) {
                deadcap = deadcap ? deadcap * 2 : 16;
                dead = xrealloc(dead, deadcap * sizeof *dead, ledger_path);
            }
            snprintf(dead[ndead], sizeof dead[ndead], "%s", fields[3]);
            ndead++;
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3]) {
                fprintf(stderr, "%s:%ld: bad REVIVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            dead_clear(dead, &ndead, fields[1]);
        }
        /* SEAT, TURN, MOVE, SKILL, EFFECT and PASS rows carry no state
         * needed here. */
    }
    fclose(f);

    /* --- evolve checks, in the specified order; first failure wins --- */
    int ui = unit_find(units, nunits, unit_name);
    if (ui < 0 || !units[ui].has_spawn)
        return refuse("NOUNIT");
    Unit *u = &units[ui];

    for (size_t i = 0; i < ndead; i++)
        if (strcmp(dead[i], unit_name) == 0)
            return refuse("DEAD");

    const Rule *evo = NULL;
    for (size_t i = 0; i < nrules; i++) {
        if (rules[i].kind == 0 && strcmp(rules[i].from, u->sheet) == 0) {
            evo = &rules[i];
            break;
        }
    }
    if (!evo)
        return refuse("NORULE");

    if (u->xp_balance < evo->value)
        return refuse("INSUFFICIENT");

    printf("OK | %s evolves %s -> %s | xp=%ld | cost=%d\n",
           unit_name, u->sheet, evo->to, u->xp_balance, evo->value);

    free(dead);
    free(units);
    free(rules);
    return 0;
}
