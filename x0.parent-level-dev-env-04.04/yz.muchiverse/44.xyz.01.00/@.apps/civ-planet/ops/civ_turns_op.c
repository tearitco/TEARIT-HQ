/* civ_turns_op (2026-12-20): play N turns of a civ ledger and write, for EACH turn, the three projections the globe page needs, so a film can photograph the units walking.
 * Usage: civ_turns_op <civ_op> <ledger> <civ_planet_op> <cells.txt> <size> <slot> <out_dir> <turns>
 * Per turn t (01..N) also turnTT.buttons.txt (the jump-bar rows).
 * Per turn t (01..N): `civ_op <ledger> endturn`, then out_dir/turnTT.pts (civ_op units + cities), turnTT.cells.txt (civ_planet_op project, slot) and turnTT.events.txt (civ_planet_op events).
 * Copy turnTT.cells.txt / turnTT.events.txt over the page's cells.txt / events.txt to show that turn. The ledger stays the only authority: every file here is a projection, safe to delete.
 * Exit 0 all turns done; 2 bad usage; 3 a step failed (message says which). Prints "TURN t units u cities c".
 * Paths must not contain a single quote. Run with the env civ_op needs (CIV_RULES, CIV_TEXT, CIV_TECH). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int run(const char *fmt, const char *a, const char *b, const char *c, const char *d, const char *e) {
    char cmd[20000];
    snprintf(cmd, sizeof cmd, fmt, a, b, c, d, e);
    return system(cmd);
}
static int count_prefix(const char *path, const char *pre) {
    FILE *f = fopen(path, "r"); char l[512]; int n = 0; size_t k = strlen(pre);
    if (!f) return -1;
    while (fgets(l, sizeof l, f)) if (strncmp(l, pre, k) == 0) n++;
    fclose(f); return n;
}
int main(int argc, char **argv) {
    int turns, i;
    if (argc != 9) { fprintf(stderr, "usage: civ_turns_op <civ_op> <ledger> <civ_planet_op> <cells.txt> <size> <slot> <out_dir> <turns>\n"); return 2; }
    turns = atoi(argv[8]);
    if (turns < 1 || turns > 99 || atoi(argv[5]) < 1 || atoi(argv[6]) < 0 || atoi(argv[6]) > 99) return 2;
    for (i = 1; i <= turns; i++) {
        char pts[4096], cel[4096], ev[4096], t[16];
        snprintf(t, sizeof t, "%02d", i);
        snprintf(pts, sizeof pts, "%s/turn%s.pts", argv[7], t);
        snprintf(cel, sizeof cel, "%s/turn%s.cells.txt", argv[7], t);
        snprintf(ev, sizeof ev, "%s/turn%s.events.txt", argv[7], t);
        if (run("'%s' '%s' endturn >/dev/null 2>&1", argv[1], argv[2], "", "", "") != 0) { fprintf(stderr, "endturn failed at turn %d\n", i); return 3; }
        { char cmd[20000]; snprintf(cmd, sizeof cmd, "{ '%s' '%s' units; '%s' '%s' cities; } > '%s'", argv[1], argv[2], argv[1], argv[2], pts); if (system(cmd) != 0) { fprintf(stderr, "units/cities failed at turn %d\n", i); return 3; } }
        { char cmd[20000]; snprintf(cmd, sizeof cmd, "'%s' project '%s' %s '%s' '%s' %s >/dev/null", argv[3], argv[4], argv[5], pts, cel, argv[6]); if (system(cmd) != 0) { fprintf(stderr, "project failed at turn %d\n", i); return 3; } }
        { char cmd[20000]; snprintf(cmd, sizeof cmd, "'%s' events '%s' '%s' %d >/dev/null", argv[3], pts, ev, i % 2 == 0); if (system(cmd) != 0) { fprintf(stderr, "events failed at turn %d\n", i); return 3; } }
        { char cmd[20000]; snprintf(cmd, sizeof cmd, "'%s' buttons '%s' '%s/turn%s.buttons.txt' >/dev/null", argv[3], pts, argv[7], t); if (system(cmd) != 0) { fprintf(stderr, "buttons failed at turn %d\n", i); return 3; } }
        printf("TURN %d units %d cities %d\n", i, count_prefix(pts, "unit "), count_prefix(pts, "city "));
    }
    return 0;
}
