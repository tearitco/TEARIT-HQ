/* bv_particles_test (2026-12-14): prints the live particles of a particles file at a time in EXACTLY the format of particle_op ("P | id | k | x | y | z | size | alpha", %.3f), using the engine's own bv_particles.inc, so a harness case can compare the engine's rule with the op's rule byte for byte.
 *   bv_particles_test <file.pdl> <t_ms>        exit 0, 2 usage, 3 no usable emitter
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o /tmp/bv_particles_test bv_particles_test.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <ctype.h>
#include "bv_particles.inc"
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: bv_particles_test <file.pdl> <t_ms>\n"); return 2; }
    char *e; double t = strtod(argv[2], &e); if (*e || t < 0) { fprintf(stderr, "bad t_ms\n"); return 2; }
    static BvPSet s; static BvPart p[8192]; if (!bvp_load(argv[1], &s)) { fprintf(stderr, "no usable emitter\n"); return 3; }
    int n = bvp_eval(&s, t, p, 8192);
    for (int i = 0; i < n; i++) printf("P | %s | %ld | %.3f | %.3f | %.3f | %.3f | %.3f\n", s.e[p[i].em].id, p[i].k, p[i].x, p[i].y, p[i].z, p[i].size, p[i].alpha);
    return 0; }
