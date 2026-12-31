/* nand_sim - evaluates a NAND netlist (pure: reads a netlist file and name=value overrides, prints outputs, no ledger, no state).
 * Plan: 16.game/GLASS-WINDSHIELD-GLASS-BUILDING-AND-NAND-LOGIC-PLAN-2026-12-01.md section 3. Every gate is one NAND: out = NOT(in1 AND in2).
 * Netlist rows (pipe-delimited, '#' comments):
 *   INPUT  | name | value            0 or 1 (an override on the command line wins)
 *   GATE   | name | in1 | in2 | out   a NAND gate; a net is named by any word; an unset net reads 0
 *   WIRE   | out | in                 a copy (fan-out): out takes the value of in, one pass
 *   OUTPUT | name | net               a printed result
 *   AT     | name | x | y             where a part is drawn (HALO_EZ); ignored here
 * Feedback (a latch) is allowed. The circuit is evaluated in fixed passes from all-zero nets (deterministic): every pass
 * reads the PREVIOUS pass's nets, so a loop settles like a clocked circuit. Passes = 2 * (gates + wires + 8).
 * UNSTABLE: after the passes one more is computed; if any net would still change, the circuit did not settle (an SR latch from all-zero) and a last line
 *   "unstable <net> <net> ..." is printed. The values of those nets mean nothing.
 * Refused (exit 4): a name longer than 31 characters (it used to be cut and then silently never matched), a line too long to read, two gates or wires
 * driving one net, a gate driving an INPUT net.
 * Usage: nand_sim <netlist.pdl> [--nets] [name=value ...] [@net=value ...]
 *   --nets  also print every net as "net <name> <value>"
 * Exit 0 ok, 2 usage, 3 cannot read, 4 a bad row, 5 too many nets or out of memory.
 * Output: one line per OUTPUT row, "name value" (value 0 or 1). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXNET 4096     /* stated maximums; the arrays grow as the netlist needs them */
#define MAXROW 4096
#define NM 32
typedef struct { char name[NM]; int cur, nxt, held, stored, driven, isin; } Net;
typedef struct { int kind, a, b, out; } Gate;   /* kind 0 NAND (a,b in, out), 1 WIRE (a in, out) */
typedef struct { int net, v; } In;
typedef struct { char name[NM]; int net; } Out;
static Net *NET; static int nnet, cnet;
static Gate *G; static int ng, cg;
static In *IN; static int nin, cin_;
static Out *OUTS; static int nout, cout_;

