/* WRITTEN-BY: grok 2026-12-23. Not installed.
 * blood_op.c - bleed rate to falling drops and a floor stain (D280 step 4). GAME CONVENTION: one drop per 0.25 s per unit of bleed, straight down, no horizontal speed, g = 9.8 cells/s^2.
 *   blood_op drops <bleed> <seconds> <x> <y> <h> <map.txt>
 * N = floor(bleed * seconds * 4). Drop k (k = 0 .. N-1) leaves at t = k / (bleed * 4) seconds and lands at t + sqrt(2h/9.8).
 * Times are printed in milliseconds, rounded to the nearest millisecond.
 * map.txt is one glyph per cell, y grows south, the same shape ball_sim_op reads. A cell whose glyph is W is a wall column. A drop that would land in a wall is omitted (no stain there). The wound cell itself inside a wall, or outside the map, is exit 4 and prints nothing.
 * bleed 0 or seconds 0 prints no DROP lines and one line `STAIN none`.
 * Exit: 0 ok, 2 a number is bad (seconds < 0, h <= 0, bleed < 0, not a number), 3 the map cannot be read, 4 the wound column is a wall.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o blood_op blood_op.c -lm
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXW 256
#define MAXH 256
static char M[MAXH][MAXW + 2];
static int MH, MW;

static int num(const char *s, double *o) {
    char *e;
    if (!s || !s[0]) return 0;
    *o = strtod(s, &e);
    return *e == 0;
}

static int load_map(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char ln[MAXW + 8];
    MH = 0; MW = 0;
    while (fgets(ln, sizeof ln, f) && MH < MAXH) {
        int n = (int)strcspn(ln, "\r\n");
        if (n > MAXW) n = MAXW;
        memcpy(M[MH], ln, (size_t)n);
        M[MH][n] = 0;
        if (n > MW) MW = n;
        MH++;
    }
    fclose(f);
    return MH > 0;
}

static int wall_at(int x, int y) {
    if (x < 0 || y < 0 || y >= MH || x >= MW) return 1;
    return M[y][x] == 'W';
}

int main(int argc, char **argv) {
    double bleed, seconds, x, y, h;
    if (argc != 8 || strcmp(argv[1], "drops")) return 2;
    if (!num(argv[2], &bleed) || !num(argv[3], &seconds) || !num(argv[4], &x) || !num(argv[5], &y) || !num(argv[6], &h)) return 2;
    if (bleed < 0 || seconds < 0 || h <= 0) return 2;
    if (!load_map(argv[7])) return 3;
    int cx = (int)floor(x), cy = (int)floor(y);
    if (wall_at(cx, cy)) return 4;
    int n = (int)floor(bleed * seconds * 4.0 + 1e-9);
    if (n < 0) n = 0;
    if (n > 100000) return 2;
    double fall = sqrt(2.0 * h / 9.8);
    int stains = 0;
    for (int k = 0; k < n; k++) {
        double leave = (double)k / (bleed * 4.0);
        double land = leave + fall;
        if (wall_at(cx, cy)) continue;
        long leave_ms = (long)llround(leave * 1000.0);
        long land_ms = (long)llround(land * 1000.0);
        printf("DROP %d %ld %ld %.6g %.6g\n", k, leave_ms, land_ms, x, y);
        stains++;
    }
    if (stains == 0) printf("STAIN none\n");
    else printf("STAIN %.6g %.6g %d\n", x, y, stains);
    return 0;
}
