/* instance_op - start and stop an OWN COPY of an app, so a stage may take photos or play without touching the owner's windows or data (gaps G1 and G2 of BOOK 17.ai/INDEXED-HARNESS-FSM-PIPELINES-DESIGN-AND-GAPS-2026-12-09.md, decision D241 step 3).
 *
 *   instance_op <recipe.pdl> plan  <house>     print what would be copied, what is always excluded, where, and the processes (changes nothing)
 *   instance_op <recipe.pdl> start <house>     copy the INCLUDE paths into dest with tar (always excluding user data, .git, assets, results), then start the PROC rows in order, each in its own session, logging to <dest>/<id>.log; waits for a `wait=` file
 *   instance_op <recipe.pdl> push  <house> <user@host>  pipe the same tar (same exclusions/INCLUDE/EXCLUDE) into `ssh -o BatchMode=yes <user@host> "mkdir -p <dest> && tar -C <dest> -xf -"`
 *   instance_op <recipe.pdl> status            `<id> pid=<n> alive|dead|reused` for every recorded process
 *   instance_op <recipe.pdl> stop              signal every recorded process GROUP by EXACT pid (TERM, then KILL after 3 s), refusing a pid whose start time no longer matches the record (reused), then delete the copy
 * Recipe rows (pipe-separated, '#' comments):  INSTANCE | name | dest=/tmp/inst_<name>    INCLUDE | <path relative to the house>    EXCLUDE | <extra tar pattern>    ENV | NAME | value    PROC | id | argv;argv;argv | wait=<file relative to dest>
 * SAFETY (code, not data): dest must start with the prefix of env INSTANCE_ROOT (default /tmp/inst_) and must not be the house or inside it; these are ALWAYS excluded: xyzfs/users, .git, #.NNEST_ASSETS, node_modules, results; nothing is run through a shell; stop never deletes a folder that has no .instance.pids marker; a pid is never signalled unless its /proc start time equals the one recorded at start.
 * 2026-12-09 (first real run on debil): `wait=<file>@<seconds>` (default 10 s); `once=1` runs a step to completion and fails the start if it exits non-zero; argv fields up to 2400 chars; `stop` also SWEEPS: every process of this user whose cwd is inside dest or that has an ARGUMENT equal to or under dest (the board launcher starts its engine and watcher with setsid -f, outside any recorded group), never itself or an ancestor, never text inside a longer argument.
 * Exit: 0 ok, 2 usage / unsafe recipe, 3 copy failed, 4 a process failed to start or its wait file never appeared, 5 already started (marker exists), 6 nothing to stop. `push` exits 3 if either the local tar child or the ssh child fails. start/stop/status remain local-host only.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/instance_op.+x ops/instance_op.c */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define MI 24
typedef struct { char id[40], argv[2400], wait[300]; int wsec, once; } Proc;
static char name[80], dest[400], inc[MI][300], exc[MI][200], envn[MI][80], envv[MI][300]; static int ninc, nexc, nenv; static Proc P[MI]; static int np;
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int load(const char *p) {
    FILE *f = fopen(p, "r"); char ln[3200]; if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) { char *g[5]; int k = 0; char *c = ln; while (k < 5) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (!strcmp(g[0], "INSTANCE") && k >= 3) { snprintf(name, sizeof name, "%s", g[1]); if (!strncmp(g[2], "dest=", 5)) snprintf(dest, sizeof dest, "%s", g[2] + 5); }
        else if (!strcmp(g[0], "INCLUDE") && k >= 2 && ninc < MI) snprintf(inc[ninc++], 300, "%s", g[1]);
        else if (!strcmp(g[0], "EXCLUDE") && k >= 2 && nexc < MI) snprintf(exc[nexc++], 200, "%s", g[1]);
        else if (!strcmp(g[0], "ENV") && k >= 3 && nenv < MI) { snprintf(envn[nenv], 80, "%s", g[1]); snprintf(envv[nenv++], 300, "%s", g[2]); }
        else if (!strcmp(g[0], "PROC") && k >= 3 && np < MI) { Proc *q = &P[np++]; snprintf(q->id, sizeof q->id, "%s", g[1]); snprintf(q->argv, sizeof q->argv, "%s", g[2]); q->wait[0] = 0; q->wsec = 10; q->once = 0; for (int a = 3; a < k; a++) { if (!strncmp(g[a], "wait=", 5)) { snprintf(q->wait, sizeof q->wait, "%s", g[a] + 5); char *at = strrchr(q->wait, '@'); if (at) { *at = 0; q->wsec = atoi(at + 1) > 0 ? atoi(at + 1) : 10; } } else if (!strcmp(g[a], "once=1")) q->once = 1; } } }
    fclose(f); return name[0] && dest[0]; }
