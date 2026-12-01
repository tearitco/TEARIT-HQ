/* ride_cutaway.c: renders a cutaway of the elevator ride as PPM frames (plan view left, section right).
 * Reusable tool, 2026-12-01. It is a RENDER from numbers, NOT a 3D photo of the engine.
 *
 * Build:  gcc -std=gnu11 -O2 -Wall -o ride_cutaway ride_cutaway.c
 * Run:    ./ride_cutaway <out_dir>      (writes f000.ppm .. f020.ppm, 21 frames, 1 fps)
 * Caption and encode (ffmpeg, with the font the house uses):
 *   ffmpeg -i f%03d.png ... with drawtext captions, then
 *   ffmpeg -framerate 1 -i labeled/f%03d.png -c:v libx264 -pix_fmt yuv420p out.mp4
 *
 * Source of the numbers: the verified scratch ledger rows (VENTER, RIDE, VPOS 11 0 13 / 11 8 13 / 11 16 13),
 * and the walk cells of the MOVE rows. The EXIT at storey 4 is the LAND row (12,16,12) recorded by vox_op exit; the walk is 12,13 then 12,12. Labels must say so.
 * labelled as such in any caption. In-between heights (2, 4, ... 14) are interpolated, not recorded.
 * To reuse for another ride, change the WALK and HEIGHTS tables below (they are the only inputs).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 1280
#define H 720
static unsigned char img[H][W][3];
static void px(int x, int y, int r, int g, int b) { if (x >= 0 && x < W && y >= 0 && y < H) { img[y][x][0] = r; img[y][x][1] = g; img[y][x][2] = b; } }
static void rect(int x0, int y0, int x1, int y1, int r, int g, int b) { for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) px(x, y, r, g, b); }
static void frame_rect(int x0, int y0, int x1, int y1, int r, int g, int b) { for (int x = x0; x <= x1; x++) { px(x, y0, r, g, b); px(x, y1, r, g, b); } for (int y = y0; y <= y1; y++) { px(x0, y, r, g, b); px(x1, y, r, g, b); } }
static void hline(int x0, int x1, int y, int r, int g, int b) { for (int x = x0; x <= x1; x++) px(x, y, r, g, b); }
/* plan panel: cells x 9..19 and z 9..19, 40 px per cell, origin (40, 90) */
#define PX0 40
#define PY0 90
#define CS 40
static void pcell(int x, int z, int *ox, int *oy) { *ox = PX0 + (x - 9) * CS; *oy = PY0 + (z - 9) * CS; }
/* section panel: x 9..19 (40 px), y 0..20 (25 px per unit), origin bottom-left (700, 640) */
#define SX0 700
#define SYB 640
#define SU 25
static void sxy(int x, int y, int *ox, int *oy) { *ox = SX0 + (x - 9) * CS; *oy = SYB - y * SU; }
static void dot(int cx, int cy, int r, int g, int b) { for (int dy = -6; dy <= 6; dy++) for (int dx = -6; dx <= 6; dx++) if (dx * dx + dy * dy <= 36) px(cx + dx, cy + dy, r, g, b); }
static void draw_plan(int cabin_on, int ax, int az, int door_open) {
    int ox, oy, ex, ey;
    pcell(10, 10, &ox, &oy); pcell(19, 19, &ex, &ey); /* outer wall of the building: x 10..18 cells */
    pcell(18, 18, &ex, &ey); rect(ox, oy, ex + CS - 1, ey + CS - 1, 150, 70, 50);
    rect(ox + CS, oy + CS, ex - CS + 1 + CS - CS, ey - CS + 1, 178, 110, 70);   /* interior floor */
    /* stair core x14..15, z11..15 (grey) */
    int cx0, cy0, cx1, cy1; pcell(14, 11, &cx0, &cy0); pcell(15, 15, &cx1, &cy1); rect(cx0, cy0, cx1 + CS - 1, cy1 + CS - 1, 120, 120, 125);
    /* shaft x11..13, z13..15 (outline) */
    int sx0, sy0, sx1, sy1; pcell(11, 13, &sx0, &sy0); pcell(13, 15, &sx1, &sy1); frame_rect(sx0, sy0, sx1 + CS - 1, sy1 + CS - 1, 240, 240, 240);
    if (cabin_on) rect(sx0 + 3, sy0 + 3, sx1 + CS - 4, sy1 + CS - 4, 240, 200, 40);   /* the cabin footprint */
    /* door in the south wall at x 14, z 10 */
    int dx, dy; pcell(14, 10, &dx, &dy); rect(dx + 4, dy - 2, dx + CS - 5, dy + 2, door_open ? 40 : 200, 200, 80);
    /* Asa */
    int axp, ayp; pcell(ax, az, &axp, &ayp); dot(axp + CS / 2, ayp + CS / 2, 230, 40, 40);
}
static void draw_section(int cabin_y, int rider_inside, int ax_sec_y_on) {
    int ox, oy, ex, ey;
    /* building walls x=10 and x=18, floors every 4 units, roof at 20 */
    sxy(10, 20, &ox, &oy); sxy(10, 0, &ex, &ey); hline(ox, ox, 0, 0, 0, 0);
    for (int y = 0; y <= 20; y += 4) { int a, b; sxy(10, y, &a, &b); int c, d; sxy(18, y, &c, &d); hline(a, c, b, 170, 90, 60); }
    for (int y = 0; y <= 20; y++) { int a, b; sxy(10, y, &a, &b); px(a, b, 150, 70, 50); sxy(18, y, &a, &b); px(a, b, 150, 70, 50); }
    /* core x14..15 (grey column, to the top) */
    int a, b, c, d; sxy(14, 20, &a, &b); sxy(15, 0, &c, &d); rect(a, b, c + CS / 2, d, 120, 120, 125);
    /* shaft x11..13 outline */
    sxy(11, 20, &a, &b); sxy(13, 0, &c, &d); frame_rect(a, b, c + CS - 1, d, 240, 240, 240);
    /* cabin x11..13, y cabin_y..cabin_y+3 */
    sxy(11, cabin_y + 3, &a, &b); sxy(13, cabin_y, &c, &d); rect(a + 3, b + 3, c + CS - 4, d - 2, 240, 200, 40);
    if (rider_inside) { int px2, py2; sxy(12, cabin_y + 1, &px2, &py2); dot(px2 + CS / 2, py2, 230, 40, 40); }
    (void)ax_sec_y_on; (void)ey; (void)ox; (void)oy;
}
static void ppm(const char *path) { FILE *f = fopen(path, "wb"); if (!f) return; fprintf(f, "P6\n%d %d\n255\n", W, H); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) fwrite(img[y][x], 1, 3, f); fclose(f); }
static void clear(void) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { img[y][x][0] = 30; img[y][x][1] = 34; img[y][x][2] = 40; } }
int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    /* walk path (plan cells): (14,9) start (teleport), (14,10) door, (14,11), (13,11), (12,11), (12,12), (12,13) cabin door, (12,14) seat */
    int wx[] = { 14, 14, 14, 13, 12, 12, 12, 12 }, wz[] = { 9, 10, 11, 11, 11, 12, 13, 14 };
    int n = 0; char path[512];
    /* walk: 8 frames, Asa moves, the cabin stays at storey 0 (cabin y 0) */
    for (int i = 0; i < 8; i++) { clear(); draw_plan(0, wx[i], wz[i], i >= 1); draw_section(0, 0, 0); snprintf(path, sizeof path, "%s/f%03d.ppm", dir, n++); ppm(path); }
    /* enter: 1 frame, rider inside the cabin at storey 0 */
    clear(); draw_plan(1, 12, 14, 1); draw_section(0, 1, 0); snprintf(path, sizeof path, "%s/f%03d.ppm", dir, n++); ppm(path);
    /* ride: heights 0,2,4,...,16 (storey 0 to storey 4); the ledger has 0, 8, 16, the in-between heights are drawn */
    for (int y = 0; y <= 16; y += 2) { clear(); draw_plan(1, 12, 14, 0); draw_section(y, 1, 0); snprintf(path, sizeof path, "%s/f%03d.ppm", dir, n++); ppm(path); }
    /* exit at storey 4: 3 frames. The exit cell 12,16,12 is the LAND row written by vox_op exit (scratch ledger, verified). */
    for (int i = 0; i < 3; i++) { clear(); draw_plan(1, 12, i == 0 ? 13 : 12, i == 2 ? 0 : 1); draw_section(16, 0, 0); snprintf(path, sizeof path, "%s/f%03d.ppm", dir, n++); ppm(path); }
    printf("%d frames\n", n);
    return 0;
}
