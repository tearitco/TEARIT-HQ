/* race_rules_op - the CLI face of race_rules.c for the harness (2026-12-24). Usage: race_rules_op <rules.pdl> <route.pdl> run <mps> [skip]
 *   run: a scripted car follows the closed centre line (the S rows, straight pieces, 1 m steps) at <mps> metres a second, 50 ms a step, from the first line sample, for the whole countdown and every lap. Prints `lap<k>_ms=<n>` for each lap, `laps=<n>`, `state=<0|1|2>`, `finish_ms=<n>`.
 *   skip: the car leaves the line at s 300 and rejoins at s 520 (a shortcut past CP2 and CP3): it must NOT complete a lap.
 * Exit 0 ok | 2 usage | 3 no route | 9 a rule missing. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_rules_op.+x ops/race_rules_op.c -lm */
#include "race_rules.c"
int main(int argc, char **argv) {
    if (argc < 5 || strcmp(argv[3], "run")) { fputs("usage: race_rules_op <rules.pdl> <route.pdl> run <mps> [skip]\n", stderr); return 2; }
    RaceTrack t; int rc = rr_load(argv[1], argv[2], &t);
    if (rc) { fprintf(stderr, "race_rules_op: %s\n", rc == 3 ? "no route" : "a rule is missing or the route is incomplete"); return rc; }
    double mps = atof(argv[4]);
    int skip = argc > 5 && !strcmp(argv[5], "skip");
    static double px[8192], pz[8192]; int n = 0; { FILE *f = fopen(argv[2], "r"); char b[256]; int i; double x, z, y; while (f && fgets(b, sizeof b, f)) if (sscanf(b, "S | %d | %lf | %lf | %lf", &i, &x, &z, &y) == 4 && n < 8192) { px[n] = x; pz[n] = z; n++; } if (f) fclose(f); }
    double total = 0, seg[8192]; for (int i = 0; i < n; i++) { int j = (i + 1) % n; seg[i] = (!t.loop && i == n - 1) ? 0.0 : hypot(px[j] - px[i], pz[j] - pz[i]); total += seg[i]; }
    RaceRun r; rr_init(&r); double s = 0; long steps = 0; int ev, which;
    while (r.state != 2 && steps < 2000000) {
        double q = s; if (skip && s > 300 && s < 520) q = 520 + (s - 300) * 0; if (!t.loop && q > total) q = total; double w = t.loop ? fmod(q, total) : q; int i = 0; while (i < n - 1 && w > seg[i]) { w -= seg[i]; i++; } int j = (i + 1) % n; double u = seg[i] > 0 ? w / seg[i] : 0;
        double x = px[i] + (px[j] - px[i]) * u, z = pz[i] + (pz[j] - pz[i]) * u;
        ev = rr_step(&r, &t, x, z, 50, &which); (void)ev;
        if (r.state != 0) s += mps * 0.05;
        steps++;
        if (skip && s > 3 * total) break;
    }
    for (int k = 0; k < r.lap; k++) printf("lap%d_ms=%ld\n", k + 1, r.lap_ms[k]);
    printf("laps=%d\nstate=%d\nfinish_ms=%ld\nroute_len=%.0f\n", r.lap, r.state, r.finish_ms, total); return 0;
}
