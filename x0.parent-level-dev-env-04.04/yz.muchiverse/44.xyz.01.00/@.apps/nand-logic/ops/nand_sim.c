/* nand_sim - evaluates a NAND netlist (pure: reads a netlist file and name=value overrides, prints outputs, no ledger, no state).
 * Plan: 16.game/GLASS-WINDSHIELD-GLASS-BUILDING-AND-NAND-LOGIC-PLAN-2026-12-01.md section 3. Every gate is one NAND: out = NOT(in1 AND in2).
 * Netlist rows (pipe-delimited, '#' comments):
 *   INPUT  | name | value            0 or 1 (an override on the command line wins)
 *   GATE   | name | in1 | in2 | out   a NAND gate; a net is named by any word; an unset net reads 0
 *   WIRE   | out | in                 a copy (fan-out): out takes the value of in, one pass
 *   OUTPUT | name | net               a printed result
 *   AT     | name | x | y             where a part is drawn (HALO_EZ); ignored here
 * Feedback (a latch) is allowed. The circuit is evaluated in fixed passes from all-zero nets (deterministic): every pass
 * reads the PREVIOUS pass's nets, so a loop settles like a clocked circuit. Passes = gates + wires + 8.
 * Usage: nand_sim <netlist.pdl> [name=value ...]    Exit 0 ok, 2 usage, 3 cannot read, 4 a bad row, 5 too many nets.
 * Output: one line per OUTPUT row, "name value" (value 0 or 1). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXNET 4096
#define MAXROW 4096
#define NM 32
static char NET[MAXNET][NM]; static int nnet;
static int net_id(const char *s) { for (int i = 0; i < nnet; i++) if (!strcmp(NET[i], s)) return i; if (nnet >= MAXNET) return -1; snprintf(NET[nnet], NM, "%s", s); return nnet++; }
static int split(char *l, char **x, int max) { int n = 0; char *p = l; while (n < max) { x[n++] = p; char *b = strchr(p, '|'); if (!b) break; *b = 0; p = b + 1; } for (int i = 0; i < n; i++) { while (*x[i] == ' ' || *x[i] == '\t') x[i]++; char *e = x[i] + strlen(x[i]); while (e > x[i] && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; } return n; }
typedef struct { int kind; int a, b, out; } Gate;   /* kind 0 NAND (a,b in, out), 1 WIRE (a in, out) */
static Gate G[MAXROW]; static int ng;
static int IN[MAXNET], INV[MAXNET], nin;      /* INPUT nets and their values */
static int OUTN[MAXROW], nout; static char OUTNAME[MAXROW][NM];
static int cur[MAXNET], nxt[MAXNET]; static int held[MAXNET], stored[MAXNET];
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: nand_sim <netlist.pdl> [name=value ...]\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) return 3;
    char l[512], *x[8];
    while (fgets(l, sizeof l, f)) {
        if (l[0] == '#' || l[0] == '\n') continue;
        int n = split(l, x, 8);
        if (n >= 3 && !strcmp(x[0], "INPUT") && n >= 3) { int id = net_id(x[1]); if (id < 0 || nin >= MAXNET) { fclose(f); return 5; } IN[nin] = id; INV[nin++] = atoi(x[2]) ? 1 : 0; }
        else if (n >= 5 && !strcmp(x[0], "GATE")) { if (ng >= MAXROW) { fclose(f); return 5; } G[ng].kind = 0; G[ng].a = net_id(x[2]); G[ng].b = net_id(x[3]); G[ng].out = net_id(x[4]); if (G[ng].a < 0 || G[ng].b < 0 || G[ng].out < 0) { fclose(f); return 5; } ng++; }
        else if (n >= 3 && !strcmp(x[0], "WIRE")) { if (ng >= MAXROW) { fclose(f); return 5; } G[ng].kind = 1; G[ng].a = net_id(x[2]); G[ng].out = net_id(x[1]); if (G[ng].a < 0 || G[ng].out < 0) { fclose(f); return 5; } ng++; }
        else if (n >= 3 && !strcmp(x[0], "OUTPUT")) { if (nout >= MAXROW) { fclose(f); return 5; } snprintf(OUTNAME[nout], NM, "%s", x[1]); OUTN[nout++] = net_id(x[2]); }
        else if (n >= 4 && !strcmp(x[0], "AT")) continue;   /* AT | name | x | y: where a part is drawn (HALO_EZ); no effect on the logic */
        else if (n >= 1 && x[0][0] && strcmp(x[0], "")) { fprintf(stderr, "bad row: %s", l); fclose(f); return 4; }
    }
    fclose(f);
    for (int a = 2; a < argc; a++) { if (argv[a][0] == 0x40) continue; char *eq = strchr(argv[a], '='); if (!eq) return 2; *eq = 0; int id = net_id(argv[a]); if (id < 0) return 5; int v = atoi(eq + 1) ? 1 : 0;
        int found = 0; for (int i = 0; i < nin; i++) if (IN[i] == id) { INV[i] = v; found = 1; }
        if (!found) { if (nin >= MAXNET) return 5; IN[nin] = id; INV[nin++] = v; } }
    memset(cur, 0, sizeof cur);
    /* @name=value: the STORED value of a net before pass 0 (a latch remembers its last value: the caller feeds the previous state back in). Not forced: the gates decide after pass 0. */
    for (int a = 2; a < argc; a++) if (argv[a][0] == 0x40) { char *eq = strchr(argv[a] + 1, '='); if (!eq) return 2; *eq = 0; int id = net_id(argv[a] + 1); if (id < 0) return 5; cur[id] = stored[id] = atoi(eq + 1) ? 1 : 0; held[id] = 1; }
    /* two phases: SETTLE (the stored nets are held, so the gates behind them fill in with no false pulse), then RUN (the stored nets are free, a latch now keeps or changes its value). */
    int settle = ng + 8, passes = 2 * settle;
    for (int p = 0; p < passes; p++) {
        memcpy(nxt, cur, sizeof cur);
        for (int i = 0; i < nin; i++) nxt[IN[i]] = INV[i];
        for (int g = 0; g < ng; g++) {
            if (G[g].kind == 0) nxt[G[g].out] = !(cur[G[g].a] && cur[G[g].b]);
            else nxt[G[g].out] = cur[G[g].a]; }
        if (p < settle) for (int n = 0; n < nnet; n++) if (held[n]) nxt[n] = stored[n];
        memcpy(cur, nxt, sizeof cur);
    }
    for (int i = 0; i < nout; i++) printf("%s %d\n", OUTNAME[i], cur[OUTN[i]]);
    return 0;
}
