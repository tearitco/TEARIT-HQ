/* bv_gpu_inst_test (2026-12-23, owner: more MakeHumans, 4 male 4 female skaters): the MESH INSTANCES path of the GPU raymarcher (BvGpuScene.mesh_ninst / mesh_ipos / mesh_iyaw / mesh_iinfo / mesh_icol / mesh_slot, bv_raymarch.frag mesh_ray) against a
 * brute-force CPU ray-triangle oracle, headless. ONE grid holds TWO bodies side by side (slot s is built s * pitch further along +x) and a skateboard under each (material 4); four instances use them with their own place, yaw, slot, board flag
 * and skin colour. The CPU walks EVERY triangle of the grid (no grid, no clipping) for each instance, keeps only the triangles of that instance's slot and drops the board when board = 0, and says which instance (or board) each pixel shows; the GPU
 * picture is decoded by hue (instance skins red, green, blue, yellow; the board magenta; floor grey and sky are 'none').
 *   gcc -std=gnu11 -Wall -Wextra -Werror -O2 -I. -o bv_gpu_inst_test bv_gpu_inst_test.c bv_gpu_raymarch.c -lm -lEGL -lGLESv2   (run from this folder: the shader file is found at ./bv_raymarch.frag)
 *   bv_gpu_inst_test <grid.bin> [mutant-slot|mutant-board|single] [out.raw]
 *     <grid.bin>   a v2 grid (makehuman_grid_op buildm) of two bodies at x = 0 and x = 6 (half width 2, pitch 6) with boards (material 4), see the harness case bv_gpu_inst
 *     (default)    the four instances: the class of every pixel must agree with the CPU in all but 0.5 percent of the covered pixels, and every class must appear. Exit 0 = parity.
 *     mutant-slot  the CPU forgets the slot (every instance uses the slot-0 triangles): the SAME bound must now fail (exit 1).      mutant-board  the CPU draws every board whatever the flag: must fail.
 *     single       mesh_ninst = 0 and no slots (mesh_slot all zero): ONE mesh from mesh_pos, the WHOLE grid drawn as that one mesh, material 4 an ordinary colour slot (the anatomy showpiece uses 4..7): the OLD picture, unchanged.
 *     out.raw      write the GPU picture (RGBA 200x120) so it can be turned into a PNG and LOOKED AT. Exit 2 = no GL / bad input. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include "bv_gpu_raymarch.h"
#define W 200
#define H 120
static unsigned char out[W * H * 4];
static BvGpuScene *S;
static const float *tri; static const unsigned char *mat; static unsigned nt;
static const float PITCH = 6.0f, HW = 2.0f, SCALE = 0.5f;
typedef struct { float pos[3]; float yaw; int slot, board; float skin[3]; } Inst;
static const Inst I[4] = {
    { { 4.0f, 1.0f, 7.0f }, 0.0f, 0, 0, { 1, 0, 0 } },
    { { 7.5f, 1.0f, 8.0f }, 0.5f, 1, 1, { 0, 1, 0 } },
    { { 11.0f, 1.0f, 7.5f }, -0.7f, 0, 1, { 0, 0, 1 } },
    { { 9.0f, 1.0f, 5.5f }, 0.0f, 1, 0, { 1, 1, 0 } },
};
static void scene(BvGpuScene *s, const unsigned char *blob, unsigned long len, int single) {
    memset(s, 0, sizeof *s); s->w = W; s->h = H; s->focal = (H / 2.0f) / 0.8391f; s->board_w = 16; s->board_h = 16; s->z_count = 8;
    static unsigned char grid[16 * 16 * 8]; memset(grid, 0, sizeof grid); for (int i = 0; i < 256; i++) grid[i] = (unsigned char)0x73; s->grid = grid;
    s->legend_n = 1; s->legend_glyph[0] = 0x73; s->legend_rgb[0][0] = s->legend_rgb[0][1] = s->legend_rgb[0][2] = 0.6f;
    s->light_level = 1.0f; s->sky[0] = 0.1f; s->sky[1] = 0.1f; s->sky[2] = 0.2f;
    s->eye[0] = 8; s->eye[1] = 2.4f; s->eye[2] = 1; s->fwd[0] = 0; s->fwd[1] = 0; s->fwd[2] = 1; s->right[0] = 1; s->up[0] = 0; s->up[1] = -1; s->up[2] = 0;
    s->mesh_blob = blob; s->mesh_len = len; s->mesh_ver = 1;
    s->mesh_colx[0][0] = 1; s->mesh_colx[0][1] = 0; s->mesh_colx[0][2] = 1;               /* material 4 (the board): magenta */
    s->mesh_col1[0] = 0.5f; s->mesh_col1[1] = 0.5f; s->mesh_col1[2] = 0.5f; s->mesh_col2[0] = 0.5f; s->mesh_col2[1] = 0.5f; s->mesh_col2[2] = 0.5f; s->mesh_col3[0] = 0.5f; s->mesh_col3[1] = 0.5f; s->mesh_col3[2] = 0.5f;
    if (single) {                                                                         /* no instances: the single mesh of instance 0 */
        for (int i = 0; i < 3; i++) { s->mesh_pos[i] = I[0].pos[i]; s->mesh_col[i] = I[0].skin[i]; } s->mesh_scale = SCALE; s->mesh_yaw = I[0].yaw; s->mesh_ninst = 0;
        return;
    }
    s->mesh_ninst = 4; s->mesh_slot[0] = PITCH; s->mesh_slot[1] = 2; s->mesh_slot[2] = HW;
    for (int i = 0; i < 4; i++) {
        for (int k = 0; k < 3; k++) { s->mesh_ipos[i][k] = I[i].pos[k]; }
        s->mesh_ipos[i][3] = SCALE; s->mesh_iyaw[i] = I[i].yaw; s->mesh_iinfo[i][0] = (float)I[i].slot; s->mesh_iinfo[i][1] = (float)I[i].board;
        for (int k = 0; k < 3; k++) { s->mesh_icol[i][0][k] = I[i].skin[k]; s->mesh_icol[i][1][k] = 0.5f; s->mesh_icol[i][2][k] = 0.5f; }
    }
}
/* the class the CPU expects at a pixel: '0'..'3' = instance (skin), 'M' = a board, '.' = nothing */
static char cpu_class(int px, int py, int mut_slot, int mut_board, int single) {
    double fx = px + 0.5, fy = py + 0.5, a = (W * 0.5 - fx) / S->focal, b = (H * 0.5 - fy) / S->focal, d[3], o[3] = { S->eye[0], S->eye[1], S->eye[2] }, l = 0;
    for (int i = 0; i < 3; i++) { d[i] = S->fwd[i] + a * S->right[i] + b * S->up[i]; l += d[i] * d[i]; } l = sqrt(l); for (int i = 0; i < 3; i++) d[i] /= l;
    double best = 1e30; char cls = '.';
    for (int n = 0; n < (single ? 1 : 4); n++) {
        int slot = mut_slot ? 0 : I[n].slot; int board = (single ? 1 : mut_board ? 1 : I[n].board);      /* single mesh (no crowd grid): the WHOLE grid is the mesh and material 4 is an ordinary colour slot */
        double c = cos(I[n].yaw), sn = sin(I[n].yaw), ox = o[0] - I[n].pos[0], oy = o[1] - I[n].pos[1], oz = o[2] - I[n].pos[2];
        double ob[3] = { (c * ox - sn * oz) / SCALE + slot * PITCH, oy / SCALE, (sn * ox + c * oz) / SCALE }, db[3] = { c * d[0] - sn * d[2], d[1], sn * d[0] + c * d[2] };
        for (unsigned k = 0; k < nt; k++) {
            const float *t = &tri[k * 9]; int m = mat[k];
            double cx = (t[0] + t[3] + t[6]) / 3.0; if (!single && fabs(cx - slot * PITCH) > HW) continue;      /* only this slot's triangles (a triangle of the other body is never part of this instance) */
            if (m == 4 && !board) continue;
            double e1[3], e2[3], pv[3], tv[3], qv[3];
            for (int i = 0; i < 3; i++) { e1[i] = t[3 + i] - t[i]; e2[i] = t[6 + i] - t[i]; }
            pv[0] = db[1] * e2[2] - db[2] * e2[1]; pv[1] = db[2] * e2[0] - db[0] * e2[2]; pv[2] = db[0] * e2[1] - db[1] * e2[0];
            double det = e1[0] * pv[0] + e1[1] * pv[1] + e1[2] * pv[2]; if (fabs(det) < 1e-12) continue;
            double id = 1.0 / det; for (int i = 0; i < 3; i++) tv[i] = ob[i] - t[i];
            double u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) * id; if (u < 0 || u > 1) continue;
            qv[0] = tv[1] * e1[2] - tv[2] * e1[1]; qv[1] = tv[2] * e1[0] - tv[0] * e1[2]; qv[2] = tv[0] * e1[1] - tv[1] * e1[0];
            double v = (db[0] * qv[0] + db[1] * qv[1] + db[2] * qv[2]) * id; if (v < 0 || u + v > 1) continue;
            double tt = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) * id * SCALE;                 /* world distance */
            if (tt > 1e-6 && tt < best) { best = tt; cls = (m == 4) ? 'M' : (char)('0' + n); }
        }
    }
    return cls;
}
/* the class the GPU drew: hue of the pixel (shading scales the channels, the ratios stay) */
static char gpu_class(int px, int py) {
    const unsigned char *p = out + ((size_t)py * W + px) * 4; double r = p[0], g = p[1], b = p[2], m = r > g ? (r > b ? r : b) : (g > b ? g : b);
    if (m < 40) return '.';
    double rn = r / m, gn = g / m, bn = b / m;
    if (rn > 0.85 && gn > 0.85 && bn < 0.4) return '3';        /* yellow */
    if (rn > 0.85 && bn > 0.85 && gn < 0.4) return 'M';        /* magenta (the board) */
    if (rn > 0.85 && gn < 0.4 && bn < 0.4) return '0';         /* red */
    if (gn > 0.85 && rn < 0.4 && bn < 0.4) return '1';         /* green */
    if (bn > 0.85 && rn < 0.4 && gn < 0.4) return '2';         /* blue */
    return '.';
}
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: bv_gpu_inst_test <grid.bin> [mutant-slot|mutant-board|single] [out.raw]\n"); return 2; }
    const char *mode = argc > 2 ? argv[2] : "";
    int mut_slot = !strcmp(mode, "mutant-slot"), mut_board = !strcmp(mode, "mutant-board"), single = !strcmp(mode, "single");
    FILE *f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 2; }
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET); unsigned char *blob = malloc((size_t)len); if (!blob || fread(blob, 1, (size_t)len, f) != (size_t)len) { fprintf(stderr, "cannot read %s\n", argv[1]); return 2; } fclose(f);
    uint32_t hd[6]; memcpy(hd, blob, sizeof hd); if (hd[0] != 0x4D475232u) { fprintf(stderr, "not a v2 grid (materials needed)\n"); return 2; }
    nt = hd[4]; unsigned long nc = (unsigned long)hd[1] * hd[2] * hd[3], nl = hd[5];
    tri = (const float *)(blob + 40); mat = blob + 40 + 36UL * nt + 8UL * nc + 4UL * nl;
    S = malloc(sizeof *S); scene(S, blob, (unsigned long)len, single); bv_gpu_set_persistent(1);
    if (bv_gpu_raymarch(S, out)) { fprintf(stderr, "no GL\n"); return 2; }
    if (argc > 3) { FILE *o = fopen(argv[3], "wb"); if (o) { for (int y = H - 1; y >= 0; y--) fwrite(out + (size_t)y * W * 4, 1, W * 4, o); fclose(o); } }
    long cov = 0, mism = 0, seen[5] = { 0, 0, 0, 0, 0 };
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        char c = cpu_class(x, y, mut_slot, mut_board, single), g = gpu_class(x, y);
        if (c != '.') { cov++; seen[c == 'M' ? 4 : c - '0']++; }
        if (c != g) mism++;
    }
    printf("triangles=%u pixels=%d cpu-covered=%ld mismatches=%ld (%.3f%% of covered) seen: inst0=%ld inst1=%ld inst2=%ld inst3=%ld board=%ld\n", nt, W * H, cov, mism, cov ? 100.0 * mism / cov : 0.0, seen[0], seen[1], seen[2], seen[3], seen[4]);
    int every = single ? (seen[0] > 100) : (seen[0] > 100 && seen[1] > 100 && seen[2] > 100 && seen[3] > 100 && seen[4] > 100);
    int ok = every && mism * 200 <= cov;
    printf("%s\n", ok ? "PARITY OK" : (every ? "PARITY FAILED (too many mismatches)" : "TEST VOID (a class covers too few pixels)"));
    return ok ? 0 : 1;
}
