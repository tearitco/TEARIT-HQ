/*
 * chim_stats_op -- Chimochio derive-only statistics op.
 *
 * Usage: chim_stats_op <classes.pdl> <rules.pdl> <ledger.pdl> game
 *        chim_stats_op <classes.pdl> <rules.pdl> <ledger.pdl> pieces
 *        chim_stats_op <classes.pdl> <rules.pdl> <ledger.pdl> piece <unit>
 *        chim_stats_op <classes.pdl> <rules.pdl> <ledger.pdl> html <out.html>
 *
 * Build: gcc -std=c11 -Wall -Wextra -O2 -o chim_stats_op chim_stats_op.c -lm
 *
 * DERIVE ONLY: this op appends NOTHING to classes/rules/ledger (the
 * html verb writes only its <out.html> target, atomically via
 * "<out.html>.tmp" + rename in the same directory).
 *
 * Level derivation is copied from chim_xp_op.c: xp = sum of the unit's
 * XP row amounts; derived level = highest L in 1..99 with the unit's
 * CLASS expForLevel(L) <= xp (RMMV curve, verbatim formula). A unit
 * whose sheet has no RULE | class mapping, or whose slug has no CLASS
 * row with a valid exp= field, prints class=none and lv=1 (chim_xp_op
 * `show` behaviour); its xp total is still the true XP-row sum.
 * LEVEL rows are validated but do NOT set the printed level (XP is
 * the authority, as in chim_xp_op).
 *
 * VERBS / OUTPUT (exit 0):
 *   game:
 *     GAME | turns=<max TURN n, 0 if none> | passes=<n> | moves=<n> |
 *          captures=<n> | skills=<n>
 *     per seat, in seat order (SEAT rows first in file order, then any
 *     SPAWN-only seats in first-spawn order):
 *     SEATSTAT | <seat> | captures=<n> | spawned=<n> | alive=<n>
 *       captures = CAPTURE rows whose attacker unit's (last) SPAWN
 *                  seat is this seat; an attacker with no SPAWN row
 *                  counts nowhere. spawned/alive = spawned units of
 *                  the seat / of those not named as a CAPTURE target.
 *     XPSTAT | <seat> | xp=<sum of XP rows of the seat's spawned units>
 *     RESULT | <winner>
 *       RESULT row present (win_op form below): its winner field.
 *       Else, simplified derivation (OUT rows IGNORED here, unlike
 *       chim_win_op): exactly 1 seat with >=1 living spawned unit ->
 *       that seat; 0 such seats -> draw; otherwise ongoing.
 *     MVP | <unit> | xp=<n>
 *       spawned unit with max XP sum; ties keep first spawn order.
 *       No spawned units: MVP | none | xp=0.
 *   pieces: one PIECE row per spawned unit, in first-spawn order
 *     (a repeated SPAWN keeps its first position; seat/sheet are from
 *     the LAST SPAWN row, as in chim_xp_op / chim_win_op):
 *     PIECE | <unit> | <seat> | <sheet> | class=<slug|none> | lv=<n> |
 *           xp=<n> | moves=<n> | captures=<n> | skills_cast=<n> |
 *           dmg_taken=<n> | heal_taken=<n> | dead=<0|1>
 *       moves/skills_cast = MOVE/SKILL rows naming the unit (field 1);
 *       captures = CAPTURE rows naming the unit as attacker (field 1);
 *       dead = named as CAPTURE target (field 3). EFFECT rows have no
 *       caster field, so no dmg_dealt is claimed: dmg_taken = sum of
 *       -hp_delta over EFFECT rows on this unit with kind=damage,
 *       heal_taken = sum of hp_delta over kind=heal rows (literal sums,
 *       no clamping; other EFFECT kinds count neither).
 *   piece <unit>: the unit's PIECE row, then
 *     HISTORY | <unit> | rows=<n>
 *     HIST | <rowindex> | <verbatim ledger line>
 *       for every ledger line whose trimmed field 1 is the unit, or
 *       whose CAPTURE field 3 is the unit (EFFECT rows name their unit
 *       in field 1, so they are covered by the field-1 rule).
 *       <rowindex> is the 1-based physical line number in the ledger
 *       (blank/comment lines count). Verbatim = the line as read,
 *       minus its trailing newline only.
 *       No SPAWN row for the unit: REFUSE | NOUNIT, exit 3.
 *   html <out.html>: self-contained single-file HTML (inline CSS, no
 *       external references): title, game summary table, per-seat SVG
 *       bar charts (XP and captures), per-piece table (top 20 by XP,
 *       ties in spawn order) and a per-piece XP SVG bar chart, all
 *       from the same derivations above; text values HTML-escaped.
 *       Prints: OK | <out.html> | pieces=<total spawned units>
 *
 * INPUT ROWS READ:
 *   classes.pdl: CLASS | <id> | <slug> | exp=<b>,<e>,<a>,<b2> only
 *     (PARAM and all other rows ignored, unvalidated -- stats need
 *     only the exp= curve). Malformed CLASS rows (wrong field count,
 *     bad id/exp numbers, basis/extra/acc_a < 0, acc_b <= 0, duplicate
 *     CLASS id with exp) are stderr + exit 2, mirroring chim_xp_op.
 *   rules.pdl: RULE | class | <sheet> | <slug> only (first match
 *     wins; malformed such rows exit 2, mirroring chim_xp_op). All
 *     other RULE rows (attack, defence, hp_max, xp amounts) ignored,
 *     unvalidated: no statistic here needs them.
 *   ledger.pdl counted/validated rows (malformed -> stderr, exit 2):
 *     SEAT (seat field non-empty, no duplicate SEAT seat; rest ignored)
 *     SPAWN (nf>=7, fields 5/6 coords and field 4 charIndex ints)
 *     TURN (field 1 int >= 0), PASS (nf>=2)
 *     MOVE (nf>=4, both coordinate pairs parse)
 *     CAPTURE (nf>=5, coordinate pair parses; literal `takes` in
 *       field 2 is NOT validated, as in chim_xp_op)
 *     SKILL (nf>=3, unit/skill non-empty; trailing fields ignored)
 *     EFFECT (nf>=4, hp_delta field 3 is an int)
 *     XP (nf==4, amount int >= 0, source non-empty)
 *     LEVEL (nf==3, level int 1..99)
 *     RESULT (exact chim_win_op form: RESULT | winner | P<n>|draw |
 *       turns | <int> | captures | <text>; duplicate RESULT is bad)
 *   All other ledger rows (INIT, CLOCK, OUT, CHAT, ...) are ignored
 *   and unvalidated. Blank/comment (#) lines are skipped everywhere.
 *
 * Usage errors (wrong argc, unknown verb) and file errors: stderr,
 * exit 2. Files are fully loaded before any REFUSE, so a malformed
 * row anywhere exits 2 before a NOUNIT refusal.
 *
 * Parsing style copied from chim_xp_op.c / chim_win_op.c (trim /
 * split_fields on '|' / parse_int / parse_ll / parse_pair / refuse).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <math.h>

#define LINE_CAP 8192
#define NAME_CAP 256
#define MAX_FIELDS 16
#define MAX_LEVEL 99

typedef struct {
    int id;
    char slug[NAME_CAP];
    int has_exp;
    int basis, extra, acc_a, acc_b;
} ClassRec;

typedef struct {
    char sheet[NAME_CAP];
    char slug[NAME_CAP];
} SheetClass;

typedef struct {
    char name[NAME_CAP];
    char seat[NAME_CAP];          /* last SPAWN row wins */
    char sheet[NAME_CAP];         /* last SPAWN row wins */
    int has_spawn;
    int spawn_order;              /* first SPAWN sequence, -1 if none */
    int dead;
    long long xp;
    long long moves;
    long long captures;
    long long skills_cast;
    long long dmg_taken;
    long long heal_taken;
} Unit;

