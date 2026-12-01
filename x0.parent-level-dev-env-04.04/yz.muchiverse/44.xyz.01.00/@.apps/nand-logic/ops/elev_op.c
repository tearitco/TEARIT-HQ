/* elev_op - the 3-floor elevator's ledger verbs (2026-12-01). Every fact is an appended row; nothing else is stored.
 *   elev_op call  <ledger> <floor 0|1|2>                 a button press: appends  CALL | <floor>
 *   elev_op tick  <ledger> <netlist.pdl> <nand_sim>      one tick: the floor is the last FLOOR row (none = 0), the pending calls
 *                                                         are derived from the CALL and CLEAR rows, the netlist gives the next floor
 *                                                         and the arrival; appends  FLOOR | <n1><n0> | arrived <0|1>, and when the car
 *                                                         stopped at a call, CLEAR | <floor>  (that call is served).
 *   elev_op show  <ledger>                               floor and tick count
 *   elev_op panel <ledger>                               the car and the pending calls, drawn as text (the museum panel's data)
 *   elev_op page  <ledger> <out.txt>                     the museum text page, written from the rows (a projection: delete it, rebuild it, same bytes)
 * Exit: 0 ok, 2 usage, 3 cannot read/write, 4 the netlist did not answer, 5 a bad row. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { int floor, ticks, bad; int on[3]; } St;
static void scan(const char *led, St *s) {
    memset(s, 0, sizeof *s); FILE *f = fopen(led, "r"); if (!f) return; char l[256];
    while (fgets(l, sizeof l, f)) {
        if (!strncmp(l, "FLOOR |", 7)) { s->ticks++; int n1, n0; if (sscanf(l + 7, " %1d%1d", &n1, &n0) != 2 || n1 > 1 || n0 > 1 || (n1 && n0)) { s->bad = 1; continue; } s->floor = n1 * 2 + n0; }
        else if (!strncmp(l, "CALL |", 6)) { int k = atoi(l + 6); if (k >= 0 && k < 3) s->on[k] = 1; else s->bad = 1; }
        else if (!strncmp(l, "CLEAR |", 7)) { int k = atoi(l + 7); if (k >= 0 && k < 3) s->on[k] = 0; else s->bad = 1; } }
    fclose(f);
}
int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "call")) { int k = atoi(argv[3]); if (k < 0 || k > 2 || strlen(argv[3]) != 1) return 2;
        FILE *f = fopen(argv[2], "a"); if (!f) return 3; fprintf(f, "CALL | %d\n", k); fclose(f); printf("call %d\n", k); return 0; }
    if (argc == 3 && !strcmp(argv[1], "show")) { St s; scan(argv[2], &s); if (s.bad) return 5; printf("floor %d ticks %d\n", s.floor, s.ticks); return 0; }
    if (argc == 3 && !strcmp(argv[1], "panel")) { St s; scan(argv[2], &s); if (s.bad) return 5;
        for (int k = 2; k >= 0; k--) printf("%d |%s| %s%s\n", k, k == s.floor ? "CAR" : "   ", s.on[k] ? "call" : "    ", k == s.floor ? "  <- car" : "");
        return 0; }
    if (argc == 5 && !strcmp(argv[1], "tick")) {
        const char *led = argv[2], *net = argv[3], *sim = argv[4]; St s; scan(led, &s); if (s.bad) return 5;
        char calls[4] = { '0' + s.on[0], '0' + s.on[1], '0' + s.on[2], 0 };
        char cmd[1024]; snprintf(cmd, sizeof cmd, "\"%s\" \"%s\" f1=%d f0=%d r0=%c r1=%c r2=%c", sim, net, s.floor >> 1, s.floor & 1, calls[0], calls[1], calls[2]);
        FILE *p = popen(cmd, "r"); if (!p) return 4; char l[128]; int n1 = -1, n0 = -1, arr = -1;
        while (fgets(l, sizeof l, p)) { if (!strncmp(l, "n1 ", 3)) n1 = atoi(l + 3); else if (!strncmp(l, "n0 ", 3)) n0 = atoi(l + 3); else if (!strncmp(l, "arrived ", 8)) arr = atoi(l + 8); }
        int rc = pclose(p); if (rc != 0 || n1 < 0 || n0 < 0 || arr < 0) return 4;
        FILE *f = fopen(led, "a"); if (!f) return 3;
        fprintf(f, "FLOOR | %d%d | arrived %d | calls %s\n", n1, n0, arr, calls);
        if (arr) fprintf(f, "CLEAR | %d\n", s.floor);
        fclose(f);
        printf("floor %d -> %d arrived %d\n", s.floor, n1 * 2 + n0, arr); return 0; }
    if (argc == 4 && !strcmp(argv[1], "page")) { /* the museum text page (a PROJECTION: rebuilt from the rows, byte for byte) */
        St s; scan(argv[2], &s); if (s.bad) return 5; FILE *o = fopen(argv[3], "w"); if (!o) return 3;
        fprintf(o, "THE THREE-FLOOR ELEVATOR (museum text page, projection of the ledger)\n");
        for (int k = 2; k >= 0; k--) fprintf(o, "floor %d  %s%s%s\n", k, k == s.floor ? "[CAR]" : "     ", s.on[k] ? "  call pending" : "", "");
        fprintf(o, "buttons: call 0 | call 1 | call 2 | tick\n");
        fprintf(o, "ticks so far: %d\n", s.ticks);
        fclose(o); printf("page %s\n", argv[3]); return 0; }
    fprintf(stderr, "usage: elev_op call <ledger> <0|1|2> | tick <ledger> <netlist> <nand_sim> | show <ledger> | panel <ledger>\n"); return 2;
}
