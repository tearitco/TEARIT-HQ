/* bv_2d_water_test <scratch dir> <Tmojio meadow7 page dir> <A1 water sheet png> - gate for the animated water of the 2D atlas view (owner 2026-12-28: the blue around the board is water, animate it with the RPG Maker MV animated tiles).
 * Builds a scratch project whose page is a copy of the real Tmojio page (cells.txt, cells.rgba), renders it with the 2D renderer (env BV2D_BIN, default ops/+x/bv_render_2d.+x; BV2D_NOW_MS fixes the clock) and reads pieces/display/rgb_frame_2d.raw (640x480 RGBA).
 * Checks (hand-written oracle: the expected texel is read from the sheet with the autotile quarter table of MV's FLOOR_AUTOTILE_TABLE[0], coded here separately from the renderer): no water.pdl = the old flat blue (90,150,210); with water.pdl at clock 0, 500, 1000, 1500 ms the sea pixel is the sheet's
 * interior texel of frame 0, 1, 2, 1; frames 0 and 2 differ over a sampled patch (it really animates) and 1 at 500 ms equals 1 at 1500 ms; the sea repeats per cell; a pixel INSIDE the page is the same with and without water. Exit 0 all hold, 1 a check failed, 2 setup problem. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <png.h>
#define W 640
#define H 480
static char dir[700], page[700], sheet[700]; static int bad = 0, cell = 68, ox, oy;   /* a 7 x 7 page fitted into 640 x 480 draws 68 px cells (checked below: the page edge is at x = 68); view_map.txt is not trusted for it */ static unsigned char f0[W * H * 4];
static unsigned char *sh; static int sw, shh;
static void wr(const char *rel, const char *txt) { char p[900]; snprintf(p, sizeof p, "%s/%s", dir, rel); FILE *f = fopen(p, "w"); if (!f) { perror(p); exit(2); } fputs(txt, f); fclose(f); }
static void md(const char *rel) { char p[900]; snprintf(p, sizeof p, "%s/%s", dir, rel); mkdir(p, 0755); }
static void cp(const char *name) { char a[1500], b[900], cmd[2500]; snprintf(a, sizeof a, "%s/%s", page, name); snprintf(b, sizeof b, "%s/pieces/system/maps/tmojio/meadow7/%s", dir, name); snprintf(cmd, sizeof cmd, "cp '%s' '%s'", a, b); if (system(cmd)) exit(2); }
static int render(const char *now, unsigned char *out) {
    const char *bin = getenv("BV2D_BIN"); if (!bin) bin = "ops/+x/bv_render_2d.+x"; char abs[900]; if (bin[0] != '/') { char cw[512]; if (!getcwd(cw, sizeof cw)) return 2; snprintf(abs, sizeof abs, "%s/%s", cw, bin); } else snprintf(abs, sizeof abs, "%s", bin);
    char cmd[2000]; snprintf(cmd, sizeof cmd, "cd '%s' && BV2D_NOW_MS=%s timeout 30 '%s' >/dev/null 2>&1", dir, now, abs); if (system(cmd) != 0) return 2;
    char p[900]; snprintf(p, sizeof p, "%s/pieces/display/rgb_frame_2d.raw", dir); FILE *f = fopen(p, "rb"); if (!f) return 2; size_t n = fread(out, 1, W * H * 4, f); fclose(f); if (n != (size_t)W * H * 4) return 2;
    snprintf(p, sizeof p, "%s/pieces/display/view_map.txt", dir); f = fopen(p, "r"); if (!f) return 2; char l[64]; ox = oy = 0; while (fgets(l, sizeof l, f)) { if (!strncmp(l, "ox=", 3)) ox = atoi(l + 3); if (!strncmp(l, "oy=", 3)) oy = atoi(l + 3); } fclose(f); return 0; }
static int load_sheet(void) { FILE *f = fopen(sheet, "rb"); if (!f) return 0; png_structp pg = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL); png_infop in = png_create_info_struct(pg); if (setjmp(png_jmpbuf(pg))) { fclose(f); return 0; } png_init_io(pg, f); png_read_info(pg, in);
    sw = (int)png_get_image_width(pg, in); shh = (int)png_get_image_height(pg, in); png_set_expand(pg); png_set_strip_16(pg); png_set_gray_to_rgb(pg); png_set_filler(pg, 0xff, PNG_FILLER_AFTER); png_read_update_info(pg, in);
    sh = malloc((size_t)sw * shh * 4); png_bytep *rows = malloc(sizeof(png_bytep) * (size_t)shh); for (int y = 0; y < shh; y++) rows[y] = sh + (size_t)y * sw * 4; png_read_image(pg, rows); free(rows); png_destroy_read_struct(&pg, &in, NULL); fclose(f); return 1; }
/* the oracle: the sheet's interior-water texel of animation frame fr (0..2) for the pixel (x,y) of a frame whose cells are `cell` px wide (kind 0 block at the sheet's top-left, frames 96 px apart; the four quarters of FLOOR_AUTOTILE_TABLE[0]) */
static void expect(int f, int x, int y, unsigned char *o) { int u = (x % cell) * 48 / cell, v = (y % cell) * 48 / cell, qx = u / 24, qy = v / 24; static const int sq[2][2][2] = { { { 2, 4 }, { 1, 4 } }, { { 2, 3 }, { 1, 3 } } };
    int sx = f * 96 + sq[qy][qx][0] * 24 + u % 24, sy = sq[qy][qx][1] * 24 + v % 24; memcpy(o, sh + ((size_t)sy * sw + sx) * 4, 4); }
