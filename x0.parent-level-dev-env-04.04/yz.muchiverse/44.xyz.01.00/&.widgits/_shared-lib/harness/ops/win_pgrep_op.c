/* win_pgrep_op.c - pgrep for the harness cases on Windows, where no pgrep exists (2026-12-24). Built into +x/win-path/pgrep.exe by build_harness_ops_win.ps1, through the gcc front (it reads /proc).
 * Usage: pgrep [-f] [-x] [-c] <pattern>      prints the pids; exit 0 = found, 1 = none, 2 = usage
 * Pattern: ^ $ . * + ? [set] and \c, as in the cases; no groups and no |.
 * -f looks at the whole command line, also with the program written as Linux shows it: "C:\...\sleep.exe 5" is tried as "sleep 5" too. */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *atom_end(const char *p) { if (*p == '\\' && p[1]) return p + 2; if (*p == '[') { const char *q = p + 1; if (*q == '^') q++; if (*q == ']') q++; while (*q && *q != ']') q++; return *q ? q + 1 : q; } return p + 1; }
static int atom_is(const char *p, char c) {
    if (!c) return 0;
    if (*p == '\\' && p[1]) return p[1] == c;
    if (*p == '.') return 1;
    if (*p == '[') { const char *q = p + 1; int no = *q == '^', hit = 0; if (no) q++; for (const char *q0 = q; *q && (*q != ']' || q == q0); q++) { if (q[1] == '-' && q[2] && q[2] != ']') { if (c >= q[0] && c <= q[2]) hit = 1; q += 2; } else if (*q == c) hit = 1; } return hit != no; }
    return *p == c;
}
static int here(const char *p, const char *s) {
    if (!*p) return 1;
    if (*p == '$' && !p[1]) return !*s;
    const char *e = atom_end(p);
    if (*e == '*' || *e == '+' || *e == '?') {
        size_t n = 0, min = *e == '+', max = *e == '?' ? 1 : (size_t)-1;
        while (n < max && atom_is(p, s[n])) n++;
        for (;; n--) { if (n < min) return 0; if (here(e + 1, s + n)) return 1; if (!n) return 0; }
    }
    return atom_is(p, *s) && here(e, s + 1);
}
static int match(const char *p, const char *s) { if (*p == '^') return here(p + 1, s); do if (here(p, s)) return 1; while (*s++); return 0; }
static size_t slurp(const char *path, char *b, size_t cap) { FILE *f = fopen(path, "r"); size_t n; if (!f) return 0; n = fread(b, 1, cap - 1, f); fclose(f); b[n] = 0; return n; }

int main(int argc, char **argv) {
    int full = 0, exact = 0, count = 0, found = 0, i = 1; const char *pat; DIR *d; struct dirent *e;
    for (; i < argc && argv[i][0] == '-'; i++) for (const char *o = argv[i] + 1; *o; o++) { if (*o == 'f') full = 1; else if (*o == 'x') exact = 1; else if (*o == 'c') count = 1; else return 2; }
    if (i + 1 != argc) { fprintf(stderr, "usage: pgrep [-f] [-x] [-c] <pattern>\n"); return 2; }
    pat = argv[i]; if (!(d = opendir("/proc"))) return 2;
    while ((e = readdir(d))) {
        char path[300], b[8192], alt[8300]; size_t n; int hit; if (!isdigit((unsigned char)e->d_name[0]) || atoi(e->d_name) == (int)getpid()) continue;
        snprintf(path, sizeof path, "/proc/%s/%s", e->d_name, full ? "cmdline" : "comm"); if (!(n = slurp(path, b, sizeof b))) continue;
        if (!full) { b[strcspn(b, "\n")] = 0; hit = exact ? !strcmp(pat, b) : match(pat, b); }
        else {
            size_t a0 = strlen(b); char *base = b, *q; for (q = b; *q; q++) if (*q == '/' || *q == '\\') base = q + 1;
            size_t bl = strlen(base); if (bl > 4 && !strcasecmp(base + bl - 4, ".exe")) bl -= 4;
            for (size_t k = a0; k + 1 < n; k++) if (!b[k]) b[k] = ' ';
            snprintf(alt, sizeof alt, "%.*s%s", (int)bl, base, b + a0);
            hit = match(pat, b) || match(pat, alt);
        }
        if (hit) { found++; if (!count) printf("%s\n", e->d_name); }
    }
    closedir(d); if (count) printf("%d\n", found);
    return found ? 0 : 1;
}
