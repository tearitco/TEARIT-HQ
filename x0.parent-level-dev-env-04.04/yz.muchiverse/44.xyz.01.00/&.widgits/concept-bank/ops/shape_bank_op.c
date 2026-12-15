/* shape_bank_op - audit the Doom SHAPE bank: count rows by kind and by status, refuse a broken row. It draws nothing and edits nothing.
 * The bank (inputs/shapes.pdl) names every shape a game can draw and how it exists: RENDERED (a rig file is drawn), CONCEPT (words
 * only, the next agent may draw it) or ENGINE_ROW (hangar_events_op.c draws the event). One row per line, fields split on '|', trimmed.
 *   shape_bank_op <shapes.pdl>
 * Input:  SHAPE | name | kind | concept | rig=<file|-> | status=<RENDERED|CONCEPT|ENGINE_ROW> | notes    (other lines are ignored)
 * Output: stdout one line: n=<rows> hero=<n> enemy=<n> gun=<n> effect=<n> rendered=<n> concept=<n> engine=<n>
 * Exit:   0 ok | 2 usage, unreadable path or no SHAPE rows (stdout empty) | 3 a bad row, one FAIL line on stderr
 * Build:  gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o shape_bank_op shape_bank_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { HERO, ENEMY, GUN, EFFECT };
enum { RENDERED, CONCEPT, ENGINE };
static char *trim(char *s) {
    char *e; while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    e = s + strlen(s); while (e > s && strchr(" \t\r\n", e[-1])) *--e = '\0'; return s; }
static char *field(char **p) {
    char *s = *p, *bar; if (!s) return NULL; bar = strchr(s, '|');
    if (bar) { *bar = '\0'; *p = bar + 1; } else *p = NULL; return trim(s); }
static int kind_of(const char *k) {
    if (!strcmp(k, "hero")) return HERO;
    if (!strcmp(k, "enemy")) return ENEMY;
    if (!strcmp(k, "gun")) return GUN;
    if (!strcmp(k, "effect")) return EFFECT;
    return -1; }
static int status_of(const char *s) {
    if (!strcmp(s, "RENDERED")) return RENDERED;
    if (!strcmp(s, "CONCEPT")) return CONCEPT;
    if (!strcmp(s, "ENGINE_ROW")) return ENGINE;
    return -1; }
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: shape_bank_op <shapes.pdl>\n"); return 2; }
    FILE *in = fopen(argv[1], "r"); if (!in) { fprintf(stderr, "shape_bank_op: cannot read %s\n", argv[1]); return 2; }
    long n = 0, nk[4] = {0}, ns[3] = {0}; char *line = NULL, *f; size_t cap = 0;
    while (getline(&line, &cap, in) >= 0) {
        if (strncmp(line, "SHAPE", 5)) continue;
        char c = line[5]; if (c && c != '|' && c != ' ' && c != '\t' && c != '\r' && c != '\n') continue;
        n++; char *name = "", *kind = "", *rig = NULL, *status = NULL, *rest = line; int i = 0;
        while ((f = field(&rest))) {
            if (i == 1) name = f; else if (i == 2) kind = f;
            else if (i > 2) { if (!strncmp(f, "rig=", 4) && !rig) rig = f + 4; else if (!strncmp(f, "status=", 7) && !status) status = f + 7; }
            i++; }
        int k = kind_of(kind), s = status ? status_of(status) : -1; const char *why = NULL;
        if (!*name) why = "empty name";
        else if (k < 0) why = "kind not in {hero, enemy, gun, effect}";
        else if (!status) why = "missing status";
        else if (s < 0) why = "unknown status";
        else if (s == RENDERED && (!rig || !*rig || !strcmp(rig, "-"))) why = "RENDERED row without a rig";
        if (why) { fprintf(stderr, "FAIL row %ld (%s): %s\n", n, *name ? name : "-", why); free(line); fclose(in); return 3; }
        nk[k]++; ns[s]++;
    }
    free(line); fclose(in);
    if (!n) { fprintf(stderr, "shape_bank_op: no SHAPE rows in %s\n", argv[1]); return 2; }
    printf("n=%ld hero=%ld enemy=%ld gun=%ld effect=%ld rendered=%ld concept=%ld engine=%ld\n",
           n, nk[HERO], nk[ENEMY], nk[GUN], nk[EFFECT], ns[RENDERED], ns[CONCEPT], ns[ENGINE]);
    return 0; }
