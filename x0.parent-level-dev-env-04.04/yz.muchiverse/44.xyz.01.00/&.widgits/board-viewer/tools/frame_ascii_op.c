/* frame_ascii_op (2026-12-21, owner: "frame equivalents so a png is not needed every time"): the 3D board's current frame as TEXT, so a script or an agent can check a scene without opening a picture.
 *   frame_ascii_op <session> [cols] [rows] [x0 y0 x1 y1]     (default 72 x 22 cells over the whole frame; the optional box is in frame pixels, to skip the HUD)
 * Reads <session>/pieces/display/rgb_frame_3d_overlay.raw (width and height from board_view.txt, 4 bytes per pixel) and prints:
 *   FRAME <w>x<h> box x0,y0,x1,y1 hash <8 hex of FNV-1a over every pixel>      the hash changes with any pixel: two shots with the same hash are the same picture
 *   one line per grid row, one letter per cell = the class of the cell's AVERAGE colour:
 *     S sky blue  K black/space  g dark green (grass)  G bright green  B brown  T tan/sand  y grey  W white  R red  O orange  Y yellow  U saturated blue  P purple  ? other
 *   COUNT S=.. K=.. ...   cells per class (sum = cols x rows)
 *   HORIZON <row>: the cell row where S stops being the majority going down (the sky/ground line), or none
 *   COLOURS <n>: saturated cells (R O Y U G P) found in the middle band = things like cars, signs, shapes; the number is a quick "is something there" check.
 * Exit 0 ok, 2 usage, 6 a file missing, 7 size mismatch. The 4 bytes are R,G,B,A (checked 2026-12-21: with B,G,R the sky read as yellow).
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o tools/+x/frame_ascii_op.+x tools/frame_ascii_op.c */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char cls(int r, int g, int b) {
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b), sat = mx - mn;
    if (mx < 40) return 'K';
    if (sat < 28) return mx > 215 ? 'W' : (mx < 70 ? 'K' : 'y');
    if (b >= r && b >= g) return (mx > 150 && g > 120 && sat < 110) ? 'S' : (sat > 70 ? 'U' : 'S');
    if (g >= r && g >= b) return (mx > 150 && sat > 90) ? 'G' : 'g';
    if (r >= g && r >= b) {
        if (g > r * 0.75 && b < r * 0.65) return mx > 150 ? 'Y' : 'T';
        if (g > r * 0.45 && b < g * 0.8) return (mx > 190 && sat > 100) ? 'O' : (mx > 150 ? 'T' : 'B');
        if (b > r * 0.6) return 'P';
        return (mx > 130 && sat > 90) ? 'R' : 'B';
    }
    return '?';
}

int main(int argc, char **argv) {
    if (argc < 2 || argc == 5 || argc == 6 || argc > 8) { fprintf(stderr, "usage: frame_ascii_op <session> [cols rows [x0 y0 x1 y1]]\n"); return 2; }
    int cols = argc >= 3 ? atoi(argv[2]) : 72, rows = argc >= 4 ? atoi(argv[3]) : 22;
    if (cols < 4 || cols > 200 || rows < 2 || rows > 100) return 2;
    char p[PATH_MAX + 64]; int w = 0, h = 0;
    snprintf(p, sizeof p, "%s/pieces/display/board_view.txt", argv[1]);
    FILE *f = fopen(p, "r"); if (!f) return 6; if (fscanf(f, "%d %d", &w, &h) != 2) { fclose(f); return 6; } fclose(f);
    snprintf(p, sizeof p, "%s/pieces/display/rgb_frame_3d_overlay.raw", argv[1]);
    f = fopen(p, "rb"); if (!f) return 6;
    size_t n = (size_t)w * h * 4; uint8_t *px = malloc(n); if (!px) { fclose(f); return 6; }
    if (fread(px, 1, n, f) != n) { fclose(f); free(px); return 7; }
    fclose(f);
    int x0 = 0, y0 = 0, x1 = w, y1 = h;
    if (argc == 8) { x0 = atoi(argv[4]); y0 = atoi(argv[5]); x1 = atoi(argv[6]); y1 = atoi(argv[7]); if (x0 < 0 || y0 < 0 || x1 > w || y1 > h || x1 - x0 < cols || y1 - y0 < rows) { free(px); return 2; } }
    uint32_t hash = 2166136261u; for (size_t i = 0; i < n; i++) { hash ^= px[i]; hash *= 16777619u; }
    printf("FRAME %dx%d box %d,%d,%d,%d hash %08x\n", w, h, x0, y0, x1, y1, hash);
    static const char L[] = "SKgGBTyWROYUP?"; int cnt[16] = {0}; char *grid = malloc((size_t)cols * rows); if (!grid) { free(px); return 6; }
    for (int cy = 0; cy < rows; cy++) {
        for (int cx = 0; cx < cols; cx++) {
            int ax = x0 + (x1 - x0) * cx / cols, bx = x0 + (x1 - x0) * (cx + 1) / cols, ay = y0 + (y1 - y0) * cy / rows, by = y0 + (y1 - y0) * (cy + 1) / rows;
            long sr = 0, sg = 0, sb = 0, c = 0;
            for (int y = ay; y < by; y++) for (int x = ax; x < bx; x++) { const uint8_t *q = px + ((size_t)y * w + x) * 4; sr += q[0]; sg += q[1]; sb += q[2]; c++; }
            char k = c ? cls((int)(sr / c), (int)(sg / c), (int)(sb / c)) : '?';
            grid[cy * cols + cx] = k; putchar(k);
            const char *e = strchr(L, k); cnt[e ? e - L : 13]++;
        }
        putchar('\n');
    }
    printf("COUNT"); for (int i = 0; L[i]; i++) printf(" %c=%d", L[i], cnt[i]); putchar('\n');
    int hz = -1;
    for (int cy = 0; cy < rows && hz < 0; cy++) { int s = 0; for (int cx = 0; cx < cols; cx++) if (grid[cy * cols + cx] == 'S') s++; if (cy > 0 && s * 2 < cols) { int prev = 0; for (int cx = 0; cx < cols; cx++) if (grid[(cy - 1) * cols + cx] == 'S') prev++; if (prev * 2 >= cols) hz = cy; } }
    if (hz >= 0) printf("HORIZON %d\n", hz); else printf("HORIZON none\n");
    int sat = 0; for (int cy = rows / 4; cy < rows * 3 / 4; cy++) for (int cx = 0; cx < cols; cx++) { char k = grid[cy * cols + cx]; if (k == 'R' || k == 'O' || k == 'Y' || k == 'U' || k == 'G' || k == 'P') sat++; }
    printf("COLOURS %d\n", sat);
    free(grid); free(px); return 0;
}
