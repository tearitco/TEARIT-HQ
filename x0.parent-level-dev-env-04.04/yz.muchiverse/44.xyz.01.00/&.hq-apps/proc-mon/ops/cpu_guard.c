/* cpu_guard.c - always-on CPU safety guard for the house (2026-10-26).
 *
 * WHY: the machine (Surface Laptop 3, 8 threads) has hard-frozen five times
 * (2026-10-15/16/17 and 2026-10-26 22:35). Every boot's journal just stops:
 * no OOM, no panic, and the firmware does not enforce thermal limits
 * (03-pitfalls/hq-cpu-safety.md section 7). The cause is not proven, but sustained
 * all-core load is the likeliest trigger, and the only handle we have is to act
 * BEFORE the machine locks up. cpu_watch_daemon.sh only logged single processes and
 * was never started by anything; this replaces it.
 *
 * WHAT (one sample every sample_ms, default 2 s, reading /proc only - no forks):
 *   WARN  busy >= warn_pct (or die temp >= temp_warn_c) for warn_samples in a row:
 *         incident report (top processes), log line, toast. Kills nothing.
 *   ACT   busy >= act_pct (or temp >= temp_act_c) for act_samples in a row. One step, re-check, next step only if still hot (2026-12-28):
 *         1. AI workers (claude/opencode/cline by exe or argv): niced >= 5, under cli-hq, or headless under a house script.
 *            An interactive session (nice 0, not under cli-hq) is never ended, nor is any parent of it (its terminal, shell).
 *         2. Chrome: one heavy tab at a time, else the whole browser.
 *         3. heavy house work only (3D engines, builds, helper loops, batch jobs), biggest group first.
 *         then ASK (zenity, default No) about the biggest outside program. NEVER killed without a Yes.
 *   EMERGENCY (busy >= emergency_pct or die >= temp_emergency_c for emergency_samples, or a stall > emergency_stall_s):
 *         the same steps with shorter re-checks, plus 4: the rest of the house, keeping the taskbar, the voice window and voice_ear.
 *   Every ACT writes state/cpu_guard_alert.txt = "the house needs a CPU-safety review", with what each step ended.
 * EVIDENCE for the next freeze: state/cpu_guard_last.txt is rewritten every sample and
 * fdatasync'd every 3rd, so after a hard freeze it shows what the machine looked like in
 * its last seconds. A loop that wakes much later than asked is logged as STALL.
 *
 * Config (key=value, re-read every few samples): <house>/#.desktop/proc_mon_guard.pdl,
 * created with defaults on first run. dry_run=1 logs what would be killed and kills
 * nothing. Test hooks: CPU_GUARD_STATE (state dir), CPU_GUARD_ASK (program that exits
 * 0 for Yes, replaces zenity), CPU_GUARD_NOTIFY (program replacing notify-send).
 *
 * Usage: cpu_guard <house_root> [config_path]       (single instance: flock)
 * Build: gcc -O2 -Wall -Wextra -o ops/+x/cpu_guard.+x ops/cpu_guard.c  (guard.sh does it)
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAXP 8192

typedef struct {
    int pid, ppid, pgrp, uid;
    char comm[32];
    unsigned long long start;  /* with pid identifies a process (pid reuse) */
    unsigned long long ticks;  /* utime+stime+cutime+cstime: reaped children count (the world_manager lesson) */
    double pct;                /* percent of ONE core since the last sample */
    int cls;                   /* 0 = unknown yet, 1 = outside, 2 = house, 3 = protected */
} Proc;

static Proc cur[MAXP], prv[MAXP];
static int ncur, nprv;

typedef struct {
    int enabled, sample_ms, warn_pct, act_pct, warn_samples, act_samples;
    int temp_warn_c, temp_act_c, house_min_pct, ask_min_pct;
    int cooldown_s, ask_timeout_s, ask_cooldown_s, kill_house, dry_run;
    int proc_registry;                              /* run the process registry reaper + audit every stray_scan_s (proc_reg_op) */
    int stray_reap, stray_grace_s, stray_scan_s;   /* the stray reaper: no LyfeDesk window for stray_grace_s => end every house process */
     int kill_chrome_first;                          /* owner 2026-12-13: when the guard must act, end Chrome (SIGTERM, then SIGKILL) BEFORE any LyfeDesk process; the house is ended only if the load stays hot afterwards */
    /* owner 2026-12-14 ("cpu froze, add back the emergency free worker / lyfedesk kills, but only for emergencies"): the EMERGENCY tier above ACT */
    int emergency, emergency_pct, emergency_samples, temp_emergency_c, emergency_workers, emergency_house, emergency_cooldown_s, emergency_stall_s;
    int ai_workers, heavy_min_pct;   /* 2026-12-28: step 1 on/off; smallest step-3 group, percent of ONE core */
} Cfg;
static Cfg cfg;

static char house[PATH_MAX], cfg_path[PATH_MAX], state_dir[PATH_MAX];
static char log_path[PATH_MAX], last_path[PATH_MAX], alert_path[PATH_MAX], inc_dir[PATH_MAX];
static long hz;
static int ncpu;
static pid_t self_pid;
static int temp_fd = -1;

static double mono(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static void stamp(char *buf, size_t n, const char *fmt) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(buf, n, fmt, &tm);
}

static void logf_(const char *fmt, ...) {
    char ts[32], line[1024];
    stamp(ts, sizeof ts, "%Y-%m-%d %H:%M:%S");
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    struct stat st;
    if (stat(log_path, &st) == 0 && st.st_size > (1 << 20)) {  /* keep one old generation */
        char old[PATH_MAX + 8];
        snprintf(old, sizeof old, "%s.1", log_path);
        rename(log_path, old);
    }
    FILE *f = fopen(log_path, "a");
    if (!f) return;
    fprintf(f, "%s | %s\n", ts, line);
    fflush(f);
    fsync(fileno(f));  /* a log line that dies in the page cache is useless after a freeze */
    fclose(f);
}

static void cfg_defaults(void) {
    cfg = (Cfg){1, 2000, 70, 85, 3, 5, 85, 92, 20, 15, 120, 90, 600, 1, 0, 1, 1, 120, 30, 1, 1, 97, 3, 95, 1, 1, 60, 8, 1, 10};
}

static void cfg_load(void) {
    FILE *f = fopen(cfg_path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (line[0] == '#' || !eq) continue;
        *eq = 0;
        int v = atoi(eq + 1);
        if (!strcmp(line, "enabled")) cfg.enabled = v;
        else if (!strcmp(line, "sample_ms")) cfg.sample_ms = v < 500 ? 500 : v;  /* never poll faster than 2 Hz */
        else if (!strcmp(line, "warn_pct")) cfg.warn_pct = v;
        else if (!strcmp(line, "act_pct")) cfg.act_pct = v;
        else if (!strcmp(line, "warn_samples")) cfg.warn_samples = v < 1 ? 1 : v;
        else if (!strcmp(line, "act_samples")) cfg.act_samples = v < 1 ? 1 : v;
        else if (!strcmp(line, "temp_warn_c")) cfg.temp_warn_c = v;
        else if (!strcmp(line, "temp_act_c")) cfg.temp_act_c = v;
        else if (!strcmp(line, "house_min_pct")) cfg.house_min_pct = v;
        else if (!strcmp(line, "ask_min_pct")) cfg.ask_min_pct = v;
        else if (!strcmp(line, "cooldown_s")) cfg.cooldown_s = v;
        else if (!strcmp(line, "ask_timeout_s")) cfg.ask_timeout_s = v < 10 ? 10 : v;
        else if (!strcmp(line, "ask_cooldown_s")) cfg.ask_cooldown_s = v;
        else if (!strcmp(line, "kill_house")) cfg.kill_house = v;
        else if (!strcmp(line, "kill_chrome_first")) cfg.kill_chrome_first = v;
        else if (!strcmp(line, "dry_run")) cfg.dry_run = v;
        else if (!strcmp(line, "emergency")) cfg.emergency = v;
        else if (!strcmp(line, "emergency_pct")) cfg.emergency_pct = v;
        else if (!strcmp(line, "emergency_samples")) cfg.emergency_samples = v < 2 ? 2 : v;   /* never a single noisy sample */
        else if (!strcmp(line, "temp_emergency_c")) cfg.temp_emergency_c = v;
        else if (!strcmp(line, "emergency_workers")) cfg.emergency_workers = v;
        else if (!strcmp(line, "emergency_house")) cfg.emergency_house = v;
        else if (!strcmp(line, "emergency_cooldown_s")) cfg.emergency_cooldown_s = v < 20 ? 20 : v;
        else if (!strcmp(line, "emergency_stall_s")) cfg.emergency_stall_s = v < 5 ? 5 : v;
        else if (!strcmp(line, "ai_workers")) cfg.ai_workers = v;
        else if (!strcmp(line, "heavy_min_pct")) cfg.heavy_min_pct = v < 1 ? 1 : v;
        else if (!strcmp(line, "proc_registry")) cfg.proc_registry = v;
        else if (!strcmp(line, "stray_reap")) cfg.stray_reap = v;
        else if (!strcmp(line, "stray_grace_s")) cfg.stray_grace_s = v < 30 ? 30 : v;   /* never less than 30 s: a restart must not look like a close */
        else if (!strcmp(line, "stray_scan_s")) cfg.stray_scan_s = v < 5 ? 5 : v;
    }
    fclose(f);
}

static void cfg_seed(void) {
    if (access(cfg_path, F_OK) == 0) return;
    FILE *f = fopen(cfg_path, "w");
    if (!f) return;
    fprintf(f,
        "# proc-mon CPU guard (ops/cpu_guard.c). Percentages are of the WHOLE machine (all threads).\n"
        "# Re-read while running. Docs: 03-pitfalls/hq-cpu-safety.md section 8.\n"
        "enabled=%d\nsample_ms=%d\n"
        "# WARN: report + toast, kills nothing\nwarn_pct=%d\nwarn_samples=%d\ntemp_warn_c=%d\n"
        "# ACT, one step per re-check: AI workers, Chrome, heavy house work (heavy_min_pct of one core), then ASK. EMERGENCY adds the rest of the house\n"
        "act_pct=%d\nact_samples=%d\ntemp_act_c=%d\n"
        "# the house is only blamed (and ended) when it uses at least this share of the machine\n"
        "house_min_pct=%d\n"
        "# an outside program is only offered for killing when it uses at least this share\n"
        "ask_min_pct=%d\n"
        "cooldown_s=%d\nask_timeout_s=%d\nask_cooldown_s=%d\n"
        "kill_house=%d\n# 1 = log what would be killed, kill nothing\ndry_run=%d\n"
        "# stray reaper: with no LyfeDesk window anywhere for stray_grace_s seconds, end every house process (the taskbar leftovers too). Off: stray_reap=0 or a file #.desktop/stray_reap_off\n"
        "# process registry (proc_reg_op): end rows whose owner is gone, and audit house processes that have no row (logged only)\nproc_registry=%d\nstray_reap=%d\nstray_grace_s=%d\nstray_scan_s=%d\n",
        cfg.enabled, cfg.sample_ms, cfg.warn_pct, cfg.warn_samples, cfg.temp_warn_c, cfg.act_pct,
        cfg.act_samples, cfg.temp_act_c, cfg.house_min_pct, cfg.ask_min_pct, cfg.cooldown_s,
        cfg.ask_timeout_s, cfg.ask_cooldown_s, cfg.kill_house, cfg.dry_run, cfg.proc_registry, cfg.stray_reap, cfg.stray_grace_s, cfg.stray_scan_s);
    fclose(f);
}

