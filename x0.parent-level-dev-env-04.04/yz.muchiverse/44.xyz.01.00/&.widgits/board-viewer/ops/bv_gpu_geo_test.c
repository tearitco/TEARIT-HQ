/* bv_gpu_geo_test (2026-12-13): the TRUE-GEOMETRY shapes of the GPU raymarcher (BvGpuScene.geo, bv_raymarch.frag) against the CPU ray tests (bv_geom_ray.inc), headless.
 *   gcc -std=gnu11 -Wall -Wextra -Werror -O2 -I. -o bv_gpu_geo_test bv_gpu_geo_test.c bv_gpu_raymarch.c -lm -lEGL -lGLESv2   (run from this folder: the shader file is found at ./bv_raymarch.frag)
 *   bv_gpu_geo_test            4 shapes that overlap (a turned box, a hexagon prism, a cylinder, two capsules) on an empty board: for every pixel the CPU predicts WHICH shape is nearest with bg_box/bg_prism/bg_cyl/bg_capsule, the
 *                              GPU picture is decoded to a shape by its hue (lighting changes brightness, not hue). Exit 0 = mismatches within the bound and the shapes cover enough pixels, 1 = not, 2 = no GL.
 *   bv_gpu_geo_test mutant     the CPU side turns the box 15 degrees: the SAME bound must now fail (exit 1), proving the check can fail. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bv_gpu_raymarch.h"
#include "bv_geom_ray.inc"
#define W 320
#define H 240
static unsigned char out[W * H * 4];
static const float COL[5][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 1, 0 }, { 1, 0, 1 } };   /* box red, prism green, cylinder blue, capsule yellow, capsule 2 magenta */
static const double SKYC[3] = { 0.25, 0.25, 0.5 };                                                      /* chromaticity of the sky (0.1, 0.1, 0.2) */
static BvGpuScene *S;
static double boxyaw_gpu = 30, boxyaw_cpu = 30;
static void shapes(BvGpuScene *s) {
    double c = cos(boxyaw_gpu * M_PI / 180), sn = sin(boxyaw_gpu * M_PI / 180); s->geo_n = 5;
    BvGpuGeo *g = &s->geo[0]; memset(g, 0, sizeof *g); g->kind = 0; g->y0 = 1; g->y1 = 3.5f; g->n = 4; for (int i = 0; i < 3; i++) g->rgb[i] = COL[0][i];
    { static const int sx[4] = { -1, 1, 1, -1 }, sz[4] = { -1, -1, 1, 1 }; for (int i = 0; i < 4; i++) { double lx = sx[i] * 1.5, lz = sz[i] * 1.0; g->vx[i] = (float)(5.5 + lx * c - lz * sn); g->vz[i] = (float)(8 + lx * sn + lz * c); } }
    g = &s->geo[1]; memset(g, 0, sizeof *g); g->kind = 0; g->y0 = 1; g->y1 = 4; g->n = 6; for (int i = 0; i < 3; i++) g->rgb[i] = COL[1][i];
    for (int i = 0; i < 6; i++) { g->vx[i] = (float)(10 + 1.8 * cos(i * M_PI / 3)); g->vz[i] = (float)(8 + 1.8 * sin(i * M_PI / 3)); }
    g = &s->geo[2]; memset(g, 0, sizeof *g); g->kind = 1; g->y0 = 1; g->y1 = 5; g->rad = 1.2f; g->a[0] = 8; g->a[2] = 11; for (int i = 0; i < 3; i++) g->rgb[i] = COL[2][i];
    g = &s->geo[3]; memset(g, 0, sizeof *g); g->kind = 2; g->rad = 0.5f; g->a[0] = 3; g->a[1] = 1.8f; g->a[2] = 12; g->b[0] = 12; g->b[1] = 1.8f; g->b[2] = 12; for (int i = 0; i < 3; i++) g->rgb[i] = COL[3][i];
    g = &s->geo[4]; memset(g, 0, sizeof *g); g->kind = 2; g->rad = 0.5f; g->a[0] = 3; g->a[1] = 1.8f; g->a[2] = 5.5f; g->b[0] = 13; g->b[1] = 3.0f; g->b[2] = 5.5f; for (int i = 0; i < 3; i++) g->rgb[i] = COL[4][i];
}
static void scene(BvGpuScene *s) {
    memset(s, 0, sizeof *s); s->w = W; s->h = H; s->focal = (H / 2.0f) / 0.8391f; s->board_w = 16; s->board_h = 16; s->z_count = 8;
    static unsigned char grid[16 * 16 * 8]; memset(grid, 0, sizeof grid); for (int i = 0; i < 256; i++) grid[i] = (unsigned char)0x73; s->grid = grid;    /* a one-voxel grey floor (level 0, y 0..1); the shapes stand on it, nothing else is in the scene */
    s->legend_n = 1; s->legend_glyph[0] = 0x73; s->legend_rgb[0][0] = s->legend_rgb[0][1] = s->legend_rgb[0][2] = 0.6f;
    s->light_level = 1.0f; s->sky[0] = 0.1f; s->sky[1] = 0.1f; s->sky[2] = 0.2f;
    s->eye[0] = 8; s->eye[1] = 10; s->eye[2] = -4; s->fwd[0] = 0; s->fwd[1] = -0.6f; s->fwd[2] = 0.8f; s->right[0] = 1; s->up[0] = 0; s->up[1] = -0.8f; s->up[2] = -0.6f;
    shapes(s);
}
static int cpu_pick(int px, int py) {   /* the shape nearest along the ray of pixel (px, py); -1 = none. Same ray as the shader: a = (W/2 - fx)/focal, b = (H/2 - fy)/focal, fy = py + 0.5 (measured: the picture rows already line up with the shader coordinate) */
    double fx = px + 0.5, fy = py + 0.5, a = (W * 0.5 - fx) / S->focal, b = (H * 0.5 - fy) / S->focal;
    double d[3], o[3] = { S->eye[0], S->eye[1], S->eye[2] }, l = 0;
    for (int i = 0; i < 3; i++) { d[i] = S->fwd[i] + a * S->right[i] + b * S->up[i]; l += d[i] * d[i]; } l = sqrt(l); for (int i = 0; i < 3; i++) d[i] /= l;
    int best = -1; double bt = 1e30;
    for (int k = 0; k < S->geo_n; k++) {
        const BvGpuGeo *q = &S->geo[k]; BgHit h;
        if (q->kind == 0) {
            double px_[8], pz_[8]; double yaw_fix = 0;
            if (k == 0 && boxyaw_cpu != boxyaw_gpu) yaw_fix = boxyaw_cpu;                                       /* the mutant: the CPU box is built with a different yaw */
            if (k == 0 && yaw_fix != 0) { bg_box(o, d, 5.5, 8, 1.5, 1.0, yaw_fix, q->y0, q->y1, &h); }
            else { for (int i = 0; i < q->n; i++) { px_[i] = q->vx[i]; pz_[i] = q->vz[i]; } bg_prism(o, d, q->n, px_, pz_, q->y0, q->y1, &h); }
        } else if (q->kind == 1) bg_cyl(o, d, q->a[0], q->a[2], q->rad, q->y0, q->y1, &h);
        else { double a3[3] = { q->a[0], q->a[1], q->a[2] }, b3[3] = { q->b[0], q->b[1], q->b[2] }; bg_capsule(o, d, a3, b3, q->rad, &h); }
        if (h.hit && !h.inside && h.t < bt) { bt = h.t; best = k; }
    }
    return best;
}
static int gpu_pick(int px, int py) {   /* decode by hue */
    const unsigned char *p = out + ((size_t)py * W + px) * 4; double r = p[0], g = p[1], b = p[2], sum = r + g + b + 1e-6, c[3] = { r / sum, g / sum, b / sum };
    double best = 1e9; int bi = -1;
    for (int k = 0; k < 5; k++) { double sc = COL[k][0] + COL[k][1] + COL[k][2], d = 0; for (int i = 0; i < 3; i++) { double e = c[i] - COL[k][i] / sc; d += e * e; } if (d < best) { best = d; bi = k; } }
    { double d = 0; for (int i = 0; i < 3; i++) { double e = c[i] - SKYC[i]; d += e * e; } if (d < best) { best = d; bi = -1; } }
    { double d = 0; for (int i = 0; i < 3; i++) { double e = c[i] - 1.0 / 3; d += e * e; } if (d < best) bi = -1; }   /* the grey floor counts as no shape */
    return bi;
}
int main(int argc, char **argv) {
    int mutant = argc > 1 && !strcmp(argv[1], "mutant"); if (mutant) boxyaw_cpu = 45;
    S = malloc(sizeof *S); scene(S); bv_gpu_set_persistent(1);
    if (argc > 1 && !strcmp(argv[1], "none")) S->geo_n = 0;   /* baseline: no shapes at all */
    if (bv_gpu_raymarch(S, out)) { fprintf(stderr, "no GL\n"); return 2; }
    long cover[6] = { 0 }, gh[7] = { 0 }, mism = 0, total = 0, cov = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { int c = cpu_pick(x, y), g = gpu_pick(x, y); total++; gh[g + 1]++; if (c >= 0) { cov++; cover[c]++; } if (c != g) mism++; }
    printf("gpu decoded: sky=%ld box=%ld prism=%ld cyl=%ld cap1=%ld cap2=%ld; centre pixel rgb=%d,%d,%d top-left=%d,%d,%d\n", gh[0], gh[1], gh[2], gh[3], gh[4], gh[5], out[(120 * W + 160) * 4], out[(120 * W + 160) * 4 + 1], out[(120 * W + 160) * 4 + 2], out[0], out[1], out[2]);
    printf("pixels=%ld covered=%ld mismatches=%ld (%.3f%% of covered) per-shape covered: box=%ld prism=%ld cyl=%ld cap1=%ld cap2=%ld\n", total, cov, mism, cov ? 100.0 * mism / cov : 0.0, cover[0], cover[1], cover[2], cover[3], cover[4]);
    int enough = cov > 4000; for (int k = 0; k < 5; k++) if (cover[k] < 100) enough = 0;
    int ok = enough && mism * 200 <= cov;   /* bound: mismatches at most 0.5% of the covered pixels (shape edges differ by float rounding) */
    printf("%s\n", ok ? "PARITY OK" : (enough ? "PARITY FAILED (too many mismatches)" : "TEST VOID (a shape covers fewer than 100 pixels)"));
    return ok ? 0 : 1;
}
