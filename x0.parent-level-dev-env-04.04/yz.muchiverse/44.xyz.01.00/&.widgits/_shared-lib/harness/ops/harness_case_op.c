/* harness_case_op - runs one .pdl CASE FILE and appends PASS/FAIL rows to a results ledger. The op a pal harness execs (prisc `exec` ignores a child's exit status and
 * discards its output, so a pal cannot assert by itself: assertions are rows written to a file, and harness_verdict_op turns them into a verdict).
 *
 * Usage: harness_case_op <cases.pdl> [house_root]      (house_root defaults to the case file's own folder walked up to the dir that holds `xyzfs`)
 * Case file (pipe-delimited `VERB | a | b | ...`, '#' comments; strings may use \n \t \p (a literal '|') and $T = the scratch dir, $HOUSE = the house root):
 *   Escapes in any field: \n newline, \t tab, \p a literal bar, \\ one backslash
 *   RESULTS   | <path>                 results ledger, relative to the case file's folder (required, first)
 *   INCLUDE   | <fixture.pdl>          run the rows of a fixture (path relative to this case file's folder, e.g. ../fixtures/editor_house.pdl, fixtures live in harness/fixtures) in place; nests up to 4 deep; a missing file FAILs. Added 2026-11-05
 *   SNAPSHOT  | <name> | <abs file> | ...   save live files (hash + a copy under $T) before a LIVE case changes them; RESTORE | <name> | <label>  puts them back and PASSes only if every hash matches again (a file that did not exist is removed). Absolute paths and files only; RESTORE writes only what a SNAPSHOT recorded. Added 2026-11-05
 *   CASE      | <name>                 label prefix for the checks that follow
 *   SCRATCH   |                        create a scratch dir (/tmp/hc_XXXXXX) = $T
 *   MKDIR     | <path under $T>
 *   COPY      | <src under $HOUSE> | <dst under $T>      copies a file, keeps its mode
 *   PLAY_PAGE | <event package dir under $T> | <trigger> | [state dir under $T, default <pkg>/event_pkg/pages/page_1]   plays the package with digipet/ops/event_page_op (prisc and event_page_op are compiled into $T on first use) and acts as a RUN row: follow it with EXPECT_EXIT / EXPECT_HAS. Exit 1 = no page matched the trigger. Needs xyzfs under $T if the page walks up to the house (cmd_N.sh does).
 *   COPYDIR   | <dir under $HOUSE> | <dst dir under $T> | <names to skip, comma separated, optional>     copies a whole tree (regular files and dirs only, modes kept, symlinks skipped); a skipped name is
 *                                                  left out at ANY depth (e.g. state,board,+x). Added 2026-10-17 so a playthrough harness can copy a game folder without a shell
 *   WRITE     | <path under $T> | <text>                write a file (the text is everything after the path, so it may contain ' | ')
 *   RUN       | <argv0> | <arg1> | ...                   fork/exec (NO shell), stdout+stderr captured, exit code kept; fields are argv entries, so no quoting
 *   EXPECT_EXIT   | <n>            | <label>
 *   (the READ verbs below and WAIT_HAS also take an ABSOLUTE path, e.g. a live state file; WRITE/APPEND/MKDIR/COPY never leave $T)
 *   EXPECT_FILE   | <path> | <exact text> | <label>
 *   EXPECT_NOFILE | <path>         | <label>          EXPECT_EXISTS | <path> | <label>      the path exists (a touched, empty file counts)
 *   EXPECT_HAS    | <path> | <substring> | <label>       file contains it   (EXPECT_LACKS: file does not contain it)
 *   EXPECT_OUT    | <substring>    | <label>              last RUN's output contains it
 *   EXPECT_OUT_IS | <text> | <label>                    last RUN's output (trailing newlines trimmed) equals it exactly;  EXPECT_OUT_LACKS | <substring> | <label>
 *   CALC      | <var> | <a> | <op> | <b>               $var = a op b as numbers (op: + - * /; printed with up to 4 decimals, trailing zeros trimmed). a and b are expanded first ($vars, numbers)
 *   EXPECT_GE | <a> | <b> | <label>   /   EXPECT_LE | <a> | <b> | <label>      numeric a >= b / a <= b (a and b expanded; a non-number counts as a FAIL, never a pass)   (added 2026-11-04 for image and clock checks)
 *   NEEDENV   | <NAME> | <NAME> ...                 each NAME is read from the CALLER's environment and becomes $NAME in this case (addresses and logins never live in a case file). If any is unset or empty the case
 *                                                  writes `SKIP|<case file>|needs environment: ...`, runs nothing after this row and the verdict is SKIP, not FAIL (added 2026-11-04 for the cross-machine checks)
 *   ENV       | <NAME> | <value>                         setenv for every later RUN/SPAWN (an empty value unsets it)
 *   SPAWN     | <var> | <argv0> | <arg> ...              start a background process in its own process group, no shell; $<var> = its pid; killed (group) by CLEAN / at the end
 *   SLEEP     | <ms>
 *   WAIT_HAS  | <path under $T> | <substring> | <max_ms> | <label>     poll every 10 ms until the file contains it: PASS inside max_ms, else FAIL (the PASS row's detail is the wait)
 *   EXPECT_ALIVE | <pid or $var> | <label>   /   EXPECT_DEAD | <pid or $var> | <label>      kill(pid, 0)
 *   APPEND    | <path under $T> | <text>               append to a file (like WRITE, but keeps what is there)
 *   APPENDFILE| <src under $HOUSE> | <dst under $T>      append a whole file's bytes to dst (2026-11-30: builds one JS page from two files, e.g. nacl-fast.js + chain.js, without a shell)
 *   CAPTURE   | <var>                                    $var = the last RUN's output with trailing newlines trimmed
 *   SUMTREE   | <var> | <dir under $T>                    $var = a hash of every file under the dir (sorted path + content): "did this tree change?"
 *   EXPECT_EQ | <a> | <b> | <label>      /   EXPECT_NE | <a> | <b> | <label>      compare two expanded strings (e.g. two $vars)
 *   CLEAN     |                        kill every SPAWNed group, remove the scratch dir (only one this op created)
 * Variables: $T, $HOUSE, and every SPAWN var ($name = [A-Za-z0-9_]+; an unknown $name stays literal).
 * Results rows (append-only): RUN|<epoch_ms>|<case file>   then   PASS|<case>/<label>   or   FAIL|<case>/<label>|<what was seen>
 * Nothing here touches the live house unless a case file names a live path itself: always work under $T. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <sys/wait.h>
#endif
#include <sys/time.h>
#include <ftw.h>
#include <ctype.h>
#include <libgen.h>
#include <signal.h>
#include <fcntl.h>
#include <dirent.h>

#define P 4096
/* The operating system calls of this op: os_init, os_run, os_spawn, os_alive, os_kill_all, os_shell, os_mktemp, os_is_scratch, os_is_abs, os_abs.
 * Linux is below; the Windows twin is harness_os_win.c (2026-12-24). The case logic calls only these. */
