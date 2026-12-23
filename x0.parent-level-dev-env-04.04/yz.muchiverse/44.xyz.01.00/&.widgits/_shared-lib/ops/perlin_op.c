/* perlin_op - probe the Perlin noise block (&.widgits/_shared-lib/perlin_noise.c) from the command line (2026-12-23): any agent or page tool can read a value, and the harness proves the block is real Perlin.
 *   perlin_op value <seed> <x> <y> [octaves gain]     one value in [-1, 1] (fBm when octaves is given, else single-octave Perlin)
 *   perlin_op range <seed> <n>                        min and max of the noise over n x n samples at a 0.37 step (the spread must reach about +-0.6 and never leave [-1, 1])
 *   perlin_op lattice <seed>                          the largest |value| at 400 integer lattice points: real Perlin is 0 at every lattice point
 *   perlin_op lipschitz <seed> <eps>                  the largest |f(x+eps) - f(x)| / eps over a sample (continuity: bounded, a hash scatter would be huge)
 * Build: gcc -std=c99 -Wall -Wextra -O2 -o +x/perlin_op.+x perlin_op.c -lm. Exit 0, 2 usage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../perlin_noise.c"
int main(int argc, char **argv) {
    if (argc < 3) { fputs("usage: perlin_op value|range|lattice|lipschitz <seed> ...\n", stderr); return 2; }
    unsigned seed = (unsigned)strtoul(argv[2], NULL, 10);
    if (!strcmp(argv[1], "value") && argc >= 5) {
        double x = atof(argv[3]), y = atof(argv[4]); double v = argc >= 7 ? pn_fbm2(seed, x, y, atoi(argv[5]), atof(argv[6])) : pn_perlin2(seed, x, y); printf("%.6f\n", v); return 0;
    }
    if (!strcmp(argv[1], "range") && argc >= 4) {
        int n = atoi(argv[3]); double lo = 9, hi = -9; for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { double v = pn_perlin2(seed, i * 0.37, j * 0.37); if (v < lo) lo = v; if (v > hi) hi = v; }
        printf("min=%.4f max=%.4f inside=%s spread=%s\n", lo, hi, lo >= -1.0 && hi <= 1.0 ? "yes" : "NO", lo < -0.5 && hi > 0.5 ? "yes" : "NO"); return 0;
    }
    if (!strcmp(argv[1], "lattice")) { double worst = 0; for (int j = -10; j < 10; j++) for (int i = -10; i < 10; i++) { double v = fabs(pn_perlin2(seed, i, j)); if (v > worst) worst = v; } printf("lattice_max=%.9f\n", worst); return 0; }
    if (!strcmp(argv[1], "lipschitz") && argc >= 4) {
        double eps = atof(argv[3]), worst = 0; for (int j = 0; j < 60; j++) for (int i = 0; i < 60; i++) { double x = i * 0.713, y = j * 0.629, d = fabs(pn_perlin2(seed, x + eps, y) - pn_perlin2(seed, x, y)) / eps; if (d > worst) worst = d; } printf("lipschitz=%.4f\n", worst); return 0;
    }
    fputs("usage: perlin_op value|range|lattice|lipschitz <seed> ...\n", stderr); return 2;
}
