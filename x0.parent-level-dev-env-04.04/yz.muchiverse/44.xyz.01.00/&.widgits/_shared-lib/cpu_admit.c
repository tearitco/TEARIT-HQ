/* cpu_admit.c: pure text-include (house shape: pure + 2 consumers = text-include). Should a NEW engine or window be started right now? (owner 2026-12-24: "disallow new engines when cpu is high, for agent and human; overrides only for testing limits")
 * The dev box is the average customer machine, so a launch that would pile onto a busy machine is refused; the caller retries later (the dispatcher already retries every 5 s).
 * cpu_admit_check(&load1, &cores, &limit_per_core, &override): returns 1 = admit, 0 = refuse. Busy = 1-minute load average / online cores > limit (default 0.70; env CPU_ADMIT_MAX overrides the number).
 * OVERRIDE (testing limits only): env CPU_ADMIT_OVERRIDE set to a non-empty reason admits and sets *override = 1 (the caller logs it). Unreadable /proc/loadavg admits (never block on a missing sensor). */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
static int cpu_admit_check(double *load1, int *cores, double *limit, int *override) {
    double l = 0; FILE *f = fopen("/proc/loadavg", "r"); int ok = 0;
    if (f) { if (fscanf(f, "%lf", &l) == 1) ok = 1; fclose(f); }
    long n = sysconf(_SC_NPROCESSORS_ONLN); if (n < 1) n = 1;
    double lim = 0.70; const char *e = getenv("CPU_ADMIT_MAX"); if (e && atof(e) >= 0.05) lim = atof(e);
    const char *ov = getenv("CPU_ADMIT_OVERRIDE");
    if (load1) *load1 = l;
    if (cores) *cores = (int)n;
    if (limit) *limit = lim;
    if (override) *override = (ov && ov[0]) ? 1 : 0;
    if (!ok) return 1;
    if (ov && ov[0]) return 1;
    return (l / (double)n) <= lim;
}
