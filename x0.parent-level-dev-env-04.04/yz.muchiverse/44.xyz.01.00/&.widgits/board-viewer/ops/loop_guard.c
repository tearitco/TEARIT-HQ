/* loop_guard - lets a board's pal loop END when its engine is gone (owner 2026-10-26: "have loops exit as well").
 *
 * Why: the engine stack of a board (bv_render_3d --daemon + two prisc loops + a clock daemon) is launched detached. When the window or the engine dies
 * without the launcher's exit trap running (a crash, a force-kill, a reboot of one process), the prisc loops kept going for hours, starting about 9 processes
 * a second between them for nothing (measured 2026-10-26: two loops, 3 hours, load average 18). The pal VM has no "is that pid alive" op, so the loop execs
 * this guard once every ~480 passes (~8 s, 0.12 spawns/s) and the guard decides.
 *
 *   loop_guard [<pidfile> <grace_s> [stop_marker]]      (no arguments: pieces/display/.gpu_render.pid, 120 s, "@real_root" - what the pal loop uses)
 *     pidfile      the engine daemon's pid file (bv_render_3d --daemon writes pieces/display/.gpu_render.pid in the session, removes it on a clean exit)
 *     grace_s      the loop's first <grace_s> seconds are never judged (the engine starts after the loop)
 *     stop_marker  optional ("@real_root" = <pieces/system/real_project_root.txt's path>/pieces/system/stack_stop.txt): a file that gets ONE appended byte before the loop is ended; the sibling piececraft loop compares its SIZE with the size it saw
 *                  at boot (marker standard, never mtime) and ends too. Not created when the engine is alive.
 *   Only an engine that was SEEN ALIVE once is ever judged: the first time the pid names a live process the guard drops <dir of pidfile>/.engine_seen. A session
 *   that never started the 3D daemon (2D mode, the standalone widget) has no pid file and no .engine_seen, and its loop is left alone.
 *   The engine is judged gone when the pid file is missing or names a dead pid (after it was seen). Judged twice, 3 s apart, so a keep-alive respawn (new pid in the file)
 *   is not mistaken for a death. Then: append the marker byte, SIGTERM the parent (the prisc VM running this loop, because prisc's exec forks the op).
 *   Exit 0 always (prisc ignores the status); one line on stderr when it ends a loop. No shell, no other side effects. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <dirent.h>
#include <time.h>
#ifdef _WIN32
/* REAL WIN FIX 2026-12-18: /proc scans, sysconf age and truncate() do not
 * exist on Windows. Toolhelp/process APIs below replace each site; the
 * gain/seen semantics are unchanged. getppid/kill come from win-compat. */
#include <windows.h>
#include <tlhelp32.h>
#include <io.h>
static int file_fresh_within(const char *path, long long max_age_ms) {
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fad)) return 0;
    FILETIME now; GetSystemTimeAsFileTime(&now);
    unsigned long long w = ((unsigned long long)fad.ftLastWriteTime.dwHighDateTime << 32) | fad.ftLastWriteTime.dwLowDateTime;
    unsigned long long n = ((unsigned long long)now.dwHighDateTime << 32) | now.dwLowDateTime;
    if (n <= w) return 1;
    return (n - w) <= (unsigned long long)max_age_ms * 10000ULL;
}
static int proc_exe_name(DWORD pid, char *out, size_t outsz) {
    out[0] = 0;
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32 pe; pe.dwSize = sizeof(pe);
    int found = 0;
    if (Process32First(h, &pe)) {
        do { if (pe.th32ProcessID == pid) { snprintf(out, outsz, "%s", pe.szExeFile); found = 1; break; } } while (Process32Next(h, &pe));
    }
    CloseHandle(h);
    return found;
}
#else
static int file_fresh_within(const char *path, long long max_age_ms) {
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    long long age_ms = (long long)(ts.tv_sec - st.st_mtim.tv_sec) * 1000LL + (ts.tv_nsec - st.st_mtim.tv_nsec) / 1000000LL;
    return age_ms >= 0 && age_ms <= max_age_ms;
}
#endif

