/* circuit_op - a tiny rate-model stepper over a connectome graph (2026-12-20). Spec and hand values: jobs/cn_circuit.task.txt, judge jobs/cn_judge.txt (independent awk oracle).
 *   circuit_op run   <graph> <stim> <steps> <leak> <out>      final state
 *   circuit_op trace <graph> <stim> <steps> <leak> <out>      the state after EVERY step: rows  T | <step 1..steps> | <name> | <value %.6f>  (step s = the state after s updates; the last step equals `run` with the same steps)
 * graph rows:  N | <name>   and   E | <from> | <to> | <weight>      stim rows:  STIM | <step> | <name> | <value>      (# lines and blank lines ignored)
 * Update (x(0)=0, synchronous): a_j = leak*x_j + stim(t,j) + sum over edges i->j of w*x_i ;  x_j(t+1) = tanh(a_j).
 * Output: one row per neuron in graph order  X | <name> | %.6f ; stdout one line  circuit neurons=N edges=E steps=S. Errors: stderr, exit 2, no output file.
 * Written by hand: the three free models failed on this job (provider server error / no output), per the house rule. Edges are arrays (no N x N matrix). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXN 100000

static void die(const char *m) { fprintf(stderr, "error: %s\n", m); exit(2); }

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
    return s;
}

/* split a row on '|' into at most n trimmed fields; returns the count */
static int fields(char *line, char **f, int n) {
    int k = 0;
    char *p = line;
    while (k < n) {
        f[k++] = p;
        char *b = strchr(p, '|');
        if (!b) break;
        *b = 0;
        p = b + 1;
    }
    for (int i = 0; i < k; i++) f[i] = trim(f[i]);
    return k;
}

static double num(const char *s) {
    char *e;
    double v = strtod(s, &e);
    if (e == s || *e) die("bad number");
    return v;
}

static char **names; static int nn;
static int *ef, *et; static double *ew; static long ne, ce;
static int *ss, *sn; static double *sv; static long ns, cs;      /* stim: step, neuron, value */

static int find(const char *nm) {
    for (int i = 0; i < nn; i++) if (!strcmp(names[i], nm)) return i;       /* graphs here are small; the hash is for a later, bigger op */
    return -1;
}

int main(int argc, char **argv) {
    int trace = argc == 7 && !strcmp(argv[1], "trace");
    if (argc != 7 || (strcmp(argv[1], "run") && !trace)) {
        fprintf(stderr, "usage: circuit_op run|trace <graph> <stim> <steps> <leak> <out>\n");
        return 2;
    }
    char *end;
    long steps = strtol(argv[4], &end, 10);
    if (*end || steps < 1) die("steps must be an integer >= 1");
    double leak = strtod(argv[5], &end);
    if (end == argv[5] || *end || leak < 0 || leak > 1) die("leak must be a number in [0,1]");

    FILE *g = fopen(argv[2], "r");
    if (!g) die("cannot read the graph");
    char line[4096], *f[6];
    /* pass 1: neurons */
    while (fgets(line, sizeof line, g)) {
        char *s = trim(line);
        if (!*s || *s == '#') continue;
        if (fields(s, f, 6) >= 2 && !strcmp(f[0], "N")) {
            if (!f[1][0]) die("empty neuron name");
            if (find(f[1]) >= 0) die("duplicate neuron name");
            if (nn >= MAXN) die("too many neurons");
            names = realloc(names, ((size_t)nn + 1) * sizeof *names);
            if (!names) die("out of memory");
            names[nn++] = strdup(f[1]);
        }
    }
    /* pass 2: edges */
    rewind(g);
    while (fgets(line, sizeof line, g)) {
        char *s = trim(line);
        if (!*s || *s == '#') continue;
        int k = fields(s, f, 6);
        if (!strcmp(f[0], "N")) { if (k < 2) die("malformed row"); continue; }
        if (strcmp(f[0], "E") || k != 4) die("malformed row");
        int a = find(f[1]), b = find(f[2]);
        if (a < 0 || b < 0) die("unknown neuron");
        double w = num(f[3]);
        if (ne == ce) {
            ce = ce ? ce * 2 : 256;
            ef = realloc(ef, (size_t)ce * sizeof *ef); et = realloc(et, (size_t)ce * sizeof *et); ew = realloc(ew, (size_t)ce * sizeof *ew);
            if (!ef || !et || !ew) die("out of memory");
        }
        ef[ne] = a; et[ne] = b; ew[ne] = w; ne++;
    }
    fclose(g);

    FILE *sf = fopen(argv[3], "r");
    if (!sf) die("cannot read the stimulus");
    while (fgets(line, sizeof line, sf)) {
        char *s = trim(line);
        if (!*s || *s == '#') continue;
        int k = fields(s, f, 6);
        if (strcmp(f[0], "STIM") || k != 4) die("malformed row");
        long t = strtol(f[1], &end, 10);
        if (*end || t < 0) die("bad step");
        int j = find(f[2]);
        if (j < 0) die("unknown neuron");
        double v = num(f[3]);
        if (ns == cs) {
            cs = cs ? cs * 2 : 64;
            ss = realloc(ss, (size_t)cs * sizeof *ss); sn = realloc(sn, (size_t)cs * sizeof *sn); sv = realloc(sv, (size_t)cs * sizeof *sv);
            if (!ss || !sn || !sv) die("out of memory");
        }
        ss[ns] = (int)t; sn[ns] = j; sv[ns] = v; ns++;
    }
    fclose(sf);

    FILE *o = NULL;
    double *x = calloc((size_t)(nn ? nn : 1), sizeof *x), *a = calloc((size_t)(nn ? nn : 1), sizeof *a);
    if (!x || !a) die("out of memory");
    for (long t = 0; t < steps; t++) {
        for (int j = 0; j < nn; j++) a[j] = leak * x[j];
        for (long k = 0; k < ns; k++) if (ss[k] == t) a[sn[k]] += sv[k];
        for (long k = 0; k < ne; k++) a[et[k]] += ew[k] * x[ef[k]];
        for (int j = 0; j < nn; j++) x[j] = tanh(a[j]);
        if (trace) {
            if (!o) { o = fopen(argv[6], "w"); if (!o) die("cannot write the output"); }
            for (int j = 0; j < nn; j++) fprintf(o, "T | %ld | %s | %.6f\n", t + 1, names[j], x[j]);
        }
    }

    if (!trace) {
        o = fopen(argv[6], "w");
        if (!o) die("cannot write the output");
        for (int j = 0; j < nn; j++) fprintf(o, "X | %s | %.6f\n", names[j], x[j]);
    }
    if (fclose(o)) die("cannot write the output");
    printf("circuit neurons=%d edges=%ld steps=%ld\n", nn, ne, steps);
    return 0;
}
