/*
 * chim_pieces_op -- outside-game piece registry + modding for Chimochio.
 *
 * Train / mod individual named pieces OUTSIDE a match, intuitively and
 * data-first: one plain-text registry (pieces.pdl) holds one row per
 * named unit event, copied from the map, and the owner (or a trainer
 * window) edits that row.  This op generates the registry, lists it,
 * shows one piece with its derived class curve, mods fields with
 * validation, and "applies" the registry back toward match rules.
 *
 * Usage:
 *   chim_pieces_op <mapdir> <rules.pdl> <classes.pdl> <pieces.pdl> <verb> [args]
 *     <mapdir>     map folder holding events.txt (+ optional names.pdl);
 *                  used only by `gen`.
 *     <rules.pdl>  per-sheet numbers, class map, range_lim rows, skills.
 *     <classes.pdl> CLASS / PARAM rows (RMMV conversion; see chim_xp_op).
 *     <pieces.pdl> the moddable registry this op reads/writes (gen's
 *                  <out.pdl> argument is where a fresh registry goes;
 *                  conventionally the same path).
 *
 * REGISTRY ROW (one row per named unit event, fixed field order):
 *   PIECE | <unit-slug> | sheet=<s> | char=<n> | x=<x> | y=<y> |
 *         class=<slug> | atk=<n> | def=<n> | move=<n> | range=<n> |
 *         hp=<n> | skills=<csv-of-skill-names-or-dash>
 *   sheet/char/x/y are copied from the map event; class is the rules
 *   sheet->class slug (or `none` when the sheet has no class row);
 *   atk/def/hp are the sheet's RULE attack/defence/hp_max rows;
 *   move is the sheet's RULE move_points row (the sheet budget);
 *   range is the per-unit budget: the form's RULE range_lim row for
 *   this unit slug when one exists, else the sheet move_points.
 *   skills starts as `-` (none) and is filled only by `mod`.
 *
 * VERBS:
 *   gen <out.pdl>
 *     Build the registry from <mapdir>/events.txt + names.pdl.
 *     Unit filter mirrors chim_play_op start: an event is a piece iff
 *     its sheet's FIRST RULE | unit_sheet | <sheet> | <n> row is 1.
 *     Unlike play start, gen includes ALL such events (alpha map071:
 *     114 events -> 76 pieces), including the parked summons that play
 *     start skips (8 of them, 76 -> 68 spawn) -- a trainer must be able
 *     to mod a summon before it exists in a match.  Unit slugs mirror
 *     play start's slugify + de-duplication: slugify the RPG Maker
 *     event name (matched to the event by x,y,sheet in file order,
 *     first unmatched wins), duplicate base slugs get _2, _3, ... by
 *     occurrence count; an empty slug falls back to <sheet>-<n> with n
 *     the per-sheet spawn ordinal.  Missing per-sheet attack/defence/
 *     hp_max/move_points rows are a file error (exit 2), never a guess.
 *     Writes <out.pdl> atomically (temp file + rename), then prints
 *     "GEN | <out> | pieces=<n>".
 *   list
 *     Validate every PIECE row of pieces.pdl (shape, field order,
 *     integer ranges, skill-token shape, no duplicate unit slug) and
 *     print the rows verbatim.  Malformed -> stderr, exit 2.
 *   show <unit>
 *     Print the piece's PIECE row, then its derived class line:
 *       CLASSLV | <class-slug> | lv1 mhp=.. atk=.. def=.. |
 *                              lv99 mhp=.. atk=.. def=..
 *     (PARAM rows of the FIRST CLASS record carrying that slug, the
 *     chim_xp_op lookup: mhp/atk/def are PARAM fields 1/3/4.)
 *     Unknown unit -> "REFUSE | NOUNIT", exit 3.
 *     class=none, a class slug no CLASS row carries, or a missing
 *     lv1/lv99 PARAM row -> the PIECE row still prints, then
 *     "REFUSE | NORULE", exit 3 (documented decision: the row is
 *     useful, the curve is what is missing).
 *   mod <unit> <field>=<value> ...
 *     Fields: class, atk, def, move, range, hp, skills.
 *       class  value must be a slug carried by a CLASS row in
 *              classes.pdl (`none` is refused here: clearing a class
 *              is a hand edit of the registry, not a mod verb).
 *       atk/def/move/range  integers 0..999.
 *       hp     integer 1..999.
 *       skills `-` clears; otherwise a CSV of tokens, every token
 *              must name a RULE | skill | <token> row in rules.pdl
 *              (bolt/mend/fire/heal in the live rules).
 *     Refusals (stdout "REFUSE | <CODE>", exit 3, pieces.pdl byte-
 *     identical -- every assignment is validated before any write):
 *       NOUNIT?   (no; see order) -- unknown unit: NOUNIT
 *       BADFIELD  unknown field name, or an assignment with no '='
 *       BADVALUE  integer unparseable / out of range, empty value,
 *                 empty or duplicate skill token, malformed token
 *       NOCLASS   class value not carried by any CLASS row
 *       NOSKILL   a well-formed skill token with no RULE | skill row
 *     Check order: files load (exit 2 on malformed), then NOUNIT,
 *     then assignments in argument order (first failure wins).
 *     On success pieces.pdl is rewritten atomically (temp + rename;
 *     non-PIECE lines such as comments are preserved verbatim, the
 *     modded row is rewritten in canonical form) and the op prints
 *       MODDED | <unit> | <field>=<value> | ...
 *     with one ` | ` segment per assignment argument, in order.
 *   apply <out_rules.pdl>
 *     Emit a shadow rules file placing the registry in front of the
 *     real rules.  Every consumer op looks a per-unit override up FIRST
 *     by the UNIT NAME and only then by sheet (exact first match), so
 *     this file must be placed FIRST in the rules search order:
 *       chim_capture/chim_capture2  attack, defence, hp_max,
 *                                   loyalty_start (capture2)
 *       chim_skill                  hp_max, mp_max, mp_start
 *       chim_move / chim_ai3        range_lim (every piece) and
 *                                   move_points
 *       chim_xp   / chim_ai3        class
 *     One range_lim row per piece is always written; attack, defence,
 *     hp_max, move_points and class rows are written only when the
 *     piece value DIFFERS from its sheet default (a file with no unit
 *     rows therefore behaves exactly like the sheet-only rules).
 *     skills stays registry-only: no op consumes a per-unit skill row.
 *     Legacy behaviour is unchanged when this file is absent.
 *     The output file carries this note as comments plus the rows;
 *     stdout gets one
 *       MODS | <unit> | atk=.. def=.. hp=.. class=.. skills=..
 *     report line per piece, then
 *       APPLIED | <out> | range_rows=<n>
 *     Written atomically (temp + rename).
 *
 * File / usage errors: message to stderr, exit 2.
 * Refusals: "REFUSE | <CODE>" on stdout, exit 3.
 *
 * Build: gcc -std=c11 -Wall -Wextra -O2 -o chim_pieces_op chim_pieces_op.c
 *
 * Parsing style copied from chim_play_op / chim_xp_op / chim_move_op:
 * trim / split_fields on '|' / strict int parse / first-match RULE
 * lookup / slugify verbatim from chim_play_op.
 */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <unistd.h>