static int safe_dest(const char *house) {
    const char *root = getenv("INSTANCE_ROOT") ? getenv("INSTANCE_ROOT") : "/tmp/inst_"; size_t rl = strlen(root);
    if (strncmp(dest, root, rl) || strstr(dest, "..") || strlen(dest) <= rl) return 0;
    if (house) { size_t hl = strlen(house); if (!strncmp(dest, house, hl) && (dest[hl] == 0 || dest[hl] == '/')) return 0; if (!strncmp(house, dest, strlen(dest))) return 0; }
    return 1; }
static long starttime(int pid) { char p[64], b[1200]; snprintf(p, sizeof p, "/proc/%d/stat", pid); FILE *f = fopen(p, "r"); if (!f) return -1; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0; char *r = strrchr(b, ')'); if (!r) return -1; int fld = 3; char *t = strtok(r + 1, " "); while (t && fld < 22) { t = strtok(NULL, " "); fld++; } return t ? atol(t) : -1; }
static void pids_path(char *o, size_t n) { snprintf(o, n, "%s/.instance.pids", dest); }
static int spawn(char *const av[], const char *cwd, const char *logp, pid_t *out) {
    pid_t c = fork(); if (c < 0) return -1;
    if (c == 0) { setsid(); if (cwd && chdir(cwd)) _exit(126); if (logp) { int fd = open(logp, O_WRONLY | O_CREAT | O_APPEND, 0644); if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); } } int nul = open("/dev/null", O_RDONLY); if (nul >= 0) { dup2(nul, 0); close(nul); } for (int i = 0; i < nenv; i++) setenv(envn[i], envv[i], 1); execvp(av[0], av); _exit(127); }
    *out = c; return 0; }
static int split(char *s, char **av, int max) { int n = 0; char *t = s; while (*t && n < max - 1) { av[n++] = t; char *e = strchr(t, ';'); if (!e) break; *e = 0; t = e + 1; } av[n] = NULL; return n; }
static pid_t fork_tar(const char *house, int pp[2]) {
    char *tav[80]; int n = 0; static const char *always[] = { "xyzfs/users", ".git", "#.NNEST_ASSETS", "node_modules", "results" };
    tav[n++] = (char *)"tar"; tav[n++] = (char *)"-C"; tav[n++] = (char *)house; tav[n++] = (char *)"-cf"; tav[n++] = (char *)"-";
    char ex[MI + 6][260]; int ne = 0; for (size_t i = 0; i < sizeof always / sizeof *always; i++) { snprintf(ex[ne], sizeof ex[0], "--exclude=%s", always[i]); tav[n++] = ex[ne++]; }
    for (int i = 0; i < nexc; i++) { snprintf(ex[ne], sizeof ex[0], "--exclude=%.199s", exc[i]); tav[n++] = ex[ne++]; }
    for (int i = 0; i < ninc && n < 78; i++) tav[n++] = inc[i];
    tav[n] = NULL;
    pid_t a = fork(); if (a == 0) { dup2(pp[1], 1); close(pp[0]); close(pp[1]); execvp("tar", tav); _exit(127); }
    return a; }
static int copy_tree(const char *house) {
    int pp[2]; if (pipe(pp)) return 3;
    pid_t a = fork_tar(house, pp);
    pid_t b = fork(); if (b == 0) { dup2(pp[0], 0); close(pp[0]); close(pp[1]); execlp("tar", "tar", "-C", dest, "-xf", "-", (char *)NULL); _exit(127); }
    close(pp[0]); close(pp[1]); int sa = 0, sb = 0; if (a > 0) waitpid(a, &sa, 0); if (b > 0) waitpid(b, &sb, 0); if (a <= 0 || b <= 0) return 3; return (WIFEXITED(sa) && WEXITSTATUS(sa) == 0 && WIFEXITED(sb) && WEXITSTATUS(sb) == 0) ? 0 : 3; }
