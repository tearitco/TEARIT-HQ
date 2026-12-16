/*
 * chim_attention_op -- deterministic integer ATTENTION model over a
 * Chimochio board: how much one living unit "pays attention" to each
 * other living unit. Not a neural net: a documented linear sum of six
 * integer terms with weights from RULE rows, fully derived from
 * rules.pdl + ledger.pdl (this op appends nothing, writes nothing).
 *
 * Usage: chim_attention_op <rules.pdl> <ledger.pdl> scores <seat>
 *        chim_attention_op <rules.pdl> <ledger.pdl> top    <seat> <n>
 *        chim_attention_op <rules.pdl> <ledger.pdl> focus  <seat> <unit>
 *
 * Build: gcc -std=c11 -Wall -Wextra -O2 -o chim_attention_op \
 *            chim_attention_op.c -lm
 *
 * THE MODEL (all integer arithmetic; per ordered pair (me, other),
 * me a living unit of <seat>, other a living unit of ANY seat except
 * me itself -- a unit is not its own target; allies ARE scored, with
 * enemy=0):
 *
 *   att = w_enemy * enemy
 *       + w_dist  * max(0, range_cap - manhattan)
 *       + w_hp    * ((100 - hp_percent) / 10)
 *       + w_loy   * (loyalty_max - loyalty)
 *       + w_value * (level + class_bonus)
 *       + w_threat* beats_me
 *
 * Each term, in the order printed by terms=:
 *   enemy     1 if other's seat != <seat>, else 0.
 *   dist      max(0, range_cap - Manhattan(me, other)), positions derived
 *             like chim_capture2_op: last MOVE target, else SPAWN.
 *   hp        (100 - hp_percent)/10, integer division (C truncation; the
 *             numerator is never negative here). hp_percent = clamp(
 *             hp_raw*100/hp_max, 0..100) with hp_raw = hp_max + sum of
 *             EFFECT hp_delta (capture2 RAW HP, no clamp). hp_max is
 *             looked up by unit name then sheet; if there is no hp_max
 *             row (or it is <= 0) hp_percent is DOCUMENTED as 100 (the
 *             hp term is then 0 and no division happens).
 *   loy       loyalty_max - loyalty. loyalty_max = the unit's
 *             loyalty_start (unit name, then sheet, then `all`), else
 *             DOCUMENTED default 5 (the live `all` value). loyalty =
 *             clamp(loyalty_max + sum of EFFECT mp_delta over
 *             kind=loyalty rows, 0..loyalty_max) -- capture2 derivation.
 *             A full-loyalty unit gives 0; a diplomacy-drained one is
 *             positive (more attention).
 *   value     level + class_bonus. level = xp_op's derived level on the
 *             unit's XP sum (see LEVEL below). class_bonus = 10 when a
 *             `RULE | class | <unit|sheet> | <slug>` row exists, else 0.
 *   threat    beats_me = 1 if other's attack > my defence (sheet RULE,
 *             unit name first; both rows must exist), else 0.
 *
 * WEIGHTS (rules.pdl, first match wins, malformed = exit 2):
 *   RULE | attention       | <name> | <int>   name in enemy, dist, hp,
 *                                             loy, value, threat
 *   RULE | attention_range | <int>            range_cap
 *   RULE | attention_exp   | <basis> | <extra> | <acc_a> | <acc_b>
 * DOCUMENTED defaults: enemy 100, dist 10, hp 5, loy 8, value 6,
 * threat 20; range_cap 8; exp 30 20 30 30 (the curve chim_xp_op.c's
 * header hand-checks; it is the only way to give this op the RMMV
 * curve, since classes.pdl is not one of its inputs). An unknown
 * attention weight name is malformed (typo protection). Negative
 * weights/range are allowed (they just flip a term); attention_range
 * is not required to be positive.
 *
 * LEVEL (xp_op curve, the authority is XP):
 *   xp = sum of the unit's XP amounts in ledger file order, read
 *   exactly like chim_ai3_op: `XP | <unit> | <src> | +<n> | ...`
 *   (field 4 when it parses) else `XP | <unit> | <amt> | <source>`
 *   (field 3). Any integer amount is summed (the caller writes >= 0).
 *   exp(L) = round(basis*(L-1)^(0.9+acc_a/250)*L*(L+1)
 *                   /(6 + L^2/50/acc_b) + (L-1)*extra)
 *   level = the highest L in 1..99 with exp(L) <= xp (1 below exp(2)),
 *   capped at 99. LEVEL rows are NOT read (they are the caller's
 *   record; xp_op says the XP-derived level is the authority).
 *
 * LEDGER rows (pipe-separated, fields trimmed; replay in file order):
 *   SPAWN  | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *   MOVE   | <unit> | <x0>,<y0> | <x1>,<y1> | ...   (last one wins)
 *   CAPTURE| <unit> | takes | <unit> | <x>,<y>      (field 3 target DEAD)
 *   REVIVE | <target> | by | <unit>                 (un-dead, file order)
 *   TURN   | <n> | P<n> [| ...]                     (validated, nf >= 3)
 *   EFFECT | <unit> | <kind> | <hp_delta> | <mp_delta> | ...
 *   XP     | <unit> | ...                          (see LEVEL)
 * Spawn order = order of first SPAWN row. Rows this op does not
 * consume (SEAT, PASS, LEVEL, INIT, ...) are ignored completely.
 * Malformed rows of the kinds it DOES consume (SPAWN, MOVE, CAPTURE,
 * REVIVE, TURN, EFFECT, XP) are stderr + exit 2, like capture2/ai3.
 *
 * OUTPUT:
 *   scores: one line per pair, my units in spawn order, theirs in
 *     spawn order (self skipped):
 *     ATTN | <myunit> | <theirunit> | <seat> | score=<n> |
 *            terms=<enemy>:<dist>:<hp>:<loy>:<value>:<threat>
 *     (<seat> is THEIR seat; terms are the six RAW factors above, so
 *      score = sum of weight[term] * term and can be re-added by hand.)
 *   top <seat> <n>: for EACH of my living units in spawn order, its n
 *     highest-scoring targets, score descending, ties by target spawn
 *     order:
 *     TOP | <myunit> | <theirunit> | score=<n>
 *     (n is an int; n <= 0 prints nothing. DOCUMENTED reading of "the
 *      n highest": per unit, the natural query for a per-unit model.)
 *   focus <seat> <unit>: one summary line for that unit:
 *     FOCUS | <unit> | best=<theirunit> | score=<n> | sum=<n>
 *     best = highest score (ties by spawn order), sum = sum over all
 *     living targets. No targets: best=- | score=0 | sum=0.
 *
 * REFUSALS (prints "REFUSE | <CODE>", exit 3):
 *   NOUNIT  focus: the named unit was never spawned, or is dead (dead
 *           units have no attention targets; documented extension of
 *           the "not spawned" refusal).
 * scores/top with a seat that has no living unit print nothing, exit 0.
 *
 * Parsing style copied from chim_capture2_op.c (trim / split_fields on
 * '|' / parse_int / parse_pair / first-match RULE lookup / refuse()
 * exit 3 / die2() stderr exit 2).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <math.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define MAX_FIELDS 16
#define MAX_LEVEL 99
#define NATT 6

/* weight names in terms= order; defaults documented in the header */
static const char *ATT_NAMES[NATT] = {
    "enemy", "dist", "hp", "loy", "value", "threat"
};
static const int ATT_DEFAULTS[NATT] = { 100, 10, 5, 8, 6, 20 };

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];
    char sheet[NAME_CAP];
    int spawn_x, spawn_y;
    int x, y;              /* derived current position */
    int has_spawn;
    int has_move;
    int spawn_seq;
    long hp_delta_sum;     /* sum of EFFECT hp_delta */
    long loy_delta_sum;    /* mp_delta summed over kind=loyalty rows */
    long long xp_sum;      /* sum of XP amounts */
} Unit;