#define LINE_CAP 8192
#define NAME_CAP 128
#define SKILLS_CAP 512
#define MAX_FIELDS 16

/* ---------------- small helpers (house style) ---------------- */

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_pieces_op: %s: %s\n", path, msg);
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

static int has_space(const char *s)
{
    for (; *s; s++)
        if (isspace((unsigned char)*s))
            return 1;
    return 0;
}

static int refuse(const char *code)
{
    printf("REFUSE | %s\n", code);
    return 3;
}

static void join_path(char *buf, size_t cap, const char *dir, const char *name)
{
    size_t dlen = strlen(dir);
    int need_slash = (dlen > 0 && dir[dlen - 1] != '/');
    int n = snprintf(buf, cap, "%s%s%s", dir, need_slash ? "/" : "", name);
    if (n < 0 || (size_t)n >= cap) {
        fprintf(stderr, "chim_pieces_op: path too long: %s/%s\n", dir, name);
        exit(2);
    }
}

/* Atomic output: write to "<dest>.tmp<pid>", then rename over dest. */
static FILE *open_tmp(const char *dest, char *tmp, size_t cap)
{
    int n = snprintf(tmp, cap, "%s.tmp%ld", dest, (long)getpid());
    if (n < 0 || (size_t)n >= cap)
        die2(dest, "path too long for temp file");
    FILE *f = fopen(tmp, "w");
    if (!f)
        die2(tmp, strerror(errno));
    return f;
}

static void close_tmp(FILE *f, const char *tmp, const char *dest)
{
    if (fclose(f) != 0) {
        int e = errno;
        remove(tmp);
        die2(tmp, strerror(e));
    }
    if (rename(tmp, dest) != 0) {
        int e = errno;
        remove(tmp);
        die2(dest, strerror(e));
    }
}

static void put_line(FILE *f, const char *dest, const char *line)
{
    if (fputs(line, f) == EOF || fputc('\n', f) == EOF) {
        int e = errno;
        fclose(f);
        die2(dest, strerror(e));
    }
}

/* Slugify verbatim from chim_play_op.c (event name -> unit id). */
static void slugify(const char *in, char *out, size_t cap)
{
    size_t n = 0; int last_us = 1; /* suppress leading '_' */
    for (const char *s = in; *s && n + 1 < cap; s++) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out[n++] = c; last_us = 0;
        } else if (!last_us) {
            out[n++] = '_'; last_us = 1;
        }
    }
    while (n > 0 && out[n - 1] == '_') n--;
    out[n] = 0;
}

/* cand = "<base>_<suffix>", refusing (exit 2) if it cannot fit. */
static void slug_with_suffix(char *cand, size_t cap, const char *base,
                             int suffix)
{
    char num[16];
    int nn = snprintf(num, sizeof num, "%d", suffix);
    if (nn < 0 || (size_t)nn >= sizeof num)
        die2(base, "slug suffix out of range");
    size_t bl = strlen(base), nl = strlen(num);
    if (bl + 1 + nl >= cap)
        die2(base, "slug too long with suffix");
    memcpy(cand, base, bl);
    cand[bl] = '_';
    memcpy(cand + bl + 1, num, nl + 1);
}

/* ---------------- rules.pdl ---------------- */

typedef struct {
    char sheet[NAME_CAP];
    int has_unit, is_unit;
    int has_attack, attack;
    int has_defence, defence;
    int has_hp_max, hp_max;
    int has_move_points, move_points;
    int has_class;
    char class_slug[NAME_CAP];
} SheetRule;

typedef struct {
    char unit[NAME_CAP];
    int range_lim;
} RangeLim;

typedef struct {
    SheetRule *sheets; size_t nsheets, sheetcap;
    RangeLim *lims; size_t nlims, limcap;
    char (*skills)[NAME_CAP]; size_t nskills, skillcap;
} Rules;

static SheetRule *sheet_rule(Rules *r, const char *sheet)
{
    for (size_t i = 0; i < r->nsheets; i++)
        if (strcmp(r->sheets[i].sheet, sheet) == 0)
            return &r->sheets[i];
    return NULL;
}

static SheetRule *sheet_rule_add(Rules *r, const char *sheet)
{
    SheetRule *s = sheet_rule(r, sheet);
    if (s)
        return s;
    if (r->nsheets == r->sheetcap) {
        r->sheetcap = r->sheetcap ? r->sheetcap * 2 : 16;
        r->sheets = xrealloc(r->sheets, r->sheetcap * sizeof *r->sheets,
                             "rules sheets");
    }
    s = &r->sheets[r->nsheets++];
    memset(s, 0, sizeof *s);
    snprintf(s->sheet, sizeof s->sheet, "%s", sheet);
    return s;
}

