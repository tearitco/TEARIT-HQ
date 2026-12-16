/* events_merge_op (2026-12-14): append rows from part files to a desk events.txt, deduplicated, never overwriting.
 *   events_merge_op <events.txt> <part> [part...]   prints "added N skipped M". A row is a non-blank line not starting with '#'; two rows are the same when equal after collapsing blanks. Existing rows are never changed or reordered; the file is replaced by temp + rename only when N > 0.
 * Exit 0 ok, 2 usage, 3 unreadable part or write failure.
 * Build: gcc -std=gnu11 -Wall -Wextra -Werror -O2 -o ops/+x/events_merge_op.+x ops/events_merge_op.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
static char **seen; static int ns;
static void norm(char *s) { char *w = s; int sp = 0; for (char *r = s; *r; r++) { if (isspace((unsigned char)*r)) { sp = 1; continue; } if (sp && w != s) *w++ = ' '; sp = 0; *w++ = *r; } *w = 0; }
static int have(const char *s) { for (int i = 0; i < ns; i++) if (!strcmp(seen[i], s)) return 1; return 0; }
static void add(const char *s) { seen = realloc(seen, sizeof *seen * (ns + 1)); seen[ns++] = strdup(s); }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: events_merge_op <events.txt> <part>...\n"); return 2; }
    static char b[4096], n[4096]; char *old = NULL; size_t olen = 0;
    FILE *f = fopen(argv[1], "rb"); if (f) { char tmp[65536]; size_t k; while ((k = fread(tmp, 1, sizeof tmp, f)) > 0) { old = realloc(old, olen + k); memcpy(old + olen, tmp, k); olen += k; } fclose(f); }
    if (old) { char *c = malloc(olen + 1); memcpy(c, old, olen); c[olen] = 0; for (char *l = strtok(c, "\n"); l; l = strtok(NULL, "\n")) { snprintf(n, sizeof n, "%s", l); norm(n); if (n[0] && n[0] != '#') add(n); } free(c); }
    char tp[4200]; snprintf(tp, sizeof tp, "%s.merge.tmp", argv[1]); int added = 0, skipped = 0;
    FILE *o = fopen(tp, "wb"); if (!o) return 3;
    if (olen) { fwrite(old, 1, olen, o); if (old[olen - 1] != '\n') fputc('\n', o); }
    for (int a = 2; a < argc; a++) { FILE *p = fopen(argv[a], "r"); if (!p) { fclose(o); remove(tp); fprintf(stderr, "events_merge_op: cannot read %s\n", argv[a]); return 3; }
        while (fgets(b, sizeof b, p)) { snprintf(n, sizeof n, "%s", b); norm(n); if (!n[0] || n[0] == '#') continue; if (have(n)) { skipped++; continue; } add(n); fprintf(o, "%s\n", n); added++; }
        fclose(p); }
    if (fclose(o)) return 3;
    if (added) { if (rename(tp, argv[1])) return 3; } else remove(tp);
    printf("added %d skipped %d\n", added, skipped); return 0;
}
