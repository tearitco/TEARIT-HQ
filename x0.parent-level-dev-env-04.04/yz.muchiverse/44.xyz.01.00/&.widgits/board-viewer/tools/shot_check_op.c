/* shot_check_op (2026-12-21): PROOF as data. Compares the text frames that board_batch_op / frame_ascii_op wrote against EXPECTED RANGES kept in a file, so "the mall is visible" is a check that can fail, not an opinion.
 *   shot_check_op <outdir> <expect.pdl>
 * expect.pdl rows (fields split on `|`, `#` starts a comment):   <name> | <key> | <min> | <max>
 *   key = a class letter (S K g G B T y W R O Y U P ?  = the COUNT of cells of that class in <outdir>/<name>.txt), or COLOURS (the COLOURS line), or HORIZON (the row number, none = -1).
 * Prints one line per row: `PASS|FAIL <name> <key>=<value> want <min>..<max>` and a final `SUMMARY pass=<n> fail=<n>`. Exit 0 all pass, 1 any fail, 2 usage, 6 a file missing.
 * A missing <name>.txt is a FAIL (exit 6 only when the expect file itself is missing). Build: gcc -std=gnu11 -Wall -Wextra -Wno-format-truncation -O2 -o tools/+x/shot_check_op.+x tools/shot_check_op.c */
#define _GNU_SOURCE
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *trim(char *s) { while (*s == ' ' || *s == '\t') s++; size_t l = strlen(s); while (l && (s[l - 1] == ' ' || s[l - 1] == '\t' || s[l - 1] == '\n' || s[l - 1] == '\r')) s[--l] = 0; return s; }

/* the value of <key> in a frame_ascii_op text file, or -9999 when the file or the key is missing */
static long value_of(const char *txt, const char *key) {
    FILE *f = fopen(txt, "r"); if (!f) return -9999;
    char ln[1024]; long v = -9999;
    while (fgets(ln, sizeof ln, f)) {
        if (!strcmp(key, "COLOURS") && !strncmp(ln, "COLOURS ", 8)) { v = atol(ln + 8); break; }
        if (!strcmp(key, "HORIZON") && !strncmp(ln, "HORIZON ", 8)) { v = !strncmp(ln + 8, "none", 4) ? -1 : atol(ln + 8); break; }
        if (strlen(key) == 1 && !strncmp(ln, "COUNT", 5)) {
            char pat[8]; snprintf(pat, sizeof pat, " %c=", key[0]); char *p = strstr(ln, pat);
            if (p) { v = atol(p + 3); break; }
        }
    }
    fclose(f); return v;
}

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: shot_check_op <outdir> <expect.pdl>\n"); return 2; }
    FILE *f = fopen(argv[2], "r"); if (!f) { fprintf(stderr, "shot_check_op: no expect file\n"); return 6; }
    char ln[512]; int pass = 0, fail = 0;
    while (fgets(ln, sizeof ln, f)) {
        char *fl[5], *p = ln; int nf = 0; if (*trim(ln) == '#' || !*trim(ln)) continue;
        for (;;) { char *e = strchr(p, '|'); if (e) *e = 0; if (nf < 5) fl[nf++] = trim(p); if (!e) break; p = e + 1; }
        if (nf != 4) { fprintf(stderr, "shot_check_op: bad row (need 4 fields): %s\n", ln); fail++; continue; }
        char txt[PATH_MAX + 64]; snprintf(txt, sizeof txt, "%s/%s.txt", argv[1], fl[0]);
        long v = value_of(txt, fl[1]), lo = atol(fl[2]), hi = atol(fl[3]);
        int ok = v != -9999 && v >= lo && v <= hi;
        printf("%s %s %s=%ld want %ld..%ld\n", ok ? "PASS" : "FAIL", fl[0], fl[1], v, lo, hi);
        if (ok) pass++; else fail++;
    }
    fclose(f);
    printf("SUMMARY pass=%d fail=%d\n", pass, fail);
    return fail ? 1 : 0;
}
