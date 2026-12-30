/*
 * chim_xp_op -- Chimochio XP / level derivation op (validate/derive only).
 *
 * Usage: chim_xp_op <classes.pdl> <rules.pdl> <ledger.pdl> <verb> [args]
 *   chim_xp_op <classes.pdl> <rules.pdl> <ledger.pdl> show    <unit>
 *   chim_xp_op <classes.pdl> <rules.pdl> <ledger.pdl> gain    <unit> <source>
 *   chim_xp_op <classes.pdl> <rules.pdl> <ledger.pdl> levelup <unit>
 *     <source> in {capture,skill,chest,harvest,summon}
 *
 * Build: gcc -std=c11 -Wall -Wextra -O2 -o chim_xp_op chim_xp_op.c -lm
 *
 * VALIDATE/DERIVE ONLY: this op appends NOTHING to any file (the
 * classes/rules/ledger inputs are byte-identical after a run; the
 * fixture checks sha256 before/after). The CALLER (play_op / event
 * page, lead phase-2 wiring) appends rows after an OK:
 *   after gain:    XP | <unit> | <amt> | <source>
 *                  and, when lv_after exceeds the unit's previous
 *                  LEVEL-row level (default 1), LEVEL | <unit> | <lv_after>
 *   after levelup: LEVEL | <unit> | <computed lv>
 *                  and optionally an EFFECT row carrying the mhp/mmp
 *                  deltas printed by levelup, in the existing form
 *                  EFFECT | <unit> | levelup | <mhp_delta> | <mp_delta> |
 *                         none | 0
 *                  (buff field is ignored by chim_skill_op; its
 *                  hp/mp upper clamps to hp_max/mp_max RULEs apply,
 *                  so a levelup EFFECT may clamp -- play wiring owns
 *                  whether to append it).
 *
 * EXP CURVE (RMMV Game_Actor.expForLevel, verbatim; basis/extra/
 * acc_a/acc_b are the CLASS row's exp= fields, in that order):
 *   exp(level) = round(basis * (level-1)^(0.9+acc_a/250)
 *                      * level*(level+1) / (6 + level^2/50/acc_b)
 *                      + (level-1)*extra)
 * Implemented in C with pow()/llround() from math.h. Hand check,
 * basis=30 extra=20 acc_a=30 acc_b=30, level 2:
 *   30 * 1^1.02 * 2*3 / (6 + 4/50/30) + 1*20
 *   = 180 / 6.002666... + 20 = 29.9866... + 20 = 49.9866... -> 50.
 *
 * DERIVED LEVEL (authority = XP, not the LEVEL rows):
 *   derived level = highest L in 1..99 with expForLevel(L) <= xp,
 *   capped at 99 (xp below expForLevel(2) => level 1).
 *   xp = sum of the unit's XP row amounts in ledger file order.
 *   LEVEL rows are the caller's record: they must agree with the
 *   derived level, but if they do not, this op uses the XP-derived
 *   level everywhere except `levelup`'s prev-level baseline (below).
 *
 * CLASSES FILE (classes.pdl, converted RMMV data; see its header):
 *   CLASS | <id> | <slugname> | exp=<basis>,<extra>,<acc_a>,<acc_b>
 *   PARAM | <id> | <level> | <mhp> <mmp> <atk> <def> <mat> <mdf>
 *         (levels 1..99; stats 6/7 agi/luk are not carried)
 *   Malformed CLASS/PARAM rows (wrong field count, unparseable or
 *   out-of-range numbers, basis/extra/acc_a < 0, acc_b <= 0 -- acc_b
 *   divides in the formula -- duplicate CLASS id, duplicate PARAM
 *   for one id+level) are stderr + exit 2. PARAM rows may precede
 *   their CLASS row or exist without one; show/gain need only the
 *   exp= curve, only levelup needs PARAM rows. Slug lookup is FIRST
 *   match in file order (ids 6 'Queen' / 9 'QUEEN' collide on slug
 *   'queen'; <id> is the key -- see classes.pdl header).
 *
 * RULES FILE rows this op reads (all other RULE kinds ignored, not
 * even validated):
 *   RULE | class | <sheet> | <class-slug>   unit sheet -> class slug;
 *                                            first match wins. NO
 *                                            default sheet->class.
 *   PER-UNIT OVERRIDE (chim_pieces_op apply shadow file):
 *   RULE | class | <unit> | <class-slug>    looked up FIRST by unit name
 *                                            (exact first match), then
 *                                            by sheet (legacy); a unit
 *                                            name identical to a sheet
 *                                            name is ambiguous and the
 *                                            name pass wins.
 *   RULE | xp_capture | <n>   RULE | xp_skill  | <n>
 *   RULE | xp_chest   | <n>   RULE | xp_harvest | <n>
 *   RULE | xp_summon  | <n>   flat globals; first match wins;
 *                             a missing row means amount 0 (documented
 *                             default, NOT an error).
 *   Malformed class/xp_* rows exit 2.
 *
 * LEDGER rows this op reads (all other rows ignored, not validated):
 *   SPAWN   | <unit> | P<n> | <sheet> | <charIndex> | <x> | <y>
 *           (sheet/seat from the LAST SPAWN row for the unit)
 *   CAPTURE | <unit> | takes | <unit> | <x>,<y>   (field 3 target is DEAD)
 *   XP      | <unit> | <amount> | <source>  amount >= 0 (any non-empty
 *           source token; the five gain sources are the caller's set)
 *   LEVEL   | <unit> | <newlevel>           1..99; LAST LEVEL row in
 *           file order is the unit's recorded level (default 1).
 *   TURN/SKILL/CHEST/HARVEST/SUMMON-context rows need no handling
 *   here: their XP effect reaches this op only as caller-appended
 *   XP rows (the attacker/caster/unit named on those rows is the
 *   unit the caller names on the XP row). Malformed SPAWN/CAPTURE/
 *   XP/LEVEL rows exit 2.
 *
 * UNKNOWN SHEET DECISION (deliberately no 'sol' default):
 *   - show:    prints lv=1, next=-1, class=none (lv cannot be derived
 *              without a curve). xp= is still the TRUE derived XP sum
 *              (0 when the unit has no XP rows, as in the fixture);
 *              printing 0 over a nonzero sum would lie about the
 *              ledger. Dead units: show still prints (read-only).
 *   - gain / levelup: REFUSE | NORULE (exit 3). This also applies
 *              when the sheet maps to a slug no CLASS row carries,
 *              and (levelup only) when a PARAM row needed for the
 *              delta computation is missing. show/gain never refuse
 *              for missing PARAM rows (curve only).
 *
 * CHECK ORDER (first failure wins; prints "REFUSE | <CODE>", exit 3).
 * Files are fully loaded first, so a malformed row anywhere exits 2
 * before any REFUSE:
 *   show:    NOUNIT (no SPAWN row). Dead allowed.
 *   gain:    NOUNIT -> DEAD -> NORULE. NO turn check: gain is pure
 *            derivation/preview over rows already appended; the
 *            caller appends the XP row itself after an OK.
 *   levelup: NOUNIT -> DEAD -> NORULE.
 *
 * SUCCESS LINES (exit 0):
 *   XP | <unit> | xp=<n> | lv=<derived> | next=<exp(lv+1), or -1 at
 *      lv 99 / unknown class> | class=<slug|none>
 *   OK | <unit> gains <amt> xp (<source>) | xp_after=<n> | lv_after=<n>
 *      (amt from the xp_<source> RULE, 0 allowed: xp_after = xp)
 *   LEVELUP | <unit> | lv=<computed> | mhp+<d> | mmp+<d> | atk+<d> |
 *      def+<d> | mat+<d> | mdf+<d>
 *      deltas = PARAM[computed] - PARAM[prev], prev = last LEVEL-row
 *      level (default 1), i.e. the sum of the per-level diffs between
 *      prev and computed. Signs print via %+d (mhp+100, mhp-5).
 *   LEVELUP | <unit> | lv=<computed> | nochange
 *      when computed <= prev (includes computed == prev, and a LEVEL
 *      row ahead of the XP-derived level: caller error, not silently
 *      rewritten here -- show still reports the XP-derived lv).
 * Usage errors (wrong argc, unknown verb, gain source outside the
 * five) and file/malformed-row errors: message to stderr, exit 2.
 *
 * Parsing style copied from chim_skill_op.c / chim_yield_op.c:
 * trim / split_fields on '|' / parse_int / parse_pair / first-match
 * RULE lookup / refuse() exit 3 / die2-style stderr exit 2, dead =
 * CAPTURE target (fields[3]).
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
#define NSTAT 6

typedef struct {
    int id;
    char slug[NAME_CAP];
    int has_exp;
    int basis, extra, acc_a, acc_b;
    int params[MAX_LEVEL + 1][NSTAT];   /* index by level, 1..99 */
    int has_param[MAX_LEVEL + 1];
} ClassRec;

