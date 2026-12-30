/* tmojio_fx_op - which battle animation the new BOOP rows of a ledger ask for (the mapping is data: fx.pdl). It decides no rule and writes nothing.
 *   tmojio_fx_op <fx.pdl> <ledger.txt> <rows_already_seen> <role of Tmoji 0> <role of Tmoji 1> ...
 * Prints:   MOVE | name | ms | reach            (every MOVE row)
 *           ASLEEP | effect                      (the asleep row, if any)
 *           BOOP | attacker | target             (one per new BOOP row, followed by its steps)
 *           STEP | effect | ms | tmoji_id        (in fx.pdl file order)
 * Exit: 0 ok, 2 bad usage or a bad row. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o +x/tmojio_fx_op.+x tmojio_fx_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXR 32
typedef struct { char ev[24], fx[24], on[12]; int ms; } Row;
static Row R[MAXR];
static int nr;

static int split(char *s, char **f, int max) {
    int n = 0;
    for (char *p = strtok(s, "|"); p && n < max; p = strtok(NULL, "|")) {
        while (*p == ' ') p++;
        char *e = p + strlen(p);
        while (e > p && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0;
        f[n++] = p;
    }
    return n;
}
static void bad(const char *why) { fprintf(stderr, "tmojio_fx_op: %s\n", why); exit(2); }

int main(int argc, char **argv) {
    if (argc < 4) bad("usage: tmojio_fx_op <fx.pdl> <ledger.txt> <rows_seen> [role ...]");
    FILE *f = fopen(argv[1], "r");
    if (!f) bad("cannot read the fx rows");
    char ln[256], *c[8];
    while (fgets(ln, sizeof ln, f)) {
        if (ln[0] == '#') continue;
        int n = split(ln, c, 8);
        if (n == 0 || !c[0][0]) continue;
        if (n == 4 && !strcmp(c[0], "MOVE")) { printf("MOVE | %s | %d | %d\n", c[1], atoi(c[2]), atoi(c[3])); continue; }
        if (n != 5 || strcmp(c[0], "FX") || nr == MAXR) bad("a row is: FX | event | effect | ms | on, or MOVE | name | ms | reach");
        if (strlen(c[1]) >= sizeof R[0].ev || strlen(c[2]) >= sizeof R[0].fx || (strcmp(c[4], "target") && strcmp(c[4], "attacker"))) bad("bad FX row");
        if (strspn(c[2], "abcdefghijklmnopqrstuvwxyz0123456789_") != strlen(c[2])) bad("bad effect name");
        snprintf(R[nr].ev, sizeof R[nr].ev, "%s", c[1]); snprintf(R[nr].fx, sizeof R[nr].fx, "%s", c[2]); snprintf(R[nr].on, sizeof R[nr].on, "%s", c[4]);
        R[nr].ms = atoi(c[3]); nr++;
    }
    fclose(f);
    for (int i = 0; i < nr; i++) if (!strcmp(R[i].ev, "asleep")) printf("ASLEEP | %s\n", R[i].fx);
    f = fopen(argv[2], "r");
    if (!f) return 0;
    int seen = atoi(argv[3]), row = 0;
    while (fgets(ln, sizeof ln, f)) {
        if (++row <= seen) continue;
        int n = split(ln, c, 8);
        if (n != 6 || strcmp(c[0], "BOOP")) continue;                 /* BOOP | seq | id | target | dmg | left */
        int a = atoi(c[2]), t = atoi(c[3]), dmg = atoi(c[4]), left = atoi(c[5]);
        const char *role = a >= 0 && 4 + a < argc ? argv[4 + a] : "";
        printf("BOOP | %d | %d\n", a, t);
        for (int i = 0; i < nr; i++) {
            const char *e = R[i].ev;
            int hit = !strcmp(e, "boop") || (dmg > 1 && (!strcmp(e, "shout") || (!strncmp(e, "shout_", 6) && !strcmp(e + 6, role)))) || (left == 0 && (!strcmp(e, "faint") || !strcmp(e, "nap")));
            if (hit) printf("STEP | %s | %d | %d\n", R[i].fx, R[i].ms, !strcmp(R[i].on, "attacker") ? a : t);
        }
    }
    fclose(f);
    return 0;
}
