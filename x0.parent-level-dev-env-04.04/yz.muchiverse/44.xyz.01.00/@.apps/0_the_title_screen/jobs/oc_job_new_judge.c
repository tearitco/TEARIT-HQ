/* oc_job_new_judge (2026-12-15): judge of job oc_job_new. The worker builds ./g.bin from oc_job_new_op.c; this program (./j.bin) checks it against two FIXTURES written by hand before the run (oc_job_new.expected_debil.pdl, oc_job_new.expected_mac.pdl: byte for byte) and the refusals.
 *  ./g.bin demo debil @.apps/x/jobs/demo.task.txt demo_out.txt ./j.bin @.apps/x/a.c @.apps/x/b.pdl   must print EXACTLY the fixture for debil (stdout), exit 0;  the same with mac the mac fixture.
 *  refusals (exit 2, nothing on stdout): machine "pc"; fewer than 5 arguments; a name with a space or a quote; an input path that contains a single quote or ".." .
 *  Exit 0 = every check passed. Build: gcc -std=gnu11 -O2 -o j.bin oc_job_new_judge.c */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int fails;
static void ck(int ok, const char *w) { printf("%s %s\n", ok ? "ok  " : "FAIL", w); if (!ok) fails++; }
static int sh(const char *c) { return system(c); }
int main(void) {
    int rc = sh("./g.bin demo debil @.apps/x/jobs/demo.task.txt demo_out.txt ./j.bin @.apps/x/a.c @.apps/x/b.pdl > got_debil.txt 2>/dev/null"); ck(rc == 0, "debil: exit 0");
    ck(sh("cmp -s got_debil.txt oc_job_new.expected_debil.pdl") == 0, "debil: output equals the fixture byte for byte");
    rc = sh("./g.bin demo mac @.apps/x/jobs/demo.task.txt demo_out.txt ./j.bin @.apps/x/a.c @.apps/x/b.pdl > got_mac.txt 2>/dev/null"); ck(rc == 0, "mac: exit 0");
    ck(sh("cmp -s got_mac.txt oc_job_new.expected_mac.pdl") == 0, "mac: output equals the fixture byte for byte");
    rc = sh("./g.bin demo pc @.apps/x/jobs/demo.task.txt demo_out.txt ./j.bin > bad1.txt 2>/dev/null"); ck(((rc >> 8) & 255) == 2 && sh("test ! -s bad1.txt") == 0, "an unknown machine is refused (exit 2, no output)");
    rc = sh("./g.bin demo debil > bad2.txt 2>/dev/null"); ck(((rc >> 8) & 255) == 2 && sh("test ! -s bad2.txt") == 0, "too few arguments are refused");
    rc = sh("./g.bin 'de mo' debil t.txt o.txt ./j.bin > bad3.txt 2>/dev/null"); ck(((rc >> 8) & 255) == 2 && sh("test ! -s bad3.txt") == 0, "a name with a space is refused");
    rc = sh("./g.bin demo debil t.txt o.txt ./j.bin @.apps/../x > bad4.txt 2>/dev/null"); ck(((rc >> 8) & 255) == 2 && sh("test ! -s bad4.txt") == 0, "an input path with .. is refused");
    printf("%s\n", fails ? "JUDGE FAILED" : "JUDGE PASSED"); return fails ? 1 : 0; }
