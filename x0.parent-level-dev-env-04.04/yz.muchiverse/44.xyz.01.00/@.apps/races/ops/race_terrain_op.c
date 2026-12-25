/* race_terrain_op - CLI face of race_terrain.c for the harness (2026-12-24). Usage: race_terrain_op <map.txt> <W> <H> <x> <z> <yaw_deg> [d = 0.5]  prints `h=<levels> grade=<rise/run along the heading>`. Exit 0 | 2 usage | 4 unreadable map. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/race_terrain_op.+x ops/race_terrain_op.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include "race_terrain.c"
int main(int argc, char **argv) {
    if (argc < 7) { fputs("usage: race_terrain_op <map.txt> <W> <H> <x> <z> <yaw_deg> [d]\n", stderr); return 2; }
    int W = atoi(argv[2]), H = atoi(argv[3]); if (W < 2 || H < 2 || W > 4096 || H > 4096) { return 2; }
    char *map = (char *)calloc((size_t)W * H, 1); FILE *f = fopen(argv[1], "r"); if (!map || !f) { return 4; }
    char ln[8300]; int r = 0; while (r < H && fgets(ln, sizeof ln, f)) { for (int x = 0; x < W && ln[x] && ln[x] != 0x0a; x++) { map[(size_t)r * W + x] = ln[x]; } r++; } fclose(f);
    double x = atof(argv[4]), z = atof(argv[5]), yaw = atof(argv[6]) * M_PI / 180.0, d = argc > 7 ? atof(argv[7]) : 0.5;
    printf("h=%.3f grade=%.3f\n", rt_h(map, W, H, x, z), rt_grade(map, W, H, x, z, yaw, d)); free(map); return 0;
}