typedef struct {
    char name[NAME_CAP];
    long long captures;
    long long spawned;
    long long alive;
    long long xp;
} Seat;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_stats_op: %s: %s\n", path, msg);
    exit(2);
}

static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q)
        die2(what, "out of memory");
    return q;
}

static char *xstrdup(const char *s, const char *what)
{
    size_t len = strlen(s) + 1;
    char *p = xrealloc(NULL, len, what);
    memcpy(p, s, len);
    return p;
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

static int nonempty_name(const char *s)
{
    return s && *s && strlen(s) < NAME_CAP;
}

/* "P<n>": 'P' followed by one or more digits, nothing else (win_op). */
static int is_seat_name(const char *s)
{
    if (!s || s[0] != 'P' || !s[1])
        return 0;
    for (size_t i = 1; s[i]; i++)
        if (!isdigit((unsigned char)s[i]))
            return 0;
    return 1;
}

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
    u->spawn_order = -1;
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

static const char *sheet_slug(const SheetClass *arr, size_t n,
                              const char *sheet)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].sheet, sheet) == 0)
            return arr[i].slug;
    return NULL;
}

static long seat_find(const Seat *arr, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(arr[i].name, name) == 0)
            return (long)i;
    return -1;
}

/* RMMV Game_Actor.expForLevel, exactly as in chim_xp_op.c. */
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

