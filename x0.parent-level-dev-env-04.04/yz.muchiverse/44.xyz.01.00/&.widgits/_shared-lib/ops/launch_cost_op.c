/* launch_cost_op: know what a launch will cost BEFORE doing it, not from temperature afterwards (owner 2026-12-29).
 * Usage: launch_cost_op <costs file> measure <name> <pid> [seconds, default 20]   record what that process and its children really use, as % of ONE core
 *        launch_cost_op <costs file> check <name> [budget, default 60]            may <name> start now? busy% of the machine now + its last recorded cost must stay within budget
 * check prints ADMIT (exit 0), REFUSE (exit 75) or UNMEASURED (exit 3: never measured; start it once, watched, then measure). Costs are append-only rows `name|pct|cores|epoch`;
 * a file over 64 KB is moved to <file>.old first (128 KB cap, about 40 bytes a row, one row per measure). Test hooks: LAUNCH_BUSY=<pct> and LAUNCH_CORES=<n> replace the sample.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o +x/launch_cost_op.+x launch_cost_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <dirent.h>
#include <ctype.h>
#include <sys/stat.h>
static int stat_of(int pid, int *ppid, long *ticks) { char p[64], b[1024]; snprintf(p, sizeof p, "/proc/%d/stat", pid); FILE *f = fopen(p, "r"); if (!f) return 0; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0;
    char *c = strrchr(b, ')'); unsigned long u, s; long cu, cs; if (!c || sscanf(c + 2, "%*c %d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu %ld %ld", ppid, &u, &s, &cu, &cs) != 5) return 0; *ticks = (long)u + (long)s + cu + cs; return 1; }
static long tree_ticks(int root) { long sum = 0, t; int pp; DIR *d = opendir("/proc"); struct dirent *e; if (!d) return 0;
    while ((e = readdir(d))) { if (!isdigit((unsigned char)e->d_name[0])) continue; int pid = atoi(e->d_name), at = pid; for (int i = 0; i < 20 && at > 1; i++) { if (at == root) { if (stat_of(pid, &pp, &t)) sum += t; break; } long x; if (!stat_of(at, &pp, &x)) break; at = pp; } }
    closedir(d); return sum; }
static int cpu_line(long *busy, long *all) { FILE *f = fopen("/proc/stat", "r"); long v[8] = {0}; if (!f) return 0; int n = fscanf(f, "cpu %ld %ld %ld %ld %ld %ld %ld %ld", v, v+1, v+2, v+3, v+4, v+5, v+6, v+7); fclose(f); *all = 0; for (int i = 0; i < 8; i++) *all += v[i]; *busy = *all - v[3] - v[4]; return n >= 4; }
static void nap(int s) { struct timespec t = { s, 0 }; nanosleep(&t, NULL); }
int main(int argc, char **argv) {
    if (argc < 4) { fputs("usage: launch_cost_op <costs file> measure <name> <pid> [seconds] | check <name> [budget]\n", stderr); return 2; }
    const char *file = argv[1], *verb = argv[2], *name = argv[3]; long cores = getenv("LAUNCH_CORES") ? atol(getenv("LAUNCH_CORES")) : sysconf(_SC_NPROCESSORS_ONLN); if (cores < 1) cores = 1;
    if (strchr(name, '|') || !*name) return 2;
    if (!strcmp(verb, "measure") && argc > 4) {
        int pid = atoi(argv[4]), secs = argc > 5 ? atoi(argv[5]) : 20, pp; long t; if (secs < 1) secs = 1; if (pid < 2 || !stat_of(pid, &pp, &t)) { fputs("no such process\n", stderr); return 1; }
        long a = tree_ticks(pid); nap(secs); long b = tree_ticks(pid); double pct = (b > a ? b - a : 0) * 100.0 / sysconf(_SC_CLK_TCK) / secs;
        struct stat s; if (!stat(file, &s) && s.st_size > 65536) { char old[4096]; snprintf(old, sizeof old, "%s.old", file); rename(file, old); }
        FILE *f = fopen(file, "a"); if (!f) { perror(file); return 1; } fprintf(f, "%s|%.1f|%ld|%ld\n", name, pct, cores, (long)time(NULL)); fclose(f); printf("MEASURED %s %.1f%% of one core\n", name, pct); return 0; }
    if (strcmp(verb, "check")) return 2;
    double budget = argc > 4 ? atof(argv[4]) : 60, cost = -1; char line[512], old[4096]; snprintf(old, sizeof old, "%s.old", file);
    const char *src[2] = { old, file }; for (int i = 0; i < 2; i++) { FILE *f = fopen(src[i], "r"); if (!f) continue; while (fgets(line, sizeof line, f)) { char *bar = strchr(line, '|'); if (!bar) continue; *bar = 0; if (!strcmp(line, name)) cost = atof(bar + 1); } fclose(f); }
    double busy; if (getenv("LAUNCH_BUSY")) busy = atof(getenv("LAUNCH_BUSY")); else { long b1, a1, b2, a2; if (!cpu_line(&b1, &a1)) return 1; nap(3); if (!cpu_line(&b2, &a2)) return 1; busy = a2 > a1 ? (b2 - b1) * 100.0 / (a2 - a1) : 0; }
    if (cost < 0) { printf("UNMEASURED %s (machine %.0f%% busy)\n", name, busy); return 3; }
    double after = busy + cost / cores; int ok = after <= budget; printf("%s %s: machine %.0f%% + %.1f%% = %.0f%% (budget %.0f%%)\n", ok ? "ADMIT" : "REFUSE", name, busy, cost / cores, after, budget); return ok ? 0 : 75;
}
