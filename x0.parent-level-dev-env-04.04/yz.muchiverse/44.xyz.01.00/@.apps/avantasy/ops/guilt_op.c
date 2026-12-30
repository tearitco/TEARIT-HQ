/* guilt_op <guilt.pdl> <org tree file> <ledger> <now>
 * The king idle and a helper idle (and not guilted within the cooldown): append "now|king|helper|line" and print "helper|line".
 * Picks the helper guilted longest ago (never = first in the file). Prints nothing and exits 1 when nobody qualifies. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int idle(const char *tree, const char *id) {          /* a NODE row for id with busy=0; absent = not here = no */
    FILE *f = fopen(tree, "r"); char l[512], n[48]; int ok = 0; if (!f) return 0;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "NODE %47s", n) == 1 && !strcmp(n, id) && strstr(l, " busy=0")) ok = 1;
    fclose(f); return ok;
}
int main(int argc, char **argv) {
    if (argc != 5) return 2;
    static char id[32][48], name[32][48], line[16][240]; int nh = 0, nl = 0; char king[48] = "", l[512]; long cd = 21600, now = atol(argv[4]);
    FILE *f = fopen(argv[1], "r"); if (!f) return 2;
    while (fgets(l, sizeof l, f)) {
        if (sscanf(l, "KING | %47s", king) == 1) continue;
        if (nh < 32 && sscanf(l, "HELPER | %47s | %47[^\n]", id[nh], name[nh]) == 2) { nh++; continue; }
        if (nl < 16 && sscanf(l, "LINE | %239[^\n]", line[nl]) == 1) { nl++; continue; }
        sscanf(l, "RULE | cooldown | %ld", &cd);
    }
    fclose(f);
    if (!king[0] || !nl) return 2;
    if (!idle(argv[2], king)) return 1;
    long last[32] = {0}; int rows = 0;
    if ((f = fopen(argv[3], "r"))) { long e; char k[48], h[48]; while (fgets(l, sizeof l, f)) if (sscanf(l, "%ld|%47[^|]|%47[^|]", &e, k, h) == 3) { rows++; for (int i = 0; i < nh; i++) if (!strcmp(h, id[i])) last[i] = e; } fclose(f); }
    int best = -1; for (int i = 0; i < nh; i++) if (idle(argv[2], id[i]) && now - last[i] >= cd && (best < 0 || last[i] < last[best])) best = i;
    if (best < 0) return 1;
    char say[300], *p; const char *t = line[rows % nl];
    if ((p = strstr(t, "{name}"))) snprintf(say, sizeof say, "%.*s%s%s", (int)(p - t), t, name[best], p + 6); else snprintf(say, sizeof say, "%s", t);
    if (!(f = fopen(argv[3], "a"))) return 2;
    fprintf(f, "%ld|%s|%s|%s\n", now, king, id[best], say); if (fclose(f)) return 2;
    printf("%s|%s\n", id[best], say); return 0;
}