#ifdef _WIN32
#define HARNESS_CASE_OP
#include "harness_os_win.c"
#endif
#define RUNMAX 48   /* arguments of a RUN/spawn row (was 16, and the rest were dropped without a word: a long BPWIN row lost its last steps and still passed) */
#define FMAX 128   /* fields per row; a WRITE of a whole .pdl is one row with many bars */
static char T[P], HOUSE[P], CASE[256] = "", RESULTS[P], OUT[16384];
static int last_exit = -1, made_scratch;
#define MAXVAR 96   /* was 32; teario_stampimg needs about 40 distinct names (D106 added the brick and coin pictures) */
static struct { char name[48], val[P]; } VARS[MAXVAR]; static int NVARS;
#ifndef _WIN32
static int os_is_abs(const char *a) { return a[0] == '/'; }
static void os_abs(char *o, size_t cap, const char *a) { snprintf(o, cap, "%s", a); }
#endif
/* READ verbs (EXPECT_FILE/HAS/LACKS/EXISTS/NOFILE, WAIT_HAS) accept an absolute path (a live file the case only looks at); writers (WRITE, APPEND, MKDIR, COPY) stay under $T */
static void rpath(char *o, size_t cap, const char *a) { if (os_is_abs(a)) os_abs(o, cap, a); else snprintf(o, cap, "%s/%s", T, a); }
static const char *var_get(const char *name) {
    if (!strcmp(name, "T")) return T;
    if (!strcmp(name, "HOUSE")) return HOUSE;
    for (int i = 0; i < NVARS; i++) if (!strcmp(VARS[i].name, name)) return VARS[i].val;
    return NULL;
}
static void var_set(const char *name, const char *val) {
    for (int i = 0; i < NVARS; i++) if (!strcmp(VARS[i].name, name)) { snprintf(VARS[i].val, sizeof VARS[i].val, "%s", val); return; }
    if (NVARS < MAXVAR) { snprintf(VARS[NVARS].name, sizeof VARS[NVARS].name, "%s", name); snprintf(VARS[NVARS].val, sizeof VARS[NVARS].val, "%s", val); NVARS++; }
}
#ifndef _WIN32
static pid_t SPAWNED[64]; static int NSPAWNED;
static void os_init(void) { }
static int os_is_scratch(const char *t) { return !strncmp(t, "/tmp/hc_", 8); }
static int os_mktemp(char *t, size_t n) { snprintf(t, n, "/tmp/hc_XXXXXX"); return mkdtemp(t) != NULL; }
static int os_shell(const char *cmd) { return system(cmd); }
/* Anything the case started inside its scratch house that is NOT in a SPAWN group: a game that forks a detached daemon (setsid) leaves it running after the scratch is removed
 * (2026-10-25: three lc_clock daemons from deleted /tmp/hc_* houses, found spinning). Kill every process whose command line or working directory is under the scratch dir.
 * Only a dir this op created under /tmp/hc_ is ever matched; this op and its parent are never killed. Two passes, because a killed parent may have just forked a child. */
