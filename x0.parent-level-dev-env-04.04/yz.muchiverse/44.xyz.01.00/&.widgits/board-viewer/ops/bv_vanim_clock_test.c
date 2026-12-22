/* bv_vanim_clock_test - harness helper for the cue stamp in bv_vanim.h (D259). Compiled alone: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o t bv_vanim_clock_test.c
 *   bv_vanim_clock_test <rig folder> <rig:name>      reads lines `cue_state stamp_ms now_ms phase_ms` from stdin, prints `state=<n> t=<ms>` per line
 * cue_state is the BV_VA_ number (0 idle 1 walk 2 attack 3 hurt 4 dead). Stateless: every line stands alone. */
#include "bv_vanim.h"
int main(int argc, char **argv) {
    const BvVanimEnt *e; char line[128];
    (void)bv_vanim_fill;   /* the header holds the drawing function too; this helper tests only the stamp */
    if (argc < 3) return 2;
    e = bv_vanim_get(argv[1], argv[2]);
    if (!e) { printf("none\n"); return 3; }
    while (fgets(line, sizeof line, stdin)) {
        int cs = 0; long long stamp = 0, now = 0, ph = 0, t = 0;
        if (sscanf(line, "%d %lld %lld %lld", &cs, &stamp, &now, &ph) != 4) continue;
        int st = bv_va_choose(e, cs, stamp, now, ph, &t);
        printf("state=%d t=%lld\n", st, t);
    }
    return 0;
}