static const RangeLim *range_lim_find(const Rules *r, const char *unit)
{
    for (size_t i = 0; i < r->nlims; i++)
        if (strcmp(r->lims[i].unit, unit) == 0)
            return &r->lims[i];
    return NULL;
}

static int skill_known(const Rules *r, const char *name)
{
    for (size_t i = 0; i < r->nskills; i++)
        if (strcmp(r->skills[i], name) == 0)
            return 1;
    return 0;
}

/* First match wins for every kind (the play/move/xp ops' convention).
 * Malformed rows of the kinds this op reads are exit 2; all other
 * RULE kinds are ignored, not even validated. */
static void load_rules(const char *path, Rules *r)
{
    memset(r, 0, sizeof *r);
    FILE *f = open_path(path);
    char line[LINE_CAP];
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
        const char *kind = fields[1];
        int is_num = strcmp(kind, "unit_sheet") == 0 ||
                     strcmp(kind, "attack") == 0 ||
                     strcmp(kind, "defence") == 0 ||
                     strcmp(kind, "hp_max") == 0 ||
                     strcmp(kind, "move_points") == 0 ||
                     strcmp(kind, "range_lim") == 0;
        if (is_num) {
            int v;
            if (nf != 4 || fields[2][0] == '\0' || has_space(fields[2]) ||
                !parse_int(fields[3], &v)) {
                fprintf(stderr, "%s:%ld: bad %s RULE row\n",
                        path, lineno, kind);
                fclose(f);
                exit(2);
            }
            if (strcmp(kind, "range_lim") == 0) {
                if (!range_lim_find(r, fields[2])) {
                    if (r->nlims == r->limcap) {
                        r->limcap = r->limcap ? r->limcap * 2 : 16;
                        r->lims = xrealloc(r->lims,
                                           r->limcap * sizeof *r->lims,
                                           path);
                    }
                    snprintf(r->lims[r->nlims].unit,
                             sizeof r->lims[r->nlims].unit, "%s", fields[2]);
                    r->lims[r->nlims].range_lim = v;
                    r->nlims++;
                }
            } else {
                SheetRule *s = sheet_rule_add(r, fields[2]);
                if (strcmp(kind, "unit_sheet") == 0) {
                    if (!s->has_unit) { s->has_unit = 1; s->is_unit = (v == 1); }
                } else if (strcmp(kind, "attack") == 0) {
                    if (!s->has_attack) { s->has_attack = 1; s->attack = v; }
                } else if (strcmp(kind, "defence") == 0) {
                    if (!s->has_defence) { s->has_defence = 1; s->defence = v; }
                } else if (strcmp(kind, "hp_max") == 0) {
                    if (!s->has_hp_max) { s->has_hp_max = 1; s->hp_max = v; }
                } else {
                    if (!s->has_move_points) {
                        s->has_move_points = 1; s->move_points = v;
                    }
                }
            }
        } else if (strcmp(kind, "class") == 0) {
            if (nf != 4 || fields[2][0] == '\0' || fields[3][0] == '\0' ||
                has_space(fields[2]) || has_space(fields[3])) {
                fprintf(stderr, "%s:%ld: bad class RULE row\n",
                        path, lineno);
                fclose(f);
                exit(2);
            }
            SheetRule *s = sheet_rule_add(r, fields[2]);
            if (!s->has_class) {
                s->has_class = 1;
                snprintf(s->class_slug, sizeof s->class_slug, "%s", fields[3]);
            }
        } else if (strcmp(kind, "skill") == 0) {
            if (nf < 3 || fields[2][0] == '\0' || has_space(fields[2])) {
                fprintf(stderr, "%s:%ld: bad skill RULE row\n",
                        path, lineno);
                fclose(f);
                exit(2);
            }
            if (!skill_known(r, fields[2])) {
                if (r->nskills == r->skillcap) {
                    r->skillcap = r->skillcap ? r->skillcap * 2 : 16;
                    r->skills = xrealloc(r->skills,
                                         r->skillcap * sizeof *r->skills,
                                         path);
                }
                snprintf(r->skills[r->nskills], sizeof r->skills[r->nskills],
                         "%s", fields[2]);
                r->nskills++;
            }
        }
        /* every other RULE kind: ignored */
    }
    fclose(f);
}

/* ---------------- classes.pdl (chim_xp_op shape) ---------------- */

#define MAX_LEVEL 99
#define NSTAT 6

typedef struct {
    int id;
    char slug[NAME_CAP];
    int has_class;
    int params[MAX_LEVEL + 1][NSTAT]; /* index by level 1..99 */
    int has_param[MAX_LEVEL + 1];
} ClassRec;

typedef struct {
    ClassRec *recs; size_t n, cap;
} Classes;

static ClassRec *class_by_id(Classes *cs, int id)
{
    for (size_t i = 0; i < cs->n; i++)
        if (cs->recs[i].id == id)
            return &cs->recs[i];
    if (cs->n == cs->cap) {
        cs->cap = cs->cap ? cs->cap * 2 : 16;
        cs->recs = xrealloc(cs->recs, cs->cap * sizeof *cs->recs, "classes");
    }
    ClassRec *c = &cs->recs[cs->n++];
    memset(c, 0, sizeof *c);
    c->id = id;
    return c;
}

/* First CLASS record carrying the slug (xp_op convention: ids 6/9
 * both slug to 'queen'; the first record wins). */
static const ClassRec *class_by_slug(const Classes *cs, const char *slug)
{
    for (size_t i = 0; i < cs->n; i++)
        if (cs->recs[i].has_class && strcmp(cs->recs[i].slug, slug) == 0)
            return &cs->recs[i];
    return NULL;
}

/* Exactly six space-separated ints (the PARAM values field). */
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