static void kill_under_scratch(void) {
    if (!made_scratch || !os_is_scratch(T) || strlen(T) < 12) return;
    pid_t me = getpid(), par = getppid();
    for (int pass = 0; pass < 2; pass++) {
        DIR *d = opendir("/proc"); if (!d) return; struct dirent *e;
        while ((e = readdir(d))) {
            if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
            pid_t pid = (pid_t)atoi(e->d_name); if (pid == me || pid == par || pid <= 1) continue;
            char pa[64], cl[4096] = "", cw[P] = ""; ssize_t n;
            snprintf(pa, sizeof pa, "/proc/%d/cmdline", (int)pid); { FILE *f = fopen(pa, "r"); if (f) { n = (ssize_t)fread(cl, 1, sizeof cl - 1, f); fclose(f); if (n < 0) n = 0; cl[n] = 0; for (ssize_t i = 0; i < n; i++) if (!cl[i]) cl[i] = ' '; } }
            snprintf(pa, sizeof pa, "/proc/%d/cwd", (int)pid); n = readlink(pa, cw, sizeof cw - 1); if (n > 0) cw[n] = 0;
            if (strstr(cl, T) || strstr(cw, T)) kill(pid, SIGKILL);
        }
        closedir(d); usleep(30000);
    }
}
static void os_kill_all(void) { kill_under_scratch(); for (int i = 0; i < NSPAWNED; i++) { kill(-SPAWNED[i], SIGKILL); waitpid(SPAWNED[i], NULL, 0);   /* SIGKILL cannot be ignored, so a blocking reap is safe and leaves no zombie for EXPECT_DEAD */ } NSPAWNED = 0; }
/* RUN: fork/exec without a shell in cwd, stdout and stderr captured; returns the exit code (128 + n for signal n) */
static int os_run(char **av, const char *cwd, char *out, size_t cap) {
    int pfd[2], st = 0; pid_t pid; size_t k = 0; ssize_t r; out[0] = 0;
    if (pipe(pfd) != 0) return 127;
    if ((pid = fork()) == 0) { dup2(pfd[1], 1); dup2(pfd[1], 2); close(pfd[0]); close(pfd[1]); if (cwd[0]) { if (chdir(cwd)) {} } execvp(av[0], av); _exit(127); }
    close(pfd[1]);
    while (k < cap - 1 && (r = read(pfd[0], out + k, cap - 1 - k)) > 0) k += (size_t)r;
    out[k] = 0; close(pfd[0]); waitpid(pid, &st, 0); return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
}
static long os_spawn(char **av, const char *cwd) {
    pid_t pid; if (NSPAWNED >= 64) return -1;
    if ((pid = fork()) == 0) { setpgid(0, 0); { int dn = open("/dev/null", O_RDWR); if (dn >= 0) { dup2(dn, 0); dup2(dn, 1); dup2(dn, 2); if (dn > 2) close(dn); } } if (cwd[0]) { if (chdir(cwd)) {} } execvp(av[0], av); _exit(127); }
    setpgid(pid, pid); SPAWNED[NSPAWNED++] = pid; return (long)pid;
}
static int os_alive(long pid) {
    waitpid((pid_t)pid, NULL, WNOHANG);   /* reap a SPAWNed child that already exited: a zombie still answers kill(pid, 0) */
    return kill((pid_t)pid, 0) == 0;
}
#endif
static long long now_ms(void) { struct timeval tv; gettimeofday(&tv, NULL); return (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000; }

static char *trim(char *s) { char *e; while (*s == ' ' || *s == '\t') s++; e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0; return s; }
/* expand \n \t and $T / $HOUSE / $spawnvar into out */
static void expand(const char *in, char *out, size_t n) {
    size_t o = 0;
    for (const char *p = in; *p && o + 2 < n; ) {
        if (p[0] == '\\' && p[1] == 'n') { out[o++] = '\n'; p += 2; }
        else if (p[0] == '\\' && p[1] == 't') { out[o++] = '\t'; p += 2; }
        else if (p[0] == '\\' && p[1] == 'p') { out[o++] = '|'; p += 2; }   /* \p = a literal bar (a field cannot contain one) */
        else if (p[0] == '\\' && p[1] == '\\') { out[o++] = '\\'; p += 2; }   /* \\ = one backslash (2026-11-04: bv_keys wants the two characters backslash-n for Enter: write \\n) */
        else if (p[0] == '$' && (isalnum((unsigned char)p[1]) || p[1] == '_')) {
            char nm[48]; size_t k = 0; const char *q = p + 1; const char *val;
            while ((isalnum((unsigned char)*q) || *q == '_') && k < sizeof nm - 1) nm[k++] = *q++;
            nm[k] = 0;
            if ((val = var_get(nm))) { o += (size_t)snprintf(out + o, n - o, "%s", val); p = q; }
            else out[o++] = *p++;
        }
        else out[o++] = *p++;
    }
    out[o] = 0;
}
static void row(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void row(const char *fmt, ...) {
    char buf[8192]; __builtin_va_list ap; __builtin_va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); __builtin_va_end(ap);
    FILE *f = RESULTS[0] ? fopen(RESULTS, "a") : NULL;
    if (f) { fputs(buf, f); fputc('\n', f); fclose(f); }
    puts(buf);
}
static void check(int ok, const char *label, const char *seen) {
    if (ok) row("PASS|%s/%s", CASE, label); else row("FAIL|%s/%s|%s", CASE, label, seen ? seen : "");
}
/* FNV-1a 64 over every regular file under dir: sorted relative path, then content. Enough to tell "changed or not"; not a security hash. */
static char (*TREE)[P]; static int NTREE, CTREE; static size_t TREELEN;
static int tree_cb(const char *p, const struct stat *sb, int t, struct FTW *w) {
    (void)sb; (void)w; if (t != FTW_F) return 0;
    if (NTREE == CTREE) { CTREE = CTREE ? CTREE * 2 : 256; TREE = realloc(TREE, (size_t)CTREE * P); if (!TREE) return 1; }
    snprintf(TREE[NTREE++], P, "%s", p + TREELEN); return 0;
}
static int tree_cmp(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }
static void tree_hash(const char *dir, char *out, size_t n) {
    unsigned long long h = 1469598103934665603ULL; char path[P + 8]; unsigned char buf[8192];
    NTREE = 0; TREELEN = strlen(dir) + 1;
    nftw(dir, tree_cb, 16, FTW_PHYS);
    if (NTREE) qsort(TREE, (size_t)NTREE, P, tree_cmp);
    for (int i = 0; i < NTREE; i++) {
        FILE *f; size_t k; const unsigned char *c;
        for (c = (const unsigned char *)TREE[i]; *c; c++) { h ^= *c; h *= 1099511628211ULL; }
        h ^= 0; h *= 1099511628211ULL;
        snprintf(path, sizeof path, "%s/%s", dir, TREE[i]);
        if ((f = fopen(path, "rb"))) { while ((k = fread(buf, 1, sizeof buf, f)) > 0) for (size_t j = 0; j < k; j++) { h ^= buf[j]; h *= 1099511628211ULL; } fclose(f); }
        h ^= 1; h *= 1099511628211ULL;
    }
    snprintf(out, n, "%016llx", h);
}
static int rm_cb(const char *p, const struct stat *sb, int t, struct FTW *w) { (void)sb; (void)t; (void)w; return remove(p); }
static int rd_all(const char *path, char *out, size_t n) { FILE *f = fopen(path, "r"); size_t k; if (!f) return -1; k = fread(out, 1, n - 1, f); out[k] = 0; fclose(f); return (int)k; }
/* 2026-12-13: EXPECT_HAS / EXPECT_LACKS searched only the first 16 KB, so a long listing (the 512-word bank) could not be checked. This searches the WHOLE file in chunks.
 * Returns -1 when the file is missing, 1 when the needle is in it, 0 when not. Needles longer than 1024 bytes are refused by the caller. */
static int file_contains(const char *path, const char *needle) {
    FILE *f = fopen(path, "rb"); if (!f) return -1;
    size_t nl = strlen(needle); if (!nl) { fclose(f); return 0; }
    static char buf[65536 + 1024]; size_t keep = 0; int found = 0;
    for (;;) {
        size_t n = fread(buf + keep, 1, 65536, f); if (n == 0) break;
        size_t tot = keep + n;
        for (size_t i = 0; !found && i + nl <= tot; i++) if (buf[i] == needle[0] && !memcmp(buf + i, needle, nl)) found = 1;
        if (found) break;
        keep = tot >= nl - 1 ? nl - 1 : tot; memmove(buf, buf + tot - keep, keep);
    }
    fclose(f); return found;
}
static int copy_file(const char *src, const char *dst) {
    FILE *a = fopen(src, "rb"), *b; char buf[8192]; size_t k; struct stat st;
    if (!a) return -1;
    b = fopen(dst, "wb");
    if (!b) { fclose(a); return -1; }
    while ((k = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, k, b);
    fclose(a); fclose(b);
    if (stat(src, &st) == 0) chmod(dst, st.st_mode & 0777);
    return 0;
}
/* COPYDIR: recursive copy, regular files + dirs only (a symlink is skipped, never followed); skip = comma list of basenames left out at any depth */
static int name_skipped(const char *name, const char *skip) {
    const char *s = skip; size_t n = strlen(name);
    while (s && *s) { const char *e = strchr(s, ','); size_t l = e ? (size_t)(e - s) : strlen(s); if (l == n && !strncmp(s, name, l)) return 1; s = e ? e + 1 : NULL; }
    return 0;
}
static void mkdirs(const char *path);
static int copy_tree(const char *src, const char *dst, const char *skip) {
    DIR *d = opendir(src); struct dirent *e; int n = 0;
    if (!d) return -1;
    mkdirs(dst);
    while ((e = readdir(d))) {
        char s2[P + 8], d2[P + 8]; struct stat st;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || name_skipped(e->d_name, skip)) continue;
        snprintf(s2, sizeof s2, "%s/%s", src, e->d_name); snprintf(d2, sizeof d2, "%s/%s", dst, e->d_name);
        if (lstat(s2, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { int k = copy_tree(s2, d2, skip); if (k > 0) n += k; }
        else if (S_ISREG(st.st_mode) && copy_file(s2, d2) == 0) n++;
    }
    closedir(d); return n;
}
static void mkdirs(const char *path) { char t[P]; snprintf(t, sizeof t, "%s", path); for (char *p = t + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(t, 0755); *p = '/'; } mkdir(t, 0755); }

/* SNAPSHOT / RESTORE (2026-11-05, decision D3): a LIVE case that changes the real desk saves the named files first and puts them back at the end, VERIFIED BY HASH (owner rule: "restore live changes after proof, verify by hash"). 5 of 9 live cases hand-rolled this with cp. Only ABSOLUTE paths (the live files, e.g. $HOUSE/@.apps/...); only files; RESTORE can only write the paths a SNAPSHOT recorded, so a case cannot overwrite anything else. A file that did not exist is removed again. */
#define SNAPMAX 96
static struct { char name[40]; char path[P]; int existed; char hash[20]; char copy[P]; } g_snap[SNAPMAX]; static int g_nsnap = 0;
static void file_hash(const char *path, char *out, size_t n) {
    unsigned long long h = 1469598103934665603ULL; unsigned char buf[8192]; size_t k; FILE *f = fopen(path, "rb");
    if (!f) { snprintf(out, n, "absent"); return; }
    while ((k = fread(buf, 1, sizeof buf, f)) > 0) for (size_t j = 0; j < k; j++) { h ^= buf[j]; h *= 1099511628211ULL; }
    fclose(f); snprintf(out, n, "%016llx", h);
}
static int cp_bytes(const char *src, const char *dst) {
    unsigned char buf[8192]; size_t k; FILE *a = fopen(src, "rb"), *b; char tmp[P + 8]; if (!a) return -1; snprintf(tmp, sizeof tmp, "%s.hc_tmp", dst);
    if (!(b = fopen(tmp, "wb"))) { fclose(a); return -1; }
    while ((k = fread(buf, 1, sizeof buf, a)) > 0) if (fwrite(buf, 1, k, b) != k) { fclose(a); fclose(b); remove(tmp); return -1; }
    fclose(a); if (fclose(b) != 0) { remove(tmp); return -1; } return rename(tmp, dst);
}
/* INCLUDE (2026-11-05, decision D2 in 02-architecture/DESIGN-CHOICE-TEST-AND-DECISION-LOG.md): rows of another .pdl (a FIXTURE, e.g. ../fixtures/editor_house.pdl, fixtures live in harness/fixtures) are run in place, then the case file goes on. A small stack, so a fixture may include another one; the depth is limited and a missing fixture fails loudly. */
#define INCMAX 4
static FILE *g_inc[INCMAX]; static int g_ninc = 0;
static char *next_line(char *buf, size_t n, FILE **cur) {
    for (;;) { if (fgets(buf, (int)n, *cur)) return buf; if (!g_ninc) return NULL; fclose(*cur); *cur = g_inc[--g_ninc]; }
}
/* --lint <case.pdl> (2026-12-08): READ-ONLY. A row whose first word is not a verb below is silently ignored by a normal run (EXPECT_HAS_OUT never ran), so name every such row. Keep this list equal to the dispatch in main(). */
static int lint_case(const char *path) {
    static const char *const KNOWN[] = { "APPEND","APPENDFILE","CALC","CAPTURE","CASE","CLEAN","COPY","COPYDIR","ENV","EXPECT_ALIVE","EXPECT_DEAD","EXPECT_EQ","EXPECT_EXISTS","EXPECT_EXIT","EXPECT_FILE","EXPECT_GE","EXPECT_HAS","EXPECT_LACKS","EXPECT_LE","EXPECT_NE","EXPECT_NOFILE","EXPECT_OUT","EXPECT_OUT_IS","EXPECT_OUT_LACKS","INCLUDE","MKDIR","NEEDENV","PLAY_PAGE","RESTORE","RESULTS","RUN","SCRATCH","SLEEP","SNAPSHOT","SPAWN","SUMTREE","WAIT_HAS","WRITE" };
    char line[P], tmp[P]; FILE *f = fopen(path, "r"); int n = 0, ln = 0; if (!f) { fprintf(stderr, "harness_case_op: no case file %s\n", path); return 2; }
    snprintf(tmp, sizeof tmp, "%s", path); const char *base = basename(tmp);
    while (fgets(line, sizeof line, f)) {
        char *p = trim(line), *bar; int known = 0; ln++;
        if (!*p || *p == '#') continue;
        if ((bar = strchr(p, '|'))) *bar = 0;
        p = trim(p);
        for (size_t i = 0; i < sizeof KNOWN / sizeof KNOWN[0]; i++) if (!strcmp(p, KNOWN[i])) known = 1;
        if (!known) { printf("UNKNOWN | %s | line %d | %s\n", base, ln, p); n++; }
    }
    fclose(f); printf("LINT | %d unknown\n", n); return n ? 6 : 0;
}
int main(int argc, char **argv) {
    char line[P], cdir[P], cpath[P]; FILE *f;
    if (argc < 2) { fprintf(stderr, "usage: harness_case_op <cases.pdl> [house_root]\n"); return 2; }
    if (argc == 3 && !strcmp(argv[1], "--lint")) return lint_case(argv[2]);
    os_init();
    if (!realpath(argv[1], cpath)) { fprintf(stderr, "harness_case_op: no case file %s\n", argv[1]); return 2; }
    snprintf(cdir, sizeof cdir, "%s", cpath); { char *d = dirname(cdir); memmove(cdir, d, strlen(d) + 1); }
    if (argc > 2) snprintf(HOUSE, sizeof HOUSE, "%s", argv[2]);
    else { snprintf(HOUSE, sizeof HOUSE, "%s", cdir); while (strlen(HOUSE) > 1) { char t[P]; struct stat st; snprintf(t, sizeof t, "%s/xyzfs", HOUSE); if (stat(t, &st) == 0) break; char *s = strrchr(HOUSE, '/'); if (!s || s == HOUSE) break; *s = 0; } }
    if (!(f = fopen(cpath, "r"))) return 2;
    while (next_line(line, sizeof line, &f)) {
        char *fld[FMAX]; int nf = 0; char *p = trim(line), *q;
        if (!*p || *p == '#') continue;
        /* split on '|'; the LAST slot keeps the whole remainder (bars included) instead of silently dropping it */
        for (q = p; nf < FMAX; ) { char *bar = strchr(q, '|'); fld[nf++] = q; if (!bar || nf == FMAX) break; *bar = 0; q = bar + 1; }
        for (int i = 0; i < nf; i++) fld[i] = trim(fld[i]);
        const char *v = fld[0]; char a[P], b[P], pa[P + 8], pb[P + 8];
        {   /* more fields than the verb takes = an unescaped '|' in the text (use \p): fail loudly instead of misreading the row */
            static const struct { const char *verb; int max; } LIM[] = { {"RESULTS",2},{"INCLUDE",2},{"SNAPSHOT",64},{"RESTORE",3},{"CASE",2},{"SCRATCH",1},{"MKDIR",2},{"COPY",3},{"COPYDIR",4},{"EXPECT_EXIT",3},{"EXPECT_FILE",4},{"EXPECT_NOFILE",3},{"CAPTURE",2},{"SUMTREE",3},{"EXPECT_EQ",4},{"EXPECT_NE",4},{"EXPECT_EXISTS",3},
                {"EXPECT_HAS",4},{"EXPECT_LACKS",4},{"EXPECT_OUT",3},{"EXPECT_OUT_IS",3},{"EXPECT_OUT_LACKS",3},{"ENV",3},{"SLEEP",2},{"WAIT_HAS",5},{"EXPECT_ALIVE",3},{"EXPECT_DEAD",3},{"CLEAN",1},{"PLAY_PAGE",4} };
            int bad = 0; for (size_t li = 0; li < sizeof LIM / sizeof LIM[0]; li++) if (!strcmp(v, LIM[li].verb) && nf > LIM[li].max && !(nf == LIM[li].max + 1 && !fld[nf - 1][0])) bad = 1;
            if (bad) { check(0, v, "row has extra fields: an unescaped | in the text? use \\p"); continue; }
        }
        if (!strcmp(v, "INCLUDE")) {      /* INCLUDE | <fixture .pdl, relative to this case file's folder>: run its rows here */
            char ip[P + 8]; snprintf(ip, sizeof ip, "%s/%s", cdir, nf >= 2 ? fld[1] : ""); FILE *nf2 = nf >= 2 ? fopen(ip, "r") : NULL;
            if (!nf2) check(0, "INCLUDE", "no such fixture file"); else if (g_ninc >= INCMAX) { fclose(nf2); check(0, "INCLUDE", "includes nested too deep"); } else { g_inc[g_ninc++] = f; f = nf2; }
            continue;
        }
        if (!strcmp(v, "PLAY_PAGE") && nf >= 3 && T[0]) {      /* PLAY_PAGE | <event package dir under $T> | <trigger> | [state dir under $T]: builds prisc + event_page_op into $T once, then becomes a RUN row, so EXPECT_EXIT / EXPECT_OUT / EXPECT_HAS judge it (2026-11-01) */
            static char pk[P], tr[64], sd[P], pr[P], ep[P]; struct stat bst; char cmd[4 * P];
            expand(fld[1], a, sizeof a); snprintf(pk, sizeof pk, "%s/%s", T, a); snprintf(tr, sizeof tr, "%s", fld[2]);
            if (nf >= 4 && fld[3][0]) { expand(fld[3], b, sizeof b); snprintf(sd, sizeof sd, "%s/%s", T, b); } else snprintf(sd, sizeof sd, "%s/event_pkg/pages/page_1", pk);      /* a page's `exec cmd_1.sh` is relative to the state dir */
            snprintf(pr, sizeof pr, "%s/prisc", T); snprintf(ep, sizeof ep, "%s/event_page_op", T);
            if (stat(pr, &bst) != 0) { snprintf(cmd, sizeof cmd, "nice -n 15 gcc -O1 -w -o '%s' '%s/&.widgits/_shared-lib/system/prisc+x.c' -lm", pr, HOUSE); if (os_shell(cmd)) {} }
            if (stat(ep, &bst) != 0) { snprintf(cmd, sizeof cmd, "nice -n 15 gcc -O1 -w -o '%s' '%s/&.widgits/digipet/ops/event_page_op.c'", ep, HOUSE); if (os_shell(cmd)) {} }
            if (stat(pr, &bst) != 0 || stat(ep, &bst) != 0) { check(0, "PLAY_PAGE", "could not build prisc / event_page_op"); continue; }
            nf = 0; fld[nf++] = (char *)"RUN"; fld[nf++] = ep; fld[nf++] = pk; fld[nf++] = T; fld[nf++] = (char *)"--trigger"; fld[nf++] = tr; fld[nf++] = (char *)"--prisc"; fld[nf++] = pr; fld[nf++] = (char *)"--state"; fld[nf++] = sd; v = fld[0];
        }
        if (!strcmp(v, "RESULTS") && nf >= 2) {
            snprintf(RESULTS, sizeof RESULTS, "%s/%s", cdir, fld[1]);
            { struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); row("RUN|%lld|%s", (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000, cpath); }
        } else if (!strcmp(v, "CASE") && nf >= 2) snprintf(CASE, sizeof CASE, "%s", fld[1]);
        else if (!strcmp(v, "SCRATCH")) { if (os_mktemp(T, sizeof T)) made_scratch = 1; else { T[0] = 0; check(0, "scratch", "mkdtemp failed"); } }
        else if (!strcmp(v, "MKDIR") && nf >= 2 && T[0]) { expand(fld[1], a, sizeof a); snprintf(pa, sizeof pa, "%s/%s", T, a); mkdirs(pa); }
        else if (!strcmp(v, "COPY") && nf >= 3 && T[0]) {
            expand(fld[1], a, sizeof a); expand(fld[2], b, sizeof b); snprintf(pa, sizeof pa, "%s/%s", HOUSE, a); snprintf(pb, sizeof pb, "%s/%s", T, b);
            { char d[P + 8]; snprintf(d, sizeof d, "%s", pb); char *sl = strrchr(d, '/'); if (sl) { *sl = 0; mkdirs(d); } }
            if (copy_file(pa, pb) != 0) check(0, "copy", pa);
        } else if (!strcmp(v, "COPYDIR") && nf >= 3 && T[0]) {
            char sk[P] = ""; int n; expand(fld[1], a, sizeof a); expand(fld[2], b, sizeof b); if (nf >= 4) expand(fld[3], sk, sizeof sk);
            snprintf(pa, sizeof pa, "%s/%s", HOUSE, a); snprintf(pb, sizeof pb, "%s/%s", T, b);
            n = copy_tree(pa, pb, sk); if (n < 0) check(0, "copydir", pa); else printf("  (copydir %d files)\n", n);
        } else if (!strcmp(v, "WRITE") && nf >= 3 && T[0]) {
            char raw[P * 2]; size_t rl = 0; raw[0] = 0;   /* the text is everything after the path, so it may itself contain " | " (a .pdl row): rejoin the fields */
            for (int i = 2; i < nf; i++) rl += (size_t)snprintf(raw + rl, sizeof raw - rl, "%s%s", i > 2 ? " | " : "", fld[i]);
            expand(fld[1], a, sizeof a); expand(raw, b, sizeof b); snprintf(pa, sizeof pa, "%s/%s", T, a);
            { char d[P + 8]; snprintf(d, sizeof d, "%s", pa); char *sl = strrchr(d, '/'); if (sl) { *sl = 0; mkdirs(d); } }
            FILE *w = fopen(pa, "w"); if (w) { fputs(b, w); fclose(w); } else check(0, "write", pa);
        } else if (!strcmp(v, "RUN") && nf >= 2) {
            char *av[RUNMAX + 2]; static char store[RUNMAX][P]; int ac = 0;
            if (nf - 1 > RUNMAX) { check(0, "RUN", "too many arguments for a RUN row (RUNMAX): the extra ones would be dropped silently"); continue; }
            for (int i = 1; i < nf && ac < RUNMAX; i++) { expand(fld[i], store[ac], P); av[ac] = store[ac]; ac++; }
            av[ac] = NULL; fflush(stdout); last_exit = os_run(av, T, OUT, sizeof OUT);
        } else if (!strcmp(v, "EXPECT_EXIT") && nf >= 3) { char seen[64]; snprintf(seen, sizeof seen, "exit=%d", last_exit); check(last_exit == atoi(fld[1]), fld[2], seen); }
        else if (!strcmp(v, "EXPECT_FILE") && nf >= 4 && T[0]) {
            char got[8192]; expand(fld[1], a, sizeof a); expand(fld[2], b, sizeof b); rpath(pa, sizeof pa, a);
            if (rd_all(pa, got, sizeof got) < 0) check(0, fld[3], "file missing");
            else check(!strcmp(got, b), fld[3], "content differs");
        } else if ((!strcmp(v, "EXPECT_HAS") || !strcmp(v, "EXPECT_LACKS")) && nf >= 4 && T[0]) {
            char got[1024]; expand(fld[1], a, sizeof a); expand(fld[2], b, sizeof b); rpath(pa, sizeof pa, a);
            if (strlen(b) > 1024) check(0, fld[3], "needle longer than 1024 bytes");
            else { int r = file_contains(pa, b);
                if (r < 0) check(0, fld[3], "file missing");
                else if (!b[0]) check(0, fld[3], "EMPTY expectation (a bar in the text? use \\p)");
                else { snprintf(got, sizeof got, "%s", r ? "needle found in the whole file" : "needle not found in the whole file"); check(!strcmp(v, "EXPECT_HAS") ? r == 1 : r == 0, fld[3], got); } }
        } else if (!strcmp(v, "EXPECT_EXISTS") && nf >= 3 && T[0]) { expand(fld[1], a, sizeof a); rpath(pa, sizeof pa, a); check(access(pa, F_OK) == 0, fld[2], "no such file");
        } else if (!strcmp(v, "EXPECT_NOFILE") && nf >= 3 && T[0]) { expand(fld[1], a, sizeof a); rpath(pa, sizeof pa, a); check(access(pa, F_OK) != 0, fld[2], "file exists"); }
        else if (!strcmp(v, "CAPTURE") && nf >= 2) { char got[sizeof OUT]; size_t gl; snprintf(got, sizeof got, "%s", OUT); gl = strlen(got); while (gl && (got[gl - 1] == '\n' || got[gl - 1] == '\r')) got[--gl] = 0; var_set(fld[1], got); }
        else if (!strcmp(v, "SNAPSHOT") && nf >= 3 && T[0]) {      /* SNAPSHOT | <name> | <abs file> | ... */
            int bad = 0; for (int i = 2; i < nf; i++) {
                expand(fld[i], a, sizeof a);
                if (!os_is_abs(a) || g_nsnap >= SNAPMAX) { check(0, fld[1], !os_is_abs(a) ? "SNAPSHOT takes absolute paths (use $HOUSE/...)" : "too many snapshot files"); bad = 1; continue; }
                snprintf(g_snap[g_nsnap].name, sizeof g_snap[0].name, "%s", fld[1]); snprintf(g_snap[g_nsnap].path, sizeof g_snap[0].path, "%s", a);
                g_snap[g_nsnap].existed = access(a, F_OK) == 0; file_hash(a, g_snap[g_nsnap].hash, sizeof g_snap[0].hash);
                snprintf(g_snap[g_nsnap].copy, sizeof g_snap[0].copy, "%s/.snap_%d", T, g_nsnap);
                if (g_snap[g_nsnap].existed && cp_bytes(a, g_snap[g_nsnap].copy) != 0) { check(0, fld[1], "could not save a copy"); bad = 1; continue; }
                g_nsnap++; }
            (void)bad;
        } else if (!strcmp(v, "RESTORE") && nf >= 3) {      /* RESTORE | <name> | <label>: put every file of that snapshot back, then compare hashes */
            int n = 0, ok = 1; char seen[P + 64] = "all files back, hashes equal";
            for (int i = 0; i < g_nsnap; i++) if (!strcmp(g_snap[i].name, fld[1])) { n++; char hs[20];
                if (g_snap[i].existed) { if (cp_bytes(g_snap[i].copy, g_snap[i].path) != 0) { ok = 0; snprintf(seen, sizeof seen, "could not write back %s", g_snap[i].path); continue; } } else remove(g_snap[i].path);
                file_hash(g_snap[i].path, hs, sizeof hs); if (strcmp(hs, g_snap[i].hash)) { ok = 0; snprintf(seen, sizeof seen, "hash differs after restore: %s", g_snap[i].path); } }
            if (!n) { ok = 0; snprintf(seen, sizeof seen, "no snapshot named %s", fld[1]); }
            check(ok, fld[2], seen);
        }
        else if (!strcmp(v, "SUMTREE") && nf >= 3 && T[0]) { char hs[40]; expand(fld[2], a, sizeof a); snprintf(pa, sizeof pa, "%s/%s", T, a); tree_hash(pa, hs, sizeof hs); var_set(fld[1], hs); }
        else if (!strcmp(v, "CALC") && nf >= 5) {
            char e1[P], e2[P], *x1, *x2; expand(fld[2], e1, sizeof e1); expand(fld[4], e2, sizeof e2); double d1 = strtod(e1, &x1), d2 = strtod(e2, &x2), r = 0; int ok = *e1 && *e2 && !*x1 && !*x2;
            if (ok) { switch (fld[3][0]) { case '+': r = d1 + d2; break; case '-': r = d1 - d2; break; case '*': r = d1 * d2; break; case '/': if (d2 == 0) ok = 0; else r = d1 / d2; break; default: ok = 0; } }
            if (!ok) { char seen[P * 2 + 32]; snprintf(seen, sizeof seen, "cannot compute '%s' %s '%s'", e1, fld[3], e2); check(0, fld[1], seen); }
            else { char o[64]; snprintf(o, sizeof o, "%.4f", r); char *dot = strchr(o, '.'); if (dot) { char *e = o + strlen(o); while (e > dot + 1 && e[-1] == '0') *--e = 0; if (e[-1] == '.') *--e = 0; } var_set(fld[1], o); }
        }
        else if ((!strcmp(v, "EXPECT_GE") || !strcmp(v, "EXPECT_LE")) && nf >= 4) {
            char e1[P], e2[P], *x1, *x2; expand(fld[1], e1, sizeof e1); expand(fld[2], e2, sizeof e2); double d1 = strtod(e1, &x1), d2 = strtod(e2, &x2); int num = *e1 && *e2 && !*x1 && !*x2;
            char seen[P * 2 + 32]; snprintf(seen, sizeof seen, "%s %s %s", e1, !strcmp(v, "EXPECT_GE") ? "is not >=" : "is not <=", e2);
            check(num && (!strcmp(v, "EXPECT_GE") ? d1 >= d2 : d1 <= d2), fld[3], num ? seen : "not a number");
        }
        else if ((!strcmp(v, "EXPECT_EQ") || !strcmp(v, "EXPECT_NE")) && nf >= 4) {
            expand(fld[1], a, sizeof a); expand(fld[2], b, sizeof b);
            if (!a[0] && !b[0]) check(0, fld[3], "both sides empty (an unset $var?)");
            else { char seen[P * 2 + 8]; snprintf(seen, sizeof seen, "%s vs %s", a, b); check(!strcmp(v, "EXPECT_EQ") ? !strcmp(a, b) : strcmp(a, b) != 0, fld[3], seen); }
        }
        else if (!strcmp(v, "APPENDFILE") && nf >= 3 && T[0]) {
            expand(fld[1], a, sizeof a); expand(fld[2], b, sizeof b); snprintf(pa, sizeof pa, "%s/%s", HOUSE, a); snprintf(pb, sizeof pb, "%s/%s", T, b);
            { FILE *r = fopen(pa, "rb"), *w = r ? fopen(pb, "ab") : NULL; if (r && w) { char buf[8192]; size_t n; while ((n = fread(buf, 1, sizeof buf, r)) > 0) fwrite(buf, 1, n, w); fputc('\n', w); } else check(0, "appendfile", pa); if (r) fclose(r); if (w) fclose(w); }
        }
        else if (!strcmp(v, "APPEND") && nf >= 3 && T[0]) {
            char raw[P * 2]; size_t rl = 0; raw[0] = 0;
            for (int i = 2; i < nf; i++) rl += (size_t)snprintf(raw + rl, sizeof raw - rl, "%s%s", i > 2 ? " | " : "", fld[i]);
            expand(fld[1], a, sizeof a); expand(raw, b, sizeof b); snprintf(pa, sizeof pa, "%s/%s", T, a);
            { FILE *w = fopen(pa, "a"); if (w) { fputs(b, w); fclose(w); } else check(0, "append", pa); }
        }
        else if (!strcmp(v, "EXPECT_OUT_IS") && nf >= 3) {
            char got[sizeof OUT]; size_t gl; expand(fld[1], a, sizeof a); snprintf(got, sizeof got, "%s", OUT); gl = strlen(got);
            while (gl && (got[gl - 1] == '\n' || got[gl - 1] == '\r')) got[--gl] = 0;
            check(!strcmp(got, a), fld[2], got);
        } else if (!strcmp(v, "EXPECT_OUT_LACKS") && nf >= 3) { expand(fld[1], a, sizeof a); check(strstr(OUT, a) == NULL, fld[2], OUT); }
        else if (!strcmp(v, "ENV") && nf >= 2) { expand(fld[2 < nf ? 2 : 1], b, sizeof b); if (nf >= 3 && b[0]) setenv(fld[1], b, 1); else unsetenv(fld[1]); }
        else if (!strcmp(v, "NEEDENV") && nf >= 2) {
            char miss[P] = ""; for (int i = 1; i < nf; i++) { const char *e = getenv(fld[i]); if (!e || !*e) { size_t ml = strlen(miss); snprintf(miss + ml, sizeof miss - ml, "%s%s", ml ? " " : "", fld[i]); } else var_set(fld[i], e); }
            if (miss[0]) { row("SKIP|%s|needs environment: %s", cpath, miss); break; }
        }
        else if (!strcmp(v, "SLEEP") && nf >= 2) usleep((useconds_t)atoi(fld[1]) * 1000);
        else if (!strcmp(v, "SPAWN") && nf >= 3) {
            char *av[RUNMAX + 2]; static char store[RUNMAX][P]; int ac = 0; long pid;
            if (nf - 2 > RUNMAX) { check(0, "SPAWN", "too many arguments (RUNMAX): the extra ones would be dropped silently"); continue; }
            for (int i = 2; i < nf && ac < RUNMAX; i++) { expand(fld[i], store[ac], P); av[ac] = store[ac]; ac++; }
            av[ac] = NULL; fflush(stdout);
            if ((pid = os_spawn(av, T)) < 0) continue;
            snprintf(b, sizeof b, "%ld", pid); var_set(fld[1], b);
        } else if (!strcmp(v, "WAIT_HAS") && nf >= 5 && T[0]) {
            char got[16384]; long long t0 = now_ms(), max = atoll(fld[3]); int ok = 0; expand(fld[1], a, sizeof a); expand(fld[2], b, sizeof b); rpath(pa, sizeof pa, a);
            do { if (rd_all(pa, got, sizeof got) >= 0 && strstr(got, b)) { ok = 1; break; } usleep(10000); } while (now_ms() - t0 <= max);
            { char seen[96]; snprintf(seen, sizeof seen, "not there after %lld ms", now_ms() - t0); check(ok, fld[4], seen); if (ok) printf("  (%s took %lld ms)\n", fld[4], now_ms() - t0); }
        } else if ((!strcmp(v, "EXPECT_ALIVE") || !strcmp(v, "EXPECT_DEAD")) && nf >= 3) {
            int alive; expand(fld[1], a, sizeof a);
            alive = atoi(a) > 0 && os_alive(atol(a));
            check(!strcmp(v, "EXPECT_ALIVE") ? alive : !alive, fld[2], alive ? "alive" : "dead");
        }
        else if (!strcmp(v, "EXPECT_OUT") && nf >= 3) { expand(fld[1], a, sizeof a); if (!a[0]) check(0, fld[2], "EMPTY expectation (a bar in the text? use \\p)"); else check(strstr(OUT, a) != NULL, fld[2], OUT); }
        else if (!strcmp(v, "CLEAN")) { os_kill_all(); if (made_scratch && os_is_scratch(T)) { nftw(T, rm_cb, 16, FTW_DEPTH | FTW_PHYS); T[0] = 0; made_scratch = 0; } }
    }
    fclose(f);
    os_kill_all();   /* a case that forgot CLEAN leaves no background process either */
    if (made_scratch && os_is_scratch(T))
        nftw(T, rm_cb, 16, FTW_DEPTH | FTW_PHYS);   /* a case that forgot CLEAN still leaves nothing behind */
    return 0;
}