static int push_tree(const char *house, const char *target) {
    if (target[0] == 0x2d) return 2;
    for (const char *p = target; *p; p++) { char c = *p; if (!((c >= 0x41 && c <= 0x5a) || (c >= 0x61 && c <= 0x7a) || (c >= 0x30 && c <= 0x39) || c == 0x40 || c == 0x2e || c == 0x2d || c == 0x5f || c == 0x3a)) return 2; }
    for (const char *p = dest; *p; p++) { char c = *p; if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '/' || c == '_' || c == '.' || c == '-')) return 2; }
    char remote[900]; snprintf(remote, sizeof remote, "mkdir -p %s && tar -C %s -xf -", dest, dest);
    int pp[2]; if (pipe(pp)) return 3;
    pid_t a = fork_tar(house, pp);
    pid_t b = fork(); if (b == 0) { dup2(pp[0], 0); close(pp[0]); close(pp[1]); char *sav[] = { (char *)"ssh", (char *)"-o", (char *)"BatchMode=yes", (char *)target, remote, NULL }; execvp("ssh", sav); _exit(127); }
    close(pp[0]); close(pp[1]); int sa = 0, sb = 0; if (a > 0) waitpid(a, &sa, 0); if (b > 0) waitpid(b, &sb, 0); if (a <= 0 || b <= 0) return 3; return (WIFEXITED(sa) && WEXITSTATUS(sa) == 0 && WIFEXITED(sb) && WEXITSTATUS(sb) == 0) ? 0 : 3; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: instance_op <recipe.pdl> plan|start <house> | push <house> <user@host> | status | stop\n"); return 2; }
    if (!load(argv[1])) { fprintf(stderr, "instance_op: bad recipe\n"); return 2; }
    const char *vb = argv[2], *house = argc >= 4 ? argv[3] : NULL; char pf[500]; pids_path(pf, sizeof pf);
    if (!safe_dest(house)) { fprintf(stderr, "instance_op: unsafe dest %s (must be under INSTANCE_ROOT, not the house)\n", dest); return 2; }
    if (!strcmp(vb, "plan") && house) { printf("dest %s\n", dest); for (int i = 0; i < ninc; i++) printf("include %s\n", inc[i]); printf("always-excluded xyzfs/users .git #.NNEST_ASSETS node_modules results\n"); for (int i = 0; i < nexc; i++) printf("exclude %s\n", exc[i]); for (int i = 0; i < np; i++) printf("proc %s %s\n", P[i].id, P[i].argv); return 0; }
    if (!strcmp(vb, "push") && house && argc >= 5) { int rc = push_tree(house, argv[4]); if (rc == 2) { fprintf(stderr, "instance_op: unsafe dest %s\n", dest); return 2; } if (rc) { fprintf(stderr, "instance_op: push failed\n"); return 3; } printf("pushed %s to %s\n", dest, argv[4]); return 0; }
    if (!strcmp(vb, "start") && house) {
        if (access(pf, F_OK) == 0) { fprintf(stderr, "instance_op: already started (%s)\n", pf); return 5; }
        char cmd[600]; if (mkdir(dest, 0755) && access(dest, F_OK)) return 3; (void)cmd;
        if (copy_tree(house)) { fprintf(stderr, "instance_op: copy failed\n"); return 3; }
        FILE *pfh = fopen(pf, "w"); if (!pfh) return 3; fprintf(pfh, "# id pid starttime\n"); fclose(pfh);
        for (int i = 0; i < np; i++) { char *av[64], buf[2400], lg[1000]; snprintf(buf, sizeof buf, "%s", P[i].argv); if (split(buf, av, 64) == 0) return 4; snprintf(lg, sizeof lg, "%.399s/%.39s.log", dest, P[i].id); pid_t c = 0; if (spawn(av, dest, lg, &c)) return 4;
            if (P[i].once) { int ws = 0; waitpid(c, &ws, 0); if (!WIFEXITED(ws) || WEXITSTATUS(ws)) { fprintf(stderr, "instance_op: once-step %s failed (see %s)\n", P[i].id, lg); return 4; } printf("done %s\n", P[i].id); continue; }
            usleep(150000); long st = starttime((int)c); if (st < 0) { fprintf(stderr, "instance_op: %s exited at once (see %s)\n", P[i].id, lg); return 4; }
            pfh = fopen(pf, "a"); fprintf(pfh, "%s %d %ld\n", P[i].id, (int)c, st); fclose(pfh); printf("started %s pid=%d\n", P[i].id, (int)c);
            if (P[i].wait[0]) { char wp[800]; snprintf(wp, sizeof wp, "%s/%s", dest, P[i].wait); int ok = 0; for (int t = 0; t < P[i].wsec * 10 && !ok; t++) { ok = access(wp, F_OK) == 0; if (!ok) usleep(100000); } if (!ok) { fprintf(stderr, "instance_op: %s never made %s\n", P[i].id, P[i].wait); return 4; } } }
        return 0; }
    if (!strcmp(vb, "status") || !strcmp(vb, "stop")) {
        FILE *f = fopen(pf, "r"); if (!f) { fprintf(stderr, "instance_op: nothing recorded at %s\n", pf); return 6; }
        char ln[200]; char ids[MI][40]; int pids[MI]; long sts[MI]; int n = 0; while (fgets(ln, sizeof ln, f) && n < MI) { if (ln[0] == '#') continue; if (sscanf(ln, "%39s %d %ld", ids[n], &pids[n], &sts[n]) == 3) n++; } fclose(f);
        if (!strcmp(vb, "status")) { for (int i = 0; i < n; i++) { long now = starttime(pids[i]); printf("%s pid=%d %s\n", ids[i], pids[i], now < 0 ? "dead" : now == sts[i] ? "alive" : "reused"); } return 0; }
        for (int i = n - 1; i >= 0; i--) { long now = starttime(pids[i]); if (now < 0) { printf("%s pid=%d already gone\n", ids[i], pids[i]); continue; } if (now != sts[i] || pids[i] <= 1) { printf("%s pid=%d NOT signalled: the pid now belongs to another process\n", ids[i], pids[i]); continue; }
            kill(-pids[i], SIGTERM); for (int t = 0; t < 30 && starttime(pids[i]) == sts[i]; t++) usleep(100000); if (starttime(pids[i]) == sts[i]) kill(-pids[i], SIGKILL); waitpid(pids[i], NULL, WNOHANG); printf("%s pid=%d stopped\n", ids[i], pids[i]); }
        /* SWEEP (found by the first real run on debil, 2026-12-09): the board's launcher starts an engine and a watcher with `setsid -f`, outside every recorded process group. After the recorded pids, stop signals every process of THIS USER whose cwd is inside dest or that has an ARGUMENT equal to dest or under dest/
         * (exact pids, TERM then KILL). It never signals itself or any ANCESTOR of itself, and it never matches text inside a longer argument (a shell script that merely mentions dest): the first version did, and killed the shell that was running the test (exit 144). */
        { DIR *d = opendir("/proc"); struct dirent *de; int found[64], nf = 0, anc[40], na = 0; int cur = (int)getpid();
          while (cur > 1 && na < 40) { anc[na++] = cur; char sp[80], sb2[800]; snprintf(sp, sizeof sp, "/proc/%d/stat", cur); FILE *sf = fopen(sp, "r"); if (!sf) break; size_t m = fread(sb2, 1, sizeof sb2 - 1, sf); fclose(sf); sb2[m] = 0; char *rp = strrchr(sb2, ')'); int pp = 0; if (rp) { char stt; if (sscanf(rp + 1, " %c %d", &stt, &pp) != 2) pp = 0; } cur = pp; }
          while (d && (de = readdir(d)) && nf < 64) { int pid = atoi(de->d_name); if (pid <= 1) continue; int skip = 0; for (int i = 0; i < na; i++) if (anc[i] == pid) skip = 1; if (skip) continue;
              char pth[80], lk[600]; struct stat sb; snprintf(pth, sizeof pth, "/proc/%d", pid); if (stat(pth, &sb) || sb.st_uid != getuid()) continue;
              size_t dl = strlen(dest); int hit = 0; snprintf(pth, sizeof pth, "/proc/%d/cwd", pid); ssize_t ln = readlink(pth, lk, sizeof lk - 1); if (ln > 0) { lk[ln] = 0; hit = !strncmp(lk, dest, dl) && (lk[dl] == 0 || lk[dl] == '/'); }
              if (!hit) { snprintf(pth, sizeof pth, "/proc/%d/cmdline", pid); FILE *cf = fopen(pth, "r"); if (cf) { char cb[4000]; size_t m = fread(cb, 1, sizeof cb - 1, cf); fclose(cf); cb[m] = 0; for (size_t j = 0; j < m && !hit; j += strlen(cb + j) + 1) hit = !strncmp(cb + j, dest, dl) && (cb[j + dl] == 0 || cb[j + dl] == '/'); } }
              if (hit) found[nf++] = pid; }
          if (d) closedir(d);
          for (int i = 0; i < nf; i++) kill(found[i], SIGTERM);
          if (nf) usleep(1500000);
          for (int i = 0; i < nf; i++) { char pth[80]; snprintf(pth, sizeof pth, "/proc/%d", found[i]); if (access(pth, F_OK) == 0) kill(found[i], SIGKILL); printf("swept pid=%d\n", found[i]); } }
        char *rm[] = { (char *)"rm", (char *)"-rf", dest, NULL }; pid_t c; if (spawn(rm, NULL, NULL, &c) == 0) waitpid(c, NULL, 0); printf("removed %s\n", dest); return 0; }
    fprintf(stderr, "usage: instance_op <recipe.pdl> plan|start <house> | push <house> <user@host> | status | stop\n"); return 2; }