typedef struct {
    char kind[NAME_CAP];   /* attack | defence | hp_max | loyalty_start | class */
    char key[NAME_CAP];    /* unit name or sheet */
    int value;
} Rule;

/* attention model state (first match wins) */
static int att_w[NATT];
static int att_have[NATT];
static int att_range = 8;
static int att_have_range;
static int exp_basis = 30, exp_extra = 20, exp_a = 30, exp_b = 30;
static int have_exp;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_attention_op: %s: %s\n", path, msg);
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

static int manhattan(int x0, int y0, int x1, int y1)
{
    int dx = x0 - x1, dy = y0 - y1;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx + dy;
}

/* --- units --- */
static int unit_find_or_add(Unit **arr, size_t *n, size_t *cap,
                            const char *name)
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
    u->spawn_seq = -1;
    return (int)(*n)++;
}

static int unit_find(const Unit *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (int)i;
    return -1;
}

static int unit_is_dead(const char (*dead)[NAME_CAP], size_t ndead,
                        const char *name)
{
    for (size_t i = 0; i < ndead; i++)
        if (strcmp(dead[i], name) == 0)
            return 1;
    return 0;
}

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

/* First matching RULE of `kind` keyed by the unit NAME wins; else the
 * first keyed by `sheet` (capture2's per-unit override order). */
