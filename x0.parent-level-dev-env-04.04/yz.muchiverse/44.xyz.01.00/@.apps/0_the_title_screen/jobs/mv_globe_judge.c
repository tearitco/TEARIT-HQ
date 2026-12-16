/* mv_globe_judge (2026-12-15): the judge of job mv_globe (a C program, no shell). Compiles nothing: run it as ./j.bin after the worker's op is built as ./g.bin (monverse_globe_op). It writes a tiny synthetic input, runs ./g.bin, and compares the output with HAND VALUES worked out before the run:
 *  heightmap 4 x 2 (columns are 90 degrees of longitude from -180, rows are 90 degrees of latitude from the north pole): north row classes 0 3 5 8, south row 9 2 4 6.
 *  GLOBE G 100 100 100 80 30 p_ 0 (radius 80 cells, bands of 30 degrees): 6 bands with 7 17 24 24 17 7 wedges = 96 PRISM rows (n = max(6, ceil(24 cos(lat_mid)))).
 *  band 3 wedge 0 (lat_mid 15, lon -172.5, north row, column 0 = class 0) must be p_sea; band 3 wedge 12 (lon 7.5, column 2 = class 5) must be p_hill.
 *  with lon_shift 90 the same wedge 12 looks up lon 7.5 - 90 = -82.5 (column 1 = class 3) = p_low.
 *  CITY C1 at lat 0, Earth longitude 0, shift 0: page angle a = lon + shift + 180 = 180 degrees: x = 100 + 80 cos 180 = 20, y = 100, z = 100 (the surface), a BOX of height 2: z0 100 z1 102.
 *  a bad GLOBE row must exit 4. Exit 0 = every check passed (prints each).
 * Class to tile: c < 3 sea, c < 5 low, c < 7 hill, else mount; |lat_mid| >= 75 snow (prefix + name). Build: gcc -std=gnu11 -O2 -o j.bin mv_globe_judge.c -lm */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int fails;
static void ck(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
static int wr(const char *p, const char *t) { FILE *f = fopen(p, "w"); if (!f) return 0; fputs(t, f); fclose(f); return 1; }
static int slurp(const char *p, char *b, size_t n) { FILE *f = fopen(p, "r"); if (!f) return 0; size_t k = fread(b, 1, n - 1, f); b[k] = 0; fclose(f); return 1; }
static int count(const char *b, const char *needle) { int c = 0; for (const char *p = b; (p = strstr(p, needle)); p++) c++; return c; }
static int run(const char *globe, const char *out) { char cmd[600]; snprintf(cmd, sizeof cmd, "./g.bin %s %s >/dev/null 2>&1", globe, out); return system(cmd); }
int main(void) {
    static char buf[200000];
    wr("hm.txt", "HEIGHTMAP 4 2\n0358\n9246\n");
    wr("g1.pdl", "GLOBE | G | 100 | 100 | 100 | 80 | 30 | p_ | 0 | hm.txt\nCITY | C1 | 0 | 0 | 2 | cred\n");
    int rc = run("g1.pdl", "o1.pdl"); ck(rc == 0, "op runs on the synthetic globe (exit 0)");
    if (!slurp("o1.pdl", buf, sizeof buf)) { ck(0, "output file exists"); return 1; }
    ck(count(buf, "PRISM | G_") == 96, "96 wedges (7 17 24 24 17 7)");
    ck(strstr(buf, "PRISM | G_3_0 |") && strstr(strstr(buf, "PRISM | G_3_0 |"), "p_sea | p_sea"), "band 3 wedge 0 is p_sea (class 0)");
    ck(strstr(buf, "PRISM | G_3_12 |") && strstr(strstr(buf, "PRISM | G_3_12 |"), "p_hill | p_hill"), "band 3 wedge 12 is p_hill (class 5)");
    ck(strstr(buf, "PRISM | G_0_0 |") && strstr(strstr(buf, "PRISM | G_0_0 |"), "p_snow | p_snow"), "the polar band is p_snow");
    const char *c = strstr(buf, "BOX | city_C1 |"); double z0 = 0, z1 = 0, rot = 0, x = 0, y = 0; char t1[40], t2[40], nm[40];
    int got = c && sscanf(c, "BOX | %39s | %lf | %lf | %lf | %39s | %39s | %lf | %lf", nm, &z0, &z1, &rot, t1, t2, &x, &y) == 8;
    ck(got, "the city is a BOX row"); ck(got && fabs(x - 20) < 0.05 && fabs(y - 100) < 0.05, "city at lat 0 lon 0 is x 20 y 100");
    ck(got && fabs(z0 - 100) < 0.05 && fabs(z1 - 102) < 0.05, "city z 100 to 102 (surface to height 2)");
    wr("g2.pdl", "GLOBE | G | 100 | 100 | 100 | 80 | 30 | p_ | 90 | hm.txt\n");
    rc = run("g2.pdl", "o2.pdl"); slurp("o2.pdl", buf, sizeof buf);
    ck(rc == 0 && strstr(buf, "PRISM | G_3_12 |") && strstr(strstr(buf, "PRISM | G_3_12 |"), "p_low | p_low"), "lon_shift 90 turns the globe: wedge 12 is now p_low (class 3)");
    wr("g3.pdl", "GLOBE | G | 100 | 100 | 100 | 80 | x30 | p_ | 0 | hm.txt\n");
    ck(run("g3.pdl", "o3.pdl") != 0, "a bad GLOBE row is refused (non-zero exit)");
    printf("%s\n", fails ? "JUDGE FAILED" : "JUDGE PASSED"); return fails ? 1 : 0; }