/* Class slug (or NULL) + derived level for a unit, xp_op rules. */
static const ClassRec *unit_class(const Unit *u, const SheetClass *sheets,
                                  size_t nsheets, const ClassRec *classes,
                                  size_t nclasses, int *lv_out)
{
    const char *slug = sheet_slug(sheets, nsheets, u->sheet);
    const ClassRec *cls = slug ? class_by_slug(classes, nclasses, slug)
                               : NULL;
    *lv_out = cls ? derived_level(cls, u->xp) : 1;
    return cls;
}

static void print_piece(const Unit *u, const SheetClass *sheets,
                        size_t nsheets, const ClassRec *classes,
                        size_t nclasses)
{
    int lv = 1;
    const ClassRec *cls = unit_class(u, sheets, nsheets, classes,
                                     nclasses, &lv);
    printf("PIECE | %s | %s | %s | class=%s | lv=%d | xp=%lld"
           " | moves=%lld | captures=%lld | skills_cast=%lld"
           " | dmg_taken=%lld | heal_taken=%lld | dead=%d\n",
           u->name, u->seat, u->sheet, cls ? cls->slug : "none", lv,
           u->xp, u->moves, u->captures, u->skills_cast,
           u->dmg_taken, u->heal_taken, u->dead);
}

static const Unit *g_cmp_units;

static int cmp_spawn_order(const void *a, const void *b)
{
    int ia = *(const int *)a;
    int ib = *(const int *)b;
    int d = g_cmp_units[ia].spawn_order - g_cmp_units[ib].spawn_order;
    return (d > 0) - (d < 0);
}

static int cmp_xp_desc(const void *a, const void *b)
{
    int ia = *(const int *)a;
    int ib = *(const int *)b;
    long long xa = g_cmp_units[ia].xp;
    long long xb = g_cmp_units[ib].xp;
    if (xa != xb)
        return (xa < xb) ? 1 : -1;
    return cmp_spawn_order(a, b);
}

/* Indices of spawned units sorted by first-spawn order (malloc'd). */
static int *spawn_order_indices(const Unit *units, size_t nunits,
                                size_t *n_out)
{
    size_t n = 0;
    for (size_t i = 0; i < nunits; i++)
        if (units[i].has_spawn)
            n++;
    int *idx = xrealloc(NULL, (n ? n : 1) * sizeof *idx, "ledger");
    size_t k = 0;
    for (size_t i = 0; i < nunits; i++)
        if (units[i].has_spawn)
            idx[k++] = (int)i;
    g_cmp_units = units;
    if (n > 1)
        qsort(idx, n, sizeof *idx, cmp_spawn_order);
    *n_out = n;
    return idx;
}

static void html_escape(FILE *o, const char *s)
{
    for (; *s; s++) {
        switch (*s) {
        case '&': fputs("&amp;", o); break;
        case '<': fputs("&lt;", o); break;
        case '>': fputs("&gt;", o); break;
        case '"': fputs("&quot;", o); break;
        case '\'': fputs("&#39;", o); break;
        default: fputc((unsigned char)*s, o); break;
        }
    }
}

static int bar_width(long long value, long long maxv)
{
    if (maxv <= 0 || value <= 0)
        return 0;
    double w = (double)value / (double)maxv * 360.0;
    return (int)(w + 0.5);
}

