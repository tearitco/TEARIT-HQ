/*
 * chim_memory_op -- Chimochio memory validator / projector (vision
 * 2026-12-16 sections 9-10: memory is a projection of rows).
 *
 * Usage:
 *   chim_memory_op <rules.pdl> <ledger.pdl> list <unit>
 *   chim_memory_op <rules.pdl> <ledger.pdl> of <unit> <kind>
 *   chim_memory_op <rules.pdl> <ledger.pdl> add <unit> <kind> <subject> <value>
 *
 * VALIDATE / DERIVE ONLY: this op appends NOTHING. On add's OK the
 * CALLER appends the MEM row:
 *   MEM | <unit> | <kind> | <subject> | <value> | <turn>
 *
 * Ledger MEM rows (pipe-separated, fields trimmed; malformed => stderr
 * exit 2):
 *   MEM | <unit> | <kind> | <subject> | <value> | <turn>
 * exactly 6 fields; unit/subject/value non-empty tokens (no whitespace,
 * and '|' is the separator so it cannot appear inside a field); kind is
 * a token of [a-z_]+; turn is an integer >= 0.
 * Kinds documented so far (any [a-z_]+ kind is accepted):
 *   met | healed_by | captured_by | trained_with | won_chest |
 *   ate_crop | lost_to | bonded | talked
 * Ledger rows read for units: SPAWN | <unit> | ... (a unit is "in the
 * ledger" only with a SPAWN row); CAPTURE/REVIVE are ignored because
 * every verb here allows dead units. Other rows are ignored
 * unvalidated.
 *
 * Rules file rows (first matching row wins; every match validated;
 * malformed => stderr exit 2):
 *   RULE | mem_cap | <n>        [50]  memory rows kept per unit
 *
 * Verbs:
 *   list <unit>   NOUNIT only (dead allowed): prints
 *                   MEMORY | <unit> | rows=<n> | cap=<n>
 *                 then one line per row, oldest first (file order):
 *                   MEMROW | <turn> | <kind> | <subject> | <value>
 *   of <unit> <kind>   same NOUNIT rule; filters by kind:
 *                   MEMORY | <unit> | kind=<kind> | rows=<n>
 *                 then the matching MEMROW lines.
 *   add <unit> <kind> <subject> <value>
 *                 validates the four tokens (unit exists; kind
 *                 [a-z_]+; subject/value non-empty tokens), NOUNIT
 *                 only (dead allowed). total_after = that unit's
 *                 existing MEM rows + 1. If total_after > mem_cap:
 *                   REFUSE | MEMFULL | cap=<n>            exit 3
 *                 else:
 *                   OK | <unit> remembers <kind> <subject> <value> | total_after=<n>
 *                 and the caller appends the MEM row.
 *
 * Refusals print "REFUSE | <CODE>" on stdout, exit 3:
 *   NOUNIT   no SPAWN row for <unit>      MEMFULL  mem_cap reached
 * Usage / unreadable or malformed rules/ledger: stderr, exit 2.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define LINE_CAP 8192
#define NAME_CAP 64
#define MAX_FIELDS 16

typedef struct { char name[NAME_CAP]; int has_spawn; } Unit;
typedef struct {
    char unit[NAME_CAP];
    char kind[NAME_CAP];
    char subject[NAME_CAP];
    char value[NAME_CAP];
    int turn;
} Mem;

static Unit *g_units; static size_t g_nunits, g_unitcap;
static Mem *g_mems; static size_t g_nmems, g_memcap;
static int g_mem_cap = 50;

static void die2(const char *path, const char *msg)
{
    fprintf(stderr, "chim_memory_op: %s: %s\n", path, msg);
    exit(2);
}
static void *xrealloc(void *p, size_t n, const char *what)
{
    void *q = realloc(p, n);
    if (!q) die2(what, "out of memory");
    return q;
}
static char *trim(char *s)
{
    while (*s && isspace((unsigned char)*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    return s;
}
static int split_fields(char *line, char *fields[], int maxf)
{
    int n = 0; char *p = line;
    for (;;) {
        char *bar = strchr(p, '|');
        if (bar) *bar = '\0';
        if (n < maxf) fields[n] = trim(p);
        n++;
        if (!bar) break;
        p = bar + 1;
    }
    return n;
}
static int parse_int(const char *s, int *out)
{
    if (!s || !*s) return 0;
    char *end = NULL; long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < INT_MIN || v > INT_MAX) return 0;
    *out = (int)v; return 1;
}
/* a token: non-empty, no whitespace (and '|' can never survive the split) */
static int token_ok(const char *s)
{
    if (!s || !*s || strlen(s) >= NAME_CAP) return 0;
    for (const char *p = s; *p; p++)
        if (isspace((unsigned char)*p) || *p == '|') return 0;
    return 1;
}
/* kind: token of [a-z_]+ */
static int kind_ok(const char *s)
{
    if (!token_ok(s)) return 0;
    for (const char *p = s; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || *p == '_')) return 0;
    return 1;
}