typedef struct {
    char sheet[NAME_CAP];
    char slug[NAME_CAP];
} SheetClass;

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];
    char sheet[NAME_CAP];
    int has_spawn;
    int dead;
    long long xp;
    int level_row;        /* last LEVEL row seen (valid if has_level) */
    int has_level;
} Unit;

typedef struct {
    long long capture, skill, chest, harvest, summon;
    int has_capture, has_skill, has_chest, has_harvest, has_summon;
} XpRules;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_xp_op: %s: %s\n", path, msg);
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

static int parse_ll(const char *s, long long *out)
{
    if (!s || !*s)
        return 0;
    char *end = NULL;
    long long v = strtoll(s, &end, 10);
    if (end == s || *end != '\0')
        return 0;
    *out = v;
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

static int has_space(const char *s)
{
    for (; *s; s++)
        if (isspace((unsigned char)*s))
            return 1;
    return 0;
}

/* Parse "exp=<b>,<e>,<a>,<c>" with exactly four ints. */
static int parse_exp_field(const char *field, ClassRec *c)
{
    if (strncmp(field, "exp=", 4) != 0)
        return 0;
    char buf[128];
    snprintf(buf, sizeof buf, "%s", field + 4);
    char *parts[4];
    int n = 0;
    char *p = buf;
    for (;;) {
        if (n >= 4)
            return 0;
        char *comma = strchr(p, ',');
        if (comma)
            *comma = '\0';
        parts[n++] = p;
        if (!comma)
            break;
        p = comma + 1;
    }
    if (n != 4)
        return 0;
    int v[4];
    for (int i = 0; i < 4; i++)
        if (!parse_int(trim(parts[i]), &v[i]))
            return 0;
    if (v[0] < 0 || v[1] < 0 || v[2] < 0 || v[3] <= 0)
        return 0;
    c->basis = v[0];
    c->extra = v[1];
    c->acc_a = v[2];
    c->acc_b = v[3];
    c->has_exp = 1;
    return 1;
}

/* Parse exactly six space-separated ints (the PARAM values field). */
static int parse_6ints(const char *s, int out[NSTAT])
{
    int n = 0;
    const char *p = s;
    while (*p) {
        while (*p && isspace((unsigned char)*p))
            p++;
        if (!*p)
            break;
        if (n >= NSTAT)
            return 0;
        char *end = NULL;
        long v = strtol(p, &end, 10);
        if (end == p || v < INT_MIN || v > INT_MAX)
            return 0;
        out[n++] = (int)v;
        p = end;
    }
    return n == NSTAT;
}

static ClassRec *class_by_id(ClassRec **arr, size_t *n, size_t *cap, int id)
{
    for (size_t i = 0; i < *n; i++)
        if ((*arr)[i].id == id)
            return &(*arr)[i];
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "classes");
    }
    ClassRec *c = &(*arr)[*n];
    memset(c, 0, sizeof *c);
    c->id = id;
    (*n)++;
    return c;
}