static int rule_find(const Rule *rules, size_t n, const char *kind,
                     const char *unit, const char *sheet, int *out)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(rules[i].kind, kind) == 0 &&
            strcmp(rules[i].key, unit) == 0) {
            if (out)
                *out = rules[i].value;
            return 1;
        }
    for (size_t i = 0; i < n; i++)
        if (strcmp(rules[i].kind, kind) == 0 &&
            strcmp(rules[i].key, sheet) == 0) {
            if (out)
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

/* --- attention model --- */
static long long exp_for_level(int lv)
{
    if (lv <= 1)
        return 0;
    double x = (double)(lv - 1);
    double v = (double)exp_basis * pow(x, 0.9 + (double)exp_a / 250.0)
             * (double)lv * (double)(lv + 1)
             / (6.0 + (double)lv * (double)lv / 50.0 / (double)exp_b);
    v += (double)(lv - 1) * (double)exp_extra;
    return (long long)llround(v);
}

static int level_from_xp(long long xp)
{
    int best = 1;
    for (int lv = 2; lv <= MAX_LEVEL; lv++) {
        if (exp_for_level(lv) <= xp)
            best = lv;
        else
            break;
    }
    return best;
}

static int hp_percent_of(const Unit *u, const Rule *rules, size_t nrules)
{
    int hpmax;
    if (!rule_find(rules, nrules, "hp_max", u->name, u->sheet, &hpmax) ||
        hpmax <= 0)
        return 100;   /* documented: no hp row -> treated as healthy */
    long long raw = (long long)hpmax + (long long)u->hp_delta_sum;
    long long pct = raw * 100 / (long long)hpmax;
    if (pct < 0)
        pct = 0;
    if (pct > 100)
        pct = 100;
    return (int)pct;
}

static int loyalty_max_of(const Unit *u, const Rule *rules, size_t nrules)
{
    int start;
    if (rule_find(rules, nrules, "loyalty_start", u->name, u->sheet, &start) ||
        rule_find(rules, nrules, "loyalty_start", "all", "all", &start))
        return start;
    return 5;   /* documented default = the live `all` value */
}

static long loyalty_of(const Unit *u, const Rule *rules, size_t nrules)
{
    int lmax = loyalty_max_of(u, rules, nrules);
    long loy = (long)lmax + u->loy_delta_sum;
    if (loy < 0)
        loy = 0;
    if (loy > (long)lmax)
        loy = lmax;
    return loy;
}

static int class_bonus_of(const Unit *u, const Rule *rules, size_t nrules)
{
    return rule_find(rules, nrules, "class", u->name, u->sheet, NULL) ? 10 : 0;
}

static int beats_me(const Unit *me, const Unit *other, const Rule *rules,
                    size_t nrules)
{
    int atk, def;
    if (!rule_find(rules, nrules, "attack", other->name, other->sheet, &atk))
        return 0;
    if (!rule_find(rules, nrules, "defence", me->name, me->sheet, &def))
        return 0;
    return atk > def;
}

static long long attention_score(const Unit *me, const Unit *other,
                                 const Rule *rules, size_t nrules,
                                 int terms[NATT])
{
    terms[0] = strcmp(other->seat, me->seat) != 0;
    int md = manhattan(me->x, me->y, other->x, other->y);
    terms[1] = att_range - md;
    if (terms[1] < 0)
        terms[1] = 0;
    terms[2] = (100 - hp_percent_of(other, rules, nrules)) / 10;
    int lmax = loyalty_max_of(other, rules, nrules);
    terms[3] = lmax - (int)loyalty_of(other, rules, nrules);
    terms[4] = level_from_xp(other->xp_sum) + class_bonus_of(other, rules, nrules);
    terms[5] = beats_me(me, other, rules, nrules);
    long long score = 0;
    for (int i = 0; i < NATT; i++)
        score += (long long)att_w[i] * (long long)terms[i];
    return score;
}

typedef struct {
    Unit *t;
    long long score;
} Target;

static int cmp_target(const void *a, const void *b)
{
    const Target *x = a, *y = b;
    if (x->score != y->score)
        return x->score < y->score ? 1 : -1;
    return x->t->spawn_seq - y->t->spawn_seq;   /* tie: spawn order */
}

static int living(const Unit *u, const char (*dead)[NAME_CAP], size_t ndead)
{
    return u->has_spawn && !unit_is_dead(dead, ndead, u->name);
}

/* Build the target list for `me` (living, not me), in spawn order
 * (unit array order after sorting by spawn_seq is not guaranteed here,
 * so sort by spawn_seq first through cmp_target's tie-break on output;
 * the list is built by scanning units and inserting in spawn order). */
static Target *targets_of(const Unit *me, Unit **order, size_t norder,
                          const Rule *rules, size_t nrules, size_t *nout)
{
    Target *arr = NULL;
    size_t n = 0, cap = 0;
    for (size_t i = 0; i < norder; i++) {
        Unit *o = order[i];
        if (o == me)
            continue;
        if (n == cap) {
            cap = cap ? cap * 2 : 16;
            arr = xrealloc(arr, cap * sizeof *arr, "targets");
        }
        int terms[NATT];
        arr[n].t = o;
        arr[n].score = attention_score(me, o, rules, nrules, terms);
        n++;
    }
    *nout = n;
    return arr;
}

int main(int argc, char **argv)
{
    if (argc < 5) {
        fprintf(stderr,
                "usage: chim_attention_op <rules.pdl> <ledger.pdl> "
                "scores <seat> | top <seat> <n> | focus <seat> <unit>\n");
        return 2;
    }
    const char *rules_path = argv[1];
    const char *ledger_path = argv[2];
    const char *verb = argv[3];
    const char *seat = argv[4];
    int want_top = 0, want_focus = 0, top_n = 0;
    const char *focus_unit = NULL;
    if (strcmp(verb, "scores") == 0) {
        if (argc != 5) {
            fprintf(stderr, "chim_attention_op: scores takes <seat>\n");
            return 2;
        }
    } else if (strcmp(verb, "top") == 0) {
        if (argc != 6 || !parse_int(argv[5], &top_n)) {
            fprintf(stderr, "chim_attention_op: top takes <seat> <n>\n");
            return 2;
        }
        want_top = 1;
    } else if (strcmp(verb, "focus") == 0) {
        if (argc != 6) {
            fprintf(stderr, "chim_attention_op: focus takes <seat> <unit>\n");
            return 2;
        }
        want_focus = 1;
        focus_unit = argv[5];
    } else {
        fprintf(stderr, "chim_attention_op: unknown verb '%s'\n", verb);
        return 2;
    }

    for (int i = 0; i < NATT; i++) {
        att_w[i] = ATT_DEFAULTS[i];
        att_have[i] = 0;
    }

    char line[LINE_CAP];

    /* --- rules.pdl --- */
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
        if (nf < 2 || strcmp(fields[0], "RULE") != 0)
            continue;
        if (strcmp(fields[1], "attention") == 0) {
            int v, which = -1;
            if (nf != 4)
                die2(rules_path, "bad attention RULE row");
            for (int i = 0; i < NATT; i++)
                if (strcmp(fields[2], ATT_NAMES[i]) == 0)
                    which = i;
            if (which < 0 || !parse_int(fields[3], &v)) {
                fprintf(stderr, "%s:%ld: bad attention weight '%s' '%s'\n",
                        rules_path, lineno, fields[2],
                        nf >= 4 ? fields[3] : "");
                return 2;
            }
            if (!att_have[which]) {   /* first match wins */
                att_w[which] = v;
                att_have[which] = 1;
            }
        } else if (strcmp(fields[1], "attention_range") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v)) {
                fprintf(stderr, "%s:%ld: bad attention_range value '%s'\n",
                        rules_path, lineno, nf >= 3 ? fields[2] : "");
                return 2;
            }
            if (!att_have_range) {
                att_range = v;
                att_have_range = 1;
            }
        } else if (strcmp(fields[1], "attention_exp") == 0) {
            int b, e, aa, ab;
            if (nf != 6 || !parse_int(fields[2], &b) ||
                !parse_int(fields[3], &e) || !parse_int(fields[4], &aa) ||
                !parse_int(fields[5], &ab) || b < 0 || e < 0 || aa < 0 ||
                ab <= 0) {
                fprintf(stderr, "%s:%ld: bad attention_exp row\n",
                        rules_path, lineno);
                return 2;
            }
            if (!have_exp) {
                exp_basis = b;
                exp_extra = e;
                exp_a = aa;
                exp_b = ab;
                have_exp = 1;
            }
        } else if (nf == 4 &&
                   (strcmp(fields[1], "attack") == 0 ||
                    strcmp(fields[1], "defence") == 0 ||
                    strcmp(fields[1], "hp_max") == 0 ||
                    strcmp(fields[1], "loyalty_start") == 0)) {
            int v = 0;
            if (!parse_int(fields[3], &v)) {
                fprintf(stderr, "%s:%ld: bad %s value '%s'\n",
                        rules_path, lineno, fields[1], fields[3]);
                return 2;
            }
            if (nrules == rulecap) {
                rulecap = rulecap ? rulecap * 2 : 16;
                rules = xrealloc(rules, rulecap * sizeof *rules, rules_path);
            }
            snprintf(rules[nrules].kind, sizeof rules[nrules].kind, "%s",
                     fields[1]);
            snprintf(rules[nrules].key, sizeof rules[nrules].key, "%s",
                     fields[2]);
            rules[nrules].value = v;
            nrules++;
        } else if (nf == 4 && strcmp(fields[1], "class") == 0) {
            if (nrules == rulecap) {
                rulecap = rulecap ? rulecap * 2 : 16;
                rules = xrealloc(rules, rulecap * sizeof *rules, rules_path);
            }
            snprintf(rules[nrules].kind, sizeof rules[nrules].kind, "class");
            snprintf(rules[nrules].key, sizeof rules[nrules].key, "%s",
                     fields[2]);
            rules[nrules].value = 0;
            nrules++;
        }
        /* other RULE kinds are ignored (not validated) */
    }
    fclose(f);

    /* --- ledger.pdl --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    char (*dead)[NAME_CAP] = NULL;
    size_t ndead = 0, deadcap = 0;
    int next_spawn_seq = 0;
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
                die2(ledger_path, "bad SPAWN row");
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            Unit *u = &units[idx];
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->spawn_x = sx;
            u->spawn_y = sy;
            if (!u->has_move) {
                u->x = sx;
                u->y = sy;
            }
            if (!u->has_spawn)
                u->spawn_seq = next_spawn_seq++;
            u->has_spawn = 1;
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x1, y1;
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1))
                die2(ledger_path, "bad MOVE row");
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].x = x1;
            units[idx].y = y1;
            units[idx].has_move = 1;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy))
                die2(ledger_path, "bad CAPTURE row");
            (void)cx; (void)cy;
            if (ndead == deadcap) {
                deadcap = deadcap ? deadcap * 2 : 16;
                dead = xrealloc(dead, deadcap * sizeof *dead, ledger_path);
            }
            snprintf(dead[ndead], sizeof dead[ndead], "%s", fields[3]);
            ndead++;
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3])
                die2(ledger_path, "bad REVIVE row");
            dead_clear(dead, &ndead, fields[1]);
        } else if (strcmp(fields[0], "TURN") == 0) {
            int turn_no;
            if (nf < 3 || !parse_int(fields[1], &turn_no) || !*fields[2])
                die2(ledger_path, "bad TURN row");
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            int hp_delta, mp_delta;
            if (nf < 5 || !parse_int(fields[3], &hp_delta) ||
                !parse_int(fields[4], &mp_delta))
                die2(ledger_path, "bad EFFECT row");
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].hp_delta_sum += hp_delta;
            if (strcmp(fields[2], "loyalty") == 0)
                units[idx].loy_delta_sum += mp_delta;
        } else if (strcmp(fields[0], "XP") == 0) {
            int gain;
            if (nf >= 4 && parse_int(fields[3], &gain)) {
                /* legacy monster form: XP | u | src | +<n> | ... */
            } else if (nf >= 3 && parse_int(fields[2], &gain)) {
                /* chim_play_op form: XP | u | <amt> | <source> */
            } else {
                die2(ledger_path, "bad XP row");
            }
            int idx = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            units[idx].xp_sum += gain;
        }
        /* other rows ignored */
    }
    fclose(f);

    /* living units in spawn order */
    Unit **order = NULL;
    size_t norder = 0;
    if (nunits > 0) {
        order = xrealloc(NULL, nunits * sizeof *order, "ledger");
        for (size_t i = 0; i < nunits; i++)
            if (living(&units[i], dead, ndead))
                order[norder++] = &units[i];
    }
    for (size_t i = 1; i < norder; i++) {   /* insertion sort by spawn_seq */
        Unit *key = order[i];
        size_t j = i;
        while (j > 0 && order[j - 1]->spawn_seq > key->spawn_seq) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = key;
    }

    int rc = 0;
    if (want_focus) {
        int fi = unit_find(units, nunits, focus_unit);
        if (fi < 0 || !units[fi].has_spawn ||
            unit_is_dead(dead, ndead, focus_unit)) {
            rc = refuse("NOUNIT");
        } else {
            Unit *me = &units[fi];
            size_t nt = 0;
            Target *tg = targets_of(me, order, norder, rules, nrules, &nt);
            const char *best = "-";
            long long best_score = 0, sum = 0;
            int have_best = 0;
            for (size_t i = 0; i < nt; i++) {
                sum += tg[i].score;
                if (!have_best || tg[i].score > best_score) {
                    have_best = 1;
                    best = tg[i].t->name;
                    best_score = tg[i].score;
                }
            }
            printf("FOCUS | %s | best=%s | score=%lld | sum=%lld\n",
                   me->name, best, best_score, sum);
            free(tg);
        }
    } else {
        for (size_t oi = 0; oi < norder; oi++) {
            Unit *me = order[oi];
            if (strcmp(me->seat, seat) != 0)
                continue;
            size_t nt = 0;
            Target *tg = targets_of(me, order, norder, rules, nrules, &nt);
            if (want_top) {
                qsort(tg, nt, sizeof *tg, cmp_target);
                long long lim = top_n;
                for (size_t i = 0; i < nt && (long long)i < lim; i++)
                    printf("TOP | %s | %s | score=%lld\n",
                           me->name, tg[i].t->name, tg[i].score);
            } else {
                for (size_t i = 0; i < nt; i++) {
                    int terms[NATT];
                    long long sc = attention_score(me, tg[i].t, rules,
                                                   nrules, terms);
                    printf("ATTN | %s | %s | %s | score=%lld | "
                           "terms=%d:%d:%d:%d:%d:%d\n",
                           me->name, tg[i].t->name, tg[i].t->seat, sc,
                           terms[0], terms[1], terms[2], terms[3],
                           terms[4], terms[5]);
                }
            }
            free(tg);
        }
    }
    free(order);
    free(dead);
    free(units);
    free(rules);
    return rc;
}