static int unit_find(const char *name)
{
    for (size_t i = 0; i < g_nunits; i++)
        if (strcmp(g_units[i].name, name) == 0) return (int)i;
    return -1;
}
static void unit_add(const char *name)
{
    if (unit_find(name) >= 0) return;
    if (g_nunits == g_unitcap) {
        g_unitcap = g_unitcap ? g_unitcap * 2 : 16;
        g_units = xrealloc(g_units, g_unitcap * sizeof *g_units, "ledger");
    }
    memset(&g_units[g_nunits], 0, sizeof g_units[g_nunits]);
    snprintf(g_units[g_nunits].name, NAME_CAP, "%s", name);
    g_nunits++;
}
static int unit_spawned(const char *name)
{
    int i = unit_find(name);
    return i >= 0 && g_units[i].has_spawn;
}

static void bad_row(const char *path, long lineno, const char *what)
{
    fprintf(stderr, "chim_memory_op: %s:%ld: bad %s row\n", path, lineno, what);
    exit(2);
}

static void load_rules(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) die2(path, "cannot open rules");
    char line[LINE_CAP]; long lineno = 0; int seen = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#') continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 2 || strcmp(fields[0], "RULE") != 0) continue;
        if (strcmp(fields[1], "mem_cap") == 0) {
            int v;
            if (nf != 3 || !parse_int(fields[2], &v) || v < 0) {
                fprintf(stderr, "chim_memory_op: %s:%ld: bad mem_cap RULE row\n",
                        path, lineno);
                exit(2);
            }
            if (!seen) { g_mem_cap = v; seen = 1; }
        }
    }
    fclose(f);
}

static void replay(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) die2(path, "cannot open ledger");
    char line[LINE_CAP]; long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (*t == '\0' || *t == '#') continue;
        char *fields[MAX_FIELDS];
        int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1) continue;
        if (strcmp(fields[0], "SPAWN") == 0) {
            if (nf < 2 || !token_ok(fields[1]))
                bad_row(path, lineno, "SPAWN");
            unit_add(fields[1]);
            g_units[unit_find(fields[1])].has_spawn = 1;
        } else if (strcmp(fields[0], "MEM") == 0) {
            Mem m; memset(&m, 0, sizeof m);
            if (nf != 6 || !token_ok(fields[1]) || !kind_ok(fields[2]) ||
                !token_ok(fields[3]) || !token_ok(fields[4]) ||
                !parse_int(fields[5], &m.turn) || m.turn < 0)
                bad_row(path, lineno, "MEM");
            snprintf(m.unit, sizeof m.unit, "%s", fields[1]);
            snprintf(m.kind, sizeof m.kind, "%s", fields[2]);
            snprintf(m.subject, sizeof m.subject, "%s", fields[3]);
            snprintf(m.value, sizeof m.value, "%s", fields[4]);
            if (g_nmems == g_memcap) {
                g_memcap = g_memcap ? g_memcap * 2 : 16;
                g_mems = xrealloc(g_mems, g_memcap * sizeof *g_mems, path);
            }
            g_mems[g_nmems++] = m;
        }
        /* all other rows ignored unvalidated */
    }
    fclose(f);
}

