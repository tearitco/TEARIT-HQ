/* race_ai_op - CLI face of race_ai.c for the harness (2026-12-24). Usage: race_ai_op <rules.pdl> <route.pdl> <verb> ...
 *   target <pace> <index> <curv_mrad> <d>   -> `target_x100=<n>`  the clamped target speed (curvature in milliradians)
 *   ease <v_x100> <target_x100> <ms>        -> `v_x100=<n>`        the speed after easing for that long
 *   at <d>                                  -> `x=.. z=.. yaw_deg=..` the centre line at distance d (a closed loop)
 *   curv <d>                                -> `curv_mrad=<n>`     the heading change over the look-ahead
 *   run <pace> <index> <seconds>            -> `d=<n> v_x100=<n>`  one rival driven from rest for that long (20 ms steps)
 * Exit 0 ok | 2 usage | 3 no route | 9 a rule missing. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_ai_op.+x ops/race_ai_op.c -lm */
#include "race_ai.c"
int main(int argc, char **argv) {
    if (argc < 4) { fputs("usage: race_ai_op <rules.pdl> <route.pdl> <verb> ...\n", stderr); return 2; }
    AiPar p; if (ai_par_load(argv[1], &p)) { fputs("race_ai_op: a rule is missing\n", stderr); return 9; }
    AiRoute r; int rc = ai_route_load(argv[2], &r); if (rc) { fputs("race_ai_op: no route\n", stderr); return rc; }
    const char *v = argv[3];
    if (!strcmp(v, "target") && argc >= 8) { printf("target_x100=%lld\n", (long long)llround(ai_target(&p, atof(argv[4]), atoi(argv[5]), atof(argv[6]) / 1000.0, atof(argv[7])) * 100.0)); return 0; }
    if (!strcmp(v, "ease") && argc >= 7) { double s = atof(argv[6]) / 1000.0, x = atof(argv[4]) / 100.0; for (int i = 0; i < 200000 && s > 1e-9; i++) { double dt = s < 0.001 ? s : 0.001; x = ai_ease(&p, x, atof(argv[5]) / 100.0, dt); s -= dt; } printf("v_x100=%lld\n", (long long)llround(x * 100.0)); return 0; }
    if (!strcmp(v, "at") && argc >= 5) { double x, z, y; ai_at(&r, atof(argv[4]), &x, &z, &y); printf("x=%.1f z=%.1f yaw_deg=%.1f\n", x, z, y * 180.0 / M_PI); return 0; }
    if (!strcmp(v, "curv") && argc >= 5) { printf("curv_mrad=%lld\n", (long long)llround(ai_curv(&r, atof(argv[4]), p.look) * 1000.0)); return 0; }
    if (!strcmp(v, "run") && argc >= 7) { AiRival a = { 0, 0, 0 }; long steps = (long)(atof(argv[6]) * 50.0); for (long i = 0; i < steps; i++) ai_step(&a, &r, &p, atof(argv[4]), atoi(argv[5]), 0, 0.02); printf("d=%lld v_x100=%lld\n", (long long)llround(a.d), (long long)llround(a.v * 100.0)); return 0; }
    fputs("race_ai_op: unknown verb\n", stderr); return 2;
}