static void load_classes(const char *path, Classes *cs)
{
    memset(cs, 0, sizeof *cs);
    FILE *f = open_path(path);
    char line[LINE_CAP];
    long lineno = 0;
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
                fprintf(stderr, "%s:%ld: bad CLASS row\n", path, lineno);
                fclose(f);
                exit(2);
            }
            ClassRec *c = class_by_id(cs, id);
            if (c->has_class) {
                fprintf(stderr, "%s:%ld: duplicate CLASS id %d\n",
                        path, lineno, id);
                fclose(f);
                exit(2);
            }
            /* fields[3] is exp=<basis>,<extra>,<acc_a>,<acc_b>; xp_op
             * validates it fully, but this op only needs slug+PARAM,
             * so a malformed exp field is still a malformed row. */
            if (strncmp(fields[3], "exp=", 4) != 0) {
                fprintf(stderr, "%s:%ld: bad CLASS exp field '%s'\n",
                        path, lineno, fields[3]);
                fclose(f);
                exit(2);
            }
            c->has_class = 1;
            snprintf(c->slug, sizeof c->slug, "%s", fields[2]);
        } else { /* PARAM */
            int id, lv, vals[NSTAT];
            if (nf != 4 || !parse_int(fields[1], &id) || id <= 0 ||
                !parse_int(fields[2], &lv) || lv < 1 || lv > MAX_LEVEL ||
                !parse_6ints(fields[3], vals)) {
                fprintf(stderr, "%s:%ld: bad PARAM row\n", path, lineno);
                fclose(f);
                exit(2);
            }
            ClassRec *c = class_by_id(cs, id);
            if (c->has_param[lv]) {
                fprintf(stderr, "%s:%ld: duplicate PARAM id %d level %d\n",
                        path, lineno, id, lv);
                fclose(f);
                exit(2);
            }
            for (int s = 0; s < NSTAT; s++)
                c->params[lv][s] = vals[s];
            c->has_param[lv] = 1;
        }
    }
    fclose(f);
}

/* ---------------- pieces.pdl (the registry) ---------------- */

typedef struct {
    char unit[NAME_CAP];
    char sheet[NAME_CAP];
    int ch, x, y;
    char class_slug[NAME_CAP];
    int atk, def, move_, range, hp;
    char skills[SKILLS_CAP];
    size_t line_idx; /* index into the file's raw lines */
} Piece;

typedef struct {
    Piece *pieces; size_t npieces, piececap;
    char **lines; size_t nlines, linecap; /* every raw line, verbatim */
} Registry;

static char *xstrdup(const char *s, const char *what)
{
    char *p = strdup(s);
    if (!p)
        die2(what, "out of memory");
    return p;
}

static void registry_push_line(Registry *reg, const char *line)
{
    if (reg->nlines == reg->linecap) {
        reg->linecap = reg->linecap ? reg->linecap * 2 : 64;
        reg->lines = xrealloc(reg->lines, reg->linecap * sizeof *reg->lines,
                              "registry lines");
    }
    reg->lines[reg->nlines++] = xstrdup(line, "registry lines");
}

