/* house_cpu_op: how much CPU does OUR footprint cost right now? (owner 2026-12-24: the dev box is the average customer machine; idle must stay at 10 to 15 percent, it used to be 5.)
 * Usage: house_cpu_op <house> [seconds, default 10]    Samples /proc/<pid>/stat (utime+stime+cutime+cstime) twice and prints, per program name, the CPU in percent of ONE core and the process count,
 *   then `TOTAL <x>% of one core = <y>% of the machine (<n> cores)`. A process is OURS when its working directory or command line contains the house path, or its name starts with one of: prisc, khtpm_, pchq_, bv_,
 *   chtpm_, cpu_guard, proc_mon, rpg_edit_hq, world_manager, huum_, hotbar_. This program itself, `claude` and `grok` (the agent CLIs) are never counted. Output: `<pct> <count> <name>` lines, biggest first, then TOTAL.
 * Exit 0, 2 usage. No writes. Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o house_cpu_op house_cpu_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#define MAXP 4096
typedef struct { int pid; unsigned long long t0, t1; char name[48]; int ok; } P;
static P ps_[MAXP]; static int np;
static int ours(int pid, const char *comm, const char *house) {
    static const char *pre[] = { "prisc", "khtpm_", "pchq_", "bv_", "chtpm_", "cpu_guard", "proc_mon", "rpg_edit_hq", "world_manager", "huum_", "hotbar_" };
    if (!strncmp(comm, "claude", 6) || !strncmp(comm, "grok", 4) || !strncmp(comm, "house_cpu_op", 12) || pid == getpid()) return 0;
    for (size_t i = 0; i < sizeof pre / sizeof *pre; i++) if (!strncmp(comm, pre[i], strlen(pre[i]))) return 1;
    char p[64], buf[4400]; ssize_t n; FILE *f;
    snprintf(p, sizeof p, "/proc/%d/cmdline", pid); f = fopen(p, "r"); if (f) { n = (ssize_t)fread(buf, 1, sizeof buf - 1, f); fclose(f); for (ssize_t i = 0; i < n; i++) if (!buf[i]) buf[i] = ' '; if (n > 0) { buf[n] = 0; if (strstr(buf, house)) return 1; } }
    snprintf(p, sizeof p, "/proc/%d/cwd", pid); n = readlink(p, buf, sizeof buf - 1); if (n > 0) { buf[n] = 0; if (strstr(buf, house)) return 1; }
    return 0;
}
static int readt(int pid, unsigned long long *t, char *comm, size_t cn) {
    char p[64], line[1024]; snprintf(p, sizeof p, "/proc/%d/stat", pid); FILE *f = fopen(p, "r"); if (!f) return 0;
    if (!fgets(line, sizeof line, f)) { fclose(f); return 0; } fclose(f);
    char *a = strchr(line, '('), *b = strrchr(line, ')'); if (!a || !b || b < a) return 0;
    if (comm) { size_t l = (size_t)(b - a - 1); if (l >= cn) l = cn - 1; memcpy(comm, a + 1, l); comm[l] = 0; }
    unsigned long long ut, st, cu, cs; if (sscanf(b + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu %llu %llu", &ut, &st, &cu, &cs) != 4) return 0;
    *t = ut + st + cu + cs; return 1;
}
int main(int argc, char **argv) {
    if (argc < 2) { fputs("usage: house_cpu_op <house> [seconds]\n", stderr); return 2; }
    int secs = argc > 2 ? atoi(argv[2]) : 10; if (secs < 1 || secs > 120) return 2;
    DIR *d = opendir("/proc"); if (!d) return 2; struct dirent *e;
    while ((e = readdir(d)) && np < MAXP) { int pid = atoi(e->d_name); if (pid <= 0) continue; char comm[48]; unsigned long long t;
        if (!readt(pid, &t, comm, sizeof comm) || !ours(pid, comm, argv[1])) continue;
        ps_[np].pid = pid; ps_[np].t0 = t; snprintf(ps_[np].name, sizeof ps_[np].name, "%s", comm); ps_[np].ok = 1; np++;
    }
    closedir(d); sleep((unsigned)secs);
    static char nm[256][48]; static double pct[256]; static int cnt[256]; int nn = 0; double total = 0; long hz = sysconf(_SC_CLK_TCK); if (hz < 1) hz = 100;
    for (int i = 0; i < np; i++) { unsigned long long t; char c[48]; if (!readt(ps_[i].pid, &t, c, sizeof c)) continue; double v = (double)(t - ps_[i].t0) / (double)hz / secs * 100.0; total += v; int k;
        for (k = 0; k < nn; k++) {
            if (!strcmp(nm[k], ps_[i].name)) break;
        }
        if (k == nn && nn < 256) { snprintf(nm[nn], 48, "%s", ps_[i].name); nn++; } if (k < 256) { pct[k] += v; cnt[k]++; } }
    for (;;) { int best = -1; for (int k = 0; k < nn; k++) if (cnt[k] > 0 && (best < 0 || pct[k] > pct[best])) best = k; if (best < 0) break; printf("%6.1f %3d %s\n", pct[best], cnt[best], nm[best]); cnt[best] = 0; }
    long cores = sysconf(_SC_NPROCESSORS_ONLN); if (cores < 1) cores = 1;
    printf("TOTAL %.1f%% of one core = %.1f%% of the machine (%ld cores)\n", total, total / (double)cores, cores); return 0;
}
