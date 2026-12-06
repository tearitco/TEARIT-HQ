/* doom_page_op - the dispatcher behind the Doom event pages (decision D195, EVENT-VERB-PAGES-DESIGN.md section 3.4).
 *
 *   doom_page_op <verb>      verb = move_n | move_e | move_s | move_w | fire   (the verbs in verbs.pdl)
 *
 * It holds NO rule. It maps the page's verb to the rule op's own command and execs it:
 *   move_n -> doom_hangar_op <house> move N     fire -> doom_hangar_op <house> fire
 * The house is the first directory at or above the working directory that holds xyzfs (the page's cmd_1.sh cds into its
 * own event folder, so the walk finds the house from there). Exit codes are the rule op's (0 ok, 3 refused by a rule);
 * 2 usage, 4 no house, 127 the rule op cannot be run (the caller falls back to the raw op and logs it). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <sys/stat.h>

static int find_house(char *out, size_t cap) {
    char cwd[PATH_MAX], probe[PATH_MAX + 16];
    if (!getcwd(cwd, sizeof cwd)) return 0;
    for (;;) {
        struct stat st;
        snprintf(probe, sizeof probe, "%s/xyzfs", cwd);
        if (stat(probe, &st) == 0 && S_ISDIR(st.st_mode)) { snprintf(out, cap, "%s", cwd); return 1; }
        if (!strcmp(cwd, "/")) return 0;
        char *slash = strrchr(cwd, '/');
        if (!slash) return 0;
        if (slash == cwd) cwd[1] = 0; else *slash = 0;
    }
}

int main(int argc, char **argv) {
    const char *v = argc == 2 ? argv[1] : "";
    const char *sub = NULL, *arg = NULL;
    char house[PATH_MAX], op[PATH_MAX + 64];
    if (argc != 2) { fprintf(stderr, "usage: doom_page_op <move_n|move_e|move_s|move_w|fire>\n"); return 2; }
    if (!strcmp(v, "move_n")) { sub = "move"; arg = "N"; }
    else if (!strcmp(v, "move_e")) { sub = "move"; arg = "E"; }
    else if (!strcmp(v, "move_s")) { sub = "move"; arg = "S"; }
    else if (!strcmp(v, "move_w")) { sub = "move"; arg = "W"; }
    else if (!strcmp(v, "fire")) { sub = "fire"; }
    else { fprintf(stderr, "doom_page_op: unknown verb %s\n", v); return 2; }
    if (!find_house(house, sizeof house)) { fprintf(stderr, "doom_page_op: no house (xyzfs) above the working directory\n"); return 4; }
    snprintf(op, sizeof op, "%s/@.apps/doom/ops/+x/doom_hangar_op.+x", house);
    if (arg) execl(op, op, house, sub, arg, (char *)NULL);
    else execl(op, op, house, sub, (char *)NULL);
    perror("doom_page_op: exec doom_hangar_op");
    return 127;
}