static void die(int code, const char *why, const char *what) { fprintf(stderr, "nand_sim: %s%s%s\n", why, what ? ": " : "", what ? what : ""); exit(code); }
static void *grow(void *p, int n, int *cap, size_t size, int max) {
    if (n < *cap) return p;
    if (n >= max) die(5, "too many nets or rows", NULL);
    int c = *cap ? *cap * 2 : 16; if (c > max) c = max;
    void *q = realloc(p, (size_t)c * size); if (!q) die(5, "out of memory", NULL);
    *cap = c; return q;
}
static void check_name(const char *s) { if (strlen(s) >= NM) die(4, "name longer than 31 characters", s); }
static int net_id(const char *s) {
    check_name(s);
    for (int i = 0; i < nnet; i++) if (!strcmp(NET[i].name, s)) return i;
    NET = grow(NET, nnet, &cnet, sizeof *NET, MAXNET);
    memset(&NET[nnet], 0, sizeof *NET); snprintf(NET[nnet].name, NM, "%s", s);
    return nnet++;
}
static void add_input(int net, int v) { IN = grow(IN, nin, &cin_, sizeof *IN, MAXNET); IN[nin].net = net; IN[nin++].v = v; }
static void add_gate(int kind, int a, int b, int out) {
    if (NET[out].driven) die(4, "two gates drive one net", NET[out].name);
    NET[out].driven = 1;
    G = grow(G, ng, &cg, sizeof *G, MAXROW); G[ng].kind = kind; G[ng].a = a; G[ng].b = b; G[ng++].out = out;
}
static int split(char *l, char **x, int max) { int n = 0; char *p = l; while (n < max) { x[n++] = p; char *b = strchr(p, '|'); if (!b) break; *b = 0; p = b + 1; } for (int i = 0; i < n; i++) { while (*x[i] == ' ' || *x[i] == '\t') x[i]++; char *e = x[i] + strlen(x[i]); while (e > x[i] && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; } return n; }
/* one pass: nxt from cur */
static void pass(void) {
    for (int n = 0; n < nnet; n++) NET[n].nxt = NET[n].cur;
    for (int i = 0; i < nin; i++) NET[IN[i].net].nxt = IN[i].v;
    for (int g = 0; g < ng; g++) NET[G[g].out].nxt = G[g].kind == 0 ? !(NET[G[g].a].cur && NET[G[g].b].cur) : NET[G[g].a].cur;
}
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: nand_sim <netlist.pdl> [--nets] [name=value ...]\n"); return 2; }
    FILE *f = fopen(argv[1], "r"); if (!f) return 3;
    char l[512], *x[8];
    while (fgets(l, sizeof l, f)) {
        int whole = strchr(l, '\n') != NULL || feof(f);
        if (l[0] == '#') { if (!whole) { int c; while ((c = fgetc(f)) != EOF && c != '\n') { } } continue; }
        if (!whole) die(4, "line too long", NULL);
        if (l[0] == '\n' || l[0] == '\r') continue;
        int n = split(l, x, 8);
        if (n >= 3 && !strcmp(x[0], "INPUT")) { int id = net_id(x[1]); NET[id].isin = 1; add_input(id, atoi(x[2]) ? 1 : 0); }
        else if (n >= 5 && !strcmp(x[0], "GATE")) { check_name(x[1]); int a = net_id(x[2]), b = net_id(x[3]), o = net_id(x[4]); add_gate(0, a, b, o); }
        else if (n >= 3 && !strcmp(x[0], "WIRE")) { int a = net_id(x[2]), o = net_id(x[1]); add_gate(1, a, 0, o); }
        else if (n >= 3 && !strcmp(x[0], "OUTPUT")) { check_name(x[1]); int id = net_id(x[2]); OUTS = grow(OUTS, nout, &cout_, sizeof *OUTS, MAXROW); snprintf(OUTS[nout].name, NM, "%s", x[1]); OUTS[nout++].net = id; }
        else if (n >= 4 && !strcmp(x[0], "AT")) { check_name(x[1]); }   /* AT | name | x | y: where a part is drawn (HALO_EZ); no effect on the logic */
        else if (n >= 1 && x[0][0]) { fprintf(stderr, "bad row: %s\n", x[0]); fclose(f); return 4; }
    }
    fclose(f);
    for (int n = 0; n < nnet; n++) if (NET[n].isin && NET[n].driven) die(4, "a gate drives an INPUT net", NET[n].name);
    int all = 0;
    for (int a = 2; a < argc; a++) {
        if (!strcmp(argv[a], "--nets")) { all = 1; continue; }
        if (argv[a][0] == '@') continue;
        char *eq = strchr(argv[a], '='); if (!eq) return 2; *eq = 0;
        int id = net_id(argv[a]), v = atoi(eq + 1) ? 1 : 0, found = 0;
        for (int i = 0; i < nin; i++) if (IN[i].net == id) { IN[i].v = v; found = 1; }
        if (!found) add_input(id, v);
    }
    /* @name=value: the STORED value of a net before pass 0 (a latch remembers its last value: the caller feeds the previous state back in). Not forced: the gates decide after pass 0. */
    for (int a = 2; a < argc; a++) if (argv[a][0] == '@') { char *eq = strchr(argv[a] + 1, '='); if (!eq) return 2; *eq = 0; int id = net_id(argv[a] + 1); NET[id].cur = NET[id].stored = atoi(eq + 1) ? 1 : 0; NET[id].held = 1; }
    /* two phases: SETTLE (the stored nets are held, so the gates behind them fill in with no false pulse), then RUN (the stored nets are free, a latch now keeps or changes its value). */
    int settle = ng + 8, passes = 2 * settle;
    for (int p = 0; p < passes; p++) {
        pass();
        if (p < settle) for (int n = 0; n < nnet; n++) if (NET[n].held) NET[n].nxt = NET[n].stored;
        for (int n = 0; n < nnet; n++) NET[n].cur = NET[n].nxt;
    }
    for (int i = 0; i < nout; i++) printf("%s %d\n", OUTS[i].name, NET[OUTS[i].net].cur);
    if (all) for (int n = 0; n < nnet; n++) printf("net %s %d\n", NET[n].name, NET[n].cur);
    pass();
    int moving = 0;
    for (int n = 0; n < nnet; n++) if (NET[n].nxt != NET[n].cur) { if (!moving++) printf("unstable"); printf(" %s", NET[n].name); }
    if (moving) printf("\n");
    return 0;
}
