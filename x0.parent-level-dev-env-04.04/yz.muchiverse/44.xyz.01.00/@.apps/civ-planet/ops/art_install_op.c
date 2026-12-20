/* art_install_op (2026-12-20): install a free worker's SPRITES.txt into the sprite folder, validated, as the blue and the red civ.
 * Usage: art_install_op <SPRITES.txt> <brixels_dir> [force]
 * The sheet holds sections `=== civ_<name>` (or `=== <name>`) then 20..29 rows of exactly 32 characters from the engine palette (. empty), at least 18 percent opaque, and the civ-colour letter J at least once (the SAME rules as the worker judge). Every valid section is written as <dir>/civ1_<name>-front.txt (J kept) and <dir>/civ2_<name>-front.txt (J -> R). One bad section = rc3 and NOTHING is written (all or none). An existing picture is skipped unless the third argument is `force`.
 * Prints `INSTALLED <n> SKIPPED <m>`. rc2 bad usage / unreadable sheet / a name with characters outside a-z 0-9 _. Names are snake_case: that is also what keeps a path from escaping the folder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAXS 64
typedef struct { char name[64]; char rows[29][40]; int n; } Sec;
static Sec S[MAXS];

static int name_ok(const char *s) { size_t i, n = strlen(s); if (!n || n > 48) return 0; for (i = 0; i < n; i++) if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '_')) return 0; return 1; }
static int sec_ok(const Sec *s, char *why, size_t cap) {
    int i, j, opq = 0, hasj = 0;
    if (s->n < 20 || s->n > 29) { snprintf(why, cap, "%s rows=%d", s->name, s->n); return 0; }
    for (i = 0; i < s->n; i++) {
        if (strlen(s->rows[i]) != 32) { snprintf(why, cap, "%s row %d length", s->name, i + 1); return 0; }
        for (j = 0; j < 32; j++) { char c = s->rows[i][j]; if (!strchr(".HKDhLSAsWeBNGgRYZTCPpOoJ", c)) { snprintf(why, cap, "%s row %d bad char", s->name, i + 1); return 0; } if (c != '.') opq++; if (c == 'J') hasj = 1; }
    }
    if (opq * 100 < s->n * 32 * 18) { snprintf(why, cap, "%s too empty", s->name); return 0; }
    if (!hasj) { snprintf(why, cap, "%s no J", s->name); return 0; }
    return 1;
}
int main(int argc, char **argv) {
    FILE *f; char ln[256]; int ns = 0, i, j, force = argc == 4 && !strcmp(argv[3], "force"), done = 0, skipped = 0; char why[160];
    if ((argc != 3 && argc != 4) || (argc == 4 && !force)) return 2;
    if (!(f = fopen(argv[1], "r"))) return 2;
    while (fgets(ln, sizeof ln, f)) {
        ln[strcspn(ln, "\r\n")] = 0;
        if (!strncmp(ln, "=== ", 4)) {
            const char *nm = ln + 4; if (!strncmp(nm, "civ_", 4)) nm += 4;
            if (ns >= MAXS || !name_ok(nm)) { fclose(f); return 2; }
            memset(&S[ns], 0, sizeof S[ns]); snprintf(S[ns].name, sizeof S[ns].name, "%.63s", nm); ns++;
        } else if (ln[0] == '#' || !ln[0]) continue;
        else if (ns) { Sec *s = &S[ns - 1]; if (s->n >= 29 || strlen(ln) > 39) { fclose(f); return 3; } snprintf(s->rows[s->n++], 40, "%.39s", ln); }
    }
    fclose(f);
    if (!ns) return 2;
    for (i = 0; i < ns; i++) if (!sec_ok(&S[i], why, sizeof why)) { fprintf(stderr, "invalid: %s\n", why); return 3; }
    for (i = 0; i < ns; i++) for (j = 1; j <= 2; j++) {
        char p[4400]; FILE *o; int r;
        { size_t dl = strlen(argv[2]); if (dl > 3800) return 2; memcpy(p, argv[2], dl); snprintf(p + dl, sizeof p - dl, "/civ%d_%.63s-front.txt", j, S[i].name); }
        if (!force && access(p, F_OK) == 0) { skipped++; continue; }
        if (!(o = fopen(p, "w"))) return 2;
        fprintf(o, "# civ %s, %s civ (free-worker drawn, art_install_op)\n", S[i].name, j == 1 ? "blue" : "red (J recoloured to R)");
        for (r = 0; r < S[i].n; r++) { char row[40]; int k; snprintf(row, sizeof row, "%s", S[i].rows[r]); if (j == 2) for (k = 0; row[k]; k++) if (row[k] == 'J') row[k] = 'R'; fprintf(o, "%s\n", row); }
        if (fclose(o) != 0) return 2;
        done++;
    }
    printf("INSTALLED %d SKIPPED %d\n", done, skipped);
    return 0;
}