/* ---- sensors ---- */

static int read_cpu_busy(unsigned long long *busy, unsigned long long *total) {
    char buf[512];
    int fd = open("/proc/stat", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    ssize_t n = read(fd, buf, sizeof buf - 1);
    close(fd);
    if (n <= 0) return -1;
    buf[n] = 0;
    unsigned long long v[8] = {0};
    if (sscanf(buf, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]) < 4)
        return -1;
    unsigned long long idle = v[3] + v[4];  /* idle + iowait: waiting on disk is not CPU load */
    unsigned long long all = 0;
    for (int i = 0; i < 8; i++) all += v[i];
    *busy = all - idle;
    *total = all;
    return 0;
}

static void temp_open(void) {
    char p[96], name[32];
    for (int i = 0; i < 16 && temp_fd < 0; i++) {
        snprintf(p, sizeof p, "/sys/class/hwmon/hwmon%d/name", i);
        int fd = open(p, O_RDONLY | O_CLOEXEC);
        if (fd < 0) continue;
        ssize_t n = read(fd, name, sizeof name - 1);
        close(fd);
        if (n <= 0) continue;
        name[n] = 0;
        if (strncmp(name, "k10temp", 7) && strncmp(name, "coretemp", 8)) continue;
        snprintf(p, sizeof p, "/sys/class/hwmon/hwmon%d/temp1_input", i);
        temp_fd = open(p, O_RDONLY | O_CLOEXEC);
    }
}

static double read_temp(void) {
    char b[24];
    if (temp_fd < 0) return -1;
    ssize_t n = pread(temp_fd, b, sizeof b - 1, 0);
    if (n <= 0) return -1;
    b[n] = 0;
    return atoi(b) / 1000.0;
}

/* ---- process table ---- */

static int read_file(const char *path, char *buf, size_t cap) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    ssize_t n = read(fd, buf, cap - 1);
    close(fd);
    if (n < 0) return -1;
    buf[n] = 0;
    return (int)n;
}

static void scan_procs(void) {
    memcpy(prv, cur, sizeof(Proc) * ncur);
    nprv = ncur;
    ncur = 0;
    DIR *d = opendir("/proc");
    if (!d) return;
    struct dirent *e;
    char path[64], buf[1024];
    while ((e = readdir(d)) && ncur < MAXP) {
        if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
        snprintf(path, sizeof path, "/proc/%s/stat", e->d_name);
        int fd = open(path, O_RDONLY | O_CLOEXEC);
        if (fd < 0) continue;
        struct stat st;
        fstat(fd, &st);
        ssize_t n = read(fd, buf, sizeof buf - 1);
        close(fd);
        if (n <= 0) continue;
        buf[n] = 0;
        char *lp = strchr(buf, '('), *rp = strrchr(buf, ')');
        if (!lp || !rp || rp < lp) continue;
        Proc *p = &cur[ncur];
        memset(p, 0, sizeof *p);
        p->pid = atoi(e->d_name);
        p->uid = (int)st.st_uid;
        size_t cl = (size_t)(rp - lp - 1);
        if (cl >= sizeof p->comm) cl = sizeof p->comm - 1;
        memcpy(p->comm, lp + 1, cl);
        long long ut, stt, cut, cst;
        unsigned long long start;
        char state;
        if (sscanf(rp + 2, "%c %d %d %*d %*d %*d %*u %*u %*u %*u %*u %lld %lld %lld %lld %*d %*d %*d %*d %llu", &state, &p->ppid,
                   &p->pgrp, &ut, &stt, &cut, &cst, &start) < 8)
            continue;
        if (state == 'Z') continue;
        p->start = start;
        p->ticks = (unsigned long long)(ut + stt + (cut > 0 ? cut : 0) + (cst > 0 ? cst : 0));
        ncur++;
    }
    closedir(d);
}

#ifdef GUARD_TEST_NICE
/* cpu_guard_harness.c only: rows "pid nice pct" in GUARD_TEST_NICE_FILE; pct < 0 = use the measured one */
static int test_row(int pid, int *nice_v, double *pct) {
    const char *f = getenv("GUARD_TEST_NICE_FILE");
    FILE *m = f ? fopen(f, "r") : NULL;
    int q, v, hit = 0;
    double c;
    while (m && fscanf(m, "%d %d %lf", &q, &v, &c) == 3) if (q == pid) { *nice_v = v; *pct = c; hit = 1; }
    if (m) fclose(m);
    return hit;
}
static double test_pct(int pid) { int v; double c; return test_row(pid, &v, &c) ? c : -1; }
#endif

static void compute_deltas(double dt) {
    for (int i = 0; i < ncur; i++) {
        Proc *p = &cur[i];
        for (int j = 0; j < nprv; j++) {
            Proc *q = &prv[j];
            if (q->pid == p->pid && q->start == p->start) {
                p->pct = (p->ticks >= q->ticks ? (double)(p->ticks - q->ticks) : 0) * 100.0 / ((double)hz * dt);
                p->cls = q->cls;  /* classification is cached for the life of the process */
                break;
            }
        }
#ifdef GUARD_TEST_NICE   /* harness only: fake CPU figures, so no test ever makes real load */
        double fake_pct = test_pct(p->pid);
        if (fake_pct >= 0) p->pct = fake_pct;
#endif
    }
}

/* ---- classification: house / protected / outside ---- */

static int under_house(const char *path) {
    size_t hl = strlen(house);
    return strncmp(path, house, hl) == 0 && (path[hl] == '/' || path[hl] == 0);
}

static const char *protected_pats[] = {"khtpm_taskbar_manager_main", "khtpm_strip_parser", "run_khtpm_strip.sh",
                                       "khtpm_strip_header.xhtpm", "khtpm_strip_bottom.xhtpm", "livedesk_splash", "cpu_guard", NULL};
static const char *system_comms[] = {"systemd", "(sd-pam)", "gnome-shell", "gnome-session-b", "Xorg", "Xwayland", "gdm", "gdm3", "dbus-daemon",
                                     "pipewire", "pipewire-pulse", "wireplumber", "pulseaudio", "claude", "sshd", "login", "NetworkManager", "bash-login", NULL};

static int cmdline_of(int pid, char *out, size_t cap) { /* argv[0] and argv[1] only: "bash -c <text mentioning X>" must not look like X */
    char path[48], raw[1024];
    snprintf(path, sizeof path, "/proc/%d/cmdline", pid);
    int n = read_file(path, raw, sizeof raw);
    out[0] = 0;
    if (n <= 0) return 0;
    size_t l0 = strlen(raw);
    snprintf(out, cap, "%s", raw);
    if ((int)l0 + 1 < n) snprintf(out + l0, cap - l0, " %s", raw + l0 + 1);
    return 1;
}

/* sh/bash/dash running a house .sh script (NOT "sh -c ...": an agent's tool shell is "-c") */
static int is_house_script_host(int pid, const char *comm) {
    if (strcmp(comm, "sh") && strcmp(comm, "bash") && strcmp(comm, "dash")) return 0;
    char path[48], raw[4096], cwd[PATH_MAX];
    snprintf(path, sizeof path, "/proc/%d/cmdline", pid);
    int n = read_file(path, raw, sizeof raw);
    if (n <= 0) return 0;
    const char *arg = NULL;
    for (int off = (int)strlen(raw) + 1; off < n; off += (int)strlen(raw + off) + 1) {
        if (!strcmp(raw + off, "-c")) return 0;
        if (raw[off] == '-') continue;
        arg = raw + off;
        break;
    }
    if (!arg) return 0;
    if (arg[0] == '/') return under_house(arg);
    snprintf(path, sizeof path, "/proc/%d/cwd", pid);
    ssize_t l = readlink(path, cwd, sizeof cwd - 1);
    if (l <= 0) return 0;
    cwd[l] = 0;
    return under_house(cwd);
}

static int is_ai(int pid);
static void exe_of(int pid, char *out, size_t cap);

static void classify_all(void) {
    /* protected process groups: the desktop shell and everything it spawned in its group */
    static int shell_pgrp[64];
    int nsp = 0;
    char cl[2048];
    for (int i = 0; i < ncur; i++) {
        Proc *p = &cur[i];
        if (p->cls) continue;
        cmdline_of(p->pid, cl, sizeof cl);
        int prot = p->pid == self_pid || p->pid <= 2;
        for (int k = 0; protected_pats[k] && !prot; k++) if (strstr(cl, protected_pats[k]) || strstr(p->comm, protected_pats[k])) prot = 1;
        if (prot) { p->cls = 3; if (nsp < 64 && p->pid != self_pid && p->pgrp > 1) shell_pgrp[nsp++] = p->pgrp; }
    }
    for (int i = 0; i < ncur; i++) {
        Proc *p = &cur[i];
        if (p->cls) continue;
        int prot = 0;
        for (int k = 0; k < nsp; k++) if (p->pgrp == shell_pgrp[k]) prot = 1;
        for (int k = 0; system_comms[k] && !prot; k++) if (!strcmp(p->comm, system_comms[k])) prot = 1;
        if (prot) { p->cls = 3; continue; }
        char path[48], exe[PATH_MAX];
        snprintf(path, sizeof path, "/proc/%d/exe", p->pid);
        ssize_t l = readlink(path, exe, sizeof exe - 1);
        if (l > 0) {
            exe[l] = 0;
            char *del = strstr(exe, " (deleted)");  /* session binary copies are deleted while running */
            if (del) *del = 0;
            if (under_house(exe)) { p->cls = 2; continue; }
        }
        p->cls = is_house_script_host(p->pid, p->comm) ? 2 : 1;
    }
    for (int i = 0; i < ncur; i++) if (is_ai(cur[i].pid)) cur[i].cls = 3;
}

static int is_ancestor_protected(int pid) { /* never end the guard's own ancestors */
    for (int i = 0; i < ncur; i++) if (cur[i].pid == self_pid) {
        int q = cur[i].ppid, guard = 0;
        while (q > 1 && guard++ < 64) {
            if (q == pid) return 1;
            int nx = 0;
            for (int j = 0; j < ncur; j++) if (cur[j].pid == q) { nx = cur[j].ppid; break; }
            q = nx;
        }
    }
    return 0;
}

