/* tree_meter_op <pid> <seconds> <series file>: CPU (utime+stime+reaped children) and PSS of a process tree, sampled each second; last row is the TOTAL.
 * Same tree walk as launch_cost_op, plus memory and the per-second series. Sleeps between samples. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <ctype.h>
#include <unistd.h>
#include <time.h>
static int stat_of(int pid, int *ppid, long *t) { char p[64], b[1024]; snprintf(p, sizeof p, "/proc/%d/stat", pid); FILE *f = fopen(p, "r"); if (!f) return 0; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
    char *c = strrchr(b, ')'); unsigned long u, s; long cu, cs; if (!c || sscanf(c + 2, "%*c %d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu %ld %ld", ppid, &u, &s, &cu, &cs) != 5) return 0; *t = u + s + cu + cs; return 1; }
static long pss_kb(int pid) { char p[64], l[128]; long v = 0; snprintf(p, sizeof p, "/proc/%d/smaps_rollup", pid); FILE *f = fopen(p, "r"); if (!f) return 0; while (fgets(l, sizeof l, f)) if (!strncmp(l, "Pss:", 4)) { v = atol(l + 4); break; } fclose(f); return v; }
int main(int argc, char **argv) {
    if (argc < 4) return 2;
    int root = atoi(argv[1]), secs = atoi(argv[2]); FILE *o = fopen(argv[3], "w"); if (!o) return 2;
    long hz = sysconf(_SC_CLK_TCK), first = -1, prev = 0, last = 0, peak = 0, peakm = 0;
    fprintf(o, "second cpu_pct_of_one_core pss_mb processes\n");
    for (int sec = 0; sec <= secs; sec++) {
        long sum = 0, mem = 0, t; int n = 0, pp; DIR *d = opendir("/proc"); struct dirent *e;
        while ((e = readdir(d))) { if (!isdigit((unsigned char)e->d_name[0])) continue; int pid = atoi(e->d_name), at = pid;
            for (int i = 0; i < 20 && at > 1; i++) { if (at == root) { if (stat_of(pid, &pp, &t)) { sum += t; mem += pss_kb(pid); n++; } break; } long x; if (!stat_of(at, &pp, &x)) break; at = pp; } }
        closedir(d); if (!n) break;
        if (first < 0) first = prev = sum;
        long pct = (sum - prev) * 100 / hz; if (pct < 0) pct = 0; if (pct > peak) peak = pct; if (mem > peakm) peakm = mem;
        fprintf(o, "%d %ld %ld %d\n", sec, pct, mem / 1024, n); prev = sum; last = sum;
        struct timespec ts = { 1, 0 }; nanosleep(&ts, NULL);
    }
    fprintf(o, "TOTAL cpu_s=%.1f peak_cpu=%ld%% peak_pss_mb=%ld\n", (double)(last - first) / hz, peak, peakm / 1024); fclose(o); return 0;
}