/* Token shape for a skill name / class slug in a registry row. */
static int token_ok(const char *s)
{
    if (!*s)
        return 0;
    for (; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_'))
            return 0;
    return 1;
}

/* skills value: "-" or a comma list of distinct [a-z0-9_] tokens. */
static int skills_shape_ok(const char *s)
{
    if (strcmp(s, "-") == 0)
        return 1;
    if (!*s)
        return 0;
    char buf[SKILLS_CAP];
    if (strlen(s) >= sizeof buf)
        return 0;
    snprintf(buf, sizeof buf, "%s", s);
    char *save = NULL;
    char *tok = strtok_r(buf, ",", &save);
    if (!tok)
        return 0;
    /* strtok collapses runs of commas; detect them by counting. */
    size_t commas = 0;
    for (const char *p = s; *p; p++)
        if (*p == ',')
            commas++;
    size_t ntok = 0;
    char seen[SKILLS_CAP][NAME_CAP];
    while (tok) {
        if (!token_ok(tok))
            return 0;
        for (size_t i = 0; i < ntok && i < sizeof seen / sizeof seen[0]; i++)
            if (strcmp(seen[i], tok) == 0)
                return 0; /* duplicate token */
        if (ntok < sizeof seen / sizeof seen[0])
            snprintf(seen[ntok], sizeof seen[ntok], "%s", tok);
        ntok++;
        tok = strtok_r(NULL, ",", &save);
    }
    return ntok == commas + 1 && ntok <= sizeof seen / sizeof seen[0];
}

/* Parse one PIECE row.  Returns 1 on success, fills *out (line_idx is
 * set by the caller).  Fixed field order is the documented shape. */
static int parse_piece_row(char *trimmed, Piece *out)
{
    char *fields[MAX_FIELDS];
    int nf = split_fields(trimmed, fields, MAX_FIELDS);
    if (nf != 13 || strcmp(fields[0], "PIECE") != 0)
        return 0;
    memset(out, 0, sizeof *out);
    const char *unit = fields[1];
    if (unit[0] == '\0' || has_space(unit) || strchr(unit, '=') ||
        strlen(unit) >= sizeof out->unit)
        return 0;
    snprintf(out->unit, sizeof out->unit, "%s", unit);
    static const char *const keys[11] = {
        "sheet=", "char=", "x=", "y=", "class=", "atk=",
        "def=", "move=", "range=", "hp=", "skills="
    };
    const char *vals[11];
    for (int i = 0; i < 11; i++) {
        size_t klen = strlen(keys[i]);
        if (strncmp(fields[2 + i], keys[i], klen) != 0)
            return 0;
        vals[i] = fields[2 + i] + klen;
        if (vals[i][0] == '\0' || has_space(vals[i]))
            return 0;
    }
    if (strlen(vals[0]) >= sizeof out->sheet ||
        strlen(vals[4]) >= sizeof out->class_slug ||
        strlen(vals[10]) >= sizeof out->skills)
        return 0;
    snprintf(out->sheet, sizeof out->sheet, "%s", vals[0]);
    snprintf(out->class_slug, sizeof out->class_slug, "%s", vals[4]);
    snprintf(out->skills, sizeof out->skills, "%s", vals[10]);
    int ints[8];
    static const int idx[8] = {1, 2, 3, 5, 6, 7, 8, 9}; /* char x y atk def move range hp */
    for (int i = 0; i < 8; i++)
        if (!parse_int(vals[idx[i]], &ints[i]))
            return 0;
    out->ch = ints[0]; out->x = ints[1]; out->y = ints[2];
    out->atk = ints[3]; out->def = ints[4]; out->move_ = ints[5];
    out->range = ints[6]; out->hp = ints[7];
    if (out->ch < 0 || out->ch > 999 ||
        out->atk < 0 || out->atk > 999 || out->def < 0 || out->def > 999 ||
        out->move_ < 0 || out->move_ > 999 ||
        out->range < 0 || out->range > 999 ||
        out->hp < 1 || out->hp > 999)
        return 0;
    if (strcmp(out->class_slug, "none") != 0 && !token_ok(out->class_slug))
        return 0;
    if (!skills_shape_ok(out->skills))
        return 0;
    return 1;
}

/* Canonical one-line form of a piece (the mod/gen row shape). */
static void format_piece(const Piece *p, char *buf, size_t cap)
{
    int n = snprintf(buf, cap,
                     "PIECE | %s | sheet=%s | char=%d | x=%d | y=%d | "
                     "class=%s | atk=%d | def=%d | move=%d | range=%d | "
                     "hp=%d | skills=%s",
                     p->unit, p->sheet, p->ch, p->x, p->y, p->class_slug,
                     p->atk, p->def, p->move_, p->range, p->hp, p->skills);
    if (n < 0 || (size_t)n >= cap)
        die2(p->unit, "formatted PIECE row too long");
}

static void load_registry(const char *path, Registry *reg)
{
    memset(reg, 0, sizeof *reg);
    FILE *f = open_path(path);
    char line[LINE_CAP];
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        size_t len = strlen(line);
        if (len == sizeof line - 1 && line[len - 1] != '\n') {
            fprintf(stderr, "%s:%ld: line too long\n", path, lineno);
            fclose(f);
            exit(2);
        }
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
            line[--len] = '\0';
        registry_push_line(reg, line);
        char copy[LINE_CAP];
        snprintf(copy, sizeof copy, "%s", line);
        char *t = trim(copy);
        if (*t == '\0' || *t == '#')
            continue;
        Piece p;
        if (!parse_piece_row(t, &p)) {
            fprintf(stderr, "%s:%ld: malformed PIECE row\n", path, lineno);
            fclose(f);
            exit(2);
        }
        p.line_idx = reg->nlines - 1;
        for (size_t i = 0; i < reg->npieces; i++)
            if (strcmp(reg->pieces[i].unit, p.unit) == 0) {
                fprintf(stderr, "%s:%ld: duplicate unit '%s'\n",
                        path, lineno, p.unit);
                fclose(f);
                exit(2);
            }
        if (reg->npieces == reg->piececap) {
            reg->piececap = reg->piececap ? reg->piececap * 2 : 64;
            reg->pieces = xrealloc(reg->pieces,
                                   reg->piececap * sizeof *reg->pieces,
                                   path);
        }
        reg->pieces[reg->npieces++] = p;
    }
    fclose(f);
}

static Piece *piece_find(Registry *reg, const char *unit)
{
    for (size_t i = 0; i < reg->npieces; i++)
        if (strcmp(reg->pieces[i].unit, unit) == 0)
            return &reg->pieces[i];
    return NULL;
}

/* ---------------- gen ---------------- */

typedef struct {
    int x, y;
    char sheet[NAME_CAP];
    int ch;
    char evname[256]; /* original RPG Maker event name ("" = none) */
    char unit[NAME_CAP];
} EventRow;

