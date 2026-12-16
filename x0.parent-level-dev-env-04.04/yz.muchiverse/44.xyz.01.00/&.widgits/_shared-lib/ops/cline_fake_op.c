/* cline_fake_op - a STAND-IN for the `cline` worker, for harness cases only (no network, no quota). cline_job_op runs it when env CLINE_BIN names this binary.
 * Same command line as cline: cline_fake_op -t <secs> --cwd <dir> <prompt>. Environment: FAKE_DIR = a scratch folder, FAKE_OUT = the output file name to write.
 * Attempt n (counted in FAKE_DIR/count) copies FAKE_DIR/out_<n>.txt to <dir>/<FAKE_OUT>; when out_<n>.txt does not exist the highest-numbered one is used again (a worker that never learns).
 * It also keeps the prompt it was given as FAKE_DIR/prompt_<n>.txt so a case can check that the repair round carried the script's own words. FAKE_STRAY=<name> also writes a stray file (a negative control).
 * Build: gcc -std=gnu11 -Wall -Wextra -O2 -o ops/+x/cline_fake_op.+x ops/cline_fake_op.c */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int copy(const char *from, const char *to) { FILE *a = fopen(from, "rb"); if (!a) return -1; FILE *b = fopen(to, "wb"); if (!b) { fclose(a); return -1; } char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof buf, a)) > 0) fwrite(buf, 1, n, b); fclose(a); fclose(b); return 0; }
int main(int argc, char **argv) {
    const char *fd = getenv("FAKE_DIR"), *fo = getenv("FAKE_OUT"); const char *dir = NULL, *prompt = "";
    for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--cwd") && i + 1 < argc) dir = argv[++i]; else if (!strcmp(argv[i], "-t") && i + 1 < argc) i++; else prompt = argv[i]; }
    if (!fd || !fo || !dir) { fputs("cline_fake_op: need FAKE_DIR, FAKE_OUT and --cwd\n", stderr); return 2; }
    char p[4096], q[4096]; int n = 0; snprintf(p, sizeof p, "%s/count", fd); FILE *c = fopen(p, "r"); if (c) { if (fscanf(c, "%d", &n) != 1) n = 0; fclose(c); } n++;
    c = fopen(p, "w"); if (c) { fprintf(c, "%d\n", n); fclose(c); }
    { const char *sl = getenv("FAKE_SLEEP"); if (sl) sleep((unsigned)atoi(sl)); }   /* a slow worker: attempts land in different seconds, like the real one */
    snprintf(p, sizeof p, "%s/prompt_%d.txt", fd, n); c = fopen(p, "w"); if (c) { fputs(prompt, c); fclose(c); }
    int use = n; for (; use > 0; use--) { snprintf(p, sizeof p, "%s/out_%d.txt", fd, use); if (!access(p, R_OK)) break; }
    if (use == 0) return 3;
    snprintf(q, sizeof q, "%s/%s", dir, fo); if (copy(p, q)) return 4;
    const char *st = getenv("FAKE_STRAY"); if (st) { snprintf(q, sizeof q, "%s/%s", dir, st); c = fopen(q, "w"); if (c) { fputs("stray\n", c); fclose(c); } }
    return 0;
}
