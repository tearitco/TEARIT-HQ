/* cpu_guard_harness.c - runs the real cpu_guard against fake processes inside a private PID namespace, so it can only ever signal them.
 *   gcc -O2 -Wall -Wextra -DGUARD_TEST_NICE -Wno-format-truncation -Wno-misleading-indentation -o /tmp/guard_t cpu_guard.c
 *   gcc -O2 -Wall -Wextra -Wno-format-truncation -o /tmp/guard_harness cpu_guard_harness.c
 *   /tmp/guard_harness /tmp/guard_t            (needs unprivileged user namespaces: unshare -Urpf --mount-proc)
 * Every fake is a copy of this binary under the name and path the guard looks for. Nothing burns CPU: load and niceness are faked through GUARD_TEST_NICE_FILE. Exit 0 = all checks passed. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static char root[PATH_MAX], house[PATH_MAX], logp[PATH_MAX], cfgp[PATH_MAX], nicep[PATH_MAX];
static int failures;

static void nap(int ms) { struct timespec t = {ms / 1000, (ms % 1000) * 1000000L}; nanosleep(&t, NULL); }

/* ---- the fake's side ---- */
static void fake(const char *role) {
    if (!strcmp(role, "tty")) {                /* own session with a controlling terminal: the owner's interactive session */
        int m = posix_openpt(O_RDWR | O_NOCTTY);
        if (m < 0 || grantpt(m) || unlockpt(m)) _exit(3);
        setsid();
        int s = open(ptsname(m), O_RDWR);
        if (s < 0) _exit(3);
        ioctl(s, TIOCSCTTY, 0);
    }
    for (;;) pause();
}

static void must(int ok, const char *what) { if (!ok) { fprintf(stderr, "setup failed: %s\n", what); exit(2); } }

static void mkdirs(char *p) { for (char *s = p + 1; *s; s++) if (*s == '/') { *s = 0; mkdir(p, 0755); *s = '/'; } }

static void install(const char *path) {
    char p[PATH_MAX], buf[65536];
    snprintf(p, sizeof p, "%s", path);
    if (!access(path, X_OK)) return;   /* already there (and maybe running) */
    mkdirs(p);
    int in = open("/proc/self/exe", O_RDONLY), out = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0755);
    ssize_t n;
    must(in >= 0 && out >= 0, p);
    while ((n = read(in, buf, sizeof buf)) > 0) must(write(out, buf, (size_t)n) == n, p);
    close(in);
    close(out);
}

typedef struct { const char *tag; pid_t pid; int dead; } Fake;
static Fake fk[24];
static int nfk;

static void note_proc(pid_t pid, int nv, double pct) { FILE *f = fopen(nicep, "a"); must(f != NULL, "nice file"); fprintf(f, "%d %d %.0f\n", (int)pid, nv, pct); fclose(f); }

/* start exe (copied to rel) with up to three arguments */
static pid_t start(const char *tag, const char *rel, const char *role, int nv, const char *a1, const char *a2, const char *a3) {
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/%s", root, rel);
    install(path);
    pid_t c = fork();
    if (c == 0) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);
        setenv("HROLE", role, 1);
        if (chdir(house)) _exit(3);
        execl(path, path, a1, a2, a3, (char *)NULL);
        _exit(127);
    }
    must(c > 0, tag);
    note_proc(c, nv, !strcmp(role, "spin") ? 50 : 0);   /* "spin" only LOOKS busy: nothing here burns CPU */
    fk[nfk].tag = tag; fk[nfk].pid = c; fk[nfk].dead = 0; nfk++;
    return c;
}

