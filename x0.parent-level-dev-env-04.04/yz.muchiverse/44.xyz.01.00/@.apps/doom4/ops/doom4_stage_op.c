/* doom4_stage_op — paint a 640x360 match frame from 16x16 letter sprites.
 * doom4_stage_op <sprites_dir> <scene.txt> <out.ppm>
 * Scene: TILE | file | scale    PLACE | file | x | y | scale
 * Exit 0 ok, 2 bad args or a bad sprite. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 640
#define H 360
static unsigned char pix[H][W][3];
static int pal_r[256], pal_g[256], pal_b[256], pal_on[256];
static char rows[16][17];
static int nrows;
static void die(const char *m) { fprintf(stderr, "%s\n", m); exit(2); }
static int load_sprite(const char *dir, const char *file) {
    char path[512], line[128];
    FILE *f;
    int i;
    nrows = 0;
    memset(pal_on, 0, sizeof pal_on);
    snprintf(path, sizeof path, "%s/%s", dir, file);
    f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char let;
        int r, g, b;
        line[strcspn(line, "\r\n")] = 0;
        if (sscanf(line, "PAL | %c | %d | %d | %d", &let, &r, &g, &b) == 4) {
            unsigned char u = (unsigned char)let;
            pal_r[u] = r; pal_g[u] = g; pal_b[u] = b; pal_on[u] = 1;
        } else if (!strncmp(line, "ROW | ", 6) && nrows < 16) {
            const char *s = line + 6;
            if ((int)strlen(s) < 16) { fclose(f); return 0; }
            memcpy(rows[nrows], s, 16);
            rows[nrows][16] = 0;
            nrows++;
        }
    }
    fclose(f);
    if (nrows != 16) return 0;
    for (i = 0; i < 16; i++) {
        int c;
        for (c = 0; c < 16; c++) {
            unsigned char u = (unsigned char)rows[i][c];
            if (u != '.' && !pal_on[u]) return 0;
        }
    }
    return 1;
}
static void stamp(int ox, int oy, int scale, int tile) {
    int r, c, y0, x0;
    if (scale < 1 || scale > 20) die("bad scale");
    for (y0 = tile ? 0 : oy; y0 < H; y0 += tile ? 16 * scale : H + 1) {
        for (x0 = tile ? 0 : ox; x0 < W; x0 += tile ? 16 * scale : W + 1) {
            for (r = 0; r < 16; r++) {
                for (c = 0; c < 16; c++) {
                    unsigned char u = (unsigned char)rows[r][c];
                    int py, px;
                    if (u == '.') continue;
                    for (py = 0; py < scale; py++) {
                        int y = y0 + r * scale + py;
                        if (y < 0 || y >= H) continue;
                        for (px = 0; px < scale; px++) {
                            int x = x0 + c * scale + px;
                            if (x < 0 || x >= W) continue;
                            pix[y][x][0] = (unsigned char)pal_r[u];
                            pix[y][x][1] = (unsigned char)pal_g[u];
                            pix[y][x][2] = (unsigned char)pal_b[u];
                        }
                    }
                }
            }
            if (!tile) return;
        }
        if (!tile) return;
    }
}
int main(int argc, char **argv) {
    FILE *sc, *out;
    char line[256];
    int y, x;
    if (argc != 4) die("usage: doom4_stage_op <sprites_dir> <scene.txt> <out.ppm>");
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) {
        pix[y][x][0] = 18; pix[y][x][1] = 16; pix[y][x][2] = 22;
    }
    sc = fopen(argv[2], "r");
    if (!sc) die("scene missing");
    while (fgets(line, sizeof line, sc)) {
        char file[128];
        int a, b, s;
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == 0) continue;
        if (sscanf(line, "TILE | %127s | %d", file, &s) == 2) {
            if (!load_sprite(argv[1], file)) die("bad sprite");
            stamp(0, 0, s, 1);
        } else if (sscanf(line, "PLACE | %127s | %d | %d | %d", file, &a, &b, &s) == 4) {
            if (!load_sprite(argv[1], file)) die("bad sprite");
            stamp(a, b, s, 0);
        } else die("bad scene line");
    }
    fclose(sc);
    out = fopen(argv[3], "wb");
    if (!out) die("out");
    fprintf(out, "P6\n%d %d\n255\n", W, H);
    if (fwrite(pix, 1, sizeof pix, out) != sizeof pix) die("write");
    fclose(out);
    return 0;
}
