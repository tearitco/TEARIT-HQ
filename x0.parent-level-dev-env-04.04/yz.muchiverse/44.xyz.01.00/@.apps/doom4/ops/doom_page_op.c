/* doom_page_op - the dispatcher behind the Doom event pages (decision D195 for the player verbs, D196 for the monster phases,
 * EVENT-VERB-PAGES-DESIGN.md section 3.4).
 *
 *   doom_page_op <verb>      verb = move_n | move_e | move_s | move_w | fire | turn_l | turn_r | use | restart | mon_sight | mon_attack | mon_chase
 *
 * It holds NO rule. It maps the page's verb to the rule op's own command and execs it:
 *   move_n -> doom_hangar_op <house> player move N      fire -> doom_hangar_op <house> player fire
 *   mon_sight -> doom_hangar_op <house> phase sight     (mon_attack, mon_chase likewise)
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
    /* the rule op's argument list after <house>: one table row per page verb (the dispatcher table verbgen checks) */
    const char *args[4] = { NULL, NULL, NULL, NULL };
    char house[PATH_MAX], op[PATH_MAX + 64];
    if (argc != 2) { fprintf(stderr, "usage: doom_page_op <move_n|move_e|move_s|move_w|fire|turn_l|turn_r|use|restart|mon_sight|mon_attack|mon_chase>\n"); return 2; }
    if (!strcmp(v, "move_n")) { args[0] = "player"; args[1] = "move"; args[2] = "N"; }
    else if (!strcmp(v, "move_e")) { args[0] = "player"; args[1] = "move"; args[2] = "E"; }
    else if (!strcmp(v, "move_s")) { args[0] = "player"; args[1] = "move"; args[2] = "S"; }
    else if (!strcmp(v, "move_w")) { args[0] = "player"; args[1] = "move"; args[2] = "W"; }
    else if (!strcmp(v, "fire")) { args[0] = "player"; args[1] = "fire"; }
    else if (!strcmp(v, "turn_l")) { args[0] = "player"; args[1] = "turn"; args[2] = "L"; }
    else if (!strcmp(v, "turn_r")) { args[0] = "player"; args[1] = "turn"; args[2] = "R"; }
    else if (!strcmp(v, "use")) { args[0] = "player"; args[1] = "use"; }
    else if (!strcmp(v, "restart")) { args[0] = "player"; args[1] = "restart"; }
    else if (!strcmp(v, "mon_sight")) { args[0] = "phase"; args[1] = "sight"; }
    else if (!strcmp(v, "mon_attack")) { args[0] = "phase"; args[1] = "attack"; }
    else if (!strcmp(v, "mon_chase")) { args[0] = "phase"; args[1] = "chase"; }
    else { fprintf(stderr, "doom_page_op: unknown verb %s\n", v); return 2; }
    if (!find_house(house, sizeof house)) { fprintf(stderr, "doom_page_op: no house (xyzfs) above the working directory\n"); return 4; }
    snprintf(op, sizeof op, "%s/@.apps/doom4/ops/+x/doom_hangar_op.+x", house);
    if (args[2]) execl(op, op, house, args[0], args[1], args[2], (char *)NULL);
    else execl(op, op, house, args[0], args[1], (char *)NULL);
    perror("doom_page_op: exec doom_hangar_op");
    return 127;
}
