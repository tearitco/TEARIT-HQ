/* oc_job_op (2026-12-13): the HAND-OFF harness for the free workers (opencode / cline). One recipe row = one bounded job; the op copies ONLY the named inputs into a scratch folder, asks one worker at a time, retries down a list of models when a worker returns nothing or its output fails the judge, and prints percent lines. A person still reads every line and installs the result (AGENTS: "ALWAYS offload bounded drafts ... you judge and read the diff").
 *   oc_job_op <recipe.pdl> plan <house>          print the job, the models, the inputs; writes nothing
 *   oc_job_op <recipe.pdl> run  <house>          run it; exit 0 accepted, 1 every model failed, 2 usage or unsafe recipe, 3 busy (another job holds the lock)
 * Recipe rows (" | " separated, '#' comments):
 *   JOB    | name | model,model,... | timeout_s | task file (relative to the house) | out file name (created by the worker in the scratch folder)
 *   INPUT  | path relative to the house (a copy lands in the scratch folder under its base name; never xyzfs/users, .git, '..' or an absolute path)
 *   JUDGE  | shell command run in the scratch folder (env HOUSE, SCRATCH, OUT); exit 0 = accept (a compile line, a harness case)
 *   WORKER | command template, default: timeout {timeout} nice -n 15 opencode run -m {model} --dir {dir} "Read TASK.txt in the current directory and carry it out exactly. Create {out} in the current directory."   (placeholders {model} {dir} {out} {timeout}; a test uses a stub)
 * ROTATE (JB 2026-12-30): several WORKER rows = several machines; attempt k runs model k on machine k (both wrap), at least every model once and every machine once. With no WORKER row, or only ssh ones, the machines of
 *   &.widgits/_shared-lib/oc_machines.pdl are used too (MACHINE | name | command). A local or stub WORKER is left alone.
 * FALLBACK (JB 2026-12-30: "have a subagent haiku write them when one fails, always"): after the last listed model fails, one more try with Haiku (model name "haiku" in the output and JOBROW). It may only Read and Write in the
 *   scratch folder; the same JUDGE decides. Env OC_JOB_FALLBACK: a command template replaces the default ({dir} {out} {timeout}), "off" disables it (tests).
 * Output lines: PERCENT 25 task written | PERCENT 50 model <m> | PERCENT 75 output exists | PERCENT 100 judged ok | ACCEPTED <path> model=<m> | MODEL_FAILED <m> <why> | FAILED all models, scratch=<dir>.
 * Safety: ONE job at a time (flock /tmp/oc_job.lock), niced worker, scratch under /tmp/ocjob_XXXXXX, the live repo is never given to the worker, a path or name containing a single quote is refused.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/oc_job_op.+x ops/oc_job_op.c */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#define MI 24