static int engine_alive(const char *pidfile) {
    FILE *f = fopen(pidfile, "r"); if (!f) return 0;
    int pid = 0; if (fscanf(f, "%d", &pid) != 1) pid = 0; fclose(f);
    if (pid <= 1) return 0;
    if (kill((pid_t)pid, 0) == 0) return 1;
    return errno == EPERM;      /* exists, not ours to signal */
}

/* seconds since the process started (field 22 of /proc/<pid>/stat against /proc/uptime); -1 when unknown */
static double age_s(pid_t pid) {
#ifdef _WIN32
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
    if (!h) return -1;
    FILETIME ct, et, wt, ut;
    int ok = GetProcessTimes(h, &ct, &et, &wt, &ut); CloseHandle(h);
    if (!ok) return -1;
    FILETIME now; GetSystemTimeAsFileTime(&now);
    unsigned long long c = ((unsigned long long)ct.dwHighDateTime << 32) | ct.dwLowDateTime;
    unsigned long long n = ((unsigned long long)now.dwHighDateTime << 32) | now.dwLowDateTime;
    return n >= c ? (double)(n - c) / 1e7 : -1;
#else
    char p[64], buf[2048]; snprintf(p, sizeof p, "/proc/%d/stat", (int)pid);
    FILE *f = fopen(p, "r"); if (!f) return -1; size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = 0;
    char *r = strrchr(buf, ')'); if (!r) return -1;
    unsigned long long start = 0; int field = 3; char *t = r + 2;      /* field 3 = state */
    for (char *tok = strtok(t, " "); tok; tok = strtok(NULL, " "), field++) if (field == 22) { start = strtoull(tok, NULL, 10); break; }
    f = fopen("/proc/uptime", "r"); if (!f) return -1; double up = 0; if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f);
    long hz = sysconf(_SC_CLK_TCK); if (hz <= 0) hz = 100;
    return up - (double)start / (double)hz;
#endif
}

