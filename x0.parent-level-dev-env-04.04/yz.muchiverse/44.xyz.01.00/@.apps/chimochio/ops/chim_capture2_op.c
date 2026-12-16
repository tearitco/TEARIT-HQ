/*
 * chim_capture2_op -- validate one Chimochio capture/hit against
 * rules+ledger, in `loyalty` or `damage` mode.
 *
 * Usage: chim_capture2_op <rules.pdl> <ledger.pdl> <attacker> <target> <mode>
 *        mode = loyalty | damage
 *
 * GAME CONVENTION (TSOTS Secrets design extract sections 1 and 7,
 * 2026-12-15): Classical capture is LOYALTY-based ("If loyalty below
 * 1 u can capture peice" after diplomacy deals -3 enemy loyalty;
 * clone at loyalty<30% swaps to clown), while KO/death are HP-based
 * (KO at <10% HP: can't move, revivable; dead at <=0% HP + crime
 * penalty). This op only validates and prints the outcome; it
 * appends nothing. The caller appends the resulting ledger row.
 *
 * Parsing approach copied from @.apps/chimochio/ops/chim_capture_op.c
 * and chim_skill_op.c (trim / split_fields on '|' / parse_int /
 * parse_pair / first-match RULE lookup / refuse() / die2() exit-2).
 * First matching RULE row wins, so a scratch rules file may prepend
 * a test row ahead of a copied live file to shadow it (fixtures do
 * exactly that; those rows are labelled SCRATCH-ONLY there).
 *
 * Rules file rows (pipe-separated, fields trimmed):
 *   RULE | attack            | <sheet> | <n>
 *   RULE | defence           | <sheet> | <n>
 *   RULE | hp_max            | <sheet> | <n>
 *   RULE | loyalty_start     | <sheet> | <n>      (per-sheet start)
 *   RULE | loyalty_start     | all     | <n>      (global fallback)
 *   RULE | capture_loyalty_max | <n>              (global; loyalty mode)
 * PER-UNIT OVERRIDE (chim_pieces_op apply shadow file): attack, defence,
 * hp_max and loyalty_start may also be keyed by the UNIT NAME,
 *   RULE | attack | <unit> | <n>        etc.
 * Lookup is first by unit name (exact first match), then by sheet
 * (legacy); for loyalty_start the order is unit, sheet, then `all`.
 * A shadow rules file placed FIRST therefore overrides those numbers
 * for one unit. A unit name identical to a sheet name is ambiguous:
 * the name pass wins.
 * (other RULE kinds, e.g. move_points, are ignored here)
 *
 * Ledger rows (pipe-separated, fields trimmed):
 *   SEAT    | P<n> | <quadrant> | <kind> | <name>
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   TURN    | <n> | P<n> [| <t_ms>]     (trailing fields accepted, >=3)
 *   MOVE    | <unit> | <x0>,<y0> | <x1>,<y1> | cost | <n> | path | <...>
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>
 *   DEFEND  | <unit>
 *   EFFECT  | <unit> | <kind> | <hp_delta> | <mp_delta> | <buff> |
 *           <turns_left>
 *   PASS    | P<n>
 *
 * Derivation (replay in file order):
 *   unit position = target of its last MOVE row, else its SPAWN
 *   current seat  = seat of the last TURN row
 *   dead units    = units named as CAPTURE target (field 4) in any
 *                   CAPTURE row in the ledger
 *   HP (raw)      = hp_max(<sheet>) + sum of EFFECT hp_delta for the
 *                   unit. RAW: no upper or lower clamp in derivation
 *                   (unlike chim_skill_op's upper clamp); KO/death
 *                   are computed from this raw value. All EFFECT
 *                   kinds contribute their hp_delta in v1 (a
 *                   `loyalty` EFFECT row is expected to carry
 *                   hp_delta 0, as in the fixtures).
 *   loyalty       = loyalty_start (per-sheet row if present, else
 *                   the `all` row; missing both = NORULE) + sum,
 *                   over EFFECT rows with kind=loyalty, of their
 *                   mp_delta field. NOTE the field repurposing:
 *                   for kind=loyalty rows the EFFECT mp_delta field
 *                   (field 5) carries the loyalty delta, NOT an MP
 *                   delta. Buff/turns_left are ignored in v1, so a
 *                   loyalty EFFECT applies permanently in replay.
 *   defended      = a unit named by a DEFEND row stays defended
 *                   until the next TURN row for its own seat after
 *                   that DEFEND row (which clears it). v1 DEFEND is
 *                   an absolute block (see DEFENDED below).
 *
 * Checks, in order (first failure wins; prints "REFUSE | <CODE>",
 * exit 3):
 *   NOUNIT   attacker or target has no SPAWN row
 *   DEAD     attacker or target is a CAPTURE target
 *   NOTURN   attacker seat != current seat (incl. no TURN row)
 *   FRIENDLY target seat == attacker seat
 *   NORULE   a rule needed by the chosen mode is missing:
 *              loyalty: target loyalty_start (sheet or `all`), or
 *                       the global capture_loyalty_max row;
 *              damage:  attack (attacker sheet), defence (target
 *                       sheet), or hp_max (target sheet).
 *            (Rules not needed by the mode are not required:
 *            hp_max/loyalty_start are "relevant" per mode.)
 *   NORANGE  Manhattan distance between derived positions != 1
 *   mode=loyalty:
 *     LOYALTY  target loyalty > capture_loyalty_max
 *     DEFENDED target is defended (would otherwise succeed)
 *     Success: "OK | <attacker> captures <target> | loyalty=<n> |
 *       max=<n>", exit 0.
 *   mode=damage:
 *     WEAK     attack <= defence
 *     DEFENDED target is defended (would otherwise succeed; v1
 *              absolute block -- no reduced-damage/shield variant)
 *     Else hp_after = target HP(raw) - (attack - defence), and:
 *       hp_after <= 0:
 *         "OK | <attacker> kills <target> | hp_after=<n> | crime=+1"
 *       hp_after in KO band (see note):
 *         "OK | <attacker> KO <target> | hp_after=<n> | revivable"
 *       otherwise:
 *         "OK | <attacker> hits <target> | hp_after=<n>"
 *     KO-band note: the design text says KO below 10% HP. Taken
 *     strictly (hp_after*10 < hp_max) with integer HP at
 *     hp_max=10 the KO band above the death line is EMPTY
 *     (hp_after=1 gives 10<10, false), yet the task fixture (d)
 *     requires hp_after=1, hp_max=10 -> KO revivable. v1 therefore
 *     uses the inclusive boundary hp_after*10 <= hp_max, so
 *     exactly-10%-but-alive is KO. Flagged here and in run.txt;
 *     change this one comparison if the owner wants strict <.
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
    long hp_delta_sum;     /* sum of EFFECT hp_delta, replay order */
    long loy_delta_sum;    /* mp_delta summed over kind=loyalty rows */
    int defended;
} Unit;