static size_t mem_rows_for(const char *unit, const char *kind)
{
    size_t n = 0;
    for (size_t i = 0; i < g_nmems; i++)
        if (strcmp(g_mems[i].unit, unit) == 0 &&
            (!kind || strcmp(g_mems[i].kind, kind) == 0))
            n++;
    return n;
}
static void print_rows(const char *unit, const char *kind)
{
    for (size_t i = 0; i < g_nmems; i++) {
        if (strcmp(g_mems[i].unit, unit) != 0) continue;
        if (kind && strcmp(g_mems[i].kind, kind) != 0) continue;
        printf("MEMROW | %d | %s | %s | %s\n", g_mems[i].turn,
               g_mems[i].kind, g_mems[i].subject, g_mems[i].value);
    }
}

static void usage(void)
{
    fprintf(stderr,
            "usage: chim_memory_op <rules.pdl> <ledger.pdl>"
            " list <unit> | of <unit> <kind> |"
            " add <unit> <kind> <subject> <value>\n");
}

int main(int argc, char **argv)
{
    if (argc < 5) { usage(); return 2; }
    const char *rules = argv[1], *ledger = argv[2], *verb = argv[3];
    load_rules(rules);
    replay(ledger);

    if (strcmp(verb, "list") == 0) {
        if (argc != 5) { usage(); return 2; }
        const char *unit = argv[4];
        if (!unit_spawned(unit)) { printf("REFUSE | NOUNIT\n"); return 3; }
        size_t n = mem_rows_for(unit, NULL);
        printf("MEMORY | %s | rows=%zu | cap=%d\n", unit, n, g_mem_cap);
        print_rows(unit, NULL);
        return 0;
    }
    if (strcmp(verb, "of") == 0) {
        if (argc != 6) { usage(); return 2; }
        const char *unit = argv[4], *kind = argv[5];
        if (!kind_ok(kind)) {
            fprintf(stderr, "chim_memory_op: bad kind token '%s'\n", kind);
            return 2;
        }
        if (!unit_spawned(unit)) { printf("REFUSE | NOUNIT\n"); return 3; }
        size_t n = mem_rows_for(unit, kind);
        printf("MEMORY | %s | kind=%s | rows=%zu\n", unit, kind, n);
        print_rows(unit, kind);
        return 0;
    }
    if (strcmp(verb, "add") == 0) {
        if (argc != 8) { usage(); return 2; }
        const char *unit = argv[4], *kind = argv[5];
        const char *subject = argv[6], *value = argv[7];
        if (!token_ok(unit)) {
            fprintf(stderr, "chim_memory_op: bad unit token '%s'\n", unit);
            return 2;
        }
        if (!kind_ok(kind)) {
            fprintf(stderr, "chim_memory_op: bad kind token '%s'\n", kind);
            return 2;
        }
        if (!token_ok(subject) || !token_ok(value)) {
            fprintf(stderr, "chim_memory_op: bad subject/value token\n");
            return 2;
        }
        if (!unit_spawned(unit)) { printf("REFUSE | NOUNIT\n"); return 3; }
        long total_after = (long)mem_rows_for(unit, NULL) + 1;
        if (total_after > g_mem_cap) {
            printf("REFUSE | MEMFULL | cap=%d\n", g_mem_cap);
            return 3;
        }
        printf("OK | %s remembers %s %s %s | total_after=%ld\n",
               unit, kind, subject, value, total_after);
        return 0;
    }
    fprintf(stderr, "chim_memory_op: unknown verb '%s'\n", verb);
    usage();
    return 2;
}
