/* mv_stepms_judge (2026-12-15): judge of job mv_stepms. The worker's driver is title_driver_new.c; the original ops title_op.c, title_step.c are in the folder. HAND VALUES worked out before the run: desk 10 x 10 all height 9, spawn 5 5, a clone made with new_clone; the first key places the clone at the spawn AND moves it (as the house case title_driver does). Relay lines are "<key> <ms>"; 1003 = down.
 *  keys.pdl + RULE | step_ms | 120 and relay "1003 1000, 1003 1050, 1003 1130, 1003 1300": accepted 1000 (first), 1050 DROPPED (50 < 120 after 1000), 1130 accepted (130 >= 120), 1300 accepted (170 >= 120): 3 moves, the clone ends at 5 8, the ledger has 4 POS rows (spawn + 3).
 *  keys.pdl without step_ms, and with RULE | step_ms | 0: all 4 keys move: 5 9, 5 POS rows (the old behaviour).
 *  a dropped key is not queued: a following run of one key "1003 1400" (100 ms after 1300, inside the window) when the ledger already holds the clone at 5 8 with the previous relay run: NOT tested (the window lives in memory per run).
 *  Exit 0 = every check passed. Build: gcc -std=gnu11 -O2 -o j.bin mv_stepms_judge.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int fails;
static void ck(int ok, const char *w) { printf("%s %s\n", ok ? "ok  " : "FAIL", w); if (!ok) fails++; }
static void wr(const char *p, const char *t) { FILE *f = fopen(p, "w"); if (f) { fputs(t, f); fclose(f); } }
static int sh(const char *c) { return system(c); }
static void out(const char *cmd, char *o, size_t n) { FILE *p = popen(cmd, "r"); o[0] = 0; if (p) { size_t k = fread(o, 1, n - 1, p); o[k] = 0; pclose(p); } }
static void scenario(const char *label, const char *extra_rule, const char *expect_pos, int expect_rows) {
    char cmd[700], o[400], keys[4000] = ""; FILE *f = fopen("keys_orig.pdl", "r"); if (f) { size_t k = fread(keys, 1, sizeof keys - 100, f); keys[k] = 0; fclose(f); }
    sh("rm -rf app desk; mkdir -p app/ops/+x desk app/state"); snprintf(cmd, sizeof cmd, "cp options.pdl missions.pdl app/"); sh(cmd);
    { char kb[4200]; snprintf(kb, sizeof kb, "%s\n%s\n", keys, extra_rule); wr("app/keys.pdl", kb); }
    wr("desk/map.txt", "9999999999\n9999999999\n9999999999\n9999999999\n9999999999\n9999999999\n9999999999\n9999999999\n9999999999\n9999999999\n"); wr("desk/hotspots.txt", "spawn 5 5\n");
    sh("cp title_op.bin app/ops/+x/title_op.+x; cp title_step.bin app/ops/+x/title_step.+x; cp g.bin app/ops/+x/title_driver.+x");
    sh("./app/ops/+x/title_op.+x app new_clone Test >/dev/null 2>&1"); wr("r.txt", "1003 1000\n1003 1050\n1003 1130\n1003 1300\n");
    sh("./app/ops/+x/title_driver.+x app r.txt --desk desk --once >/dev/null 2>&1"); out("./app/ops/+x/title_op.+x app where 2>&1", o, sizeof o);
    char m[200]; snprintf(m, sizeof m, "%s: the clone ends at %s", label, expect_pos); ck(strstr(o, expect_pos) != NULL, m);
    out("grep -c '^POS' app/state/clones.ledger 2>&1", o, sizeof o); snprintf(m, sizeof m, "%s: %d POS rows", label, expect_rows); ck(atoi(o) == expect_rows, m); }
int main(void) {
    if (sh("gcc -std=gnu11 -O2 -o title_op.bin title_op.c && gcc -std=gnu11 -O2 -o title_step.bin title_step.c") != 0) { printf("FAIL the original ops do not build\n"); return 2; }
    scenario("step_ms 120", "RULE | step_ms | 120", "POS 5 8", 4);
    scenario("no step_ms", "", "POS 5 9", 5);
    scenario("step_ms 0", "RULE | step_ms | 0", "POS 5 9", 5);
    printf("%s\n", fails ? "JUDGE FAILED" : "JUDGE PASSED"); return fails ? 1 : 0; }