int main(int argc, char **argv)
{
    if ((argc != 5 && argc != 6)) {
        fprintf(stderr,
                "usage: chim_stats_op <classes.pdl> <rules.pdl> <ledger.pdl> game\n"
                "       chim_stats_op <classes.pdl> <rules.pdl> <ledger.pdl> pieces\n"
                "       chim_stats_op <classes.pdl> <rules.pdl> <ledger.pdl> piece <unit>\n"
                "       chim_stats_op <classes.pdl> <rules.pdl> <ledger.pdl> html <out.html>\n");
        return 2;
    }
    const char *classes_path = argv[1];
    const char *rules_path = argv[2];
    const char *ledger_path = argv[3];
    const char *verb = argv[4];
    int is_game = strcmp(verb, "game") == 0;
    int is_pieces = strcmp(verb, "pieces") == 0;
    int is_piece = strcmp(verb, "piece") == 0;
    int is_html = strcmp(verb, "html") == 0;
    if ((!is_game && !is_pieces && !is_piece && !is_html) ||
        ((is_game || is_pieces) && argc != 5) ||
        ((is_piece || is_html) && argc != 6)) {
        fprintf(stderr, "chim_stats_op: bad verb/argc: %s\n", verb);
        return 2;
    }
    const char *piece_name = is_piece ? argv[5] : NULL;
    const char *out_path = is_html ? argv[5] : NULL;

    char line[LINE_CAP];
    long lineno = 0;
    FILE *f;

    /* --- classes.pdl: CLASS rows only (exp curve) --- */
    ClassRec *classes = NULL;
    size_t nclasses = 0, classcap = 0;
    f = open_path(classes_path);
    while (fgets(line, sizeof line, f)) {
        lineno++;
        size_t len = strlen(line);
        if (len == sizeof line - 1 && line[len - 1] != '\n' && !feof(f)) {
            fprintf(stderr, "%s:%ld: line too long\n", classes_path, lineno);
            fclose(f);
            return 2;
        }
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || strcmp(fields[0], "CLASS") != 0)
            continue;   /* PARAM and all other rows ignored here */
        int id;
        if (nf != 4 || !parse_int(fields[1], &id) || id <= 0 ||
            !nonempty_name(fields[2]) || has_space(fields[2])) {
            fprintf(stderr, "%s:%ld: bad CLASS row\n", classes_path, lineno);
            fclose(f);
            return 2;
        }
        ClassRec *c = NULL;
        for (size_t i = 0; i < nclasses; i++)
            if (classes[i].id == id && classes[i].has_exp)
                c = &classes[i];
        if (c) {
            fprintf(stderr, "%s:%ld: duplicate CLASS id %d\n",
                    classes_path, lineno, id);
            fclose(f);
            return 2;
        }
        c = NULL;
        for (size_t i = 0; i < nclasses; i++)
            if (classes[i].id == id)
                c = &classes[i];
        if (!c) {
            if (nclasses == classcap) {
                classcap = classcap ? classcap * 2 : 16;
                classes = xrealloc(classes, classcap * sizeof *classes,
                                   classes_path);
            }
            c = &classes[nclasses];
            memset(c, 0, sizeof *c);
            c->id = id;
            nclasses++;
        }
        if (!parse_exp_field(fields[3], c)) {
            fprintf(stderr, "%s:%ld: bad CLASS exp field '%s'\n",
                    classes_path, lineno, fields[3]);
            fclose(f);
            return 2;
        }
        snprintf(c->slug, sizeof c->slug, "%s", fields[2]);
    }
    fclose(f);

    /* --- rules.pdl: RULE | class rows only --- */
    SheetClass *sheets = NULL;
    size_t nsheets = 0, sheetcap = 0;
    f = open_path(rules_path);
    lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        size_t len = strlen(line);
        if (len == sizeof line - 1 && line[len - 1] != '\n' && !feof(f)) {
            fprintf(stderr, "%s:%ld: line too long\n", rules_path, lineno);
            fclose(f);
            return 2;
        }
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "RULE") != 0 ||
            strcmp(fields[1], "class") != 0)
            continue;   /* all other RULE kinds ignored here */
        if (nf != 4 || !nonempty_name(fields[2]) ||
            !nonempty_name(fields[3]) ||
            has_space(fields[2]) || has_space(fields[3])) {
            fprintf(stderr, "%s:%ld: bad class RULE row\n",
                    rules_path, lineno);
            fclose(f);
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
    }
    fclose(f);

    /* --- ledger.pdl --- */
    Unit *units = NULL;
    size_t nunits = 0, unitcap = 0;
    Seat *seats = NULL;
    size_t nseats = 0, seatcap = 0;
    char **raw = NULL;
    size_t nraw = 0, rawcap = 0;
    long long turns_max = 0, n_pass = 0, n_move = 0, n_capture = 0,
              n_skill = 0;
    int next_spawn_order = 0;
    char result_winner[NAME_CAP] = "";
    int have_result = 0;

    f = open_path(ledger_path);
    lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        size_t len = strlen(line);
        if (len == sizeof line - 1 && line[len - 1] != '\n' && !feof(f)) {
            fprintf(stderr, "%s:%ld: line too long\n", ledger_path, lineno);
            fclose(f);
            return 2;
        }
        /* keep the verbatim line (minus trailing newline) for HIST */
        {
            char saved[LINE_CAP];
            snprintf(saved, sizeof saved, "%s", line);
            size_t sl = strlen(saved);
            while (sl > 0 && (saved[sl - 1] == '\n' || saved[sl - 1] == '\r'))
                saved[--sl] = '\0';
            if (nraw == rawcap) {
                rawcap = rawcap ? rawcap * 2 : 64;
                raw = xrealloc(raw, rawcap * sizeof *raw, ledger_path);
            }
            raw[nraw++] = xstrdup(saved, ledger_path);
        }
        char *t = trim(line);
        if (*t == '\0' || *t == '#')
            continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1 || nf > MAX_FIELDS) {
            fprintf(stderr, "%s:%ld: bad ledger row\n", ledger_path, lineno);
            fclose(f);
            return 2;
        }
