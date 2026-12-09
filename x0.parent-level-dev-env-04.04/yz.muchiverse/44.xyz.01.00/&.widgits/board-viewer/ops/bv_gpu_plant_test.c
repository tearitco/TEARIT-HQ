/* bv_gpu_plant_test - crossed-sprite plants (grass tufts and flowers) on a flat grass floor, checked headless.
 * Build: gcc -O2 -I. -o plant bv_gpu_plant_test.c bv_gpu_raymarch.c -lm -lEGL -lGLESv2
 * Scene: a 16x16 grass floor (level 0 solid, air above) seen at a slant from just off its near edge.
 * Renders density 0, density 0.5 seed 1 twice, and density 0.5 seed 2; writes /tmp/plant_d0.ppm,
 * /tmp/plant_s1.ppm and /tmp/plant_s2.ppm. Exit 0 = every check held, 1 = a check failed, 2 = no GL.
 * The density-0 check re-renders with the original shader (bv_raymarch_orig.frag, selected through
 * BV_SHADER_FILE after a context restart) and demands a byte-identical frame. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "bv_gpu_raymarch.h"
#define W 320
#define H 240
static void scene(BvGpuScene *s, float plants, int seed) {
    memset(s, 0, sizeof *s); s->w = W; s->h = H; s->focal = (H / 2.0f) / 0.8391f; s->board_w = 16; s->board_h = 16; s->z_count = 4;
    static unsigned char grid[16 * 16 * 4]; memset(grid, 0, sizeof grid);
    for (int i = 0; i < 16 * 16; i++) grid[i] = 1;   /* GPU grid byte = legend index (shader low 5 bits); 0 = air */
    s->grid = grid; s->legend_n = 1; s->legend_glyph[0] = 1; s->legend_rgb[0][0] = 0.32f; s->legend_rgb[0][1] = 0.60f; s->legend_rgb[0][2] = 0.25f;
    s->light_level = 1.0f; s->sky[0] = 0.50f; s->sky[1] = 0.70f; s->sky[2] = 0.90f; s->eye[0] = 8; s->eye[1] = 6; s->eye[2] = -5;
    float fl = 1.0f / 1.118f; s->fwd[0] = 0; s->fwd[1] = -0.5f * fl; s->fwd[2] = 1.0f * fl; s->right[0] = 1;
    s->up[0] = s->right[1] * s->fwd[2] - s->right[2] * s->fwd[1]; s->up[1] = s->right[2] * s->fwd[0] - s->right[0] * s->fwd[2]; s->up[2] = s->right[0] * s->fwd[1] - s->right[1] * s->fwd[0];
    s->plants = plants; s->plant_seed = seed;
}
static int bad = 0;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad = 1; }
static int diff_px(const unsigned char *a, const unsigned char *b) {
    int n = 0; for (int i = 0; i < W * H; i++) if (memcmp(a + i * 4, b + i * 4, 3)) n++; return n;
}
static int write_ppm(const char *path, const unsigned char *img) {
    FILE *f = fopen(path, "wb"); if (!f) return 1;
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; i++) fwrite(img + i * 4, 1, 3, f);
    fclose(f); return 0;
}
static int find_orig_shader(char *path, size_t cap) {
    char exe[4096]; ssize_t k = readlink("/proc/self/exe", exe, sizeof exe - 1);
    char dir[4096]; dir[0] = 0;
    if (k > 0) { exe[k] = 0; char *sl = strrchr(exe, '/'); if (sl) { *sl = 0; snprintf(dir, sizeof dir, "%s", exe); } }
    if (dir[0]) { snprintf(path, cap, "%s/bv_raymarch_orig.frag", dir); if (!access(path, F_OK)) return 1; }
    snprintf(path, cap, "bv_raymarch_orig.frag"); if (!access(path, F_OK)) return 1;
    if (dir[0]) { snprintf(path, cap, "%s/../bv_raymarch_orig.frag", dir); if (!access(path, F_OK)) return 1; }
    return 0;
}
int main(void) {
    size_t bytes = (size_t)W * H * 4;
    unsigned char *d0 = malloc(bytes), *s1 = malloc(bytes), *s1b = malloc(bytes), *s2 = malloc(bytes), *tmp = malloc(bytes);
    if (!d0 || !s1 || !s1b || !s2 || !tmp) { fprintf(stderr, "out of memory\n"); return 2; }
    BvGpuScene *s = malloc(sizeof *s); if (!s) return 2;
    bv_gpu_set_persistent(1);
    scene(s, 0.0f, 0); if (bv_gpu_raymarch(s, d0)) { fprintf(stderr, "no GL\n"); return 2; }
    scene(s, 0.5f, 1); if (bv_gpu_raymarch(s, s1)) { fprintf(stderr, "no GL\n"); return 2; }
    scene(s, 0.5f, 1); if (bv_gpu_raymarch(s, s1b)) { fprintf(stderr, "no GL\n"); return 2; }
    scene(s, 0.5f, 2); if (bv_gpu_raymarch(s, s2)) { fprintf(stderr, "no GL\n"); return 2; }
    if (write_ppm("/tmp/plant_d0.ppm", d0) || write_ppm("/tmp/plant_s1.ppm", s1) || write_ppm("/tmp/plant_s2.ppm", s2)) { fprintf(stderr, "cannot write ppm files\n"); return 1; }
    printf("wrote /tmp/plant_d0.ppm, /tmp/plant_s1.ppm, /tmp/plant_s2.ppm\n");
    int d01 = diff_px(s1, d0), d12 = diff_px(s1, s2);
    printf("density 0.5 seed 1 differs from density 0 in %d px (%.2f%%)\n", d01, 100.0 * d01 / (W * H));
    printf("seed 1 differs from seed 2 in %d px\n", d12);
    check(d01 > W * H / 100, "at density 0.5 more than 1 percent of pixels differ from density 0 (the plants show)");
    check(!memcmp(s1, s1b, bytes), "seed 1 rendered twice is identical");
    check(d12 > 0, "seed 1 differs from seed 2");
    char orig[4096];
    if (find_orig_shader(orig, sizeof orig)) {
        bv_gpu_set_persistent(0);
        setenv("BV_SHADER_FILE", orig, 1);
        bv_gpu_set_persistent(1);
        scene(s, 0.0f, 0);
        int rc = bv_gpu_raymarch(s, tmp);
        bv_gpu_set_persistent(0);
        unsetenv("BV_SHADER_FILE");
        check(!rc && !memcmp(tmp, d0, bytes), "density 0 is byte-identical to a render of the original shader");
    } else {
        check(0, "the original shader copy (bv_raymarch_orig.frag next to the binary) was found: without it the density-0 identity check cannot run");
    }
    free(d0); free(s1); free(s1b); free(s2); free(tmp); free(s);
    return bad;
}