static void verb_gen(const char *mapdir, const Rules *rules,
                     const char *out_path)
{
    char path[LINE_CAP];
    char line[LINE_CAP];

    /* --- events.txt: collect unit-sheet events (play start filter,
     *     but INCLUDING parked summons: no summon-home skip) --- */
    join_path(path, sizeof path, mapdir, "events.txt");
    EventRow *events = NULL;
    size_t nevents = 0, eventcap = 0;
    FILE *f = open_path(path);
    long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0')
            continue;
        int x, y, r, g, b, dir, frame;
        char sheet[NAME_CAP], ci[32];
        int got = sscanf(t, "%d %d %d %d %d %127s %31s %d %d",
                         &x, &y, &r, &g, &b, sheet, ci, &dir, &frame);
        (void)r; (void)g; (void)b; (void)dir; (void)frame;
        if (got < 7) {
            fprintf(stderr, "%s:%ld: bad events row\n", path, lineno);
            fclose(f);
            exit(2);
        }
        int ch;
        if (!parse_int(ci, &ch)) {
            fprintf(stderr, "%s:%ld: bad charIndex '%s'\n",
                    path, lineno, ci);
            fclose(f);
            exit(2);
        }
        const SheetRule *s = sheet_rule((Rules *)rules, sheet);
        if (!s || !s->has_unit || !s->is_unit)
            continue;
        if (nevents == eventcap) {
            eventcap = eventcap ? eventcap * 2 : 64;
            events = xrealloc(events, eventcap * sizeof *events, path);
        }
        EventRow *e = &events[nevents++];
        memset(e, 0, sizeof *e);
        e->x = x; e->y = y; e->ch = ch;
        snprintf(e->sheet, sizeof e->sheet, "%s", sheet);
    }
    fclose(f);

    /* --- names.pdl (optional, beside events.txt): NAME | x | y |
     *     sheet | <event name>, matched by (x,y,sheet) in file order,
     *     first still-unnamed event wins (play start idiom) --- */
    char names_path[LINE_CAP];
    join_path(names_path, sizeof names_path, mapdir, "names.pdl");
    FILE *nf = fopen(names_path, "r");
    if (nf) {
        while (fgets(line, sizeof line, nf)) {
            char *tt = trim(line);
            if (*tt == '\0' || *tt == '#')
                continue;
            char *fields[MAX_FIELDS];
            int nf2 = split_fields(tt, fields, MAX_FIELDS);
            if (nf2 < 5 || strcmp(fields[0], "NAME") != 0)
                continue;
            int nx, ny;
            if (!parse_int(fields[1], &nx) || !parse_int(fields[2], &ny))
                continue;
            for (size_t ei = 0; ei < nevents; ei++) {
                if (events[ei].evname[0] == '\0' &&
                    events[ei].x == nx && events[ei].y == ny &&
                    strcmp(events[ei].sheet, fields[3]) == 0) {
                    snprintf(events[ei].evname, sizeof events[ei].evname,
                             "%s", fields[4]);
                    break;
                }
            }
        }
        fclose(nf);
    }

    /* --- unit slugs: slugify + occurrence suffixes, exactly as play
     *     start computes spawn ids over its (parked-filtered) list;
     *     here the list includes parked summons.  A final uniqueness
     *     guard appends _2, _3, ... if a natural slug collides with an
     *     earlier generated id. --- */
    typedef struct { char sheet[NAME_CAP]; long counter; } SheetCount;
    SheetCount *counts = NULL;
    size_t ncounts = 0, countcap = 0;
    for (size_t i = 0; i < nevents; i++) {
        EventRow *e = &events[i];
        size_t ci;
        for (ci = 0; ci < ncounts; ci++)
            if (strcmp(counts[ci].sheet, e->sheet) == 0)
                break;
        if (ci == ncounts) {
            if (ncounts == countcap) {
                countcap = countcap ? countcap * 2 : 16;
                counts = xrealloc(counts, countcap * sizeof *counts, path);
            }
            memset(&counts[ncounts], 0, sizeof counts[ncounts]);
            snprintf(counts[ncounts].sheet, sizeof counts[ncounts].sheet,
                     "%s", e->sheet);
            ncounts++;
        }
        counts[ci].counter++;
        char slug[NAME_CAP];
        slugify(e->evname, slug, sizeof slug);
        char cand[NAME_CAP];
        if (slug[0]) {
            int occ = 0;
            for (size_t k = 0; k < i; k++) {
                char prev[NAME_CAP];
                slugify(events[k].evname, prev, sizeof prev);
                if (strcmp(prev, slug) == 0)
                    occ++;
            }
            if (occ > 0)
                slug_with_suffix(cand, sizeof cand, slug, occ + 1);
            else
                snprintf(cand, sizeof cand, "%s", slug);
        } else {
            snprintf(cand, sizeof cand, "%s-%ld",
                     e->sheet, counts[ci].counter);
        }
        int suffix = 1;
        for (;;) {
            int clash = 0;
            for (size_t k = 0; k < i; k++)
                if (strcmp(events[k].unit, cand) == 0) { clash = 1; break; }
            if (!clash)
                break;
            suffix++;
            if (!slug[0]) {
                snprintf(cand, sizeof cand, "%s-%ld_%d",
                         e->sheet, counts[ci].counter, suffix);
            } else {
                int occ = 0;
                for (size_t k = 0; k < i; k++) {
                    char prev[NAME_CAP];
                    slugify(events[k].evname, prev, sizeof prev);
                    if (strcmp(prev, slug) == 0)
                        occ++;
                }
                slug_with_suffix(cand, sizeof cand, slug,
                                 (occ > 0 ? occ + 1 : 1) + (suffix - 1));
            }
        }
        snprintf(e->unit, sizeof e->unit, "%s", cand);
    }
    free(counts);

    /* --- per-sheet defaults must exist for every piece sheet --- */
    for (size_t i = 0; i < nevents; i++) {
        const SheetRule *s = sheet_rule((Rules *)rules, events[i].sheet);
        if (!s || !s->has_attack || !s->has_defence || !s->has_hp_max ||
            !s->has_move_points) {
            fprintf(stderr,
                    "%s: sheet '%s' lacks attack/defence/hp_max/"
                    "move_points RULE row\n", path, events[i].sheet);
            free(events);
            exit(2);
        }
    }

    /* --- build rows in memory, then one atomic write --- */
    Piece *pieces = xrealloc(NULL,
                             (nevents ? nevents : 1) * sizeof *pieces, path);
    for (size_t i = 0; i < nevents; i++) {
        const SheetRule *s = sheet_rule((Rules *)rules, events[i].sheet);
        Piece *p = &pieces[i];
        memset(p, 0, sizeof *p);
        snprintf(p->unit, sizeof p->unit, "%s", events[i].unit);
        snprintf(p->sheet, sizeof p->sheet, "%s", events[i].sheet);
        p->ch = events[i].ch; p->x = events[i].x; p->y = events[i].y;
        snprintf(p->class_slug, sizeof p->class_slug, "%s",
                 s->has_class ? s->class_slug : "none");
        p->atk = s->attack; p->def = s->defence; p->hp = s->hp_max;
        p->move_ = s->move_points;
        const RangeLim *lim = range_lim_find(rules, p->unit);
        p->range = lim ? lim->range_lim : s->move_points;
        snprintf(p->skills, sizeof p->skills, "%s", "-");
    }
    free(events);

    char tmp[LINE_CAP];
    FILE *out = open_tmp(out_path, tmp, sizeof tmp);
    char hdr[LINE_CAP];
    snprintf(hdr, sizeof hdr,
             "# chim_pieces_op gen: piece registry from map events "
             "(one row per named unit event, parked summons included).");
    put_line(out, out_path, hdr);
    snprintf(hdr, sizeof hdr,
             "# Edit with: chim_pieces_op <mapdir> <rules.pdl> "
             "<classes.pdl> <pieces.pdl> mod <unit> <field>=<value> ...");
    put_line(out, out_path, hdr);
    char row[LINE_CAP];
    for (size_t i = 0; i < nevents; i++) {
        format_piece(&pieces[i], row, sizeof row);
        put_line(out, out_path, row);
    }
    close_tmp(out, tmp, out_path);
    free(pieces);
    printf("GEN | %s | pieces=%zu\n", out_path, nevents);
}