#define BADROW(what) do { \
        fprintf(stderr, "%s:%ld: bad %s row\n", ledger_path, lineno, what); \
        fclose(f); return 2; } while (0)
        if (strcmp(fields[0], "SEAT") == 0) {
            if (nf < 2 || !nonempty_name(fields[1]))
                BADROW("SEAT");
            if (seat_find(seats, nseats, fields[1]) >= 0)
                BADROW("SEAT (duplicate seat)");
            if (nseats == seatcap) {
                seatcap = seatcap ? seatcap * 2 : 8;
                seats = xrealloc(seats, seatcap * sizeof *seats,
                                 ledger_path);
            }
            memset(&seats[nseats], 0, sizeof seats[nseats]);
            snprintf(seats[nseats].name, sizeof seats[nseats].name,
                     "%s", fields[1]);
            nseats++;
        } else if (strcmp(fields[0], "SPAWN") == 0) {
            int ci, sx, sy;
            if (nf < 7 || !nonempty_name(fields[1]) ||
                !nonempty_name(fields[2]) || !nonempty_name(fields[3]) ||
                !parse_int(fields[4], &ci) || !parse_int(fields[5], &sx) ||
                !parse_int(fields[6], &sy))
                BADROW("SPAWN");
            (void)ci; (void)sx; (void)sy;
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            snprintf(u->seat, sizeof u->seat, "%s", fields[2]);
            snprintf(u->sheet, sizeof u->sheet, "%s", fields[3]);
            if (!u->has_spawn) {
                u->has_spawn = 1;
                u->spawn_order = next_spawn_order++;
            }
        } else if (strcmp(fields[0], "TURN") == 0) {
            long long n;
            if (nf < 2 || !parse_ll(fields[1], &n) || n < 0)
                BADROW("TURN");
            if (n > turns_max)
                turns_max = n;
        } else if (strcmp(fields[0], "PASS") == 0) {
            if (nf < 2 || !*fields[1])
                BADROW("PASS");
            n_pass++;
        } else if (strcmp(fields[0], "MOVE") == 0) {
            int x0, y0, x1, y1;
            if (nf < 4 || !nonempty_name(fields[1]) ||
                !parse_pair(fields[2], &x0, &y0) ||
                !parse_pair(fields[3], &x1, &y1))
                BADROW("MOVE");
            (void)x0; (void)y0; (void)x1; (void)y1;
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            u->moves++;
            n_move++;
        } else if (strcmp(fields[0], "CAPTURE") == 0) {
            int cx, cy;
            if (nf < 5 || !nonempty_name(fields[1]) ||
                !nonempty_name(fields[3]) ||
                !parse_pair(fields[4], &cx, &cy))
                BADROW("CAPTURE");
            (void)cx; (void)cy;
            Unit *a = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            a->captures++;
            Unit *d = unit_find_or_add(&units, &nunits, &unitcap, fields[3]);
            d->dead = 1;
            n_capture++;
        } else if (strcmp(fields[0], "REVIVE") == 0) {
            /* REVIVE | <target> | by | <unit>: un-dead the target (CAPTURE
             * after REVIVE makes it dead again, file order). */
            if (nf != 4 || strcmp(fields[2], "by") != 0 ||
                !nonempty_name(fields[1]) || !nonempty_name(fields[3]))
                BADROW("REVIVE");
            Unit *d = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            d->dead = 0;
        } else if (strcmp(fields[0], "SKILL") == 0) {
            if (nf < 3 || !nonempty_name(fields[1]) ||
                !nonempty_name(fields[2]))
                BADROW("SKILL");
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            u->skills_cast++;
            n_skill++;
        } else if (strcmp(fields[0], "EFFECT") == 0) {
            long long hp;
            if (nf < 4 || !nonempty_name(fields[1]) ||
                !*fields[2] || !parse_ll(fields[3], &hp))
                BADROW("EFFECT");
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            if (strcmp(fields[2], "damage") == 0)
                u->dmg_taken += -hp;
            else if (strcmp(fields[2], "heal") == 0)
                u->heal_taken += hp;
            else if (hp > 0 && strcmp(fields[2], "loyalty") != 0 &&
                     strcmp(fields[2], "needs") != 0)
                u->heal_taken += hp; /* eat/drink/sleep/levelup/revive heals */
        } else if (strcmp(fields[0], "XP") == 0) {
            long long amt;
            if (nf != 4 || !parse_ll(fields[2], &amt) || amt < 0 ||
                fields[3][0] == '\0')
                BADROW("XP");
            Unit *u = unit_find_or_add(&units, &nunits, &unitcap, fields[1]);
            u->xp += amt;
        } else if (strcmp(fields[0], "LEVEL") == 0) {
            int lv;
            if (nf != 3 || !parse_int(fields[2], &lv) ||
                lv < 1 || lv > MAX_LEVEL)
                BADROW("LEVEL");
            /* validated only: derived level comes from XP (xp_op rule) */
        } else if (strcmp(fields[0], "RESULT") == 0) {
            int turns;
            if (have_result)
                BADROW("RESULT (duplicate RESULT row)");
            if (nf != 7 || strcmp(fields[1], "winner") != 0 ||
                !nonempty_name(fields[2]) ||
                (strcmp(fields[2], "draw") != 0 &&
                 !is_seat_name(fields[2])) ||
                strcmp(fields[3], "turns") != 0 ||
                !parse_int(fields[4], &turns) ||
                strcmp(fields[5], "captures") != 0 ||
                !*fields[6])
                BADROW("RESULT");
            (void)turns;
            snprintf(result_winner, sizeof result_winner, "%s", fields[2]);
            have_result = 1;
        }
        /* all other rows ignored, unvalidated (see header) */
