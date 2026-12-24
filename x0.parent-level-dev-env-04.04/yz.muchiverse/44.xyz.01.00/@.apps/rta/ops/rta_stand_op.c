/* rta_stand_op — turn a Battery city grid into a desk the board can stand up.
 * Glyphs are rta_city_op's ".KPRSWiB" (grass, park, path, road, beach,
 * water, pier, building). North row is file row 0. Building cells are
 * map glyph B with extrusion 3. Every other glyph stays height 1.
 * The atlas is eight 48 px samples. No map picture is written.
 *   rta_stand_op <tileset_dir> <grid.txt> <desk_dir>
 * Prints: w h buildings road_x road_y
 * road_x road_y is a road cell in the south third, or -1 -1.
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o rta_stand_op.+x rta_stand_op.c -lpng -lz
 */
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define T 48
#define MAXW 220
#define MAXH 300

typedef struct { int w, h; unsigned char *px; } Img;

static int load_png(const char *path, Img *im) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return -1;
    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png ? png_create_info_struct(png) : NULL;
    if (!png || !info || setjmp(png_jmpbuf(png))) { if (fp) fclose(fp); return -1; }
    png_init_io(png, fp);
    png_read_info(png, info);
    im->w = (int)png_get_image_width(png, info);
    im->h = (int)png_get_image_height(png, info);
    png_byte color = png_get_color_type(png, info);
    if (color == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
    if (color == PNG_COLOR_TYPE_GRAY || color == PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(png);
    if (!(color & PNG_COLOR_MASK_ALPHA)) png_set_add_alpha(png, 255, PNG_FILLER_AFTER);
    png_read_update_info(png, info);
    im->px = malloc((size_t)im->w * im->h * 4);
    png_bytep rows[im->h];
    for (int y = 0; y < im->h; y++) rows[y] = im->px + (size_t)y * im->w * 4;
    png_read_image(png, rows);
    png_destroy_read_struct(&png, &info, NULL);
    fclose(fp);
    return im->px ? 0 : -1;
}

static void blit(const Img *src, int sx, int sy, Img *dst, int dx, int dy) {
    for (int y = 0; y < T; y++) {
        if (sy + y >= src->h || dy + y >= dst->h) continue;
        for (int x = 0; x < T; x++) {
            if (sx + x >= src->w || dx + x >= dst->w) continue;
            memcpy(dst->px + ((size_t)(dy + y) * dst->w + (dx + x)) * 4,
                   src->px + ((size_t)(sy + y) * src->w + (sx + x)) * 4, 4);
        }
    }
}

/* FACADE TILES (2026-12-24, human-scale slices): four procedural wall textures painted into atlas slots 9..12, deterministic (a hash of x, y, slot; no random, no files). kind 0 brick, 1 stone blocks, 2 concrete panels, 3 glass curtain wall. Used as the WALL tile of a building cell by its height class (see wall_slot_for). */
static int g_city_tiles;   /* set when height classes are used: roads and open ground get their own tiles (13 asphalt, 14 pavement) */
static void paint_tile(Img *a, int slot, int kind) {
    for (int y = 0; y < T; y++) for (int x = 0; x < T; x++) {
        unsigned hsh = (unsigned)(x * 73856093u) ^ (unsigned)(y * 19349663u) ^ (unsigned)(slot * 83492791u); hsh ^= hsh >> 13; hsh *= 0x5bd1e995u; hsh ^= hsh >> 15;
        int n = (int)(hsh % 17) - 8, r, g, b;
        if (kind == 0) { int row = y / 6, off = (row & 1) ? 6 : 0; int mortar = (y % 6 == 0) || ((x + off) % 12 == 0); if (mortar) { r = 150; g = 140; b = 128; } else { r = 150 + n; g = 70 + n / 2; b = 55 + n / 2; } }
        else if (kind == 1) { int row = y / 12, off = (row & 1) ? 12 : 0; int joint = (y % 12 == 0) || ((x + off) % 24 == 0); if (joint) { r = 120; g = 112; b = 98; } else { r = 205 + n; g = 193 + n; b = 168 + n; } }
        else if (kind == 2) { int joint = (x % 24 == 0) || (y % 24 == 0); if (joint) { r = 96; g = 98; b = 101; } else { r = 150 + n / 2; g = 152 + n / 2; b = 155 + n / 2; } }
        else if (kind == 4) { r = 62 + n / 4; g = 63 + n / 4; b = 66 + n / 4; }   /* plain asphalt: smooth, no speckle (the old lane dots are gone) */
        else if (kind == 7 || kind == 8) { int a = kind == 7 ? x : y; int band = (a >= 19 && a <= 21) || (a >= 26 && a <= 28); if (band) { r = 214; g = 176; b = 40; } else { r = 62 + n / 4; g = 63 + n / 4; b = 66 + n / 4; } }   /* continuous double-yellow centre band, vertical (7) or horizontal (8) street */
        else if (kind == 6) { int seam = (x % 24 == 0) || (y % 24 == 0); int gr = (hsh >> 5) % 5 == 0; if (seam) { r = 52; g = 52; b = 55; } else if (gr) { r = 118 + n; g = 116 + n; b = 112 + n; } else { r = 84 + n / 2; g = 84 + n / 2; b = 88 + n / 2; } }   /* flat roof: dark gravel with light stones and seams */
        else if (kind == 5) { int joint = (x % 16 == 0) || (y % 16 == 0); if (joint) { r = 150; g = 148; b = 142; } else { r = 188 + n / 2; g = 185 + n / 2; b = 176 + n / 2; } }
        else { int mull = (x % 12 == 0); int span = (y % 24 < 3); if (mull) { r = 40; g = 50; b = 60; } else if (span) { r = 58; g = 68; b = 80; } else { r = 78 + n / 2; g = 112 + n / 2; b = 146 + n / 2; } }
        unsigned char *p = a->px + ((size_t)y * a->w + (size_t)slot * T + x) * 4; p[0] = (unsigned char)r; p[1] = (unsigned char)g; p[2] = (unsigned char)b; p[3] = 255;
    }
}
/* wall tile slot for a building of height v metres: low = brick (9), up to 40 m stone (10), up to 80 m concrete panels (11), taller = glass curtain wall (12) */
static int wall_slot_for(int v) { return v <= 15 ? 9 : v <= 40 ? 10 : v <= 80 ? 11 : 12; }

/* City glyph -> atlas slot 1..8 and a height glyph. B is the only tall one. */
static int slot_of(char g) {
    if (g >= 'a' && g <= 'w' && g != 'i') return g_city_tiles ? 15 : 8;   /* height-class letters (a..w without i, the pier glyph) are buildings */
    switch (g) {
    case 'K': return 2;
    case 'P': return g_city_tiles ? 14 : 3;
    case 'R': return g_city_tiles ? 13 : 4;
    case 'V': return g_city_tiles ? 3 : 1;
    case 'H': return g_city_tiles ? 5 : 1;
    case 'S': return 5;
    case 'W': return 6;
    case 'i': return 7;
    case 'B': return 8;
    default: return (g_city_tiles && g == '.') ? 14 : 1;
    }
}

int main(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        fprintf(stderr, "usage: rta_stand_op <tileset_dir> <grid.txt> <desk_dir> [grid.txt.hgt]\n");
        return 2;
    }
    char path[512];
    Img a1, a2, b;
    snprintf(path, sizeof path, "%s/World_A1.png", argv[1]); if (load_png(path, &a1)) return 3;
    snprintf(path, sizeof path, "%s/World_A2.png", argv[1]); if (load_png(path, &a2)) return 3;
    snprintf(path, sizeof path, "%s/World_B.png", argv[1]); if (load_png(path, &b)) return 3;

    FILE *gf = fopen(argv[2], "r");
    if (!gf) return 4;
    char row[MAXW + 8];
    static char grid[MAXH][MAXW];
    int w = 0, h = 0;
    while (fgets(row, sizeof row, gf)) {
        if (row[0] == '#' || row[0] == '\n') continue;
        int n = (int)strcspn(row, "\r\n");
        if (n < 1 || n > MAXW || h >= MAXH) { fclose(gf); return 4; }
        memcpy(grid[h], row, (size_t)n);
        if (w == 0) w = n;
        if (n != w) { fclose(gf); return 4; }
        h++;
    }
    fclose(gf);
    if (w < 1 || h < 1) return 4;
    /* HEIGHT CLASSES (2026-12-24, human-scale slices, 1 block = 1 m): with a 4th argument (the <grid>.hgt rta_city_op writes from a HEIGHTS row) every building cell B becomes a letter a..v, one per height class below (nearest class, metres = blocks), and extrusion.pdl gets an EXTRUDE row per class. A building cell with no measured height (0) gets 12 m (4 storeys), a stated default, not a measurement. No 4th argument: unchanged (B = 3). */
    static const int HCL[22] = { 3, 6, 9, 12, 15, 18, 21, 24, 27, 30, 36, 42, 48, 54, 60, 70, 80, 90, 100, 110, 120, 130 };
    int use_hgt = 0;
    if (argc == 5) {
        FILE *hf = fopen(argv[4], "r"); if (!hf) return 4; use_hgt = 1;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int v = 0; if (fscanf(hf, "%d", &v) != 1) v = 0;
            if (grid[y][x] != 'B') continue;
            if (v <= 0) v = 12;
            int best = 0; for (int c = 1; c < 22; c++) if (abs(HCL[c] - v) < abs(HCL[best] - v)) best = c;
            grid[y][x] = "abcdefghjklmnopqrstuvw"[best];
        }
        fclose(hf);
    }

    mkdir(argv[3], 0755);
    Img atlas = { 16 * T, T, calloc((size_t)16 * T * T, 4) };
    if (!atlas.px) return 5;
    blit(&a2, 2 * T, 0 * T, &atlas, 1 * T, 0);
    blit(&a2, 2 * T, 0 * T, &atlas, 2 * T, 0);
    blit(&a2, 10 * T, 6 * T, &atlas, 3 * T, 0);
    blit(&a2, 4 * T, 6 * T, &atlas, 4 * T, 0);
    blit(&a2, 0 * T, 6 * T, &atlas, 5 * T, 0);
    blit(&a1, 0 * T, 0 * T, &atlas, 6 * T, 0);
    blit(&b, 2 * T, 0 * T, &atlas, 7 * T, 0);
    blit(&b, 4 * T, 5 * T, &atlas, 8 * T, 0);
    if (use_hgt) { for (int k = 0; k < 7; k++) paint_tile(&atlas, 9 + k, k); paint_tile(&atlas, 3, 7); paint_tile(&atlas, 5, 8); g_city_tiles = 1; }   /* centre bands reuse the slots of the path (3) and beach (5) tiles, unused in a city slice */

    snprintf(path, sizeof path, "%s/cells.rgba", argv[3]);
    FILE *rf = fopen(path, "wb");
    if (!rf) return 6;
    fwrite(atlas.px, 1, (size_t)atlas.w * atlas.h * 4, rf);
    fclose(rf);

    snprintf(path, sizeof path, "%s/cells.txt", argv[3]);
    FILE *cf = fopen(path, "w");
    if (!cf) return 6;
    fprintf(cf, "width=%d\nheight=%d\ntile_px=%d\natlas_cols=16\natlas_tiles=%d\ncells\n", w, h, T, use_hgt ? 16 : 9);
    int nb = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int slot = slot_of(grid[y][x]);
            if (grid[y][x] == 'B' || (grid[y][x] >= 'a' && grid[y][x] <= 'w' && grid[y][x] != 'i')) nb++;
            int wallt = 0; { const char *cl = (use_hgt && grid[y][x] >= 'a' && grid[y][x] != 'i') ? strchr("abcdefghjklmnopqrstuvw", grid[y][x]) : NULL; if (cl && *cl) wallt = wall_slot_for(HCL[cl - "abcdefghjklmnopqrstuvw"]); }
            fprintf(cf, "%s%d,%d", x ? " " : "", slot, wallt);
        }
        fprintf(cf, "\n");
    }
    fclose(cf);

    snprintf(path, sizeof path, "%s/map.txt", argv[3]);
    FILE *mf = fopen(path, "w");
    if (!mf) return 6;
    for (int y = 0; y < h; y++) {
        fwrite(grid[y], 1, (size_t)w, mf);
        fputc('\n', mf);
    }
    fclose(mf);

    snprintf(path, sizeof path, "%s/extrusion.pdl", argv[3]);
    FILE *ef = fopen(path, "w");
    if (!ef) return 6;
    fprintf(ef, "EXTRUDE | . | 1\nEXTRUDE | K | 1\nEXTRUDE | P | 1\nEXTRUDE | R | 1\n"
                "EXTRUDE | S | 1\nEXTRUDE | W | 1\nEXTRUDE | i | 1\nEXTRUDE | B | 3\n");
    if (use_hgt) fprintf(ef, "EXTRUDE | V | 1\nEXTRUDE | H | 1\n");
    if (use_hgt) for (int c = 0; c < 22; c++) fprintf(ef, "EXTRUDE | %c | %d\n", "abcdefghjklmnopqrstuvw"[c], HCL[c]);
    fclose(ef);

    snprintf(path, sizeof path, "%s/events.txt", argv[3]);
    FILE *ev = fopen(path, "w");
    if (ev) fclose(ev);
    snprintf(path, sizeof path, "%s/cells.marker", argv[3]);
    FILE *mk = fopen(path, "ab");
    if (mk) { fputc('x', mk); fclose(mk); }

    int rx = -1, ry = -1, anyx = -1, anyy = -1;
    for (int y = h - 1; y >= 0 && rx < 0; y--) {
        for (int x = 0; x < w; x++) {
            if (grid[y][x] != 'R') continue;
            if (anyx < 0) { anyx = x; anyy = y; }
            int near = 0;
            for (int dy = -2; dy <= 2 && !near; dy++)
                for (int dx = -2; dx <= 2; dx++) {
                    int yy = y + dy, xx = x + dx;
                    if (yy >= 0 && yy < h && xx >= 0 && xx < w && grid[yy][xx] == 'B') near = 1;
                }
            if (near) { rx = x; ry = y; break; }
        }
    }
    if (rx < 0) { rx = anyx; ry = anyy; }
    printf("w=%d h=%d buildings=%d road_x=%d road_y=%d\n", w, h, nb, rx, ry);
    return nb > 0 ? 0 : 8;
}
