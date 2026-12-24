/* cpu_admit_op: ask "may I start a new engine or window now?" Usage: cpu_admit_op <house> check [<who>]
 * Prints `ADMIT load=<l> cores=<n> limit=<x>` (exit 0) or `REFUSE load=... : machine busy, try again in a minute` (exit 75, EX_TEMPFAIL). Override for TESTING LIMITS ONLY: CPU_ADMIT_OVERRIDE="<reason>" (admits, logged). Limit: CPU_ADMIT_MAX (default 0.70 load per core).
 * Every refusal and every override appends a row to <house>/#.desktop/cpu_admit.log (rotates at 64 KB to cpu_admit.log.old: 128 KB cap, row ~100 bytes, only on a refusal or override, so a few rows per hour at most).
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o cpu_admit_op cpu_admit_op.c */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "../cpu_admit.c"
int main(int argc, char **argv) {
    if (argc < 3 || strcmp(argv[2], "check")) { fputs("usage: cpu_admit_op <house> check [<who>]\n", stderr); return 2; }
    double l, lim; int n, ov; int ok = cpu_admit_check(&l, &n, &lim, &ov);
    if (ok && !ov) { printf("ADMIT load=%.2f cores=%d limit=%.2f\n", l, n, lim); return 0; }
    char lp[4400], op[4410]; snprintf(lp, sizeof lp, "%s/#.desktop/cpu_admit.log", argv[1]); snprintf(op, sizeof op, "%s.old", lp);
    struct stat st; if (stat(lp, &st) == 0 && st.st_size > 65536) rename(lp, op);
    FILE *f = fopen(lp, "a"); if (f) { fprintf(f, "%ld | %s | %s | load=%.2f cores=%d limit=%.2f | %s\n", (long)time(NULL), ok ? "OVERRIDE" : "REFUSE", argc > 3 ? argv[3] : "-", l, n, lim, ov ? getenv("CPU_ADMIT_OVERRIDE") : "-"); fclose(f); }
    if (ok) { printf("ADMIT(override) load=%.2f cores=%d limit=%.2f\n", l, n, lim); return 0; }
    printf("REFUSE load=%.2f cores=%d limit=%.2f : machine busy, try again in a minute\n", l, n, lim); return 75;
}
