/* mv_fall_judge (2026-12-15): judge of job mv_fall. Build the worker's op as ./g.bin (from title_step_new.c) and the ORIGINAL as ./o.bin (title_step.c); this program (./j.bin) builds a synthetic desk and checks HAND VALUES worked out before the run.
 *  map rows (x 0..3): y0 "9630"  y1 "9999"  y2 "9500"  y3 "5555". Walking right along y0: 9->6 drop 3, 6->3 drop 3, 3->0 drop 3. y2: 9->5 drop 4. y3: 5->5 flat.
 *  fall_max.txt = 3:  (0,0)->right allowed (POS 1 0, no BLOCKED); (0,2)->right BLOCKED (drop 4) and POS stays 0 2; (1,0)->left BLOCKED (never up, unchanged rule).
 *  fall_max.txt = 4:  (0,2)->right allowed (POS 1 2).    fall_max.txt = 0: (0,0)->right BLOCKED (any drop), (0,3)->right allowed (flat).
 *  no fall_max.txt:   g.bin must print EXACTLY what o.bin prints for every cell and every direction (regression: old behaviour kept).
 *  a bad fall_max.txt (text "abc") is ignored like a missing file (same output as o.bin). Exit 0 = every check passed. Build: gcc -std=gnu11 -O2 -o j.bin mv_fall_judge.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int fails;
static void ck(int ok, const char *w) { printf("%s %s\n", ok ? "ok  " : "FAIL", w); if (!ok) fails++; }
static void wr(const char *p, const char *t) { FILE *f = fopen(p, "w"); if (f) { fputs(t, f); fclose(f); } }
static void run(const char *bin, int x, int y, const char *dir, char *out, size_t n) { char cmd[300]; snprintf(cmd, sizeof cmd, "./%s desk %d %d %s 2>&1", bin, x, y, dir); FILE *p = popen(cmd, "r"); out[0] = 0; if (p) { size_t k = fread(out, 1, n - 1, p); out[k] = 0; pclose(p); } }
int main(void) {
    char a[400], b[400]; const char *dirs[4] = { "left", "right", "up", "down" };
    if (system("mkdir -p desk") != 0) return 2;
    wr("desk/map.txt", "9630\n9999\n9500\n5555\n"); wr("desk/hotspots.txt", "spawn 0 0\n"); remove("desk/fall_max.txt");
    int same = 1; for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) for (int d = 0; d < 4; d++) { run("g.bin", x, y, dirs[d], a, sizeof a); run("o.bin", x, y, dirs[d], b, sizeof b); if (strcmp(a, b)) { same = 0; printf("  differs at %d,%d %s: [%s] vs [%s]\n", x, y, dirs[d], a, b); } }
    ck(same, "no fall_max.txt: output identical to the old rule on all 64 moves");
    wr("desk/fall_max.txt", "abc\n"); same = 1; for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) for (int d = 0; d < 4; d++) { run("g.bin", x, y, dirs[d], a, sizeof a); run("o.bin", x, y, dirs[d], b, sizeof b); if (strcmp(a, b)) same = 0; }
    ck(same, "a bad fall_max.txt (abc) is ignored like a missing file");
    wr("desk/fall_max.txt", "3\n");
    run("g.bin", 0, 0, "right", a, sizeof a); ck(strstr(a, "POS 1 0") && !strstr(a, "BLOCKED"), "fall_max 3: a drop of 3 is allowed");
    run("g.bin", 1, 0, "right", a, sizeof a); ck(strstr(a, "POS 2 0") && !strstr(a, "BLOCKED"), "fall_max 3: the next drop of 3 is allowed");
    run("g.bin", 0, 2, "right", a, sizeof a); ck(strstr(a, "POS 0 2") && strstr(a, "BLOCKED"), "fall_max 3: a drop of 4 is BLOCKED and the position stays");
    run("g.bin", 1, 0, "left", a, sizeof a); ck(strstr(a, "POS 1 0") && strstr(a, "BLOCKED"), "fall_max 3: climbing is still blocked (unchanged rule)");
    wr("desk/fall_max.txt", "4\n"); run("g.bin", 0, 2, "right", a, sizeof a); ck(strstr(a, "POS 1 2") && !strstr(a, "BLOCKED"), "fall_max 4: a drop of 4 is allowed");
    wr("desk/fall_max.txt", "0\n"); run("g.bin", 0, 0, "right", a, sizeof a); ck(strstr(a, "POS 0 0") && strstr(a, "BLOCKED"), "fall_max 0: any drop is BLOCKED");
    run("g.bin", 0, 3, "right", a, sizeof a); ck(strstr(a, "POS 1 3") && !strstr(a, "BLOCKED"), "fall_max 0: a flat move is allowed");
    printf("%s\n", fails ? "JUDGE FAILED" : "JUDGE PASSED"); return fails ? 1 : 0; }
