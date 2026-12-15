/* bv_gpu_part_test (2026-12-14): the PARTICLE pass of the GPU raymarcher (BvGpuScene.part_*, bv_raymarch.frag) on an empty board with a grey floor, headless.
 *   gcc -std=gnu11 -Wall -Wextra -Werror -O2 -I. -o bv_gpu_part_test bv_gpu_part_test.c bv_gpu_raymarch.c -lm -lEGL -lGLESv2   (run from this folder: the shader file is found at ./bv_raymarch.frag)
 * HAND VALUES: the centre pixel's ray passes through the particle centre, so the blend is exactly out = mix(base, colour, alpha) there (the soft edge factor is 1 at the centre).
 * Checks: (1) a red particle alpha 1 turns the centre pixel red (within 3 levels of 255,0,0); (2) alpha 0.5 gives the half mix of the BASELINE pixel and red (+-3); (3) alpha 0 changes nothing;
 * (4) a particle BEHIND the surface the ray hit (a cylinder) changes nothing, and the same particle in front shows; (5) a pixel at the far corner is byte-identical with and without the particle (only its own pixels change);
 * (6) the edge is soft: a pixel near the rim is less red than the centre; (7) part_n 0 equals the baseline exactly. Exit 0 = all pass, 1 = a check failed, 2 = no GL.
*   bv_gpu_part_test bench    ms per frame for 0, 32 and 128 particles (cost of the pass on this machine)
 *   bv_gpu_part_test mutant   the particle is moved 10 cells sideways: check (1) must now FAIL (exit 1), proving the checks can fail. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "bv_gpu_raymarch.h"
#define W 320
#define H 240
static unsigned char base[W * H * 4], img[W * H * 4];
static void scene(BvGpuScene *s) {
    memset(s, 0, sizeof *s); s->w = W; s->h = H; s->focal = (H / 2.0f) / 0.8391f; s->board_w = 16; s->board_h = 16; s->z_count = 8;
    static unsigned char grid[16 * 16 * 8]; memset(grid, 0, sizeof grid); for (int i = 0; i < 256; i++) grid[i] = (unsigned char)0x73; s->grid = grid;
    s->legend_n = 1; s->legend_glyph[0] = 0x73; s->legend_rgb[0][0] = s->legend_rgb[0][1] = s->legend_rgb[0][2] = 0.6f;
    s->light_level = 1.0f; s->sky[0] = 0.1f; s->sky[1] = 0.1f; s->sky[2] = 0.2f;
    s->eye[0] = 8; s->eye[1] = 10; s->eye[2] = -4; s->fwd[0] = 0; s->fwd[1] = -0.6f; s->fwd[2] = 0.8f; s->right[0] = 1; s->up[0] = 0; s->up[1] = -0.8f; s->up[2] = -0.6f;
}
static void one(BvGpuScene *s, float x, float y, float z, float rad, float a) { s->part_n = 1; s->part_p[0][0] = x; s->part_p[0][1] = y; s->part_p[0][2] = z; s->part_p[0][3] = rad; s->part_c[0][0] = 1; s->part_c[0][1] = 0; s->part_c[0][2] = 0; s->part_c[0][3] = a; }
static const unsigned char *px(const unsigned char *b, int x, int y) { return b + ((size_t)y * W + x) * 4; }
static int fails = 0;
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
int main(int argc, char **argv) {
    int mutant = argc > 1 && !strcmp(argv[1], "mutant");
    BvGpuScene *S = malloc(sizeof *S); scene(S); bv_gpu_set_persistent(1);
    if (bv_gpu_raymarch(S, base)) { fprintf(stderr, "no GL\n"); return 2; }
    if (argc > 1 && !strcmp(argv[1], "bench")) {   /* COST of the particle pass on this machine: ms per frame at 320x240 (readback included) for 0, 32 and 128 particles on the centre ray; the engine picture is 1430x764 = 14.2x the pixels, and the pass costs per pixel times particles, so multiply */
        static const int NP[9] = { 0, 32, 128, 0, 32, 128, 0, 32, 128 }; for (int c = 0; c < 9; c++) { scene(S); S->part_n = NP[c]; for (int i = 0; i < NP[c]; i++) { S->part_p[i][0] = 8.0f + 0.05f * i; S->part_p[i][1] = 5.2f; S->part_p[i][2] = 2.4f; S->part_p[i][3] = 1.5f; S->part_c[i][0] = 1; S->part_c[i][3] = 0.2f; }
            bv_gpu_raymarch(S, img); struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); for (int f = 0; f < 100; f++) bv_gpu_raymarch(S, img); clock_gettime(CLOCK_MONOTONIC, &b);
            printf("bench %3d particles: %.2f ms per frame at %dx%d\n", NP[c], ((b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) * 1e-6) / 100.0, W, H); }   /* three rounds in the same order: the first round pays the GPU clock ramp, read the last */
        return 0; }
    const float cx = 8.0f + (mutant ? 10.0f : 0.0f), cy = 5.2f, cz = 2.4f;   /* on the centre ray at t = 8 (eye + 8*fwd); the floor top is hit at t = 15, so the particle is in front of it */
    const unsigned char *b = px(base, 160, 120);
    printf("baseline centre rgb=%d,%d,%d corner=%d,%d,%d\n", b[0], b[1], b[2], px(base, 2, 2)[0], px(base, 2, 2)[1], px(base, 2, 2)[2]);
    scene(S); one(S, cx, cy, cz, 1.5f, 1.0f); if (bv_gpu_raymarch(S, img)) return 2;
    const unsigned char *c = px(img, 160, 120);
    check(abs(c[0] - 255) <= 3 && c[1] <= 3 && c[2] <= 3, "alpha 1 particle on the centre ray: the centre pixel is red 255,0,0");
    check(memcmp(px(img, 2, 2), px(base, 2, 2), 4) == 0 && memcmp(px(img, 317, 237), px(base, 317, 237), 4) == 0, "far pixels are byte-identical with and without the particle");
    int rim = 0; for (int x = 160; x < 300; x++) { const unsigned char *p = px(img, x, 120); if (p[0] > p[1] + 8 && p[0] != px(base, x, 120)[0]) rim = x; }
    const unsigned char *e = px(img, rim, 120);
    check(rim > 165 && rim < 295 && (e[0] - e[1]) < (c[0] - c[1]), "the edge is soft: a pixel near the rim is less red than the centre");
    scene(S); one(S, cx, cy, cz, 1.5f, 0.5f); if (bv_gpu_raymarch(S, img)) return 2; c = px(img, 160, 120);
    check(abs(c[0] - (int)(0.5 * b[0] + 0.5 * 255)) <= 3 && abs(c[1] - (int)(0.5 * b[1])) <= 3 && abs(c[2] - (int)(0.5 * b[2])) <= 3, "alpha 0.5: the centre pixel is the half mix of the baseline pixel and red");
    scene(S); one(S, cx, cy, cz, 1.5f, 0.0f); if (bv_gpu_raymarch(S, img)) return 2;
    check(memcmp(img, base, sizeof base) == 0, "alpha 0 changes nothing (whole picture byte-identical)");
    {   /* OCCLUSION with a real surface: a tall green cylinder (x 8, z 3, radius 2, y 0..9) is hit by the centre ray at t = 6.25; the particle centre is at t = 8, INSIDE and BEHIND that hit, so it must not show; the same particle moved to t = 4 (in front) MUST show (the control) */
        static BvGpuScene *T; if (!T) T = malloc(sizeof *T);
        scene(T); T->geo_n = 1; BvGpuGeo *g = &T->geo[0]; memset(g, 0, sizeof *g); g->kind = 1; g->y0 = 0; g->y1 = 9; g->rad = 2; g->a[0] = 8; g->a[2] = 3; g->rgb[1] = 1; static unsigned char cyl[W * H * 4]; if (bv_gpu_raymarch(T, cyl)) return 2;
        check(cyl[(120 * W + 160) * 4 + 1] > 150 && cyl[(120 * W + 160) * 4] < 60, "occluder baseline: the centre pixel is the green cylinder");
        T->part_n = 1; one(T, 8.0f, 5.2f, 2.4f, 1.5f, 1.0f); if (bv_gpu_raymarch(T, img)) return 2;
        check(memcmp(img, cyl, sizeof cyl) == 0, "a particle BEHIND the surface the ray hit is not drawn (whole picture byte-identical)");
        one(T, 8.0f, 7.6f, -0.8f, 1.5f, 1.0f); if (bv_gpu_raymarch(T, img)) return 2;
        check(abs(img[(120 * W + 160) * 4] - 255) <= 3 && img[(120 * W + 160) * 4 + 1] <= 3, "CONTROL: the same particle IN FRONT of the cylinder is drawn red");
    }
    scene(S); S->part_n = 0; if (bv_gpu_raymarch(S, img)) return 2;
    check(memcmp(img, base, sizeof base) == 0, "part_n 0 draws exactly the baseline");
    printf("%s\n", fails ? "PARTICLE PASS FAILED" : "PARTICLE PASS OK");
    return fails ? 1 : 0;
}