/* ---------------- verbs over an existing registry ---------------- */

static int verb_list(Registry *reg)
{
    for (size_t i = 0; i < reg->npieces; i++)
        printf("%s\n", reg->lines[reg->pieces[i].line_idx]);
    return 0;
}

static int verb_show(Registry *reg, const Classes *classes,
                     const char *unit)
{
    Piece *p = piece_find(reg, unit);
    if (!p)
        return refuse("NOUNIT");
    printf("%s\n", reg->lines[p->line_idx]);
    if (strcmp(p->class_slug, "none") == 0)
        return refuse("NORULE");
    const ClassRec *c = class_by_slug(classes, p->class_slug);
    if (!c || !c->has_param[1] || !c->has_param[MAX_LEVEL])
        return refuse("NORULE");
    printf("CLASSLV | %s | lv1 mhp=%d atk=%d def=%d | "
           "lv99 mhp=%d atk=%d def=%d\n",
           c->slug,
           c->params[1][0], c->params[1][2], c->params[1][3],
           c->params[MAX_LEVEL][0], c->params[MAX_LEVEL][2],
           c->params[MAX_LEVEL][3]);
    return 0;
}

static int mod_int_value(const char *value, int lo, int *out)
{
    int v;
    if (!parse_int(value, &v) || v < lo || v > 999)
        return 0;
    *out = v;
    return 1;
}

/* Validate one skills value against the RULE skill rows.
 * Returns NULL when OK, else the refusal code. */
static const char *check_skills_value(const Rules *rules, const char *value)
{
    if (strcmp(value, "-") == 0)
        return NULL;
    if (!*value)
        return "BADVALUE";
    char buf[SKILLS_CAP];
    if (strlen(value) >= sizeof buf)
        return "BADVALUE";
    snprintf(buf, sizeof buf, "%s", value);
    char *save = NULL;
    char *tok = strtok_r(buf, ",", &save);
    size_t commas = 0;
    for (const char *q = value; *q; q++)
        if (*q == ',')
            commas++;
    size_t ntok = 0;
    char seen[64][NAME_CAP];
    while (tok) {
        if (!token_ok(tok))
            return "BADVALUE";
        for (size_t i = 0; i < ntok && i < 64; i++)
            if (strcmp(seen[i], tok) == 0)
                return "BADVALUE"; /* duplicate token */
        if (ntok < 64)
            snprintf(seen[ntok], sizeof seen[ntok], "%s", tok);
        ntok++;
        if (!skill_known(rules, tok))
            return "NOSKILL";
        tok = strtok_r(NULL, ",", &save);
    }
    if (ntok == 0 || ntok != commas + 1 || ntok > 64)
        return "BADVALUE"; /* empty token (,, or leading/trailing ,) */
    return NULL;
}

static int verb_mod(Registry *reg, const Rules *rules,
                    const Classes *classes, const char *pieces_path,
                    const char *unit, int argc, char **argv, int first)
{
    Piece *p = piece_find(reg, unit);
    if (!p)
        return refuse("NOUNIT");
    Piece updated = *p;
    for (int i = first; i < argc; i++) {
        const char *arg = argv[i];
        const char *eq = strchr(arg, '=');
        if (!eq || eq == arg)
            return refuse("BADFIELD");
        char field[32];
        size_t flen = (size_t)(eq - arg);
        if (flen >= sizeof field)
            return refuse("BADFIELD");
        memcpy(field, arg, flen);
        field[flen] = '\0';
        const char *value = eq + 1;
        if (strcmp(field, "class") == 0) {
            if (!*value || has_space(value) ||
                !class_by_slug(classes, value))
                return refuse("NOCLASS");
            snprintf(updated.class_slug, sizeof updated.class_slug,
                     "%s", value);
        } else if (strcmp(field, "atk") == 0) {
            if (!mod_int_value(value, 0, &updated.atk))
                return refuse("BADVALUE");
        } else if (strcmp(field, "def") == 0) {
            if (!mod_int_value(value, 0, &updated.def))
                return refuse("BADVALUE");
        } else if (strcmp(field, "move") == 0) {
            if (!mod_int_value(value, 0, &updated.move_))
                return refuse("BADVALUE");
        } else if (strcmp(field, "range") == 0) {
            if (!mod_int_value(value, 0, &updated.range))
                return refuse("BADVALUE");
        } else if (strcmp(field, "hp") == 0) {
            if (!mod_int_value(value, 1, &updated.hp))
                return refuse("BADVALUE");
        } else if (strcmp(field, "skills") == 0) {
            const char *bad = check_skills_value(rules, value);
            if (bad)
                return refuse(bad);
            if (strlen(value) >= sizeof updated.skills)
                return refuse("BADVALUE");
            snprintf(updated.skills, sizeof updated.skills, "%s", value);
        } else {
            return refuse("BADFIELD");
        }
    }
    /* all assignments validated: rewrite atomically, preserving every
     * other raw line verbatim */
    char row[LINE_CAP];
    format_piece(&updated, row, sizeof row);
    free(reg->lines[p->line_idx]);
    reg->lines[p->line_idx] = xstrdup(row, pieces_path);
    char tmp[LINE_CAP];
    FILE *out = open_tmp(pieces_path, tmp, sizeof tmp);
    for (size_t i = 0; i < reg->nlines; i++)
        put_line(out, pieces_path, reg->lines[i]);
    close_tmp(out, tmp, pieces_path);
    printf("MODDED | %s", unit);
    for (int i = first; i < argc; i++)
        printf(" | %s", argv[i]);
    printf("\n");
    return 0;
}

