/* cop_op (2026-12-14): ONE STEP of a police car pursuit state machine read from DATA. DRAFTED by a free worker on the MAC (opencode subq-savant-1.4-free), read line by line and accepted by claude with no change; judged by case cop_op (hand values: 14 steps incl. the edges).
 *   cop_op <fsm.pdl> step <state> <stars> <dist> <seen> <unseen_ms>   all numbers integers; seen is 0 or 1
 * DATA <fsm.pdl>: " | " separated fields, '#' comments, blank lines skipped:
 *      FSM | from | guards | next        and        SPEED | state | cells_per_second
 *      guards = tests joined by the character & with no spaces; a test is one of
 *      stars>=N stars<=N dist<=N dist>N seen=0 seen=1 unseen>=N (N an integer).
 * RULE read the FSM rows in FILE ORDER; the first row whose from equals the current state and whose
 *      tests ALL hold for the given numbers wins and the next state is its next; if no row matches the
 *      state stays. Print exactly "COP | <next state> | <speed of the next state>" using the SPEED row
 *      of the next state (an unknown next or current state: exit 3).
 * Exit: 0 ok, 2 bad usage or a non-number, 3 unreadable file, an unknown state, or a bad guard in the file.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/cop_op.+x ops/cop_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define LBUF 8192
#define MAXFSM 256
#define MAXSPD 256
#define MAXTESTS 32
#define NAMELEN 64

enum { T_STARS_GE, T_STARS_LE, T_DIST_LE, T_DIST_GT, T_SEEN_EQ, T_UNSEEN_GE };
enum { OP_GE = 1, OP_LE, OP_GT, OP_EQ };
struct test { int kind, n; };
struct fsm_row { char from[NAMELEN], next[NAMELEN]; struct test t[MAXTESTS]; int nt; };
struct speed { char state[NAMELEN]; int cps; };
static struct fsm_row fsm[MAXFSM]; static int nfsm;
static struct speed spd[MAXSPD]; static int nspd;
static int parse_int(const char *s, int *v) { char *e; long n; if (!s || !*s) return 0; n = strtol(s, &e, 10); if (e == s || *e) return 0; *v = (int)n; return 1; }
static void strip_nl(char *s) { s[strcspn(s, "\r\n")] = 0; }
static void trim(char *s) { int n = (int)strlen(s), i = 0; while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0; while (s[i] == ' ' || s[i] == '\t') i++; if (i) memmove(s, s + i, (size_t)(n - i) + 1); }
static void copy_name(char *d, const char *s) { size_t n = strlen(s); if (n >= NAMELEN) n = NAMELEN - 1; memcpy(d, s, n); d[n] = 0; }
static int split_fields(char *ln, char **fld, int max) {
    int nf = 0; char *p = ln;
    while (p && nf < max) { char *bar; fld[nf++] = p; bar = strchr(p, '|'); if (bar) { *bar = 0; p = bar + 1; } else p = NULL; }
    for (int i = 0; i < nf; i++) trim(fld[i]);
    return nf; }
static int parse_test(const char *s, struct test *t) {
    char name[16]; const char *p = s; int n = 0, op, v;
    while (*p && *p != '>' && *p != '<' && *p != '=') { if (n < (int)sizeof name - 1) name[n++] = *p; p++; }
    name[n] = 0;
    if (!strncmp(p, ">=", 2)) { op = OP_GE; p += 2; }
    else if (!strncmp(p, "<=", 2)) { op = OP_LE; p += 2; }
    else if (*p == '>') { op = OP_GT; p++; }
    else if (*p == '=') { op = OP_EQ; p++; }
    else return -1;
    if (!parse_int(p, &v)) return -1;
    if (!strcmp(name, "stars") && op == OP_GE) t->kind = T_STARS_GE;
    else if (!strcmp(name, "stars") && op == OP_LE) t->kind = T_STARS_LE;
    else if (!strcmp(name, "dist") && op == OP_LE) t->kind = T_DIST_LE;
    else if (!strcmp(name, "dist") && op == OP_GT) t->kind = T_DIST_GT;
    else if (!strcmp(name, "seen") && op == OP_EQ && (v == 0 || v == 1)) t->kind = T_SEEN_EQ;
    else if (!strcmp(name, "unseen") && op == OP_GE) t->kind = T_UNSEEN_GE;
    else return -1;
    t->n = v;
    return 0; }
static int parse_guards(char *g, struct fsm_row *r) {
    char *p = g;
    r->nt = 0;
    if (!*g) return 0;   /* an empty guards field has no tests, so all of them hold */
    while (p) {
        char *amp = strchr(p, '&'); if (amp) *amp = 0;
        if (r->nt >= MAXTESTS || parse_test(p, &r->t[r->nt])) return -1;
        r->nt++;
        p = amp ? amp + 1 : NULL; }
    return 0; }
