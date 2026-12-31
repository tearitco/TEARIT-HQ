/* oz_code_op - OZ the foreman: oz_code_op list|next|<job>. A job = <data>/oz/jobs/<name>/{TASK.txt, check.sh}; check.sh ends by printing ALL PASS.
 * Coders are tried best first (their pass rate so far), each told why the last one failed. The candidate is built and tested inside bwrap:
 * no network, no home folder. A pass lands in ~/Documents/temp/oz-work for review; nothing is installed.
 * Third-party workers only ever get TASK.txt, LESSONS.md and test errors: never put private data in a TASK. */
#include "oz_common.c"
static const char *C[] = { "qwen2.5-coder:7b", "qwen2.5-coder:7b#2", "opencode/iceman-free", "opencode/mimo-v2.6-flash-free", "opencode/hy4-flash-free" };
#define NC 5
static char g_scores[BIG * 4];
static double rate(const char *c) {
    int n = 0, ok = 0; char key[80]; snprintf(key, sizeof key, " | %s | ", c);
    for (const char *p = g_scores; (p = strstr(p, key)); p += strlen(key)) { n++; ok += !strncmp(p + strlen(key), "pass", 4); }
    return (ok + 1.0) / (n + 2.0);
}
static int passed(const char *job) {
    char key[120]; snprintf(key, sizeof key, " | %s | ", job);
    for (const char *p = g_scores; (p = strstr(p, key)); p += strlen(key)) { const char *e = strchr(p, '\n'), *q = strstr(p, " | pass | "); if (q && (!e || q < e)) return 1; }
    return 0;
}
static int jobs(char names[][64]) {
    char d[PL + 32], p[PL + 160]; snprintf(d, sizeof d, "%s/jobs", g_oz); struct dirent **e; int n = scandir(d, &e, NULL, alphasort), k = 0;
    for (int i = 0; i < n; i++) { snprintf(p, sizeof p, "%s/%.60s/check.sh", d, e[i]->d_name); if (e[i]->d_name[0] != '.' && k < 64 && !access(p, R_OK)) snprintf(names[k++], 64, "%.60s", e[i]->d_name); free(e[i]); }
    if (n >= 0) free(e); return k;
}
/* the biggest ``` block, else the whole reply */
static void code_of(const char *t, char *out, size_t cap) {
    const char *best = NULL; size_t len = 0;
    for (const char *p = t; (p = strstr(p, "```"));) { const char *s = strchr(p, '\n'); if (!s) break; s++; const char *e = strstr(s, "```"); if (!e) break; if ((size_t)(e - s) > len) { best = s; len = (size_t)(e - s); } p = e + 3; }
    if (best) snprintf(out, cap, "%.*s", (int)len, best); else snprintf(out, cap, "%s", t);
}
static int coder(const char *name, const char *prompt, char *src, size_t cap) {
    static char raw[BIG * 2]; raw[0] = 0; char model[80], mac[120], cmd[900]; snprintf(model, sizeof model, "%.*s", (int)strcspn(name, "#"), name);
    if (cfg("ask", cmd, sizeof cmd) || strncmp(model, "opencode/", 9)) { if (!ask(model, prompt, 1200, raw, sizeof raw)) return 0; }
    else { if (!cfg("mac", mac, sizeof mac)) return 0;
        snprintf(cmd, sizeof cmd, "ssh -o BatchMode=yes -o ConnectTimeout=8 %s 'R=$HOME/lyfedesk-workers/standin/code-%ld; mkdir -p $R && cd $R || exit 1; cat > TASK.txt; perl -e \"alarm 240; exec @ARGV\" $HOME/.opencode/bin/opencode run -m %s \"Read TASK.txt and do it. Write only the file out.c.\" > w.log 2>&1; cat out.c 2>/dev/null'", mac, (long)time(NULL), model);
        if (sh(cmd, prompt, raw, sizeof raw, 260)) return 0; }
    code_of(raw, src, cap); return src[0] != 0;
}
static int judge(const char *job, const char *src, char *why, size_t cap) {
    char w[] = "/tmp/ozj-XXXXXX", p[128], from[PL + 160]; static char buf[BIG], out[4000]; if (!mkdtemp(w)) return 0;
    snprintf(p, sizeof p, "%s/out.c", w); FILE *f = fopen(p, "w"); if (f) { fputs(src, f); fclose(f); }
    snprintf(from, sizeof from, "%s/jobs/%s/check.sh", g_oz, job); slurp(from, buf, sizeof buf); snprintf(p, sizeof p, "%s/check.sh", w); if ((f = fopen(p, "w"))) { fputs(buf, f); fclose(f); }
    char *a[] = { "timeout", "60", "bwrap", "--ro-bind", "/usr", "/usr", "--ro-bind-try", "/etc/alternatives", "/etc/alternatives", "--symlink", "usr/lib", "/lib", "--symlink", "usr/lib64", "/lib64", "--symlink", "usr/bin", "/bin",
        "--proc", "/proc", "--dev", "/dev", "--tmpfs", "/tmp", "--bind", w, "/w", "--chdir", "/w", "--unshare-all", "--die-with-parent", "--clearenv", "--setenv", "PATH", "/usr/bin", "/bin/sh", "-c",
        "gcc -std=gnu11 -Wall -Wextra -Werror -o prog out.c > cc.txt 2>&1 || { head -12 cc.txt; exit 3; }; timeout 20 sh check.sh > t.txt 2>&1; r=$?; tail -8 t.txt; exit $r", NULL };
    int rc = run_argv(a, NULL, out, sizeof out);
    const char *x[] = { "out.c", "check.sh", "prog", "cc.txt", "t.txt", "a", "b", "c", "d", "e" }; DIR *d = opendir(w); struct dirent *e; while (d && (e = readdir(d))) { char q[400]; snprintf(q, sizeof q, "%s/%.255s", w, e->d_name); if (e->d_name[0] != '.') unlink(q); } if (d) closedir(d); rmdir(w); (void)x;
    size_t n = strlen(out); snprintf(why, cap, "%s", n > 900 ? out + n - 900 : out); return rc == 0 && strstr(out, "ALL PASS") != NULL;
}
static void run(const char *job) {
    static char task[BIG / 2], lessons[BIG / 4], why[1000], prompt[BIG], src[BIG]; char p[PL + 160]; why[0] = 0;
    snprintf(p, sizeof p, "%s/jobs/%s/TASK.txt", g_oz, job); slurp(p, task, sizeof task); snprintf(p, sizeof p, "%s/LESSONS.md", g_oz); slurp(p, lessons, sizeof lessons);
    int order[NC]; for (int i = 0; i < NC; i++) order[i] = i;
    for (int i = 1; i < NC; i++) for (int j = i; j > 0 && rate(C[order[j]]) > rate(C[order[j - 1]]); j--) { int t = order[j]; order[j] = order[j - 1]; order[j - 1] = t; }
    for (int k = 0; k < NC; k++) {
        const char *c = C[order[k]]; time_t t0 = time(NULL);
        snprintf(prompt, sizeof prompt, "%s\nTASK:\n%s%s%s\nAnswer with the complete C file only, in one ```c block.", lessons, task, why[0] ? "\nA previous attempt failed with:\n" : "", why);
        char out[1000] = "no code came back"; int ok = coder(c, prompt, src, sizeof src) && judge(job, src, out, sizeof out); int secs = (int)(time(NULL) - t0);
        char row[300]; snprintf(row, sizeof row, "SCORE | %ld | %s | %s | %s | %d\n", (long)t0, job, c, ok ? "pass" : "fail", secs); snprintf(p, sizeof p, "%s/scores.pdl", g_oz); append(p, row);
        printf("%s %s %s %ds\n", job, c, ok ? "PASS" : "FAIL", secs); fflush(stdout);
        if (ok) { snprintf(p, sizeof p, "%s/Documents/temp/oz-work", getenv("HOME")); mkdir(p, 0700); snprintf(p, sizeof p, "%s/Documents/temp/oz-work/%s", getenv("HOME"), job); mkdir(p, 0700);
            strcat(p, "/out.c"); FILE *f = fopen(p, "w"); if (f) { fputs(src, f); fclose(f); }
            printf("Job %s passed its test, written by %.*s. It waits for review in oz-work.\n", job, (int)strcspn(c, "#"), c); return; }
        snprintf(why, sizeof why, "%s", out);
    }
    printf("Job %s failed with every coder. It needs the Boss.\n", job);
}
int main(int argc, char **argv) {
    paths(); char p[PL + 32]; snprintf(p, sizeof p, "%s/scores.pdl", g_oz); slurp(p, g_scores, sizeof g_scores);
    static char names[64][64]; int n = jobs(names); const char *a = argc > 1 ? argv[1] : "list";
    if (!strcmp(a, "list")) { printf("Coding jobs:"); for (int i = 0; i < n; i++) printf(" %s %s,", names[i], passed(names[i]) ? "done" : "open"); puts(n ? "" : " none."); return 0; }
    for (int i = 0; i < n; i++) if (!strcmp(a, "next") ? !passed(names[i]) : !strcmp(a, names[i])) { run(names[i]); return 0; }
    puts(!strcmp(a, "next") ? "No open coding jobs." : "I have no job by that name. A job needs a task and a test first."); return 1;
}