/* parent_exe starts child_exe and waits: an ancestry the guard has to walk. The child's pid comes back through a pipe. */
static void start_under(const char *tag, const char *child_rel, const char *parent_exe, const char *parent_arg, const char *parent_tag, const char *child_role) {
    char child[PATH_MAX];
    snprintf(child, sizeof child, "%s/%s", root, child_rel);
    install(child);
    int fd[2];
    must(!pipe(fd), "pipe");
    pid_t c = fork();
    if (c == 0) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);
        setenv("HROLE", "parent", 1);
        setenv("HCROLE", child_role, 1);
        setenv("HCHILD", child, 1);
        char num[16];
        snprintf(num, sizeof num, "%d", fd[1]);
        setenv("HFD", num, 1);
        if (chdir(house)) _exit(3);
        if (parent_arg) execl(parent_exe, "bash", parent_arg, (char *)NULL);
        else execl(parent_exe, parent_exe, (char *)NULL);
        _exit(127);
    }
    close(fd[1]);
    pid_t g = 0;
    must(read(fd[0], &g, sizeof g) == sizeof g, tag);
    close(fd[0]);
    note_proc(c, 0, 0);
    note_proc(g, 0, 0);
    fk[nfk].tag = tag; fk[nfk].pid = g; fk[nfk].dead = 0; nfk++;
    if (parent_tag) { fk[nfk].tag = parent_tag; fk[nfk].pid = c; fk[nfk].dead = 0; nfk++; }
}

static int alive(const char *tag) {
    int st;
    pid_t w;
    while ((w = waitpid(-1, &st, WNOHANG)) > 0) for (int i = 0; i < nfk; i++) if (fk[i].pid == w) fk[i].dead = 1;
    for (int i = 0; i < nfk; i++) if (!strcmp(fk[i].tag, tag)) return !fk[i].dead && kill(fk[i].pid, 0) == 0;
    must(0, tag);
    return 0;
}

static char *slurp(const char *p) {
    static char b[1 << 16];
    FILE *f = fopen(p, "r");
    size_t n = f ? fread(b, 1, sizeof b - 1, f) : 0;
    if (f) fclose(f);
    b[n] = 0;
    return b;
}
static void check(int ok, const char *scenario, const char *what) {
    printf("%s  %s: %s\n", ok ? "ok  " : "FAIL", scenario, what);
    if (!ok) failures++;
}
static void config(int dry, int act, int emerg) {
    FILE *f = fopen(cfgp, "w");
    must(f != NULL, "config");
    fprintf(f, "sample_ms=500\nwarn_pct=%d\nact_pct=%d\nact_samples=1\ntemp_warn_c=250\ntemp_act_c=250\ntemp_emergency_c=250\nemergency_pct=%d\nemergency_samples=2\n"
               "house_min_pct=0\ncooldown_s=600\nemergency_cooldown_s=600\nstray_reap=0\nproc_registry=0\nask_min_pct=200\ndry_run=%d\n", act, act, emerg, dry);
    fclose(f);
}
static int in_order(const char *log, const char *const *s, int n) {
    for (int i = 0; i < n; i++) { log = strstr(log, s[i]); if (!log) return 0; }
    return 1;
}

