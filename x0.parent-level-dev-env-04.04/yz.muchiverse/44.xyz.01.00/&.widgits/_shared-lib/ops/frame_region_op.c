/* frame_region_op - read a board PNG as NUMBERS so a test never depends on a person's eyes (2026-12-07, D225 clouds; the note "quality-control-Dec5": give the agent introspection and receipts, not frames to guess at).
 * Three verbs, all read only, all print ONE line of key=value:
 *   frame_region_op diff  <a.png> <b.png> [roi=x,y,w,h] [ignore=x,y,w,h]... [thresh=N]
 *        pixels whose largest channel difference is over N (default 40), inside roi (default the whole image) and outside every ignore rectangle
 *        -> changed=<n> of=<pixels compared> bbox=x1,y1,x2,y2 (or bbox=none). The ignore rectangles are how you leave out an animated rig or the HUD:
 *        "difference 133" with no location was Asa's head, not the new object.
 *   frame_region_op count <img.png> roi=x,y,w,h pred=<white|rgb:R,G,B,tol|light:min> [ignore=x,y,w,h]...
 *        pixels in the roi that match: white = all channels >= 200 and spread <= 24 (a cloud); rgb = within tol of a colour; light:min = brightest channel >= min
 *        -> count=<n> of=<pixels compared>
 *   frame_region_op info <img.png>  -> size=<w>x<h>
 *   frame_region_op project eye=x,y,z at=x,y,z fov=<vertical degrees> size=<w>x<h> box=x0,y0,z0,x1,y1,z1
 *        where a world box lands on a w x h picture (a pinhole look-at, up = +Y): the rect to look in, so a test counts pixels only where the object must be
 *        flipx=1 mirrors x: the board engine draws +x to the LEFT when looking toward lower rows (measured 2026-12-07: Asa at x 142 appears right of a target at x 147)
 *        -> rect=x,y,w,h visible=1|0 (visible = in front of the camera and overlapping the picture). The engine's own projection is NOT read: calibrate it with a KNOWN-GOOD object first (board_probe_op does).
 * Exit 0 ok, 2 usage, 3 cannot read a PNG, 4 sizes differ (diff). Build: gcc -std=gnu11 -Wall -Wextra -O2 -o +x/frame_region_op.+x frame_region_op.c -lpng -lm */
