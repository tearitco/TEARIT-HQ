/* wanted_op (2026-12-14): the WANTED level derived from CRIME rows and the clock (nothing stored). DRAFTED by a free worker on the MAC (opencode subq-savant-1.4-free), read line by line and accepted by claude with no change; it refuses a rules/crimes file with an unknown crime kind even on another clone row (stricter than asked, kept). Judged by case wanted_op (hand values: 9 runs).
 *   wanted_op <rules.pdl> <crimes.pdl> <clone> <t_ms>    print "WANTED | <clone> | <stars> | <heat>"
 * FILES (" | " separated, '#' comments, blank lines skipped):
 *   rules:  HEAT | kind | amount    RULE | decay_per_s | number    STAR | n | min_heat
 *   crimes: CRIME | clone | kind | tick_ms
 * RULE For the asked clone count only crimes with tick_ms <= t_ms. H is the sum of their HEAT
 *      amounts and tlast the latest of their ticks: heat = max(0, H - decay_per_s*(t_ms - tlast)/1000),
 *      and 0 with no crime. stars is the largest n among STAR rows with heat >= min_heat, else 0.
 *      heat is printed with %.1f.
 * Exit: 0 ok, 2 bad usage or t_ms, 3 unreadable file or a CRIME whose kind has no HEAT row.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/wanted_op.+x ops/wanted_op.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LBUF 8192
#define MAXROW 256 /* more HEAT/STAR rows than any sane rules file; the excess is ignored */

static struct { char *kind; double amount; } heats[MAXROW];
static int nheat;
static double decay_per_s;
static struct { int n; double min_heat; } stars[MAXROW];
static int nstar;

static char *xstrdup(const char *s) { size_t n = strlen(s) + 1; char *p = malloc(n); if (p) memcpy(p, s, n); return p; }
static void strip_nl(char *s) { s[strcspn(s, "\r\n")] = 0; }
static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\t')) *--e = 0; return s; }
static int parse_ll(const char *s, long long *v) { char *e; if (!s || !*s) return 0; long long n = strtoll(s, &e, 10); if (e == s || *e) return 0; *v = n; return 1; }
static int parse_d(const char *s, double *v) { char *e; if (!s || !*s) return 0; double n = strtod(s, &e); if (e == s || *e) return 0; *v = n; return 1; }

/* split on '|' and trim each field: the PDL files pad fields ("HEAT | kind | 40") */
static int fields(char *ln, char *fld[], int max) {
    int n = 0; char *p = ln;
    while (n < max) {
        char *b = strchr(p, '|');
        if (b) *b = 0;
        fld[n++] = trim(p);
        if (!b) break;
        p = b + 1;
    }
    return n;
}

static FILE *open_input(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) fprintf(stderr, "wanted_op: cannot read %s\n", path);
    return f;
}

static int find_heat(const char *kind) {
    for (int i = 0; i < nheat; i++) if (!strcmp(heats[i].kind, kind)) return i;
    return -1;
}

static int load_rules(const char *path) {
    FILE *f = open_input(path);
    if (!f) return -1;
    char ln[LBUF];
    while (fgets(ln, sizeof ln, f)) {
        char *hash = strchr(ln, '#');
        if (hash) *hash = 0;
        strip_nl(ln);
        char *fld[4]; int nf = fields(ln, fld, 4);
        if (!fld[0][0]) continue; /* blank line */
        if (!strcmp(fld[0], "HEAT") && nf == 3) {
            double a;
            if (!parse_d(fld[2], &a)) continue;
            int i = find_heat(fld[1]);
            if (i >= 0) { heats[i].amount = a; continue; } /* a later row for the same kind wins */
            if (nheat < MAXROW) { heats[nheat].kind = xstrdup(fld[1]); heats[nheat].amount = a; if (heats[nheat].kind) nheat++; }
        } else if (!strcmp(fld[0], "RULE") && nf == 3 && !strcmp(fld[1], "decay_per_s")) {
            double d; if (parse_d(fld[2], &d)) decay_per_s = d;
        } else if (!strcmp(fld[0], "STAR") && nf == 3) {
            long long n; double m;
            if (parse_ll(fld[1], &n) && parse_d(fld[2], &m) && nstar < MAXROW) { stars[nstar].n = (int)n; stars[nstar].min_heat = m; nstar++; }
        }
    }
    fclose(f);
    return 0;
}

/* reads every CRIME row so an unknown kind is caught even for another clone, but sums only
   the asked clone's crimes that happened by t_ms */
static int scan_crimes(const char *path, const char *clone, long long t_ms, double *heat_out) {
    FILE *f = open_input(path);
    if (!f) return -1;
    char ln[LBUF];
    double H = 0; long long tlast = 0; int any = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *hash = strchr(ln, '#');
        if (hash) *hash = 0;
        strip_nl(ln);
        char *fld[5]; int nf = fields(ln, fld, 5);
        if (nf != 4 || strcmp(fld[0], "CRIME")) continue;
        long long tick;
        int h = find_heat(fld[2]);
        if (h < 0) { fprintf(stderr, "wanted_op: no HEAT row for kind %s\n", fld[2]); fclose(f); return -1; }
        if (!strcmp(fld[1], clone) && parse_ll(fld[3], &tick) && tick <= t_ms) {
            H += heats[h].amount;
            if (!any || tick > tlast) tlast = tick;
            any = 1;
        }
    }
    fclose(f);
    double h = any ? H - decay_per_s * (double)(t_ms - tlast) / 1000.0 : 0.0;
    *heat_out = h > 0 ? h : 0;
    return 0;
}

static int usage(void) { fprintf(stderr, "usage: wanted_op <rules.pdl> <crimes.pdl> <clone> <t_ms>\n"); return 2; }

int main(int argc, char **argv) {
    if (argc != 5) return usage();
    long long t_ms;
    if (!parse_ll(argv[4], &t_ms) || t_ms < 0) return usage();
    if (load_rules(argv[1])) return 3;
    double heat;
    if (scan_crimes(argv[2], argv[3], t_ms, &heat)) return 3;
    int best = 0;
    for (int i = 0; i < nstar; i++) if (heat >= stars[i].min_heat && stars[i].n > best) best = stars[i].n;
    printf("WANTED | %s | %d | %.1f\n", argv[3], best, heat);
    return 0;
}
