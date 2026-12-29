/* nb_linkfix_cut_op - cut real definitions out of a C file, so a judge compiles the shipped code and not a copy of it.
 * Usage: nb_linkfix_cut_op <src.c> <out.inc> <item> ...
 *   item = a function name, "#NAME" (the #define line), or "?name" (a function that may be absent).
 * A function runs from its column-0 first line to the next line that starts with '}'. Exit 1 if a required item is missing. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define LINE 16384

static int starts_def(const char *l, const char *name) {
    size_t n = strlen(name);
    if (!isalpha((unsigned char)l[0])) return 0;
    for (const char *p = strstr(l, name); p; p = strstr(p + 1, name))
        if (p > l && (p[-1] == ' ' || p[-1] == '*') && p[n] == '(') return 1;
    return 0;
}

static int cut(FILE *in, FILE *out, const char *name) {
    static char l[LINE];
    rewind(in);
    while (fgets(l, sizeof l, in)) {
        if (name[0] == '#') {
            size_t n = strlen(name + 1);
            if (!strncmp(l, "#define ", 8) && !strncmp(l + 8, name + 1, n) && isspace((unsigned char)l[8 + n])) { fputs(l, out); return 1; }
            continue;
        }
        if (!starts_def(l, name)) continue;
        size_t len = strlen(l);
        while (len && isspace((unsigned char)l[len - 1])) len--;
        if (len && l[len - 1] == ';') continue;           /* a forward declaration */
        fputs(l, out);
        if (len && l[len - 1] == '}') return 1;            /* one-line function */
        while (fgets(l, sizeof l, in)) { fputs(l, out); if (l[0] == '}') return 1; }
        return 0;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: %s <src.c> <out.inc> <item> ...\n", argv[0]); return 2; }
    FILE *in = fopen(argv[1], "r"), *out = fopen(argv[2], "w");
    if (!in || !out) { perror("nb_linkfix_cut_op"); return 2; }
    int rc = 0;
    for (int i = 3; i < argc; i++) {
        int optional = argv[i][0] == '?';
        const char *name = argv[i] + optional;
        if (!cut(in, out, name) && !optional) { fprintf(stderr, "not found: %s in %s\n", name, argv[1]); rc = 1; }
    }
    fclose(in);
    fclose(out);
    return rc;
}
