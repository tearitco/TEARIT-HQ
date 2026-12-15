/* machine_op.c - the physics and the picture row of the five other simple machines (D229, 2026-12-08), one pure op, libm-free integers.
 *   machine_op <rules.pdl> solve <kind> <p1> <p2> <effort_force_mN>
 *   machine_op <rules.pdl> row   <kind> <cell_x> <cell_y> <p1> <p2> [state]       -> the events row the engine draws (machine:<kind>:<a>:<b>:<c>)
 * kinds and parameters (lengths in mm):  lever <effort arm> <load arm> (row only: the physics of the lever is lever_op) | incline <length> <rise> | wedge <length> <thickness> | wheel <wheel radius> <axle radius> | pulley <supporting strands> - | screw <thread radius> <pitch>
 * Ideal mechanical advantage (a real process, named): incline length/rise; wedge length/thickness (two inclined planes back to back); wheel R/r (torque balance); pulley = number of supporting strands
 * (each strand carries an equal share); screw 2*pi*r/pitch (an inclined plane wrapped round a shaft). Static force is ideal; efficiency (RULE machine_eff_<kind>_pct, GAME CONVENTION) applies to WORK, as lever_op does.
 * solve prints: ma_x1000= load_force_mN= effort_dist_ratio_x1000= work_ratio_pct=      (the effort moves MA times as far as the load)
 * Exit 0 ok, 2 usage, 3 bad parameter, 9 a rule is missing. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/machine_op.+x ops/machine_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static long long rule(const char *file, const char *name, int *ok) {
    FILE *f = fopen(file, "r"); char b[256]; *ok = 0; if (!f) return 0;
    while (fgets(b, sizeof b, f)) { char n[96]; long long v; if (sscanf(b, "RULE | %95[^ ] | %lld", n, &v) == 2 && !strcmp(n, name)) { *ok = 1; fclose(f); return v; } }
    fclose(f); return 0;
}
static long long cells(long long mm, long long cell) { long long c = (mm + cell / 2) / cell; return c < 1 ? 1 : c > 12 ? 12 : c; }

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: machine_op <rules.pdl> solve|row <kind> ...\n"); return 2; }
    const char *rules = argv[1], *verb = argv[2], *kind = argv[3]; int ok; char rn[96];
    long long eff = 0; snprintf(rn, sizeof rn, "machine_eff_%s_pct", kind); if (strcmp(verb, "row")) { eff = rule(rules, rn, &ok); if (!ok) { fprintf(stderr, "missing RULE %s\n", rn); return 9; } }
    long long cell = rule(rules, "machine_cell_mm", &ok); if (!ok || cell < 1) { fprintf(stderr, "missing RULE machine_cell_mm\n"); return 9; }
    if (!strcmp(verb, "solve") && argc >= 7) {
        long long p1 = atoll(argv[4]), p2 = atoll(argv[5]), ef = atoll(argv[6]), ma;
        if (!strcmp(kind, "pulley")) { if (p1 < 1 || p1 > 12) return 3; ma = p1 * 1000; }
        else if (!strcmp(kind, "screw")) { if (p1 < 1 || p2 < 1) return 3; ma = 6283LL * p1 / p2; }
        else if (!strcmp(kind, "incline") || !strcmp(kind, "wedge") || !strcmp(kind, "wheel")) { if (p1 < 1 || p2 < 1) return 3; ma = p1 * 1000 / p2; }
        else return 3;
        printf("ma_x1000=%lld load_force_mN=%lld effort_dist_ratio_x1000=%lld work_ratio_pct=%lld\n", ma, ef * ma / 1000, ma, eff);
        return 0;
    }
    if (!strcmp(verb, "row") && argc >= 8) {
        long long x = atoll(argv[4]), y = atoll(argv[5]), p1 = atoll(argv[6]), p2 = atoll(argv[7]), st = argc > 8 ? atoll(argv[8]) : 0, a, b, c = 0;
        if (!strcmp(kind, "lever")) { a = cells(p1, cell); b = cells(p2, cell); }   /* effort arm cells (+x side, the plate) and load arm cells; state 1 = the effort end is down */
        else if (!strcmp(kind, "pulley")) { a = p1 < 1 ? 1 : p1 > 12 ? 12 : p1; b = 2; }
        else if (!strcmp(kind, "screw")) { a = 3; b = cells(p2 * 4, cell); }   /* turns shown, and the picture's pitch in cells (pitch x4 so a small pitch is still visible) */
        else if (!strcmp(kind, "wheel")) { a = cells(p1, cell); b = cells(p2, cell); }
        else if (!strcmp(kind, "incline") || !strcmp(kind, "wedge")) { a = cells(p1, cell); b = cells(p2, cell); }
        else return 3;
        c = st;
        printf("%lld %lld 200 180 120 machine:%s:%lld:%lld:%lld 0 0 0\n", x, y, kind, a, b, c);
        return 0;
    }
    fprintf(stderr, "usage: machine_op <rules.pdl> solve <kind> <p1> <p2> <effort_mN> | row <kind> <x> <y> <p1> <p2> [state]\n"); return 2;
}
