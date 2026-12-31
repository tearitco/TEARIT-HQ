/*
 * chim_capture_op -- validate one Chimochio capture against rules+ledger.
 *
 * Usage: chim_capture_op <rules.pdl> <ledger.pdl> <attacker> <target>
 *
 * GAME CONVENTION (design draft section 5): a real process here would
 * be subjugation/destruction of a body; chess-like instant removal by
 * adjacency is a game convention (OD-8). This op only validates; it
 * appends nothing. On success the caller appends the CAPTURE row.
 *
 * Parsing approach copied from @.apps/chimochio/ops/chim_move_op.c
 * (trim / split_fields on '|' / parse_int / parse_pair / first-match
 * RULE lookup / refuse() / die2() exit-2 errors).
 *
 * Rules file rows:  RULE | attack  | <sheet> | <n>
 *                   RULE | defence | <sheet> | <n>
 * PER-UNIT OVERRIDE (chim_pieces_op apply shadow file): the same rows may
 * be keyed by the UNIT NAME instead of the sheet,
 *   RULE | attack  | <unit> | <n>      RULE | defence | <unit> | <n>
 * Lookup is first by unit name (exact first match), then, only if no
 * name row exists, by sheet (legacy). A shadow rules file placed FIRST
 * therefore overrides the sheet number for that one unit. A unit name
 * identical to some sheet name is ambiguous: the name pass wins.
 * (other RULE kinds, e.g. move_points, are ignored here)
 *
 * Ledger rows (pipe-separated, fields trimmed):
 *   SEAT    | P<n> | <quadrant> | <kind> | <name>
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN    | <n> | P<n>
 *   MOVE    | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...>
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>
 *   PASS    | P<n>
 *
 * Derivation (replay, last row wins):
 *   unit position = target of its last MOVE row, else its SPAWN
 *   dead units    = units named as CAPTURE target (field 4) in any
 *                   CAPTURE row in the ledger
 *   current seat  = seat of the last TURN row
 * A unit is "in the ledger" only if it has a SPAWN row (a MOVE-only
 * name has no seat/sheet to judge by, so it is NOUNIT here).
 *
 * Checks, in order (first failure wins; prints "REFUSE | <CODE>", exit 3):
 *   NOUNIT   attacker or target not in ledger (no SPAWN row)
 *   DEAD     attacker or target already named as a CAPTURE target
 *   NOTURN   attacker seat != current seat (incl. no TURN row at all)
 *   FRIENDLY target seat == attacker seat (checked after NOTURN)
 *   NORULE   no RULE | attack | <attacker sheet> row, or no
 *            RULE | defence | <target sheet> row
 *   NORANGE  Manhattan distance between derived positions != 1
 *   WEAK     attack <= defence
 *   DEFENDED target has a DEFEND row since its own seat's last TURN and
 *            RULE | defend_blocks_capture is 1 (checked last: a WEAK
 *            attack still falls through to the loyalty path)
 *
 * Success: prints "OK | <attacker> takes <target> | atk=<n> | def=<n>",
 * exit 0.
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
    int x, y;          /* derived current position */
    int has_spawn;
    int has_move;
    int defended;      /* DEFEND since this seat's last TURN opening */
} Unit;

typedef struct {
    char sheet[NAME_CAP];
    int is_attack;     /* 1 = attack, 0 = defence */
    int value;
} Rule;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_capture_op: %s: %s\n", path, msg);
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

/* First matching RULE of this kind keyed by the unit NAME wins; else the
 * first keyed by its SHEET (legacy). See the header's PER-UNIT OVERRIDE. */
