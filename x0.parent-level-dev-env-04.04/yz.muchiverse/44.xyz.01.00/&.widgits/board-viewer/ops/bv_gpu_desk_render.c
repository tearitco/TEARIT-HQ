/* bv_gpu_desk_render - OFFLINE 3D picture of a desk folder (cells.txt + map.txt + extrusion.pdl + cells.rgba), no window and no live engine (D112, the voxel app's picture proof).
 * It rebuilds the SAME scene the board engine builds for a maker desk (bv_render_3d.c, the maker_view branch): a column is as tall as its map.txt glyph's EXTRUDE row (default 1), the top face shows the cell floor slot and the side faces its wall slot (observed in the picture, 2026-11-22), atlas from cells.rgba,
 * then draws it with the same GPU raymarch (bv_gpu_raymarch). Each events.txt row (x y r g b ...) is drawn as a small box on top of that column.
 * A 13-field row (x y r g b name index dir pattern fx fz yaw fy) whose picture "#.NNEST_ASSETS/tsots-characters/frames/<name>_<index>_<dir>_<pattern>.rgba" (16x24) is found above the desk is drawn as that
 * picture, the way the board engine draws it, fy levels above the column top (yaw is ignored here); a flat shadow marks the floor under a raised one. Build:
 *   gcc -O2 -I. -o bv_gpu_desk_render bv_gpu_desk_render.c bv_gpu_raymarch.c -lm -lEGL -lGLESv2     (run with BV_SHADER_FILE=<ops>/bv_raymarch.frag)
 * Optional <desk_dir>/shapes.txt (2026-12-30, halo-ez circuits): extra shapes, colours 0..255. BOX x0 y0 z0 x1 y1 z1 r g b | ROD ax ay az bx by bz radius r g b | CYL x z y0 y1 radius r g b | PRISM y0 y1 r g b n x1 z1 ... (n <= 8, convex). No file = the picture is as before.
 * Usage: bv_gpu_desk_render <desk_dir> <out.raw> [yaw_deg [pitch_deg [dist]]]      yaw 0 = the camera stands on the row-0 side looking along +row (row 0 is the bottom of the picture); defaults 35 / -40 / 15.
 * Prints `RENDER <w>x<h> cols=<w>x<h> tallest=<levels> actors=<n> sky_px=<n> solid_px=<n>`. The raw file is 640x400 RGBA (raw_to_png <raw> <png> --size 640x400). Exit 0 ok, 2 no GL or a bad desk. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bv_gpu_raymarch.h"
#define OW 640
#define OH 400
#define MAXC 64
static unsigned char out[OW * OH * 4];
static unsigned short cells[MAXC * MAXC * 2];
static unsigned char glyph[MAXC * MAXC], zh[128], grid[MAXC * MAXC * 20];
static BvGpuScene sc;
/* the picture of a map event as a model (opaque pixels, 8 voxels deep, as the engine builds it); -1 = none */
static int frame_model(const char *desk, const char *key) {
    char walk[2048], p[2400]; unsigned char fr[32 * 32 * 4]; snprintf(walk, sizeof walk, "%s", desk);
    size_t n = strlen(walk); while (n > 1 && walk[n - 1] == '/') walk[--n] = 0;
    for (int up = 0; up < 16; up++) {
        char *sl = strrchr(walk, '/'); if (sl) *sl = 0; else if (strcmp(walk, ".")) snprintf(walk, sizeof walk, "."); else break;
        snprintf(p, sizeof p, "%s/#.NNEST_ASSETS/tsots-characters/frames/%s.rgba", walk, key);
        FILE *f = fopen(p, "rb"); if (!f) continue;
        size_t len = fread(fr, 1, sizeof fr, f); fclose(f);
        if (len == sizeof fr && sc.model_n < BV_GPU_MAX_MODEL) {      /* a 32x32 picture (emoji): the model the board engine extrudes, 32x32x6 */
            int m = sc.model_n++; sc.model_dim[m][0] = 32; sc.model_dim[m][1] = 32; sc.model_dim[m][2] = 6;
            for (int py = 0; py < 32; py++) for (int px = 0; px < 32; px++) { const unsigned char *s = fr + (py * 32 + px) * 4; if (s[3] < 96) continue;
                for (int z = 0; z < 6; z++) { unsigned char *v = sc.model_vox[m] + ((z * BV_GPU_MDL_DIM + 31 - py) * BV_GPU_MDL_DIM + px) * 4; v[0] = s[0]; v[1] = s[1]; v[2] = s[2]; v[3] = 255; } }
            return m; }
        int got = len == 16 * 24 * 4;
        if (!got || sc.model_n >= BV_GPU_MAX_MODEL) return -1;
        int m = sc.model_n++; sc.model_dim[m][0] = 16; sc.model_dim[m][1] = 24; sc.model_dim[m][2] = 8;
        for (int py = 0; py < 24; py++) for (int px = 0; px < 16; px++) { const unsigned char *s = fr + (py * 16 + px) * 4; if (s[3] < 16) continue;
            for (int z = 0; z < 8; z++) { unsigned char *v = sc.model_vox[m] + ((z * BV_GPU_MDL_DIM + 23 - py) * BV_GPU_MDL_DIM + px) * 4; v[0] = s[0]; v[1] = s[1]; v[2] = s[2]; v[3] = 255; } }
        return m;
    }
    return -1;
}
static void cross(const double *a, const double *b, double *c) { c[0] = a[1] * b[2] - a[2] * b[1]; c[1] = a[2] * b[0] - a[0] * b[2]; c[2] = a[0] * b[1] - a[1] * b[0]; }
static void norm(double *a) { double l = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); if (l > 0) { a[0] /= l; a[1] /= l; a[2] /= l; } }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: bv_gpu_desk_render <desk_dir> <out.raw> [yaw [pitch [dist]]]\n"); return 2; }
    double yaw = argc > 3 ? atof(argv[3]) : 35, pitch = argc > 4 ? atof(argv[4]) : -40, dist = argc > 5 ? atof(argv[5]) : 15;
    char p[2048], ln[8192]; int W = 0, H = 0, px = 24, cols = 16, row = -1; FILE *f;
    snprintf(p, sizeof p, "%s/cells.txt", argv[1]); if (!(f = fopen(p, "r"))) { fprintf(stderr, "no cells.txt\n"); return 2; }
    while (fgets(ln, sizeof ln, f)) { if (!strncmp(ln, "width=", 6)) W = atoi(ln + 6); else if (!strncmp(ln, "height=", 7)) H = atoi(ln + 7); else if (!strncmp(ln, "tile_px=", 8)) px = atoi(ln + 8); else if (!strncmp(ln, "atlas_cols=", 11)) cols = atoi(ln + 11);
        else if (!strncmp(ln, "cells", 5)) row = 0; else if (row >= 0 && row < H && W <= MAXC && H <= MAXC) { char *q = ln; for (int x = 0; x < W; x++) { char *e; long fl = strtol(q, &e, 10); if (e == q || *e != ',') break; q = e + 1; long wl = strtol(q, &e, 10); q = e; cells[(row * W + x) * 2] = (unsigned short)fl; cells[(row * W + x) * 2 + 1] = (unsigned short)wl; } row++; } }
    fclose(f); if (W < 1 || H < 1 || W > MAXC || H > MAXC || row != H) { fprintf(stderr, "bad cells.txt\n"); return 2; }
    snprintf(p, sizeof p, "%s/map.txt", argv[1]); if ((f = fopen(p, "r"))) { for (int r = 0; r < H && fgets(ln, sizeof ln, f); r++) for (int x = 0; x < W && ln[x] && ln[x] != '\n'; x++) glyph[r * W + x] = (unsigned char)ln[x]; fclose(f); }
    snprintf(p, sizeof p, "%s/extrusion.pdl", argv[1]); if ((f = fopen(p, "r"))) { while (fgets(ln, sizeof ln, f)) { if (strstr(ln, "DEPTH") || !strstr(ln, "EXTRUDE")) continue; char *b = strchr(ln, '|'); if (!b) continue; b++; while (*b == ' ') b++; char g = *b, *b2 = strchr(b, '|'); if (b2 && g > 32 && g < 127) { int hv = atoi(b2 + 1); if (hv > 0 && hv <= 64) zh[(unsigned char)g] = (unsigned char)hv; } } fclose(f); }
    static unsigned char atlas[2000000]; snprintf(p, sizeof p, "%s/cells.rgba", argv[1]); if (!(f = fopen(p, "rb"))) { fprintf(stderr, "no cells.rgba\n"); return 2; } size_t asz = fread(atlas, 1, sizeof atlas, f); fclose(f); int aw = cols * px; if (!asz || asz % ((size_t)aw * 4)) { fprintf(stderr, "bad atlas\n"); return 2; }
    int tall = 1; for (int i = 0; i < W * H; i++) { int h = (glyph[i] < 128 && zh[glyph[i]] > 1) ? zh[glyph[i]] : 1; if (h == 1 && cells[i * 2 + 1]) h = 3; if (h > tall) tall = h; }
    int ZC = tall + 2; if ((size_t)W * H * ZC > sizeof grid) { fprintf(stderr, "too tall\n"); return 2; }
    for (int i = 0; i < W * H; i++) { int h = (glyph[i] < 128 && zh[glyph[i]] > 1) ? zh[glyph[i]] : 1; if (h == 1 && cells[i * 2 + 1]) h = 3; for (int l = 0; l < h; l++) grid[i + l * W * H] = 1; }
    bv_gpu_set_persistent(1); memset(&sc, 0, sizeof sc); sc.w = OW; sc.h = OH; sc.focal = (OH / 2.0f) / 0.8391f; sc.board_w = W; sc.board_h = H; sc.z_count = ZC; sc.grid = grid;
    sc.legend_n = 1; sc.legend_glyph[0] = 1; sc.legend_rgb[0][0] = sc.legend_rgb[0][1] = sc.legend_rgb[0][2] = 0.5f;
    sc.maker = 1; sc.maker_id = 1; sc.zoff = 0; sc.rock = 0; sc.atlas = atlas; sc.atlas_w = aw; sc.atlas_h = (int)(asz / ((size_t)aw * 4)); sc.atlas_cols = cols; sc.tile_px = px; sc.cells = cells; sc.cells_w = W; sc.cells_h = H;
    sc.light_level = 1.0f; sc.sky[0] = 26 / 255.0f; sc.sky[1] = 26 / 255.0f; sc.sky[2] = 51 / 255.0f;
    snprintf(p, sizeof p, "%s/shapes.txt", argv[1]);
    if ((f = fopen(p, "r"))) { while (fgets(ln, sizeof ln, f)) { float v[10]; unsigned r, g, b; BvGpuGeo *ge = sc.geo_n < BV_GPU_MAX_GEO ? &sc.geo[sc.geo_n] : NULL;
        if (sscanf(ln, "BOX %f %f %f %f %f %f %u %u %u", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &r, &g, &b) == 9) { if (sc.box_n < BV_GPU_MAX_BOX) { BvGpuBox *bx = &sc.box[sc.box_n++]; bx->min_x = v[0]; bx->min_y = v[1]; bx->min_z = v[2]; bx->max_x = v[3]; bx->max_y = v[4]; bx->max_z = v[5]; bx->r = r / 255.0f; bx->g = g / 255.0f; bx->b = b / 255.0f; bx->model = -1; } }
        else if (ge && sscanf(ln, "ROD %f %f %f %f %f %f %f %u %u %u", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &r, &g, &b) == 10) { ge->kind = 2; for (int k = 0; k < 3; k++) { ge->a[k] = v[k]; ge->b[k] = v[3 + k]; } ge->rad = v[6]; ge->rgb[0] = r / 255.0f; ge->rgb[1] = g / 255.0f; ge->rgb[2] = b / 255.0f; sc.geo_n++; }
        else if (ge && sscanf(ln, "CYL %f %f %f %f %f %u %u %u", &v[0], &v[1], &v[2], &v[3], &v[4], &r, &g, &b) == 8) { ge->kind = 1; ge->a[0] = v[0]; ge->a[2] = v[1]; ge->y0 = v[2]; ge->y1 = v[3]; ge->rad = v[4]; ge->rgb[0] = r / 255.0f; ge->rgb[1] = g / 255.0f; ge->rgb[2] = b / 255.0f; sc.geo_n++; }
        else if (ge && !strncmp(ln, "PRISM ", 6)) { int n = 0, at = 0, used = 0; if (sscanf(ln + 6, "%f %f %u %u %u %d%n", &v[0], &v[1], &r, &g, &b, &n, &at) == 6 && n >= 3 && n <= 8) { const char *q = ln + 6 + at; int got = 0; while (got < n && sscanf(q, "%f %f%n", &ge->vx[got], &ge->vz[got], &used) == 2) { q += used; got++; } if (got == n) { ge->kind = 0; ge->n = n; ge->y0 = v[0]; ge->y1 = v[1]; ge->rgb[0] = r / 255.0f; ge->rgb[1] = g / 255.0f; ge->rgb[2] = b / 255.0f; sc.geo_n++; } } }
    } fclose(f); }
    int na = 0; snprintf(p, sizeof p, "%s/events.txt", argv[1]);
    if ((f = fopen(p, "r"))) { while (fgets(ln, sizeof ln, f) && sc.box_n + 2 <= BV_GPU_MAX_BOX) { int x, z, r, g, b, index, dir, pat; char name[40], key[96]; float fx, fz, yaw, fy;
        int got = sscanf(ln, "%d %d %d %d %d %39s %d %d %d %f %f %f %f", &x, &z, &r, &g, &b, name, &index, &dir, &pat, &fx, &fz, &yaw, &fy);
        if (got >= 5 && x >= 0 && z >= 0 && x < W && z < H) { int i = z * W + x, h = (glyph[i] < 128 && zh[glyph[i]] > 1) ? zh[glyph[i]] : 1, m = -1;
            if (got == 13 && !strchr(name, '/')) { snprintf(key, sizeof key, "%s_%d_%d_%d", name, index, dir, pat); m = frame_model(argv[1], key); }
            if (m >= 0 && fy > 0) { BvGpuBox *sh = &sc.box[sc.box_n++]; sh->min_x = x + fx + 0.2f; sh->max_x = x + fx + 0.8f; sh->min_z = z + fz + 0.2f; sh->max_z = z + fz + 0.8f; sh->min_y = (float)h; sh->max_y = h + 0.04f; sh->r = sh->g = sh->b = 0.08f; sh->model = -1; }
            BvGpuBox *bx = &sc.box[sc.box_n++];
            if (m >= 0 && sc.model_dim[m][0] == 32) { bx->min_x = x + fx; bx->max_x = x + fx + 1.0f; bx->min_z = z + fz + 0.32f; bx->max_z = z + fz + 0.68f; bx->min_y = h + fy; bx->max_y = h + 1.0f + fy; }
            else if (m >= 0) { bx->min_x = x + fx + 0.15f; bx->max_x = x + fx + 0.85f; bx->min_z = z + fz + 0.15f; bx->max_z = z + fz + 0.85f; bx->min_y = h + fy; bx->max_y = h + 1.6f + fy; }
            else { bx->min_x = x + 0.25f; bx->max_x = x + 0.75f; bx->min_z = z + 0.25f; bx->max_z = z + 0.75f; bx->min_y = (float)h; bx->max_y = h + 1.7f; }
            bx->r = r / 255.0f; bx->g = g / 255.0f; bx->b = b / 255.0f; bx->model = m; na++; } } fclose(f); }
    double cy = tall / 2.0, T[3] = { W / 2.0, cy, H / 2.0 }, ya = yaw * M_PI / 180, pi = pitch * M_PI / 180, fwd[3] = { sin(ya) * cos(pi), sin(pi), cos(ya) * cos(pi) }, up0[3] = { 0, 1, 0 }, rt[3], up[3];
    norm(fwd); cross(up0, fwd, rt); norm(rt); cross(fwd, rt, up);
    for (int k = 0; k < 3; k++) { sc.eye[k] = (float)(T[k] - fwd[k] * dist); sc.fwd[k] = (float)fwd[k]; sc.right[k] = (float)rt[k]; sc.up[k] = (float)up[k]; }
    { const char *e = getenv("DESK_EYE"); double ex, ey, ez, eyaw, epit;      /* 2026-12-30: "x y z yaw pitch" = an exact eye (first person, third person ...) instead of the orbit */
      if (e && sscanf(e, "%lf %lf %lf %lf %lf", &ex, &ey, &ez, &eyaw, &epit) == 5) {
          double a = eyaw * M_PI / 180, b = epit * M_PI / 180, v[3] = { sin(a) * cos(b), sin(b), cos(a) * cos(b) }, r2[3], u2[3]; norm(v); cross(up0, v, r2); norm(r2); cross(v, r2, u2);
          sc.eye[0] = (float)ex; sc.eye[1] = (float)ey; sc.eye[2] = (float)ez; for (int k = 0; k < 3; k++) { sc.fwd[k] = (float)v[k]; sc.right[k] = (float)r2[k]; sc.up[k] = (float)u2[k]; } } }
    if (bv_gpu_raymarch(&sc, out)) { fprintf(stderr, "no GL\n"); return 2; }
    int sky = 0, sol = 0; for (int i = 0; i < OW * OH; i++) { const unsigned char *q = out + i * 4; if (abs(q[0] - 26) < 4 && abs(q[1] - 26) < 4 && abs(q[2] - 51) < 5) sky++; else sol++; }
    f = fopen(argv[2], "wb"); if (!f) return 2; fwrite(out, 1, sizeof out, f); fclose(f);
    printf("RENDER %dx%d cols=%dx%d tallest=%d actors=%d sky_px=%d solid_px=%d\n", OW, OH, W, H, tall, na, sky, sol); return 0;
}
