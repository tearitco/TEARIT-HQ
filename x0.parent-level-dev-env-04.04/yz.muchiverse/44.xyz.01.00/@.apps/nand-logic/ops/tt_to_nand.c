/* tt_to_nand - turns a truth table into a NAND netlist (pure: text in, text out). Sum of products: every row with output 1 is an
 * AND of its literals; the outputs are ORs of those ANDs; every AND, OR and NOT is built from NAND gates only (nand_sim evaluates it).
 * Table file (# comments):
 *   IN  a b c          the input names, in order
 *   OUT sum cout       the output names
 *   0 1 1 | 0 1        one row per combination you list; inputs | outputs. Combinations not listed read as 0 (say so in the table).
 * Usage: tt_to_nand <table.txt> [out.pdl]      writes the netlist (stdout when no file is given). Exit 0 ok, 2 usage, 3 cannot read, 4 bad table, 5 too big.
 * Gate count: an AND of k literals is 2(k-1) NANDs plus the NOTs; an OR of t terms is about 3(t-1)+... gates. Small tables only (up to 16 inputs). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXIN 16
#define MAXOUT 16
#define MAXROW 4096
#define NMAX 48
static char INN[MAXIN][NMAX], OUTN[MAXOUT][NMAX]; static int nin, nout;
static int ROW[MAXROW][MAXIN], RO[MAXROW][MAXOUT]; static int nrow;
static FILE *o; static int gcount, ncount;
static void gate(const char *a, const char *b, const char *out) { fprintf(o, "GATE | g%d | %s | %s | %s\n", ++gcount, a, b, out); }
static void newnet(char *buf) { snprintf(buf, NMAX, "int_%d", ++ncount); }
static char NOTN[MAXIN][NMAX]; static int hasnot[MAXIN];
static void make_not(int i, char *out) { if (!hasnot[i]) { snprintf(NOTN[i], NMAX, "not_%s", INN[i]); gate(INN[i], INN[i], NOTN[i]); hasnot[i] = 1; } snprintf(out, NMAX, "%s", NOTN[i]); }
int main(int argc, char **argv) {
    if (argc != 2 && argc != 3) { fprintf(stderr, "usage: tt_to_nand <table.txt> [out.pdl]\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) return 3;
    char l[512];
    while (fgets(l, sizeof l, f)) { char *h = strchr(l, '#'); if (h) *h = 0; char *p = l; while (*p == ' ' || *p == '\t') p++;
        if (!*p || *p == '\n') continue;
        if (!strncmp(p, "IN", 2) && (p[2] == ' ' || p[2] == '\t')) { char *t = strtok(p + 2, " \t\r\n"); while (t) { if (nin >= MAXIN) { fclose(f); return 5; } snprintf(INN[nin++], NMAX, "%s", t); t = strtok(NULL, " \t\r\n"); } continue; }
        if (!strncmp(p, "OUT", 3) && (p[3] == ' ' || p[3] == '\t')) { char *t = strtok(p + 3, " \t\r\n"); while (t) { if (nout >= MAXOUT) { fclose(f); return 5; } snprintf(OUTN[nout++], NMAX, "%s", t); t = strtok(NULL, " \t\r\n"); } continue; }
        char *bar = strchr(p, '|'); if (!bar || nin == 0 || nout == 0) { fclose(f); return 4; }
        *bar = 0; char *t = strtok(p, " \t\r\n"); int k = 0; while (t) { if (k >= nin || (strcmp(t, "0") && strcmp(t, "1"))) { fclose(f); return 4; } ROW[nrow][k++] = t[0] == '1'; t = strtok(NULL, " \t\r\n"); } if (k != nin) { fclose(f); return 4; }
        t = strtok(bar + 1, " \t\r\n"); k = 0; while (t) { if (k >= nout || (strcmp(t, "0") && strcmp(t, "1"))) { fclose(f); return 4; } RO[nrow][k++] = t[0] == '1'; t = strtok(NULL, " \t\r\n"); } if (k != nout) { fclose(f); return 4; }
        if (nrow >= MAXROW) { fclose(f); return 5; } nrow++; }
    fclose(f);
    o = argc == 3 ? fopen(argv[2], "w") : stdout; if (!o) return 3;
    for (int i = 0; i < nin; i++) fprintf(o, "INPUT | %s | 0\n", INN[i]);
    for (int y = 0; y < nout; y++) {
        int terms = 0; char acc[NMAX] = ""; 
        for (int r = 0; r < nrow; r++) { if (!RO[r][y]) continue;
            char cur[NMAX] = ""; int first = 1;
            for (int i = 0; i < nin; i++) { char lit[NMAX];
                if (ROW[r][i]) snprintf(lit, NMAX, "%s", INN[i]); else make_not(i, lit);
                if (first) { snprintf(cur, NMAX, "%s", lit); first = 0; continue; }
                /* AND(cur, lit) = NOT(NAND(cur, lit)) */
                char nn[NMAX], nt[NMAX]; newnet(nn); gate(cur, lit, nn); newnet(nt); gate(nn, nn, nt); snprintf(cur, NMAX, "%s", nt); }
            if (!terms) { snprintf(acc, NMAX, "%s", cur); terms = 1; continue; }
            /* OR(acc, cur) = NAND(NOT acc, NOT cur) = NAND(NAND(acc,acc), NAND(cur,cur)) */
            char a1[NMAX], a2[NMAX], nx[NMAX]; newnet(a1); gate(acc, acc, a1); newnet(a2); gate(cur, cur, a2); newnet(nx); gate(a1, a2, nx); snprintf(acc, NMAX, "%s", nx); }
        if (!terms) { /* constant 0: AND(x, NOT x) of the first input */
            char nt[NMAX], z[NMAX]; make_not(0, nt); newnet(z); gate(INN[0], nt, z); newnet(nt); gate(z, z, nt); snprintf(acc, NMAX, "%s", nt); }   /* 2026-12-01 fix: z = AND-NAND (always 1); its NOT is the constant 0, which is the net to use (was z: a constant 1) */
        fprintf(o, "WIRE | %s | %s\n", OUTN[y], acc);
        fprintf(o, "OUTPUT | %s | %s\n", OUTN[y], OUTN[y]);
    }
    if (o != stdout) fclose(o);
    return 0;
}