/* One shadow override row; n counts the rows written. */
static void put_override(FILE *out, const char *dest, const char *kind,
                         const char *unit, const char *value, size_t *n)
{
    char row[LINE_CAP];
    int len = snprintf(row, sizeof row, "RULE | %s | %s | %s",
                       kind, unit, value);
    if (len < 0 || (size_t)len >= sizeof row)
        die2(dest, "formatted RULE row too long");
    put_line(out, dest, row);
    (*n)++;
}

/* Emit a numeric override only when it DIFFERS from the piece's sheet
 * default (absent sheet row counts as a difference). */
static void put_override_if(FILE *out, const char *dest, const char *kind,
                            const char *unit, int value,
                            int has_default, int def, size_t *n)
{
    if (has_default && value == def)
        return;
    char v[32];
    snprintf(v, sizeof v, "%d", value);
    put_override(out, dest, kind, unit, v, n);
}

static int verb_apply(Registry *reg, const Rules *rules, const char *out_path)
{
    char tmp[LINE_CAP];
    FILE *out = open_tmp(out_path, tmp, sizeof tmp);
    put_line(out, out_path,
             "# chim_pieces_op apply output: shadow RULE rows. Place "
             "this file FIRST");
    put_line(out, out_path,
             "# in the rules search order: every consumer takes the "
             "first match, so these rows win.");
    put_line(out, out_path,
             "# LIVE in matches: range (range_lim, every piece), plus "
             "attack, defence, hp_max,");
    put_line(out, out_path,
             "# move_points and class whenever the piece value "
             "DIFFERS from its sheet default.");
    put_line(out, out_path,
             "# Consumers: chim_capture/chim_capture2 (attack, defence, "
             "hp_max, loyalty_start),");
    put_line(out, out_path,
             "# chim_skill (hp_max, mp_max, mp_start), chim_move and "
             "chim_ai3 (move_points),");
    put_line(out, out_path,
             "# chim_xp and chim_ai3 (class), all unit-name-first then "
             "sheet. Skills stay");
    put_line(out, out_path,
             "# registry-only (no per-unit skill RULE consumer yet).");
    char row[LINE_CAP];
    size_t nover = 0;
    for (size_t i = 0; i < reg->npieces; i++) {
        const Piece *p = &reg->pieces[i];
        int n = snprintf(row, sizeof row, "RULE | range_lim | %s | %d",
                         p->unit, p->range);
        if (n < 0 || (size_t)n >= sizeof row)
            die2(out_path, "formatted RULE row too long");
        put_line(out, out_path, row);
        const SheetRule *s = sheet_rule((Rules *)rules, p->sheet);
        put_override_if(out, out_path, "attack", p->unit, p->atk,
                        s && s->has_attack, s ? s->attack : 0, &nover);
        put_override_if(out, out_path, "defence", p->unit, p->def,
                        s && s->has_defence, s ? s->defence : 0, &nover);
        put_override_if(out, out_path, "hp_max", p->unit, p->hp,
                        s && s->has_hp_max, s ? s->hp_max : 0, &nover);
        put_override_if(out, out_path, "move_points", p->unit, p->move_,
                        s && s->has_move_points,
                        s ? s->move_points : 0, &nover);
        /* class: `none` is not emitted (same rule as the mod verb: a
         * class can only be set, not cleared, through this registry). */
        if (strcmp(p->class_slug, "none") != 0 &&
            (!s || !s->has_class ||
             strcmp(p->class_slug, s->class_slug) != 0))
            put_override(out, out_path, "class", p->unit, p->class_slug,
                         &nover);
    }
    snprintf(row, sizeof row, "# shadow rows: range=%zu override=%zu",
             reg->npieces, nover);
    put_line(out, out_path, row);
    close_tmp(out, tmp, out_path);
    for (size_t i = 0; i < reg->npieces; i++) {
        const Piece *p = &reg->pieces[i];
        printf("MODS | %s | atk=%d def=%d hp=%d class=%s skills=%s\n",
               p->unit, p->atk, p->def, p->hp, p->class_slug, p->skills);
    }
    printf("APPLIED | %s | range_rows=%zu\n", out_path, reg->npieces);
    return 0;
}

/* ---------------- main ---------------- */

int main(int argc, char **argv)
{
    if (argc < 6) {
        fprintf(stderr,
                "usage: chim_pieces_op <mapdir> <rules.pdl> "
                "<classes.pdl> <pieces.pdl> <verb> [args]\n"
                "  verbs: gen <out.pdl> | list | show <unit> | "
                "mod <unit> <field>=<value> ... | apply <out_rules.pdl>\n");
        return 2;
    }
    const char *mapdir = argv[1];
    const char *rules_path = argv[2];
    const char *classes_path = argv[3];
    const char *pieces_path = argv[4];
    const char *verb = argv[5];

    int is_gen = strcmp(verb, "gen") == 0;
    int is_list = strcmp(verb, "list") == 0;
    int is_show = strcmp(verb, "show") == 0;
    int is_mod = strcmp(verb, "mod") == 0;
    int is_apply = strcmp(verb, "apply") == 0;
    if (!is_gen && !is_list && !is_show && !is_mod && !is_apply) {
        fprintf(stderr, "chim_pieces_op: unknown verb '%s'\n", verb);
        return 2;
    }
    if ((is_gen && argc != 7) || (is_list && argc != 6) ||
        (is_show && argc != 7) || (is_mod && argc < 8) ||
        (is_apply && argc != 7)) {
        fprintf(stderr, "chim_pieces_op: bad argc for verb '%s'\n", verb);
        return 2;
    }

    Rules rules;
    Classes classes;
    load_rules(rules_path, &rules);
    load_classes(classes_path, &classes);

    if (is_gen) {
        verb_gen(mapdir, &rules, argv[6]);
        return 0;
    }

    Registry reg;
    load_registry(pieces_path, &reg);

    if (is_list)
        return verb_list(&reg);
    if (is_show)
        return verb_show(&reg, &classes, argv[6]);
    if (is_mod)
        return verb_mod(&reg, &rules, &classes, pieces_path,
                        argv[6], argc, argv, 7);
    return verb_apply(&reg, &rules, argv[6]);
}
