/* elev_win.c - the action op of the elevator museum window (2026-12-01). The window's buttons run it; it only calls elev_op (the one authority of the ledger) and then
 * rewrites the window's projection ui.txt from the rows.
 *   elev_win call <0|1|2> <instance>   appends CALL through elev_op call, then refreshes
 *   elev_win tick - <instance>         one step through elev_op tick (netlist elevator3.pdl, nand_sim), then refreshes
 *   elev_win refresh - <instance>      rewrites ui.txt only
 * The instance dir is <museum>/window/instances/elevator; the ledger is <museum>/ledger.txt; the ops are in <nand-logic>/ops/+x/.
 * Build: gcc -std=gnu11 -Wall -O2 -o window/ops/+x/elev_win.+x window/ops/elev_win.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void run_capture(const char *cmd, char *out, size_t n) {
    out[0] = 0; FILE *p = popen(cmd, "r"); if (!p) return;
    size_t used = 0; while (used + 1 < n && fgets(out + used, (int)(n - used), p)) used = strlen(out);
    pclose(p);
}
static void join(char *dst, size_t n, const char *a, const char *b) { snprintf(dst, n, "%s/%s", a, b); }

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: elev_win call|tick|refresh <0|1|2|-> <instance> [renderer args ignored]\n"); return 2; }   /* the renderer appends its own two args after ours */
    const char *verb = argv[1], *arg = argv[2], *inst = argv[3];
    char museum[1024], nand[1024], ledger[1100], netlist[1100], elev_op[1100], nand_sim[1100], cmd[8192], ui[1100], tmp[1100], res[2048] = "", panel[2048] = "", show[512] = "";
    snprintf(museum, sizeof museum, "%s/../../..", inst);            /* instance -> instances -> window -> elevator */
    snprintf(nand, sizeof nand, "%s/../../../../..", inst);         /* the nand-logic book: instance -> instances -> window -> elevator -> museum -> nand-logic */
    snprintf(ledger, sizeof ledger, "%s/ledger.txt", museum);
    snprintf(netlist, sizeof netlist, "%s/netlists/elevator3.pdl", nand);
    snprintf(elev_op, sizeof elev_op, "%s/ops/+x/elev_op.+x", nand);
    snprintf(nand_sim, sizeof nand_sim, "%s/ops/+x/nand_sim.+x", nand);
    snprintf(ui, sizeof ui, "%s/.hq_manager/ui.txt", inst);
    snprintf(tmp, sizeof tmp, "%s/.hq_manager/ui.tmp", inst);

    if (!strcmp(verb, "call")) {
        if (strlen(arg) != 1 || arg[0] < '0' || arg[0] > '2') { fprintf(stderr, "floor must be 0, 1 or 2\n"); return 2; }
        snprintf(cmd, sizeof cmd, "'%s' call '%s' '%s' 2>&1", elev_op, ledger, arg);
        run_capture(cmd, res, sizeof res);
        snprintf(show, sizeof show, "last press: call floor %s", arg);
    } else if (!strcmp(verb, "tick")) {
        snprintf(cmd, sizeof cmd, "'%s' tick '%s' '%s' '%s' 2>&1", elev_op, ledger, netlist, nand_sim);
        run_capture(cmd, res, sizeof res);
        snprintf(show, sizeof show, "last press: one step");
    } else if (strcmp(verb, "refresh")) { fprintf(stderr, "unknown verb %s\n", verb); return 2; }

    /* the projection: floor, ticks and the panel, all read back from the ledger */
    snprintf(cmd, sizeof cmd, "'%s' show '%s' 2>&1", elev_op, ledger);
    char status[512] = ""; run_capture(cmd, status, sizeof status);
    snprintf(cmd, sizeof cmd, "'%s' panel '%s' 2>&1", elev_op, ledger);
    run_capture(cmd, panel, sizeof panel);
    char rows[3][256] = { "", "", "" }; int r = 0; char *save = NULL;
    for (char *ln = strtok_r(panel, "\n", &save); ln && r < 3; ln = strtok_r(NULL, "\n", &save)) snprintf(rows[r++], sizeof rows[0], "%s", ln);

    FILE *f = fopen(tmp, "w"); if (!f) { fprintf(stderr, "cannot write %s\n", tmp); return 3; }
    fprintf(f, "window_title=Glass elevator: three floors, built from NAND gates\n");
    fprintf(f, "floors_title=floors (top is 2)\n");
    fprintf(f, "panel_2=%s\npanel_1=%s\npanel_0=%s\n", rows[0], rows[1], rows[2]);
    fprintf(f, "panel_note=CAR marks the cabin floor. call = a button was pressed and is not served yet.\n");
    fprintf(f, "car_line=elevator cabin\n");
    fprintf(f, "last_result=%s", show);
    if (res[0]) fprintf(f, " -> %s", res);
    fprintf(f, "%s", res[0] && res[strlen(res) - 1] == '\n' ? "" : "\n");
    fprintf(f, "status_line=%s", status[0] ? status : "no ledger yet: press a call\n");
    if (status[0] && status[strlen(status) - 1] != '\n') fprintf(f, "\n");
    fclose(f);
    if (rename(tmp, ui) != 0) { fprintf(stderr, "cannot publish %s\n", ui); return 3; }
    printf("ok %s\n", verb);
    (void)join;
    return 0;
}