#include <png.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXR 16
typedef struct { int w, h; unsigned char *px; } Img;   /* RGBA */
typedef struct { int x, y, w, h; } Rect;
static int load_png(const char *path, Img *im) {
    FILE *fp = fopen(path, "rb"); if (!fp) return -1;
    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL); png_infop info = png ? png_create_info_struct(png) : NULL;
    if (!png || !info || setjmp(png_jmpbuf(png))) { fclose(fp); return -1; }
    png_init_io(png, fp); png_read_info(png, info);
    im->w = (int)png_get_image_width(png, info); im->h = (int)png_get_image_height(png, info);
    png_byte ct = png_get_color_type(png, info), bd = png_get_bit_depth(png, info);
    if (bd == 16) { png_set_strip_16(png); }
    if (ct == PNG_COLOR_TYPE_PALETTE) { png_set_palette_to_rgb(png); }
    if (ct == PNG_COLOR_TYPE_GRAY || ct == PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(png);
    if (png_get_valid(png, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
    png_set_filler(png, 0xFF, PNG_FILLER_AFTER); png_read_update_info(png, info);
    im->px = malloc((size_t)im->w * im->h * 4); png_bytep *rows = malloc(sizeof(png_bytep) * (size_t)im->h);
    if (!im->px || !rows) { fclose(fp); return -1; }
    for (int y = 0; y < im->h; y++) rows[y] = im->px + (size_t)y * im->w * 4;
    png_read_image(png, rows); free(rows); png_destroy_read_struct(&png, &info, NULL); fclose(fp); return 0; }
static int parse_rect(const char *s, Rect *r) { return sscanf(s, "%d,%d,%d,%d", &r->x, &r->y, &r->w, &r->h) == 4; }
static int in_rect(const Rect *r, int x, int y) { return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h; }
static int ignored(const Rect *ig, int n, int x, int y) { for (int i = 0; i < n; i++) if (in_rect(&ig[i], x, y)) return 1; return 0; }
static int opt(int argc, char **argv, const char *key, const char **val) { size_t k = strlen(key); for (int i = 0; i < argc; i++) if (!strncmp(argv[i], key, k) && argv[i][k] == '=') { *val = argv[i] + k + 1; return 1; } return 0; }
static int collect(int argc, char **argv, Rect *ig) { int n = 0; for (int i = 0; i < argc; i++) if (!strncmp(argv[i], "ignore=", 7) && n < MAXR && parse_rect(argv[i] + 7, &ig[n])) n++; return n; }
static void clamp_roi(Rect *r, int w, int h) { if (r->x < 0) { r->w += r->x; r->x = 0; } if (r->y < 0) { r->h += r->y; r->y = 0; } if (r->x + r->w > w) r->w = w - r->x; if (r->y + r->h > h) r->h = h - r->y; if (r->w < 0) r->w = 0; if (r->h < 0) r->h = 0; }
static int v_diff(int argc, char **argv) {
    if (argc < 2) return 2; Img a, b; if (load_png(argv[0], &a) || load_png(argv[1], &b)) { fprintf(stderr, "cannot read a png\n"); return 3; } if (a.w != b.w || a.h != b.h) { fprintf(stderr, "sizes differ\n"); return 4; }
    Rect roi = { 0, 0, a.w, a.h }, ig[MAXR]; const char *v; int th = 40; if (opt(argc, argv, "roi", &v)) parse_rect(v, &roi); if (opt(argc, argv, "thresh", &v)) th = atoi(v); int ni = collect(argc, argv, ig); clamp_roi(&roi, a.w, a.h);
    long n = 0, of = 0; int x1 = 1 << 30, y1 = 1 << 30, x2 = -1, y2 = -1;
    for (int y = roi.y; y < roi.y + roi.h; y++) for (int x = roi.x; x < roi.x + roi.w; x++) { if (ignored(ig, ni, x, y)) continue; of++;
        const unsigned char *p = a.px + ((size_t)y * a.w + x) * 4, *q = b.px + ((size_t)y * b.w + x) * 4; int d = 0; for (int c = 0; c < 3; c++) { int e = abs((int)p[c] - (int)q[c]); if (e > d) d = e; }
        if (d > th) { n++; if (x < x1) x1 = x; if (y < y1) y1 = y; if (x > x2) x2 = x; if (y > y2) y2 = y; } }
    if (n) printf("changed=%ld of=%ld bbox=%d,%d,%d,%d\n", n, of, x1, y1, x2, y2); else printf("changed=0 of=%ld bbox=none\n", of); return 0; }
static int v_count(int argc, char **argv) {
    if (argc < 1) return 2; Img a; if (load_png(argv[0], &a)) { fprintf(stderr, "cannot read a png\n"); return 3; }
    Rect roi = { 0, 0, a.w, a.h }, ig[MAXR]; const char *v, *pred = "white"; if (opt(argc, argv, "roi", &v)) parse_rect(v, &roi); if (opt(argc, argv, "pred", &v)) pred = v; int ni = collect(argc, argv, ig); clamp_roi(&roi, a.w, a.h);
    int pr = -1, pg = -1, pb = -1, tol = 0, lmin = -1; if (!strncmp(pred, "rgb:", 4)) { if (sscanf(pred + 4, "%d,%d,%d,%d", &pr, &pg, &pb, &tol) != 4) return 2; } else if (!strncmp(pred, "light:", 6)) lmin = atoi(pred + 6); else if (strcmp(pred, "white")) return 2;
    long n = 0, of = 0;
    for (int y = roi.y; y < roi.y + roi.h; y++) for (int x = roi.x; x < roi.x + roi.w; x++) { if (ignored(ig, ni, x, y)) continue; of++; const unsigned char *p = a.px + ((size_t)y * a.w + x) * 4; int hit;
        if (pr >= 0) hit = abs(p[0] - pr) <= tol && abs(p[1] - pg) <= tol && abs(p[2] - pb) <= tol;
        else if (lmin >= 0) hit = p[0] >= lmin || p[1] >= lmin || p[2] >= lmin;
        else { int mx = p[0] > p[1] ? p[0] : p[1]; if (p[2] > mx) mx = p[2]; int mn = p[0] < p[1] ? p[0] : p[1]; if (p[2] < mn) mn = p[2]; hit = mn >= 200 && mx - mn <= 24; }
        n += hit; }
    printf("count=%ld of=%ld\n", n, of); return 0; }
static int v_project(int argc, char **argv) {
    const char *v; double e[3], t[3], f = 60, b[6]; int W = 0, H = 0, flipx = 0; if (opt(argc, argv, "flipx", &v)) flipx = atoi(v);
    if (!opt(argc, argv, "eye", &v) || sscanf(v, "%lf,%lf,%lf", &e[0], &e[1], &e[2]) != 3) return 2; if (!opt(argc, argv, "at", &v) || sscanf(v, "%lf,%lf,%lf", &t[0], &t[1], &t[2]) != 3) return 2;
    if (opt(argc, argv, "fov", &v)) f = atof(v); if (!opt(argc, argv, "size", &v) || sscanf(v, "%dx%d", &W, &H) != 2) return 2; if (!opt(argc, argv, "box", &v) || sscanf(v, "%lf,%lf,%lf,%lf,%lf,%lf", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6) return 2;
    double fw[3] = { t[0] - e[0], t[1] - e[1], t[2] - e[2] }, fl = sqrt(fw[0] * fw[0] + fw[1] * fw[1] + fw[2] * fw[2]); if (fl < 1e-9) return 2; for (int i = 0; i < 3; i++) fw[i] /= fl;
    double up[3] = { 0, 1, 0 }, rt[3] = { fw[1] * up[2] - fw[2] * up[1], fw[2] * up[0] - fw[0] * up[2], fw[0] * up[1] - fw[1] * up[0] }, rl = sqrt(rt[0] * rt[0] + rt[1] * rt[1] + rt[2] * rt[2]); if (rl < 1e-9) return 2; for (int i = 0; i < 3; i++) rt[i] /= rl;
    double u[3] = { rt[1] * fw[2] - rt[2] * fw[1], rt[2] * fw[0] - rt[0] * fw[2], rt[0] * fw[1] - rt[1] * fw[0] }, th = tan(f * M_PI / 360.0), asp = (double)W / H;
    double minx = 1e18, miny = 1e18, maxx = -1e18, maxy = -1e18; int front = 0;
    for (int c = 0; c < 8; c++) { double p[3] = { (c & 1) ? b[3] : b[0], (c & 2) ? b[4] : b[1], (c & 4) ? b[5] : b[2] }, d[3] = { p[0] - e[0], p[1] - e[1], p[2] - e[2] };
        double z = d[0] * fw[0] + d[1] * fw[1] + d[2] * fw[2], x = d[0] * rt[0] + d[1] * rt[1] + d[2] * rt[2], y = d[0] * u[0] + d[1] * u[1] + d[2] * u[2]; if (z <= 0.05) continue; front++;
        double sx = (x / (z * th * asp) * 0.5 + 0.5) * W; if (flipx) sx = W - sx; double sy = (0.5 - y / (z * th) * 0.5) * H; if (sx < minx) minx = sx; if (sx > maxx) maxx = sx; if (sy < miny) miny = sy; if (sy > maxy) maxy = sy; }
    if (front < 8 && front > 0) { /* partly behind the camera: report the whole picture as the rect, a test must not trust a tight box */ minx = 0; miny = 0; maxx = W; maxy = H; }
    int vis = front > 0 && maxx > 0 && maxy > 0 && minx < W && miny < H; if (!front) { printf("rect=0,0,0,0 visible=0\n"); return 0; }
    int rx = (int)floor(minx), ry = (int)floor(miny), rw = (int)ceil(maxx) - rx, rh = (int)ceil(maxy) - ry; printf("rect=%d,%d,%d,%d visible=%d\n", rx, ry, rw, rh, vis); return 0; }
static int v_info(int argc, char **argv) { Img a; if (argc < 1 || load_png(argv[0], &a)) return 3; printf("size=%dx%d\n", a.w, a.h); return 0; }
int main(int argc, char **argv) {
    if (argc < 2) { fputs("usage: frame_region_op diff|count|project ...\n", stderr); return 2; }
    int r = !strcmp(argv[1], "diff") ? v_diff(argc - 2, argv + 2) : !strcmp(argv[1], "count") ? v_count(argc - 2, argv + 2) : !strcmp(argv[1], "project") ? v_project(argc - 2, argv + 2) : !strcmp(argv[1], "info") ? v_info(argc - 2, argv + 2) : 2;
    if (r == 2) fputs("usage: frame_region_op diff a b [roi=] [ignore=].. | count img roi= pred= | project eye= at= fov= size= box=\n", stderr); return r; }