static void check(int ok, const char *what) { printf("%s: %s\n", ok ? "ok  " : "FAIL", what); if (!ok) bad = 1; }
static int same(const unsigned char *a, const unsigned char *b) { return a[0] == b[0] && a[1] == b[1] && a[2] == b[2]; }
int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: bv_2d_water_test <scratch dir> <page dir> <sheet png>\n"); return 2; } snprintf(dir, sizeof dir, "%s", argv[1]); snprintf(page, sizeof page, "%s", argv[2]); snprintf(sheet, sizeof sheet, "%s", argv[3]); if (!load_sheet()) { fprintf(stderr, "cannot read the sheet\n"); return 2; }
    char b[1100]; md(""); md("pieces"); md("pieces/system"); md("pieces/display"); md("pieces/world_01"); md("pieces/xelector_01"); md("pieces/system/maps"); md("pieces/system/maps/tmojio"); md("pieces/system/maps/tmojio/meadow7");
    snprintf(b, sizeof b, "focused_project_root=%s\nrender_mode=0\nselector_x=3\nselector_y=3\n", dir); wr("pieces/system/bv_state.txt", b); wr("pieces/world_01/state.txt", "desk_id=meadow7\nmap_id=tmojio\n"); wr("pieces/xelector_01/state.txt", "pos_x=3\npos_y=3\n");
    cp("cells.txt"); cp("cells.rgba"); cp("cells.marker"); cp("skin.txt");
    unsigned char blue[4] = { 90, 150, 210, 255 }, want[4];
    if (render("0", f0)) { fprintf(stderr, "render failed\n"); return 2; }
    const unsigned char *p0 = f0 + ((size_t)2 * W + 2) * 4; check(same(p0, blue), "no water.pdl: the sea is the old flat blue (90,150,210)");
    snprintf(b, sizeof b, "WATER | path | %s\nWATER | kind | 0\n", sheet); wr("pieces/system/maps/tmojio/meadow7/water.pdl", b);
    static const char *clk[4] = { "0", "500", "1000", "1500" }; static const int fr_of[4] = { 0, 1, 2, 1 }; static unsigned char keep[4][W * H * 4];
    for (int i = 0; i < 4; i++) { if (render(clk[i], keep[i])) { fprintf(stderr, "render failed\n"); return 2; } int px = 2, py = 2; expect(fr_of[i], px, py, want); char m[120]; snprintf(m, sizeof m, "clock %s ms: the sea pixel is the sheet's interior texel of frame %d", clk[i], fr_of[i]);
        check(same(keep[i] + ((size_t)py * W + px) * 4, want) && !same(want, blue) , m); }
    { int diff = 0, tot = 0; for (int y = 0; y < 48; y++) for (int x = 0; x < 48; x++) { tot++; if (!same(keep[0] + ((size_t)y * W + x) * 4, keep[2] + ((size_t)y * W + x) * 4)) diff++; } char m[140]; snprintf(m, sizeof m, "it animates: frames 0 and 2 differ over a 48x48 patch (%d of %d pixels)", diff, tot); check(diff > tot / 10, m); }
    check(memcmp(keep[1], keep[3], sizeof keep[1]) == 0, "MV order 0,1,2,1: the whole frame at 500 ms equals the frame at 1500 ms");
    { const unsigned char *l = f0 + ((size_t)100 * W + 66) * 4, *r = f0 + ((size_t)100 * W + 70) * 4; check(same(l, blue) && r[1] > r[0] && r[1] > r[2], "the 7 x 7 page starts at x = 68 (blue at 66, grass at 70, row 100): the cell is 68 px"); }
    check(same(keep[0] + ((size_t)2 * W + 2) * 4, keep[0] + ((size_t)(2 + cell) * W + 2) * 4), "the sea tile repeats per cell (the next cell down the left margin)");
    /* SHORE (MV autotile shapes, hand-derived from petslike_autotile.c's table before the first run): the page starts at x = 68 and ends at x = 544, cells 68 px. Pixel (62,100) is in the left margin cell (north, south, west water, east = land): its right quarters are TRm (3,4) = "east missing", so the texel is the sheet's (72 + u%24, 96 + v%24) of the frame block with u = 62*48/68 = 43, v = 32*48/68 = 22.
     * Pixel (548,100) is in the right margin cell (west = land): its left quarter is TLm (0,4) = "west missing": texel (0 + u%24, 96 + v%24) with u = 4*48/68 = 2, v = 22. Both must differ from the open-sea interior texel at the same place (the shore is not the interior). */
    { unsigned char e1[4], e2[4], i1[4], i2[4]; int u1 = 62 * 48 / 68, v1 = 32 * 48 / 68, u2 = 4 * 48 / 68, v2 = 32 * 48 / 68; memcpy(e1, sh + ((size_t)(96 + v1 % 24) * sw + 72 + u1 % 24), 4);
      memcpy(e1, sh + ((size_t)(96 + v1 % 24) * sw + 72 + u1 % 24) * 4, 4); memcpy(e2, sh + ((size_t)(96 + v2 % 24) * sw + 0 + u2 % 24) * 4, 4); expect(0, 62, 100, i1); expect(0, 548, 100, i2);
      check(same(keep[0] + ((size_t)100 * W + 62) * 4, e1) && !same(e1, i1), "shore: the margin cell beside the page edge (east neighbour is land) draws the sheet's east-edge quarter (3,4), not open sea");
      check(same(keep[0] + ((size_t)100 * W + 548) * 4, e2) && !same(e2, i2), "shore: the margin cell on the far side (west neighbour is land) draws the sheet's west-edge quarter (0,4), not open sea"); }
    { int cx = W / 2, cy = H / 2; check(same(keep[0] + ((size_t)cy * W + cx) * 4, f0 + ((size_t)cy * W + cx) * 4), "a pixel INSIDE the page is the same with and without water"); }
    printf("%s\n", bad ? "FAILED" : "ALL OK"); return bad ? 1 : 0; }