static int rule_find(const Rule *rules, size_t n, int is_attack,
                     const char *unit, const char *sheet, int *out)
{
    for (size_t i = 0; i < n; i++)
        if (rules[i].is_attack == is_attack &&
            strcmp(rules[i].sheet, unit) == 0) {
            *out = rules[i].value;
            return 1;
        }
    for (size_t i = 0; i < n; i++)
        if (rules[i].is_attack == is_attack &&
            strcmp(rules[i].sheet, sheet) == 0) {
            *out = rules[i].value;
            return 1;
        }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 5) {
        fprintf(stderr,
                "usage: chim_capture_op <rules.pdl> <ledger.pdl> "
                "<attacker> <target>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *attacker_name = argv[3];
    const char *target_name = argv[4];

    char line[LINE_CAP];

    /* --- rules.pdl: RULE | attack|defence | <sheet> | <n> --- */
    Rule *rules = NULL;
    size_t nrules = 0, rulecap = 0;
    int defend_blocks = 0;   /* RULE | defend_blocks_capture | <0 or 1>; no row = 0 (old fixtures unchanged) */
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
        if (nf == 3 && strcmp(fields[1], "defend_blocks_capture") == 0) {
            if (!parse_int(fields[2], &defend_blocks)) {
                fprintf(stderr, "%s:%ld: bad defend_blocks_capture\n",
                        rules_path, lineno);
                return 2;
            }
        }
        if (nf == 4 &&
            (strcmp(fields[1], "attack") == 0 ||
             strcmp(fields[1], "defence") == 0)) {
            int v;
            if (!parse_int(fields[3], &v)) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1], fields[3]);
                return 2;
            }
            if (nrules == rulecap) {
                rulecap = rulecap ? rulecap * 2 : 16;
                rules = xrealloc(rules, rulecap * sizeof *rules,
                                 rules_path);
            }
            snprintf(rules[nrules].sheet, sizeof rules[nrules].sheet,
                     "%s", fields[2]);
            rules[nrules].is_attack = (strcmp(fields[1], "attack") == 0);
            rules[nrules].value = v;
            nrules++;
        }
    }
    fclose(f);

    /* --- ledger.pdl: SPAWN defines units; last MOVE/TURN wins;
     *     CAPTURE targets are dead (names kept even if the unit is
     *     otherwise unknown) --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    char (*dead)[NAME_CAP] = NULL;
    size_t ndead = 0, deadcap = 0;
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
                !parse_int(fields[6], &sy)) {
                fprintf(stderr, "%s:%ld: bad SPAWN row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1]);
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
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1)) {
                fprintf(stderr, "%s:%ld: bad MOVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1]);
            units[idx].x = x1;
            units[idx].y = y1;
            units[idx].has_move = 1;
        } else if (strcmp(fields[0], "DEFEND") == 0) {
            if (nf >= 2) {
                int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                           fields[1]);
                units[idx].defended = 1;
            }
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
                dead = xrealloc(dead, deadcap * sizeof *dead,
                                ledger_path);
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
        } else if (strcmp(fields[0], "TURN") == 0) {
            if (nf < 3) {
                fprintf(stderr, "%s:%ld: bad TURN row\n",
                        ledger_path, lineno);
                return 2;
            }
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            have_turn = 1;
            /* a seat's TURN opening clears DEFEND for its own units */
            for (size_t i = 0; i < nunits; i++)
                if (strcmp(units[i].seat, current_seat) == 0)
                    units[i].defended = 0;
        }
        /* SEAT and PASS rows carry no state needed here. */
    }
    fclose(f);

    /* --- checks, in the specified order; first failure wins --- */
    int ai = unit_find(units, nunits, attacker_name);
    int ti = unit_find(units, nunits, target_name);
    if (ai < 0 || ti < 0 ||
        !units[ai].has_spawn || !units[ti].has_spawn)
        return refuse("NOUNIT");
    Unit *atk = &units[ai];
    Unit *tgt = &units[ti];

    for (size_t i = 0; i < ndead; i++)
        if (strcmp(dead[i], attacker_name) == 0 ||
            strcmp(dead[i], target_name) == 0)
            return refuse("DEAD");

    if (!have_turn || strcmp(atk->seat, current_seat) != 0)
        return refuse("NOTURN");

    if (strcmp(tgt->seat, atk->seat) == 0)
        return refuse("FRIENDLY");

    int attack = 0, defence = 0;
    int have_attack = rule_find(rules, nrules, 1, atk->name, atk->sheet,
                                &attack);
    int have_defence = rule_find(rules, nrules, 0, tgt->name, tgt->sheet,
                                 &defence);
    if (!have_attack || !have_defence)
        return refuse("NORULE");

    long dx = (long)atk->x - (long)tgt->x;
    long dy = (long)atk->y - (long)tgt->y;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dx + dy != 1)
        return refuse("NORANGE");

    if (attack <= defence)
        return refuse("WEAK");

    if (defend_blocks && tgt->defended)
        return refuse("DEFENDED");

    printf("OK | %s takes %s | atk=%d | def=%d\n",
           attacker_name, target_name, attack, defence);

    free(dead);
    free(units);
    free(rules);
    return 0;
}
