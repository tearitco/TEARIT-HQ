/* box_cull_op (2026-12-24): the command line of the pure block ../box_cull.c, so a harness case (and an AI tool call) can ask "which items are drawn".
 *   box_cull_op <items.pdl> <viewer_x> <viewer_y> <max_dist> <budget>
 *   items.pdl rows: `ITEM | name | x | y | cost | pinned(0/1)` (`#` lines and blanks are skipped; at most 512 items).
 *   Prints one line per item in file order: `KEEP <name>` or `CULL <name>`, then `USED <boxes> OF <budget> KEPT <n> CULLED <m>`.
 *   max_dist < 0 means no distance limit. Exit 0 ok, 2 usage, 3 unreadable or malformed items file (nothing printed).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/box_cull_op.+x ops/box_cull_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../box_cull.c"
int main(int argc, char **argv) {
    static BcItem it[512]; static char nm[512][48]; static int keep[512]; int n = 0, i, kept = 0, used; char ln[400]; FILE *f;
    if (argc != 6) { fprintf(stderr, "usage: box_cull_op <items.pdl> <viewer_x> <viewer_y> <max_dist> <budget>\n"); return 2; }
    if (!(f = fopen(argv[1], "r"))) { fprintf(stderr, "cannot read %s\n", argv[1]); return 3; }
    while (fgets(ln, sizeof ln, f)) {
        int x, y, c, p;
        if (ln[0] == '#' || ln[0] == '\n') continue;
        if (n >= 512 || sscanf(ln, "ITEM | %47[^|] | %d | %d | %d | %d", nm[n], &x, &y, &c, &p) != 5) { fclose(f); fprintf(stderr, "bad row: %s", ln); return 3; }
        { char *e = nm[n] + strlen(nm[n]); while (e > nm[n] && e[-1] == ' ') *--e = 0; }
        it[n].x = x; it[n].y = y; it[n].cost = c; it[n].pinned = p; n++;
    }
    fclose(f);
    used = bc_select(it, n, atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]), keep);
    for (i = 0; i < n; i++) { printf("%s %s\n", keep[i] ? "KEEP" : "CULL", nm[i]); kept += keep[i]; }
    printf("USED %d OF %d KEPT %d CULLED %d\n", used, atoi(argv[5]), kept, n - kept);
    return 0;
}