/* ---- reporting ---- */

static int cmp_pct(const void *a, const void *b) {
    double x = cur[*(const int *)a].pct, y = cur[*(const int *)b].pct;
    return x < y ? 1 : x > y ? -1 : 0;
}

typedef struct { char name[32]; double pct; int n; } Group;

static int outside_groups(Group *g, int cap) {  /* same-comm outside processes summed (Chrome = dozens of pids) */
    int ng = 0;
    for (int i = 0; i < ncur; i++) {
        Proc *p = &cur[i];
        if (p->cls != 1 || p->uid != (int)getuid() || p->pct <= 0) continue;
        int k;
        for (k = 0; k < ng; k++) if (!strcmp(g[k].name, p->comm)) break;
        if (k == ng) { if (ng == cap) continue; snprintf(g[ng].name, sizeof g[ng].name, "%s", p->comm); g[ng].pct = 0; g[ng].n = 0; ng++; }
        g[k].pct += p->pct;
        g[k].n++;
    }
    for (int a = 0; a < ng; a++) for (int b = a + 1; b < ng; b++) if (g[b].pct > g[a].pct) { Group t = g[a]; g[a] = g[b]; g[b] = t; }
    return ng;
}

static double house_core_pct(void) {
    double s = 0;
    for (int i = 0; i < ncur; i++) if (cur[i].cls == 2) s += cur[i].pct;
    return s;
}

static const char *friendly(const char *comm) {
    if (!strcmp(comm, "chrome")) return "Google Chrome";
    if (!strcmp(comm, "firefox") || !strcmp(comm, "firefox-bin")) return "Firefox";
    return comm;
}

static void write_incident(const char *level, double busy, double temp, double base, char *summary, size_t scap) {
    static int idx[MAXP];
    for (int i = 0; i < ncur; i++) idx[i] = i;
    qsort(idx, ncur, sizeof idx[0], cmp_pct);
    char ts[32], path[PATH_MAX + 64];
    stamp(ts, sizeof ts, "%Y%m%d-%H%M%S");
    snprintf(path, sizeof path, "%s/%s-%s.txt", inc_dir, ts, level);
    FILE *f = fopen(path, "w");
    Group g[48];
    int ng = outside_groups(g, 48);
    double hp = house_core_pct();
    if (f) {
        fprintf(f, "%s  machine busy %.0f%% (normal ~%.0f%%)  die temp %.0f C  house uses %.0f%% of one core = %.0f%% of the machine\n\n",
                level, busy, base, temp, hp, hp / ncpu);
        fprintf(f, "TOP PROCESSES (percent of ONE core; inclusive of reaped children)\n  pid      cpu%%   class    comm / exe\n");
        for (int r = 0; r < 14 && r < ncur && cur[idx[r]].pct > 0.5; r++) {
            Proc *p = &cur[idx[r]];
            char ep[48], exe[PATH_MAX] = "";
            snprintf(ep, sizeof ep, "/proc/%d/exe", p->pid);
            ssize_t l = readlink(ep, exe, sizeof exe - 1);
            exe[l > 0 ? l : 0] = 0;
            const char *rel = under_house(exe) ? exe + strlen(house) + 1 : exe;
            fprintf(f, "  %-8d %-6.0f %-8s %s  %s\n", p->pid, p->pct, p->cls == 2 ? "HOUSE" : p->cls == 3 ? "protect" : "outside", p->comm, rel);
        }
        fprintf(f, "\nOUTSIDE PROGRAMS BY NAME (all pids summed)\n");
        for (int k = 0; k < ng && k < 6; k++) fprintf(f, "  %-24s %5.0f%% of one core, %d processes\n", g[k].name, g[k].pct, g[k].n);
        fclose(f);
    }
    int off = snprintf(summary, scap, "busy %.0f%% (normal ~%.0f%%), %.0f C. house %.0f%% of machine.", busy, base, temp, hp / ncpu);
    for (int k = 0; k < ng && k < 3 && off < (int)scap - 40; k++)
        off += snprintf(summary + off, scap - off, " %s %.0f%%;", friendly(g[k].name), g[k].pct);
    /* keep the newest 40 reports */
    DIR *d = opendir(inc_dir);
    if (d) {
        static char names[400][40];
        int nn = 0;
        struct dirent *e;
        while ((e = readdir(d)) && nn < 400) if (e->d_name[0] != '.') snprintf(names[nn++], 40, "%s", e->d_name);
        closedir(d);
        for (int a = 0; a < nn; a++) for (int b = a + 1; b < nn; b++) if (strcmp(names[b], names[a]) < 0) { char t[40]; memcpy(t, names[a], 40); memcpy(names[a], names[b], 40); memcpy(names[b], t, 40); }
        for (int a = 0; a < nn - 40; a++) { char rp[PATH_MAX + 64]; snprintf(rp, sizeof rp, "%s/%s", inc_dir, names[a]); unlink(rp); }
    }
}

/* ---- children: toast and ask ---- */

static pid_t ask_pid = -1;
static char ask_group[32];
static double ask_deadline;

static pid_t spawn(char *const argv[]) {
    pid_t c = fork();
    if (c == 0) {
        setsid();
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) { dup2(dn, 0); dup2(dn, 1); dup2(dn, 2); }
        execvp(argv[0], argv);
        _exit(127);
    }
    return c;
}

static void toast(const char *urgency, const char *title, const char *body) {
    const char *prog = getenv("CPU_GUARD_NOTIFY");
    char *argv[] = {(char *)(prog ? prog : "notify-send"), "-u", (char *)urgency, "-a", "LyfeDesk CPU guard", (char *)title, (char *)body, NULL};
    spawn(argv);
}

static void ask_kill(const Group *g, double busy) {
    char text[600], tmo[16];
    snprintf(text, sizeof text,
             "The machine has been at %.0f%% CPU and may freeze.\n\n%s is the biggest program outside LyfeDesk: %.0f%% of one core across %d processes.\n\n"
             "Kill it now? (No / no answer = nothing is killed.)",
             busy, friendly(g->name), g->pct, g->n);
    snprintf(tmo, sizeof tmo, "--timeout=%d", cfg.ask_timeout_s);
    const char *prog = getenv("CPU_GUARD_ASK");
    char title[80];
    snprintf(title, sizeof title, "--title=LyfeDesk CPU guard");
    char okl[64], cal[32] = "--cancel-label=Leave it";
    snprintf(okl, sizeof okl, "--ok-label=Kill %s", friendly(g->name));
    char *argv_z[] = {"zenity", "--question", "--icon-name=dialog-warning", title, okl, cal, tmo, "--no-wrap", NULL, NULL};
    char textarg[640];
    snprintf(textarg, sizeof textarg, "--text=%s", text);
    argv_z[8] = textarg;
    char *argv_t[] = {(char *)prog, (char *)g->name, NULL};
    ask_pid = spawn(prog ? argv_t : argv_z);
    snprintf(ask_group, sizeof ask_group, "%s", g->name);
    ask_deadline = mono() + cfg.ask_timeout_s + 5;
    logf_("ASK | %s (%.0f%% of one core, %d procs) - waiting for an answer, default is No", g->name, g->pct, g->n);
}

/* ---- killing ---- */

