/* guilt_act guilt   (the event page's action): run guilt_op on the live chart; the line is left in <data>/avantasy/say and the helper in <data>/avantasy/helper.
 * Run from the house folder. <data> = $AVANTASY_DATA or ~/.local/share/house-listener. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    const char *v = argv[1];
    if (strcmp(v, "guilt")) return 2;
    char d[600], cmd[4200], out[400] = ""; const char *e = getenv("AVANTASY_DATA"), *h = getenv("HOME");
    if (e) snprintf(d, sizeof d, "%s", e); else snprintf(d, sizeof d, "%s/.local/share/house-listener", h ? h : ".");
    if (strchr(d, '\'')) return 2;
    /* an event page runs from its own folder: go to the house, four levels above this program (<house>/@.apps/king-guilt/ops/+x/) */
    { char self[2048]; snprintf(self, sizeof self, "%s", argv[0]); char *cut = strstr(self, "/@.apps/king-guilt/ops/"); if (cut) { *cut = 0; if (chdir(self)) return 2; } }
    snprintf(cmd, sizeof cmd, "mkdir -p '%s/avantasy' && ./@.apps/org-chart/ops/+x/org_op.+x --house . tree > '%s/avantasy/tree.txt' && ./@.apps/king-guilt/ops/+x/guilt_op.+x @.apps/avantasy/guilt.pdl '%s/avantasy/tree.txt' '%s/avantasy/guilt.ledger' %ld", d, d, d, d, (long)time(NULL));
    FILE *p = popen(cmd, "r"); if (!p) return 2; if (!fgets(out, sizeof out, p)) out[0] = 0; pclose(p);
    char *bar = strchr(out, '|'); if (!bar) return 0;                  /* nobody to guilt: that is not an error */
    *bar++ = 0; out[strlen(out)] = 0;
    char path[1100]; FILE *f; snprintf(path, sizeof path, "%s/avantasy/say", d); if ((f = fopen(path, "w"))) { fputs(bar, f); fclose(f); }
    snprintf(path, sizeof path, "%s/avantasy/helper", d); if ((f = fopen(path, "w"))) { fprintf(f, "%s\n", out); fclose(f); }
    printf("%s|%s", out, bar); return 0;
}
