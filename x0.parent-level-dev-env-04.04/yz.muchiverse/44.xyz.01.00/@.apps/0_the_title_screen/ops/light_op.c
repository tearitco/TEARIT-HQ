/* light_op (2026-12-14): DERIVED traffic lights (a pure function of (row, time), nothing stored) and a SAFETY CHECK that two crossing lights are never both open, a proof that can fail. DRAFTED by a free worker on the MAC (opencode subq-savant-1.4-free), read line by line; ONE change by claude: a hash comment is stripped ANYWHERE on a line (the draft only skipped lines that START with it). Judged by case light_op. Not built: junction logic over several lights, pedestrian phases. 
 * nothing is stored; plus a SAFETY CHECK that two crossing lights are never both open - a proof that can
 * fail (a badly offset or stuck light must be reported).
 *   light_op state <file.pdl> <t_ms>
 *   light_op conflict <file.pdl> <t0_ms> <t1_ms> <step_ms> <idA> <idB>
 * FILE: " | " separated rows, '#' comment lines and blank lines skipped:
 *      LIGHT | id | period_ms | green_ms | yellow_ms | offset_ms
 *      red = period - green - yellow must be above 0 (else exit 3). Up to 64 lights.
 * state: for every LIGHT in file order, ph = (t_ms + offset_ms) floor-mod period_ms (never negative);
 *      ph < green -> GREEN, ms_left green - ph; ph < green + yellow -> YELLOW, ms_left green + yellow - ph;
 *      else RED, ms_left period - ph. Prints "LIGHT | <id> | <STATE> | <ms_left>".
 * conflict: for t = t0, t0+step, ... while t <= t1: at the first t where BOTH ids are not RED (GREEN or
 *      YELLOW) prints "CONFLICT | <t> | <idA> | <idB>" and exits 1; if never, "SAFE | samples <count>".
 * Exit: 0 ok, 1 a conflict was found (conflict only), 2 bad usage,
 *      3 unreadable file, a bad row, or an unknown id.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/light_op.+x ops/light_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXLIGHT 64
#define IDLEN 64
#define LBUF 1024

struct light { char id[IDLEN]; long long period, green, yellow, offset; };
static struct light lights[MAXLIGHT];
static int nlights;

static void trim(char *s) {
    size_t n; char *p = s;
    while (*p == ' ' || *p == '\t') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0; }

static int parse_ll(const char *s, long long *v) {
    char *e; long long n;
    if (!s || !*s) return 0;
    n = strtoll(s, &e, 10);
    if (e == s || *e) return 0;
    *v = n; return 1; }

static int split(char *ln, char *fld[], int max) {
    int n = 1;
    fld[0] = ln;
    for (char *c = ln; *c; c++)
        if (*c == '|') { *c = 0; if (n >= max) return -1; fld[n++] = c + 1; }
    for (int i = 0; i < n; i++) trim(fld[i]);
    return n; }

static int add_row(char *fld[], int nf) {
    struct light *l;
    if (nf != 6 || strcmp(fld[0], "LIGHT")) return -1;
    if (!fld[1][0] || (int)strlen(fld[1]) >= IDLEN || nlights >= MAXLIGHT) return -1;
    l = &lights[nlights];
    if (!parse_ll(fld[2], &l->period) || !parse_ll(fld[3], &l->green) ||
        !parse_ll(fld[4], &l->yellow) || !parse_ll(fld[5], &l->offset)) return -1;
    /* red above 0 is required; written without green+yellow so huge values cannot overflow */
    if (l->period <= 0 || l->green < 0 || l->yellow < 0 ||
        l->green >= l->period || l->yellow >= l->period - l->green) return -1;
    snprintf(l->id, sizeof l->id, "%s", fld[1]);
    nlights++;
    return 0; }

static int load(const char *path) {
    FILE *f = fopen(path, "r");
    char ln[LBUF];
    if (!f) { fprintf(stderr, "light_op: cannot read %s\n", path); return -1; }
    nlights = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *fld[8]; int nf;
        ln[strcspn(ln, "\r\n")] = 0;
        { char *hc = strchr(ln, 0x23); if (hc) *hc = 0; }   /* a comment may follow the fields */
        trim(ln);
        if (!ln[0] || ln[0] == '#') continue;   /* blank and comment lines are not rows */
        nf = split(ln, fld, 8);
        if (add_row(fld, nf)) { fprintf(stderr, "light_op: bad row in %s\n", path); fclose(f); return -1; }
    }
    fclose(f);
    return 0; }

enum { GREEN, YELLOW, RED };
static const char *const names[] = { "GREEN", "YELLOW", "RED" };

static int state_at(const struct light *l, long long t, long long *left) {
    long long ph = (t + l->offset) % l->period;
    if (ph < 0) ph += l->period;   /* floor modulo: a negative time must not give a negative phase */
    if (ph < l->green) { *left = l->green - ph; return GREEN; }
    if (ph < l->green + l->yellow) { *left = l->green + l->yellow - ph; return YELLOW; }
    *left = l->period - ph; return RED; }

static int find(const char *id) {
    for (int i = 0; i < nlights; i++) if (!strcmp(lights[i].id, id)) return i;
    return -1; }

static int usage(void) {
    fprintf(stderr, "usage: light_op state <file.pdl> <t_ms> | light_op conflict <file.pdl> <t0_ms> <t1_ms> <step_ms> <idA> <idB>\n");
    return 2; }

int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "state")) {
        long long t;
        if (argc != 4 || !parse_ll(argv[3], &t)) return usage();
        if (load(argv[2])) return 3;
        for (int i = 0; i < nlights; i++) {
            long long left; int st = state_at(&lights[i], t, &left);
            printf("LIGHT | %s | %s | %lld\n", lights[i].id, names[st], left); }
        return 0; }
    if (argc >= 2 && !strcmp(argv[1], "conflict")) {
        long long t0, t1, step, t, n = 0; int a, b;
        if (argc != 8 || !parse_ll(argv[3], &t0) || !parse_ll(argv[4], &t1) ||
            !parse_ll(argv[5], &step) || step <= 0) return usage();
        if (load(argv[2])) return 3;
        if ((a = find(argv[6])) < 0 || (b = find(argv[7])) < 0) {
            fprintf(stderr, "light_op: unknown id %s\n", find(argv[6]) < 0 ? argv[6] : argv[7]);
            return 3; }
        for (t = t0; t <= t1; ) {
            long long left;
            n++;
            if (state_at(&lights[a], t, &left) != RED && state_at(&lights[b], t, &left) != RED) {
                printf("CONFLICT | %lld | %s | %s\n", t, lights[a].id, lights[b].id);
                return 1; }
            /* unsigned difference: t1 - t cannot overflow; a wrapped huge value just means t1 is far away */
            if ((unsigned long long)t1 - (unsigned long long)t < (unsigned long long)step) break;
            t += step; }
        printf("SAFE | samples %lld\n", n);
        return 0; }
    return usage(); }