static int rm_one(const char *p, const struct stat *s, int t, struct FTW *f) { (void)s; (void)t; (void)f; return remove(p); }
static void scenario(const char *guard, const char *name, int dry, int emerg, int cool_after_1) {
    char p[PATH_MAX], script[PATH_MAX], state[PATH_MAX];
    snprintf(root, sizeof root, "/tmp/guard_harness.XXXXXX");
    must(mkdtemp(root) != NULL, "mkdtemp");
    snprintf(house, sizeof house, "%s/house", root);
    snprintf(state, sizeof state, "%s/state", root);
    snprintf(logp, sizeof logp, "%s/cpu_guard.log", state);
    snprintf(cfgp, sizeof cfgp, "%s/guard.pdl", root);
    snprintf(nicep, sizeof nicep, "%s/nice.txt", root);
    nfk = 0;
    snprintf(p, sizeof p, "%s/#.desktop/x", house);
    mkdirs(p);
    config(dry, 0, emerg);

    char strip[PATH_MAX], voice[PATH_MAX];
    snprintf(strip, sizeof strip, "%s/_.monads/khtpm_strip_header.xhtpm", house);
    snprintf(voice, sizeof voice, "%s/&.hq-apps/voice-light/voice-light.xhtpm", house);

    start("boss", "outside/claude/versions/9.9.9", "tty", 0, "--continue", NULL, NULL);
    start("plain claude", "outside2/claude", "sleep", 0, NULL, NULL, NULL);
    start("niced claude", "outside3/claude/versions/9.9.9", "sleep", 19, NULL, NULL, NULL);
    start("niced cline", "outside4/cline", "sleep", 10, NULL, NULL, NULL);
    char mgr[PATH_MAX];
    snprintf(mgr, sizeof mgr, "%s/house/&.hq-apps/cli-hq/ops/+x/cli_hq_manager.+x", root);
    install(mgr);
    start_under("cli-hq claude", "outside5/claude", mgr, NULL, NULL, "sleep");
    snprintf(script, sizeof script, "%s/agent_loop.sh", house);
    FILE *f = fopen(script, "w");
    must(f != NULL, "script");
    fclose(f);
    char bash[PATH_MAX];
    snprintf(bash, sizeof bash, "%s/sh/bash", root);
    install(bash);
    start_under("house-script claude", "outside6/claude", bash, script, NULL, "sleep");
    char term[PATH_MAX];
    snprintf(term, sizeof term, "%s/house/&.widgits/terminal/pty_op.+x", root);
    install(term);
    start_under("boss in a house terminal", "outside7/claude", term, NULL, "its terminal", "tty");
    start("chrome", "opt/chrome", "sleep", 0, NULL, NULL, NULL);
    start("chrome tab", "opt/chrome", "spin", 0, "--type=renderer", NULL, NULL);
    start("3d engine", "house/&.widgits/bv/bv_render_3d.+x", "spin", 10, NULL, NULL, NULL);
    start("taskbar", "house/_.monads/khtpm_core_render.+x", "sleep", 0, house, house, strip);
    start("voice window", "house/_.monads/khtpm_core_render.+x", "sleep", 10, house, house, voice);
    start("voice_ear", "house/&.widgits/listener/voice_ear.+x", "spin", 10, NULL, NULL, NULL);
    start("desktop tile", "house/_.monads/khtpm_entity.+x", "sleep", 0, NULL, NULL, NULL);
    start("outside program", "opt/editor", "sleep", 0, NULL, NULL, NULL);
    nap(500);

    setenv("CPU_GUARD_STATE", state, 1);
    setenv("CPU_GUARD_NOTIFY", "/bin/true", 1);
    setenv("CPU_GUARD_ASK", "/bin/false", 1);
    setenv("GUARD_TEST_NICE_FILE", nicep, 1);
    pid_t g = fork();
    if (g == 0) { execl(guard, guard, house, cfgp, (char *)NULL); _exit(127); }
    must(g > 0, "guard");

    int cooled = 0;
    for (int t = 0; t < 300; t++) {
        nap(100);
        const char *l = slurp(logp);
        if (cool_after_1 && !cooled && strstr(l, "STEP 1 |")) { config(dry, 101, emerg); cooled = 1; }
        if (strstr(l, "STILL-HOT |") || strstr(l, "RECOVERED |")) break;
    }
    nap(500);
    kill(g, SIGTERM);
    waitpid(g, NULL, 0);
    const char *log = slurp(logp);

    const char *workers[] = {"niced claude", "niced cline", "cli-hq claude", "house-script claude"};
    const char *never[] = {"boss", "plain claude", "taskbar", "voice window", "voice_ear", "outside program", "boss in a house terminal", "its terminal"};
    for (int i = 0; i < 8; i++) check(alive(never[i]), name, never[i]);
    if (dry) {
        const char *seq[] = {"STEP 1 | dry run", "STEP 2 | dry run", "STEP 3 | dry run", "STEP 4 | dry run"};
        for (int i = 0; i < 4; i++) check(alive(workers[i]), name, workers[i]);
        check(alive("chrome") && alive("chrome tab") && alive("3d engine") && alive("desktop tile"), name, "nothing ended");
        check(in_order(log, seq, 4), name, "steps 1-4 logged in order");
        check(!strstr(log, "| KILL |") && !strstr(log, "KILLED |"), name, "no KILL or KILLED line");
    } else {
        for (int i = 0; i < 4; i++) check(!alive(workers[i]), name, workers[i]);
        if (cool_after_1) {
            check(alive("chrome tab") && alive("3d engine") && alive("desktop tile"), name, "cool after step 1: chrome and house untouched");
            check(strstr(log, "RECOVERED |") != NULL && !strstr(log, "STEP 2 |"), name, "RECOVERED, no step 2");
        } else {
            const char *seq[] = {"STEP 1 |", "STEP 2 |", "STEP 3 |"};
            check(in_order(log, seq, 3), name, "steps 1-3 in order");
            check(!alive("chrome tab") && alive("chrome"), name, "one tab ended, browser kept");
            check(!alive("3d engine"), name, "3d engine ended");
            int em = emerg == 0;
            check(alive("desktop tile") == !em, name, em ? "emergency: rest of the house ended" : "no emergency: desktop kept");
            check((strstr(log, "STEP 4 |") != NULL) == em, name, "step 4 only in the emergency tier");
        }
    }
    if (failures) printf("log kept: %s\n", logp);
    int keep = failures;
    if (getpid() == 1) kill(-1, SIGKILL);   /* everything in OUR namespace (main() refuses to get here otherwise), the fake parents too */
    while (waitpid(-1, NULL, 0) > 0) { }
    if (!keep) nftw(root, rm_one, 16, FTW_DEPTH | FTW_PHYS);
}

