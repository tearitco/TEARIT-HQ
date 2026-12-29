/* motivate_act - the verbs the motivation event pages call. Facts arrive in MOT_* variables (set by motivate_op tick); it decides nothing.
 *   motivate_act nudge   append "Duckling (motivation): <words>" to the head's orders file, keeping only the last 5 such lines
 *   motivate_act chore   light the desk, run the harness case niced through cpu_gate, note pass or fail in the ledger, unlight
 *   motivate_act win|lose   note it in <ledger>.log (the score itself is already a ledger row)
 * Also uses MOT_WORKERS (shift folders); $DATA in an orders path = the folder above the ledger's. Build: scripts/build.sh */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/stat.h>
static const char *env(const char *n) { const char *v = getenv(n); return v ? v : ""; }
static int run(char *const av[], char *out, size_t cap) {
    int fd[2]; if (out) out[0] = 0; if (pipe(fd)) return -1; pid_t k = fork();
    if (k == 0) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); execv(av[0], av); _exit(127); }
    close(fd[1]); size_t n = 0; char b[512]; ssize_t r;
    while ((r = read(fd[0], b, sizeof b)) > 0) if (out) { size_t take = (size_t)r; if (n + take >= cap) take = cap - 1 - n; memcpy(out + n, b, take); n += take; out[n] = 0; }
    close(fd[0]); int st = -1; if (k > 0) waitpid(k, &st, 0); return st;
}
static void note(const char *path, const char *kind, const char *who, const char *what) { FILE *f = fopen(path, "a"); if (f) { fprintf(f, "%ld|%s|%s|%s\n", (long)time(NULL), kind, who, what); fclose(f); } }
static int orders_path(char *out, size_t cap) {
    const char *f = env("MOT_FILE"), *base = NULL; char data[4096];
    if (!strncmp(f, "$WORKERS/", 9)) { base = env("MOT_WORKERS"); f += 9; }
    else if (!strncmp(f, "$DATA/", 6)) { snprintf(data, sizeof data, "%s", env("MOT_LEDGER")); for (int up = 0; up < 2; up++) { char *s = strrchr(data, '/'); if (s) *s = 0; } base = data; f += 6; }
    if (!base || !*base || strstr(f, "..")) return 0;
    snprintf(out, cap, "%s/%s", base, f); return 1;
}
static int nudge(void) {
    char path[4200], tmp[4300]; if (!orders_path(path, sizeof path)) return 1;
    static const char MARK[] = "Duckling (motivation):";
    FILE *f = fopen(path, "r"); if (!f) f = fopen(path, "w+"); if (!f) return 1;
    snprintf(tmp, sizeof tmp, "%s.duck.tmp", path); FILE *o = fopen(tmp, "w"); if (!o) { fclose(f); return 1; }
    char l[4096]; int have = 0, seen = 0; while (fgets(l, sizeof l, f)) if (!strncmp(l, MARK, sizeof MARK - 1)) have++;
    rewind(f);
    while (fgets(l, sizeof l, f)) { if (!strncmp(l, MARK, sizeof MARK - 1) && seen++ < have - 4) continue; fputs(l, o); if (!strchr(l, '\n')) fputc('\n', o); }
    fprintf(o, "%s %s (a nudge; it grants no new permission)\n", MARK, env("MOT_ARG"));
    fclose(f); if (fclose(o)) return 1;
    return rename(tmp, path) ? 1 : 0;
}
static int chore(void) {
    const char *house = env("MOT_HOUSE"), *name = env("MOT_ARG"), *who = env("MOT_DESK");
    for (const char *c = name; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_')) return 1;
    if (!*name || !*house) return 1;
    char org[4200], gate[4200], op[4200], vop[4200], cs[4200], out[900];
    snprintf(org, sizeof org, "%s/@.apps/org-chart/ops/+x/org_op.+x", house); snprintf(gate, sizeof gate, "%s/&.widgits/_shared-lib/ops/+x/cpu_gate.+x", house);
    snprintf(op, sizeof op, "%s/&.widgits/_shared-lib/harness/ops/+x/harness_case_op.+x", house); snprintf(vop, sizeof vop, "%s/&.widgits/_shared-lib/harness/ops/+x/harness_verdict_op.+x", house);
    snprintf(cs, sizeof cs, "%s/&.widgits/_shared-lib/harness/cases/%s.pdl", house, name);
    if (access(cs, R_OK)) return 1;
    char *on[] = { org, "--house", (char *)house, "busy", (char *)who, NULL }, *off[] = { org, "--house", (char *)house, "idle", (char *)who, NULL };
    char *go[] = { gate, (char *)house, "run", "duck-chore", "--wait", "60", "--", op, cs, (char *)house, NULL }, *verdict[] = { vop, cs, NULL };
    /* it counts only if the case really ran: its results file must have changed, or an old PASS would pay for a refused run */
    char res_path[4200]; snprintf(res_path, sizeof res_path, "%s/&.widgits/_shared-lib/harness/results/%s.txt", house, name);
    struct stat a, b; long before = stat(res_path, &a) ? -1 : (long)a.st_size * 31 + (long)a.st_mtim.tv_nsec + (long)a.st_mtim.tv_sec;
    run(on, NULL, 0); run(go, NULL, 0); run(off, NULL, 0);
    long after = stat(res_path, &b) ? -1 : (long)b.st_size * 31 + (long)b.st_mtim.tv_nsec + (long)b.st_mtim.tv_sec;
    if (after == before) return 1;      /* not run: still owed, asked again later */
    run(verdict, out, sizeof out);
    char res[80]; snprintf(res, sizeof res, "%s:%s", name, strstr(out, "VERDICT|PASS") ? "pass" : "fail"); note(env("MOT_LEDGER"), "result", who, res);
    return 0;
}
int main(int argc, char **argv) {
    if (argc < 2) return 2;
    const char *v = argv[1];
    if (!strcmp(v, "nudge")) return nudge();
    if (!strcmp(v, "chore")) return chore();
    if (!strcmp(v, "win") || !strcmp(v, "lose")) { char p[4200]; snprintf(p, sizeof p, "%s.log", env("MOT_LEDGER")); note(p, v, env("MOT_DESK"), env("MOT_ARG")); return 0; }
    return 2;
}
