/* doom_lesson_form_op - the house tutorial shape, for one lesson.
 *   doom_lesson_form_op <lesson.pdl> <lines.pdl>
 * A STEP row is five fields and the last is a single dash (no command).
 * A LINE row is four fields. The English has no digit. The two languages differ.
 * The step numbers match, one line each. Exit 0 aligned, 2 usage, 3 a broken row.
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static int split(char *s, char **f, int n) {
    int c = 0;
    f[c++] = s;
    for (char *p = s; *p && c < n; p++) if (*p == '|') { *p = 0; f[c++] = p + 1; }
    return c;
}
static void trim(char *s) {
    char *a = s;
    while (*a == ' ' || *a == '\t') a++;
    if (a != s) memmove(s, a, strlen(a) + 1);
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = 0;
}
static int digits(const char *s) { for (; *s; s++) if (isdigit((unsigned char)*s)) return 1; return 0; }

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: doom_lesson_form_op <lesson.pdl> <lines.pdl>\n"); return 2; }
    char step[16][16]; int ns = 0;
    FILE *fp = fopen(argv[1], "r"); if (!fp) return 2;
    char ln[800];
    while (fgets(ln, sizeof ln, fp)) {
        if (ln[0] == '#' || ln[0] == '\n') continue;
        char *f[8]; int n = split(ln, f, 8);
        trim(f[0]);
        if (strcmp(f[0], "STEP")) continue;
        if (n != 5) { fprintf(stderr, "STEP fields %d\n", n); fclose(fp); return 3; }
        for (int i = 1; i < 5; i++) trim(f[i]);
        if (strcmp(f[4], "-")) { fprintf(stderr, "STEP command is not a dash\n"); fclose(fp); return 3; }
        if (ns >= 16) { fclose(fp); return 3; }
        snprintf(step[ns++], 16, "%s", f[1]);
    }
    fclose(fp);
    fp = fopen(argv[2], "r"); if (!fp) return 2;
    int nl = 0;
    while (fgets(ln, sizeof ln, fp)) {
        if (ln[0] == '#' || ln[0] == '\n') continue;
        char *f[8]; int n = split(ln, f, 8);
        trim(f[0]);
        if (strcmp(f[0], "LINE")) continue;
        if (n != 4) { fprintf(stderr, "LINE fields %d\n", n); fclose(fp); return 3; }
        for (int i = 1; i < 4; i++) trim(f[i]);
        if (!f[2][0] || !f[3][0] || !strcmp(f[2], f[3])) { fprintf(stderr, "LINE languages\n"); fclose(fp); return 3; }
        if (digits(f[2])) { fprintf(stderr, "LINE english has a digit\n"); fclose(fp); return 3; }
        if (nl >= ns || strcmp(f[1], step[nl])) { fprintf(stderr, "LINE step mismatch\n"); fclose(fp); return 3; }
        nl++;
    }
    fclose(fp);
    if (!ns || nl != ns) { fprintf(stderr, "count steps=%d lines=%d\n", ns, nl); return 3; }
    printf("form-ok steps=%d\n", ns);
    return 0;
}
