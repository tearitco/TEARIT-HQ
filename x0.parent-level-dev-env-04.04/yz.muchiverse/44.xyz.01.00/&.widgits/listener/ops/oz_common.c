/* oz_common.c - text-included by oz_op.c and oz_code_op.c (pure helpers, no state). Settings are rows of <data>/oz/config.pdl:
 *   OZ | mac | user@host        the machine that runs the models (never in the repo)
 *   OZ | ask | <shell command>  replaces the model call (tests: a fake that prints {"response":"..."}); OZ_FAKE_SAY etc. likewise
 *   OZ | say | <file>           speech goes to this file instead of the voice   OZ | out | <dir>   where OZ's files go */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <regex.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define PL 4096
#define BIG 16384
static char g_data[PL], g_house[PL], g_oz[PL + 8];
static int cfg(const char *key, char *out, size_t cap) {
    char p[PL + 32], l[900], k[24]; int n; out[0] = 0; snprintf(p, sizeof p, "%s/config.pdl", g_oz); FILE *f = fopen(p, "r"); if (!f) return 0;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "OZ | %23s | %n", k, &n) == 1 && !strcmp(k, key)) { l[strcspn(l, "\n")] = 0; snprintf(out, cap, "%s", l + n); break; }
    fclose(f); return out[0] != 0;
}
static void paths(void) {
    char self[PL], p[PL + 32]; ssize_t k = readlink("/proc/self/exe", self, sizeof self - 1); self[k > 0 ? k : 0] = 0;
    char *q = strstr(self, "/&.widgits/listener/"); if (q) *q = 0; snprintf(g_house, sizeof g_house, "%s", self);
    const char *d = getenv("OZ_DATA"); if (d) snprintf(p, sizeof p, "%s", d); else snprintf(p, sizeof p, "%s/.local/share/house-listener", getenv("HOME") ? getenv("HOME") : ".");
    if (!realpath(p, g_data)) snprintf(g_data, sizeof g_data, "%.4000s", p);
    snprintf(g_oz, sizeof g_oz, "%s/oz", g_data); mkdir(g_oz, 0700);
    setenv("H", g_house, 1); setenv("D", g_data, 1);
}
static size_t slurp(const char *p, char *b, size_t cap) { FILE *f = fopen(p, "r"); size_t n = 0; if (f) { n = fread(b, 1, cap - 1, f); fclose(f); } b[n] = 0; return n; }
static void append(const char *p, const char *s) {   /* a runtime file over 256 KB is set aside whole, never trimmed (golden rule) */
    struct stat st; if (!stat(p, &st) && st.st_size > 262144) { char a[PL + 80]; snprintf(a, sizeof a, "%s.%ld", p, (long)time(NULL)); rename(p, a); }
    FILE *f = fopen(p, "a"); if (f) { fputs(s, f); fclose(f); }
}
/* run argv with `in` on stdin, stdout+stderr into out; returns the exit code */
static int run_argv(char *const argv[], const char *in, char *out, size_t cap) {
    char tin[] = "/tmp/oz-in-XXXXXX", tout[] = "/tmp/oz-out-XXXXXX"; int i = mkstemp(tin), o = mkstemp(tout); if (i < 0 || o < 0) return -1;
    if (in && write(i, in, strlen(in)) < 0) { } lseek(i, 0, SEEK_SET);
    pid_t p = fork(); if (!p) { dup2(i, 0); dup2(o, 1); dup2(o, 2); execvp(argv[0], argv); _exit(127); }
    int st = 0; if (p > 0) waitpid(p, &st, 0);
    if (out) slurp(tout, out, cap);
    close(i); close(o); unlink(tin); unlink(tout); return p > 0 && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static int sh(const char *cmd, const char *in, char *out, size_t cap, int secs) {
    char t[16]; snprintf(t, sizeof t, "%d", secs); char *a[] = { "timeout", t, "sh", "-c", (char *)cmd, NULL }; return run_argv(a, in, out, cap);
}
static void jesc(char *d, size_t cap, const char *s) {
    size_t n = 0; for (; *s && n + 8 < cap; s++) { unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { d[n++] = '\\'; d[n++] = (char)c; } else if (c == '\n') { d[n++] = '\\'; d[n++] = 'n'; } else if (c < 32) d[n++] = ' '; else d[n++] = (char)c; }
    d[n] = 0;
}
/* the string value of "key":"..." in a JSON reply */
static int jstr(const char *j, const char *key, char *out, size_t cap) {
    char k[64]; snprintf(k, sizeof k, "\"%s\":", key); const char *p = strstr(j, k); size_t n = 0; out[0] = 0; if (!p) return 0; p += strlen(k); while (*p == ' ') p++; if (*p++ != '"') return 0;
    while (*p && *p != '"' && n + 2 < cap) { if (*p == '\\' && p[1]) { p++;
            if (*p == 'n') out[n++] = '\n'; else if (*p == 't') out[n++] = '\t'; else if (*p == 'u') { unsigned v = 32; sscanf(p + 1, "%4x", &v); out[n++] = v < 128 ? (char)v : ' '; p += 4; } else out[n++] = *p; p++; }
        else out[n++] = *p++; }
    out[n] = 0; return n > 0;
}
static void model_cmd(char *cmd, size_t cap, const char *api) {
    char mac[120]; if (cfg("ask", cmd, cap)) return; if (!cfg("mac", mac, sizeof mac)) { snprintf(cmd, cap, "false"); return; }
    snprintf(cmd, cap, "ssh -o BatchMode=yes -o ConnectTimeout=8 %s 'curl -s -m 500 http://127.0.0.1:11434/api/%s -d @-'", mac, api);
}
static int ask(const char *model, const char *prompt, int tokens, char *out, size_t cap) {
    static char esc[BIG * 2], body[BIG * 2 + 300], raw[BIG * 4]; char cmd[900]; jesc(esc, sizeof esc, prompt);
    snprintf(body, sizeof body, "{\"model\":\"%s\",\"prompt\":\"%s\",\"stream\":false,\"keep_alive\":\"60m\",\"options\":{\"num_predict\":%d,\"temperature\":0.2}}", model, esc, tokens);
    model_cmd(cmd, sizeof cmd, "generate"); sh(cmd, body, raw, sizeof raw, 520);
    if (!jstr(raw, "response", out, cap)) return 0;
    while (*out && isspace((unsigned char)out[strlen(out) - 1])) out[strlen(out) - 1] = 0;
    return out[0] != 0;
}
