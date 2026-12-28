/* wire_lint.c - keeps connections between parts from disappearing without anyone noticing (2026-12-28).
 *   wire_lint check <house_root> <wires.pdl>     every row holds, else FAIL lines and exit 3
 *   wire_lint merge <repo> <merge commit>        C functions (LOST) and whole files (GONE) one parent had that are not in the merge result, exit 3 if any
 * Row: WIRE | id | file (from the house root) | must or never | exact text | why it matters
 * Why not a hash: a hash changes on every normal edit, so it says nothing. A row fails only when the named connection is gone (or a banned one is back).
 * A row whose file is missing or whose shape is wrong is a FAIL, never skipped. merge: a lost function may be a wanted deletion, so read each line. */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static char *slurp(FILE *f, size_t *len) {
    size_t cap = 65536, n = 0, g; char *b = malloc(cap);
    if (!b) return NULL;
    while ((g = fread(b + n, 1, cap - n - 1, f)) > 0) { n += g; if (cap - n < 2) { char *t = realloc(b, cap *= 2); if (!t) { free(b); return NULL; } b = t; } }
    b[n] = 0; if (len) *len = n; return b;
}
static char *trim(char *s) { while (isspace((unsigned char)*s)) s++; char *e = s + strlen(s); while (e > s && isspace((unsigned char)e[-1])) *--e = 0; return s; }

static int check(const char *house, const char *rows) {
    FILE *f = fopen(rows, "r"); char line[4096]; int n = 0, bad = 0, ln = 0;
    if (!f) { fprintf(stderr, "wire_lint: cannot read %s\n", rows); return 2; }
    while (fgets(line, sizeof line, f)) {
        char *c[6], *p = line, path[4096]; int k = 0, has; FILE *t; char *b;
        ln++; if (strncmp(line, "WIRE", 4) != 0) continue;
        n++;
        while (k < 6) { char *q = k < 5 ? strstr(p, " | ") : NULL; c[k++] = p; if (!q) break; *q = 0; p = q + 3; }
        if (k < 6) { printf("FAIL line %d: needs 6 fields\n", ln); bad++; continue; }
        for (k = 0; k < 6; k++) c[k] = trim(c[k]);
        if ((strcmp(c[3], "must") && strcmp(c[3], "never")) || !*c[4]) { printf("FAIL %s: bad rule\n", c[1]); bad++; continue; }
        snprintf(path, sizeof path, "%s/%s", house, c[2]);
        t = fopen(path, "r"); if (!t) { printf("FAIL %s: file missing: %s\n", c[1], c[2]); bad++; continue; }
        b = slurp(t, NULL); fclose(t); if (!b) return 2;
        has = strstr(b, c[4]) != NULL; free(b);
        if (has != !strcmp(c[3], "must")) { printf("FAIL %s: %s \"%s\" in %s. %s\n", c[1], has ? "came back:" : "lost:", c[4], c[2], c[5]); bad++; }
    }
    fclose(f);
    printf("wires=%d failed=%d\n", n, bad);
    return n == 0 ? 2 : bad ? 3 : 0;
}

