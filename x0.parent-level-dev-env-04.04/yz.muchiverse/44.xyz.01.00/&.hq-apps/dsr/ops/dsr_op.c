/* dsr_op - one move in the market game: appends one row to state/ledger.txt, or says why not.
 *   dsr_op next|buy|sell|new <toy dir> [house]    (the window passes the toy dir and the house after the verb) */
#include "dsr_core.h"
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: dsr_op next|buy|sell|new <toy dir>\n"); return 2; }
    const char *verb = argv[1], *pkg = argv[2]; Dsr d; char row[96], path[4096];
    if (!dsr_load(pkg, &d)) { fprintf(stderr, "dsr_op: no companies in %s/companies.pdl\n", pkg); return 1; }
    DsrCo *c = &d.co[d.pick];
    if (!strcmp(verb, "new")) snprintf(row, sizeof(row), "NEW");
    else if (!strcmp(verb, "next")) snprintf(row, sizeof(row), "PICK|%s", d.co[(d.pick + 1) % d.n].tick);
    else if (!strcmp(verb, "buy")) { if (d.cash < d.lot * c->price) { fprintf(stderr, "dsr_op: not enough cash\n"); return 3; } snprintf(row, sizeof(row), "BUY|%s|%lld|%lld", c->tick, d.lot, c->price); }
    else if (!strcmp(verb, "sell")) { if (c->held < d.lot) { fprintf(stderr, "dsr_op: not enough shares\n"); return 3; } snprintf(row, sizeof(row), "SELL|%s|%lld|%lld", c->tick, d.lot, c->price); }
    else { fprintf(stderr, "dsr_op: unknown move %s\n", verb); return 2; }
    snprintf(path, sizeof(path), "%s/state/ledger.txt", pkg);
    FILE *f = fopen(path, "a"); if (!f) { perror(path); return 1; }
    fprintf(f, "%s\n", row); fclose(f);
    return 0;
}
