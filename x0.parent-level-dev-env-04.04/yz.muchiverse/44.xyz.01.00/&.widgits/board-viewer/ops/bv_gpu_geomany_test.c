/* bv_gpu_geomany_test (2026-12-14): MORE THAN 64 true shapes in one frame, headless GPU. The old shader kept the shapes in 64-entry uniform arrays and the renderer dropped the rest silently (a lot of cars lost its last two); the shapes now live in a data texture (bv_raymarch.frag u_gtex, 256 rows).
 *   gcc -std=gnu11 -Wall -Wextra -Werror -O2 -I. -o bv_gpu_geomany_test bv_gpu_geomany_test.c bv_gpu_raymarch.c -lm -lEGL -lGLESv2   (run from this folder)
 *   bv_gpu_geomany_test          200 upright cylinders, each its OWN colour, on a 20 x 10 grid seen from above. The CPU ray test (bv_geom_ray.inc) says which cylinder is nearest at every pixel; the GPU picture at the centre of each cylinder's pixels must decode to
 *                                the same cylinder (nearest colour by chromaticity). Exit 0 = at least 190 of the 200 are visible AND every visible one decodes right (at most 2 misses), 1 = not, 2 = no GL.
 *   bv_gpu_geomany_test cap64    the SAME scene sent to the GPU with only the first 64 shapes (what the old cap did): the cylinders after the 64th must now FAIL to decode, so the exit is 1 (proves the check can fail). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bv_gpu_raymarch.h"
#include "bv_geom_ray.inc"
#define W 640
#define H 480
#define N 200
static unsigned char out[W * H * 4];
static BvGpuScene S;
static float col[N][3], cx[N], cz[N];
int main(int argc, char **argv) {
    (void)bg_capsule; (void)bg_box; (void)bg_prism; int cap64 = argc > 1 && !strcmp(argv[1], "cap64");
    memset(&S, 0, sizeof S); S.w = W; S.h = H; S.focal = (H / 2.0f) / 0.8391f; S.board_w = 16; S.board_h = 16; S.z_count = 8;
    static unsigned char grid[16 * 16 * 8]; memset(grid, 0, sizeof grid); for (int i = 0; i < 256; i++) grid[i] = (unsigned char)0x73; S.grid = grid;
    S.legend_n = 1; S.legend_glyph[0] = 0x73; S.legend_rgb[0][0] = S.legend_rgb[0][1] = S.legend_rgb[0][2] = 0.6f;
    S.light_level = 1.0f; S.sky[0] = 0.1f; S.sky[1] = 0.1f; S.sky[2] = 0.2f;
    S.eye[0] = 8; S.eye[1] = 12; S.eye[2] = 7.6f; S.fwd[1] = -1; S.right[0] = 1; S.up[2] = -1;     /* straight down */
    for (int i = 0; i < N; i++) {
        double f1 = i * 0.6180339887, f2 = i * 0.4142135624, f3 = i * 0.7320508076;
        col[i][0] = (float)(0.2 + 0.8 * (f1 - floor(f1))); col[i][1] = (float)(0.2 + 0.8 * (f2 - floor(f2))); col[i][2] = (float)(0.2 + 0.8 * (f3 - floor(f3)));
        cx[i] = 1.5f + (i % 20) * 0.65f; cz[i] = 4.0f + (i / 20) * 0.8f;
        BvGpuGeo *g = &S.geo[i]; memset(g, 0, sizeof *g); g->kind = 1; g->y0 = 1; g->y1 = 2; g->rad = 0.27f; g->a[0] = cx[i]; g->a[2] = cz[i]; for (int k = 0; k < 3; k++) g->rgb[k] = col[i][k];
    }
    S.geo_n = cap64 ? 64 : N;
    if (bv_gpu_raymarch(&S, out) != 0) { fprintf(stderr, "no GL\n"); return 2; }
    static double sx[N], sy[N]; static int cnt[N];
    for (int py = 0; py < H; py++) for (int px = 0; px < W; px++) {
        double fx = px + 0.5, fy = py + 0.5, a = (W * 0.5 - fx) / S.focal, b = (H * 0.5 - fy) / S.focal, d[3], o[3] = { S.eye[0], S.eye[1], S.eye[2] }, l = 0;
        for (int i = 0; i < 3; i++) { d[i] = S.fwd[i] + a * S.right[i] + b * S.up[i]; l += d[i] * d[i]; } l = sqrt(l); for (int i = 0; i < 3; i++) d[i] /= l;
        int best = -1; double bt = 1e30;
        for (int k = 0; k < N; k++) { BgHit h; bg_cyl(o, d, cx[k], cz[k], 0.27, 1, 2, &h); if (h.hit && !h.inside && h.t < bt) { bt = h.t; best = k; } }
        if (best >= 0) { sx[best] += px; sy[best] += py; cnt[best]++; }
    }
    int visible = 0, ok = 0, bad = 0, high_ok = 0, high_vis = 0;
    for (int k = 0; k < N; k++) {
        if (cnt[k] < 20) continue;      /* hidden or a sliver */
        visible++; int px = (int)(sx[k] / cnt[k]), py = (int)(sy[k] / cnt[k]);
        const unsigned char *p = out + ((size_t)py * W + px) * 4; double r = p[0], g = p[1], b = p[2], sum = r + g + b + 1e-6, c[3] = { r / sum, g / sum, b / sum }, best = 1e9; int bi = -1;
        for (int j = 0; j < N; j++) { double s2 = col[j][0] + col[j][1] + col[j][2], dd = 0; for (int i = 0; i < 3; i++) { double e = c[i] - col[j][i] / s2; dd += e * e; } if (dd < best) { best = dd; bi = j; } }
        if (bi == k) { ok++; if (k >= 64) high_ok++; } else bad++;
        if (k >= 64) high_vis++;
    }
    printf("shapes=%d sent=%d visible=%d decoded_right=%d wrong=%d | shapes 64..199: visible=%d decoded_right=%d\n", N, S.geo_n, visible, ok, bad, high_vis, high_ok);
    if (visible >= 190 && bad <= 2) { printf("MANY OK\n"); return 0; }
    printf("MANY FAILED\n"); return 1;
}
