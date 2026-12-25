/* terrain_skirt.c - SLOPE SKIRTS for terraced voxel hills, a PURE generator (2026-12-24, owner: "fill in pyramids for hills ... users could do this with their voxel levels").
 * A voxel level draws a hill as whole-level terraces (one cube step per level). This block softens every terrace WALL: along the foot of a wall that rises by one level it lays `steps - 1` stacked strips, each 1/steps of a level taller and narrower than the one below, so the wall becomes a small pyramid-like ramp of fine steps (steps 4 = 0.25 level rises) with a colour grain per strip. Hills read as sloped terrain without any engine change: the output is plain geom3d.txt BOX rows.
 * Input: a glyph map (W x H, row = y) and a LEVEL TABLE string: the glyph at index i has level i + 1, every other glyph is level 0 (any book can pass its own letters). A strip is emitted on a cell that is LOWER than its 4-neighbour (by one or more levels; the ramp rises one level); runs of such cells along a wall merge into ONE box, so a hill costs its perimeter, not its area.
 * ts_run(map, W, H, letters, steps, rgb, max_shapes, f, &capped) writes the rows to f and returns the number of shapes (BOX rows) written; capped = 1 when max_shapes stopped it. Rows: GEO | BOX | name | z0 | z1 | yaw 0 | top 1 | side 1 | cx | cy | hx | hz | #rrggbb (cell space: the loader adds 0.5 to cx, cy, so a cell index IS its centre). Heights are levels above the floor top, the same convention as race_trees_op (a cell of level L has its top at z = L).
 * Honest limit: the ramp lies on the LOWER cell only (a car's bilinear ground height spans both cells' centres, so a car can sink up to a quarter level into a strip), and corners overlap (same colour, same heights). */
#ifndef TERRAIN_SKIRT_C
#define TERRAIN_SKIRT_C
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int ts_lv(const char *map, int W, int H, const char *letters, int i, int j) {
    if (i < 0 || j < 0 || i >= W || j >= H) { return 0; }
    const char *p = strchr(letters, map[(size_t)j * W + i]); return (p && map[(size_t)j * W + i]) ? (int)(p - letters) + 1 : 0;
}
static unsigned ts_hash(unsigned a, unsigned b, unsigned c, unsigned d) { unsigned h = 2166136261u; h = (h ^ a) * 16777619u; h = (h ^ b) * 16777619u; h = (h ^ c) * 16777619u; h = (h ^ d) * 16777619u; return h; }
static void ts_col(char *out, const char *rgb, unsigned h) {   /* the grain: +-12 on each channel from a hash of the strip */
    unsigned v = 0; sscanf(rgb[0] == '#' ? rgb + 1 : rgb, "%x", &v); int r = (v >> 16) & 255, g = (v >> 8) & 255, b = v & 255, d = (int)(h % 25u) - 12;
    r += d; g += d + (int)((h >> 8) % 7u) - 3; b += d; r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b; snprintf(out, 8, "#%02x%02x%02x", r, g, b);
}
/* one run: dir 0 N wall above (y-1), 1 S wall below, 2 W wall left, 3 E wall right; run = cells a..b along the wall at line c */
static int ts_emit(FILE *f, int dir, int a, int b, int c, int lv, int steps, const char *rgb, int *n, int max, long *id) {
    for (int s = 1; s < steps; s++) {
        if (*n >= max) { return 1; }
        double w = (double)(steps - s) / steps, z0 = lv + (double)(s - 1) / steps, z1 = lv + (double)s / steps, run = b - a + 1, cx, cy, hx, hz; char col[8];
        if (dir < 2) { cx = (a + b) / 2.0; hx = run / 2.0; hz = w / 2.0; cy = dir == 0 ? c + w / 2.0 - 0.5 : c + 1 - w / 2.0 - 0.5; }
        else { cy = (a + b) / 2.0; hz = run / 2.0; hx = w / 2.0; cx = dir == 2 ? c + w / 2.0 - 0.5 : c + 1 - w / 2.0 - 0.5; }
        ts_col(col, rgb, ts_hash((unsigned)a, (unsigned)c, (unsigned)(dir * 8 + s), (unsigned)lv));
        fprintf(f, "GEO | BOX | skirt%05ld | %.3f | %.3f | 0 | 1 | 1 | %.3f | %.3f | %.3f | %.3f | %s\n", (*id)++, z0, z1, cx, cy, hx, hz, col); (*n)++;
    }
    return 0;
}
/* mask: NULL = every cell, else a W x H array and a strip is laid only on cells where it is non-zero (the caller limits the generator to where players look: a band round a road) */
__attribute__((unused)) static int ts_run(const char *map, int W, int H, const char *letters, int steps, const char *rgb, int max_shapes, FILE *f, int *capped, const unsigned char *mask) {
    int n = 0; long id = 1; *capped = 0; if (steps < 2) { steps = 2; }
    for (int dir = 0; dir < 4 && !*capped; dir++) {
        int dx = dir == 2 ? -1 : dir == 3 ? 1 : 0, dy = dir == 0 ? -1 : dir == 1 ? 1 : 0, lines = dir < 2 ? H : W, len = dir < 2 ? W : H;
        for (int c = 0; c < lines && !*capped; c++) {
            int a = -1, lv0 = 0;
            for (int k = 0; k <= len; k++) {
                int i = dir < 2 ? k : c, j = dir < 2 ? c : k, ok = 0, lv = 0;
                if (k < len) { lv = ts_lv(map, W, H, letters, i, j); ok = ts_lv(map, W, H, letters, i + dx, j + dy) > lv && (!mask || mask[(size_t)j * W + i]); }
                if (a >= 0 && (!ok || lv != lv0)) { if (ts_emit(f, dir, a, k - 1, c, lv0, steps, rgb, &n, max_shapes, &id)) { *capped = 1; break; } a = -1; }
                if (ok && a < 0) { a = k; lv0 = lv; }
            }
        }
    }
    return n;
}
#endif