static const ClassRec *class_by_slug(const ClassRec *arr, size_t n,
                                     const char *slug)
{
    for (size_t i = 0; i < n; i++)
        if (arr[i].has_exp && strcmp(arr[i].slug, slug) == 0)
            return &arr[i];
    return NULL;
}

static Unit *unit_find_or_add(Unit **arr, size_t *n, size_t *cap,
                              const char *name)
{
    for (size_t i = 0; i < *n; i++)
        if (strcmp((*arr)[i].name, name) == 0)
            return &(*arr)[i];
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 16;
        *arr = xrealloc(*arr, *cap * sizeof **arr, "ledger");
    }
    Unit *u = &(*arr)[*n];
    memset(u, 0, sizeof *u);
    snprintf(u->name, sizeof u->name, "%s", name);
    (*n)++;
    return u;
}

static Unit *unit_find(Unit *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return &arr[i];
    return NULL;
}

/* First class RULE keyed by the unit NAME; else by `sheet` (legacy). */
static const char *sheet_slug(const SheetClass *arr, size_t n,
                              const char *unit, const char *sheet)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].sheet, unit) == 0)
            return arr[i].slug;
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].sheet, sheet) == 0)
            return arr[i].slug;
    return NULL;
}

/* RMMV Game_Actor.expForLevel, exactly (see header). */
static long long exp_for_level(const ClassRec *c, int level)
{
    double lv = (double)level;
    double v = (double)c->basis
        * pow(lv - 1.0, 0.9 + (double)c->acc_a / 250.0)
        * lv * (lv + 1.0) / (6.0 + lv * lv / 50.0 / (double)c->acc_b)
        + (lv - 1.0) * (double)c->extra;
    return llround(v);
}

