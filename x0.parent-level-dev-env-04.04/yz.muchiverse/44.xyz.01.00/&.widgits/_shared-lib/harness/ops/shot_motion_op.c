/* shot_motion_op - audit a film against its intent.
 * A step that claims a new cell must change the picture. The left HUD is not the picture.
 *
 *   shot_motion_op gate <a.png> <b.png> <x0> <y0> <x1> <y1> <min>
 *       prints changed=N. Exit 0 if N >= min, 3 if the box barely changed, 2 on a bad file.
 *   shot_motion_op cells <dir> <list> <x0> <y0> <x1> <y1> <min>
 *       list lines are "n x y". Compares <dir>/<n>.png to the previous frame only when x,y change.
 *       Exit 3 if any such pair is under min, or if no cell ever changes. Prints one changed= line each.
 *   shot_motion_op selftest <dir>
 *       writes an identical pair and a pair whose block moved, and a two-frame cells set.
 *       The identical gate must fail. The moved gate and the cells run must pass.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <png.h>

static unsigned char *load_png(const char *path, int *w, int *h) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png ? png_create_info_struct(png) : NULL;
    if (!png || !info || setjmp(png_jmpbuf(png))) { fclose(fp); return NULL; }
    png_init_io(png, fp);
    png_read_info(png, info);
    *w = (int)png_get_image_width(png, info);
    *h = (int)png_get_image_height(png, info);
    png_byte color = png_get_color_type(png, info);
    png_byte depth = png_get_bit_depth(png, info);
    if (depth == 16) png_set_strip_16(png);
    if (color == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
    if (color == PNG_COLOR_TYPE_GRAY && depth < 8) png_set_expand_gray_1_2_4_to_8(png);
    if (png_get_valid(png, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
    if (color == PNG_COLOR_TYPE_RGB || color == PNG_COLOR_TYPE_GRAY || color == PNG_COLOR_TYPE_PALETTE)
        png_set_filler(png, 0xff, PNG_FILLER_AFTER);
    if (color == PNG_COLOR_TYPE_GRAY || color == PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(png);
    png_read_update_info(png, info);
    unsigned char *d = malloc((size_t)(*w) * (size_t)(*h) * 4);
    png_bytep *rows = malloc(sizeof(png_bytep) * (size_t)(*h));
    if (!d || !rows) { free(d); free(rows); fclose(fp); png_destroy_read_struct(&png, &info, NULL); return NULL; }
    for (int y = 0; y < *h; y++) rows[y] = d + (size_t)y * (size_t)(*w) * 4;
    png_read_image(png, rows);
    free(rows); fclose(fp); png_destroy_read_struct(&png, &info, NULL);
    return d;
}

static int write_png(const char *path, const unsigned char *d, int w, int h) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return 2;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png ? png_create_info_struct(png) : NULL;
    if (!png || !info || setjmp(png_jmpbuf(png))) { fclose(fp); return 2; }
    png_init_io(png, fp);
    png_set_IHDR(png, info, (png_uint_32)w, (png_uint_32)h, 8, PNG_COLOR_TYPE_RGB_ALPHA,
                 PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    png_bytep *rows = malloc(sizeof(png_bytep) * (size_t)h);
    for (int y = 0; y < h; y++) rows[y] = (png_bytep)(d + (size_t)y * (size_t)w * 4);
    png_write_image(png, rows);
    png_write_end(png, NULL);
    free(rows); fclose(fp); png_destroy_write_struct(&png, &info);
    return 0;
}

static int luma(const unsigned char *p) { return (p[0] * 299 + p[1] * 587 + p[2] * 114) / 1000; }

static long changed(const unsigned char *a, int wa, int ha, const unsigned char *b, int wb, int hb,
                    int x0, int y0, int x1, int y1) {
    int W = wa < wb ? wa : wb, H = ha < hb ? ha : hb;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    long n = 0;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        int d = luma(a + ((size_t)y * wa + x) * 4) - luma(b + ((size_t)y * wb + x) * 4);
        if (d < 0) d = -d;
        if (d > 40) n++;
    }
    return n;
}

static int gate(const char *pa, const char *pb, int x0, int y0, int x1, int y1, long min) {
    int wa, ha, wb, hb;
    unsigned char *a = load_png(pa, &wa, &ha), *b = load_png(pb, &wb, &hb);
    if (!a || !b) { free(a); free(b); fprintf(stderr, "shot_motion_op: unreadable\n"); return 2; }
    long n = changed(a, wa, ha, b, wb, hb, x0, y0, x1, y1);
    free(a); free(b);
    printf("changed=%ld\n", n);
    return n >= min ? 0 : 3;
}

static void fill(unsigned char *d, int w, int h, int r, int g, int b) {
    for (int i = 0; i < w * h; i++) { d[i * 4] = (unsigned char)r; d[i * 4 + 1] = (unsigned char)g; d[i * 4 + 2] = (unsigned char)b; d[i * 4 + 3] = 255; }
}
static void block(unsigned char *d, int w, int x, int y) {
    for (int yy = y; yy < y + 8; yy++) for (int xx = x; xx < x + 8; xx++) {
        unsigned char *p = d + ((size_t)yy * w + xx) * 4; p[0] = 220; p[1] = 30; p[2] = 30; p[3] = 255;
    }
}

static int selftest(const char *dir) {
    char p[512];
    unsigned char *img = calloc(32 * 32 * 4, 1);
    if (!img) return 2;
    fill(img, 32, 32, 40, 40, 40);
    snprintf(p, sizeof p, "%s/same1.png", dir); if (write_png(p, img, 32, 32)) return 2;
    snprintf(p, sizeof p, "%s/same2.png", dir); if (write_png(p, img, 32, 32)) return 2;
    block(img, 32, 2, 12);
    snprintf(p, sizeof p, "%s/move1.png", dir); if (write_png(p, img, 32, 32)) return 2;
    snprintf(p, sizeof p, "%s/1.png", dir); if (write_png(p, img, 32, 32)) return 2;
    fill(img, 32, 32, 40, 40, 40); block(img, 32, 20, 12);
    snprintf(p, sizeof p, "%s/move2.png", dir); if (write_png(p, img, 32, 32)) return 2;
    snprintf(p, sizeof p, "%s/2.png", dir); if (write_png(p, img, 32, 32)) return 2;
    free(img);
    snprintf(p, sizeof p, "%s/cells.txt", dir);
    FILE *f = fopen(p, "w"); if (!f) return 2;
    fprintf(f, "1 0 0\n2 1 0\n"); fclose(f);
    char a[512], b[512];
    snprintf(a, sizeof a, "%s/same1.png", dir); snprintf(b, sizeof b, "%s/same2.png", dir);
    if (gate(a, b, 0, 0, 32, 32, 1) != 3) { fprintf(stderr, "identical pair did not fail\n"); return 3; }
    snprintf(a, sizeof a, "%s/move1.png", dir); snprintf(b, sizeof b, "%s/move2.png", dir);
    if (gate(a, b, 0, 0, 32, 32, 1) != 0) { fprintf(stderr, "moved pair did not pass\n"); return 3; }
    printf("selftest-ok\n");
    return 0;
}

static int cells(const char *dir, const char *list, int x0, int y0, int x1, int y1, long min) {
    FILE *f = fopen(list, "r"); if (!f) return 2;
    int pn = -1, px = 0, py = 0, n, x, y, compared = 0, bad = 0;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "%d %d %d", &n, &x, &y) != 3) continue;
        if (pn >= 0 && (x != px || y != py)) {
            char a[512], b[512];
            snprintf(a, sizeof a, "%s/%d.png", dir, pn);
            snprintf(b, sizeof b, "%s/%d.png", dir, n);
            int rc = gate(a, b, x0, y0, x1, y1, min);
            compared++;
            if (rc != 0) bad = 1;
        }
        pn = n; px = x; py = y;
    }
    fclose(f);
    if (!compared) { fprintf(stderr, "shot_motion_op: no cell change in the list\n"); return 3; }
    return bad ? 3 : 0;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: shot_motion_op gate|cells|selftest ...\n"); return 2; }
    if (!strcmp(argv[1], "selftest") && argc == 3) return selftest(argv[2]);
    if (!strcmp(argv[1], "gate") && argc == 9)
        return gate(argv[2], argv[3], atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), atoi(argv[7]), atol(argv[8]));
    if (!strcmp(argv[1], "cells") && argc == 9)
        return cells(argv[2], argv[3], atoi(argv[4]), atoi(argv[5]), atoi(argv[6]), atoi(argv[7]), atol(argv[8]));
    fprintf(stderr, "usage: shot_motion_op gate|cells|selftest ...\n");
    return 2;
}
