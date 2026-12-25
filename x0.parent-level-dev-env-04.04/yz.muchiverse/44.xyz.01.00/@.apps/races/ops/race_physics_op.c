/* race_physics_op - the CLI face of race_physics.c, for the harness (2026-12-24). Usage: race_physics_op <rules.pdl> <cars.pdl> <car id> zero100 | top | turn <speed_mps>
 *   zero100 -> `zero100_cs=<n>`  full throttle on the road from rest to 100 km/h, centiseconds (dt 1 ms)
 *   top     -> `top_kmh=<n>`     full throttle for 120 s, the speed reached in km/h
 *   turn    -> `yaw_deg_s=<n>`   the settled yaw rate with the wheel held fully left at that constant speed (the car is held at the speed by resetting v each step)
 * Exit 0 ok | 2 usage | 3 unknown car | 9 a rule is missing. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_physics_op.+x ops/race_physics_op.c -lm */
#include "race_physics.c"
int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: race_physics_op <rules.pdl> <cars.pdl> <car> zero100|top|turn <mps>|slope <grade> <s>|zero100g <grade>|topg <grade>\n"); return 2; }
    RacePar p; int rc = race_par_load(argv[1], argv[2], argv[3], &p); if (rc) { fprintf(stderr, "race_physics_op: %s\n", rc == 3 ? "unknown car" : "a rule is missing"); return rc; }
    RaceCar c; memset(&c, 0, sizeof c); c.boost = p.tank; RaceIn in = { 1, 0, 0, 0, 0 };
    if (!strcmp(argv[4], "slope") && argc >= 7) { double gr = atof(argv[5]), sec = atof(argv[6]); long n = (long)(sec * 1000.0 + 0.5); c.v = 0; in.thr = 0; for (long i = 0; i < n; i++) race_step_g(&c, &in, &p, 1, 0.001, gr); printf("v_mps=%.3f\n", c.v); return 0; }   /* a parked car, no pedal, on a grade: held (v 0) or rolling */
    if (!strcmp(argv[4], "zero100g") && argc >= 6) { double gr = atof(argv[5]); long ms = 0; while (c.v < 100 / 3.6 && ms < 120000) { race_step_g(&c, &in, &p, 1, 0.001, gr); ms++; } printf("zero100_cs=%ld\n", (ms + 5) / 10); return 0; }   /* full throttle from rest up a grade (negative = downhill) */
    if (!strcmp(argv[4], "topg") && argc >= 6) { double gr = atof(argv[5]); for (int i = 0; i < 120000; i++) race_step_g(&c, &in, &p, 1, 0.001, gr); printf("top_kmh=%lld\n", (long long)llround(c.v * 3.6)); return 0; }
    if (!strcmp(argv[4], "zero100")) { long ms = 0; while (c.v < 100 / 3.6 && ms < 60000) { race_step(&c, &in, &p, 1, 0.001); ms++; } printf("zero100_cs=%ld\n", (ms + 5) / 10); return 0; }
    if (!strcmp(argv[4], "top")) { for (int i = 0; i < 120000; i++) race_step(&c, &in, &p, 1, 0.001); printf("top_kmh=%lld\n", (long long)llround(c.v * 3.6)); return 0; }
    if (!strcmp(argv[4], "turn") && argc >= 6) { double s = atof(argv[5]); in.thr = 0; in.steer = 1; c.v = s; for (int i = 0; i < 3000; i++) { c.v = s; race_step(&c, &in, &p, 1, 0.001); } printf("yaw_deg_s=%lld\n", (long long)llround(c.rate * 180.0 / M_PI)); return 0; }
    fprintf(stderr, "race_physics_op: unknown verb\n"); return 2;
}
