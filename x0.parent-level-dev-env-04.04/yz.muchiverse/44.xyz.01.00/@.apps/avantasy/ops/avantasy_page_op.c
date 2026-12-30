/* avantasy_page_op - the dispatcher behind the Avantasy event pages (verbs.pdl, verbgen). It holds NO rule.
 *   avantasy_page_op <verb>      execs:  avantasy_op <app>/data/world.pdl <play>/ledger.txt <verb> [the line in <play>/<verb>.pick]
 * <app> is <house>/@.apps/avantasy (house = first folder at or above the working directory that holds xyzfs); <play> is $AVANTASY_PLAY, else <app>/state.
 * A page carries no argument: what to recruit, where to go and so on is a preference file <verb>.pick. Exit codes are the rule op's; 2 usage, 4 no house, 127 no rule op. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <sys/stat.h>

static int find_house(char *out, size_t cap) {
    char cwd[PATH_MAX], probe[PATH_MAX + 16]; struct stat st;
    if (!getcwd(cwd, sizeof cwd)) return 0;
    for (;;) {
        snprintf(probe, sizeof probe, "%s/xyzfs", cwd);
        if (stat(probe, &st) == 0 && S_ISDIR(st.st_mode)) { snprintf(out, cap, "%s", cwd); return 1; }
        char *slash = strrchr(cwd, '/');
        if (!slash || !strcmp(cwd, "/")) return 0;
        if (slash == cwd) cwd[1] = 0; else *slash = 0;
    }
}

int main(int argc, char **argv) {
    const char *v = argc == 2 ? argv[1] : "", *verb = NULL;
    if (!strcmp(v, "race")) verb = v;
    else if (!strcmp(v, "go")) verb = v;
    else if (!strcmp(v, "recruit")) verb = v;
    else if (!strcmp(v, "equip")) verb = v;
    else if (!strcmp(v, "form")) verb = v;
    else if (!strcmp(v, "provision")) verb = v;
    else if (!strcmp(v, "rest")) verb = v;
    else if (!strcmp(v, "clash")) verb = v;
    else if (!strcmp(v, "answer")) verb = v;
    else if (!strcmp(v, "orders")) verb = v;
    else if (!strcmp(v, "as")) verb = v;
    else if (!strcmp(v, "forbid")) verb = v;
    else if (!strcmp(v, "allow")) verb = v;
    else if (!strcmp(v, "budget")) verb = v;
    else if (!strcmp(v, "dismiss")) verb = v;
    else if (!strcmp(v, "appoint")) verb = v;
    else if (!strcmp(v, "enlist")) verb = v;
    else if (!strcmp(v, "free")) verb = v;
    else if (!strcmp(v, "take")) verb = v;
    else if (!strcmp(v, "buyfolk")) verb = v;
    else if (!strcmp(v, "hire")) verb = v;
    else if (!strcmp(v, "sell")) verb = v;
    else if (!strcmp(v, "buy")) verb = v;
    else if (!strcmp(v, "open")) verb = v;
    else if (!strcmp(v, "deed")) verb = v;
    else if (!strcmp(v, "offer")) verb = v;
    else if (!strcmp(v, "restart")) verb = v;
    else if (!strcmp(v, "judge")) verb = v;
    else if (!strcmp(v, "train")) verb = v;
    else if (!strcmp(v, "approach")) verb = v;
    else if (!strcmp(v, "convert")) verb = v;
    else if (!strcmp(v, "execute")) verb = v;
    else if (!strcmp(v, "release")) verb = v;
    else if (!strcmp(v, "ransom")) verb = v;
    else if (!strcmp(v, "rise")) verb = v;
    else if (!strcmp(v, "pay")) verb = v;
    else if (!strcmp(v, "decline")) verb = v;
    else if (!strcmp(v, "accept")) verb = v;
    else if (!strcmp(v, "barter")) verb = v;
    else if (!strcmp(v, "sell_title")) verb = v;
    else if (!strcmp(v, "lease_to")) verb = v;
    else if (!strcmp(v, "hire_out")) verb = v;
    else if (!strcmp(v, "press")) verb = v;
    else if (!strcmp(v, "forgive")) verb = v;
    else if (!strcmp(v, "collect")) verb = v;
    else if (!strcmp(v, "forsake")) verb = v;
    else if (!strcmp(v, "lease")) verb = v;
    else if (!strcmp(v, "claim")) verb = v;
    else if (!strcmp(v, "rent")) verb = v;
    if (!verb) { fprintf(stderr, "avantasy_page_op: unknown verb %s\n", v); return 2; }
    char house[PATH_MAX], app[PATH_MAX + 32], play[PATH_MAX + 64], op[PATH_MAX + 64], world[PATH_MAX + 64], ledger[PATH_MAX + 96], pick[PATH_MAX + 128], arg[128] = "";
    if (!find_house(house, sizeof house)) { fprintf(stderr, "avantasy_page_op: no house (xyzfs) above the working directory\n"); return 4; }
    snprintf(app, sizeof app, "%s/@.apps/avantasy", house);
    const char *p = getenv("AVANTASY_PLAY");
    if (p && *p) snprintf(play, sizeof play, "%s", p); else { snprintf(play, sizeof play, "%s/state", app); mkdir(play, 0755); }
    snprintf(op, sizeof op, "%s/ops/+x/avantasy_op.+x", app); snprintf(world, sizeof world, "%s/data/world.pdl", app);
    snprintf(ledger, sizeof ledger, "%s/ledger.txt", play); snprintf(pick, sizeof pick, "%s/%s.pick", play, verb);
    FILE *f = fopen(pick, "r"); if (f) { if (fgets(arg, sizeof arg, f)) arg[strcspn(arg, "\r\n")] = 0; fclose(f); }
    if (*arg) execl(op, op, world, ledger, verb, arg, (char *)NULL); else execl(op, op, world, ledger, verb, (char *)NULL);
    perror("avantasy_page_op: exec avantasy_op");
    return 127;
}