int main(int argc, char **argv) {
    signal(SIGTERM, SIG_DFL);   /* a shell may hand these down ignored: the fakes and the guard must die as real ones do */
    signal(SIGINT, SIG_DFL);
    const char *role = getenv("HROLE");
    if (role && !strcmp(role, "parent")) {
        const char *child = getenv("HCHILD");
        int fd = atoi(getenv("HFD"));
        pid_t c = fork();
        if (c == 0) { prctl(PR_SET_PDEATHSIG, SIGKILL); setenv("HROLE", getenv("HCROLE"), 1); execl(child, child, (char *)NULL); _exit(127); }
        if (write(fd, &c, sizeof c) != sizeof c) return 3;
        waitpid(c, NULL, 0);
        fake("sleep");
    }
    if (role) fake(role);
    if (argc == 2) {
        char self[PATH_MAX], guard[PATH_MAX];
        ssize_t l = readlink("/proc/self/exe", self, sizeof self - 1);
        must(l > 0 && realpath(argv[1], guard), "paths");
        self[l] = 0;
        execlp("unshare", "unshare", "-Urpf", "--mount-proc", self, "--inside", guard, (char *)NULL);
        perror("unshare");
        return 2;
    }
    must(argc == 3 && !strcmp(argv[1], "--inside") && getpid() == 1, "usage: guard_harness <guard binary built with -DGUARD_TEST_NICE>");
    setvbuf(stdout, NULL, _IOLBF, 0);
    pid_t pad = fork();                       /* the guard protects pids 1 and 2: use up pid 2 */
    if (pad == 0) _exit(0);
    waitpid(pad, NULL, 0);
    scenario(argv[2], "dry run", 1, 0, 0);
    scenario(argv[2], "ACT", 0, 101, 0);
    scenario(argv[2], "cool after step 1", 0, 101, 1);
    scenario(argv[2], "EMERGENCY", 0, 0, 0);
    printf("%s (%d failed)\n", failures ? "FAILED" : "PASSED", failures);
    return failures != 0;
}
