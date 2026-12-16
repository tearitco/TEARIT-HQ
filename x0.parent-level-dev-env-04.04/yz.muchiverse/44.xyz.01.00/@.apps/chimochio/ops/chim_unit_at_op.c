/*
 * chim_unit_at_op -- binder: ledger unit derived at a board cell (2026-12-15).
 *
 * Usage: chim_unit_at_op <ledger.pdl> unit <x> <y>   (prints unit id)
 *        chim_unit_at_op <ledger.pdl> seat <x> <y>   (prints its seat)
 *
 * Replay: unit position = last MOVE target else SPAWN; units named as a
 * CAPTURE target are dead and never match. This is the {unit}/{seat}
 * binding the entity-context popup (pc_entity_ctx.sh chim branch) needs:
 * clicks carry a cell, chim ops address ledger unit ids.
 * Prints exactly one token on stdout, exit 0. No unit at cell:
 * "REFUSE | NONE" on stdout, exit 3. Usage/file/malformed: stderr, exit 2.
 * Build: gcc -std=c11 -Wall -Wextra -O2 -o ops/+x/chim_unit_at_op.+x ops/chim_unit_at_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#define LINE_CAP 8192
#define NAME_CAP 128
#define MAX_FIELDS 16

typedef struct { char name[NAME_CAP], seat[NAME_CAP]; int x, y, has_spawn; } Unit;
static void die2(const char *p, const char *m) { fprintf(stderr, "chim_unit_at_op: %s: %s\n", p, m); exit(2); }
static void *xrealloc(void *p, size_t n, const char *w) { void *q = realloc(p, n); if (!q) die2(w, "out of memory"); return q; }
static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    return s;
}
static int split_fields(char *line, char *fields[], int maxf) {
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
static int parse_int(const char *s, int *out) {
    if (!s || !*s) return 0;
    char *end = NULL; long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < INT_MIN || v > INT_MAX) return 0;
    *out = (int)v; return 1;
}
static int parse_pair(const char *s, int *x, int *y) {
    const char *c = strchr(s, ','); if (!c) return 0;
    char left[32]; size_t llen = (size_t)(c - s);
    if (llen == 0 || llen >= sizeof left) return 0;
    memcpy(left, s, llen); left[llen] = 0;
    return parse_int(trim(left), x) && parse_int(trim((char *)c + 1), y);
}
static int unit_find_or_add(Unit **a, size_t *n, size_t *cap, const char *name) {
    for (size_t i = 0; i < *n; i++) if (!strcmp((*a)[i].name, name)) return (int)i;
    if (*n == *cap) { *cap = *cap ? *cap * 2 : 16; *a = xrealloc(*a, *cap * sizeof **a, "ledger"); }
    memset(&(*a)[*n], 0, sizeof **a);
    snprintf((*a)[*n].name, NAME_CAP, "%s", name);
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

int main(int argc, char **argv) {
    if (argc != 5 || (strcmp(argv[2], "unit") && strcmp(argv[2], "seat"))) {
        fprintf(stderr, "usage: chim_unit_at_op <ledger.pdl> unit|seat <x> <y>\n"); return 2;
    }
    int want_seat = !strcmp(argv[2], "seat"), tx, ty;
    if (!parse_int(argv[3], &tx) || !parse_int(argv[4], &ty)) { fprintf(stderr, "chim_unit_at_op: bad coords\n"); return 2; }
    FILE *f = fopen(argv[1], "r");
    if (!f) die2(argv[1], "cannot open (missing?)");
    Unit *units = NULL; size_t nunits = 0, ucap = 0;
    char (*dead)[NAME_CAP] = NULL; size_t ndead = 0, dcap = 0;
    char line[LINE_CAP]; long lineno = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *t = trim(line);
        if (!*t || *t == '#') continue;
        char *fields[MAX_FIELDS]; int nf = split_fields(t, fields, MAX_FIELDS);
        if (nf < 1) continue;
        if (!strcmp(fields[0], "SPAWN")) {
            int sx, sy;
            if (nf < 7 || !parse_int(fields[5], &sx) || !parse_int(fields[6], &sy)) { fclose(f); fprintf(stderr, "%s:%ld: bad SPAWN row\n", argv[1], lineno); return 2; }
            int i = unit_find_or_add(&units, &nunits, &ucap, fields[1]);
            snprintf(units[i].seat, NAME_CAP, "%s", fields[2]);
            if (!units[i].has_spawn) { units[i].x = sx; units[i].y = sy; }
            units[i].has_spawn = 1;
        } else if (!strcmp(fields[0], "MOVE")) {
            int x1, y1;
            if (nf < 4 || !parse_pair(fields[3], &x1, &y1)) { fclose(f); fprintf(stderr, "%s:%ld: bad MOVE row\n", argv[1], lineno); return 2; }
            int i = unit_find_or_add(&units, &nunits, &ucap, fields[1]);
            units[i].x = x1; units[i].y = y1;
        } else if (!strcmp(fields[0], "CAPTURE")) {
            if (nf < 4) { fclose(f); fprintf(stderr, "%s:%ld: bad CAPTURE row\n", argv[1], lineno); return 2; }
            if (ndead == dcap) { dcap = dcap ? dcap * 2 : 16; dead = xrealloc(dead, dcap * sizeof *dead, argv[1]); }
            snprintf(dead[ndead++], NAME_CAP, "%s", fields[3]);
        } else if (!strcmp(fields[0], "REVIVE")) {
            if (nf != 4 || strcmp(fields[2], "by") || !*fields[1] || !*fields[3]) { fclose(f); fprintf(stderr, "%s:%ld: bad REVIVE row\n", argv[1], lineno); return 2; }
            dead_clear(dead, &ndead, fields[1]);
        }
    }
    fclose(f);
    for (size_t i = 0; i < nunits; i++) {
        if (!units[i].has_spawn || units[i].x != tx || units[i].y != ty) continue;
        int isdead = 0;
        for (size_t d = 0; d < ndead; d++) if (!strcmp(dead[d], units[i].name)) isdead = 1;
        if (isdead) continue;
        printf("%s\n", want_seat ? units[i].seat : units[i].name);
        free(units); free(dead);
        return 0;
    }
    printf("REFUSE | NONE\n");
    free(units); free(dead);
    return 3;
}