#define MW 6
static char wk[MW][1200]; static int nwk;
static char jname[80], models[900], taskf[300], outf[80], worker[1200], judge[1200], inp[MI][300]; static int tmo = 240, ninp;
static void trim(char *s) { char *e = s + strlen(s); while (e > s && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r')) *--e = 0; char *b = s; while (*b == ' ') b++; if (b != s) memmove(s, b, strlen(b) + 1); }
static int load(const char *p) {
    FILE *f = fopen(p, "r"); char ln[2000]; if (!f) return 0;
    while (fgets(ln, sizeof ln, f)) { char *g[7]; int k = 0; char *c = ln; while (k < 7) { g[k++] = c; char *b = strstr(c, " | "); if (!b) break; *b = 0; c = b + 3; } for (int i = 0; i < k; i++) trim(g[i]);
        if (g[0][0] == '#') continue;
        if (!strcmp(g[0], "JOB") && k >= 6) { snprintf(jname, sizeof jname, "%.79s", g[1]); snprintf(models, sizeof models, "%.299s", g[2]); tmo = atoi(g[3]); snprintf(taskf, sizeof taskf, "%.299s", g[4]); snprintf(outf, sizeof outf, "%.79s", g[5]); }
        else if (!strcmp(g[0], "INPUT") && k >= 2 && ninp < MI) snprintf(inp[ninp++], 300, "%.299s", g[1]);
        else if (!strcmp(g[0], "JUDGE") && k >= 2) { char *r = ln + (g[1] - ln); snprintf(judge, sizeof judge, "%.1199s", r); }
        else if (!strcmp(g[0], "WORKER") && k >= 2) { char *r = ln + (g[1] - ln); snprintf(worker, sizeof worker, "%.1199s", r); if (nwk < MW) snprintf(wk[nwk++], 1200, "%.1199s", r); } }
    fclose(f); return jname[0] && taskf[0] && outf[0] && models[0] && tmo > 0; }
static int safe_rel(const char *p) { return p[0] && p[0] != '/' && !strstr(p, "..") && !strchr(p, '\'') && !strstr(p, "xyzfs/users") && !strstr(p, ".git"); }
static void subst(char *o, size_t n, const char *tpl, const char *model, const char *dir) {
    size_t l = 0; o[0] = 0; for (const char *c = tpl; *c && l + 2 < n; ) { const char *r = NULL; size_t sk = 0; char tb[16];
        if (!strncmp(c, "{model}", 7)) { r = model; sk = 7; } else if (!strncmp(c, "{dir}", 5)) { r = dir; sk = 5; } else if (!strncmp(c, "{out}", 5)) { r = outf; sk = 5; } else if (!strncmp(c, "{timeout}", 9)) { snprintf(tb, sizeof tb, "%d", tmo); r = tb; sk = 9; }
        if (r) { size_t rl = strlen(r); if (l + rl + 2 >= n) break; memcpy(o + l, r, rl); l += rl; c += sk; } else o[l++] = *c++; }
    o[l] = 0; }
static const char *g_house;
/* JOBROW (2026-12-25): one append-only row per model attempt in <house>/#.desktop/jobrows.txt, the data the attrition model counts accept rates from: JOBROW | utc | oc_job | job | machine | model | seconds | verdict | judge | na (na = tokens not measured). Capped: more than 2000 rows keeps the last 1500. A missing folder or an unwritable file is silent; the folder is never created; plan writes nothing. Case oc_job_jobrow. */
static void jobrow(const char *model, long sec, const char *verdict) {
    char dir[700], path[720], tmp[730], ts[40], ln[1024]; struct stat sd; time_t t = time(NULL); struct tm u;
    const char *mach = strstr(worker, "10.0.0.144") ? "mac" : strstr(worker, "10.0.0.187") ? "jb" : "local";
    snprintf(dir, sizeof dir, "%s/#.desktop", g_house); if (stat(dir, &sd) != 0 || !S_ISDIR(sd.st_mode)) return;
    snprintf(path, sizeof path, "%s/jobrows.txt", dir); gmtime_r(&t, &u); strftime(ts, sizeof ts, "%Y-%m-%dT%H:%M:%SZ", &u);
    FILE *f = fopen(path, "a"); if (!f) return;
    fprintf(f, "JOBROW | %s | oc_job | %s | %s | %s | %ld | %s | %s | na\n", ts, jname, mach, model, sec, verdict, judge[0] ? "script" : "none"); fclose(f);
    f = fopen(path, "r"); if (!f) return;
    long n = 0; int ch; while ((ch = fgetc(f)) != EOF) if (ch == 10) n++;
    if (n <= 2000) { fclose(f); return; }
    rewind(f); snprintf(tmp, sizeof tmp, "%s.tmp", path); FILE *o = fopen(tmp, "w"); if (!o) { fclose(f); return; }
    long skip = n - 1500, i = 0; while (fgets(ln, sizeof ln, f)) { if (i++ >= skip) fputs(ln, o); }
    fclose(f); fclose(o); if (rename(tmp, path) != 0) unlink(tmp); }
int main(int argc, char **argv) {
    int attempt = 0;
    if (argc < 4) { fprintf(stderr, "usage: oc_job_op <recipe.pdl> plan|run <house>\n"); return 2; }
    if (!load(argv[1])) { fprintf(stderr, "oc_job_op: bad recipe\n"); return 2; }
    const char *house = argv[3]; if (strchr(house, '\'') || strchr(jname, '\'') || strchr(models, '\'') || strchr(outf, '/') || strchr(outf, '\'')) { fprintf(stderr, "oc_job_op: unsafe name or path\n"); return 2; }
    if (!safe_rel(taskf)) { fprintf(stderr, "oc_job_op: unsafe task path\n"); return 2; } for (int i = 0; i < ninp; i++) if (!safe_rel(inp[i])) { fprintf(stderr, "oc_job_op: unsafe INPUT %s\n", inp[i]); return 2; }
    { int remote_only = 1; for (int i = 0; i < nwk; i++) if (!strstr(wk[i], "ssh ")) remote_only = 0;
      char mp[900], ln[2000]; snprintf(mp, sizeof mp, "%s/&.widgits/_shared-lib/oc_machines.pdl", house); FILE *mf = remote_only ? fopen(mp, "r") : NULL;
      while (mf && fgets(ln, sizeof ln, mf)) { if (strncmp(ln, "MACHINE | ", 10)) continue; char *cmdp = strstr(ln + 10, " | "); if (!cmdp) continue; cmdp += 3; trim(cmdp);
          const char *at = strchr(cmdp, '@'); char host[64] = ""; if (at) sscanf(at + 1, "%63[0-9A-Za-z._-]", host);
          int have = 0; for (int i = 0; i < nwk; i++) if (host[0] && strstr(wk[i], host)) have = 1;
          if (!have && nwk < MW) snprintf(wk[nwk++], 1200, "%.1199s", cmdp); }
      if (mf) fclose(mf);
      if (nwk) snprintf(worker, sizeof worker, "%s", wk[0]); }
    if (!worker[0]) snprintf(worker, sizeof worker, "timeout {timeout} nice -n 15 opencode run -m {model} --dir {dir} \"Read TASK.txt in the current directory and carry it out exactly. Create {out} in the current directory.\"");
    if (!strcmp(argv[2], "plan")) { printf("job %s models %s timeout %d task %s out %s\n", jname, models, tmo, taskf, outf); for (int i = 0; i < ninp; i++) printf("input %s\n", inp[i]); printf("judge %s\n", judge[0] ? judge : "(none: output existence only)"); return 0; }
    if (strcmp(argv[2], "run")) { fprintf(stderr, "usage: oc_job_op <recipe.pdl> plan|run <house>\n"); return 2; }
    g_house = house;
    /* SLOTS (2026-12-29, the dispatcher scales): OC_JOB_SLOTS locks, one job each; default 1, the old behaviour */
    int slots = getenv("OC_JOB_SLOTS") ? atoi(getenv("OC_JOB_SLOTS")) : 1, lk = -1; if (slots < 1) slots = 1;
    for (int k = 0; k < slots && k < 16; k++) { char lp[64]; if (k) snprintf(lp, sizeof lp, "/tmp/oc_job.%d.lock", k); else snprintf(lp, sizeof lp, "/tmp/oc_job.lock"); int fd = open(lp, O_CREAT | O_RDWR, 0644);
        if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) == 0) { lk = fd; break; } if (fd >= 0) close(fd); }
    if (lk < 0) { printf("BUSY every slot is in use\n"); return 3; }
    char sc[] = "/tmp/ocjob_XXXXXX"; if (!mkdtemp(sc)) return 2; char c[4000];
    snprintf(c, sizeof c, "cp '%s/%s' '%s/TASK.txt'", house, taskf, sc); if (system(c)) { fprintf(stderr, "oc_job_op: task file missing\n"); return 2; }
    for (int i = 0; i < ninp; i++) { snprintf(c, sizeof c, "cp '%s/%s' '%s/'", house, inp[i], sc); if (system(c)) { fprintf(stderr, "oc_job_op: input missing %s\n", inp[i]); return 2; } }
    printf("PERCENT 25 task written in %s\n", sc); fflush(stdout);
    char ml[900]; snprintf(ml, sizeof ml, "%s", models); char outp[600]; snprintf(outp, sizeof outp, "%s/%s", sc, outf);
    const char *fb = getenv("OC_JOB_FALLBACK"); if (!fb || !fb[0]) fb = "timeout {timeout} nice -n 15 claude -p \"Read TASK.txt in the current directory and carry it out exactly. Create {out} in the current directory.\" --model haiku --setting-sources \"\" --strict-mcp-config --tools \"Read,Write\" --permission-mode acceptEdits </dev/null";
    if (strcmp(fb, "off")) { size_t l = strlen(ml); snprintf(ml + l, sizeof ml - l, ",haiku:fallback"); }
    char *lst[64]; int nl = 0, hk = 0; for (char *m = strtok(ml, ","); m && nl < 60; m = strtok(NULL, ",")) { trim(m); if (strchr(m, '\'')) continue; if (!strcmp(m, "haiku:fallback")) hk = 1; else lst[nl++] = m; }
    int tries = nl > nwk ? nl : nwk; if (!nl) tries = 0;
    for (int k = 0; k < tries + hk; k++) { char w[2600], cmd[3200]; const char *m = k < tries ? lst[k % nl] : "haiku"; const char *tpl = k < tries ? (nwk ? wk[k % nwk] : worker) : fb;
        if (k < tries && nwk) snprintf(worker, sizeof worker, "%s", tpl);      /* the machine of THIS try, for the job row */
        if (k >= tries) snprintf(worker, sizeof worker, "local haiku");
        printf("PERCENT 50 model %s\n", m); fflush(stdout); unlink(outp); subst(w, sizeof w, tpl, m, sc);
        snprintf(cmd, sizeof cmd, "cd '%s' && %s >worker_%d.log 2>&1", sc, w, ++attempt); struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0); int wr = system(cmd); (void)wr; clock_gettime(CLOCK_MONOTONIC, &t1); long sec = (long)(t1.tv_sec - t0.tv_sec); if (sec < 0) sec = 0;
        struct stat st; if (stat(outp, &st) || st.st_size == 0) { printf("MODEL_FAILED %s no output\n", m); jobrow(m, sec, "no_output"); continue; }
        printf("PERCENT 75 output exists (%lld bytes)\n", (long long)st.st_size); fflush(stdout);
        if (judge[0]) { snprintf(cmd, sizeof cmd, "cd '%s' && HOUSE='%s' SCRATCH='%s' OUT='%s' sh -c '%s' >judge.log 2>&1", sc, house, sc, outf, judge); if (strchr(judge, '\'')) { printf("MODEL_FAILED %s judge command contains a quote\n", m); jobrow(m, sec, "judge_refused"); continue; }
            if (system(cmd) != 0) { printf("MODEL_FAILED %s judge failed (see %s/judge.log)\n", m, sc); jobrow(m, sec, "judge_fail"); continue; } }
        jobrow(m, sec, "accept"); printf("PERCENT 100 judged ok\nACCEPTED %s model=%s\n", outp, m); return 0; }
    printf("FAILED all models, scratch=%s\n", sc); return 1; }
