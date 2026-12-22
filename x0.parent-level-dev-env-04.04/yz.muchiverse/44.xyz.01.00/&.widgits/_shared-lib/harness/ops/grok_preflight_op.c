/* grok_preflight_op - checks that a work session has what it needs before starting, printing one line per check.
 * Usage: grok_preflight_op <house> [--xo <dir>] [--prisc <path>] [--loadavg <file>] [--thermal <file>]
 *        <house> is the house root; defaults: --xo /home/no/Desktop/github/work/XO/32.Dec, --prisc env PRISC else `prisc` in PATH,
 *        --loadavg /proc/loadavg, --thermal max of /sys/class/thermal/thermal_zone<N>/temp.
 *        Input format: files/dirs under <house> (harness at <house>/&.widgits/_shared-lib/harness, colab room at
 *        <house>/#.desktop/colab_hai), loadavg and thermal readings, PATH executables, git HEAD.
 *        Output format (stdout, in order): OK|<name>|<detail> or FAIL|<name>|<why> for git, opencode, cline,
 *        harness-ops, prisc, colab-room, xo, cases, load, temp, then READY or NOT READY <n>.
 *        Exit codes: 0 = READY, 1 = one or more FAIL lines, 2 = usage (message on stderr).
 *        Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o grok_preflight_op grok_preflight_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <dirent.h>
#include <glob.h>

#define P 4096
#define MAXCASES 2048
#define PALMAX 262144

static int fails = 0;

static void emit_ok(const char *name, const char *detail) {
    printf("OK|%s|%s\n", name, detail);
}

static void emit_fail(const char *name, const char *why) {
    printf("FAIL|%s|%s\n", name, why);
    fails++;
}

static void trim(char *s) {
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') memmove(s, s + 1, strlen(s));
}

static int is_exec_file(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode) && access(path, X_OK) == 0;
}

static int find_in_path(const char *name, char *out, size_t outsz) {
    const char *path = getenv("PATH");
    const char *p;
    char seg[P], cand[P];
    if (!name || !*name || !outsz) return 0;
    if (!path || !*path) path = "/usr/bin:/bin";
    p = path;
    for (;;) {
        const char *colon = strchr(p, ':');
        size_t len = colon ? (size_t)(colon - p) : strlen(p);
        if (len >= sizeof seg) len = sizeof seg - 1;
        memcpy(seg, p, len);
        seg[len] = 0;
        if (len == 0) memcpy(seg, ".", 2);
        if (snprintf(cand, sizeof cand, "%s/%s", seg, name) < (int)sizeof cand && is_exec_file(cand)) {
            snprintf(out, outsz, "%s", cand);
            return 1;
        }
        if (!colon) break;
        p = colon + 1;
    }
    return 0;
}

static void check_git(const char *house) {
    int fd[2];
    pid_t pid;
    char buf[P] = "";
    size_t n = 0;
    int status = 0, ok = 0;
    if (pipe(fd) != 0) { emit_fail("git", "detached or not a git checkout"); return; }
    pid = fork();
    if (pid < 0) {
        close(fd[0]);
        close(fd[1]);
        emit_fail("git", "detached or not a git checkout");
        return;
    }
    if (pid == 0) {
        char *argv[] = { "git", "-C", (char *)house, "symbolic-ref", "--short", "-q", "HEAD", NULL };
        int devnull;
        close(fd[0]);
        if (dup2(fd[1], STDOUT_FILENO) < 0) _exit(127);
        devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) { dup2(devnull, STDERR_FILENO); if (devnull != STDERR_FILENO) close(devnull); }
        close(fd[1]);
        execvp("git", argv);
        _exit(127);
    }
    close(fd[1]);
    while (n + 1 < sizeof buf) {
        ssize_t r = read(fd[0], buf + n, sizeof buf - 1 - n);
        if (r < 0) continue;
        if (r == 0) break;
        n += (size_t)r;
        buf[n] = 0;
    }
    close(fd[0]);
    while (waitpid(pid, &status, 0) < 0) { }
    {
        char *nl = strchr(buf, '\n');
        if (nl) *nl = 0;
        trim(buf);
        if (WIFEXITED(status) && WEXITSTATUS(status) == 0 && buf[0]) {
            char detail[P + 16];
            snprintf(detail, sizeof detail, "branch %s", buf);
            emit_ok("git", detail);
            ok = 1;
        }
    }
    if (!ok) emit_fail("git", "detached or not a git checkout");
}

static void check_prog(const char *name) {
    char found[P];
    if (find_in_path(name, found, sizeof found)) emit_ok(name, found);
    else emit_fail(name, "not in PATH");
}

static void check_harness_ops(const char *h) {
    char p1[P], p2[P], why[2 * P + 32];
    int m1, m2;
    if (snprintf(p1, sizeof p1, "%s/ops/+x/harness_case_op.+x", h) >= (int)sizeof p1 ||
        snprintf(p2, sizeof p2, "%s/ops/+x/harness_verdict_op.+x", h) >= (int)sizeof p2) {
        emit_fail("harness-ops", "path too long");
        return;
    }
    m1 = !is_exec_file(p1);
    m2 = !is_exec_file(p2);
    if (!m1 && !m2) { emit_ok("harness-ops", "both found"); return; }
    if (m1 && m2) snprintf(why, sizeof why, "missing %s and %s", p1, p2);
    else snprintf(why, sizeof why, "missing %s", m1 ? p1 : p2);
    emit_fail("harness-ops", why);
}

static void check_prisc(const char *given) {
    char found[P];
    const char *p = given;
    if (!p || !*p) p = getenv("PRISC");
    if (!p || !*p) p = "prisc";
    if (strchr(p, '/')) {
        if (is_exec_file(p)) emit_ok("prisc", p);
        else emit_fail("prisc", "not executable");
    } else if (find_in_path(p, found, sizeof found)) {
        emit_ok("prisc", found);
    } else {
        emit_fail("prisc", "not in PATH");
    }
}

static void check_colab(const char *house) {
    char cpath[P], spath[P], id[P] = "", why[P + 64];
    FILE *f;
    if (snprintf(cpath, sizeof cpath, "%s/#.desktop/colab_hai/current_session.txt", house) >= (int)sizeof cpath) {
        emit_fail("colab-room", "no current_session.txt");
        return;
    }
    f = fopen(cpath, "r");
    if (!f) { emit_fail("colab-room", "no current_session.txt"); return; }
    if (fgets(id, sizeof id, f)) {
        char *nl = strchr(id, '\n');
        if (nl) *nl = 0;
        trim(id);
    } else id[0] = 0;
    fclose(f);
    if (!id[0]) { emit_fail("colab-room", "no current_session.txt"); return; }
    if (snprintf(spath, sizeof spath, "%s/#.desktop/colab_hai/sessions/%s/conversation.txt", house, id) >= (int)sizeof spath ||
        access(spath, F_OK) != 0) {
        snprintf(why, sizeof why, "no conversation.txt for session %s", id);
        emit_fail("colab-room", why);
        return;
    }
    snprintf(why, sizeof why, "session %s", id);
    emit_ok("colab-room", why);
}

static void check_xo(const char *dir) {
    struct stat st;
    DIR *d;
    struct dirent *ent;
    char detail[P], full[P], best[P] = "";
    time_t best_sec = 0;
    long best_nsec = 0;
    int found = 0;
    if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode) || access(dir, W_OK) != 0) {
        emit_fail("xo", "missing or not writable");
        return;
    }
    d = opendir(dir);
    if (!d) { emit_fail("xo", "missing or not writable"); return; }
    while ((ent = readdir(d))) {
        struct stat es;
        time_t sec;
        long nsec;
        if (!strcmp(ent->d_name, ".") || !strcmp(ent->d_name, "..")) continue;
        if (snprintf(full, sizeof full, "%s/%s", dir, ent->d_name) >= (int)sizeof full) continue;
        if (stat(full, &es) != 0 || !S_ISDIR(es.st_mode)) continue;
        sec = es.st_mtim.tv_sec;
        nsec = es.st_mtim.tv_nsec;
        if (!found || sec > best_sec || (sec == best_sec && (nsec > best_nsec ||
            (nsec == best_nsec && strcmp(ent->d_name, best) > 0)))) {
            snprintf(best, sizeof best, "%s", ent->d_name);
            best_sec = sec;
            best_nsec = nsec;
            found = 1;
        }
    }
    closedir(d);
    if (found) snprintf(detail, sizeof detail, "newest %s", best);
    else snprintf(detail, sizeof detail, "newest none");
    emit_ok("xo", detail);
}

static void check_cases(const char *h) {
    static char names[MAXCASES][256];
    static unsigned char has_pal[MAXCASES];
    char cdir[P], full[P], needle[320], detail[128];
    DIR *d;
    struct dirent *ent;
    static char pal[PALMAX];
    int n = 0, m = 0;
    if (snprintf(cdir, sizeof cdir, "%s/cases", h) >= (int)sizeof cdir) { emit_fail("cases", "no cases"); return; }
    d = opendir(cdir);
    if (!d) { emit_fail("cases", "no cases"); return; }
    while ((ent = readdir(d)) && n < MAXCASES) {
        size_t len = strlen(ent->d_name);
        struct stat st;
        if (len <= 4 || strcmp(ent->d_name + len - 4, ".pdl")) continue;
        if (snprintf(full, sizeof full, "%s/%s", cdir, ent->d_name) >= (int)sizeof full) continue;
        if (stat(full, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        snprintf(names[n], sizeof names[n], "%s", ent->d_name);
        has_pal[n] = 0;
        n++;
    }
    closedir(d);
    if (n == 0) { emit_fail("cases", "no cases"); return; }
    d = opendir(h);
    if (d) {
        while ((ent = readdir(d))) {
            size_t len = strlen(ent->d_name);
            FILE *f;
            size_t got;
            int i;
            if (len <= 4 || strcmp(ent->d_name + len - 4, ".pal")) continue;
            if (snprintf(full, sizeof full, "%s/%s", h, ent->d_name) >= (int)sizeof full) continue;
            f = fopen(full, "r");
            if (!f) continue;
            got = fread(pal, 1, sizeof pal - 1, f);
            fclose(f);
            pal[got] = 0;
            for (i = 0; i < n; i++) {
                if (has_pal[i]) continue;
                if (snprintf(needle, sizeof needle, "cases/%s", names[i]) >= (int)sizeof needle) continue;
                if (strstr(pal, needle)) { has_pal[i] = 1; m++; }
            }
        }
        closedir(d);
    }
    snprintf(detail, sizeof detail, "%d cases, %d with a pal", n, m);
    emit_ok("cases", detail);
}

static int read_all(const char *path, char *buf, size_t sz) {
    FILE *f = fopen(path, "r");
    size_t got;
    if (!f) return 0;
    got = fread(buf, 1, sz - 1, f);
    fclose(f);
    buf[got] = 0;
    return 1;
}

static void check_load(const char *path) {
    char buf[P], val[64], detail[128];
    char *end;
    double x;
    if (!read_all(path, buf, sizeof buf)) { emit_fail("load", "unreadable"); return; }
    x = strtod(buf, &end);
    if (end == buf) { emit_fail("load", "unreadable"); return; }
    snprintf(val, sizeof val, "%.2f", x);
    if (x < 4.0) emit_ok("load", val);
    else { snprintf(detail, sizeof detail, "%s is 4 or more", val); emit_fail("load", detail); }
}

static void fmt_temp(double milli, char *out, size_t sz) {
    size_t len;
    snprintf(out, sz, "%.3f", milli / 1000.0);
    len = strlen(out);
    while (len >= 2 && out[len - 1] == '0' && out[len - 2] != '.') out[--len] = 0;
}

static void temp_verdict(double milli, int missing) {
    char val[64], detail[128];
    if (missing) { emit_ok("temp", "no sensor"); return; }
    fmt_temp(milli, val, sizeof val);
    if (milli < 85000.0) { snprintf(detail, sizeof detail, "%s C", val); emit_ok("temp", detail); }
    else { snprintf(detail, sizeof detail, "%s C is 85 or more", val); emit_fail("temp", detail); }
}

static void check_temp(const char *thermal) {
    char buf[P];
    char *end;
    double milli, maxv = 0.0;
    glob_t gl;
    size_t i;
    int found = 0;
    if (thermal && *thermal) {
        if (!read_all(thermal, buf, sizeof buf)) { emit_fail("temp", "unreadable"); return; }
        milli = strtod(buf, &end);
        if (end == buf) { emit_fail("temp", "unreadable"); return; }
        temp_verdict(milli, 0);
        return;
    }
    if (glob("/sys/class/thermal/thermal_zone*/temp", 0, NULL, &gl) != 0) { temp_verdict(0.0, 1); return; }
    for (i = 0; i < gl.gl_pathc; i++) {
        if (!read_all(gl.gl_pathv[i], buf, sizeof buf)) continue;
        milli = strtod(buf, &end);
        if (end == buf) continue;
        if (!found || milli > maxv) { maxv = milli; found = 1; }
    }
    globfree(&gl);
    temp_verdict(maxv, !found);
}

