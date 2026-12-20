/* A front silhouette of a triangle-mesh piece, for the corner map of a BODY page (owner 2026-12-20: "for the minimap of the people for clothes / anatomy always just show body").
 * Pure: reads the grid blob the GPU path already uses (makehuman_grid_op file v1 / v2: u32 magic, nx, ny, nz, ntris, nlist; f32 bmin x y z, cell; ntris*9 f32 vertices; nx*ny*nz*8 bytes of
 * cells; nlist u32; v2 adds one material byte per triangle) and paints it, seen from the front (x to the right, y up, the triangle nearest in z wins), into an RGB + mask buffer that fits
 * w x h with the aspect kept, centred. Material 0 = col[0..2], material 1..3 = gcol[m-1]. Returns 1 when something was painted, 0 on a bad blob (nothing written). */
#ifndef BV_MESH_SIL_H
#define BV_MESH_SIL_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
static uint32_t bv_sil_u32(const unsigned char *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static float bv_sil_f32(const unsigned char *p) { uint32_t u = bv_sil_u32(p); float f; memcpy(&f, &u, 4); return f; }
/* rgb: w*h*3 bytes, mask: w*h bytes (1 = body). Both are cleared first. */
static int bv_mesh_sil(const unsigned char *blob, unsigned long len, int w, int h, const float col[3], const float gcol[3][3], unsigned char *rgb, unsigned char *mask) {
    if (w < 2 || h < 2) return 0;
    memset(rgb, 0, (size_t)w * h * 3); memset(mask, 0, (size_t)w * h);
    if (!blob || len < 40) return 0;
    uint32_t magic = bv_sil_u32(blob), nx = bv_sil_u32(blob + 4), ny = bv_sil_u32(blob + 8), nz = bv_sil_u32(blob + 12), nt = bv_sil_u32(blob + 16), nl = bv_sil_u32(blob + 20);
    if ((magic != 0x4D475231u && magic != 0x4D475232u) || nt == 0) return 0;
    uint64_t cells = (uint64_t)nx * ny * nz, tri_end = 40 + (uint64_t)nt * 36, list_end = tri_end + cells * 8 + (uint64_t)nl * 4;
    if (list_end > len) return 0;
    const unsigned char *mat = (magic == 0x4D475232u && list_end + nt <= len) ? blob + list_end : NULL;
    float lo[2] = { 1e30f, 1e30f }, hi[2] = { -1e30f, -1e30f };
    for (uint32_t t = 0; t < nt; t++) for (int k = 0; k < 3; k++) {
        const unsigned char *v = blob + 40 + (size_t)t * 36 + k * 12; float x = bv_sil_f32(v), y = bv_sil_f32(v + 4);
        if (x < lo[0]) lo[0] = x;
        if (x > hi[0]) hi[0] = x;
        if (y < lo[1]) lo[1] = y;
        if (y > hi[1]) hi[1] = y;
    }
    float ex = hi[0] - lo[0], ey = hi[1] - lo[1]; if (ex <= 0 || ey <= 0) return 0;
    float s = fminf((w - 2) / ex, (h - 2) / ey), ox = (w - ex * s) * 0.5f, oy = (h - ey * s) * 0.5f;
    float *zb = (float *)malloc((size_t)w * h * sizeof *zb); if (!zb) return 0;
    for (int i = 0; i < w * h; i++) zb[i] = 1e30f;
    for (uint32_t t = 0; t < nt; t++) {
        float px[3], py[3], pz[3];
        for (int k = 0; k < 3; k++) { const unsigned char *v = blob + 40 + (size_t)t * 36 + k * 12; px[k] = ox + (bv_sil_f32(v) - lo[0]) * s; py[k] = (float)h - (oy + (bv_sil_f32(v + 4) - lo[1]) * s); pz[k] = bv_sil_f32(v + 8); }
        int m = mat ? mat[t] : 0; if (m > 3) m = 3; const float *c = m == 0 ? col : gcol[m - 1];
        int x0 = (int)floorf(fminf(px[0], fminf(px[1], px[2]))), x1 = (int)ceilf(fmaxf(px[0], fmaxf(px[1], px[2]))), y0 = (int)floorf(fminf(py[0], fminf(py[1], py[2]))), y1 = (int)ceilf(fmaxf(py[0], fmaxf(py[1], py[2])));
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > w - 1) x1 = w - 1;
        if (y1 > h - 1) y1 = h - 1;
        float d = (py[1] - py[2]) * (px[0] - px[2]) + (px[2] - px[1]) * (py[0] - py[2]); if (fabsf(d) < 1e-9f) continue;
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
            float fx = x + 0.5f, fy = y + 0.5f;
            float a = ((py[1] - py[2]) * (fx - px[2]) + (px[2] - px[1]) * (fy - py[2])) / d, b = ((py[2] - py[0]) * (fx - px[2]) + (px[0] - px[2]) * (fy - py[2])) / d, g = 1 - a - b;
            if (a < -0.02f || b < -0.02f || g < -0.02f) continue;
            float z = a * pz[0] + b * pz[1] + g * pz[2]; size_t i = (size_t)y * w + x;
            if (z < zb[i]) { zb[i] = z; mask[i] = 1; for (int q = 0; q < 3; q++) { float v = c[q] * 255.0f; rgb[i * 3 + q] = (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5f); } }
        }
    }
    free(zb); return 1;
}
#endif