static int still_same(int pid, unsigned long long start) {
    char path[48], buf[1024];
    snprintf(path, sizeof path, "/proc/%d/stat", pid);
    if (read_file(path, buf, sizeof buf) <= 0) return 0;
    char *rp = strrchr(buf, ')');
    unsigned long long s;
    return rp && sscanf(rp + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %*u %*u %*d %*d %*d %*d %*d %*d %llu", &s) == 1 && s == start;
}

typedef struct { int pid; unsigned long long start; } Victim;
static int blocked;  /* the guard itself slept inside kill_set: the next interval is not a machine stall */
/* ---- what may be ended, and in what order (2026-12-28) ---------------------------------------------------------------------------------
 * 2026-12-28 21:04: AI worker sessions were the load (112 %), Chrome 38 %. The guard ended Chrome, then 41 house processes: voice window, terminals,
 * desktop. The workers were never a target. Order now, one step per re-check, stop as soon as it is cool:
 *   1. AI workers (claude / opencode / cline): niced >= 5, or under cli-hq, or headless under a house script. An interactive session
 *      (nice 0, not under cli-hq) is NEVER ended, on any path.
 *   2. Chrome: one heavy tab at a time, else the whole browser (as before).
 *   3. heavy non-essential house processes (3D engines, builds, helper loops), biggest first, one group at a time.
 *   4. EMERGENCY tier only: the rest of the house, keeping the taskbar, the voice window and voice_ear. */

static void exe_of(int pid, char *out, size_t cap) {
    char path[48];
    snprintf(path, sizeof path, "/proc/%d/exe", pid);
    ssize_t l = readlink(path, out, cap - 1);
    out[l > 0 ? l : 0] = 0;
    char *del = strstr(out, " (deleted)");
    if (del) *del = 0;
}
static const char *base_of(const char *p) {
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}
/* the whole command line, NULs turned into spaces; returns the offset of argv[1] (0 = none) */
static int full_cmdline(int pid, char *out, size_t cap) {
    char path[48];
    snprintf(path, sizeof path, "/proc/%d/cmdline", pid);
    int n = read_file(path, out, cap);
    if (n <= 0) { out[0] = 0; return 0; }
    int a1 = (int)strlen(out) + 1;
    for (int i = 0; i + 1 < n; i++) if (!out[i]) out[i] = ' ';
    return a1 < n ? a1 : 0;
}

static int is_ai_name(const char *s) {
    return !strcmp(s, "claude") || !strcmp(s, "opencode") || !strcmp(s, "cline");
}
static int is_ai(int pid) { /* by exe / argv, never comm: claude's comm is often its version ("2.1.358") */
    char exe[PATH_MAX], path[48], raw[4096];
    exe_of(pid, exe, sizeof exe);
    if (strstr(exe, "/claude/versions/") || is_ai_name(base_of(exe))) return 1;
    snprintf(path, sizeof path, "/proc/%d/cmdline", pid);
    int n = read_file(path, raw, sizeof raw);
    if (n <= 0) return 0;
    if (is_ai_name(base_of(raw))) return 1;
    const char *b = base_of(exe);
    if (strcmp(b, "node") && strcmp(b, "nodejs") && strcmp(b, "bun")) return 0;
    int a1 = (int)strlen(raw) + 1;
    if (a1 >= n) return 0;
    const char *s = raw + a1;
    return is_ai_name(base_of(s)) || strstr(s, "/claude-code/") || strstr(s, "/cline/") || strstr(s, "/opencode");
}

static void tty_nice_of(int pid, int *tty, int *nice_v) {
    char path[48], buf[1024];
    *tty = 0; *nice_v = 0;
    snprintf(path, sizeof path, "/proc/%d/stat", pid);
    if (read_file(path, buf, sizeof buf) <= 0) return;
    char *rp = strrchr(buf, ')');
    int t = 0;
    long nv = 0;
    if (rp && sscanf(rp + 1, " %*c %*d %*d %*d %d %*d %*u %*u %*u %*u %*u %*u %*u %*d %*d %*d %ld", &t, &nv) == 2) { *tty = t; *nice_v = (int)nv; }
#ifdef GUARD_TEST_NICE   /* cpu_guard_harness.c only: it cannot lower its own niceness, so a file of "pid nice" rows stands in */
    {
        int v;
        double c;
        if (test_row(pid, &v, &c)) *nice_v = v;
    }
#endif
}
static int nice_of(int pid) {
    int t, n;
    tty_nice_of(pid, &t, &n);
    return n;
}

static int cur_index(int pid) {
    for (int i = 0; i < ncur; i++) if (cur[i].pid == pid) return i;
    return -1;
}

/* why this AI process may be ended, or NULL: it is (or may be) the owner's / boss's own session */
static const char *worker_reason(int i) {
    int tty, nv;
    tty_nice_of(cur[i].pid, &tty, &nv);
    if (nv >= 5) return "niced";
    int script = 0;
    char cli[PATH_MAX + 32], exe[PATH_MAX];
    snprintf(cli, sizeof cli, "%s/&.hq-apps/cli-hq/", house);
    for (int q = cur[i].ppid, g = 0; q > 1 && g++ < 64;) {
        int j = cur_index(q);
        if (j < 0) break;
        exe_of(q, exe, sizeof exe);
        if (!strncmp(exe, cli, strlen(cli))) return "under cli-hq";
        if (is_house_script_host(q, cur[j].comm)) script = 1;
        q = cur[j].ppid;
    }
    return script && !tty ? "headless, under a house script" : NULL;
}

/* does pid host an AI session we may not end (its terminal, shell, ...)? Ending a parent hangs the session up, so those are kept too. */
static int hosts_session(int pid) {
    for (int i = 0; i < ncur; i++) {
        if (!is_ai(cur[i].pid) || worker_reason(i)) continue;
        for (int q = cur[i].ppid, g = 0; q > 1 && g++ < 64;) {
            if (q == pid) return 1;
            int j = cur_index(q);
            if (j < 0) break;
            q = cur[j].ppid;
        }
    }
    return 0;
}

/* the taskbar, the voice window and voice_ear: kept even in the emergency tier */
static int is_essential(int pid) {
    char exe[PATH_MAX], cl[4096];
    exe_of(pid, exe, sizeof exe);
    const char *b = base_of(exe);
    if (!strncmp(b, "voice_ear", 9) || !strncmp(b, "khtpm_taskbar_manager", 21) || !strncmp(b, "khtpm_strip_parser", 18)) return 1;
    full_cmdline(pid, cl, sizeof cl);
    return strstr(cl, "khtpm_strip_header.xhtpm") || strstr(cl, "khtpm_strip_bottom.xhtpm") || strstr(cl, "run_khtpm_strip.sh") || strstr(cl, "/&.hq-apps/voice");
}

/* ---- what was ended, by name, for the log and the toast ---- */

static struct { char name[48]; int n; } tally[24];
static int ntally;
static void tally_add(const char *name) {
    int k;
    for (k = 0; k < ntally; k++) if (!strcmp(tally[k].name, name)) break;
    if (k == ntally) {
        if (ntally == 24) return;
        snprintf(tally[k].name, sizeof tally[k].name, "%.47s", name);
        tally[k].n = 0;
        ntally++;
    }
    tally[k].n++;
}
static const char *tally_str(void) {
    static char s[600];
    int off = 0;
    s[0] = 0;
    for (int k = 0; k < ntally && off < (int)sizeof s - 64; k++)
        off += snprintf(s + off, sizeof s - off, "%s%s x%d", k ? ", " : "", tally[k].name, tally[k].n);
    return s;
}

/* log one target; unless dry_run, SIGTERM it and remember it. Returns 1 (a target, also in a dry run). */
static int end_one(const Proc *p, const char *why, Victim *v, int *nv) {
    char exe[PATH_MAX];
    exe_of(p->pid, exe, sizeof exe);
    const char *name = exe[0] ? base_of(exe) : p->comm;
    if (strstr(exe, "/claude/versions/")) name = "claude";
    logf_("%s | %s pid=%d %.0f%% %s", cfg.dry_run ? "WOULD-KILL" : "KILL", why, p->pid, p->pct, name);
    tally_add(name);
    if (cfg.dry_run || *nv >= MAXP) return 1;
    v[*nv].pid = p->pid; v[*nv].start = p->start; (*nv)++;
    kill(p->pid, SIGTERM);
    return 1;
}
static void end_finish(const Victim *v, int nv, const char *why) {
    if (!nv) return;
    usleep(1500000);
    blocked = 1;
    int hard = 0;
    for (int i = 0; i < nv; i++) if (still_same(v[i].pid, v[i].start)) { kill(v[i].pid, SIGKILL); hard++; }
    logf_("KILLED | %s: %d ended, %d needed SIGKILL", why, nv, hard);
}


/* 2026-12-23 (owner: "collab didn't restart with reset"): the guard ended the co-lab window with the rest of the house at 23:57, and the reset that followed saved the layout AFTER the kill, so the window was never remembered.
 * Fix, half 1: before the first house kill of an event, save the window layout while the windows still exist (win_layout_op save), then write the marker #.desktop/window_layout.guard_killed.
 * Half 2 is in $.crypts/button.sh: layout_save skips while the marker exists, layout_restore clears it. At most one save per 10 minutes (the second kill of an event must not overwrite the good file with a degraded one). */
static void save_layout_before_kill(void) {
    static time_t last;
    time_t now = time(NULL);
    if (last && now - last < 600) return;
    last = now;
    char op[PATH_MAX + 64], out[PATH_MAX + 64], mk[PATH_MAX + 64];
    snprintf(op, sizeof op, "%s/&.widgits/_shared-lib/ops/+x/win_layout_op.+x", house);
    snprintf(out, sizeof out, "%s/#.desktop/window_layout.pdl", house);
    snprintf(mk, sizeof mk, "%s/#.desktop/window_layout.guard_killed", house);
    if (access(op, X_OK)) { logf_("LAYOUT | no win_layout_op, the window layout was not saved before the kill"); return; }
    pid_t c = fork();
    if (c < 0) return;
    if (c == 0) {
        int dn = open("/dev/null", O_RDWR);
        if (dn >= 0) { dup2(dn, 0); dup2(dn, 1); dup2(dn, 2); }
        setenv("DISPLAY", ":0", 0);
        execl(op, op, "save", house, out, "--xgeom", (char *)NULL);
        _exit(127);
    }
    int st = 0, done = 0;
    for (int i = 0; i < 30 && !done; i++) { if (waitpid(c, &st, WNOHANG) == c) done = 1; else usleep(100000); }
    if (!done) { kill(c, SIGKILL); waitpid(c, &st, 0); logf_("LAYOUT | the layout save timed out (3 s), killing on"); return; }
    if (WIFEXITED(st) && WEXITSTATUS(st) == 0) {
        FILE *m = fopen(mk, "w");
        if (m) { fprintf(m, "%ld\n", (long)now); fclose(m); }
        logf_("LAYOUT | saved the window layout before the kill, marker written");
    } else logf_("LAYOUT | the layout save failed (exit %d), killing on", WIFEXITED(st) ? WEXITSTATUS(st) : -1);
}

/* end every process of a class (or every outside process of one name). Returns how many were (dry run: would be) ended. */
static int kill_set(int cls, const char *only_comm, int scripts_first, const char *why, int spare_essential) {
    if (cls == 2 && !cfg.dry_run) save_layout_before_kill();
    static Victim v[MAXP];
    int nv = 0, n = 0;
    for (int pass = 0; pass < (scripts_first ? 2 : 1); pass++) {
        for (int i = 0; i < ncur; i++) {
            Proc *p = &cur[i];
            if (p->cls != cls || p->pid == self_pid || is_ancestor_protected(p->pid) || is_ai(p->pid)) continue;  /* AI sessions: step 1 only */
            if (hosts_session(p->pid)) continue;
            if (spare_essential && is_essential(p->pid)) continue;
            if (only_comm) {
                if (p->uid != (int)getuid()) continue;
                if (!strcmp(only_comm, "chrome")) {  /* the binary, not just a comm anybody can set */
                    char exe[PATH_MAX];
                    exe_of(p->pid, exe, sizeof exe);
                    if (strcmp(base_of(exe), "chrome")) continue;
                } else if (strcmp(p->comm, only_comm)) continue;
            }
            int host = !strcmp(p->comm, "sh") || !strcmp(p->comm, "bash") || !strcmp(p->comm, "dash");
            if (scripts_first && ((pass == 0) != host)) continue;
            n += end_one(p, why, v, &nv);
        }
        if (scripts_first && pass == 0 && nv && !cfg.dry_run) usleep(300000);  /* hosts first: nothing may respawn what we end next */
    }
    end_finish(v, nv, why);
    return n;
}

/* owner 2026-12-24 ("it should kill chrome before lifedesk, and even an individual tab if possible"): end ONE Chrome tab, the heaviest renderer process (a tab or an extension host runs as `chrome --type=renderer`), not the whole browser. Only a renderer using at least 25 percent of a core counts as the culprit; if no single one does (the load is spread over many tabs) this returns 0 and the caller falls back to the old whole-Chrome step. LyfeDesk is never touched here. */
static int kill_chrome_tab(const char *why) {
    int best = -1; double bp = 0;
    for (int i = 0; i < ncur; i++) {
        Proc *p = &cur[i];
        if (p->cls != 1 || p->uid != (int)getuid() || p->pid == self_pid || p->pct < 25.0) continue;
        char exe[PATH_MAX];
        exe_of(p->pid, exe, sizeof exe);
        if (strcmp(base_of(exe), "chrome")) continue;
        char path[64], cl[1024]; size_t n = 0; snprintf(path, sizeof path, "/proc/%d/cmdline", p->pid);
        FILE *f = fopen(path, "r"); if (f) { n = fread(cl, 1, sizeof cl - 1, f); fclose(f); }
        for (size_t k = 0; k < n; k++) { if (!cl[k]) cl[k] = ' '; }
        cl[n] = 0;
        if (!strstr(cl, "--type=renderer")) continue;
        if (p->pct > bp) { bp = p->pct; best = i; }
    }
    if (best < 0) return 0;
    Proc *p = &cur[best];
    logf_("%s | %s pid=%d %.0f%% one chrome tab (renderer)", cfg.dry_run ? "WOULD-KILL" : "KILL", why, p->pid, p->pct);
    tally_add("chrome tab");
    if (cfg.dry_run) return 1;
    unsigned long long st = p->start; int pid = p->pid;
    kill(pid, SIGTERM); usleep(1500000); blocked = 1;
    int hard = 0; if (still_same(pid, st)) { kill(pid, SIGKILL); hard++; }
    logf_("KILLED | %s: one tab ended (%d needed SIGKILL)", why, hard);
    return 1;
}

/* ---- step 1: AI workers ---- */
static int kill_ai_workers(void) {
    static Victim v[MAXP];
    int nv = 0, n = 0;
    for (int i = 0; i < ncur; i++) {
        Proc *p = &cur[i];
        if (p->pid == self_pid || p->pid <= 2 || p->uid != (int)getuid() || is_ancestor_protected(p->pid) || !is_ai(p->pid)) continue;
        const char *r = worker_reason(i);
        if (!r) continue;
        char why[96];
        snprintf(why, sizeof why, "step 1, AI worker (%s)", r);
        n += end_one(p, why, v, &nv);
    }
    end_finish(v, nv, "step 1, AI workers");
    return n;
}

/* ---- step 3: heavy non-essential processes, one group (same binary name) at a time ---- */
static const char *heavy_names[] = {"bv_render_3d", "bv_gpu_raymarch", "bv_dispatch",                                  /* 3D engines */
                                    "prisc+x", "chtpm_rgb_render", "pc_clock_daemon", "pc_trigger_watc", "pchq_board_proj", "lc_clock", /* helper loops */
                                    "kilo", "oc_job_op", "kokoro_local", "video_op", "scene_shot", "cpu_gate", NULL};   /* batch jobs */
static const char *build_names[] = {"gcc", "cc1", "cc1plus", "clang", "make", "collect2", "ld", "ld.bfd", "as", "ffmpeg", NULL};

/* the group name if p is a step-3 candidate. Builds and batch jobs live outside the house: they count when they work in it,
 * and in the emergency tier also when they are niced >= 10 (the house batch convention). */
static int heavy_name(const Proc *p, int emergency, char *out, size_t cap) {
    if (p->cls == 3 || p->pid == self_pid || p->pid <= 2 || p->uid != (int)getuid() || is_ancestor_protected(p->pid) || is_ai(p->pid) || is_essential(p->pid) || hosts_session(p->pid)) return 0;
    char exe[PATH_MAX], cwd[PATH_MAX], path[48], cl[4096];
    exe_of(p->pid, exe, sizeof exe);
    const char *b = base_of(exe);
    snprintf(path, sizeof path, "/proc/%d/cwd", p->pid);
    ssize_t l = readlink(path, cwd, sizeof cwd - 1);
    cwd[l > 0 ? l : 0] = 0;
    int in_house = p->cls == 2 || under_house(cwd);
    int a1 = full_cmdline(p->pid, cl, sizeof cl);
    int hit = 0;
    for (int k = 0; heavy_names[k] && !hit; k++) {
        size_t nl = strlen(heavy_names[k]);
        if (!strncmp(b, heavy_names[k], nl) && in_house) hit = 1;
        /* a script run by an interpreter (python kokoro_local.py): look at argv[1] only */
        if (!hit && a1 && in_house && !strncmp(base_of(cl + a1), heavy_names[k], nl)) { b = heavy_names[k]; hit = 1; }
    }
    for (int k = 0; build_names[k] && !hit; k++) if (!strcmp(b, build_names[k]) && (in_house || (emergency && nice_of(p->pid) >= 10))) hit = 1;
    if (!hit && emergency && cfg.emergency_workers && !under_house(exe) && strcmp(b, "chrome") && p->pct >= 25.0 && nice_of(p->pid) >= 10) hit = 1;
    if (!hit) return 0;
    snprintf(out, cap, "%.47s", b);
    return 1;
}

typedef struct {
    int on, emergency, step, tabs, actions, nskip;
    double at;               /* next re-check */
    char skip[48][48];       /* step-3 groups already handled (a respawn or a dry run must not be picked twice) */
} Ladder;
static Ladder lad;

static int kill_heavy_group(double hshare) {
    static Group g[64];
    static int owner[MAXP];   /* group index of cur[i], -1 = not a candidate */
    int ng = 0;
    for (int i = 0; i < ncur; i++) {
        owner[i] = -1;
        char name[48];
        if (!heavy_name(&cur[i], lad.emergency, name, sizeof name)) continue;
        /* owner 2026-12-14: a house that is a small share of the machine is not blamed, except in an emergency */
        if (cur[i].cls == 2 && !lad.emergency && hshare < cfg.house_min_pct) continue;
        int skip = 0, k;
        for (k = 0; k < lad.nskip; k++) if (!strcmp(lad.skip[k], name)) skip = 1;
        if (skip) continue;
        for (k = 0; k < ng; k++) if (!strncmp(g[k].name, name, sizeof g[k].name - 1)) break;
        if (k == ng) { if (ng == 64) continue; snprintf(g[ng].name, sizeof g[ng].name, "%.31s", name); g[ng].pct = 0; g[ng].n = 0; ng++; }
        g[k].pct += cur[i].pct;
        g[k].n++;
        owner[i] = k;
    }
    int best = -1;
    for (int k = 0; k < ng; k++) if (g[k].pct >= cfg.heavy_min_pct && (best < 0 || g[k].pct > g[best].pct)) best = k;
    if (best < 0 || lad.nskip >= 48) return 0;
    snprintf(lad.skip[lad.nskip++], sizeof lad.skip[0], "%s", g[best].name);
    if (!cfg.dry_run) save_layout_before_kill();
    static Victim v[MAXP];
    int nv = 0, n = 0;
    char why[96];
    snprintf(why, sizeof why, "step 3, heavy group %.31s (%.0f%% of a core)", g[best].name, g[best].pct);
    for (int i = 0; i < ncur; i++) if (owner[i] == best) n += end_one(&cur[i], why, v, &nv);
    end_finish(v, nv, why);
    return n;
}

/* run the next step that has something to end. Returns that step's number, or 0 when the ladder is used up. */
static int ladder_next(int *count) {
    ntally = 0;
    *count = 0;
    if (lad.step == 1) {
        lad.step = 2;
        if (cfg.ai_workers && (*count = kill_ai_workers())) return 1;
    }
    if (lad.step == 2) {
        if (cfg.kill_chrome_first) {
            if (lad.tabs < (cfg.dry_run ? 1 : 3) && kill_chrome_tab("step 2, one chrome tab (owner rule 2026-12-24)")) { lad.tabs++; *count = 1; return 2; }
            if (!lad.tabs) {
                lad.step = 3;
                if ((*count = kill_set(1, "chrome", 0, "step 2, chrome (owner rule 2026-12-13)", 0))) return 2;
            }
        }
        lad.step = 3;
    }
    if (lad.step == 3) {
        if (cfg.kill_house && (*count = kill_heavy_group(house_core_pct() / ncpu))) return 3;
        lad.step = 4;
    }
    if (lad.step == 4) {
        lad.step = 5;
        if (lad.emergency && cfg.emergency && cfg.emergency_house && cfg.kill_house &&
            (*count = kill_set(2, NULL, 1, "step 4, EMERGENCY: rest of the house (taskbar and voice kept)", 1))) return 4;
    }
    return 0;
}

/* ---- main loop ---- */

/* ---- stray reaper (2026-11-02) --------------------------------------------------------------------------------------------------------
 * Owner: "we need to guard in code so no more strays get created". Strays kept showing up after every window was closed (an orphaned picker manager, a board's
 * daemon + clock replaying for hours, a taskbar manager with no strip, an engine stack). The guard is the one process that survives quit/reset, so it is the
 * independent backstop: when NO LyfeDesk window exists anywhere (no khtpm_core_render under this house) and nothing is starting up (splash, button.sh, launcher,
 * build) for stray_grace_s seconds (default 120, minimum 30: a restart takes seconds), every remaining house process is ended, the taskbar leftovers included
 * (they are 'protected' from the CPU kill, but without a strip they are strays). Never touches: the guard itself and its ancestors, the splash, anything outside
 * the house. Off: stray_reap=0 in proc_mon_guard.pdl, or the file #.desktop/stray_reap_off. Dry run follows dry_run=1. Standard: 03-pitfalls/hq-cpu-safety.md */
static const char *taskbar_leftover_pats[] = {"khtpm_taskbar_manager_main", "khtpm_strip_parser", "run_khtpm_strip.sh", NULL};
static const char *starting_pats[] = {"livedesk_splash", "button.sh", "livedesk-launch.sh", "boot-splash.sh", "build_khtpm_strip.sh", "compile-runner.sh", "crypt_autostart", NULL};
static double stray_since = 0, stray_next = 0;
static void stray_tick_inner(double now) {
    if (!cfg.stray_reap || now < stray_next) return;
    stray_next = now + cfg.stray_scan_s;
    char off[PATH_MAX + 40];
    snprintf(off, sizeof off, "%s/#.desktop/stray_reap_off", house);
    if (access(off, F_OK) == 0) { stray_since = 0; return; }
    scan_procs();
    for (int i = 0; i < ncur; i++) cur[i].cls = 0;
    classify_all();
    int windows = 0, starting = 0, cand = 0;
    char cl[2048], exe[PATH_MAX], path[64];
    for (int i = 0; i < ncur; i++) {
        Proc *p = &cur[i];
        if (!strncmp(p->comm, "khtpm_core_re", 13)) {
            snprintf(path, sizeof path, "/proc/%d/exe", p->pid);
            ssize_t l = readlink(path, exe, sizeof exe - 1);
            if (l > 0) { exe[l] = 0; char *del = strstr(exe, " (deleted)"); if (del) *del = 0; if (under_house(exe)) windows++; }
        }
        if (p->cls != 1 && p->cls != 3 && p->cls != 2) continue;
        cmdline_of(p->pid, cl, sizeof cl);
        if (p->cls != 1) for (int k = 0; starting_pats[k]; k++) if (strstr(cl, starting_pats[k])) { starting++; break; }
    }
    if (windows || starting) { stray_since = 0; return; }
    for (int i = 0; i < ncur; i++) {
        Proc *p = &cur[i];
        if (p->pid == self_pid || is_ancestor_protected(p->pid)) continue;
        if (p->cls == 3) {      /* protected shell pieces: only the taskbar leftovers count as strays, never the guard / splash */
            cmdline_of(p->pid, cl, sizeof cl);
            if (strstr(cl, "cpu_guard") || strstr(cl, "livedesk_splash")) continue;
            int hit = 0;
            for (int k = 0; taskbar_leftover_pats[k]; k++) if (strstr(cl, taskbar_leftover_pats[k]) || strstr(p->comm, taskbar_leftover_pats[k])) hit = 1;
            if (hit) { p->cls = 2; cand++; }
        } else if (p->cls == 2) cand++;
    }
    if (!cand) { stray_since = 0; return; }
    if (stray_since == 0) { stray_since = now; logf_("STRAY | no LyfeDesk window, %d house processes left: reaping in %d s unless a window opens", cand, cfg.stray_grace_s); return; }
    if (now - stray_since < cfg.stray_grace_s) return;
    char why[96];
    snprintf(why, sizeof why, "stray, no LyfeDesk window for %d s", (int)(now - stray_since));
    int n = kill_set(2, NULL, 1, why, 0);
    logf_("STRAY | reaped %d stray house processes (%s)", n, cfg.dry_run ? "dry run" : "ended");
    stray_since = 0;
}

/* the reaper scans and classifies on its own copy: the main loop's cur/prv are the CPU sampler's (deltas between two scans), so save and restore them */
static void stray_tick(double now) {
    if (!cfg.stray_reap || now < stray_next) return;
    static Proc keep_cur[MAXP], keep_prv[MAXP];
    int kc = ncur, kp = nprv;
    memcpy(keep_cur, cur, sizeof(Proc) * (size_t)ncur);
    memcpy(keep_prv, prv, sizeof(Proc) * (size_t)nprv);
    stray_tick_inner(now);
    memcpy(cur, keep_cur, sizeof(Proc) * (size_t)kc); ncur = kc;
    memcpy(prv, keep_prv, sizeof(Proc) * (size_t)kp); nprv = kp;
}

/* ---- process registry (2026-11-02): the guard's side of PROC-REGISTRY-STANDARD-AND-REFACTOR-PLAN ------------------------------------------------
 * "If it's not a file, it's a lie": the registry file #.desktop/proc_registry.pdl is the source of truth. Plain fork/exec of the one op (no header, nothing linked).
 * The guard registers ITSELF (lifetime house), then every stray_scan_s: (1) reap-orphans: a registered process whose owner has been gone 20 s is ended; (2) audit:
 * house processes with no row are counted, logged when the count changes, and listed in #.desktop/proc_violations.txt. AUDIT ONLY: nothing unregistered is ended
 * by this pass (the window-based stray reaper above is the backstop) until the audit has been clean for a normal day. */
static int run_op(const char *const *argv, char *out, size_t cap, int *code) {
    int pfd[2]; if (pipe(pfd) != 0) return -1;
    pid_t pid = fork();
    if (pid < 0) { close(pfd[0]); close(pfd[1]); return -1; }
    if (pid == 0) { dup2(pfd[1], 1); int nul = open("/dev/null", O_WRONLY); if (nul >= 0) dup2(nul, 2); close(pfd[0]); close(pfd[1]); execv(argv[0], (char *const *)argv); _exit(127); }
    close(pfd[1]);
    size_t used = 0; ssize_t n;
    while (out && used + 1 < cap && (n = read(pfd[0], out + used, cap - used - 1)) > 0) used += (size_t)n;
    if (out) out[used] = 0;
    close(pfd[0]);
    int st = 0; waitpid(pid, &st, 0);
    if (code) *code = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    return 0;
}
static char reg_op[PATH_MAX + 64];
static void registry_self_register(void) {
    snprintf(reg_op, sizeof reg_op, "%s/&.widgits/_shared-lib/ops/+x/proc_reg_op.+x", house);
    if (access(reg_op, X_OK) != 0) { reg_op[0] = 0; return; }
    char pid[16]; snprintf(pid, sizeof pid, "%d", (int)self_pid);
    const char *av[] = {reg_op, house, "register", pid, "house", "0", "daemon", "proc-mon", "cpu-guard", "./cpu_guard.+x", NULL};
    int code = 0; run_op(av, NULL, 0, &code);
}
static double registry_next = 0; static int registry_last_violations = -1;
static void registry_tick(double now) {
    if (!cfg.proc_registry || !reg_op[0] || now < registry_next) return;
    registry_next = now + cfg.stray_scan_s;
    char out[4096]; int code = 0;
    const char *ro[] = {reg_op, house, "reap-orphans", "300", "20", NULL};
    if (!cfg.dry_run && run_op(ro, out, sizeof out, &code) == 0) { int n = atoi(out); if (n > 0) logf_("REGISTRY | ended %d registered processes whose owner is gone", n); }
    char au[8192]; code = 0;
    const char *ad[] = {reg_op, house, "audit", "20", NULL};
    if (run_op(ad, au, sizeof au, &code) == 0 && (code == 0 || code == 3)) {
        int v = 0; const char *p = strstr(au, "violations="); if (p) v = atoi(p + 11);
        if (v != registry_last_violations) {
            registry_last_violations = v;
            char first[160] = ""; const char *vl = strstr(au, "VIOLATION"); if (vl) { size_t k = strcspn(vl, "\n"); if (k > 150) k = 150; memcpy(first, vl, k); first[k] = 0; }
            logf_("AUDIT | %d house processes have no row in proc_registry.pdl (audit only, see #.desktop/proc_violations.txt)%s%s", v, v ? "; first: " : "", first);
        }
    }
}

/* ---- runtime-file hygiene (2026-11-02) ----------------------------------------------------------------------------------------------
 * The renderer's frame snapshots (#.desktop/ascii_frames/<pid>.<seq>.objects.pdl / .receipt.pdl) are meant to be capped at 50 by the renderer
 * itself, but its trim silently stopped once index.txt outgrew a buffer: 1.68M files, 7.6 GB, disk 94% full before anyone saw it. This is the
 * independent second guard. Every 2 minutes: count the folder; over FRAME_MAX files, delete snapshot files untouched for FRAME_AGE_S seconds
 * (at most FRAME_PASS per pass, so one pass never stalls the box) and log it. Only names of the exact snapshot shape are ever removed, and
 * only inside this house's #.desktop/ascii_frames. Also warns (log + alert file) when the disk is nearly full. Standard:
 * HQ-IQ-BOOK 03-pitfalls/RUNTIME-FILE-GROWTH-STANDARD.md */
#define FRAME_MAX 3000
#define FRAME_AGE_S 900
#define FRAME_PASS 20000
#define DISK_WARN_GB 5.0
static int is_snapshot_name(const char *n) {   /* <digits>.<digits>.objects.pdl | .receipt.pdl */
    const char *p = n;
    int d1 = 0, d2 = 0;
    while (isdigit((unsigned char)*p)) { p++; d1++; }
    if (!d1 || *p != '.') return 0;
    p++;
    while (isdigit((unsigned char)*p)) { p++; d2++; }
    if (!d2 || *p != '.') return 0;
    p++;
    return strcmp(p, "objects.pdl") == 0 || strcmp(p, "receipt.pdl") == 0;
}
/* Per-pid runtime files whose process is gone: <dir>/<prefix><digits><suffix> is removed when /proc/<pid> does not exist. The shape is exact
 * (prefix + all digits + suffix) so no other file can match. At most FRAME_PASS per call. Returns how many were removed. */
static int dead_pid_sweep(const char *sub, const char *prefix, const char *suffix) {
    char dir[PATH_MAX + 64];
    snprintf(dir, sizeof dir, "%s/%s", house, sub);
    DIR *d = opendir(dir);
    if (!d) return 0;
    size_t pl = strlen(prefix), sl = strlen(suffix);
    int removed = 0;
    struct dirent *e;
    while ((e = readdir(d)) && removed < FRAME_PASS) {
        size_t nl = strlen(e->d_name);
        if (nl <= pl + sl || strncmp(e->d_name, prefix, pl) != 0 || strcmp(e->d_name + nl - sl, suffix) != 0) continue;
        int digits = 1;
        for (size_t i = pl; i < nl - sl; i++) if (!isdigit((unsigned char)e->d_name[i])) { digits = 0; break; }
        if (!digits) continue;
        char pp[64], fp[PATH_MAX + 300];
        struct stat st;
        snprintf(pp, sizeof pp, "/proc/%.*s", (int)(nl - sl - pl), e->d_name + pl);
        if (stat(pp, &st) == 0) continue;   /* process still alive: keep */
        snprintf(fp, sizeof fp, "%s/%s", dir, e->d_name);
        if (unlink(fp) == 0) removed++;
    }
    closedir(d);
    return removed;
}

/* A dead writer must not leave a lying number (2026-11-03: the guard ended the taskbar manager as a stray; #.desktop/load_state.txt stayed at `load_label=!%95` for 90 minutes, so every board's `%` tab
 * read 95 % on a machine at 6 %). The manager is the only writer of that file: when no process named khtpm_taskbar_m exists, a non-empty label is rewritten empty (the tabs have show="${load_ok}", so empty = hidden). */
static int comm_alive(const char *comm15) {
    DIR *d = opendir("/proc"); if (!d) return 1; struct dirent *e; int found = 0;      /* unreadable /proc: assume alive, do nothing */
    while (!found && (e = readdir(d))) { if (e->d_name[0] < '1' || e->d_name[0] > '9') continue; char p[64], cm[32] = ""; snprintf(p, sizeof p, "/proc/%s/comm", e->d_name); FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(cm, sizeof cm, f)) { cm[strcspn(cm, "\n")] = 0; if (!strncmp(cm, comm15, 15)) found = 1; } fclose(f); }
    closedir(d); return found;
}
static int clear_stale_label(const char *path, int writer_alive) {
    if (writer_alive) return 0; FILE *f = fopen(path, "r"); if (!f) return 0; char ln[128]; int has = 0; while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "load_label=", 11) && ln[11] != '\n' && ln[11] != 0) has = 1; fclose(f);
    if (!has) return 0; char tmp[PATH_MAX + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *o = fopen(tmp, "w"); if (!o) return 0; fputs("load_label=\nload_ok=\nload_warn=\n", o); fclose(o); return rename(tmp, path) == 0;
}
/* Second guard for files with a writer-side cap (RUNTIME-FILE-GROWTH-STANDARD.md): if one is past `cap` bytes the writer's cap failed (old binary, dead trim): keep the last `keep` bytes, line aligned.
 * 2026-11-04: window debug logs (kh_focus_debug.log, 16 MB seen) and the h-ai active-session pointer (derived data: past 16 KB it is simply removed, hai_op rewrites it). Returns 1 when it acted. */