int main(int argc, char **argv) {
    const char *house, *xo = "/home/no/Desktop/github/work/XO/32.Dec";
    const char *prisc = NULL, *loadavg = "/proc/loadavg", *thermal = NULL;
    char h[P], H[P], detail[128];
    int i = 2;
    if (argc < 2 || argv[1][0] == '-') {
        fprintf(stderr, "usage: grok_preflight_op <house> [--xo <dir>] [--prisc <path>] [--loadavg <file>] [--thermal <file>]\n");
        return 2;
    }
    house = argv[1];
    while (i < argc) {
        if (!strcmp(argv[i], "--xo") && i + 1 < argc) xo = argv[++i];
        else if (!strcmp(argv[i], "--prisc") && i + 1 < argc) prisc = argv[++i];
        else if (!strcmp(argv[i], "--loadavg") && i + 1 < argc) loadavg = argv[++i];
        else if (!strcmp(argv[i], "--thermal") && i + 1 < argc) thermal = argv[++i];
        else {
            fprintf(stderr, "grok_preflight_op: unknown or incomplete option: %s\n", argv[i]);
            return 2;
        }
        i++;
    }
    if (snprintf(h, sizeof h, "%s", house) >= (int)sizeof h ||
        snprintf(H, sizeof H, "%s/&.widgits/_shared-lib/harness", house) >= (int)sizeof H) {
        fprintf(stderr, "grok_preflight_op: path too long\n");
        return 2;
    }
    check_git(h);
    check_prog("opencode");
    check_prog("cline");
    check_harness_ops(H);
    check_prisc(prisc);
    check_colab(h);
    check_xo(xo);
    check_cases(H);
    check_load(loadavg);
    check_temp(thermal);
    if (fails == 0) puts("READY");
    else { snprintf(detail, sizeof detail, "NOT READY %d", fails); puts(detail); }
    return fails == 0 ? 0 : 1;
}