/* Is a bv_render_3d engine process running with THIS session as its working directory? The pid file can be missing or stale while the engine lives (a second engine of the session exits and removes it, a relaunch rewrites it), so a missing file alone must never end a loop (owner 2026-10-26: camera keys died in a live board after the guard fired at 21:35 while frames kept coming until 21:42). */
static int engine_process_here(const char *here) {
#ifdef _WIN32
    /* No /proc cwd scan on Windows, and the CPU one-shot engine has no
     * persistent process between ticks anyway - receipt freshness (see
     * main) is the liveness signal here. Returning 0 is safe: the
     * freshness re-check after sleep(3) guards the same false-kill. */
    (void)here; return 0;
#else
    DIR *d = opendir("/proc"); if (!d) return 0; struct dirent *e; int found = 0;
    while (!found && (e = readdir(d))) { if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        char p[96], comm[64] = "", cwd[4200]; snprintf(p, sizeof p, "/proc/%s/comm", e->d_name); FILE *f = fopen(p, "r"); if (!f) continue; if (fgets(comm, sizeof comm, f)) comm[strcspn(comm, "\n")] = 0; fclose(f);
        if (strncmp(comm, "bv_render_3d", 12)) continue;
        snprintf(p, sizeof p, "/proc/%s/cwd", e->d_name); ssize_t n = readlink(p, cwd, sizeof cwd - 1); if (n <= 0) continue; cwd[n] = 0;
        if (!strcmp(cwd, here)) { snprintf(p, sizeof p, "/proc/%s/stat", e->d_name); char sb[512] = ""; f = fopen(p, "r"); if (f) { size_t m = fread(sb, 1, sizeof sb - 1, f); sb[m] = 0; fclose(f); } char *r = strrchr(sb, ')'); if (r && r[2] != 'Z') found = 1; } }
    closedir(d); return found;
#endif
}
/* Is the board window of this instance still open? The window (khtpm_core_render) carries PCHQ_PKG=<instance root> in its environment; a board without that variable is judged by its xhtpm name. */
static int board_window_alive(const char *root) {
#ifdef _WIN32
    /* Cross-process env reads do not exist on Windows, so PCHQ_PKG cannot
     * be matched. Conservative form: any live khtpm_core_render process
     * keeps the loop (never false-kills another board's pal; worst case
     * a closed board's loop lingers until its own pal is ended). */
    (void)root;
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32 pe; pe.dwSize = sizeof(pe);
    int found = 0;
    if (Process32First(h, &pe)) {
        do { if (strstr(pe.szExeFile, "khtpm_core_render")) { found = 1; break; } } while (Process32Next(h, &pe));
    }
    CloseHandle(h);
    return found;
#else
    DIR *d = opendir("/proc"); if (!d) return 0; struct dirent *e; int found = 0; char want[3900]; snprintf(want, sizeof want, "PCHQ_PKG=%s", root);
    while (!found && (e = readdir(d))) { if (e->d_name[0] < '1' || e->d_name[0] > '9') continue; char p[64], cm[32] = ""; snprintf(p, sizeof p, "/proc/%s/comm", e->d_name); FILE *f = fopen(p, "r"); if (!f) continue; if (fgets(cm, sizeof cm, f)) cm[strcspn(cm, "\n")] = 0; fclose(f);
        if (strncmp(cm, "khtpm_core_rend", 15)) continue;
        static char env[65536]; snprintf(p, sizeof p, "/proc/%s/environ", e->d_name); f = fopen(p, "r"); size_t n = 0; if (f) { n = fread(env, 1, sizeof env - 1, f); fclose(f); } env[n] = 0;
        int has_pkg = 0; for (size_t i = 0; i < n; i += strlen(env + i) + 1) { if (!strncmp(env + i, "PCHQ_PKG=", 9)) { has_pkg = 1; if (!strcmp(env + i, want)) found = 1; } }
        if (!has_pkg) { char cl[2048] = ""; snprintf(p, sizeof p, "/proc/%s/cmdline", e->d_name); f = fopen(p, "r"); if (f) { size_t m = fread(cl, 1, sizeof cl - 1, f); for (size_t i = 0; i + 1 < m; i++) if (!cl[i]) cl[i] = ' '; fclose(f); } if (strstr(cl, "pchq-board")) found = 1; } }
    closedir(d); return found;
#endif
}
static void trim_tail(const char *path, long cap, long keep, const char *label);
#define LOG_CAP  (8L << 10)
#define LOG_KEEP (2L << 10)
static void guard_log(const char *fmt, const char *a, const char *b) {      /* one line per decision to pieces/display/.loop_guard.log. ENFORCED cap (2026-11-05; the old comment said 40 lines but nothing trimmed it: 2774 lines / 410 KB after 9 h of one repeating "idle timeout" line): past LOG_CAP bytes only the last LOG_KEEP survive, cut at a line start */
    trim_tail("pieces/display/.loop_guard.log", LOG_CAP, LOG_KEEP, NULL);
    FILE *f = fopen("pieces/display/.loop_guard.log", "a"); if (!f) return; fprintf(f, "%ld ", (long)time(NULL)); fprintf(f, fmt, a, b); fputc('\n', f); fclose(f); }
/* Enforced cap on the session's frame log (2026-11-03, AGENTS.md "runtime files must have an enforced cap"): pieces/display/frame_history.txt grows about 12 KB a second while the 3D board
 * is driven (measured: 604 KB -> 1.23 MB in 17 min, nothing ever trimmed it; 45 MB an hour). This guard already runs every ~8 s inside every board's pal loop, so it is the natural place:
 * past HIST_CAP bytes keep only the last HIST_KEEP bytes, cut at a line start. The writer appends with fopen("a") per frame, so after the truncate its next append lands at the new end. */