#undef BADROW
    }
    fclose(f);

    /* --- spawn-ordered pieces; append SPAWN-only seats --- */
    size_t nspawned = 0;
    int *spawn_idx = spawn_order_indices(units, nunits, &nspawned);
    for (size_t i = 0; i < nspawned; i++) {
        const char *sn = units[spawn_idx[i]].seat;
        if (seat_find(seats, nseats, sn) < 0) {
            if (nseats == seatcap) {
                seatcap = seatcap ? seatcap * 2 : 8;
                seats = xrealloc(seats, seatcap * sizeof *seats,
                                 ledger_path);
            }
            memset(&seats[nseats], 0, sizeof seats[nseats]);
            snprintf(seats[nseats].name, sizeof seats[nseats].name,
                     "%s", sn);
            nseats++;
        }
    }
    for (size_t i = 0; i < nspawned; i++) {
        Unit *u = &units[spawn_idx[i]];
        long s = seat_find(seats, nseats, u->seat);
        if (s >= 0) {
            seats[s].spawned++;
            seats[s].xp += u->xp;
            if (!u->dead)
                seats[s].alive++;
        }
    }
    for (size_t i = 0; i < nunits; i++) {
        if (!units[i].has_spawn || units[i].captures == 0)
            continue;
        long s = seat_find(seats, nseats, units[i].seat);
        if (s >= 0)
            seats[s].captures += units[i].captures;
    }

    /* --- RESULT derivation (simplified, see header) --- */
    char result_out[NAME_CAP];
    if (have_result) {
        snprintf(result_out, sizeof result_out, "%s", result_winner);
    } else {
        long alive_seats = 0;
        const char *only = NULL;
        for (size_t i = 0; i < nseats; i++)
            if (seats[i].alive > 0) {
                alive_seats++;
                only = seats[i].name;
            }
        if (alive_seats == 1)
            snprintf(result_out, sizeof result_out, "%s", only);
        else if (alive_seats == 0)
            snprintf(result_out, sizeof result_out, "draw");
        else
            snprintf(result_out, sizeof result_out, "ongoing");
    }

    /* --- MVP: max XP, ties keep first spawn order --- */
    const Unit *mvp = NULL;
    for (size_t i = 0; i < nspawned; i++) {
        const Unit *u = &units[spawn_idx[i]];
        if (!mvp || u->xp > mvp->xp)
            mvp = u;
    }

    int rc = 0;
    if (is_game) {
        printf("GAME | turns=%lld | passes=%lld | moves=%lld"
               " | captures=%lld | skills=%lld\n",
               turns_max, n_pass, n_move, n_capture, n_skill);
        for (size_t i = 0; i < nseats; i++) {
            printf("SEATSTAT | %s | captures=%lld | spawned=%lld"
                   " | alive=%lld\n",
                   seats[i].name, seats[i].captures, seats[i].spawned,
                   seats[i].alive);
            printf("XPSTAT | %s | xp=%lld\n", seats[i].name, seats[i].xp);
        }
        printf("RESULT | %s\n", result_out);
        if (mvp)
            printf("MVP | %s | xp=%lld\n", mvp->name, mvp->xp);
        else
            printf("MVP | none | xp=0\n");
    } else if (is_pieces) {
        for (size_t i = 0; i < nspawned; i++)
            print_piece(&units[spawn_idx[i]], sheets, nsheets, classes,
                        nclasses);
    } else if (is_piece) {
        Unit *me = unit_find(units, nunits, piece_name);
        if (!me || !me->has_spawn) {
            printf("REFUSE | NOUNIT\n");
            rc = 3;
        } else {
            print_piece(me, sheets, nsheets, classes, nclasses);
            size_t *hits = NULL;
            size_t nhits = 0, hitcap = 0;
            for (size_t i = 0; i < nraw; i++) {
                char buf[LINE_CAP];
                snprintf(buf, sizeof buf, "%s", raw[i]);
                char *t = trim(buf);
                if (*t == '\0' || *t == '#')
                    continue;
                char *fields[MAX_FIELDS];
                int nf = split_fields(t, fields, MAX_FIELDS);
                int hit = 0;
                if (nf >= 2 && strcmp(fields[1], piece_name) == 0)
                    hit = 1;
                if (!hit && nf >= 4 &&
                    strcmp(fields[0], "CAPTURE") == 0 &&
                    strcmp(fields[3], piece_name) == 0)
                    hit = 1;
                if (hit) {
                    if (nhits == hitcap) {
                        hitcap = hitcap ? hitcap * 2 : 16;
                        hits = xrealloc(hits, hitcap * sizeof *hits,
                                        ledger_path);
                    }
                    hits[nhits++] = i;
                }
            }
            printf("HISTORY | %s | rows=%zu\n", piece_name, nhits);
            for (size_t i = 0; i < nhits; i++)
                printf("HIST | %zu | %s\n", hits[i] + 1, raw[hits[i]]);
            free(hits);
        }
    } else { /* html */
        size_t ntop = nspawned < 20 ? nspawned : 20;
        int *top = xrealloc(NULL, (nspawned ? nspawned : 1) * sizeof *top,
                            ledger_path);
        for (size_t i = 0; i < nspawned; i++)
            top[i] = spawn_idx[i];
        g_cmp_units = units;
        if (nspawned > 1)
            qsort(top, nspawned, sizeof *top, cmp_xp_desc);

        long long seat_xp_max = 0, seat_cap_max = 0, piece_xp_max = 0;
        for (size_t i = 0; i < nseats; i++) {
            if (seats[i].xp > seat_xp_max)
                seat_xp_max = seats[i].xp;
            if (seats[i].captures > seat_cap_max)
                seat_cap_max = seats[i].captures;
        }
        for (size_t i = 0; i < ntop; i++)
            if (units[top[i]].xp > piece_xp_max)
                piece_xp_max = units[top[i]].xp;

        char *tmp_path = xrealloc(NULL, strlen(out_path) + 5,
                                  out_path);
        sprintf(tmp_path, "%s.tmp", out_path);
        FILE *o = fopen(tmp_path, "w");
        if (!o) {
            fprintf(stderr, "chim_stats_op: %s: cannot open for write\n",
                    tmp_path);
            free(tmp_path);
            free(top);
            rc = 2;
        } else {
            fputs("<!DOCTYPE html>\n"
                  "<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
                  "<title>Chimochio Stats</title>\n"
                  "<style>\n"
                  "body{font-family:sans-serif;margin:2em;color:#222}\n"
                  "table{border-collapse:collapse;margin:1em 0}\n"
                  "th,td{border:1px solid #999;padding:4px 8px;text-align:left}\n"
                  "th{background:#eee}\n"
                  ".bar-xp{fill:#36c}.bar-cap{fill:#c63}.bar-pc{fill:#393}\n"
                  "</style>\n</head>\n<body>\n"
                  "<h1>Chimochio Stats</h1>\n", o);
            fputs("<p>RESULT: ", o);
            html_escape(o, result_out);
            fputs("</p>\n<p>MVP: ", o);
            if (mvp) {
                html_escape(o, mvp->name);
                fprintf(o, " (xp=%lld)", mvp->xp);
            } else {
                fputs("none (xp=0)", o);
            }
            fputs("</p>\n<h2>Game summary</h2>\n"
                  "<table>\n<tr><th>Metric</th><th>Value</th></tr>\n", o);
            fprintf(o, "<tr><td>turns</td><td>%lld</td></tr>\n", turns_max);
            fprintf(o, "<tr><td>passes</td><td>%lld</td></tr>\n", n_pass);
            fprintf(o, "<tr><td>moves</td><td>%lld</td></tr>\n", n_move);
            fprintf(o, "<tr><td>captures</td><td>%lld</td></tr>\n",
                    n_capture);
            fprintf(o, "<tr><td>skills</td><td>%lld</td></tr>\n", n_skill);
            fputs("<tr><td>result</td><td>", o);
            html_escape(o, result_out);
            fputs("</td></tr>\n<tr><td>mvp</td><td>", o);
            if (mvp)
                html_escape(o, mvp->name);
            else
                fputs("none", o);
            fprintf(o, "</td></tr>\n</table>\n");

            fputs("<h2>Seats</h2>\n<table>\n"
                  "<tr><th>Seat</th><th>Captures</th><th>Spawned</th>"
                  "<th>Alive</th><th>XP</th></tr>\n", o);
            for (size_t i = 0; i < nseats; i++) {
                fputs("<tr><td>", o);
                html_escape(o, seats[i].name);
                fprintf(o, "</td><td>%lld</td><td>%lld</td>"
                           "<td>%lld</td><td>%lld</td></tr>\n",
                        seats[i].captures, seats[i].spawned,
                        seats[i].alive, seats[i].xp);
            }
            fputs("</table>\n", o);

            fprintf(o, "<h3>XP per seat</h3>\n<svg width=\"480\" "
                       "height=\"%zu\">\n",
                    nseats * 24 + 4);
            for (size_t i = 0; i < nseats; i++) {
                int y = (int)i * 24;
                fputs("<text x=\"0\" y=\"", o);
                fprintf(o, "%d\" font-size=\"12\">", y + 13);
                html_escape(o, seats[i].name);
                fprintf(o, "</text><rect class=\"bar-xp\" x=\"50\" y=\"%d\" "
                          "width=\"%d\" height=\"16\"></rect>"
                          "<text x=\"%d\" y=\"%d\" font-size=\"12\">%lld</text>\n",
                        y, bar_width(seats[i].xp, seat_xp_max),
                        56 + bar_width(seats[i].xp, seat_xp_max), y + 13,
                        seats[i].xp);
            }
            fputs("</svg>\n", o);

            fprintf(o, "<h3>Captures per seat</h3>\n<svg width=\"480\" "
                       "height=\"%zu\">\n",
                    nseats * 24 + 4);
            for (size_t i = 0; i < nseats; i++) {
                int y = (int)i * 24;
                fputs("<text x=\"0\" y=\"", o);
                fprintf(o, "%d\" font-size=\"12\">", y + 13);
                html_escape(o, seats[i].name);
                fprintf(o, "</text><rect class=\"bar-cap\" x=\"50\" y=\"%d\" "
                          "width=\"%d\" height=\"16\"></rect>"
                          "<text x=\"%d\" y=\"%d\" font-size=\"12\">%lld</text>\n",
                        y, bar_width(seats[i].captures, seat_cap_max),
                        56 + bar_width(seats[i].captures, seat_cap_max),
                        y + 13, seats[i].captures);
            }
            fputs("</svg>\n", o);

            fputs("<h2>Pieces (top 20 by XP)</h2>\n<table>\n"
                  "<tr><th>Unit</th><th>Seat</th><th>Sheet</th>"
                  "<th>Class</th><th>LV</th><th>XP</th><th>Moves</th>"
                  "<th>Captures</th><th>Skills cast</th><th>Damage taken</th>"
                  "<th>Heal taken</th><th>Dead</th></tr>\n", o);
            for (size_t i = 0; i < ntop; i++) {
                Unit *u = &units[top[i]];
                int lv = 1;
                const ClassRec *cls = unit_class(u, sheets, nsheets,
                                                 classes, nclasses, &lv);
                fputs("<tr><td>", o);
                html_escape(o, u->name);
                fputs("</td><td>", o);
                html_escape(o, u->seat);
                fputs("</td><td>", o);
                html_escape(o, u->sheet);
                fputs("</td><td>", o);
                html_escape(o, cls ? cls->slug : "none");
                fprintf(o, "</td><td>%d</td><td>%lld</td><td>%lld</td>"
                           "<td>%lld</td><td>%lld</td><td>%lld</td>"
                           "<td>%lld</td><td>%d</td></tr>\n",
                        lv, u->xp, u->moves, u->captures,
                        u->skills_cast, u->dmg_taken, u->heal_taken,
                        u->dead);
            }
            fputs("</table>\n", o);

            fprintf(o, "<h3>Piece XP</h3>\n<svg width=\"480\" "
                       "height=\"%zu\">\n",
                    ntop * 24 + 4);
            for (size_t i = 0; i < ntop; i++) {
                Unit *u = &units[top[i]];
                int y = (int)i * 24;
                fputs("<text x=\"0\" y=\"", o);
                fprintf(o, "%d\" font-size=\"12\">", y + 13);
                html_escape(o, u->name);
                fprintf(o, "</text><rect class=\"bar-pc\" x=\"150\" y=\"%d\" "
                          "width=\"%d\" height=\"16\"></rect>"
                          "<text x=\"%d\" y=\"%d\" font-size=\"12\">%lld</text>\n",
                        y, bar_width(u->xp, piece_xp_max),
                        156 + bar_width(u->xp, piece_xp_max), y + 13,
                        u->xp);
            }
            fputs("</svg>\n</body>\n</html>\n", o);

            if (fclose(o) != 0 || rename(tmp_path, out_path) != 0) {
                fprintf(stderr, "chim_stats_op: %s: cannot write "
                        "(fclose/rename failed)\n", out_path);
                remove(tmp_path);
                rc = 2;
            } else {
                printf("OK | %s | pieces=%zu\n", out_path, nspawned);
            }
            free(tmp_path);
        }
        free(top);
    }

    for (size_t i = 0; i < nraw; i++)
        free(raw[i]);
    free(raw);
    free(spawn_idx);
    free(seats);
    free(units);
    free(sheets);
    free(classes);
    return rc;
}