static int load(const char *path) {
    FILE *f = fopen(path, "r");
    char ln[LBUF];
    if (!f) { fprintf(stderr, "cop_op: cannot read %s\n", path); return -1; }
    while (fgets(ln, sizeof ln, f)) {
        char *hash = strchr(ln, '#'), *fld[8]; int nf;
        if (hash) *hash = 0;                       /* '#' starts a comment, also after fields */
        strip_nl(ln);
        nf = split_fields(ln, fld, 8);
        if (nf < 1 || !fld[0][0]) continue;        /* blank line */
        if (!strcmp(fld[0], "FSM")) {
            if (nf != 4) continue;
            if (nfsm >= MAXFSM) { fclose(f); return -1; }
            copy_name(fsm[nfsm].from, fld[1]); copy_name(fsm[nfsm].next, fld[3]);
            if (parse_guards(fld[2], &fsm[nfsm])) { fclose(f); return -2; }   /* -2 means a bad guard, main exits 3 */
            nfsm++;
        } else if (!strcmp(fld[0], "SPEED")) {
            int cps, i;
            if (nf != 3 || !parse_int(fld[2], &cps)) continue;
            for (i = 0; i < nspd; i++) if (!strcmp(spd[i].state, fld[1])) break;
            if (i == nspd) { if (nspd >= MAXSPD) { fclose(f); return -1; } copy_name(spd[nspd].state, fld[1]); nspd++; }
            spd[i].cps = cps;   /* a later SPEED line wins, as a later geom cell does in title_step */
        }
    }
    fclose(f);
    return 0; }
static int test_holds(const struct test *t, int stars, int dist, int seen, int unseen) {
    switch (t->kind) {
    case T_STARS_GE: return stars >= t->n;
    case T_STARS_LE: return stars <= t->n;
    case T_DIST_LE: return dist <= t->n;
    case T_DIST_GT: return dist > t->n;
    case T_SEEN_EQ: return seen == t->n;
    case T_UNSEEN_GE: return unseen >= t->n;
    }
    return 0; }
static int find_speed(const char *state, int *cps) {
    for (int i = 0; i < nspd; i++) if (!strcmp(spd[i].state, state)) { *cps = spd[i].cps; return 1; }
    return 0; }
static int usage(void) { fprintf(stderr, "usage: cop_op <fsm.pdl> step <state> <stars> <dist> <seen> <unseen_ms>\n"); return 2; }
int main(int argc, char **argv) {
    int stars, dist, seen, unseen, cps, rc;
    const char *cur, *next;
    if (argc != 8 || strcmp(argv[2], "step")) return usage();
    if (!parse_int(argv[4], &stars) || !parse_int(argv[5], &dist) || !parse_int(argv[6], &seen) || !parse_int(argv[7], &unseen)) return usage();
    if (seen != 0 && seen != 1) return usage();   /* the usage fixes seen to 0 or 1 */
    rc = load(argv[1]);
    if (rc == -2) { fprintf(stderr, "cop_op: bad guard in %s\n", argv[1]); return 3; }
    if (rc) return 3;
    cur = argv[3]; next = cur;
    for (int i = 0; i < nfsm; i++) {
        int ok = 1;
        if (strcmp(fsm[i].from, cur)) continue;
        for (int j = 0; j < fsm[i].nt && ok; j++) ok = test_holds(&fsm[i].t[j], stars, dist, seen, unseen);
        if (ok) { next = fsm[i].next; break; }
    }
    /* no row matched means the state stays, so an unknown current state also dies here: it has no SPEED row */
    if (!find_speed(next, &cps)) { fprintf(stderr, "cop_op: unknown state %s\n", next); return 3; }
    printf("COP | %s | %d\n", next, cps);
    return 0; }