#define HIST_CAP  (1L << 20)
#define HIST_KEEP (256L << 10)
static int trunc_zero(const char *path) {
#ifdef _WIN32
    FILE *w = fopen(path, "wb"); if (!w) return -1; fclose(w); return 0;   /* MinGW has no truncate(); "wb" is truncate-to-zero */
#else
    return truncate(path, 0);
#endif
}
static void trim_tail(const char *path, long cap, long keep, const char *label) {      /* label NULL = say nothing (the guard log trims itself) */
    struct stat st; if (stat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= cap) return;
    FILE *f = fopen(path, "rb"); if (!f) return; char *buf = malloc((size_t)keep + 1); if (!buf) { fclose(f); return; }
    size_t n = 0; if (fseek(f, -keep, SEEK_END) == 0) n = fread(buf, 1, (size_t)keep, f); fclose(f);
    if (n == 0) { free(buf); return; }
    size_t s = 0; while (s < n && buf[s] != '\n') s++; if (s < n) s++;      /* start at a line start */
    if (trunc_zero(path) == 0) { FILE *o = fopen(path, "ab"); if (o) { fwrite(buf + s, 1, n - s, o); fclose(o); } }
    { char was[24], kept[24]; snprintf(was, sizeof was, "%ld", (long)st.st_size); snprintf(kept, sizeof kept, "%ld", (long)(n - s)); free(buf); if (label) { char m[96]; snprintf(m, sizeof m, "%s was %%s bytes: kept the last %%s", label); guard_log(m, was, kept); } }
}
static void trim_history(const char *path) { trim_tail(path, HIST_CAP, HIST_KEEP, "frame_history.txt"); }
int main(int argc, char **argv) {
    /* No arguments = the session defaults. The board-viewer session copies the OLD prisc VM, whose exec delivers no arguments (prisc_exec_args.pal fails on it), so the loop
     * runs this bare; arguments exist only so a test can point it elsewhere. */
    const char *pidfile = argc > 1 ? argv[1] : "pieces/display/.gpu_render.pid"; double grace = argc > 2 ? atof(argv[2]) : (getenv("LOOP_GUARD_GRACE") ? atof(getenv("LOOP_GUARD_GRACE")) : 120.0); const char *marker = argc > 3 ? argv[3] : "@real_root";
    char mk[4096] = "";
    if (marker && !strcmp(marker, "@real_root")) {      /* the pal cannot read a path out of a file: resolve it here */
        FILE *rf = fopen("pieces/system/real_project_root.txt", "r");
        if (rf) { char root[3800] = ""; if (fgets(root, sizeof root, rf)) { root[strcspn(root, "\r\n")] = 0; if (root[0]) snprintf(mk, sizeof mk, "%s/pieces/system/stack_stop.txt", root); } fclose(rf); }
        marker = mk;
    }
    trim_history("pieces/display/frame_history.txt");      /* cheap: one stat per pass (~8 s); harmless when run by hand */
    pid_t parent = getppid(); if (parent <= 1) return 0;      /* started by hand or reparented: never kill init */
#ifdef _WIN32
    { char cm[64] = ""; proc_exe_name((DWORD)parent, cm, sizeof cm);
      if (!strstr(cm, "prisc+x")) return 0; }      /* only a pal VM is ever ended: run by hand from a shell (or any other parent) the guard does nothing, it used to SIGTERM that shell */
#else
    { char cp[64], cm[64] = ""; snprintf(cp, sizeof cp, "/proc/%d/comm", (int)parent); FILE *f = fopen(cp, "r"); if (f) { if (fgets(cm, sizeof cm, f)) cm[strcspn(cm, "\n")] = 0; fclose(f); }
      if (strcmp(cm, "prisc+x")) return 0; }      /* only a pal VM is ever ended: run by hand from a shell (or any other parent) the guard does nothing, it used to SIGTERM that shell */
#endif
    char seen[4200]; { snprintf(seen, sizeof seen, "%s", pidfile); char *sl = strrchr(seen, '/'); if (sl) { snprintf(sl + 1, sizeof seen - (size_t)(sl + 1 - seen), ".engine_seen"); } else snprintf(seen, sizeof seen, ".engine_seen"); }
    /* REAL WIN FIX 2026-12-18: CPU one-shot engines have no daemon pid to
     * ever be "seen alive" by the pid check - receipt freshness is their
     * liveness signal (same fallback as the projector's engine label).
     * A fresh overlay receipt drops .engine_seen and keeps the loop. */
    char rp[4200]; { snprintf(rp, sizeof rp, "%s", pidfile); char *sl3 = strrchr(rp, '/'); if (sl3) snprintf(sl3 + 1, sizeof rp - (size_t)(sl3 + 1 - rp), "rgb_frame_3d_overlay.receipt.txt"); else snprintf(rp, sizeof rp, "rgb_frame_3d_overlay.receipt.txt"); }
    if (engine_alive(pidfile)) { if (access(seen, F_OK) != 0) { int fd = open(seen, O_WRONLY | O_CREAT, 0644); if (fd >= 0) close(fd); } return 0; }
    if (file_fresh_within(rp, 60000)) { if (access(seen, F_OK) != 0) { int fd = open(seen, O_WRONLY | O_CREAT, 0644); if (fd >= 0) close(fd); } return 0; }
    if (access(seen, F_OK) != 0) return 0;      /* never saw an engine here: not this guard's business */
    double age = age_s(parent); if (age >= 0 && age < grace) return 0;      /* still starting up */
    char here[4200] = ""; if (!getcwd(here, sizeof here)) here[0] = 0;
    sleep(3); if (engine_alive(pidfile)) return 0;      /* a respawn writes a new pid within this window */
    if (file_fresh_within(rp, 60000)) return 0;      /* a one-shot frame landed during the re-check window */
    /* REAL WIN FIX 2026-12-19 (proven live): the launcher's single-instance
     * window replace kills the renderer before spawning its replacement;
     * a guard tick landing in that ~1-3s gap saw "no window + stale
     * receipt" and ended the pal loop (guard log: "ending loop pid 11324"
     * while the board was relaunched seconds later). Re-check the window
     * AFTER the settle sleep, same as the engine re-checks above. */
    { char root2[3800] = ""; FILE *rf2 = fopen("pieces/system/real_project_root.txt", "r"); if (rf2) { if (fgets(root2, sizeof root2, rf2)) root2[strcspn(root2, "\r\n")] = 0; fclose(rf2); }
      if (root2[0] && board_window_alive(root2)) { guard_log("engine stale (%s) but the board window is (back) open: loop kept", pidfile, "window re-check"); return 0; } }
    if (here[0] && engine_process_here(here)) { guard_log("pid file %s is missing or dead but an engine process runs here: loop kept (%s)", pidfile, "process scan"); return 0; }
    { char idle[4200]; snprintf(idle, sizeof idle, "%s", pidfile); char *sl2 = strrchr(idle, '/'); snprintf(sl2 ? sl2 + 1 : idle, sizeof idle - (sl2 ? (size_t)(sl2 + 1 - idle) : 0), ".engine_idle_exit");      /* the engine left this when it exited by its own idle timeout */
      char root[3800] = ""; FILE *rf = fopen("pieces/system/real_project_root.txt", "r"); if (rf) { if (fgets(root, sizeof root, rf)) root[strcspn(root, "\r\n")] = 0; fclose(rf); }
      if (root[0] && board_window_alive(root)) { if (access(idle, F_OK) != 0) { guard_log("engine died (%s, not an idle exit) and the board window is open: loop kept, the dispatcher respawns it (D155)", pidfile, ""); return 0; } guard_log("engine exited on its idle timeout (%s) and the board window is open: loop kept, the next request respawns it", pidfile, ""); return 0; } }
    if (marker && marker[0]) { int fd = open(marker, O_WRONLY | O_APPEND | O_CREAT, 0644); if (fd >= 0) { if (write(fd, "x", 1) < 0) { /* best effort */ } close(fd); } }
    { char b[24]; snprintf(b, sizeof b, "%d", (int)parent); guard_log("engine gone (pid file %s, no engine process in this session): ending loop pid %s", pidfile, b); }
    fprintf(stderr, "loop_guard: engine gone (%s), ending loop pid %d\n", pidfile, (int)parent);
    kill(parent, SIGTERM);
    return 0;
}