typedef struct {
    char kind[NAME_CAP];   /* attack | defence | hp_max | loyalty_start */
    char sheet[NAME_CAP];
    int value;
} Rule;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_capture2_op: %s: %s\n", path, msg);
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

/* First matching RULE of `kind` keyed by the unit NAME wins; else the
 * first keyed by `sheet` (legacy). See the header's PER-UNIT OVERRIDE. */
static int rule_find(const Rule *rules, size_t n, const char *kind,
                     const char *unit, const char *sheet, int *out)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(rules[i].kind, kind) == 0 &&
            strcmp(rules[i].sheet, unit) == 0) {
            *out = rules[i].value;
            return 1;
        }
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

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr,
                "usage: chim_capture2_op <rules.pdl> <ledger.pdl> "
                "<attacker> <target> <mode>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *attacker_name = argv[3];
    const char *target_name = argv[4];
    const char *mode = argv[5];
    int mode_loyalty;
    if (strcmp(mode, "loyalty") == 0)
        mode_loyalty = 1;
    else if (strcmp(mode, "damage") == 0)
        mode_loyalty = 0;
    else {
        fprintf(stderr,
                "chim_capture2_op: bad mode '%s' (want loyalty|damage)\n",
                mode);
        return 2;
    }

    char line[LINE_CAP];

    /* --- rules.pdl --- */
    Rule *rules = NULL;
    size_t nrules = 0, rulecap = 0;
    int capture_loyalty_max = 0, have_capture_max = 0;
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
        if (strcmp(fields[1], "attack") == 0 ||
            strcmp(fields[1], "defence") == 0 ||
            strcmp(fields[1], "hp_max") == 0 ||
            strcmp(fields[1], "loyalty_start") == 0) {
            int v;
            if (nf != 4 || !parse_int(fields[3], &v)) {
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
        } else if (strcmp(fields[1], "capture_loyalty_max") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v)) {
                fprintf(stderr, "%s:%ld: bad capture_loyalty_max "
                                "value '%s'\n",
                        rules_path, lineno, nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (!have_capture_max) {   /* first match wins */
                capture_loyalty_max = v;
                have_capture_max = 1;
            }
        }
        /* other RULE kinds (move_points, skill, ...) are ignored */
    }
    fclose(f);

    /* --- ledger.pdl: replay in file order (see header) --- */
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
            if (nf < 3) {   /* trailing fields (e.g. t_ms) accepted */
                fprintf(stderr, "%s:%ld: bad TURN row\n",
                        ledger_path, lineno);
                return 2;
            }
            snprintf(current_seat, sizeof current_seat, "%s", fields[2]);
            have_turn = 1;
            /* This seat's TURN opening clears DEFEND for its units. */
            for (size_t i = 0; i < nunits; i++)
                if (units[i].has_spawn &&
                    strcmp(units[i].seat, fields[2]) == 0)
                    units[i].defended = 0;
        } else if (strcmp(fields[0], "DEFEND") == 0) {
            if (nf < 2) {
                fprintf(stderr, "%s:%ld: bad DEFEND row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1]);
            units[idx].defended = 1;
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            int hp_delta, mp_delta;
            if (nf < 5 || !parse_int(fields[3], &hp_delta) ||
                !parse_int(fields[4], &mp_delta)) {
                fprintf(stderr, "%s:%ld: bad EFFECT row\n",
                        ledger_path, lineno);
                return 2;
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap,
                                       fields[1]);
            units[idx].hp_delta_sum += hp_delta;
            /* kind=loyalty: mp_delta field carries loyalty delta. */
            if (strcmp(fields[2], "loyalty") == 0)
                units[idx].loy_delta_sum += mp_delta;
        }
        /* SEAT and PASS rows carry no state needed here. */
    }
    fclose(f);

    /* --- checks common to both modes, in order --- */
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

    /* NORULE: only the rules relevant to the chosen mode. */
    int attack = 0, defence = 0, hp_max = 0;
    int loyalty_start = 0;
    if (mode_loyalty) {
        int have_start =
            rule_find(rules, nrules, "loyalty_start", tgt->name,
                      tgt->sheet, &loyalty_start) ||
            rule_find(rules, nrules, "loyalty_start", "all", "all",
                      &loyalty_start);
        if (!have_start || !have_capture_max)
            return refuse("NORULE");
    } else {
        int have_attack = rule_find(rules, nrules, "attack", atk->name,
                                    atk->sheet, &attack);
        int have_defence = rule_find(rules, nrules, "defence", tgt->name,
                                     tgt->sheet, &defence);
        int have_hp = rule_find(rules, nrules, "hp_max", tgt->name,
                                tgt->sheet, &hp_max);
        if (!have_attack || !have_defence || !have_hp)
            return refuse("NORULE");
    }

    long dx = (long)atk->x - (long)tgt->x;
    long dy = (long)atk->y - (long)tgt->y;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    if (dx + dy != 1)
        return refuse("NORANGE");

    if (mode_loyalty) {
        long loyalty = (long)loyalty_start + tgt->loy_delta_sum;
        if (loyalty > capture_loyalty_max)
            return refuse("LOYALTY");
        if (tgt->defended)
            return refuse("DEFENDED");
        printf("OK | %s captures %s | loyalty=%ld | max=%d\n",
               attacker_name, target_name, loyalty,
               capture_loyalty_max);
        free(dead);
        free(units);
        free(rules);
        return 0;
    }

    /* mode=damage */
    if (attack <= defence)
        return refuse("WEAK");
    if (tgt->defended)
        return refuse("DEFENDED");

    long hp_raw = (long)hp_max + tgt->hp_delta_sum;
    long hp_after = hp_raw - (long)(attack - defence);
    if (hp_after <= 0)
        printf("OK | %s kills %s | hp_after=%ld | crime=+1\n",
               attacker_name, target_name, hp_after);
    else if (hp_after * 10 <= (long)hp_max)   /* KO band; see header */
        printf("OK | %s KO %s | hp_after=%ld | revivable\n",
               attacker_name, target_name, hp_after);
    else
        printf("OK | %s hits %s | hp_after=%ld\n",
               attacker_name, target_name, hp_after);

    free(dead);
    free(units);
    free(rules);
    return 0;
}