/* run git with fixed arguments, no shell; returns its output */
static char *git(size_t *len, int *rc, char *const av[]) {
    int fd[2], st = 0; pid_t p; FILE *f; char *b;
    if (pipe(fd)) return NULL;
    p = fork(); if (p < 0) return NULL;
    if (!p) { dup2(fd[1], 1); close(fd[0]); close(fd[1]); if (!freopen("/dev/null", "r", stdin) || !freopen("/dev/null", "w", stderr)) _exit(126); execvp("git", av); _exit(127); }
    close(fd[1]); f = fdopen(fd[0], "r"); b = f ? slurp(f, len) : NULL; if (f) fclose(f);
    waitpid(p, &st, 0); *rc = WIFEXITED(st) ? WEXITSTATUS(st) : 1; return b;
}
/* name of the function a line starts to define, or 0 */
static int defname(const char *l, size_t n, char *out, size_t cap) {
    const char *o = memchr(l, '(', n), *e; size_t k;
    if (!o || !(isalpha((unsigned char)*l) || *l == '_') || memchr(l, ';', n) || memchr(l, '=', (size_t)(o - l))) return 0;
    for (e = o; e > l && (isalnum((unsigned char)e[-1]) || e[-1] == '_'); e--) ;
    k = (size_t)(o - e); if (e == l || k < 4 || k >= cap || !strncmp(l, "typedef", 7)) return 0;
    memcpy(out, e, k); out[k] = 0; return 1;
}
static int cmpstr(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static int merge(const char *repo, const char *m) {
    int parent, lost = 0, gone = 0, seen = 0, rc; size_t nn = 0, cap = 1 << 16; char *all, **names = malloc(cap * sizeof *names), *R = (char *)repo, M[256], G[256];
    snprintf(M, sizeof M, "%s", m);
    /* every called or defined name in the result, once: one git call instead of one per function */
    { char *a[] = {"git", "-C", R, "grep", "-h", "-o", "-E", "[A-Za-z_][A-Za-z0-9_]{3,}[(]", M, "--", "*.c", "*.inc", "*.h", NULL}; all = git(NULL, &rc, a); }
    if (!all || !names || rc > 1) { fprintf(stderr, "wire_lint: cannot read %s\n", m); return 2; }
    for (char *q = strtok(all, "(\n"); q; q = strtok(NULL, "(\n")) {
        if (nn == cap) { char **t = realloc(names, (cap *= 2) * sizeof *names); if (!t) return 2; names = t; }
        names[nn++] = q;
    }
    qsort(names, nn, sizeof *names, cmpstr);
    for (parent = 1; parent <= 2; parent++) {
        char P[300]; size_t len = 0, i; char *fl;
        snprintf(P, sizeof P, "%s^%d", m, parent);
        { char *a[] = {"git", "-C", R, "diff", "--name-only", "--no-renames", "-z", P, M, "--", "*.c", "*.inc", NULL}; fl = git(&len, &rc, a); }
        if (!fl || rc) { fprintf(stderr, "wire_lint: %s is not a merge commit here\n", m); free(fl); return 2; }
        seen++;
        for (i = 0; i < len; i += strlen(fl + i) + 1) {
            char spec[8192], *src, *l, *nx; size_t sl = 0;
            snprintf(spec, sizeof spec, "%s:%s", P, fl + i);
            { char *a[] = {"git", "-C", R, "show", spec, NULL}; src = git(&sl, &rc, a); }
            if (!src || rc) { free(src); continue; }      /* the file is new in the merge: nothing to lose */
            snprintf(spec, sizeof spec, "%s:%s", M, fl + i);
            { char *a[] = {"git", "-C", R, "cat-file", "-e", spec, NULL}; free(git(NULL, &rc, a)); }
            if (rc) { printf("GONE file %s (parent %d had it)\n", fl + i, parent); gone++; free(src); continue; }
            for (l = src; l && *l; l = nx) {
                size_t n = strcspn(l, "\n"); char *out; nx = l[n] ? l + n + 1 : NULL;
                { char *k = G; if (!defname(l, n, G, sizeof G) || bsearch(&k, names, nn, sizeof *names, cmpstr)) continue; }
                { char *a[] = {"git", "-C", R, "grep", "-l", "-w", "-F", "-e", G, M, "--", "*.c", "*.inc", "*.h", NULL}; out = git(NULL, &rc, a); }
                if (rc == 1) { printf("LOST %s (parent %d) from %s\n", G, parent, fl + i); lost++; }
                else if (rc) { fprintf(stderr, "wire_lint: git grep failed\n"); free(out); return 2; }
                free(out);
            }
            free(src);
        }
        free(fl);
    }
    free(all); free(names);
    printf("parents=%d lost=%d gone_files=%d\n", seen, lost, gone);
    return lost || gone ? 3 : 0;
}
int main(int c, char **v) {
    if (c == 4 && !strcmp(v[1], "check")) return check(v[2], v[3]);
    if (c == 4 && !strcmp(v[1], "merge") && v[3][0] != '-') return merge(v[2], v[3]);
    fprintf(stderr, "usage: wire_lint check <house_root> <wires.pdl> | merge <repo> <merge commit>\n"); return 2;
}
