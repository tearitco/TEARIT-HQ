/* elev_op - the 3-floor elevator's ledger verb (2026-12-01). The floor is a LEDGER fact: one row per tick, appended, never edited.
 *   elev_op tick <ledger.txt> <netlist.pdl> <calls: three digits r0 r1 r2, e.g. 001> <nand_sim binary>
 * The current floor is the LAST "FLOOR" row of the ledger (none = floor 0). A tick runs the netlist (nand_sim) with that floor and the calls,
 * then appends:  FLOOR | <n1><n0> | arrived <0|1> | calls <r0r1r2>   (the next floor). Nothing else is stored: no state file.
 *   elev_op show <ledger.txt>     prints the current floor (from the last row) and the number of ticks.
 * Exit: 0 ok, 2 usage, 3 cannot read/write, 4 the netlist did not answer, 5 a bad ledger row. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int last_floor(const char *led, int *ticks, int *bad) {
    FILE *f = fopen(led, "r"); int fl = 0; *ticks = 0; *bad = 0; if (!f) return 0; char l[256];
    while (fgets(l, sizeof l, f)) { if (strncmp(l, "FLOOR |", 7)) continue; (*ticks)++;
        int n1, n0; if (sscanf(l + 7, " %1d%1d", &n1, &n0) != 2) { *bad = 1; continue; } if (n1 > 1 || n0 > 1 || (n1 && n0)) { *bad = 1; continue; } fl = n1 * 2 + n0; }
    fclose(f); return fl;
}
int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "show")) { int t, bad; int fl = last_floor(argv[2], &t, &bad); if (bad) return 5; printf("floor %d ticks %d\n", fl, t); return 0; }
    if (argc != 6 || strcmp(argv[1], "tick")) { fprintf(stderr, "usage: elev_op tick <ledger> <netlist> <r0r1r2> <nand_sim>\n       elev_op show <ledger>\n"); return 2; }
    const char *led = argv[2], *net = argv[3], *calls = argv[4], *sim = argv[5];
    if (strlen(calls) != 3 || calls[0] < '0' || calls[0] > '1' || calls[1] < '0' || calls[1] > '1' || calls[2] < '0' || calls[2] > '1') return 2;
    int t, bad; int fl = last_floor(led, &t, &bad); if (bad) return 5;
    char cmd[1024]; snprintf(cmd, sizeof cmd, "\"%s\" \"%s\" f1=%d f0=%d r0=%c r1=%c r2=%c", sim, net, fl >> 1, fl & 1, calls[0], calls[1], calls[2]);
    FILE *p = popen(cmd, "r"); if (!p) return 4; char l[128]; int n1 = -1, n0 = -1, arr = -1;
    while (fgets(l, sizeof l, p)) { if (!strncmp(l, "n1 ", 3)) n1 = atoi(l + 3); else if (!strncmp(l, "n0 ", 3)) n0 = atoi(l + 3); else if (!strncmp(l, "arrived ", 8)) arr = atoi(l + 8); }
    int rc = pclose(p); if (rc != 0 || n1 < 0 || n0 < 0 || arr < 0) return 4;
    FILE *f = fopen(led, "a"); if (!f) return 3;
    fprintf(f, "FLOOR | %d%d | arrived %d | calls %s\n", n1, n0, arr, calls); fclose(f);
    printf("floor %d -> %d arrived %d\n", fl, n1 * 2 + n0, arr); return 0;
}
