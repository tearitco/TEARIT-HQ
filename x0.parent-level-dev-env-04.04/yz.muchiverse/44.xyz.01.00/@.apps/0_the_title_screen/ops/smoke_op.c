/* smoke_op (2026-12-14): turn the HEALTH lines damage_op prints for a car into PARTICLE EMITTER rows, so a damaged engine smokes and a destroyed body burns. DRAFTED by a free worker (KILO, model kilo-auto/free, on the owner desktop 10.0.0.187; the two Nemotron models before it failed: one timed out, one failed the judge), read line by line and accepted by claude with no change. Pure: it writes only to stdout.
 * rows, so a damaged engine smokes and a destroyed body burns. Pure: it writes only to stdout.
 *   smoke_op <rules.pdl> <health.txt> <x> <y> <z>   print one EMITTER line per matching HEALTH line
 * DATA rules: "SMOKE | part | below_pct | kind | rate | dz" rows (" | " separated). health:
 *      "HEALTH | <vehicle> | <part> | <hp> | <max>" lines (numbers may be decimals; other lines
 *      such as STATUS are ignored). In both files '#' starts a comment anywhere and blank
 *      lines are skipped.
 * RULE for every HEALTH line in file order: pct = hp*100/max (0 if max is 0). Among the SMOKE
 *      rows for that part with pct strictly below below_pct, the one with the smallest
 *      below_pct (the most severe) wins, and one EMITTER line is printed for it; if no row
 *      holds, nothing is printed for that line. The seed is FNV-1a 32-bit (offset basis
 *      2166136261, prime 16777619) over "<vehicle>_<part>", taken modulo 100000, so the same
 *      vehicle and part always get the same emitter.
 *      EMITTER | smoke_<vehicle>_<part> | <kind> | <x %.3f> | <y %.3f> | <z+dz %.3f> |
 *              <rate as written in the rules> | <seed>
 * Exit: 0 ok, 2 bad usage or a non-number (x/y/z), 3 unreadable file or a bad row.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/smoke_op.+x ops/smoke_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define LBUF 8192
#define MAXFLD 16
static char *xstrdup(const char *s) { size_t n = strlen(s) + 1; char *p = malloc(n); if (p) memcpy(p, s, n); return p; }
static int parse_double(const char *s, double *v) { char *e; double n; if (!s || !*s) return 0; n = strtod(s, &e); if (e == s || *e) return 0; *v = n; return 1; }
static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    return s; }
static int split_fields(char *ln, char **fld) {
    int n = 0; char *c = ln;
    for (;;) {
        char *t = strchr(c, '|');
        if (t) *t = 0;
        if (n < MAXFLD) fld[n] = trim(c);
        n++;
        if (!t) break;
        c = t + 1; }
    return n; }
static unsigned seed_of(const char *veh, const char *part) {
    unsigned h = 2166136261u; const unsigned char *p;
    for (p = (const unsigned char *)veh; *p; p++) { h ^= *p; h *= 16777619u; }
    h ^= '_'; h *= 16777619u;   /* the '_' separator is part of the hashed "<vehicle>_<part>" text */
    for (p = (const unsigned char *)part; *p; p++) { h ^= *p; h *= 16777619u; }
    return h % 100000u; }
struct rule { char *part, *kind, *rate; double below, dz; };
static struct rule *rules; static int nrules, crules;
struct health { char *veh, *part; double hp, max; };
static struct health *health; static int nhealth, chealth;
static int add_rule(char *part, char *kind, char *rate, double below, double dz) {
    if (nrules >= crules) { int nc = crules ? crules * 2 : 16; void *np = realloc(rules, (size_t)nc * sizeof *rules); if (!np) return -1; rules = np; crules = nc; }
    rules[nrules].part = xstrdup(part); rules[nrules].kind = xstrdup(kind); rules[nrules].rate = xstrdup(rate);
    if (!rules[nrules].part || !rules[nrules].kind || !rules[nrules].rate) return -1;
    rules[nrules].below = below; rules[nrules].dz = dz; nrules++; return 0; }
static int add_health(char *veh, char *part, double hp, double max) {
    if (nhealth >= chealth) { int nc = chealth ? chealth * 2 : 16; void *np = realloc(health, (size_t)nc * sizeof *health); if (!np) return -1; health = np; chealth = nc; }
    health[nhealth].veh = xstrdup(veh); health[nhealth].part = xstrdup(part);
    if (!health[nhealth].veh || !health[nhealth].part) return -1;
    health[nhealth].hp = hp; health[nhealth].max = max; nhealth++; return 0; }
static int load_rules(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "smoke_op: cannot read %s\n", path); return -1; }
    char ln[LBUF];
    while (fgets(ln, sizeof ln, f)) {
        char *hsh = strchr(ln, '#'); if (hsh) *hsh = 0;   /* '#' starts a comment anywhere, so trailing text after it is not data */
        char *t = trim(ln); if (!*t) continue;
        char *fld[MAXFLD]; int nf = split_fields(t, fld);
        if (strcmp(fld[0], "SMOKE")) continue;   /* only SMOKE rows carry rules; other lines are not rows at all */
        if (nf < 6) { fclose(f); return -1; }
        double below, ratev, dz;
        /* rate is printed as written, but a non-number rate is still a bad row, like the other numbers */
        if (!parse_double(fld[2], &below) || !parse_double(fld[4], &ratev) || !parse_double(fld[5], &dz)) { fclose(f); return -1; }
        if (add_rule(fld[1], fld[3], fld[4], below, dz)) { fclose(f); return -1; } }
    fclose(f); return 0; }
static int load_health(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "smoke_op: cannot read %s\n", path); return -1; }
    char ln[LBUF];
    while (fgets(ln, sizeof ln, f)) {
        char *hsh = strchr(ln, '#'); if (hsh) *hsh = 0;
        char *t = trim(ln); if (!*t) continue;
        char *fld[MAXFLD]; int nf = split_fields(t, fld);
        if (strcmp(fld[0], "HEALTH")) continue;   /* STATUS and friends carry no health, so they never emit */
        if (nf < 5) { fclose(f); return -1; }
        double hp, max;
        if (!parse_double(fld[3], &hp) || !parse_double(fld[4], &max)) { fclose(f); return -1; }
        if (add_health(fld[1], fld[2], hp, max)) { fclose(f); return -1; } }
    fclose(f); return 0; }
static int usage(void) { fprintf(stderr, "usage: smoke_op <rules.pdl> <health.txt> <x> <y> <z>\n"); return 2; }
int main(int argc, char **argv) {
    if (argc != 6) return usage();
    double x, y, z;
    if (!parse_double(argv[3], &x) || !parse_double(argv[4], &y) || !parse_double(argv[5], &z)) return usage();
    if (load_rules(argv[1]) || load_health(argv[2])) return 3;
    for (int i = 0; i < nhealth; i++) {
        double pct = health[i].max == 0 ? 0 : health[i].hp * 100.0 / health[i].max;
        int best = -1;
        for (int j = 0; j < nrules; j++) {
            if (strcmp(rules[j].part, health[i].part)) continue;
            /* strict below on both tests: a part exactly at below_pct does not hold that rule, and the first of equal rules wins */
            if (!(pct < rules[j].below)) continue;
            if (best < 0 || rules[j].below < rules[best].below) best = j; }
        if (best < 0) continue;
        printf("EMITTER | smoke_%s_%s | %s | %.3f | %.3f | %.3f | %s | %u\n",
               health[i].veh, health[i].part, rules[best].kind, x, y, z + rules[best].dz,
               rules[best].rate, seed_of(health[i].veh, health[i].part)); }
    return 0; }