static int trim_tail(const char *path, long cap, long keep) {
    struct stat st; if (lstat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= cap) return 0;
    FILE *f = fopen(path, "r"); if (!f) return 0; if (fseek(f, -keep, SEEK_END) != 0) { fclose(f); return 0; }
    char *b = malloc((size_t)keep + 1); if (!b) { fclose(f); return 0; } size_t n = fread(b, 1, (size_t)keep, f); fclose(f); b[n] = 0; char *nl = memchr(b, '\n', n); char *st2 = nl ? nl + 1 : b;
    char tmp[PATH_MAX + 8]; snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *o = fopen(tmp, "w"); int ok = 0; if (o) { fwrite(st2, 1, n - (size_t)(st2 - b), o); fclose(o); ok = rename(tmp, path) == 0; } free(b); return ok; }
static void trim_debug_logs(void) {
    char ap[PATH_MAX]; snprintf(ap, sizeof ap, "%s/@.apps", house); DIR *d = opendir(ap); int n = 0, nl = 0; char p[PATH_MAX + 300];
    snprintf(p, sizeof p, "%s/_.monads/_.livedesk-taskbar/kh_focus_debug.log", house); n += trim_tail(p, 1024 * 1024, 128 * 1024);
    if (d) { struct dirent *e; while ((e = readdir(d))) { if (e->d_name[0] == '.') continue; snprintf(p, sizeof p, "%s/%s/board/kh_focus_debug.log", ap, e->d_name); n += trim_tail(p, 1024 * 1024, 128 * 1024); snprintf(p, sizeof p, "%s/%s/kh_focus_debug.log", ap, e->d_name); n += trim_tail(p, 1024 * 1024, 128 * 1024);
            snprintf(p, sizeof p, "%s/%s/state/clock_root/#.desktop/clocks/schedule_ledger.txt", ap, e->d_name); nl += trim_tail(p, 1024 * 1024, 128 * 1024); } closedir(d); }      /* a game clock that is not running cannot compact its own ledger (lc_clock does it at 256 KB while running): the recurrence cursor is the LAST row per reminder id, which the tail keeps */
    if (n) logf_("HYGIENE | trimmed %d window debug log(s) past 1 MB to their last 128 KB (kh_focus_debug.log: the writer-side cap did not hold)", n);
    if (nl) logf_("HYGIENE | trimmed %d clock schedule_ledger.txt file(s) past 1 MB to their last 128 KB (dormant game clocks)", nl);
    {   /* 2026-11-04: pet_post_audit.txt (every pet post attempt, written by pet_post.+x in the chat node) - second guard besides the writer's own cap; also its pending file */
        DIR *hd = opendir(house); int na = 0; if (hd) { struct dirent *he; while ((he = readdir(hd))) if (!strncmp(he->d_name, "044.pal-chat-irc", 16)) { snprintf(p, sizeof p, "%s/%s/pet_post_audit.txt", house, he->d_name); na += trim_tail(p, 1024 * 1024, 128 * 1024); snprintf(p, sizeof p, "%s/%s/pet_post_pending.txt", house, he->d_name); na += trim_tail(p, 256 * 1024, 32 * 1024); } closedir(hd); }
        if (na) logf_("HYGIENE | trimmed %d pet_post audit/pending file(s) (audit past 1 MB, pending past 256 KB)", na); }
    snprintf(p, sizeof p, "%s/&.widgits/concept-bank/state/tool_log.txt", house); if (trim_tail(p, 1024 * 1024, 128 * 1024)) logf_("HYGIENE | tool_log.txt was past 1 MB (writer cap: RULE tool_log_max_rows): trimmed to its last 128 KB");   /* tool_log_op second guard, 2026-11-22 */
    snprintf(p, sizeof p, "%s/#.desktop/active_session.pdl", house); struct stat st; if (lstat(p, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 16 * 1024 && unlink(p) == 0) logf_("HYGIENE | active_session.pdl was %ld bytes (cap 16 KB): removed, hai_op rewrites it", (long)st.st_size); }
/* 2026-12-24 (owner: "kill stray orphans"; found three times in one day): a 3D engine whose window is gone keeps running for hours when its session folder was deleted (its working directory then reads "(deleted)"). End such an engine of OURS (SIGTERM, never SIGKILL), at most once a sweep, only when it is older than 60 s. Nothing else is touched. */
static void reap_orphan_engines(void) {
    DIR *d = opendir("/proc"); if (!d) return;
    struct dirent *e; int n = 0;
    while ((e = readdir(d))) {
        int pid = atoi(e->d_name); if (pid <= 1 || pid == self_pid) continue;
        char p[64], comm[64] = "", cwd[PATH_MAX + 16]; snprintf(p, sizeof p, "/proc/%d/comm", pid);
        FILE *f = fopen(p, "r"); if (!f) continue; if (fgets(comm, sizeof comm, f)) comm[strcspn(comm, "\n")] = 0; fclose(f);
        if (strncmp(comm, "bv_render_3d", 12)) continue;
        snprintf(p, sizeof p, "/proc/%d/cwd", pid); ssize_t k = readlink(p, cwd, sizeof cwd - 1); if (k <= 0) continue; cwd[k] = 0;
        if (!strstr(cwd, "(deleted)")) continue;
        struct stat st; snprintf(p, sizeof p, "/proc/%d", pid); if (stat(p, &st) != 0 || st.st_uid != getuid() || time(NULL) - st.st_mtime < 60) continue;
        logf_("HYGIENE | orphan 3D engine pid=%d (its session folder is deleted): SIGTERM", pid);
        if (!cfg.dry_run) kill(pid, SIGTERM);
        if (++n >= 4) break;
    }
    closedir(d);
}
static void hygiene_sweep(void) {
    reap_orphan_engines();
    trim_debug_logs();
    { char lp[PATH_MAX]; snprintf(lp, sizeof lp, "%s/#.desktop/load_state.txt", house); if (clear_stale_label(lp, comm_alive("khtpm_taskbar_m"))) logf_("HYGIENE | load_state.txt held a label but no taskbar manager is running: cleared (a dead writer must not show a number)"); }
    char dir[PATH_MAX + 32];
    snprintf(dir, sizeof dir, "%s/#.desktop/ascii_frames", house);
    DIR *d = opendir(dir);
    int total = 0;
    if (d) {
        struct dirent *e;
        while ((e = readdir(d))) total++;
        if (total > FRAME_MAX) {
            rewinddir(d);
            time_t now = time(NULL);
            int removed = 0;
            while ((e = readdir(d)) && removed < FRAME_PASS) {
                if (!is_snapshot_name(e->d_name)) continue;
                char fp[PATH_MAX + 300];
                struct stat st;
                snprintf(fp, sizeof fp, "%s/%s", dir, e->d_name);
                if (lstat(fp, &st) == 0 && S_ISREG(st.st_mode) && now - st.st_mtime > FRAME_AGE_S && unlink(fp) == 0) removed++;
            }
            logf_("HYGIENE | ascii_frames had %d entries (cap %d): removed %d snapshot files older than %d s", total, FRAME_MAX, removed, FRAME_AGE_S);
        }
        closedir(d);
    }
    {   /* dead-pid leftovers: relay files, per-window frame/history files, window registries */
        static const char *rules[][3] = {
            {"#.desktop/entity_menu_history", "", ".txt"},
            {"#.desktop", "entity_menu_frame_", ".txt"},
            {"#.desktop", "taskbar_settings_frame_", ".txt"},
            {"#.desktop", "livedesk_hq_windows_", ".txt"},
            {"#.desktop", "livedesk_hq_restore_", ".txt"},
            {"#.desktop/ascii_frames", "", ".frame_history.txt"},
            {"#.desktop/ascii_frames", "", ".frame.txt"},
            {"#.desktop/ascii_frames", "", ".pulse.txt"},
        };
        int n = 0;
        for (size_t i = 0; i < sizeof rules / sizeof rules[0]; i++) n += dead_pid_sweep(rules[i][0], rules[i][1], rules[i][2]);
        if (n > 0) logf_("HYGIENE | removed %d per-pid files of processes that no longer exist", n);
    }
    {   /* second guard for #.desktop/heavy_runs.txt (written by ops/cpu_gate.c, which trims it to 200 rows itself): past 64 KB keep only the last 100 rows (RUNTIME-FILE-GROWTH-STANDARD.md) */
        char hp[PATH_MAX + 32]; struct stat hs; snprintf(hp, sizeof hp, "%s/#.desktop/heavy_runs.txt", house);
        if (stat(hp, &hs) == 0 && hs.st_size > 65536) {
            FILE *hf = fopen(hp, "r"); static char hrows[100][300]; int hn = 0, hw = 0;
            if (hf) { char ln[300]; while (fgets(ln, sizeof ln, hf)) { snprintf(hrows[hw], sizeof hrows[0], "%s", ln); hw = (hw + 1) % 100; hn++; } fclose(hf); }
            int cnt = hn < 100 ? hn : 100, from = hn < 100 ? 0 : hw; char tp[PATH_MAX + 40]; snprintf(tp, sizeof tp, "%s.tmp", hp); FILE *ho = fopen(tp, "w");
            if (ho) { for (int k = 0; k < cnt; k++) fputs(hrows[(from + k) % 100], ho); if (fclose(ho) == 0 && rename(tp, hp) == 0) logf_("HYGIENE | heavy_runs.txt was %ld bytes: kept the last %d rows", (long)hs.st_size, cnt); else remove(tp); }
        }
    }
    struct statvfs vf;
    if (statvfs(house, &vf) == 0) {
        double free_gb = (double)vf.f_bavail * (double)vf.f_frsize / 1073741824.0;
        static int warned = 0;
        if (free_gb < DISK_WARN_GB && !warned) {
            warned = 1;
            logf_("HYGIENE | disk nearly full: %.1f GB free under the house", free_gb);
            char ap[PATH_MAX + 40];
            snprintf(ap, sizeof ap, "%s/disk_alert.txt", state_dir);
            FILE *f = fopen(ap, "w");
            if (f) { fprintf(f, "disk nearly full: %.1f GB free. Check #.desktop/ascii_frames and 03-pitfalls/RUNTIME-FILE-GROWTH-STANDARD.md. Delete this file when handled.\n", free_gb); fclose(f); }
        } else if (free_gb >= DISK_WARN_GB * 2) warned = 0;
    }
}

int main(int argc, char **argv) {
    if (argc < 2 || !realpath(argv[1], house)) { fprintf(stderr, "usage: cpu_guard <house_root> [config]\n"); return 2; }
    self_pid = getpid();
    hz = sysconf(_SC_CLK_TCK);
    ncpu = (int)sysconf(_SC_NPROCESSORS_ONLN);
    if (ncpu < 1) ncpu = 1;
    snprintf(cfg_path, sizeof cfg_path, "%s", argc > 2 ? argv[2] : "");
    if (!cfg_path[0]) snprintf(cfg_path, sizeof cfg_path, "%s/#.desktop/proc_mon_guard.pdl", house);
    const char *sd = getenv("CPU_GUARD_STATE");
    snprintf(state_dir, sizeof state_dir, "%s", sd ? sd : "");
    if (!state_dir[0]) snprintf(state_dir, sizeof state_dir, "%s/&.hq-apps/proc-mon/state", house);
    snprintf(inc_dir, sizeof inc_dir, "%s/incidents", state_dir);
    snprintf(log_path, sizeof log_path, "%s/cpu_guard.log", state_dir);
    snprintf(last_path, sizeof last_path, "%s/cpu_guard_last.txt", state_dir);
    snprintf(alert_path, sizeof alert_path, "%s/cpu_guard_alert.txt", state_dir);
    mkdir(state_dir, 0755);
    mkdir(inc_dir, 0755);

    char lockp[PATH_MAX + 32];
    snprintf(lockp, sizeof lockp, "%s/.cpu_guard.lock", state_dir);
    int lk = open(lockp, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (lk < 0 || flock(lk, LOCK_EX | LOCK_NB) != 0) return 0;  /* already running */

    cfg_defaults();
    cfg_seed();
    cfg_load();
    temp_open();
    signal(SIGPIPE, SIG_IGN);
    registry_self_register();
    logf_("START | pid=%d house=%s threads=%d temp=%s warn=%d%% act=%d%% dry_run=%d", self_pid, house, ncpu, temp_fd >= 0 ? "k10temp" : "none",
          cfg.warn_pct, cfg.act_pct, cfg.dry_run);

    unsigned long long pb = 0, pt = 0;
    read_cpu_busy(&pb, &pt);
    scan_procs();
    double t_prev = mono(), t_next = t_prev, baseline = -1;
    int warn_n = 0, act_n = 0, cool_n = 0, tick = 0, in_episode = 0, need_ask = 0;
    double cooldown_until = 0, ask_cooldown_until = 0, recheck_at = 0;
    int em_n = 0, em_stall = 0;   /* the EMERGENCY tier */
    double em_cool = 0;
    double hygiene_at = 0;
    int last_fd = open(last_path, O_WRONLY | O_CREAT | O_CLOEXEC, 0644);
    char summary[700];

    for (;;) {
        t_next += cfg.sample_ms / 1000.0;
        double now = mono();
        if (t_next > now) {
            struct timespec ts = {(time_t)(t_next - now), (long)(((t_next - now) - (long)(t_next - now)) * 1e9)};
            nanosleep(&ts, NULL);
        } else t_next = now;
        now = mono();
        double dt = now - t_prev;
        t_prev = now;
        if (blocked) blocked = 0;
        else if (dt > 3.0 * cfg.sample_ms / 1000.0)
            logf_("STALL | the guard slept %.1fs (asked for %.1fs): the machine was nearly frozen", dt, cfg.sample_ms / 1000.0);
        if (dt > cfg.emergency_stall_s) em_stall = 1;   /* a sleep of more than emergency_stall_s with nothing of ours blocking = the machine was nearly frozen */
        if (++tick % 5 == 0) cfg_load();
        if (now >= hygiene_at) { hygiene_at = now + 120.0; hygiene_sweep(); }
        stray_tick(now);   /* independent of enabled, like the hygiene sweep */
        registry_tick(now);   /* independent of enabled: disk hygiene is not a CPU decision */
        if (!cfg.enabled) { read_cpu_busy(&pb, &pt); continue; }

        unsigned long long b, t;
        if (read_cpu_busy(&b, &t) || t == pt) continue;
        double busy = (double)(b - pb) * 100.0 / (double)(t - pt);
        pb = b; pt = t;
        double temp = read_temp();
        scan_procs();
        compute_deltas(dt);
        baseline = baseline < 0 ? busy : baseline + (busy - baseline) / 300.0;  /* ~10 minute memory = "normal" */

        /* reap toasts and the ask */
        int st;
        pid_t w;
        while ((w = waitpid(-1, &st, WNOHANG)) > 0) {
            if (w != ask_pid) continue;
            int code = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
            ask_pid = -1;
            if (code == 0) {
                classify_all();
                logf_("ANSWER | Yes - ending %s", ask_group);
                int n = kill_set(1, ask_group, 0, "outside program, owner said Yes", 0);
                char msg[160];
                snprintf(msg, sizeof msg, "%s %d %s processes at your request.", cfg.dry_run ? "Dry run, would have ended" : "Ended", n, friendly(ask_group));
                toast("normal", "LyfeDesk CPU guard", msg);
            } else logf_("ANSWER | %s (exit %d) - nothing killed", code == 5 ? "timed out" : "No", code);
        }
        if (ask_pid > 0 && now > ask_deadline) { kill(ask_pid, SIGKILL); logf_("ANSWER | dialog never answered - nothing killed"); }

        int warm = busy >= cfg.warn_pct || (temp > 0 && temp >= cfg.temp_warn_c);
        int hot = busy >= cfg.act_pct || (temp > 0 && temp >= cfg.temp_act_c);
        warn_n = warm ? warn_n + 1 : 0;
        act_n = hot ? act_n + 1 : 0;
        cool_n = busy < cfg.warn_pct - 15 && !(temp > 0 && temp >= cfg.temp_warn_c - 5) ? cool_n + 1 : 0;  /* calm needs the die cool too */

        if (last_fd >= 0) {  /* last-seconds evidence for a hard freeze */
            char rec[200];
            int ti = 0;
            for (int i = 1; i < ncur; i++) if (cur[i].pct > cur[ti].pct) ti = i;
            int n = snprintf(rec, sizeof rec, "%ld busy=%.0f temp=%.0f warn_n=%d act_n=%d top=%s:%.0f\n", (long)time(NULL), busy, temp, warn_n, act_n,
                             ncur ? cur[ti].comm : "-", ncur ? cur[ti].pct : 0.0);
            ssize_t ign = pwrite(last_fd, rec, n, 0);
            (void)ign;
            if (ftruncate(last_fd, n)) {}
            if (tick % 3 == 0) fdatasync(last_fd);
        }

        if (warn_n >= cfg.warn_samples && !in_episode) {
            in_episode = 1;
            classify_all();
            write_incident("WARN", busy, temp, baseline, summary, sizeof summary);
            logf_("WARN | %s", summary);
            toast("normal", "LyfeDesk: CPU is high", summary);
        }
        if (cool_n >= 5 && in_episode) { in_episode = 0; need_ask = 0; logf_("CALM | back to %.0f%%", busy); }

        /* when to start the ladder (see the top of "what may be ended"): ACT level, or the rare EMERGENCY tier above it (owner 2026-12-14) */
        int em_hot = busy >= cfg.emergency_pct || (temp > 0 && temp >= cfg.temp_emergency_c);
        em_n = em_hot ? em_n + 1 : 0;
        if (em_stall) { em_n = cfg.emergency_samples; em_stall = 0; }
        int go_em = cfg.emergency && em_n >= cfg.emergency_samples && now >= em_cool;
        int go_act = act_n >= cfg.act_samples && now >= cooldown_until && !lad.on;
        if (go_em || go_act) {
            classify_all();
            const char *level = go_em ? "EMERGENCY" : "ACT";
            write_incident(level, busy, temp, baseline, summary, sizeof summary);
            logf_("%s | %s", level, summary);
            cooldown_until = now + cfg.cooldown_s;
            act_n = 0;
            if (go_em) { em_cool = now + cfg.emergency_cooldown_s; em_n = 0; }
            if (!lad.on) {
                memset(&lad, 0, sizeof lad);
                lad.on = 1; lad.step = 1; lad.at = now;
            }
            if (go_em) { lad.emergency = 1; if (lad.step > 4) lad.step = 4; }
            need_ask = 0;
            FILE *af = fopen(alert_path, "w");
            if (af) {
                char ts[32];
                stamp(ts, sizeof ts, "%Y-%m-%d %H:%M:%S");
                fprintf(af, "%s CPU GUARD ACTED (%s%s). %s\nThe house needs a CPU-safety review: read the newest file in incidents/ and 03-pitfalls/hq-cpu-safety.md section 8. Delete this file when reviewed.\n",
                        ts, level, cfg.dry_run ? ", dry run: nothing is really ended" : "", summary);
                fclose(af);
            }
        }

        /* one step per re-check, stop as soon as it is cool */
        if (lad.on && now >= lad.at) {
            int still_hot = busy >= cfg.act_pct - 10 || (temp > 0 && temp >= cfg.temp_act_c);
            if (!still_hot && lad.actions) {
                lad.on = 0;
                logf_("RECOVERED | load drained to %.0f%% / %.0f C; nothing more is ended", busy, temp);
            } else {
                classify_all();
                int count = 0, step;
                /* a stall can trigger on a load that has already drained: then only step 1 runs */
                if (!still_hot && lad.step == 1) {
                    ntally = 0;
                    lad.step = 2;
                    step = cfg.ai_workers && (count = kill_ai_workers()) ? 1 : 0;
                    lad.on = 0;
                } else step = ladder_next(&count);
                if (step) {
                    lad.actions++;
                    lad.at = now + (lad.emergency ? 2.0 : 3.0) * cfg.sample_ms / 1000.0 + (lad.emergency ? 1.0 : 2.0);  /* let the load drain before judging */
                    static const char *what[] = {"", "AI workers", "Chrome", "heavy house work", "the rest of LyfeDesk"};
                    char title[96], body[900];
                    snprintf(title, sizeof title, "LyfeDesk CPU guard: %s%s", cfg.dry_run ? "would end " : "ended ", what[step]);
                    snprintf(body, sizeof body, "Step %d: %s %d process%s: %s.\n%s", step, cfg.dry_run ? "(dry run, nothing ended) would end" : "ended",
                             count, count == 1 ? "" : "es", tally_str(), summary);
                    logf_("STEP %d | %s %d: %s", step, cfg.dry_run ? "dry run, would end" : "ended", count, tally_str());
                    toast("critical", title, body);
                    FILE *af = fopen(alert_path, "a");
                    if (af) { fprintf(af, "step %d: %s %d: %s\n", step, cfg.dry_run ? "would end (dry run)" : "ended", count, tally_str()); fclose(af); }
                } else if (lad.on) {
                    lad.on = 0;
                    need_ask = 1; recheck_at = now;
                    logf_("STILL-HOT | nothing more this guard may end at this level (%.0f%% / %.0f C)", busy, temp);
                }
            }
        }

        if (need_ask && now >= recheck_at && ask_pid < 0) {
            need_ask = 0;
            if (busy >= cfg.act_pct - 10 || (temp > 0 && temp >= cfg.temp_act_c) ) {
                classify_all();
                Group g[48];
                int ng = outside_groups(g, 48);
                if (ng && g[0].pct / ncpu >= cfg.ask_min_pct && now >= ask_cooldown_until) {
                    ask_cooldown_until = now + cfg.ask_cooldown_s;
                    ask_kill(&g[0], busy);
                } else logf_("STILL-HOT | %.0f%% but no outside program is a clear culprit (top: %s %.0f%%) or asked recently", busy, ng ? g[0].name : "none", ng ? g[0].pct : 0.0);
            } else logf_("RECOVERED | load drained to %.0f%%; not asking about outside programs", busy);
        }
    }
}
