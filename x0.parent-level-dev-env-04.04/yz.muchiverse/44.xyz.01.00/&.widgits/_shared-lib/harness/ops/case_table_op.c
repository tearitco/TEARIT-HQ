/* case_table_op - prints a PASS/FAIL table of harness cases by reading each case's verdict file, optionally running the distinct pal files first under a pid lock.
 * Usage: case_table_op <harness_dir> <prefix> [--run] [--prisc <path>]
 * Input: <harness_dir>/cases/<prefix>*.pdl (each may contain `RESULTS | <path>` relative to cases/, default `results/<name>.txt`), <harness_dir>/<name>.pal (a pal's text contains `cases/<name>.pdl`), and <results>.verdict.txt whose first line is `VERDICT|PASS|passed=N|failed=M|cases=<file>` (or FAIL/SKIP) followed by `FAIL|<case>/<label>` lines.
 * With --run a verdict file not rewritten by the run (older than the run start) is marked +STALE (hand-added 2026-12-21).
 * Output: stdout table `case | status | passed | failed | first FAIL line`, one row per case, then `SUMMARY pass=P fail=F nopal=N noresult=R stale=S`; stderr for usage/lock errors.
 * Exit: 0 if F==0 and N==0 and R==0, 1 otherwise, 2 bad usage / no cases match, 3 lock held by a live pid.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o case_table_op case_table_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>

#define PATH_SZ 4096
#define NAME_SZ 512
#define LINE_SZ 8192
#define PAL_MAX (1 << 20)
#define MAX_CASES 4096
#define MAX_PALS 4096

struct CaseRec {
    char name[NAME_SZ];
    char path[PATH_SZ];
    int pal_idx;
};

struct PalRec {
    char name[NAME_SZ];
};

struct Row {
    char status[64];
    char passed[32];
    char failed[32];
    char first_fail[LINE_SZ];
    time_t mtime;
};

static struct CaseRec cases[MAX_CASES];
static int n_cases;
static struct PalRec pals[MAX_PALS];
static int n_pals;
static char palbuf[PAL_MAX + 1];
static char g_lock[PATH_SZ];
static int g_lock_owned;

static void die(int code, const char *msg) {
    if (g_lock_owned) unlink(g_lock);
    fprintf(stderr, "case_table_op: %s\n", msg);
    exit(code);
}

static int fmt(char *dst, size_t n, const char *f, ...) {
    va_list ap;
    int r;
    va_start(ap, f);
    r = vsnprintf(dst, n, f, ap);
    va_end(ap);
    return (r >= 0 && (size_t)r < n) ? 0 : -1;
}

static void trim(char *s) {
    size_t len = strlen(s), a = 0;
    while (a < len && isspace((unsigned char)s[a])) a++;
    while (len > a && isspace((unsigned char)s[len - 1])) len--;
    memmove(s, s + a, len - a);
    s[len - a] = '\0';
}

static void strip_eol(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = '\0';
}

static int cmp_case(const void *a, const void *b) {
    return strcmp(((const struct CaseRec *)a)->name, ((const struct CaseRec *)b)->name);
}

static int cmp_pal(const void *a, const void *b) {
    return strcmp(((const struct PalRec *)a)->name, ((const struct PalRec *)b)->name);
}

static int is_reg_file(const char *path) {
    struct stat sb;
    return stat(path, &sb) == 0 && S_ISREG(sb.st_mode);
}

static int load_pal(const char *path) {
    FILE *f = fopen(path, "rb");
    size_t n;
    int err;
    if (!f) return -1;
    n = fread(palbuf, 1, sizeof palbuf, f);
    err = ferror(f);
    fclose(f);
    if (err || n > PAL_MAX) return -1;
    palbuf[n] = '\0';
    return 0;
}

static int lock_is_held(const char *path, long *out_pid) {
    FILE *f = fopen(path, "r");
    char buf[128], *p, *e;
    long pid;
    if (!f) return 0;
    if (!fgets(buf, sizeof buf, f)) { fclose(f); return 0; }
    fclose(f);
    p = buf;
    while (*p == ' ' || *p == '\t') p++;
    if (!isdigit((unsigned char)*p)) return 0;
    errno = 0;
    pid = strtol(p, &e, 10);
    if (pid <= 0 || errno == ERANGE || e == p) return 0;
    while (*e == ' ' || *e == '\t' || *e == '\r' || *e == '\n') e++;
    if (*e != '\0') return 0;
    if (kill((pid_t)pid, 0) == 0 || errno == EPERM) { *out_pid = pid; return 1; }
    return 0;
}

static int take_lock(void) {
    long pid = 0;
    FILE *f;
    if (lock_is_held(g_lock, &pid)) {
        fprintf(stderr, "lock held by pid %ld\n", pid);
        return -1;
    }
    f = fopen(g_lock, "w");
    if (!f) return -1;
    fprintf(f, "%ld\n", (long)getpid());
    if (fclose(f)) return -1;
    g_lock_owned = 1;
    return 0;
}

static void run_pal(const char *hdir, const char *pal_name, const char *prisc) {
    pid_t pid = fork();
    int st;
    if (pid < 0) { fprintf(stderr, "case_table_op: fork failed\n"); return; }
    if (pid == 0) {
        int fd;
        char *av[] = { "nice", "-n", "15", (char *)prisc, (char *)pal_name, NULL };
        if (chdir(hdir)) _exit(127);
        fd = open("/dev/null", O_WRONLY);
        if (fd < 0) _exit(127);
        if (dup2(fd, STDOUT_FILENO) < 0 || dup2(fd, STDERR_FILENO) < 0) _exit(127);
        if (fd > 2) close(fd);
        alarm(900);
        execvp("nice", av);
        _exit(127);
    }
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
}

static void results_from_case(const char *cpath, char *out, size_t cap) {
    FILE *f;
    char line[LINE_SZ];
    out[0] = '\0';
    if (!(f = fopen(cpath, "r"))) return;
    while (fgets(line, sizeof line, f)) {
        char *p = line, *bar;
        if (*p == '#') continue;
        while (*p == ' ' || *p == '\t') p++;
        if (strncmp(p, "RESULTS", 7) != 0) continue;
        if (p[7] != ' ' && p[7] != '\t' && p[7] != '|' && p[7] != '\r' && p[7] != '\n' && p[7] != '\0') continue;
        bar = strchr(p, '|');
        if (!bar) continue;
        bar++;
        trim(bar);
        if (*bar) snprintf(out, cap, "%s", bar);
        break;
    }
    fclose(f);
}

static void row_init(struct Row *r, const char *status) {
    snprintf(r->status, sizeof r->status, "%s", status);
    snprintf(r->passed, sizeof r->passed, "-");
    snprintf(r->failed, sizeof r->failed, "-");
    snprintf(r->first_fail, sizeof r->first_fail, "-");
    r->mtime = 0;
}

static int read_verdict(const char *vpath, struct Row *r) {
    FILE *f = fopen(vpath, "r");
    char line[LINE_SZ], *p, *e, *q, st_tok[32];
    long pv = -1, fv = -1;
    struct stat sb;
    if (!f) return -1;
    if (!fgets(line, sizeof line, f)) { fclose(f); return -1; }
    strip_eol(line);
    p = NULL;
    if (strncmp(line, "VERDICT|", 8) == 0) {
        e = strchr(line + 8, '|');
        if (e) {
            snprintf(st_tok, sizeof st_tok, "%.*s", (int)(e - (line + 8)), line + 8);
            if (!strcmp(st_tok, "PASS")) p = "PASS";
            else if (!strcmp(st_tok, "FAIL")) p = "FAIL";
            else if (!strcmp(st_tok, "SKIP")) p = "SKIP";
        }
    }
    if (!p) { fclose(f); return -1; }
    snprintf(r->status, sizeof r->status, "%s", p);
    q = strstr(line, "passed=");
    if (q) { errno = 0; e = NULL; pv = strtol(q + 7, &e, 10); if (e == q + 7 || errno == ERANGE) pv = -1; }
    q = strstr(line, "failed=");
    if (q) { errno = 0; e = NULL; fv = strtol(q + 7, &e, 10); if (e == q + 7 || errno == ERANGE) fv = -1; }
    if (pv >= 0) snprintf(r->passed, sizeof r->passed, "%ld", pv);
    else snprintf(r->passed, sizeof r->passed, "-");
    if (fv >= 0) snprintf(r->failed, sizeof r->failed, "%ld", fv);
    else snprintf(r->failed, sizeof r->failed, "-");
    r->first_fail[0] = '\0';
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "FAIL|", 5) == 0) {
            strip_eol(line);
            snprintf(r->first_fail, sizeof r->first_fail, "%s", line);
            break;
        }
    }
    fclose(f);
    if (stat(vpath, &sb)) return -1;
    r->mtime = sb.st_mtime;
    if (!r->first_fail[0]) snprintf(r->first_fail, sizeof r->first_fail, "-");
    return 0;
}

int main(int argc, char **argv) {
    const char *hdir = NULL, *prefix = NULL, *prisc_opt = NULL, *env_prisc, *prisc, *env_lock;
    char cdir[PATH_SZ], needle[PATH_SZ], prisc_buf[PATH_SZ];
    DIR *d;
    struct dirent *de;
    size_t plen;
    int i, j, run = 0, lock_owned = 0;
    int seen[MAX_PALS];
    long P = 0, F = 0, N = 0, R = 0, S = 0;
    time_t t0 = 0;

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--run")) run = 1;
        else if (!strcmp(argv[i], "--prisc")) {
            if (i + 1 >= argc) { fprintf(stderr, "usage: case_table_op <harness_dir> <prefix> [--run] [--prisc <path>]\n"); return 2; }
            prisc_opt = argv[++i];
        } else if (argv[i][0] == '-' && argv[i][1] == '-') {
            fprintf(stderr, "usage: case_table_op <harness_dir> <prefix> [--run] [--prisc <path>]\n");
            return 2;
        } else if (!hdir) hdir = argv[i];
        else if (!prefix) prefix = argv[i];
        else { fprintf(stderr, "usage: case_table_op <harness_dir> <prefix> [--run] [--prisc <path>]\n"); return 2; }
    }
    if (!hdir || !prefix) {
        fprintf(stderr, "usage: case_table_op <harness_dir> <prefix> [--run] [--prisc <path>]\n");
        return 2;
    }
    env_prisc = getenv("PRISC");
    prisc = prisc_opt ? prisc_opt : ((env_prisc && env_prisc[0]) ? env_prisc : "prisc");
    if (prisc[0] != '/' && strchr(prisc, '/')) {
        char cwd[PATH_SZ];
        if (!getcwd(cwd, sizeof cwd)) die(2, "getcwd failed");
        if (!fmt(prisc_buf, sizeof prisc_buf, "%s/%s", cwd, prisc) && access(prisc_buf, F_OK) == 0) prisc = prisc_buf;
    }
    env_lock = getenv("CASE_TABLE_LOCK");
    if (env_lock && env_lock[0]) {
        if (fmt(g_lock, sizeof g_lock, "%s", env_lock)) die(2, "lock path too long");
    } else {
        snprintf(g_lock, sizeof g_lock, "/tmp/case_table.lock");
    }

    plen = strlen(prefix);
    if (fmt(cdir, sizeof cdir, "%s/cases", hdir)) die(2, "path too long");
    d = opendir(cdir);
    if (!d) die(2, "cannot open cases dir");
    while ((de = readdir(d))) {
        size_t l = strlen(de->d_name);
        char p[PATH_SZ];
        if (l < plen + 4 || strncmp(de->d_name, prefix, plen) || strcmp(de->d_name + l - 4, ".pdl")) continue;
        if (fmt(p, sizeof p, "%s/%s", cdir, de->d_name) || !is_reg_file(p)) continue;
        if (n_cases >= MAX_CASES) { closedir(d); die(2, "too many cases"); }
        snprintf(cases[n_cases].name, sizeof cases[n_cases].name, "%.*s", (int)(l - 4), de->d_name);
        snprintf(cases[n_cases].path, sizeof cases[n_cases].path, "%s", p);
        cases[n_cases].pal_idx = -1;
        n_cases++;
    }
    closedir(d);
    if (n_cases == 0) { fprintf(stderr, "no cases match\n"); return 2; }
    qsort(cases, (size_t)n_cases, sizeof cases[0], cmp_case);

    d = opendir(hdir);
    if (!d) die(2, "cannot open harness dir");
    while ((de = readdir(d))) {
        size_t l = strlen(de->d_name);
        char p[PATH_SZ];
        if (l <= 4 || strcmp(de->d_name + l - 4, ".pal")) continue;
        if (fmt(p, sizeof p, "%s/%s", hdir, de->d_name) || !is_reg_file(p)) continue;
        if (n_pals >= MAX_PALS) { closedir(d); die(2, "too many pals"); }
        snprintf(pals[n_pals].name, sizeof pals[n_pals].name, "%s", de->d_name);
        n_pals++;
    }
    closedir(d);
    qsort(pals, (size_t)n_pals, sizeof pals[0], cmp_pal);

    for (i = 0; i < n_pals; i++) {
        char p[PATH_SZ];
        if (fmt(p, sizeof p, "%s/%s", hdir, pals[i].name)) die(2, "path too long");
        if (load_pal(p)) continue;
        for (j = 0; j < n_cases; j++) {
            if (cases[j].pal_idx >= 0) continue;
            if (fmt(needle, sizeof needle, "cases/%s.pdl", cases[j].name)) die(2, "case name too long");
            if (strstr(palbuf, needle)) cases[j].pal_idx = i;
        }
    }

    if (run) {
        if (take_lock() != 0) return 3;
        lock_owned = 1;
        memset(seen, 0, sizeof seen);
        t0 = time(NULL);
        for (i = 0; i < n_cases; i++) {
            int p = cases[i].pal_idx;
            if (p >= 0 && !seen[p]) {
                seen[p] = 1;
                run_pal(hdir, pals[p].name, prisc);
            }
        }
    }

    puts("case | status | passed | failed | first FAIL line");
    for (i = 0; i < n_cases; i++) {
        struct Row r;
        char rel[PATH_SZ] = "", vpath[PATH_SZ] = "";
        int have_verdict = 0;
        if (cases[i].pal_idx < 0) {
            row_init(&r, "NO_PAL");
        } else {
            results_from_case(cases[i].path, rel, sizeof rel);
            if (rel[0]) {
                if (rel[0] == '/') {
                    if (fmt(vpath, sizeof vpath, "%s.verdict.txt", rel)) die(2, "path too long");
                } else if (fmt(vpath, sizeof vpath, "%s/cases/%s.verdict.txt", hdir, rel)) die(2, "path too long");
                have_verdict = (read_verdict(vpath, &r) == 0);
            } else {
                char v1[PATH_SZ], v2[PATH_SZ];
                if (fmt(v1, sizeof v1, "%s/cases/results/%s.txt.verdict.txt", hdir, cases[i].name) ||
                    fmt(v2, sizeof v2, "%s/results/%s.txt.verdict.txt", hdir, cases[i].name)) die(2, "path too long");
                if (read_verdict(v1, &r) == 0) { snprintf(vpath, sizeof vpath, "%s", v1); have_verdict = 1; }
                else if (read_verdict(v2, &r) == 0) { snprintf(vpath, sizeof vpath, "%s", v2); have_verdict = 1; }
            }
            if (!have_verdict) row_init(&r, "NO_RESULT");
        }
        if (have_verdict) {
            struct stat sc, sp;
            int stale = 0;
            /* with --run a verdict older than the run start means the pal did not rewrite it */
            if (run) { if (r.mtime < t0) stale = 1; }
            else if (stat(cases[i].path, &sc) == 0 && r.mtime < sc.st_mtime) stale = 1;
            if (!run && !stale && cases[i].pal_idx >= 0) {
                char p[PATH_SZ];
                if (fmt(p, sizeof p, "%s/%s", hdir, pals[cases[i].pal_idx].name)) die(2, "path too long");
                if (stat(p, &sp) == 0 && r.mtime < sp.st_mtime) stale = 1;
            }
            if (stale) {
                char st[64];
                if (fmt(st, sizeof st, "%s+STALE", r.status)) die(2, "status too long");
                snprintf(r.status, sizeof r.status, "%s", st);
            }
        }
        printf("%s | %s | %s | %s | %s\n", cases[i].name, r.status, r.passed, r.failed, r.first_fail);
        if (!strcmp(r.status, "PASS") || !strcmp(r.status, "PASS+STALE")) P++;
        else if (!strcmp(r.status, "FAIL") || !strcmp(r.status, "FAIL+STALE")) F++;
        else if (!strcmp(r.status, "NO_PAL")) N++;
        else if (!strcmp(r.status, "NO_RESULT")) R++;
        if (strstr(r.status, "+STALE")) S++;
    }
    printf("SUMMARY pass=%ld fail=%ld nopal=%ld noresult=%ld stale=%ld\n", P, F, N, R, S);
    if (lock_owned) unlink(g_lock);
    return (F == 0 && N == 0 && R == 0) ? 0 : 1;
}
