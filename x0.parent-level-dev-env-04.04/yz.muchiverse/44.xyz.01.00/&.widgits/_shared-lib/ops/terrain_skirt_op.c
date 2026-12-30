/* terrain_skirt_op - CLI of terrain_skirt.c (2026-12-24). Usage: terrain_skirt_op <map.txt> <W> <H> <out geom3d.txt> <letters> [rgb #4a7a30] [steps 4] [max_shapes 6000] [append|-] [route.pdl radius_m]  (route.pdl S rows `S | i | x | z | heading` limit the strips to a band of radius_m round the road)
 * Reads the glyph map, writes slope-skirt BOX rows (header comment + rows; `append` adds to an existing geom3d.txt). stdout: `shapes=<n> capped=<0|1>`. Exit 0 | 2 usage | 4 unreadable map | 6 write failed. Any voxel level with lettered height columns can use it.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/terrain_skirt_op.+x ops/terrain_skirt_op.c */
#include "../terrain_skirt.c"
int main(int argc, char **argv) {
    if (argc < 6) { fputs("usage: terrain_skirt_op <map.txt> <W> <H> <out> <letters> [rgb] [steps] [max_shapes] [append]\n", stderr); return 2; }
    int W = atoi(argv[2]), H = atoi(argv[3]); if (W < 1 || H < 1 || W > 4096 || H > 4096) { return 2; }
    char *map = (char *)calloc((size_t)W * H, 1); FILE *m = fopen(argv[1], "r"); if (!map || !m) { return 4; }
    char ln[8300]; int r = 0; while (r < H && fgets(ln, sizeof ln, m)) { for (int x = 0; x < W && ln[x] && ln[x] != 10; x++) { map[(size_t)r * W + x] = ln[x]; } r++; } fclose(m);
    const char *rgb = argc > 6 ? argv[6] : "#4a7a30"; int steps = argc > 7 ? atoi(argv[7]) : 4, mx = argc > 8 ? atoi(argv[8]) : 6000, app = argc > 9 && !strcmp(argv[9], "append");
    unsigned char *mask = NULL; if (argc > 11) { double R = atof(argv[11]); mask = (unsigned char *)calloc((size_t)W * H, 1); FILE *rf = fopen(argv[10], "r"); if (!mask || !rf || R < 1) { return 4; } int Ri = (int)R;
        while (fgets(ln, sizeof ln, rf)) { int ix; double px, pz; if (sscanf(ln, "S | %d | %lf | %lf", &ix, &px, &pz) != 3) { continue; }
            for (int dj = -Ri; dj <= Ri; dj++) for (int di = -Ri; di <= Ri; di++) { int ci = (int)px + di, cj = (int)pz + dj; if (ci >= 0 && cj >= 0 && ci < W && cj < H && (double)di * di + (double)dj * dj <= R * R) { mask[(size_t)cj * W + ci] = 1; } } } fclose(rf); }
    FILE *o = fopen(argv[4], app ? "a" : "w"); if (!o) { return 6; } int capped = 0;
    fprintf(o, "# terrain_skirt_op: slope skirts, %d steps per level\n", steps); int n = ts_run(map, W, H, argv[5], steps, rgb, mx, o, &capped, mask);
    if (fclose(o)) { return 6; } printf("shapes=%d capped=%d\n", n, capped); free(map); return 0;
}
