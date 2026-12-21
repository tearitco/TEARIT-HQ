/* bank_places_op.c - the on-screen switch for the "jump-to" part of the left bank (owner 2026-12-21: charlie does not need the jump-to list; hybrid rule: a button, not a guess).
 *   bank_places_op <book dir> show|hide|toggle
 * <book dir> = the book folder (<house>/@.apps/<book>); the preference lives in <book dir>/state/bank_hide_places.txt: append-only, the LAST line is the state (1 = hide the places and game-entity jump buttons, 0 or no file = show).
 * It is a PREFERENCE (a user's window choice; it never changes a game outcome). The file is capped: past 4096 bytes it is rewritten as the one last line. Prints `places hidden` or `places shown`.
 * Exit 2 usage or an unsafe path (only letters, digits and _ - . / @ : allowed; the button row is run by a shell), 1 on a write failure.
 * Read by ops/earth_moth_driver.c stamps(). Judge: jobs/bank_places_judge.txt.
 * Build: gcc -std=gnu11 -O2 -Wall -Wextra -o ops/+x/bank_places_op.+x ops/bank_places_op.c */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int pathok(const char *s) {
    if (!*s) {
        return 0;
    }
    for (; *s; s++) {
        if (!isalnum((unsigned char)*s) && !strchr("_-./@:", *s)) {
            return 0;
        }
    }
    return 1;
}
static int last_state(const char *file) {
    FILE *f = fopen(file, "r");
    int st = 0;
    char ln[32];
    if (!f) {
        return 0;
    }
    while (fgets(ln, sizeof ln, f)) {
        if (ln[0] == '0' || ln[0] == '1') {
            st = ln[0] - '0';
        }
    }
    fclose(f);
    return st;
}
int main(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[2], "show") && strcmp(argv[2], "hide") && strcmp(argv[2], "toggle"))) {
        fprintf(stderr, "usage: bank_places_op <book dir> show|hide|toggle\n");
        return 2;
    }
    if (!pathok(argv[1])) {
        fprintf(stderr, "bank_places_op: unsafe path\n");
        return 2;
    }
    char dir[4200], file[4300];
    struct stat st;
    snprintf(dir, sizeof dir, "%s/state", argv[1]);
    mkdir(dir, 0755);
    snprintf(file, sizeof file, "%s/state/bank_hide_places.txt", argv[1]);
    int cur = last_state(file);
    int want = !strcmp(argv[2], "hide") ? 1 : !strcmp(argv[2], "show") ? 0 : !cur;
    const char *mode = (stat(file, &st) == 0 && st.st_size > 4096) ? "w" : "a";
    FILE *f = fopen(file, mode);
    if (!f) {
        fprintf(stderr, "bank_places_op: cannot write %s\n", file);
        return 1;
    }
    fprintf(f, "%d\n", want);
    fclose(f);
    printf(want ? "places hidden\n" : "places shown\n");
    return 0;
}