static int derived_level(const ClassRec *c, long long xp)
{
    int lv = 1;
    for (int l = 1; l <= MAX_LEVEL; l++)
        if (exp_for_level(c, l) <= xp)
            lv = l;
    return lv;
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

int main(int argc, char **argv)
{
    if (argc != 6 && argc != 7) {
        fprintf(stderr,
                "usage: chim_xp_op <classes.pdl> <rules.pdl> <ledger.pdl> "
                "show <unit>\n"
                "       chim_xp_op <classes.pdl> <rules.pdl> <ledger.pdl> "
                "gain <unit> <source>\n"
                "       chim_xp_op <classes.pdl> <rules.pdl> <ledger.pdl> "
                "levelup <unit>\n");
        return 2;
    }
    const char *classes_path = argv[1];
    const char *rules_path = argv[2];
    const char *ledger_path = argv[3];
    const char *verb = argv[4];
    const char *unit_name = argv[5];
    int is_show = strcmp(verb, "show") == 0;
    int is_gain = strcmp(verb, "gain") == 0;
    int is_levelup = strcmp(verb, "levelup") == 0;
    if ((!is_show && !is_levelup && !is_gain) ||
        (is_gain && argc != 7) || (!is_gain && argc != 6)) {
        fprintf(stderr, "chim_xp_op: bad verb/argc: %s\n", verb);
        return 2;
    }
    const char *source = is_gain ? argv[6] : NULL;
    int source_ok = 0;
    if (is_gain)
        source_ok = strcmp(source, "capture") == 0 ||
                    strcmp(source, "skill") == 0 ||
                    strcmp(source, "chest") == 0 ||
                    strcmp(source, "harvest") == 0 ||
                    strcmp(source, "summon") == 0;
    if (is_gain && !source_ok) {
        fprintf(stderr, "chim_xp_op: bad gain source '%s' "
                "(capture|skill|chest|harvest|summon)\n", source);
        return 2;
    }

    char line[LINE_CAP];
    long lineno = 0;
    FILE *f;

    /* --- classes.pdl: CLASS / PARAM --- */
    ClassRec *classes = NULL;
    size_t nclasses = 0, classcap = 0;
    f = open_path(classes_path);
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || (strcmp(fields[0], "CLASS") != 0 &&
                       strcmp(fields[0], "PARAM") != 0))
            continue;
        if (strcmp(fields[0], "CLASS") == 0) {
            int id;
            if (nf != 4 || !parse_int(fields[1], &id) || id <= 0 ||
                fields[2][0] == '\0' || has_space(fields[2])) {
                fprintf(stderr, "%s:%ld: bad CLASS row\n",
                        classes_path, lineno);
                return 2;
            }
            /* peek for duplicate id before creating the record */
            ClassRec *c = NULL;
            for (size_t i = 0; i < nclasses; i++)
                if (classes[i].id == id && classes[i].has_exp)
                    c = &classes[i];
            if (c) {
                fprintf(stderr, "%s:%ld: duplicate CLASS id %d\n",
                        classes_path, lineno, id);
                return 2;
            }
            c = class_by_id(&classes, &nclasses, &classcap, id);
            if (!parse_exp_field(fields[3], c)) {
                fprintf(stderr, "%s:%ld: bad CLASS exp field '%s'\n",
                        classes_path, lineno, fields[3]);
                return 2;
            }
            snprintf(c->slug, sizeof c->slug, "%s", fields[2]);
        } else { /* PARAM */
            int id, lv;
            int vals[NSTAT];
            if (nf != 4 || !parse_int(fields[1], &id) || id <= 0 ||
                !parse_int(fields[2], &lv) || lv < 1 || lv > MAX_LEVEL ||
                !parse_6ints(fields[3], vals)) {
                fprintf(stderr, "%s:%ld: bad PARAM row\n",
                        classes_path, lineno);
                return 2;
            }
            ClassRec *c = class_by_id(&classes, &nclasses, &classcap, id);
            if (c->has_param[lv]) {
                fprintf(stderr, "%s:%ld: duplicate PARAM id %d level %d\n",
                        classes_path, lineno, id, lv);
                return 2;
            }
            for (int s = 0; s < NSTAT; s++)
                c->params[lv][s] = vals[s];
            c->has_param[lv] = 1;
        }
    }
    fclose(f);

    /* --- rules.pdl: RULE | class | ... and RULE | xp_<source> | <n> --- */
    SheetClass *sheets = NULL;
    size_t nsheets = 0, sheetcap = 0;
    XpRules xr;
    memset(&xr, 0, sizeof xr);
    f = open_path(rules_path);
    lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "RULE") != 0)
            continue;
        if (strcmp(fields[1], "class") == 0) {
            if (nf != 4 || fields[2][0] == '\0' || fields[3][0] == '\0' ||
                has_space(fields[2]) || has_space(fields[3])) {
                fprintf(stderr, "%s:%ld: bad class RULE row\n",
                        rules_path, lineno);
                return 2;
            }
            if (nsheets == sheetcap) {
                sheetcap = sheetcap ? sheetcap * 2 : 16;
                sheets = xrealloc(sheets, sheetcap * sizeof *sheets,
                                  rules_path);
            }
            snprintf(sheets[nsheets].sheet, sizeof sheets[nsheets].sheet,
                     "%s", fields[2]);
            snprintf(sheets[nsheets].slug, sizeof sheets[nsheets].slug,
                     "%s", fields[3]);
            nsheets++;
        } else if (strcmp(fields[1], "xp_capture") == 0 ||
                   strcmp(fields[1], "xp_skill") == 0 ||
                   strcmp(fields[1], "xp_chest") == 0 ||
                   strcmp(fields[1], "xp_harvest") == 0 ||
                   strcmp(fields[1], "xp_summon") == 0) {
            long long v;
            if (nf != 3 || !parse_ll(fields[2], &v) || v < 0) {
                fprintf(stderr, "%s:%ld: bad %s RULE row\n",
                        rules_path, lineno, fields[1]);
                return 2;
            }
            if (strcmp(fields[1], "xp_capture") == 0) {
                if (!xr.has_capture) { xr.capture = v; xr.has_capture = 1; }
            } else if (strcmp(fields[1], "xp_skill") == 0) {
                if (!xr.has_skill) { xr.skill = v; xr.has_skill = 1; }
            } else if (strcmp(fields[1], "xp_chest") == 0) {
                if (!xr.has_chest) { xr.chest = v; xr.has_chest = 1; }
            } else if (strcmp(fields[1], "xp_harvest") == 0) {
                if (!xr.has_harvest) { xr.harvest = v; xr.has_harvest = 1; }
            } else {
                if (!xr.has_summon) { xr.summon = v; xr.has_summon = 1; }
            }
        }
        /* other RULE kinds are ignored here */
    }
    fclose(f);

    /* --- ledger.pdl: SPAWN / CAPTURE / XP / LEVEL --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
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
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            u->has_spawn = 1;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !parse_pair(fields[4], &cx, &cy)) {
                fprintf(stderr, "%s:%ld: bad CAPTURE row\n",
                        ledger_path, lineno);
                return 2;
            }
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[3]);
            u->dead = 1;
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !*fields[1] || !*fields[3]) {
                fprintf(stderr, "%s:%ld: bad REVIVE row\n",
                        ledger_path, lineno);
                return 2;
            }
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            u->dead = 0;
        } else if (strcmp(fields[0], "XP") == 0) {
            long long amt;
            if (nf != 4 || !parse_ll(fields[2], &amt) || amt < 0 ||
                fields[3][0] == '\0') {
                fprintf(stderr, "%s:%ld: bad XP row\n",
                        ledger_path, lineno);
                return 2;
            }
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            u->xp += amt;
        } else if (strcmp(fields[0], "LEVEL") == 0) {
            int lv;
            if (nf != 3 || !parse_int(fields[2], &lv) ||
                lv < 1 || lv > MAX_LEVEL) {
                fprintf(stderr, "%s:%ld: bad LEVEL row\n",
                        ledger_path, lineno);
                return 2;
            }
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            u->level_row = lv;   /* last LEVEL row wins */
            u->has_level = 1;
        }
        /* all other ledger rows are ignored here */
    }
    fclose(f);

    /* --- checks, in the order documented in the header --- */
    Unit *me = unit_find(units, nunits, unit_name);
    if (!me || !me->has_spawn)
        return refuse("NOUNIT");

    const char *slug = sheet_slug(sheets, nsheets, me->name, me->sheet);
    const ClassRec *cls = slug ? class_by_slug(classes, nclasses, slug)
                               : NULL;

    if (is_show) {
        if (!cls) {
            printf("XP | %s | xp=%lld | lv=1 | next=-1 | class=none\n",
                   unit_name, me->xp);
            return 0;
        }
        int lv = derived_level(cls, me->xp);
        long long next = (lv >= MAX_LEVEL) ? -1 : exp_for_level(cls, lv + 1);
        printf("XP | %s | xp=%lld | lv=%d | next=%lld | class=%s\n",
               unit_name, me->xp, lv, next, cls->slug);
        return 0;
    }

    if (me->dead)
        return refuse("DEAD");
    if (!cls)
        return refuse("NORULE");

    if (is_gain) {
        long long amt = 0;
        if (strcmp(source, "capture") == 0)
            amt = xr.capture;
        else if (strcmp(source, "skill") == 0)
            amt = xr.skill;
        else if (strcmp(source, "chest") == 0)
            amt = xr.chest;
        else if (strcmp(source, "harvest") == 0)
            amt = xr.harvest;
        else
            amt = xr.summon;
        long long after = me->xp + amt;
        printf("OK | %s gains %lld xp (%s) | xp_after=%lld | lv_after=%d\n",
               unit_name, amt, source, after, derived_level(cls, after));
        return 0;
    }

    /* levelup */
    {
        int computed = derived_level(cls, me->xp);
        int prev = me->has_level ? me->level_row : 1;
        if (computed <= prev) {
            printf("LEVELUP | %s | lv=%d | nochange\n", unit_name, computed);
            return 0;
        }
        if (!cls->has_param[computed] || !cls->has_param[prev])
            return refuse("NORULE");
        printf("LEVELUP | %s | lv=%d"
               " | mhp%+d | mmp%+d | atk%+d | def%+d | mat%+d | mdf%+d\n",
               unit_name, computed,
               cls->params[computed][0] - cls->params[prev][0],
               cls->params[computed][1] - cls->params[prev][1],
               cls->params[computed][2] - cls->params[prev][2],
               cls->params[computed][3] - cls->params[prev][3],
               cls->params[computed][4] - cls->params[prev][4],
               cls->params[computed][5] - cls->params[prev][5]);
        return 0;
    }
}
