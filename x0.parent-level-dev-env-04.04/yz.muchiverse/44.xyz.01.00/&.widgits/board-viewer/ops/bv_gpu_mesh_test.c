/* bv_gpu_mesh_test (2026-12-20): the TRIANGLE MESH path of the GPU raymarcher (BvGpuScene.mesh_*, bv_raymarch.frag mesh_ray) against a brute-force CPU ray-triangle test, headless.
 *   gcc -std=gnu11 -Wall -Wextra -Werror -O2 -I. -o bv_gpu_mesh_test bv_gpu_mesh_test.c bv_gpu_raymarch.c -lm -lEGL -lGLESv2   (run from this folder: the shader file is found at ./bv_raymarch.frag)
 *   bv_gpu_mesh_test <grid.bin> <mesh.obj> [mutant|none] [out.raw]
 *     <grid.bin>  the file written by makehuman_grid_op for <mesh.obj> (same triangles, same order)
 *     (default)   the mesh drawn by the GPU (turned 0.4 rad, scaled, moved) against the CPU: for every pixel the CPU says hit / miss with NO grid (every triangle tested); the GPU picture is decoded by hue
 *                 (the mesh is red, the floor grey, the sky blue). Exit 0 = mismatches within 0.5 percent of the covered pixels and enough coverage.
 *     mutant      the CPU turns the mesh 6 degrees more than the GPU: the SAME bound must now fail (exit 1), proving the check can fail.
 *     none        no mesh handed to the GPU: it must draw NO red pixel (the picture is exactly as before); exit 0 when so.
 *     out.raw     write the GPU picture (RGBA, 160x120) so it can be turned into a PNG and LOOKED AT (raw_to_png). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bv_gpu_raymarch.h"
#define W 160
#define H 120
static unsigned char out[W * H * 4];
static BvGpuScene *S;
static float *tri = NULL; static size_t ntri = 0;                   /* mesh triangles, 9 floats each, mesh units */
static const double POS[3] = { 8, 5.65, 8 }, SCALE = 0.55, YAW = 0.4;   /* the body is about 17 mesh units tall: 9.3 world units, standing on the floor (surface y = 1) */
static void load_obj(const char *path) {
    FILE *f = fopen(path, "r"); if (!f) { perror(path); exit(2); }
    double *v = NULL; size_t nv = 0, cv = 0; char ln[512]; size_t ct = 0;
    while (fgets(ln, sizeof ln, f)) {
        if (ln[0] == 'v' && ln[1] == ' ') { double x, y, z; if (sscanf(ln + 2, "%lf %lf %lf", &x, &y, &z) != 3) continue; if (nv == cv) { cv = cv ? cv * 2 : 1024; v = realloc(v, cv * 3 * sizeof *v); } v[nv * 3] = x; v[nv * 3 + 1] = y; v[nv * 3 + 2] = z; nv++; }
        else if (ln[0] == 'f' && ln[1] == ' ') {
            long a, b, c, d = 0; int n = sscanf(ln + 2, "%ld %ld %ld %ld", &a, &b, &c, &d); if (n < 3) continue;
            long q[4] = { a, b, c, d }; for (int i = 0; i < n; i++) if (q[i] < 1 || (size_t)q[i] > nv) { fprintf(stderr, "bad face index\n"); exit(2); }
            long t[2][3] = { { a, b, c }, { a, c, d } };
            for (int k = 0; k < (n == 4 ? 2 : 1); k++) { if (ntri == ct) { ct = ct ? ct * 2 : 1024; tri = realloc(tri, ct * 9 * sizeof *tri); }
                for (int i = 0; i < 3; i++) {
                    for (int c2 = 0; c2 < 3; c2++) tri[ntri * 9 + i * 3 + c2] = (float)v[(t[k][i] - 1) * 3 + c2];
                }
                ntri++;
            }
        }
    }
    fclose(f); free(v);
}
static void scene(BvGpuScene *s, const unsigned char *blob, unsigned long len) {
    memset(s, 0, sizeof *s); s->w = W; s->h = H; s->focal = (H / 2.0f) / 0.8391f; s->board_w = 16; s->board_h = 16; s->z_count = 8;
    static unsigned char grid[16 * 16 * 8]; memset(grid, 0, sizeof grid); for (int i = 0; i < 256; i++) grid[i] = (unsigned char)0x73; s->grid = grid;     /* a one-voxel grey floor */
    s->legend_n = 1; s->legend_glyph[0] = 0x73; s->legend_rgb[0][0] = s->legend_rgb[0][1] = s->legend_rgb[0][2] = 0.6f;
    s->light_level = 1.0f; s->sky[0] = 0.1f; s->sky[1] = 0.1f; s->sky[2] = 0.2f;
    s->eye[0] = 8; s->eye[1] = 5.65f; s->eye[2] = 1; s->fwd[0] = 0; s->fwd[1] = 0; s->fwd[2] = 1; s->right[0] = 1; s->up[0] = 0; s->up[1] = -1; s->up[2] = 0;   /* level camera, 7 units in front of the body; up is DOWN because the shader row 0 is the bottom (the board flips the picture later) */
    s->mesh_blob = blob; s->mesh_len = len; s->mesh_ver = 1; for (int i = 0; i < 3; i++) { s->mesh_pos[i] = (float)POS[i]; } s->mesh_scale = (float)SCALE; s->mesh_yaw = (float)YAW; s->mesh_col[0] = 1; s->mesh_col[1] = 0; s->mesh_col[2] = 0;
}
static int cpu_hit(int px, int py, double yaw) {   /* brute force: does the ray of pixel (px, py) hit ANY triangle? Same ray as the shader (see bv_gpu_geo_test). */
    double fx = px + 0.5, fy = py + 0.5, a = (W * 0.5 - fx) / S->focal, b = (H * 0.5 - fy) / S->focal, d[3], o[3] = { S->eye[0], S->eye[1], S->eye[2] }, l = 0;
    for (int i = 0; i < 3; i++) { d[i] = S->fwd[i] + a * S->right[i] + b * S->up[i]; l += d[i] * d[i]; } l = sqrt(l); for (int i = 0; i < 3; i++) d[i] /= l;
    double c = cos(yaw), sn = sin(yaw), ox = o[0] - POS[0], oy = o[1] - POS[1], oz = o[2] - POS[2];
    double ob[3] = { (c * ox - sn * oz) / SCALE, oy / SCALE, (sn * ox + c * oz) / SCALE }, db[3] = { c * d[0] - sn * d[2], d[1], sn * d[0] + c * d[2] };
    for (size_t k = 0; k < ntri; k++) {
        const float *t = &tri[k * 9]; double e1[3], e2[3], pv[3], tv[3], qv[3];
        for (int i = 0; i < 3; i++) { e1[i] = t[3 + i] - t[i]; e2[i] = t[6 + i] - t[i]; }
        pv[0] = db[1] * e2[2] - db[2] * e2[1]; pv[1] = db[2] * e2[0] - db[0] * e2[2]; pv[2] = db[0] * e2[1] - db[1] * e2[0];
        double det = e1[0] * pv[0] + e1[1] * pv[1] + e1[2] * pv[2]; if (fabs(det) < 1e-12) continue;
        double id = 1.0 / det; for (int i = 0; i < 3; i++) tv[i] = ob[i] - t[i];
        double u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) * id; if (u < 0 || u > 1) continue;
        qv[0] = tv[1] * e1[2] - tv[2] * e1[1]; qv[1] = tv[2] * e1[0] - tv[0] * e1[2]; qv[2] = tv[0] * e1[1] - tv[1] * e1[0];
        double v = (db[0] * qv[0] + db[1] * qv[1] + db[2] * qv[2]) * id; if (v < 0 || u + v > 1) continue;
        double tt = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) * id; if (tt > 1e-6) return 1;
    }
    return 0;
}
static int gpu_red(int px, int py) { const unsigned char *p = out + ((size_t)py * W + px) * 4; double r = p[0], g = p[1], b = p[2]; return r > 40 && r > 1.8 * g && r > 1.8 * b; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: bv_gpu_mesh_test <grid.bin> <mesh.obj> [mutant|none] [out.raw]\n"); return 2; }
    int mutant = argc > 3 && !strcmp(argv[3], "mutant"), none = argc > 3 && !strcmp(argv[3], "none");
    FILE *f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 2; }
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET); unsigned char *blob = malloc((size_t)len); if (!blob || fread(blob, 1, (size_t)len, f) != (size_t)len) { fprintf(stderr, "cannot read %s\n", argv[1]); return 2; } fclose(f);
    load_obj(argv[2]);
    S = malloc(sizeof *S); scene(S, none ? NULL : blob, none ? 0 : (unsigned long)len); bv_gpu_set_persistent(1);
    if (bv_gpu_raymarch(S, out)) { fprintf(stderr, "no GL\n"); return 2; }
    if (argc > 4) { FILE *o = fopen(argv[4], "wb"); if (o) { for (int y = H - 1; y >= 0; y--) fwrite(out + (size_t)y * W * 4, 1, W * 4, o); fclose(o); } }   /* rows flipped: row 0 of the file is the TOP, so the PNG reads upright */
    long gpu_n = 0; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) gpu_n += gpu_red(x, y);
    if (none) { printf("no mesh handed over: red pixels=%ld\n%s\n", gpu_n, gpu_n == 0 ? "NONE OK (the picture is as before)" : "NONE FAILED (red pixels without a mesh)"); return gpu_n == 0 ? 0 : 1; }
    double yaw_cpu = YAW + (mutant ? 6.0 * 3.14159265358979 / 180 : 0);
    long cov = 0, mism = 0, both = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { int c = cpu_hit(x, y, yaw_cpu), g = gpu_red(x, y); if (c) cov++; if (c && g) both++; if (c != g) mism++; }
    printf("triangles=%zu pixels=%d cpu-covered=%ld gpu-red=%ld both=%ld mismatches=%ld (%.3f%% of covered)\n", ntri, W * H, cov, gpu_n, both, mism, cov ? 100.0 * mism / cov : 0.0);
    int enough = cov > 1000, ok = enough && mism * 200 <= cov;   /* bound: mismatches at most 0.5% of the covered pixels (silhouette edges differ by float rounding and the hue decode) */
    printf("%s\n", ok ? "PARITY OK" : (enough ? "PARITY FAILED (too many mismatches)" : "TEST VOID (the mesh covers too few pixels)"));
    return ok ? 0 : 1;
}
